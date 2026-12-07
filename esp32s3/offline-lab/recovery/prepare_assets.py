#!/usr/bin/env python3
"""Prepare the R79 Git asset tree from the user's existing archive downloads."""
import argparse, hashlib, json, pathlib, shutil, tempfile
from chunks import pack, safe
P = pathlib.Path
HERE = P(__file__).resolve().parent

def digest(path):
    h=hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda:f.read(1024*1024),b''):
            h.update(block)
    return h.hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--assets',type=P,required=True,action='append',help='Existing directory of original archives; repeat if needed')
    p.add_argument('--repo',type=P,required=True,help='Checkout of esp32s3-offline-assets')
    a=p.parse_args()
    manifest=json.loads((HERE/'expected-assets.json').read_text())
    target=a.repo.resolve()/'esp32s3/offline-lab/recovery/chunks'
    if not target.parent.is_dir() or target.exists():
        p.error('Recovery directory missing or chunks already exists; refusing to overwrite')
    sources=[]; missing=[]
    for item in manifest['files']:
        name=safe(item['name'])
        candidates=[d/name for d in [HERE,*a.assets]]
        found=next((f for f in candidates if f.is_file() and f.stat().st_size==item['bytes'] and digest(f)==item['sha256']),None)
        if found is None: missing.append(name)
        else: sources.append(found)
    if missing:
        p.error('Missing or hash-mismatched original archives:\n'+'\n'.join(missing))
    with tempfile.TemporaryDirectory(prefix='r79-stage-',dir=target.parent) as tmp:
        staged=P(tmp)/'chunks'
        pack(sources,staged)
        if json.loads((staged/'manifest.json').read_text())!=manifest:
            raise RuntimeError('Packed manifest does not match expected assets')
        # Copy the exact original manifest bytes, including LF on Windows.
        shutil.copyfile(HERE/'expected-assets.json',staged/'manifest.json')
        staged.rename(target)
    print(f'PASS: {len(sources)} files, {sum(x["chunks"] for x in manifest["files"])} chunks prepared in {target}')
    print('Review redistribution terms, then git add esp32s3/offline-lab/recovery/chunks and commit/push.')
if __name__=='__main__': main()
