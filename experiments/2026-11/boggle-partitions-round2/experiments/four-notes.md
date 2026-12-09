# Fixed 4x4 column-neighborhood experiment

The four columns respectively use LPST, AEEI, NRRT and EGSS. Their 24, 12, 12 and 12 distinct permutations yield 41,472 oriented layouts. The benchmark solves the entire neighborhood without symmetry reduction using ENABLE2K, distinct-word scoring, and ordinary corner/edge/diagonal king moves. No Q is present. Dictionary SHA256 f1e9b50e535a31d0d8451f7b373bb7966637d225e256a7c485983a0c7545fcd3.

The fast scalar control is a trie DFS with one search per layout. At low-outdegree trie nodes it intersects letter-position masks with available neighbors; at high-outdegree nodes it directly inspects the available neighbors. Other modes group exact layouts into bit positions (up to 288 layouts, five uint64_t planes). A path intersection restricts the lanes; OR all surviving path masks at each terminal word to count it once per board. The resulting union of terminal words is a class upper bound. A threshold can eliminate per-board tallying only after the class trie traversal.

- halves: specify the unordered contents of rows 1,2 in each column, then enumerate pair orientations for rows 1,2 and 3,4.
- outer: use rows 1,4 as the specified pair; alt: use rows 1,3.
- colsIJ: freeze ordered layouts of columns I and J (zero-based), then batch all pairs of permutations of the other two columns. cols12 fixes the two middle columns.
- direct is the ordinary scalar baseline. directfast is the faster scalar control used for comparisons.

Three interleaved runs per full-enumeration method, one pinned logical CPU. Times include dictionary loading and trie setup. Per-class setup and scoring are also included. Wall time varied with shared machine load. The once-only setup column in the script output comprises dictionary and trie loads, generating individual column permutations, constructing each per-column partition, and allocation of word-hit buffers. It excludes per-class layout/letter mask construction, which is included in total runtime.

All full enumerations scored 41,472 layouts. Sum of scores 59,601,880, maximum 3,625 on PERS/LATG/SINE/TERS and its vertical reflection. The inclusive thresholds 3,200 and 3,625 yield 16 and 2 hits. At 3,625 the halves partition prunes no classes, middle columns prunes 10/144 (2,880 boards), and fixing the two left columns prunes 36/288 (5,184 boards). Finishing faster depends primarily on sharing trie traversal across layouts. The smaller count of viable shared prefixes when both interior columns are fixed is measured directly in the COUNTS run.

Compile: g++ -O3 -march=native -std=c++20 four.cpp -o four. Run: ./four /path/to/enable2k.txt cols12 0. Repeat with directfast, halves, outer, alt, cols01, cols02, cols03, cols13, cols23. For deterministic call counts compile with -DCOUNTS. The benchmarks used bench.py (update dictionary path as appropriate), with raw randomized runs in four_repeats.log. SUMMARY.txt lists medians. The initial pilot ran during heavier simultaneous machine load.
