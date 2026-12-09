from pathlib import Path
from collections import defaultdict
from statistics import median
root=Path(__file__).resolve().parent
vals=defaultdict(list);live=defaultdict(int);checks=defaultdict(set);full=defaultdict(set);details=defaultdict(dict)
for phase in ['all','repeat2','repeat3','counts']:
 for row in (root/f'panel-{phase}.log').read_text().splitlines():
  z=row.split()
  i=int(z[0]);m=z[z.index('mode')+1];d=dict(zip(z[5::2],z[6::2]))
  checks[i].add((d['boards'],d['scored'],d['best_scored'],d['ties'],d['checksum_scored']));assert int(d['boards'])==int(d['scored'])==20736
  if m.startswith('cols'):assert int(d['classes'])==144
  if phase=='counts':live[i,m]=int(d['live'])
  else: vals[i,m].append(float(d['total_s']))
  if phase=='all':full[i].add(m)
  if m=='directfast':details[i]=d
assert len(checks)==12 and all(len(s)==1 for s in checks.values()) and all(len(s)==8 for s in full.values())
print('index best ties checksum direct_s middle_s outer_s outer/middle_time outer/middle_prefixes')
pairs=[];prefixes=[];directs=[];allt=defaultdict(float);winc=defaultdict(int)
for i in range(12):
 z=[(median(vals[i,m]),m)for m in full[i] if m.startswith('cols')];winc[min(z)[1]]+=1
 for t,m in z:allt[m]+=t
 assert len(vals[i,'cols12'])==len(vals[i,'cols03'])==3
 t,v,d=median(vals[i,'cols12']),median(vals[i,'cols03']),vals[i,'directfast'][0]
 r=v/t;pr=live[i,'cols03']/live[i,'cols12'];pairs.append(r);prefixes.append(pr);directs.append(d/t)
 j=details[i];print(i,j['best_scored'],j['ties'],j['checksum_scored'],round(d,4),round(t,4),round(v,4),round(r,3),round(pr,3))
print('outside/middle median_time_ratio',median(pairs),'range',min(pairs),max(pairs),'wins',sum(x>1 for x in pairs))
print('outside/middle median_prefix_ratio',median(prefixes),'range',min(prefixes),max(prefixes),'wins',sum(x>1 for x in prefixes))
print('scalar/middle median_time_ratio',median(directs))
print('time ratios of sums for the full panel',allt['cols03']/allt['cols12'])
print('argmin among six (center and outer median of 3, other four one run)',dict(winc))
