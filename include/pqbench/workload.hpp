// 1. Dijkstra with decrease-key (the use case motivating the paper).
//    E. W. Dijkstra. A note on two problems in connexion with graphs.
//    Numerische Mathematik 1, 1959. https://doi.org/10.1007/BF01386390
//
// 2. Synthetic operation traces, following Larkin, Sen, Tarjan (ALENEX 2014,
//    https://arxiv.org/abs/1403.0252, Section 4): n inserts, then rounds of
//    [1 pop, k decrease-keys, 1 insert]. The trace is recorded ONCE with a
//    reference heap and replayed identically on every heap, so all heaps see
//    the same operations and must pop the same sequence.
//    Deviation from Larkin et al.: inserted keys are last-popped + U(0, 2^32),
//    i.e. monotone like Dijkstra, to avoid the key drift they report for
//    purely random insert/delete-min sequences.
#pragma once

#include <random>
#include <vector>

#include "pqbench/common.hpp"
#include "pqbench/graph.hpp"
#include "pqbench/heaps/dary_heap.hpp"

namespace pqbench {

struct OpCounts {
  u64 inserts = 0, pops = 0, decreases = 0;
};

// Per-operation latency samples (filled only when LATENCY is true).
struct LatencySamples {
  std::vector<u64> pop, dec;
};

// ---------------------------------------------------------------------------
// Dijkstra. Returns a checksum of the distance array (used to cross-check).
// ---------------------------------------------------------------------------
template <class Heap, bool LATENCY>
u64 dijkstra(const Graph& g, Heap& h, OpCounts& c, LatencySamples* lat = nullptr) {
  std::vector<u64> dist(g.n, INF);
  std::vector<char> done(g.n, 0);
  h.init(g.n);
  c = {};
  dist[0] = 0;
  h.insert(0, 0);
  c.inserts++;
  while (!h.empty()) {
    u64 du;
    u32 u;
    if constexpr (LATENCY) {
      u64 t = ticks();
      u = h.pop(du);
      lat->pop.push_back(ticks() - t);
    } else {
      u = h.pop(du);
    }
    c.pops++;
    done[u] = 1;
    for (u64 p = g.offset[u]; p < g.offset[u + 1]; p++) {
      u32 v = g.target[p];
      if (done[v]) continue;
      u64 nd = du + g.weight[p];
      if (nd >= dist[v]) continue;
      if (dist[v] == INF) {
        h.insert(v, nd);
        c.inserts++;
      } else {
        if constexpr (LATENCY) {
          u64 t = ticks();
          h.decrease(v, nd);
          lat->dec.push_back(ticks() - t);
        } else {
          h.decrease(v, nd);
        }
        c.decreases++;
      }
      dist[v] = nd;
    }
  }
  u64 cs = 0;
  for (u64 d : dist)
    if (d != INF) cs = cs * 1000003 + d;
  return cs;
}

// ---------------------------------------------------------------------------
// Synthetic traces.
// ---------------------------------------------------------------------------
enum class DecreaseMode { Middle, Min };

struct Op {
  enum Type : unsigned char { Insert, Decrease, Pop } type;
  u32 id;  // for Pop: the id the reference heap extracted
  u64 key;
};

struct Trace {
  std::vector<Op> ops;
  u32 capacity = 0;
  OpCounts counts;
};

inline Trace make_trace(u32 n, u32 rounds, u32 k, DecreaseMode mode, u64 seed) {
  std::mt19937_64 r(seed);
  Trace tr;
  tr.capacity = n + rounds;
  BinaryHeap ref;
  ref.init(tr.capacity);
  tr.ops.reserve((size_t)n + (size_t)rounds * (k + 2));
  std::vector<u32> alive, where(tr.capacity, NIL);
  std::vector<u64> cur(tr.capacity, 0);
  u32 next = 0;
  u64 last = 0;

  auto insert = [&](u64 key) {
    u32 id = next++;
    ref.insert(id, key);
    cur[id] = key;
    where[id] = (u32)alive.size();
    alive.push_back(id);
    tr.ops.push_back({Op::Insert, id, key});
    tr.counts.inserts++;
  };

  for (u32 i = 0; i < n; i++) insert(r() % (1ull << 40));
  for (u32 it = 0; it < rounds; it++) {
    if (!alive.empty()) {
      u64 kk;
      u32 id = ref.pop(kk);
      last = kk;
      tr.ops.push_back({Op::Pop, id, kk});
      tr.counts.pops++;
      u32 p = where[id];
      alive[p] = alive.back();
      where[alive[p]] = p;
      alive.pop_back();
      where[id] = NIL;
    }
    for (u32 j = 0; j < k && !alive.empty(); j++) {
      u32 id = alive[r() % alive.size()];
      u64 old = cur[id], nk;
      if (mode == DecreaseMode::Min) {
        nk = last;  // becomes the new minimum
      } else {
        if (old <= last + 1) continue;
        nk = last + r() % (old - last);  // uniform in [last, old)
      }
      if (nk >= old) continue;
      ref.decrease(id, nk);
      cur[id] = nk;
      tr.ops.push_back({Op::Decrease, id, nk});
      tr.counts.decreases++;
    }
    insert(last + r() % (1ull << 32));
  }
  return tr;
}

// Replays a trace; returns false if the heap popped a different sequence.
template <class Heap, bool LATENCY>
bool replay(const Trace& tr, Heap& h, LatencySamples* lat = nullptr) {
  h.init(tr.capacity);
  bool ok = true;
  for (const Op& o : tr.ops) {
    switch (o.type) {
      case Op::Insert:
        h.insert(o.id, o.key);
        break;
      case Op::Decrease:
        if constexpr (LATENCY) {
          u64 t = ticks();
          h.decrease(o.id, o.key);
          lat->dec.push_back(ticks() - t);
        } else {
          h.decrease(o.id, o.key);
        }
        break;
      case Op::Pop: {
        u64 k;
        u32 id;
        if constexpr (LATENCY) {
          u64 t = ticks();
          id = h.pop(k);
          lat->pop.push_back(ticks() - t);
        } else {
          id = h.pop(k);
        }
        ok &= (id == o.id);
        break;
      }
    }
  }
  return ok;
}

}  // namespace pqbench