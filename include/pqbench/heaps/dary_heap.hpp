// References
//   J. W. J. Williams. Algorithm 232: Heapsort. Communications of the ACM 7(6),
//     1964. https://doi.org/10.1145/512274.512284            (binary heap, d = 2)
//   D. B. Johnson. Priorities in heaps and their application to network
//     algorithms. Information Processing Letters 4(3), 1975.
//     https://doi.org/10.1016/0020-0190(75)90001-0           (d-ary heaps)
//   D. H. Larkin, S. Sen, R. E. Tarjan. A back-to-basics empirical study of
//     priority queues. ALENEX 2014. https://arxiv.org/abs/1403.0252
//     (implicit 4-ary heaps were among the fastest in that study)
//
// Two variants, same interface (init / insert / decrease / pop / stats):
//
//   DaryHeap<D>        "indirect" layout: the heap array holds ids only;
//                      keys live in key_[id]. Every comparison costs an extra
//                      indirect load.
//   DaryHeapInline<D>  "inline" layout: the heap array holds {key, id} pairs,
//                      so the keys of a node's D children are contiguous.
//                      This is the layout to compare against Larkin et al.
//
// Both use a position map pos_[id] -> index in the heap array for decrease-key.
//
// Deviations from the reference papers (intentional):
//   - Min-heap (Williams' heapsort uses a max-heap).
//   - 0-indexed: parent(i) = (i-1)/D, children(i) = D*i+1 .. D*i+D
//     (Williams uses 1-indexed arrays).
//   - Decrease-key via a position map (absent from Williams; standard since
//     Johnson for network algorithms).
//   - Ties broken by id through key_less(), making runs deterministic.
//   - Sift-up / sift-down use the "hole" technique: the moving element is held
//     aside and parents/children are shifted into the gap, instead of swapping
//     at each level. Same comparisons, fewer writes.
//   - No cache-line alignment of child groups is done here.
//
// Complexity: insert, decrease-key O(log_d n); pop O(d log_d n).
//
// Preconditions (checked by assert in debug builds):
//   insert:   id < cap and id not already in the heap
//   decrease: id in the heap and new key <= current key
//   pop:      heap not empty
#pragma once

#include <algorithm>
#include <cassert>
#include <vector>

#include "pqbench/common.hpp"

namespace pqbench {

// ---------------------------------------------------------------------------
// Indirect layout: heap of ids, keys in a separate id-indexed array.
// ---------------------------------------------------------------------------
template <int D>
class DaryHeap {
  static_assert(D >= 2, "arity must be at least 2");

 public:
  static const char* name() {
    if constexpr (D == 2) return "binary";
    else if constexpr (D == 4) return "4-ary";
    else if constexpr (D == 8) return "8-ary";
    else return "d-ary";
  }

  void init(u32 cap) {
    a_.clear();
    a_.reserve(cap);
    pos_.assign(cap, NIL);
    key_.assign(cap, 0);
  }
  bool empty() const { return a_.empty(); }

  void insert(u32 id, u64 k) {
    assert(id < pos_.size() && pos_[id] == NIL);
    key_[id] = k;
    a_.push_back(id);
    sift_up(a_.size() - 1);
  }
  void decrease(u32 id, u64 k) {
    assert(id < pos_.size() && pos_[id] != NIL);
    assert(k <= key_[id]);
    key_[id] = k;
    sift_up(pos_[id]);
  }
  u32 pop(u64& k) {
    assert(!a_.empty());
    u32 r = a_[0];
    k = key_[r];
    a_[0] = a_.back();
    a_.pop_back();
    if (!a_.empty()) sift_down(0);
    pos_[r] = NIL;
    return r;
  }
  void stats(Stats&) const {}

 private:
  std::vector<u32> a_;    // heap-ordered ids
  std::vector<u32> pos_;  // id -> index in a_
  std::vector<u64> key_;  // id -> key

