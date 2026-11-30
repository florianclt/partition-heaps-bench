#include "pqbench/graph.hpp"

#include <cstdio>
#include <fstream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace pqbench {
namespace {

using EdgeList = std::vector<std::pair<u32, u32>>;

Graph build_csr(u32 n, const EdgeList& e, const std::vector<u32>& w, std::string desc) {
  Graph g;
  g.n = n;
  g.description = std::move(desc);
  g.offset.assign(n + 1, 0);
  for (auto& p : e) g.offset[p.first + 1]++;
  for (u32 i = 0; i < n; i++) g.offset[i + 1] += g.offset[i];
  g.target.resize(e.size());
  g.weight.resize(e.size());
  std::vector<u64> cur(g.offset.begin(), g.offset.end() - 1);
  for (size_t i = 0; i < e.size(); i++) {
    u64 p = cur[e[i].first]++;
    g.target[p] = e[i].second;
    g.weight[p] = w[i];
  }
  return g;
}

std::string fmt(const char* f, double a, double b = 0) {
  char buf[128];
  std::snprintf(buf, sizeof buf, f, a, b);
  return buf;
}

}  // namespace

Graph make_random(u32 n, double deg, u32 maxw, u64 seed) {
  std::mt19937_64 r(seed);
  u64 m = (u64)(n * deg);
  EdgeList e;
  std::vector<u32> w;
  e.reserve(m + n);
  w.reserve(m + n);
  for (u32 i = 0; i < n; i++) {  // cycle: every vertex reachable from 0
    e.push_back({i, (i + 1) % n});
    w.push_back(1 + (u32)(r() % maxw));
  }
  for (u64 i = 0; i < m; i++) {
    e.push_back({(u32)(r() % n), (u32)(r() % n)});
    w.push_back(1 + (u32)(r() % maxw));
  }
  return build_csr(n, e, w, fmt("random n=%.0f deg=%g", n, deg));
}

Graph make_grid(u32 side, u32 maxw, u64 seed) {
  std::mt19937_64 r(seed);
  u32 n = side * side;
  EdgeList e;
  std::vector<u32> w;
  auto add = [&](u32 a, u32 b) {
    u32 x = 1 + (u32)(r() % maxw);
    e.push_back({a, b}); w.push_back(x);
    e.push_back({b, a}); w.push_back(x);
  };
  for (u32 y = 0; y < side; y++)
    for (u32 x = 0; x < side; x++) {
      u32 v = y * side + x;
      if (x + 1 < side) add(v, v + 1);
      if (y + 1 < side) add(v, v + side);
    }
  return build_csr(n, e, w, fmt("grid n=%.0f side=%.0f", n, side));
}

Graph make_rmat(u32 n, double deg, u32 maxw, u64 seed) {
  std::mt19937_64 r(seed);
  std::uniform_real_distribution<double> U(0, 1);
  int lg = 0;
  while ((1u << lg) < n) lg++;
  n = 1u << lg;
  u64 m = (u64)(n * deg);
  EdgeList e;
  std::vector<u32> w;
  for (u32 i = 0; i < n; i++) {
    e.push_back({i, (i + 1) % n});
    w.push_back(1 + (u32)(r() % maxw));
  }
  for (u64 i = 0; i < m; i++) {  // quadrant probabilities a=.57 b=.19 c=.19 d=.05
    u32 a = 0, b = 0;
    for (int l = 0; l < lg; l++) {
      double p = U(r);
      int q = p < .57 ? 0 : p < .76 ? 1 : p < .95 ? 2 : 3;
      a = (a << 1) | (u32)(q >> 1);
      b = (b << 1) | (u32)(q & 1);
    }
    e.push_back({a, b});
    w.push_back(1 + (u32)(r() % maxw));
  }
  return build_csr(n, e, w, fmt("rmat n=%.0f deg=%g", n, deg));
}

Graph load_dimacs(const std::string& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path);
  std::string line;
  u32 n = 0;
  EdgeList e;
  std::vector<u32> w;
  while (std::getline(in, line)) {
    if (line.empty()) continue;
    std::istringstream s(line);
    if (line[0] == 'p') {
      std::string p, sp;
      u64 m;
      s >> p >> sp >> n >> m;
      e.reserve(m);
      w.reserve(m);
    } else if (line[0] == 'a') {
      char c;
      u32 a, b, x;
      s >> c >> a >> b >> x;
      e.push_back({a - 1, b - 1});
      w.push_back(x);
    }
  }
  return build_csr(n, e, w, "dimacs n=" + std::to_string(n) + " file=" + path);
}

}  // namespace pqbench