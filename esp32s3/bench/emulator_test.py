#!/usr/bin/env python3
"""Standalone ESP32-S3 firmware regression runner. No board or GitHub Actions.
Run with esp-emu v1.4.0 and an ESP-IDF merged flash image. Emulated latency
and host request rate are not physical ECU timing or RF measurements.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import time
import zlib


def read_exact(sock, count):
    data = bytearray()
    while len(data) < count:
        chunk = sock.recv(count - len(data))
        if not chunk:
            raise EOFError('TCP peer closed')
        data.extend(chunk)
    return bytes(data)


def frame(payload, bad_crc=False):
    return (struct.pack('>H', len(payload)) + payload +
            struct.pack('>I', zlib.crc32(payload) ^ int(bad_crc)))


def response(sock):
    size = struct.unpack('>H', read_exact(sock, 2))[0]
    if not 1 <= size <= 81:
        raise AssertionError(f'Unexpected response length {size}')
    body = read_exact(sock, size)
    if struct.unpack('>I', read_exact(sock, 4))[0] != zlib.crc32(body):
        raise AssertionError('Response CRC mismatch')
    return body


def request(sock, payload, bad_crc=False):
    sock.sendall(frame(payload, bad_crc))
    return response(sock)


def expect(actual, expected):
    if actual != expected:
        raise AssertionError(f'Expected {expected!r}, received {actual!r}')


def connect(port, deadline, proc):
    while time.monotonic() < deadline and proc.poll() is None:
        sock = None
        try:
            sock = socket.create_connection(('127.0.0.1', port), timeout=3)
            sock.settimeout(5)
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            expect(request(sock, b'S'), b'\0rusEFI ESP32-S3 R12 bench\0')
            return sock
        except (OSError, EOFError):
            if sock is not None:
                sock.close()
            time.sleep(0.2)
        except BaseException:
            if sock is not None:
                sock.close()
            raise
    raise RuntimeError('Emulator TCP handshake failed')


def protocol_checks(sock):
    page = struct.pack('<I', 12)
    page_req = struct.pack('<HHH', 0, 0, 4)
    expect(request(sock, b'R' + page_req), b'\0' + page)
    expect(request(sock, b'k' + page_req), b'\0' + struct.pack('>I', zlib.crc32(page)))
    expect(request(sock, b'O', True), b'\x82')
    expect(request(sock, b'O' + struct.pack('<HH', 80, 1)), b'\x84')
    expect(request(sock, b'O\0'), b'\x80')
    expect(request(sock, b'R' + struct.pack('<HHH', 1, 0, 4)), b'\x84')
    expect(request(sock, b'C' + b'\0' * 8), b'\x83')
    # Fragment every byte of a valid request and then coalesce two frames.
    for byte in frame(b'S'):
        sock.sendall(bytes([byte]))
        time.sleep(0.002)
    expect(response(sock), b'\0rusEFI ESP32-S3 R12 bench\0')
    sock.sendall(frame(b'Q') + frame(b'F'))
    expect(response(sock), b'\0rusEFI ESP32-S3 R12 bench\0')
    expect(response(sock), b'\x00001\0')
    return 10


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('emulator', type=Path)
    ap.add_argument('image', type=Path)
    ap.add_argument('--port', type=int, default=29001)
    ap.add_argument('--timeout', type=float, default=300)
    ap.add_argument('--log', type=Path, default=Path('esp32s3-emulator.log'))
    args = ap.parse_args()
    start = time.monotonic()
    deadline = start + args.timeout
    args.log.parent.mkdir(parents=True, exist_ok=True)
    hostlog = args.log.with_suffix('.host.log')
    command = [str(args.emulator.resolve()), '--chip', 'esp32s3',
               '--firmware', str(args.image.resolve()), '--psram-size', '8M',
               '--wifi-fw-ap-password', '', '--net',
               f'user,net=10.0.2.0/24,hostfwd=tcp:127.0.0.1:{args.port}-:29001',
               '--log-color', 'never', '--log-file', str(hostlog.resolve())]
    polls = 0
    checks = 0
    fields = None
    result = {'image_sha256': hashlib.sha256(args.image.read_bytes()).hexdigest(),
              'passed': False, 'polls': 0, 'protocol_checks': 0}
    with args.log.open('wb') as output:
        proc = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=output,
                                stderr=subprocess.STDOUT,
                                env={**os.environ, 'ESP_EMU_DISABLE_AUTOUPDATES': '1'})
        try:
            # Wait for the actual AP and listener before opening the socket.
            while time.monotonic() < deadline and proc.poll() is None:
                log = args.log.read_text(errors='replace')
                if 'TunerStudio TCP listening' in log and 'DHCP server assigned IP' in log:
                    break
                time.sleep(0.1)
            with connect(args.port, deadline, proc) as sock:
                checks = protocol_checks(sock)
            # The TCP service supports one client; reconnect after EOF.
            with connect(args.port, deadline, proc) as sock:
                checks += 1
                while time.monotonic() < deadline and proc.poll() is None:
                    reply = request(sock, b'O' + struct.pack('<HH', 0, 80))
                    if len(reply) != 81 or reply[0] != 0:
                        raise AssertionError('Invalid output-channel response')
                    fields = struct.unpack('<20I', reply[1:])
                    polls += 1
                    if polls % 500 == 0:
                        print(f'polls={polls} stage={fields[7]} events={fields[13]}', flush=True)
                    if fields[7] == 8:
                        break
                    time.sleep(0.01)
            log = args.log.read_text(errors='replace')
            # Stage 8 publication may precede the final console line by a tick.
            while 'BENCH PASS' not in log and time.monotonic() < deadline and proc.poll() is None:
                time.sleep(0.1)
                log = args.log.read_text(errors='replace')
            required = ['455312 synthetic runtime decoder + RPM checks passed',
                        'CONTINUOUS PASS | events=192000', 'DUAL TLE8888 LOGICAL PASS',
                        'CALCULATED V8 PASS', 'DECODED V8 REPLAY PASS', 'LIVE V8 PASS',
                        'RAMP WAVEFORM | original stepped RPM', 'RAMP WAVEFORM | continuous RPM',
                        'BENCH PASS']
            missing = [marker for marker in required if marker not in log]
            if (missing or log.count('CONTINUOUS V8 RAMP PASS') != 2 or
                    fields is None or fields[7] != 8 or fields[3] != 300 or
                    fields[9] != 2760 or fields[11] != 8000 or fields[13] != 192000 or
                    fields[18] == 0 or polls < 10):
                raise AssertionError(f'Incomplete firmware regression; missing={missing}; telemetry={fields}')
            if any(marker in log for marker in ('Guru Meditation Error', 'abort() was called',
                    'RAMP LEAD FAILURE', 'RAMP OVERLAP FAILURE')) or log.count('N16R8 bench (') != 1:
                raise AssertionError('Unexpected firmware failure or reboot')
            result['passed'] = True
            print('ESP32-S3 EMULATOR REGRESSION PASS', flush=True)
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
            result.update(polls=polls, protocol_checks=checks,
                          last_telemetry=fields, wall_seconds=round(time.monotonic()-start, 3))
            args.log.with_suffix('.json').write_text(json.dumps(result, indent=2)+'\n')


if __name__ == '__main__':
    main()
