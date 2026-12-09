#!/usr/bin/env python3
"""Interleaved repeat of exact completion versus the two promising forced filters."""
import argparse,itertools,json,pathlib,random,statistics,subprocess
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--report',type=pathlib.Path,required=True)
p.add_argument('--leaf-report',type=pathlib.Path,required=True)
p.add_argument('--dictionary',type=pathlib.Path,required=True)
p.add_argument('--binary',type=pathlib.Path,required=True)
p.add_argument('--output',type=pathlib.Path,required=True)
p.add_argument('--trials',type=int,default=3)
p.add_argument('--repeats',type=int,default=3)
a=p.parse_args(); r=json.loads(a.report.read_text()); leaf=json.loads(a.leaf_report.read_text())
ids=leaf['sample_indices']; patterns=[r['samples'][i]['pattern'] for i in ids]
boards=[]
for pattern in patterns:
 for letters in itertools.product('abcdefghijklmnopqrstuvwxyz',repeat=2):
  it=iter(letters); boards.append(''.join(next(it) if c=='.' else c for c in pattern))
variants={v['name']:v for v in r['variants']}; initial={v['name']:v for v in leaf['variants']}
threshold=r['threshold']; rng=random.Random(451800)
def run(command,data,extra=()):
 x=subprocess.run([str(a.binary.resolve()),command,str(a.dictionary.resolve()),'--stdin','--repeat',str(a.repeats),'--threshold',str(threshold),*extra],input='\n'.join(data)+'\n',capture_output=True,text=True,check=True)
 return json.loads(x.stdout)
out={'seed':451800,'trials':[]}
for trial in range(a.trials):
 order=['exact','patterns-4-forced','patterns-5-forced']; rng.shuffle(order)
 for name in order:
  if name=='exact':
   t=run('bench',boards)
   assert t['checksum']*leaf['exact_timing']['repeat']==leaf['exact_timing']['checksum']*a.repeats
   record={'trial':trial,'name':name,'seconds_per_corpus':t['seconds']/a.repeats,'exact_timing':t}
  else:
   v=variants[name]; vals=[v['bounds'][i] for i in ids]; k=str(v['timing']['window'])
   t=run('bench-bound',patterns,['--method','patterns','--window',k,'--force'])
   assert t['checksum']==sum(vals)*a.repeats
   remaining=[j for j,v in enumerate(vals) if v>threshold]
   rest=[b for j in remaining for b in boards[j*676:(j+1)*676]]
   tail=run('bench',rest)
   expected=initial[name]['exact_survivor_timing']
   assert tail['checksum']*expected['repeat']==expected['checksum']*a.repeats
   record={'trial':trial,'name':name,'seconds_per_corpus':(t['seconds']+tail['seconds'])/a.repeats,'filter_timing':t,'exact_timing':tail}
  out['trials'].append(record); a.output.write_text(json.dumps(out,indent=2)+'\n'); print(json.dumps(record),flush=True)
out['median_seconds_per_corpus']={name:statistics.median(x['seconds_per_corpus'] for x in out['trials'] if x['name']==name) for name in order}
a.output.write_text(json.dumps(out,indent=2)+'\n'); print(json.dumps(out['median_seconds_per_corpus']),flush=True)
