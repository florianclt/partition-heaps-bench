// Reference
//   G. S. Brodal, J. Iacono, C. M. Rysgaard, S. Wild. Partition-based simple
//     heaps. LATIN 2026. https://arxiv.org/abs/2603.01206
//     Section 2 (framework), Section 3 (LP heaps), Appendix A (reference code).
//   Pivot-forgetting rule adapted from: B. Sandlund, S. Wild. Lazy search trees.
//     FOCS 2020. https://arxiv.org/abs/2010.08840
//
// Structure (paper, Section 2)
//   Items are split into sets S_1, ..., S_l, each an UNSORTED doubly-linked list.
//   Every item of S_i is smaller than every item of S_j for i < j; pivots
//   p_2 <= ... <= p_l separate consecutive sets.
//
// Operations (paper, Section 3.1, Figure 3)
//   insert / decrease-key : binary search over the O(log n) pivots, append.
//   delete-min            : scan S_1, remove its minimum, split S_1 around its
//                           larger median (deterministic or randomized
//                           selection), then FORGET-PIVOTS.
//   FORGET-PIVOTS, rule (C): concatenate S_j and S_{j+1} whenever
//                           |S_j| + |S_{j+1}| < s(S_j), the number of items
//                           smaller than S_j. Lemma 3.1 gives l <= 2 lg n + 1.
//
// Bounds (amortized, Sections 3.3-3.5)
//   insert, decrease-key O(log log n); delete-min O(log n).
//   A single delete-min can cost Theta(|S_1|) = Theta(n): bounds are amortized
//   only. The benchmark measures this tail (pop_p99, pop_max, lp_max_s1).
//
// Implementation notes
//   - Lists are circular and stored in parallel arrays indexed by id (pool
//     layout), so concatenation is O(1) and there is no per-node allocation.
//   - The median is found with std::nth_element (introselect), i.e. the
//     randomized-selection option of Section 3.6.2, not median-of-medians.
//   - Pivots are (key, id) pairs; the sets vector doubles as the sorted pivot
//     array T of the paper and is rebuilt after each delete-min.
#pragma once

#include <algorithm>
#include <vector>

#include "pqbench/common.hpp"

namespace pqbench {

class LPHeap {
 public:
  static const char* name() { return "lp"; }

  void init(u32 cap) {
    nxt_.assign(cap, NIL);
    prv_.assign(cap, NIL);
    key_.assign(cap, 0);
    sets_.clear();
    sets_.push_back(Set{0, 0, NIL, 0});  // S_1, pivot = -infinity
    n_ = 0;
    max_sets_ = max_s1_ = sum_s1_ = pops_ = 0;
  }
  bool empty() const { return n_ == 0; }

  void insert(u32 id, u64 k) {
    key_[id] = k;
    append(sets_[find(k, id)], id);
    n_++;
  }

  void decrease(u32 id, u64 k) {
    remove(sets_[find(key_[id], id)], id);  // locate the old set by its key
    key_[id] = k;
    append(sets_[find(k, id)], id);
  }

  u32 pop(u64& k) {
    // S_1 may be empty after earlier pops; pull the next set forward.
    while (sets_[0].size == 0) {
      concat(sets_[0], sets_[1]);
      sets_.erase(sets_.begin() + 1);
    }
    Set& s1 = sets_[0];
    sum_s1_ += s1.size;
    pops_++;
    max_s1_ = std::max<u64>(max_s1_, s1.size);

    // Scan S_1 for its minimum.
    u32 best = s1.head, x = nxt_[s1.head];
    for (u64 i = 1; i < s1.size; i++, x = nxt_[x])
      if (key_less(key_[x], x, key_[best], best)) best = x;
    remove(s1, best);
    n_--;
    k = key_[best];

    // Split S_1 around its larger median into two new sets.
    if (s1.size >= 2) split_first();
    forget_pivots();
    max_sets_ = std::max<u64>(max_sets_, sets_.size());
    return best;
  }

