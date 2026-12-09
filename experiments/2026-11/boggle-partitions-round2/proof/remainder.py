"""Reproduce the exact division of the 3x4 census between the two search kernels."""
from pathlib import Path
from sys import argv
head = set(map(int, Path(argv[2]).read_text().split()))
with open(argv[1], 'rb') as src, open(argv[3], 'wb') as dst:
    for i, line in enumerate(src):
        if i % 256 not in head:
            dst.write(line)
