#!/usr/bin/env python3
"""Inventory unresolved references in native controller objects (not a link test)."""
import argparse,collections,json,subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--nm',required=True,type=Path)
p.add_argument('--objects',required=True,type=Path,nargs='+')
p.add_argument('--output',required=True,type=Path)
a=p.parse_args()
files={}
for directory in a.objects:
    for obj in sorted(directory.glob('*.o')):
        if obj.name in files: raise RuntimeError(f'duplicate object: {obj.name}')
        files[obj.name]=obj
if not files: raise RuntimeError('No objects')
definitions=collections.defaultdict(set); references=collections.defaultdict(set); empty=[]
for name,obj in files.items():
    syms=subprocess.check_output([str(a.nm),'-g','-P',str(obj)],text=True)
    own=0
    for line in syms.splitlines():
        fields=line.split()
        if len(fields)<2:continue
        sym,kind=fields[:2]
        if kind=='U':references[sym].add(name)
        elif kind in {'T','D','B','R','S','G','C','V','W','A','u','i'}:
            definitions[sym].add(name);own+=1
    if own==0:empty.append(name)
missing={sym:sorted(names) for sym,names in references.items() if sym not in definitions}
result={'scope':'global symbol inventory only; missing symbols may be defined by SDK, non-controller sources, generated code or archives; no linkage or behavior asserted','objects':len(files),'objects_without_global_definitions':empty,'distinct_defined_symbols':len(definitions),'distinct_strong_undefined_symbols':len(references),'unresolved_within_set':len(missing),'missing':dict(sorted(missing.items(),key=lambda x:(-len(x[1]),x[0])))}
a.output.write_text(json.dumps(result,indent=2)+'\n')
print({k:v for k,v in result.items() if k not in ('missing','objects_without_global_definitions')});print('objects without globals:',len(empty));print('top referenced:',[(k,len(v)) for k,v in list(result['missing'].items())[:25]])
