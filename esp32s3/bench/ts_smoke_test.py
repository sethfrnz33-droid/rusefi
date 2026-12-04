"""Physical R11 TCP smoke test; run after joining rusEFI-S3."""
import socket, struct, zlib
def rx(s,n):
    b=b''
    while len(b)<n:
        x=s.recv(n-len(b))
        if not x: raise EOFError("peer closed")
        b+=x
    return b
def request(s,p,bad=False):
    crc=zlib.crc32(p) ^ int(bad)
    s.sendall(struct.pack(">H",len(p))+p+struct.pack(">I",crc))
    n=struct.unpack(">H",rx(s,2))[0]
    body=rx(s,n)
    assert struct.unpack(">I",rx(s,4))[0]==zlib.crc32(body)
    return body
with socket.create_connection(("192.168.4.1",29001),timeout=5) as s:
    assert request(s,b"S")==b"\0rusEFI ESP32-S3 R11 bench\0"
    assert request(s,b"R"+struct.pack("<HHH",0,0,4))==b"\0"+struct.pack("<I",11)
    assert request(s,b"k"+struct.pack("<HHH",0,0,4))==b"\0"+struct.pack(">I",zlib.crc32(struct.pack("<I",11)))
    assert request(s,b"O",True)==b"\x82"
    assert request(s,b"O"+struct.pack("<HH",52,1))==b"\x84"
    assert request(s,b"C"+b"\0"*8)==b"\x83"
    a=request(s,b"O"+struct.pack("<HH",0,52))
    assert a[0]==0 and len(a)==53
    fields=struct.unpack("<13I",a[1:])
    print(dict(zip(("seconds","synthetic_rpm","assertions","callbacks","late_ticks","internal_bytes","psram_bytes","stage","requests","injector_checks","pulse_us","stress_events","stress_late_ticks"),fields)))
    assert fields[7]==6 and fields[2]>0 and fields[3]==300 and fields[9]==2760 and fields[10]==2800 and fields[11]==8000
    print("R11 TCP smoke test PASS")
