# Upstream benchmark
danvk/hybrid-boggle tree 0c53977ac3cfc7513d870d8afd5ab78a6e44565f.
Each C++ and Python source file used was fetched by its immutable Git blob ID
and verified against its SHA-1. The sources were unmodified. We used GCC
14.2.0, -O3 -march=native, C++20, Python 3.12, pybind11 2.13.6, and the
upstream build flags; assertions enabled. Hardware was one pinned virtual CPU
(reporting AMD EPYC 9V74). Timing covers launch, reading the full ENABLE2K
dictionary, search, per-class logging and shutdown. Compilation is excluded for
both programs. GNU/Linux wait4 ru_maxrss units are KiB.

For a standard clone with dependencies installed, use upstream build.sh followed by

    taskset -c 7 python -m boggle.break_all 'aeiosuy bcdfghjklmnpqrtvwxz' 545 --size 33 --dictionary /path/to/enable2k.txt --random_seed 17

The benchmark harness supplies two import shims (disabled progress bar, unused
Google Cloud Storage) and otherwise executes that CLI verbatim. Since Poetry is
unavailable locally, we used the equivalent build command:

    c++ -Wall -std=c++20 -shared -fPIC -march=native -Wno-sign-compare -Wshadow -Werror -O3 -isystem include -isystem "$(python -c 'import sysconfig; print(sysconfig.get_path("include"))')" cpp/cpp_boggle.cc cpp/trie.cc cpp/arena.cc cpp/eval_node.cc cpp/symmetry.cc -o "cpp_boggle$(python3-config --extension-suffix)"

The --random_seed setting only controls the permutation of the board-class IDs.
The --size 33 partition is the upstream README's example. Threshold 545 is
inclusive, with the default hybrid breaker and switchover. Each execution
visits 512 possible binary class patterns, eliminates symmetric duplicates and
breaks 102 canonical patterns. Each reported a single 545-point board,
perlatdes (up to symmetry). GNU/Linux subprocess and wait4 results are in
measures.txt (run number, exit code, wall seconds, user CPU seconds, system
CPU seconds, peak RSS in KiB). The triple-run driver was invoked as

    taskset -c 7 python repetitions.py

The full-CLI wall times on the standard 3x3 partition in repetition order were
90.405, 101.970, and 93.093 s (median 93.093). Peak RSS was respectively
363644, 363232, and 363272 KiB. The output and non-time search metrics agreed.
Stderr progress display was disabled in all runs.

A fourth single-process run used the 3x4 README's class system on 3x3 and
otherwise the same arguments with --random_seed 17, pinned to CPU 6:

    taskset -c 6 python -m boggle.break_all 'aeijou bcdfgmpqvwxz hklnrsty, corner:aeiosuy bcdfghjklmnpqrtvwxz' 545 --size 33 --dictionary /path/to/enable2k.txt --random_seed 17

This ablation visited 639 canonical classes out of 3888 patterns, returned
exactly one 545-point board (perlatdes), and took 110.559 s external wall
time, 105.382 s user, 4.949 s system, and 209232 KiB peak RSS.
