"""Check disjoint inventory coverage, input hashes, shard counters, hits and output hashes.

Run from the archive root after regenerating the full census and remaining families:
    python3 proof/audit.py all34.txt remaining-groups.txt proof
Knowing the identity of all work items is separate from trusting the two search kernels.
Replay the C++ searches to check their geometric exclusions.
"""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path

SHARDS = 256

def parse_output(path):
    data = path.read_bytes()
    hits = []
    counters = None
    for line in data.decode('ascii').splitlines():
        fields = line.split()
        if fields[:1] == ['hit']:
            hits.append(fields)
        elif fields[:1] in (['bags'], ['families']):
            assert counters is None, path
            counters = dict(zip(fields[::2], fields[1::2]))
    assert counters is not None, path
    assert int(counters['hits']) == len(hits), path
    return counters, hits, sha256(data).hexdigest()

def run(census, grouped, directory, record):
    head_ids = {int(s) for s in (directory / 'head_ids.txt').read_text().split()}
    assert len(head_ids) == 50 and all(0 <= i < SHARDS for i in head_ids)
    head_n, tail_n, tail_g = Counter(), Counter(), Counter()
    HH = [sha256() for _ in range(SHARDS)]
    TH = [sha256() for _ in range(SHARDS)]
    todo = {}
    with census.open('rb') as source:
        for i, line in enumerate(source):
            j = i % SHARDS
            if j in head_ids:
                head_n[j] += 1
                HH[j].update(line)
            else:
                bag, score = line.split()
                assert bag not in todo
                todo[bag] = int(score)
    expected = len(todo) + sum(head_n.values())
    assert expected == 3556076
    with grouped.open('rb') as source:
        for i, line in enumerate(source):
            j = i % SHARDS
            TH[j].update(line)
            tail_g[j] += 1
            stem, *opts = line.split()
            assert 1 <= len(opts) <= 4
            for opt in opts:
                letter, value = opt.split(b':')
                if letter == b'-':
                    assert len(opts) == 1
                    bag = stem
                else:
                    assert len(letter) == 1 and letter not in stem
                    bag = bytes(sorted(stem + letter))
                assert todo.pop(bag) == int(value), (bag, j)
                tail_n[j] += 1
    assert not todo
    manifest, totals, all_hits = [], Counter(), []
    for stage, ids in [('head', sorted(head_ids)), ('tail', range(SHARDS))]:
        for j in ids:
            counts, hits, output_hash = parse_output(directory / stage / f'{j:03}.out')
            n = head_n[j] if stage == 'head' else tail_n[j]
            assert int(counts['bags']) == n
            if stage == 'tail':
                assert int(counts['families']) == tail_g[j]
            digest = (HH if stage == 'head' else TH)[j].hexdigest()
            manifest.append(f'{stage}/{j:03} {n} {digest} {output_hash}')
            totals['bags'] += n
            totals['nodes'] += int(counts['nodes'])
            totals['exact allocations'] += int(counts.get('exactclasses', counts.get('verified', '0')))
            all_hits.extend(hits)
    assert totals['bags'] == expected
    output = '\n'.join(manifest) + '\n'
    fn = directory / 'shard_hashes.txt'
    if record:
        fn.write_text(output)
    else:
        assert fn.read_text() == output
    print('covered', dict(totals))
    print('first engine', sum(head_n.values()), 'second engine', sum(tail_n.values()))
    for hit in all_hits: print(*hit)
    print('emitted records', len(all_hits))
    print('coverage and shard hash checks passed')

if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('census', type=Path)
    ap.add_argument('grouped', type=Path)
    ap.add_argument('directory', type=Path)
    ap.add_argument('--record', action='store_true')
    args = ap.parse_args()
    run(args.census, args.grouped, args.directory, args.record)
