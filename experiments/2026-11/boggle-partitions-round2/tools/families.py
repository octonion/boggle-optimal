"""Each output row gives an (N-1)-tile stem and the candidate for its last tile.
A label absent from the stem occurs exactly once on the completed board."""
import sys, random, collections
from pathlib import Path

RANK = 'esatirnoldugchmpbyfkwvxzjq'
def split(bag):
    singleton = [a for i,a in enumerate(bag) if (i==0 or a!=bag[i-1]) and (i==len(bag)-1 or a!=bag[i+1])]
    if not singleton: return bag, '-'
    last = max(singleton, key=RANK.index)
    return bag.replace(last, ''), last

def main():
    source, dest, n=sys.argv[1],Path(sys.argv[2]),int(sys.argv[3])
    counts=collections.Counter()
    for line in open(source):
        bag,val=line.split()
        stem,_=split(bag)
        counts[stem]+=1
    rng=random.Random(354522)
    keys=sorted(counts)
    if n==9: selection=set(keys);train=set()
    else:
        sampled=rng.sample(keys,512)
        train=set(sampled[:128]);selection=set(sampled[128:])
    print(n,len(counts),sum(counts.values()),sorted(collections.Counter(counts.values()).items()), flush=True)
    files={(a,b):open(dest/f'{a}{n}-{b}.txt','w') for a in ['groups','bags'] for b in ['train','test']}
    groups={}
    for line in open(source):
        bag,val=line.split()
        stem,c=split(bag)
        if stem not in selection and stem not in train:continue
        group='train' if stem in train else 'test'
        files['bags',group].write(line)
        groups.setdefault(stem,[]).append((c,val))
    for stem, options in sorted(groups.items()):
        print(stem,*(x+':'+v for x,v in sorted(options)), file=files['groups','train' if stem in train else 'test'])
    for f in files.values():f.close()
if __name__=='__main__': main()
