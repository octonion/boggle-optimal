# Two-step cuts in the column search

Two additional necessary conditions for a named word witness were tested when the second endpoint of a two-step subpath is assigned. At column distance three, no middle tile can work. At column distance two, the middle tile must occupy the intervening column. Reject that witness if the middle tile is as yet unassigned and the intervening column is full. A witness that could fit earlier is checked again by the ordinary one-step tests when its middle tile is placed.

Compile `band.cpp` with `g++ -O3 -march=native -std=c++20 -DMODE=2 band.cpp -o md2`. MODE=0 is the one-step column search, MODE=1 adds only distance three, MODE=2 adds both constraints. Each invocation reads the same dictionary and input inventory format as band_search.cpp. Internal process-CPU and elapsed times both include loading the dictionary, initialization, and exact completion.

| Sample | Baseline column nodes | Both cuts | Baseline terminal bound checks | Both cuts terminal bound checks | Exact classes in either run |
|---|---:|---:|---:|---:|---:|
| 256 development bags | 832,573 | 680,620 | 2,157 | 1,715 | 164 |
| 1,024 held-out bags | 3,775,049 | 3,049,962 | 24,570 | 16,346 | 693 |
| 10 hard excluded bags | 1,441,399 | 1,255,273 | 217,242 | 176,438 | 20,151 |
| Winner's inventory | 116,888 | 104,476 | 20,718 | 17,981 | 3,928 |

The 256 development cases with distance-three only took 731,706 nodes (1,953 terminal checks). The remaining 51,086-node reduction came from the middle-column vacancy rule. On the full column assignment, ordinary adjacency already implies every two-step condition, hence the number of qualifying complete column classes must agree.

Median of three runs alternating baseline/cut order on shared CPU 3, seconds (elapsed times include contention).

| Sample | Baseline CPU | Both cuts CPU | Baseline wall | Both cuts wall |
|---|---:|---:|---:|---:|
| hold1024 | 2.479 | 2.738 | 5.592 | 6.211 |
| hard10 | 3.060 | 2.977 | 6.562 | 6.685 |
| win | 0.651 | 0.691 | 1.455 | 1.555 |

Two implementations shortened the lookup. A low/high split direct mask with separate distance/vacancy masks took 2.508 CPU seconds against 2.333 for its one-step counterpart on the 1,024 cases. A fused table indexed by small column occupant subsets took 2.606 CPU seconds (single-run pilots). Neither overturned the held-out timing result.

The winner PERS/LATE/SIND remained the sole detected rectangular orbit at 1,651. Complete maximization for ACCEOQRRSSTT, DEEILNPRSSTX and AEEIRRRSSTTT gave 713, 858 and 866 respectively, matching the independent search. A full repeat on the 36,577 surviving 3×3 inventories reproduced both reflected/transposed hits in the one 545-point orbit.