  void stats(Stats& s) const {
    s["lp_max_sets"] = (double)max_sets_;
    s["lp_max_s1"] = (double)max_s1_;
    s["lp_avg_s1"] = pops_ ? (double)sum_s1_ / pops_ : 0.0;
  }

 private:
  struct Set {
    u64 pk;    // pivot key
    u32 pid;   // pivot id (tie-break)
    u32 head;  // any element of the circular list, NIL if empty
    u64 size;
  };

  std::vector<u32> nxt_, prv_;
  std::vector<u64> key_;
  std::vector<Set> sets_, scratch_;
  std::vector<u32> buf_;
  u64 n_ = 0;
  u64 max_sets_ = 0, max_s1_ = 0, sum_s1_ = 0, pops_ = 0;

  // --- circular doubly-linked list primitives -------------------------------
  void append(Set& s, u32 x) {
    if (s.head == NIL) {
      s.head = x;
      nxt_[x] = prv_[x] = x;
    } else {
      u32 h = s.head, t = prv_[h];
      nxt_[t] = x; prv_[x] = t; nxt_[x] = h; prv_[h] = x;
    }
    s.size++;
  }
  void remove(Set& s, u32 x) {
    if (s.size == 1) {
      s.head = NIL;
    } else {
      nxt_[prv_[x]] = nxt_[x];
      prv_[nxt_[x]] = prv_[x];
      if (s.head == x) s.head = nxt_[x];
    }
    s.size--;
  }
  void concat(Set& a, Set& b) {  // O(1); b becomes empty
    if (b.size == 0) return;
    if (a.size == 0) {
      a.head = b.head;
    } else {
      u32 ha = a.head, ta = prv_[ha], hb = b.head, tb = prv_[hb];
      nxt_[ta] = hb; prv_[hb] = ta; nxt_[tb] = ha; prv_[ha] = tb;
    }
    a.size += b.size;
    b.size = 0;
    b.head = NIL;
  }

  // Index of the set S_i with p_i <= (k, id) < p_{i+1}: binary search, O(log l).
  size_t find(u64 k, u32 id) const {
    size_t lo = 0, hi = sets_.size();
    while (lo + 1 < hi) {
      size_t mid = (lo + hi) / 2;
      if (!key_less(k, id, sets_[mid].pk, sets_[mid].pid)) lo = mid;
      else hi = mid;
    }
    return lo;
  }

  // Paper, Figure 3, LP-HEAP-DELETE-MIN lines 2-5.
  void split_first() {
    Set& s1 = sets_[0];
    buf_.clear();
    buf_.reserve(s1.size);
    u32 y = s1.head;
    for (u64 i = 0; i < s1.size; i++, y = nxt_[y]) buf_.push_back(y);
    const size_t m = (buf_.size() + 1) / 2;  // larger median
    std::nth_element(buf_.begin(), buf_.begin() + m, buf_.end(),
                     [&](u32 a, u32 b) { return key_less(key_[a], a, key_[b], b); });
    const u32 med = buf_[m];
    Set lo{s1.pk, s1.pid, NIL, 0}, hi{key_[med], med, NIL, 0};
    for (size_t i = 0; i < buf_.size(); i++) append(i < m ? lo : hi, buf_[i]);
    sets_[0] = lo;
    sets_.insert(sets_.begin() + 1, hi);
  }

  // Paper, Figure 3, FORGET-PIVOTS (rule (C)); also drops empty sets.
  void forget_pivots() {
    scratch_.clear();
    scratch_.push_back(sets_[0]);
    u64 outside = 0;  // s(A): number of items before the current set A
    for (size_t i = 1; i < sets_.size(); i++) {
      Set& last = scratch_.back();
      if (last.size == 0 || outside > last.size + sets_[i].size) {
        concat(last, sets_[i]);
      } else {
        outside += last.size;
        scratch_.push_back(sets_[i]);
      }
    }
    if (scratch_.size() >= 2 && scratch_.back().size == 0) scratch_.pop_back();
    sets_.swap(scratch_);
  }
};

}  // namespace pqbench