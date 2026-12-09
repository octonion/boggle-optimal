# Fragment-table pruning review

The original [review](REVIEW.md) and [reproduction instructions](REPRODUCE.md) refer to the recorded pre-merge revision of [pull request 2](https://github.com/octonion/boggle-optimal/pull/2). The archive includes the timing programs, sampled parents, reference dictionary identity, bounds, and the exact score maxima used to validate pruning.

During recovery the archived production and control patches were applied to that revision in separate build directories. The GCC 15 test suite passed. Using the pinned ENABLE2K dictionary, the recovered leaf program reproduced the exact maximum for all 144 one-blank parents and all 192 two-blank parents. The latter calculation scores 129,792 completed boards. The inventory-only control agreed with the recorded inventory bounds. The timings in the archived JSON files are the original measurements.
