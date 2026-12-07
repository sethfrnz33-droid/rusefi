#!/usr/bin/env python3
"""Pack/restore Git-friendly, independently verified text chunks (no LFS)."""
import argparse, base64, hashlib, json, pathlib, re
P=pathlib.Path
CHUNK=192*1024

def hash_bytes(data): return hashlib.sha256(data).hexdigest()
def safe(name):
    p=P(name)
    if p.name!=name or name in ('.','..') or not re.fullmatch(r'[A-Za-z0-9_.+-]+',name): raise ValueError(name)
    return name

def pack(inputs, root):
    root.mkdir(parents=True,exist_ok=False); files=[]; seen=set()
    for src in sorted(inputs,key=lambda p:p.name):
        name=safe(src.name)
        if name in seen: raise ValueError('duplicate '+name)
        seen.add(name); folder=root/name; folder.mkdir(); digest=hashlib.sha256(); chunks=[]; size=0
        with src.open('rb') as f:
            while data:=f.read(CHUNK):
                part=f'{len(chunks):06d}.b64'; (folder/part).write_bytes(base64.encodebytes(data));digest.update(data);size+=len(data)
                chunks.append({'file':part,'bytes':len(data),'sha256':hash_bytes(data)})
        (folder/'manifest.json').write_text(json.dumps({'name':name,'bytes':size,'sha256':digest.hexdigest(),'chunks':chunks},indent=2)+'\n')
        files.append({'name':name,'bytes':size,'sha256':digest.hexdigest(),'chunks':len(chunks)})
    (root/'manifest.json').write_text(json.dumps({'format':1,'raw_chunk_bytes':CHUNK,'files':files},indent=2)+'\n')
    return files

def restore(root,out):
    top=json.loads((root/'manifest.json').read_text()); assert top['format']==1 and top['raw_chunk_bytes']==CHUNK
    out.mkdir(parents=True,exist_ok=True)
    for item in top['files']:
        name=safe(item['name']); folder=root/name; m=json.loads((folder/'manifest.json').read_text())
        assert all(m[k]==item[k] for k in ('name','bytes','sha256')) and len(m['chunks'])==item['chunks']
        dst=out/name; tmp=out/(name+'.partial'); assert not dst.exists() and not tmp.exists(),name
        digest=hashlib.sha256(); size=0
        try:
            with tmp.open('xb') as f:
                for i,c in enumerate(m['chunks']):
                    assert c['file']==f'{i:06d}.b64'
                    text=(folder/c['file']).read_bytes(); assert len(text)<=265594
                    data=base64.b64decode(b''.join(text.split()),validate=True)
                    assert len(data)==c['bytes']<=CHUNK and hash_bytes(data)==c['sha256'],c['file']
                    f.write(data);digest.update(data);size+=len(data)
                assert size==m['bytes'] and digest.hexdigest()==m['sha256'],name
            tmp.rename(dst)
        except BaseException:
            tmp.unlink(missing_ok=True);raise
    return top['files']

def main():
    p=argparse.ArgumentParser(description=__doc__); sub=p.add_subparsers(dest='command',required=True)
    a=sub.add_parser('pack');a.add_argument('root',type=P);a.add_argument('inputs',type=P,nargs='+')
    a=sub.add_parser('restore');a.add_argument('root',type=P);a.add_argument('out',type=P)
    a=p.parse_args();files=pack(a.inputs,a.root) if a.command=='pack' else restore(a.root,a.out)
    print(json.dumps({'files':len(files),'bytes':sum(x['bytes'] for x in files),'chunks':sum(x['chunks'] for x in files)}))
if __name__=='__main__':main()
