#!/usr/bin/env python3
"""Local virtual Wi-Fi TCP stress; not RF simulation or vehicle testing."""
import argparse, hashlib, json, os, random, struct, subprocess, time
from pathlib import Path
from collections import Counter
from emulator_test import connect, expect, frame, request, response

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('emulator',type=Path); ap.add_argument('image',type=Path)
    ap.add_argument('--port',type=int,default=29002); ap.add_argument('--seed',type=int,default=45)
    ap.add_argument('--timeout',type=float,default=360); ap.add_argument('--log',type=Path,default=Path('stress.log'))
    a=ap.parse_args(); rng=random.Random(a.seed); a.log.parent.mkdir(parents=True,exist_ok=True)
    start=time.monotonic(); deadline=start+a.timeout; counts=Counter(); stages=Counter(); fields=None; passed=False; sock=None
    poll=b'O'+struct.pack('<HH',0,80)
    cmd=[str(a.emulator.resolve()),'--chip','esp32s3','--firmware',str(a.image.resolve()),'--psram-size','8M','--wifi-fw-ap-password','','--net',f'user,net=10.0.2.0/24,hostfwd=tcp:127.0.0.1:{a.port}-:29001','--log-color','never','--log-file',str(a.log.with_suffix('.host.log').resolve())]
    def read_poll():
        nonlocal fields
        body=response(sock)
        if len(body)!=81 or body[0]!=0: raise AssertionError('Invalid telemetry reply')
        fields=struct.unpack('<20I',body[1:]); counts['valid_polls']+=1; stages[str(fields[7])]+=1
    with a.log.open('wb') as out:
        proc=subprocess.Popen(cmd,stdin=subprocess.DEVNULL,stdout=out,stderr=subprocess.STDOUT,env={**os.environ,'ESP_EMU_DISABLE_AUTOUPDATES':'1'})
        try:
            while time.monotonic()<deadline and proc.poll() is None:
                log=a.log.read_text(errors='replace')
                if 'TunerStudio TCP listening' in log and 'DHCP server assigned IP' in log: break
                time.sleep(.1)
            sock=connect(a.port,deadline,proc)
            faults=['fragment','burst','bad_crc','bounds','idle','reconnect','truncated','invalid_length','backpressure','partial_timeout']
            rounds=0
            while time.monotonic()<deadline and proc.poll() is None:
                for _ in range(40):
                    sock.sendall(frame(poll)); read_poll()
                    if fields[7]==8: break
                    time.sleep(.003)
                if fields[7]==8 and rounds>=len(faults): break
                fault=faults[rounds%len(faults)]
                if fault=='fragment':
                    for byte in frame(poll):
                        sock.sendall(bytes([byte])); time.sleep(rng.uniform(.001,.015))
                    read_poll()
                elif fault=='burst':
                    sock.sendall(frame(poll)*64)
                    for _ in range(64): read_poll()
                elif fault=='bad_crc': expect(request(sock,poll,True),b'\x82')
                elif fault=='bounds': expect(request(sock,b'O'+struct.pack('<HH',79,2)),b'\x84')
                elif fault=='idle': time.sleep(rng.uniform(.4,1.4))
                elif fault=='backpressure':
                    sock.sendall(frame(poll)*128); time.sleep(.7)
                    for _ in range(128): read_poll()
                elif fault in ('reconnect','truncated','invalid_length','partial_timeout'):
                    if fault=='truncated': sock.sendall(frame(poll)[:4])
                    elif fault=='invalid_length': sock.sendall(b'\0\0'); expect(sock.recv(1),b'')
                    elif fault=='partial_timeout':
                        sock.sendall(frame(poll)[:4]); sock.settimeout(25); expect(sock.recv(1),b'')
                    sock.close(); sock=connect(a.port,deadline,proc)
                counts[fault]+=1; sock.sendall(frame(poll)); read_poll(); rounds+=1
                print(f'round={rounds} fault={fault} stage={fields[7]} events={fields[13]} polls={counts["valid_polls"]}',flush=True)
            log=a.log.read_text(errors='replace')
            while 'BENCH PASS' not in log and time.monotonic()<deadline and proc.poll() is None:
                time.sleep(.1); log=a.log.read_text(errors='replace')
            if (fields is None or fields[7]!=8 or fields[13]!=192000 or fields[3]!=300 or fields[11]!=8000 or any(x not in log for x in ['CONTINUOUS PASS | events=192000','LIVE V8 PASS','BENCH PASS']) or log.count('CONTINUOUS V8 RAMP PASS')!=2 or log.count('N16R8 bench (')!=1 or any(x in log for x in ['Guru Meditation Error','abort() was called','RAMP LEAD FAILURE','RAMP OVERLAP FAILURE']) or any(counts[x]==0 for x in faults) or not stages['7']): raise AssertionError('Incomplete stress regression')
            passed=True; print('TCP FAULT REGRESSION PASS',flush=True)
        finally:
            if sock is not None: sock.close()
            if proc.poll() is None:
                proc.terminate()
                try: proc.wait(timeout=5)
                except subprocess.TimeoutExpired: proc.kill(); proc.wait()
            result={'passed':passed,'image_sha256':hashlib.sha256(a.image.read_bytes()).hexdigest(),'seed':a.seed,'fault_counts':dict(counts),'polls_by_stage':dict(stages),'last_telemetry':fields,'wall_seconds':round(time.monotonic()-start,3)}
            a.log.with_suffix('.json').write_text(json.dumps(result,indent=2)+'\n'); print(json.dumps(result),flush=True)
if __name__=='__main__': main()
