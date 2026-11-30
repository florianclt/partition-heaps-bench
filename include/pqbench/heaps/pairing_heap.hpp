// References
//   M. L. Fredman, R. Sedgewick, D. D. Sleator, R. E. Tarjan. The pairing heap:
//     a new form of self-adjusting heap. Algorithmica 1(1), 1986.
//     https://doi.org/10.1007/BF01840439
//   S. Pettie. Towards a final analysis of pairing heaps. FOCS 2005.
//     https://doi.org/10.1109/SFCS.2005.75
//     (decrease-key is O(2^{2 sqrt(log log n)}) amortized; exact bound open)
//   D. H. Larkin, S. Sen, R. E. Tarjan. ALENEX 2014.
//     https://arxiv.org/abs/1403.0252  (pairing consistently beat Fibonacci)
//
// Complexity (amortized): insert O(1), pop O(log n), decrease-key o(log n).
#pragma once

#include <utility>
#include <vector>

#include "pqbench/common.hpp"

namespace pqbench {

class PairingHeap {
 public:
  static const char* name() { return "pairing"; }

  void init(u32 cap) {
    child_.assign(cap, NIL);
    sib_.assign(cap, NIL);
    prev_.assign(cap, NIL);
    key_.assign(cap, 0);
    root_ = NIL;
    tmp_.clear();
  }
  bool empty() const { return root_ == NIL; }

  void insert(u32 id, u64 k) {
    key_[id] = k;
    child_[id] = sib_[id] = prev_[id] = NIL;
    root_ = (root_ == NIL) ? id : link(root_, id);
    prev_[root_] = NIL;
  }

  void decrease(u32 id, u64 k) {
    key_[id] = k;
    if (id == root_) return;
    cut(id);
    root_ = link(root_, id);
    prev_[root_] = NIL;
  }

  // Two-pass pairing: link children left to right in pairs, then fold the
  // resulting trees right to left.
  u32 pop(u64& k) {
    u32 r = root_;
    k = key_[r];
    tmp_.clear();
    u32 c = child_[r];
    while (c != NIL) {
      u32 a = c, b = sib_[a];
      sib_[a] = prev_[a] = NIL;
      if (b == NIL) {
        tmp_.push_back(a);
        break;
      }
      u32 next = sib_[b];
      sib_[b] = prev_[b] = NIL;
      tmp_.push_back(link(a, b));
      c = next;
    }
    if (tmp_.empty()) {
      root_ = NIL;
    } else {
      u32 res = tmp_.back();
      for (size_t i = tmp_.size() - 1; i-- > 0;) res = link(tmp_[i], res);
      root_ = res;
      prev_[root_] = NIL;
    }
    child_[r] = NIL;
    return r;
  }
  void stats(Stats&) const {}

 private:
  std::vector<u32> child_, sib_, prev_;
  std::vector<u64> key_;
  std::vector<u32> tmp_;
  u32 root_ = NIL;

  // Link two detached roots; the loser becomes the winner's first child.
  u32 link(u32 a, u32 b) {
    if (key_less(key_[b], b, key_[a], a)) std::swap(a, b);
    sib_[b] = child_[a];
    if (child_[a] != NIL) prev_[child_[a]] = b;
    prev_[b] = a;
    child_[a] = b;
    return a;
  }
  // Detach the subtree rooted at id from its parent / sibling list.
  void cut(u32 id) {
    u32 p = prev_[id];
    if (child_[p] == id) child_[p] = sib_[id];
    else sib_[p] = sib_[id];
    if (sib_[id] != NIL) prev_[sib_[id]] = p;
    sib_[id] = prev_[id] = NIL;
  }
};

}  // namespace pqbench