  bool lt(u32 x, u32 y) const { return key_less(key_[x], x, key_[y], y); }

  void sift_up(size_t i) {
    u32 x = a_[i];
    while (i > 0) {
      size_t p = (i - 1) / D;
      if (!lt(x, a_[p])) break;
      a_[i] = a_[p];
      pos_[a_[i]] = (u32)i;
      i = p;
    }
    a_[i] = x;
    pos_[x] = (u32)i;
  }
  void sift_down(size_t i) {
    u32 x = a_[i];
    const size_t n = a_.size();
    for (;;) {
      size_t c = D * i + 1;
      if (c >= n) break;
      size_t best = c, end = std::min(n, c + D);
      for (size_t j = c + 1; j < end; j++)
        if (lt(a_[j], a_[best])) best = j;
      if (!lt(a_[best], x)) break;
      a_[i] = a_[best];
      pos_[a_[i]] = (u32)i;
      i = best;
    }
    a_[i] = x;
    pos_[x] = (u32)i;
  }
};

// ---------------------------------------------------------------------------
// Inline layout: heap of {key, id} pairs; comparisons touch only a_.
// ---------------------------------------------------------------------------
template <int D>
class DaryHeapInline {
  static_assert(D >= 2, "arity must be at least 2");

 public:
  static const char* name() {
    if constexpr (D == 2) return "binary-inline";
    else if constexpr (D == 4) return "4-ary-inline";
    else if constexpr (D == 8) return "8-ary-inline";
    else return "d-ary-inline";
  }

  void init(u32 cap) {
    a_.clear();
    a_.reserve(cap);
    pos_.assign(cap, NIL);
  }
  bool empty() const { return a_.empty(); }

  void insert(u32 id, u64 k) {
    assert(id < pos_.size() && pos_[id] == NIL);
    a_.push_back({k, id});
    sift_up(a_.size() - 1);
  }
  void decrease(u32 id, u64 k) {
    assert(id < pos_.size() && pos_[id] != NIL);
    size_t i = pos_[id];
    assert(k <= a_[i].key);
    a_[i].key = k;
    sift_up(i);
  }
  u32 pop(u64& k) {
    assert(!a_.empty());
    Entry r = a_[0];
    k = r.key;
    a_[0] = a_.back();
    a_.pop_back();
    if (!a_.empty()) sift_down(0);
    pos_[r.id] = NIL;
    return r.id;
  }
  void stats(Stats&) const {}

 private:
  struct Entry {
    u64 key;
    u32 id;
  };

  std::vector<Entry> a_;  // heap-ordered {key, id}
  std::vector<u32> pos_;  // id -> index in a_

  static bool lt(const Entry& x, const Entry& y) {
    return key_less(x.key, x.id, y.key, y.id);
  }

  void sift_up(size_t i) {
    Entry x = a_[i];
    while (i > 0) {
      size_t p = (i - 1) / D;
      if (!lt(x, a_[p])) break;
      a_[i] = a_[p];
      pos_[a_[i].id] = (u32)i;
      i = p;
    }
    a_[i] = x;
    pos_[x.id] = (u32)i;
  }
  void sift_down(size_t i) {
    Entry x = a_[i];
    const size_t n = a_.size();
    for (;;) {
      size_t c = D * i + 1;
      if (c >= n) break;
      size_t best = c, end = std::min(n, c + D);
      for (size_t j = c + 1; j < end; j++)
        if (lt(a_[j], a_[best])) best = j;
      if (!lt(a_[best], x)) break;
      a_[i] = a_[best];
      pos_[a_[i].id] = (u32)i;
      i = best;
    }
    a_[i] = x;
    pos_[x.id] = (u32)i;
  }
};

using BinaryHeap = DaryHeap<2>;
using QuaternaryHeap = DaryHeap<4>;
using BinaryHeapInline = DaryHeapInline<2>;
using QuaternaryHeapInline = DaryHeapInline<4>;

}  // namespace pqbench