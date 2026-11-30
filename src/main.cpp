// To add a heap: write include/pqbench/heaps/<name>.hpp implementing the
// interface in common.hpp, include it below and add it to for_each_heap().

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <map>
#include <string>

#include "pqbench/graph.hpp"
#include "pqbench/heaps/dary_heap.hpp"
#include "pqbench/heaps/lp_heap.hpp"
#include "pqbench/heaps/pairing_heap.hpp"
#include "pqbench/measure.hpp"
#include "pqbench/workloads.hpp"

using namespace pqbench;

namespace {

bool selected(const Config& c, const char* name) {
  if (c.heaps == "all") return true;
  return ("," + c.heaps + ",").find(std::string(",") + name + ",") != std::string::npos;
}

// Calls f.template operator()<Heap>() for every selected heap.
template <class F>
void for_each_heap(const Config& c, F&& f) {
  if (selected(c, BinaryHeap::name())) f.template operator()<BinaryHeap>();
  if (selected(c, QuaternaryHeap::name())) f.template operator()<QuaternaryHeap>();
  if (selected(c, PairingHeap::name())) f.template operator()<PairingHeap>();
  if (selected(c, LPHeap::name())) f.template operator()<LPHeap>();
}

void run_graph(const Graph& g, const Config& c, Reporter& rep) {
  std::vector<Result> rs;
  for_each_heap(c, [&]<class H>() { rs.push_back(bench_dijkstra<H>(g, c)); });
  rep.emit(rs);
}

void run_trace(u32 n, u32 rounds, u32 k, DecreaseMode mode, const Config& c, Reporter& rep) {
  Trace tr = make_trace(n, rounds, k, mode, c.seed);
  char p[160];
  std::snprintf(p, sizeof p, "n=%u rounds=%u k=%u mode=%s", n, rounds, k,
                mode == DecreaseMode::Min ? "min" : "middle");
  std::vector<Result> rs;
  for_each_heap(c, [&]<class H>() { rs.push_back(bench_trace<H>(tr, p, c)); });
  rep.emit(rs);
}

// Experiment plan: one sweep per variable of the research question
// (graph density, decrease-key frequency, instance size) plus graph families.
void run_sweep(const std::string& scale, Config c, Reporter& rep) {
  const double f = scale == "large" ? 10 : scale == "medium" ? 3 : 1;
  const u32 N = (u32)(100000 * f);
  const u32 W = c.max_weight;

  std::printf("\n=== E1: graph density (random graphs, n=%u) ===\n", N / 2);
  for (double d : {2, 4, 8, 16, 32, 64, 128}) run_graph(make_random(N / 2, d, W, c.seed), c, rep);

  std::printf("\n=== E2: graph families ===\n");
  run_graph(make_grid((u32)std::sqrt((double)N), W, c.seed), c, rep);
  run_graph(make_rmat(N, 16, W, c.seed), c, rep);

  std::printf("\n=== E3: decrease-key frequency (synthetic traces) ===\n");
  for (u32 k : {0u, 1u, 4u, 16u, 64u, 256u})
    for (auto mode : {DecreaseMode::Middle, DecreaseMode::Min}) run_trace(N / 2, N, k, mode, c, rep);

  std::printf("\n=== E4: instance size (random graphs, deg=16) ===\n");
  for (u32 n : {1000u, 10000u, 100000u, 1000000u, 4000000u}) {
    if (n > N * 10) break;
    run_graph(make_random(n, 16, W, c.seed), c, rep);
  }
}

void usage() {
  std::printf(
      "pqbench — empirical evaluation of partition-based simple heaps\n\n"
      "  pqbench dijkstra graph=random n=100000 deg=16\n"
      "  pqbench dijkstra graph=grid side=1000\n"
      "  pqbench dijkstra graph=rmat n=262144 deg=16\n"
      "  pqbench dijkstra graph=dimacs file=USA-road-d.NY.gr\n"
      "  pqbench trace n=100000 rounds=200000 k=32 mode=middle|min\n"
      "  pqbench sweep scale=small|medium|large\n\n"
      "Options: out=results.csv reps=5 min_ms=2000 latency=1 seed=1 maxw=1000000\n"
      "         heaps=all | comma list of: binary,4-ary,pairing,lp\n");
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    usage();
    return 0;
  }
  const std::string cmd = argv[1];
  std::map<std::string, std::string> kv;
  for (int i = 2; i < argc; i++) {
    std::string s = argv[i];
    auto e = s.find('=');
    if (e != std::string::npos) kv[s.substr(0, e)] = s.substr(e + 1);
  }
  auto get = [&](const char* k, const std::string& d) { return kv.count(k) ? kv[k] : d; };
  auto num = [&](const char* k, double d) { return kv.count(k) ? std::atof(kv[k].c_str()) : d; };

  Config c;
  c.reps = (int)num("reps", 5);
  c.min_ms = num("min_ms", cmd == "sweep" && get("scale", "small") == "small" ? 300 : 2000);
  c.latency = num("latency", 1) != 0;
  c.heaps = get("heaps", "all");
  c.seed = (u64)num("seed", 1);
  c.max_weight = (u32)num("maxw", 1000000);

  Reporter rep(get("out", "results.csv"));
  if (!rep.ok()) {
    std::fprintf(stderr, "cannot write %s\n", get("out", "results.csv").c_str());
    return 1;
  }
  std::printf("latency unit: %s\n", TICK_UNIT);

  try {
    if (cmd == "dijkstra") {
      const std::string g = get("graph", "random");
      if (g == "random") run_graph(make_random((u32)num("n", 1e5), num("deg", 16), c.max_weight, c.seed), c, rep);
      else if (g == "grid") run_graph(make_grid((u32)num("side", 1000), c.max_weight, c.seed), c, rep);
      else if (g == "rmat") run_graph(make_rmat((u32)num("n", 262144), num("deg", 16), c.max_weight, c.seed), c, rep);
      else if (g == "dimacs") run_graph(load_dimacs(get("file", "")), c, rep);
      else { usage(); return 1; }
    } else if (cmd == "trace") {
      run_trace((u32)num("n", 1e5), (u32)num("rounds", 2e5), (u32)num("k", 32),
                get("mode", "middle") == "min" ? DecreaseMode::Min : DecreaseMode::Middle, c, rep);
    } else if (cmd == "sweep") {
      run_sweep(get("scale", "small"), c, rep);
    } else {
      usage();
      return 1;
    }
  } catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 1;
  }
  std::printf("\nCSV written to %s\n", get("out", "results.csv").c_str());
  return 0;
}