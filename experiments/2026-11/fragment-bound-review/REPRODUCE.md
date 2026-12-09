# Reproduce this review

The repository patch targets PR #2 head `31ad52e53ebd15ca5c3614f2fc68e1f4877c7daf`.
No commit, push, PR comment, or merge was performed. Production edits are only in
`src/pattern_bound.hpp` and `src/main.cpp`; tests, benchmark scripts, warning flags,
and CI configuration are unchanged.

## Patch

In a clean checkout of that head:

```sh
git apply --check /path/to/boggle-optimal-pr2-fix.patch
git apply /path/to/boggle-optimal-pr2-fix.patch
```

`01-checked-fragment-write.patch` and `02-clang-unused-fields.patch` are the two
independent parts of the combined patch; apply either those two or the combined
patch, not both forms.

## Compiler matrix

Use a clean build for each compiler to avoid reusing binaries built with other flags:

```sh
make clean
make test CXX=g++-15 CXXFLAGS='-O3 -std=c++17 -Wall -Wextra -Wpedantic -Werror'
make clean
make test CXX=g++-14 CXXFLAGS='-O3 -std=c++17 -Wall -Wextra -Wpedantic -Werror'
make clean
make test CXX=clang++-21 CXXFLAGS='-O3 -std=c++17 -Wall -Wextra -Wpedantic -Werror'
make clean
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 make test CXX=clang++-21 CXXFLAGS='-O1 -g -std=c++17 -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all'
```

The review used isolated build directories for these four configurations.
`detect_leaks=0` was necessary in this traced execution environment, where
LeakSanitizer fails before useful test completion. Enable leak detection on an
untraced host. ASan and UBSan remained enabled with their default checks; UBSan
errors were fatal. The failed leak-detection attempt is recorded separately.

## Pinned dictionary and existing benchmark

Build the production patch with GCC 15 and the optimized flags above. Then:

```sh
python3 tools/fetch_enable2k.py
python3 tools/benchmark_bounds.py data/enable2k.txt --binary ./boggle-optimal --samples 64 --windows 4 5 6 --repeats 5 --expect-score 3625 --output /path/to/review/bounds-gcc15.json
```

The unchanged benchmark records every sampled pattern, every bound, binary and
dictionary SHA-256, seed, CPU/platform, query/setup timing, and table/workspace
sizes. Seed is 451800; the threshold is 3625; incumbent restrictions at 15 fixed
cells have only 16 unique masks, so there are 1,104 patterns, not 1,152.

## Diagnostic control (not a proposed repository change)

Copy the patched source into a separate experimental checkout. Apply
`inventory-control-experiment.patch` there and build it with the same GCC 15 flags.
This disables fragment matching in `PatternBound::bound` and leaves its sparse
inventory calculation. Do not use `--force` with this control. It deliberately
retains table construction so that the query representation stays comparable;
its setup/memory are not a model for a standalone optimized inventory engine.
The analysis script asserts that all 1,104 control values equal the unmodified
inventory baseline before using its timing. This patch must not be applied to
the proposed production fix.

With the review scripts in a directory named `review`, run from the repo root
(adjust paths to the saved reports and control executable):

```sh
python3 review/measure_stages.py --report review/bounds-gcc15.json --dictionary data/enable2k.txt --binary ./boggle-optimal --control-binary /path/to/control/boggle-optimal --repeats 3 --output review/stage-costs.json
python3 review/measure_leaves.py --report review/bounds-gcc15.json --dictionary data/enable2k.txt --binary ./boggle-optimal --repeats 5 --output review/leaf-costs.json
python3 review/measure_leaves.py --report review/bounds-gcc15.json --dictionary data/enable2k.txt --binary ./boggle-optimal --repeats 3 --blanks 2 --cascade --output review/two-blank-costs.json
python3 review/repeat_two_blank.py --report review/bounds-gcc15.json --leaf-report review/two-blank-costs.json --dictionary data/enable2k.txt --binary ./boggle-optimal --output review/two-blank-repeated.json
```

`measure_stages.py` uses the exact saved survivor sets and verifies checksums.
`measure_leaves.py` scores all 26 or 676 completions of each selected parent,
checks every bound against the exact maximum, and optionally measures a filter
followed by exact evaluation of its survivors. The repeated two-blank check uses
three randomized method orders, three repetitions per timed call, and verifies
all checksums against the initial run. Times exclude dictionary loading,
process startup, table construction, and Python aggregation of exact maxima.
The C++ timed scoring loop already computes a checksum and threshold count;
a native completion evaluator would additionally aggregate each parent's maximum.

These are single-thread measurements on a virtual AMD EPYC 9V74 environment,
not on the user's 5950X or Xeon Phi. They are not a complete-search benchmark or
a comparison with Vanderkam's prover. Hardware timing has run-to-run variation;
retain the raw JSON and compiler flags when comparing machines.
