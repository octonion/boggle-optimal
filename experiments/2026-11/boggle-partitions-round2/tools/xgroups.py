"""Cover all census survivors containing X. Prefer to keep X in the common stem."""
from collections import defaultdict
from families import RANK
from pack import candidates
import random,sys
from pathlib import Path
allbags=defaultdict(list)
for line in open(sys.argv[1]):
    bag,s=line.split()
    if 'x' not in bag:continue
    cs=candidates(bag)
    stem,a=max((p for p in cs if p[1]!='x'),key=lambda p:RANK.index(p[1]),default=(bag,'-'))
    allbags[stem].append(a+':'+s)
sample=set(random.Random(26987).sample(sorted(allbags),256))
with open('xsample.txt','w') as f,open('x-all.txt','w') as allfile:
    for stem,options in sorted(allbags.items()):
        print(stem,*options,file=allfile)
        if stem in sample:print(stem,*options,file=f)
print('families',len(allbags),'bags',sum(map(len,allbags.values())))
