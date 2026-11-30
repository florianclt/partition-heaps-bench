// References for the inputs
//   Random graphs: G(n, m) with an added Hamiltonian cycle for reachability.
//   R-MAT: D. Chakrabarti, Y. Zhan, C. Faloutsos. R-MAT: A recursive model for
//     graph mining. SDM 2004. https://doi.org/10.1137/1.9781611972740.43
//   DIMACS: C. Demetrescu, A. Goldberg, D. Johnson (eds.). 9th DIMACS
//     Implementation Challenge: Shortest Paths, 2006.
//     http://www.diag.uniroma1.it/challenge9/download.shtml
#pragma once

#include <string>
#include <vector>

#include "pqbench/common.hpp"

namespace pqbench {

struct Graph {
  u32 n = 0;
  std::vector<u64> offset;  // size n+1
  std::vector<u32> target;  // size m
  std::vector<u32> weight;  // size m
  std::string description;
  u64 m() const { return target.size(); }
};

Graph make_random(u32 n, double avg_degree, u32 max_weight, u64 seed);
Graph make_grid(u32 side, u32 max_weight, u64 seed);
Graph make_rmat(u32 n, double avg_degree, u32 max_weight, u64 seed);
Graph load_dimacs(const std::string& path);

}  // namespace pqbench