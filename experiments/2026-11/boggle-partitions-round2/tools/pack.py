"""Assign inventories to one-choice stems using priority, capped groups or star cover."""
from collections import defaultdict
import argparse,random,heapq
from pathlib import Path
from families import RANK

def candidates(b):
    return [(b[:i]+b[i+1:],a) for i,a in enumerate(b) if (i==0 or a!=b[i-1]) and (i+1==len(b) or a!=b[i+1])]
def write_groups(data, filename, policy, cap):
    assignment=defaultdict(list); choices=[candidates(b) or [(b,'-')] for b,s in data]
    if policy=='greedy':
        options=defaultdict(list)
        for i,c in enumerate(choices):
            for stem,letter in c:options[stem].append(i)
        counts={s:len(inds) for s,inds in options.items()}
        queue=[(-n,s) for s,n in counts.items()];heapq.heapify(queue)
        used=set()
        while queue:
            neg,stem=heapq.heappop(queue)
            if neg!=-counts[stem]:continue
            for i in options[stem]:
                if i in used:continue
                used.add(i);bag,score=data[i]
                for sub,letter in choices[i]:
                    counts[sub]-=1
                    if counts[sub]:heapq.heappush(queue,(-counts[sub],sub))
                    if sub==stem:assignment[sub].append((letter,score))
    else:
        pick=max if policy=='rare' else min
        for cs,(b,s) in zip(choices,data):
            stem,a=pick(cs,key=lambda v:RANK.find(v[1]));assignment[stem].append((a,s))
    with open(filename,'w') as f:
        for stem,options in sorted(assignment.items()):
            options.sort(key=lambda t:(-int(t[1]),t[0]))
            for i in range(0,len(options),cap):
                print(stem,*(a+':'+s for a,s in options[i:i+cap]),file=f)
    return len(assignment)
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('source');ap.add_argument('out');ap.add_argument('policy',choices=['rare','common','greedy']);ap.add_argument('--cap',type=int,default=26)
    a=ap.parse_args();print(write_groups([l.split() for l in open(a.source)],a.out,a.policy,a.cap))
