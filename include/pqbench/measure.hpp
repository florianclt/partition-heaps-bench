// Protocol (after Larkin, Sen, Tarjan, ALENEX 2014, https://arxiv.org/abs/1403.0252):
//   - one untimed warm-up run, which also produces the correctness checksum;
//   - timed runs repeated at least `reps` times AND for at least `min_ms`;
//   - report the median (robust to noise) and the minimum;
//   - normalize each heap to the best heap on the same input (ratio_to_best);
//   - a separate, instrumented run records per-operation latency, so that the
//     instrumentation does not distort the wall-clock timings.
#pragma once

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "pqbench/common.hpp"
#include "pqbench/workloads.hpp"

namespace pqbench {

struct Config {
  int reps = 5;
  double min_ms = 2000;
  bool latency = true;
  std::string heaps = "all";
  u64 seed = 1;
  u32 max_weight = 1000000;
};

struct Result {
  std::string workload, params, heap;
  u64 n = 0, m = 0;
  OpCounts ops;
  double median_ms = 0, min_ms = 0, ratio = 0;
  double pop_p50 = 0, pop_p99 = 0, pop_max = 0;
  double dec_p50 = 0, dec_p99 = 0, dec_max = 0;
  u64 checksum = 0;
  bool correct = true;
  Stats extra;
};

inline double now_ms() {
  using namespace std::chrono;
  return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

template <class F>
void time_runs(F&& f, const Config& c, double& median, double& minimum) {
  std::vector<double> t;
  const double start = now_ms();
  while (((int)t.size() < c.reps || now_ms() - start < c.min_ms) && t.size() < 1000) {
    const double a = now_ms();
    f();
    t.push_back(now_ms() - a);
  }
  std::sort(t.begin(), t.end());
  median = t[t.size() / 2];
  minimum = t.front();
}

inline double percentile(std::vector<u64>& v, double p) {
  if (v.empty()) return 0;
  size_t i = std::min(v.size() - 1, (size_t)(p * (double)(v.size() - 1)));
  std::nth_element(v.begin(), v.begin() + (long)i, v.end());
  return (double)v[i];
}

inline void summarize(Result& r, LatencySamples& L) {
  r.pop_p50 = percentile(L.pop, .50);
  r.pop_p99 = percentile(L.pop, .99);
  r.pop_max = L.pop.empty() ? 0 : (double)*std::max_element(L.pop.begin(), L.pop.end());
  r.dec_p50 = percentile(L.dec, .50);
  r.dec_p99 = percentile(L.dec, .99);
  r.dec_max = L.dec.empty() ? 0 : (double)*std::max_element(L.dec.begin(), L.dec.end());
}

// ---------------------------------------------------------------------------
template <class Heap>
Result bench_dijkstra(const Graph& g, const Config& c) {
  Result r;
  r.workload = "dijkstra";
  r.params = g.description;
  r.heap = Heap::name();
  r.n = g.n;
  r.m = g.m();
  Heap h;
  r.checksum = dijkstra<Heap, false>(g, h, r.ops);
  time_runs([&] { OpCounts tmp; dijkstra<Heap, false>(g, h, tmp); }, c, r.median_ms, r.min_ms);
  h.stats(r.extra);
  if (c.latency) {
    LatencySamples L;
    L.pop.reserve(r.ops.pops);
    L.dec.reserve(r.ops.decreases);
    OpCounts tmp;
    dijkstra<Heap, true>(g, h, tmp, &L);
    summarize(r, L);
  }
  return r;
}

template <class Heap>
Result bench_trace(const Trace& tr, const std::string& params, const Config& c) {
  Result r;
  r.workload = "trace";
  r.params = params;
  r.heap = Heap::name();
  r.n = tr.capacity;
  r.ops = tr.counts;
  Heap h;
  r.correct = replay<Heap, false>(tr, h);
  r.checksum = 1;
  time_runs([&] { replay<Heap, false>(tr, h); }, c, r.median_ms, r.min_ms);
  h.stats(r.extra);
  if (c.latency) {
    LatencySamples L;
    L.pop.reserve(tr.counts.pops);
    L.dec.reserve(tr.counts.decreases);
    replay<Heap, true>(tr, h, &L);
    summarize(r, L);
  }
  return r;
}

// ---------------------------------------------------------------------------
class Reporter {
 public:
  explicit Reporter(const std::string& csv_path) : f_(std::fopen(csv_path.c_str(), "w")) {}
  ~Reporter() {
    if (f_) std::fclose(f_);
  }
  bool ok() const { return f_ != nullptr; }

  // Finalize one group of results on the same input: ratios, cross-check, print, CSV.
  void emit(std::vector<Result>& rs) {
    if (rs.empty()) return;
    double best = 1e300;
    for (auto& r : rs) best = std::min(best, r.median_ms);
    for (auto& r : rs) {
      r.ratio = r.median_ms / best;
      r.correct = r.correct && r.checksum == rs[0].checksum;
    }
    print(rs);
    write_csv(rs);
  }

 private:
  std::FILE* f_;
  bool header_ = false;

  static double extra(const Result& r, const char* k) {
    auto it = r.extra.find(k);
    return it == r.extra.end() ? 0.0 : it->second;
  }

  void print(std::vector<Result> rs) const {
    std::sort(rs.begin(), rs.end(), [](auto& a, auto& b) { return a.median_ms < b.median_ms; });
    const Result& h = rs[0];
    std::printf("\n%s | %s | n=%llu m=%llu ins=%llu pops=%llu decs=%llu\n", h.workload.c_str(),
                h.params.c_str(), (unsigned long long)h.n, (unsigned long long)h.m,
                (unsigned long long)h.ops.inserts, (unsigned long long)h.ops.pops,
                (unsigned long long)h.ops.decreases);
    std::printf("  %-8s %10s %6s %9s %9s %10s %9s %9s %10s  %s\n", "heap", "median_ms", "ratio",
                "pop_p50", "pop_p99", "pop_max", "dec_p50", "dec_p99", "dec_max", "check");
    for (auto& r : rs) {
      std::printf("  %-8s %10.2f %6.2f %9.0f %9.0f %10.0f %9.0f %9.0f %10.0f  %s", r.heap.c_str(),
                  r.median_ms, r.ratio, r.pop_p50, r.pop_p99, r.pop_max, r.dec_p50, r.dec_p99,
                  r.dec_max, r.correct ? "ok" : "MISMATCH");
      for (auto& kv : r.extra) std::printf("  %s=%.1f", kv.first.c_str(), kv.second);
      std::printf("\n");
    }
  }

  void write_csv(const std::vector<Result>& rs) {
    if (!f_) return;
    if (!header_) {
      std::fprintf(f_,
                   "workload,params,heap,n,m,inserts,pops,decreases,median_ms,min_ms,"
                   "ratio_to_best,pop_p50,pop_p99,pop_max,dec_p50,dec_p99,dec_max,tick_unit,"
                   "lp_max_sets,lp_max_s1,lp_avg_s1,correct\n");
      header_ = true;
    }
    for (auto& r : rs)
      std::fprintf(f_,
                   "%s,\"%s\",%s,%llu,%llu,%llu,%llu,%llu,%.4f,%.4f,%.4f,%.0f,%.0f,%.0f,%.0f,"
                   "%.0f,%.0f,%s,%.0f,%.0f,%.2f,%d\n",
                   r.workload.c_str(), r.params.c_str(), r.heap.c_str(), (unsigned long long)r.n,
                   (unsigned long long)r.m, (unsigned long long)r.ops.inserts,
                   (unsigned long long)r.ops.pops, (unsigned long long)r.ops.decreases,
                   r.median_ms, r.min_ms, r.ratio, r.pop_p50, r.pop_p99, r.pop_max, r.dec_p50,
                   r.dec_p99, r.dec_max, TICK_UNIT, extra(r, "lp_max_sets"),
                   extra(r, "lp_max_s1"), extra(r, "lp_avg_s1"), r.correct ? 1 : 0);
    std::fflush(f_);
  }
};

}  // namespace pqbench