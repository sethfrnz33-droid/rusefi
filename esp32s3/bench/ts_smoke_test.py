"""Physical R12 TCP smoke test; run after joining rusEFI-S3."""
import socket, struct, zlib, time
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
    assert request(s,b"S")==b"\0rusEFI ESP32-S3 R12 bench\0"
    assert request(s,b"R"+struct.pack("<HHH",0,0,4))==b"\0"+struct.pack("<I",12)
    assert request(s,b"k"+struct.pack("<HHH",0,0,4))==b"\0"+struct.pack(">I",zlib.crc32(struct.pack("<I",12)))
    assert request(s,b"O",True)==b"\x82"
    assert request(s,b"O"+struct.pack("<HH",80,1))==b"\x84"
    assert request(s,b"C"+b"\0"*8)==b"\x83"
    deadline=time.monotonic()+100
    next_poll=time.monotonic()
    s.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
    while time.monotonic()<deadline:
        a=request(s,b"O"+struct.pack("<HH",0,80))
        assert a[0]==0 and len(a)==81
        fields=struct.unpack("<20I",a[1:])
        if fields[7]==8:break
        next_poll+=0.01
        now=time.monotonic()
        if next_poll<now:next_poll=now
        time.sleep(max(0,next_poll-now))
    print(fields)
    assert fields[7]==8 and fields[3]==300 and fields[9]==2760 and fields[10]==2800 and fields[11]==8000 and fields[13]==192000 and fields[17]>0 and fields[18]>0
    print("R12 TCP smoke test PASS; continuous max us =",fields[14]/4)
