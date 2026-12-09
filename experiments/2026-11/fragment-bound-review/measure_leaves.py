#!/usr/bin/env python3
"""Compare fragment filters with exact completion of the saved one-blank cases."""
import argparse
import itertools
import json
import pathlib
import subprocess
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--report',type=pathlib.Path,required=True)
p.add_argument('--dictionary',type=pathlib.Path,required=True)
p.add_argument('--binary',type=pathlib.Path,required=True)
p.add_argument('--repeats',type=int,default=5)
p.add_argument('--output',type=pathlib.Path,required=True)
p.add_argument('--blanks',type=int,choices=[1,2],default=1)
p.add_argument('--cascade',action='store_true')
a=p.parse_args()
r=json.loads(a.report.read_text())
indices=[i for i,s in enumerate(r['samples']) if s['fixed']==16-a.blanks]
patterns=[r['samples'][i]['pattern'] for i in indices]
boards=[]
for pattern in patterns:
    for letters in itertools.product('abcdefghijklmnopqrstuvwxyz',repeat=a.blanks):
        it=iter(letters)
        boards.append(''.join(next(it) if c=='.' else c for c in pattern))
width=26**a.blanks
def run(command,data,options):
    x=subprocess.run([str(a.binary.resolve()),command,str(a.dictionary.resolve()),'--stdin',*options],
        input='\n'.join(data)+'\n',text=True,capture_output=True,check=True)
    return x.stdout
scores=[int(s.rsplit(' ',1)[1]) for s in run('score',boards,[]).splitlines()]
maxima=[max(scores[i:i+width]) for i in range(0,len(scores),width)]
options=['--repeat',str(a.repeats),'--threshold',str(r['threshold'])]
exact_timing=json.loads(run('bench',boards,options))
assert exact_timing['checksum']==sum(scores)*a.repeats
out={'blanks':a.blanks,'sample_indices':indices,'exact_maxima':maxima,'exact_pruned':sum(x<=r['threshold'] for x in maxima),
     'exact_timing':exact_timing,'variants':[]}
a.output.write_text(json.dumps(out,indent=2)+'\n')
print(json.dumps({'exact_pruned':out['exact_pruned'],'parents':len(indices),'exact_timing':exact_timing}),flush=True)
for v in r['variants']:
    if v['name']=='inventory': continue
    window=v['timing']['window']; force=v['timing']['force']
    extra=['--method','patterns','--window',str(window)]+(['--force'] if force else [])
    t=json.loads(run('bench-bound',patterns,options+extra))
    values=[v['bounds'][i] for i in indices]
    assert t['checksum']==sum(values)*a.repeats
    assert all(x<=y for x,y in zip(maxima,values))
    record={'name':v['name'],'timing':t,'pruned':sum(x<=r['threshold'] for x in values)}
    if a.cascade:
        remaining=[j for j,v in enumerate(values) if v>r['threshold']]
        rest=[board for j in remaining for board in boards[j*width:(j+1)*width]]
        tail=json.loads(run('bench',rest,options)) if rest else {'seconds':0}
        if rest: assert tail['checksum']==sum(scores[j*width+k] for j in remaining for k in range(width))*a.repeats
        record['exact_survivor_timing']=tail
        record['cascade_seconds']=t['seconds']+tail['seconds']
    out['variants'].append(record)
    a.output.write_text(json.dumps(out,indent=2)+'\n')
    print(json.dumps(record),flush=True)
