// Every heap is tested on both Dijkstra shortest-path workloads and synthetic
// Larkin-Sen-Tarjan operation traces, cross-checked against BinaryHeap (and a
// simple O(n^2) Dijkstra reference on small graphs) across all heap layouts.
// Article: https://arxiv.org/abs/2603.01206

#include <cstdio>
#include <random>
#include <vector>

#include "pqbench/graph.hpp"
#include "pqbench/heaps/dary_heap.hpp"
#include "pqbench/heaps/lp_heap.hpp"
#include "pqbench/heaps/pairing_heap.hpp"
#include "pqbench/workloads.hpp"

using namespace pqbench;

static int failures = 0;

// Builds a random directed connected-ish CSR graph with non-negative weights.
static Graph make_random_graph(u32 n, u32 avg_deg, u64 max_w, u64 seed) {
  std::mt19937_64 r(seed);
  std::vector<std::vector<std::pair<u32, u64>>> adj(n);

  // Ensure a backbone path 0 -> 1 -> ... -> n-1 so most vertices are reachable.
  for (u32 u = 0; u + 1 < n; u++) {
    adj[u].push_back({u + 1, 1 + (r() % max_w)});
  }

  u64 extra_edges = (u64)n * avg_deg;
  for (u64 e = 0; e < extra_edges; e++) {
    u32 u = (u32)(r() % n);
    u32 v = (u32)(r() % n);
    if (u == v) continue;
    u64 w = (max_w == 0) ? 0 : (r() % (max_w + 1));
    adj[u].push_back({v, w});
  }

  Graph g;
  g.n = n;
  g.offset.resize(n + 1, 0);
  for (u32 u = 0; u < n; u++) {
    g.offset[u + 1] = g.offset[u] + adj[u].size();
  }
  g.target.resize(g.offset[n]);
  g.weight.resize(g.offset[n]);

  for (u32 u = 0; u < n; u++) {
    u64 pos = g.offset[u];
    for (auto [v, w] : adj[u]) {
      g.target[pos] = v;
      g.weight[pos] = w;
      pos++;
    }
  }
  return g;
}

// Reference O(n^2) Dijkstra (no priority queue) to verify the reference heap.
static u64 dijkstra_naive(const Graph& g, OpCounts& expected_counts) {
  std::vector<u64> dist(g.n, INF);
  std::vector<char> done(g.n, 0);
  expected_counts = {};

  dist[0] = 0;
  expected_counts.inserts++;

  for (u32 iter = 0; iter < g.n; iter++) {
    u32 u = NIL;
    u64 best = INF;
    for (u32 i = 0; i < g.n; i++) {
      if (!done[i] && dist[i] < best) {
        best = dist[i];
        u = i;
      }
    }
    if (u == NIL) break;
    done[u] = 1;
    expected_counts.pops++;

    for (u64 p = g.offset[u]; p < g.offset[u + 1]; p++) {
      u32 v = g.target[p];
      if (done[v]) continue;
      u64 nd = dist[u] + g.weight[p];
      if (nd >= dist[v]) continue;
      if (dist[v] == INF) {
        expected_counts.inserts++;
      } else {
        expected_counts.decreases++;
      }
      dist[v] = nd;
    }
  }

  u64 cs = 0;
  for (u64 d : dist)
    if (d != INF) cs = cs * 1000003 + d;
  return cs;
}

struct DijkstraCase {
  const char* name;
  Graph g;
  u64 ref_cs;
  OpCounts ref_counts;
};

struct TraceCase {
  const char* name;
  Trace tr;
};

template <class Heap>
void test_dijkstra_case(const DijkstraCase& tc, u64 seed) {
  Heap h;
  OpCounts c;
  u64 cs = dijkstra<Heap, false>(tc.g, h, c);

  if (cs != tc.ref_cs) {
    std::printf("FAIL %-14s dijkstra/%-12s seed=%llu: checksum got %llu expected %llu\n",
                Heap::name(), tc.name, (unsigned long long)seed, (unsigned long long)cs,
                (unsigned long long)tc.ref_cs);
    failures++;
    return;
  }
  if (c.inserts != tc.ref_counts.inserts || c.pops != tc.ref_counts.pops ||
      c.decreases != tc.ref_counts.decreases) {
    std::printf(
        "FAIL %-14s dijkstra/%-12s seed=%llu: opcounts got (%llu,%llu,%llu) expected "
        "(%llu,%llu,%llu)\n",
        Heap::name(), tc.name, (unsigned long long)seed, (unsigned long long)c.inserts,
        (unsigned long long)c.pops, (unsigned long long)c.decreases,
        (unsigned long long)tc.ref_counts.inserts, (unsigned long long)tc.ref_counts.pops,
        (unsigned long long)tc.ref_counts.decreases);
    failures++;
    return;
  }

  // Also verify LATENCY=true path records exact op sample counts and preserves checksum.
  Heap h_lat;
  OpCounts c_lat;
  LatencySamples lat;
  u64 cs_lat = dijkstra<Heap, true>(tc.g, h_lat, c_lat, &lat);
  if (cs_lat != tc.ref_cs || lat.pop.size() != c_lat.pops || lat.dec.size() != c_lat.decreases) {
    std::printf("FAIL %-14s dijkstra/%-12s (latency) seed=%llu: mismatch\n", Heap::name(), tc.name,
                (unsigned long long)seed);
    failures++;
  }
}

