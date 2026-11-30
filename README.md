# partition-heaps-bench

**Do simple heaps pay off in practice?** An empirical study of *partition-based simple heaps* (Brodal, Iacono, Rysgaard, Wild, LATIN 2026), whose paper gives O(log log n) amortized insert and decrease-key with nothing but unsorted linked lists, and leaves experimental evaluation as future work.

We compare them with the classical priority queues inside Dijkstra's algorithm and on synthetic decrease-key traces, following the methodology of Larkin, Sen & Tarjan (ALENEX 2014).

> **Research question.** To what extent do partition-based simple heaps improve shortest-path computation in practice over binary, 4-ary and pairing heaps, and under which conditions of graph density, decrease-key frequency and instance size does the advantage appear or vanish?

## Quick start
```bash
WIP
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
The partition-heap workload follows [Partition-based Simple Heaps](https://arxiv.org/abs/2603.01206) (Brodal, Iacono, Rysgaard, Wild, LATIN 2026). The operation-trace methodology follows [A back-to-basics empirical study of priority queues](https://arxiv.org/abs/1403.0252) (Larkin, Sen, Tarjan, ALENEX 2014).

## Experiments
WIP

## Results
WIP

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
