"""Verify that no shift using only three individual edge counts can certify 545.

Run: python3 verify_minimal.py DICTIONARY min3cert.txt
Every row of the certificate lists two boards for the vowel subproblem and
two for the consonant subproblem. Repetition is allowed. Divide all row
totals by two to obtain expectations of equally weighted distributions.
"""
from functools import cache
from itertools import combinations, combinations_with_replacement
from pathlib import Path
import sys

dictionary = set(Path(sys.argv[1]).read_text().split())
bag = "adeelprst"
features = list(combinations_with_replacement(sorted(set(bag)), 2))
neighbors = [[j for j in range(9) if
              max(abs(i//3-j//3),abs(i%3-j%3)) == 1] for i in range(9)]

@cache
def evaluate(board):
    assert "".join(sorted(board)) == bag
    edges = [0] * len(features)
    for i in range(9):
        for j in neighbors[i]:
            if i < j:
                pair = tuple(sorted((board[i], board[j])))
                edges[features.index(pair)] += 1
    words = set()

    def visit(i, used, prefix):
        prefix += board[i]
        if len(prefix) >= 3 and prefix in dictionary:
            words.add(prefix)
        used |= 1 << i
        for j in neighbors[i]:
            if not used >> j & 1:
                visit(j, used, prefix)

    for i in range(9):
        visit(i, 0, "")
    VC = [0, 0]
    for w in words:
        score = (1, 2, 3, 5, 11)[max(0, min(4, len(w)-4))]
        VC[w[0] not in "aeiou"] += score
    return edges, VC

covered = set()
for row in Path(sys.argv[2]).read_text().splitlines():
    a,b,c,d = [evaluate(w) for w in row.split()]
    assert a[1][0]+b[1][0]+c[1][1]+d[1][1] >= 2*546
    unchanged = [j for j in range(len(features)) if
                 a[0][j]+b[0][j] == c[0][j]+d[0][j]]
    covered.update(combinations(unchanged, 3))
expected = set(combinations(range(len(features)), 3))
assert covered == expected
print(f"All {len(expected)} possible three-feature supports have lower bound >= 546.")
