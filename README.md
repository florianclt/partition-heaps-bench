# partition-heaps-bench

**Do simple heaps pay off in practice?** An empirical study of *partition-based simple heaps* (Brodal, Iacono, Rysgaard, Wild, LATIN 2026), whose paper gives O(log log n) amortized insert and decrease-key with nothing but unsorted linked lists, and leaves experimental evaluation as future work.

We compare them with the classical priority queues inside Dijkstra's algorithm and on synthetic decrease-key traces, following the methodology of Larkin, Sen & Tarjan (ALENEX 2014).

> **Research question.** To what extent do partition-based simple heaps improve shortest-path computation in practice over binary, 4-ary and pairing heaps, and under which conditions of graph density, decrease-key frequency and instance size does the advantage appear or vanish?

## Quick start
```bash
cmake -S . -B build && cmake --build build -j
./build/test_heaps                                   # differential tests
./build/pqbench dijkstra graph=random n=100000 deg=16
scripts/run_all.sh medium                            # full experiment + figures
```

## Heaps

| Heap | File | Insert | Decrease-key | Delete-min | Reference |
|---|---|---|---|---|---|
| Binary | `dary_heap.hpp` | O(log n) | O(log n) | O(log n) | [Williams 1964](https://doi.org/10.1145/512274.512284) |
| 4-ary | `dary_heap.hpp` | O(log n) | O(log n) | O(log n) | [Johnson 1975](https://doi.org/10.1016/0020-0190(75)90001-0) |
| Pairing | `pairing_heap.hpp` | O(1)* | o(log n)*, open | O(log n)* | [Fredman et al. 1986](https://doi.org/10.1007/BF01840439) |
| **LP heap** | `lp_heap.hpp` | O(log log n)* | O(log log n)* | O(log n)* | [Brodal et al. 2026](https://arxiv.org/abs/2603.01206) |

\* amortized.

## Methodology
- **Identical inputs.** Graphs are generated once from a seed. Synthetic traces are recorded once with a reference heap and replayed on every heap.
- **Correctness.** Dijkstra distance checksums and the popped sequence must agree across heaps (`correct` column). `test_heaps` checks every heap against `std::set`, including adversarial cases from the paper.
- **Timing.** One warm-up run, then at least `reps` runs and at least `min_ms`. We report the median, and the ratio to the best heap on the same input.
- **Per-operation latency.** p50, p99 and max of delete-min and decrease-key (TSC cycles), from a separate instrumented run. This measures the practical cost of amortized-only bounds.
- **LP internals.** Maximum number of lists (vs the 2 lg n + 1 bound of Lemma 3.1), and the maximum and average |S₁| scanned per delete-min.
- **Hardware counters.** `perf stat -e L1-dcache-load-misses,cache-misses,branch-misses build/pqbench ... heaps=lp`.

## Experiments (`pqbench sweep`)
| Id | Variable | Setup |
|---|---|---|
| E1 | Graph density | random graphs, degree 2 → 128 |
| E2 | Graph family | grid, R-MAT power-law, DIMACS road networks |
| E3 | Decrease-key frequency | traces with k ∈ {0, 1, 4, 16, 64, 256}, modes `middle` and `min` |
| E4 | Instance size | n from 10³ to 4·10⁶ at degree 16 |

## Results
*Run `scripts/run_all.sh` and add the figures and main finding here.*

## Citation
See `CITATION.cff`.

## References
1. G. S. Brodal, J. Iacono, C. M. Rysgaard, S. Wild. *Partition-based simple heaps*. LATIN 2026. [arXiv:2603.01206](https://arxiv.org/abs/2603.01206)
2. D. H. Larkin, S. Sen, R. E. Tarjan. *A back-to-basics empirical study of priority queues*. ALENEX 2014. [arXiv:1403.0252](https://arxiv.org/abs/1403.0252)
3. M. L. Fredman, R. Sedgewick, D. D. Sleator, R. E. Tarjan. *The pairing heap: a new form of self-adjusting heap*. Algorithmica 1, 1986.
4. J. W. J. Williams. *Algorithm 232: Heapsort*. CACM 7(6), 1964.
5. D. B. Johnson. *Priorities in heaps and their application to network algorithms*. IPL 4(3), 1975.
6. E. W. Dijkstra. *A note on two problems in connexion with graphs*. Numerische Mathematik 1, 1959.
7. C. Demetrescu, A. Goldberg, D. Johnson (eds.). *9th DIMACS Implementation Challenge: Shortest Paths*, 2006.
8. D. Chakrabarti, Y. Zhan, C. Faloutsos. *R-MAT: A recursive model for graph mining*. SDM 2004.