template <class Heap>
void test_trace_case(const TraceCase& tc, u64 seed) {
  Heap h;
  bool ok = replay<Heap, false>(tc.tr, h);
  if (!ok) {
    std::printf("FAIL %-14s trace/%-14s seed=%llu: pop sequence diverged\n", Heap::name(), tc.name,
                (unsigned long long)seed);
    failures++;
    return;
  }

  Heap h_lat;
  LatencySamples lat;
  bool ok_lat = replay<Heap, true>(tc.tr, h_lat, &lat);
  if (!ok_lat || lat.pop.size() != tc.tr.counts.pops || lat.dec.size() != tc.tr.counts.decreases) {
    std::printf("FAIL %-14s trace/%-14s (latency) seed=%llu: mismatch\n", Heap::name(), tc.name,
                (unsigned long long)seed);
    failures++;
  }
}

template <class Heap>
void suite(const std::vector<std::pair<u64, DijkstraCase>>& graphs,
           const std::vector<std::pair<u64, TraceCase>>& traces) {
  for (const auto& [seed, tc] : graphs) {
    test_dijkstra_case<Heap>(tc, seed);
  }
  for (const auto& [seed, tc] : traces) {
    test_trace_case<Heap>(tc, seed);
  }
  std::printf("%-14s done\n", Heap::name());
}

int main() {
  std::vector<std::pair<u64, DijkstraCase>> graphs;
  for (u64 s = 1; s <= 10; s++) {
    auto add_graph = [&](const char* name, u32 n, u32 deg, u64 max_w) {
      Graph g = make_random_graph(n, deg, max_w, s * 100 + n);
      OpCounts naive_counts;
      u64 naive_cs = dijkstra_naive(g, naive_counts);

      BinaryHeap ref_h;
      OpCounts ref_counts;
      u64 ref_cs = dijkstra<BinaryHeap, false>(g, ref_h, ref_counts);
      if (ref_cs != naive_cs || ref_counts.inserts != naive_counts.inserts ||
          ref_counts.pops != naive_counts.pops || ref_counts.decreases != naive_counts.decreases) {
        std::printf("FAIL reference BinaryHeap vs naive Dijkstra on %s seed=%llu\n", name,
                    (unsigned long long)s);
        failures++;
      }
      graphs.push_back({s, {name, std::move(g), ref_cs, ref_counts}});
    };

    add_graph("sparse", 300, 4, 10000);
    add_graph("dense", 200, 40, 100000);
    add_graph("zero-ties", 250, 12, 4);
  }

  std::vector<std::pair<u64, TraceCase>> traces;
  for (u64 s = 1; s <= 10; s++) {
    traces.emplace_back(s, TraceCase{"middle-k4", make_trace(500, 2000, 4, DecreaseMode::Middle, s)});
    traces.emplace_back(s, TraceCase{"middle-k32", make_trace(500, 2000, 32, DecreaseMode::Middle, s)});
    traces.emplace_back(s, TraceCase{"min-k4", make_trace(500, 2000, 4, DecreaseMode::Min, s)});
    traces.emplace_back(s, TraceCase{"min-k32", make_trace(500, 2000, 32, DecreaseMode::Min, s)});
  }

  // indirect layout (ids in the heap array, keys in key_[id])
  suite<BinaryHeap>(graphs, traces);
  suite<QuaternaryHeap>(graphs, traces);
  suite<DaryHeap<8>>(graphs, traces);
  // inline layout ({key, id} pairs in the heap array)
  suite<BinaryHeapInline>(graphs, traces);
  suite<QuaternaryHeapInline>(graphs, traces);
  suite<DaryHeapInline<8>>(graphs, traces);

  suite<PairingHeap>(graphs, traces);
  suite<LPHeap>(graphs, traces);

  std::printf(failures ? "\n%d FAILURE(S)\n" : "\nall tests passed\n", failures);
  return failures ? 1 : 0;
}