"""Partition the choices for one stem into blocks under several deterministic policies."""
import random,sys
source,out,style,cap=sys.argv[1:]
cap=int(cap); rng=random.Random(22354)
with open(out,'w') as f:
    for line in open(source):
        stem,*opts=line.split()
        opts.sort(key=lambda x:(-int(x[2:]),x[0]))
        if style=='alpha': opts.sort()
        elif style=='random': rng.shuffle(opts)
        elif style=='mixed': opts=[x for pair in zip(opts[:(len(opts)+1)//2],reversed(opts[(len(opts)+1)//2:])) for x in pair]+([opts[len(opts)//2]] if len(opts)%2 else [])
        elif style!='score':raise ValueError(style)
        for i in range(0,len(opts),cap):print(stem,*opts[i:i+cap],file=f)
