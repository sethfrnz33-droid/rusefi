"""Run the actual MCU image, not a native scheduler substitute.
Host pacing is wall time, not an assertion of guest or hardware throughput.
A failed, incomplete, or rebooting emulated run is never counted as a pass.
"""
import pathlib
import socket
import struct
import subprocess
import sys
import time
import zlib

def read_exact(sock, count):
    data = bytearray()
    while len(data) < count:
        chunk = sock.recv(count - len(data))
        if not chunk:
            raise EOFError("TCP peer closed")
        data.extend(chunk)
    return bytes(data)

def request(sock, payload):
    sock.sendall(struct.pack(">H", len(payload)) + payload +
                 struct.pack(">I", zlib.crc32(payload)))
    size = struct.unpack(">H", read_exact(sock, 2))[0]
    if not 1 <= size <= 81:
        raise AssertionError(f"Unexpected response length {size}")
    body = read_exact(sock, size)
    assert struct.unpack(">I", read_exact(sock, 4))[0] == zlib.crc32(body)
    return body

def run():
    exe, image = sys.argv[1:]
    log_path = pathlib.Path("esp32s3-emulator.log")
    deadline = time.monotonic() + 1200
    command = [exe, "--chip", "esp32s3", "--firmware", image,
               "--psram-size", "8M", "--wifi-fw-ap-password", "",
               "--net", "user,net=10.0.2.0/24,hostfwd=tcp:127.0.0.1:29001-:29001",
               "--exit-on", "BENCH PASS", "--log-color", "never"]
    with log_path.open("wb") as output:
        proc = subprocess.Popen(command, stdin=subprocess.DEVNULL,
                                stdout=output, stderr=subprocess.STDOUT)
        try:
            sock = None
            while time.monotonic() < deadline and proc.poll() is None:
                if "TunerStudio TCP listening" not in log_path.read_text(errors="replace"):
                    time.sleep(0.5)
                    continue
                candidate = None
                try:
                    candidate = socket.create_connection(("127.0.0.1", 29001), timeout=10)
                    candidate.settimeout(10)
                    candidate.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                    signature = request(candidate, b"S")
                    assert signature == b"\0rusEFI ESP32-S3 R12 bench\0"
                    sock = candidate
                    break
                except (OSError, EOFError):
                    if candidate is not None:
                        candidate.close()
                    time.sleep(0.5)
            if sock is None:
                raise RuntimeError("Emulated TCP service did not become reachable")
            count = 0
            with sock:
                while time.monotonic() < deadline and proc.poll() is None:
                    try:
                        reply = request(sock, b"O" + struct.pack("<HH", 0, 80))
                    except (OSError, EOFError):
                        if "BENCH PASS" in log_path.read_text(errors="replace"):
                            break
                        if proc.poll() is not None:
                            break
                        raise
                    assert len(reply) == 81 and reply[0] == 0
                    fields = struct.unpack("<20I", reply[1:])
                    count += 1
                    if count % 1000 == 0:
                        print(f"TCP polls={count}, stage={fields[7]}", flush=True)
                    time.sleep(0.01)
            remaining = max(0.1, deadline-time.monotonic())
            rc = proc.wait(timeout=remaining)
            log = log_path.read_text(errors="replace")
            required = ["455312 synthetic runtime decoder + RPM checks passed",
                        "CONTINUOUS PASS | events=192000",
                        "DUAL TLE8888 LOGICAL PASS", "CALCULATED V8 PASS",
                        "DECODED V8 REPLAY PASS", "LIVE V8 PASS",
                        "RAMP WAVEFORM | original stepped RPM",
                        "RAMP WAVEFORM | continuous RPM", "BENCH PASS"]
            missing = [marker for marker in required if marker not in log]
            if rc or missing or log.count("CONTINUOUS V8 RAMP PASS") != 2 or count < 10:
                raise AssertionError(f"Emulator rc={rc}, polls={count}, missing={missing}")
            if any(marker in log for marker in ("Guru Meditation Error", "abort() was called", "RAMP LEAD FAILURE", "RAMP OVERLAP FAILURE")):
                raise AssertionError("Firmware failure detected")
            if log.count("N16R8 bench (") != 1:
                raise AssertionError("Expected one firmware boot")
            print("Emulated firmware bench PASS; hardware latency and RF performance unverified")
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
            print(log_path.read_text(errors="replace"), flush=True)

if __name__ == "__main__":
    run()
