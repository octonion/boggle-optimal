"""Sample whole ten-tile cores, then retain every surviving 12-tile inventory attached to each."""
from collections import defaultdict
from families import RANK
import random,sys
def core(b):
    single=[x for i,x in enumerate(b) if (i==0 or x!=b[i-1]) and (i+1==len(b) or x!=b[i+1])]
    for x in sorted(single,key=RANK.index,reverse=True)[:2]: b=b.replace(x,'')
    return b
src=sys.argv[1]
cores=set()
for l in open(src):cores.add(core(l.split()[0]))
draw=random.Random(221187).sample(sorted(cores),192)
sets=[set(draw[:64]),set(draw[64:])]
files=[open('two-train.txt','w'),open('two-test.txt','w')]
for l in open(src):
    key=core(l.split()[0])
    for keep,f in zip(sets,files):
        if key in keep:f.write(l)
for f in files:f.close()
print('distinct cores',len(cores))
