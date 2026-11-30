// Every heap is driven with random insert / decrease-key / pop sequences and
// compared, operation by operation, against std::set as a reference.
// Adversarial cases from the paper are included (decrease the max to below the
// min, many equal keys, bursts of inserts below the minimum).
// Both d-ary layouts are tested: indirect (DaryHeap) and inline (DaryHeapInline).

#include <cstdio>
#include <random>
#include <set>
#include <utility>
#include <vector>

#include "pqbench/heaps/dary_heap.hpp"
#include "pqbench/heaps/pairing_heap.hpp"
#include "pqbench/heaps/lp_heap.hpp"

using namespace pqbench;

static int failures = 0;

template <class Heap>
void differential(const char* scenario, u64 seed, u32 ops, u64 key_range, int adversarial) {
  std::mt19937_64 r(seed);
  Heap h;
  h.init(ops);
  std::set<std::pair<u64, u32>> ref;
  std::vector<u64> key(ops, 0);
  std::vector<char> alive(ops, 0);
  std::vector<u32> live;
  u32 next = 0;
  for (u32 step = 0; step < ops * 2 && next < ops; step++) {
    int op = (int)(r() % 10);
    if (op < 4 || ref.empty()) {  // insert
      u32 id = next++;
      u64 k = r() % key_range;
      if (adversarial == 2 && !ref.empty() && ref.begin()->first > 0) k = ref.begin()->first - 1;
      h.insert(id, k);
      key[id] = k; alive[id] = 1; live.push_back(id);
      ref.insert({k, id});
    } else if (op < 7) {  // decrease
      u32 id = live[r() % live.size()];
      if (!alive[id]) continue;
      if (adversarial == 1) id = std::prev(ref.end())->second;  // decrease the max
      u64 k = adversarial == 1 ? (ref.begin()->first > 0 ? ref.begin()->first - 1 : 0)
                               : (key[id] ? r() % (key[id] + 1) : 0);
      if (k > key[id]) continue;
      ref.erase({key[id], id});
      h.decrease(id, k);
      key[id] = k;
      ref.insert({k, id});
    } else {  // pop
      u64 k;
      u32 id = h.pop(k);
      auto expect = *ref.begin();
      ref.erase(ref.begin());
      alive[id] = 0;
      if (id != expect.second || k != expect.first) {
        std::printf("FAIL %-14s %-14s seed=%llu: got (%llu,%u) expected (%llu,%u)\n", Heap::name(),
                    scenario, (unsigned long long)seed, (unsigned long long)k, id,
                    (unsigned long long)expect.first, expect.second);
        failures++;
        return;
      }
    }
  }
  while (!ref.empty()) {  // drain
    u64 k;
    u32 id = h.pop(k);
    auto expect = *ref.begin();
    ref.erase(ref.begin());
    if (id != expect.second || k != expect.first) {
      std::printf("FAIL %-14s %-14s (drain) seed=%llu: got (%llu,%u) expected (%llu,%u)\n",
                  Heap::name(), scenario, (unsigned long long)seed, (unsigned long long)k, id,
                  (unsigned long long)expect.first, expect.second);
      failures++;
      return;
    }
  }
  if (!h.empty()) {
    std::printf("FAIL %-14s %-14s heap not empty after drain\n", Heap::name(), scenario);
    failures++;
  }
}

template <class Heap>
void suite() {
  for (u64 s = 1; s <= 20; s++) {
    differential<Heap>("random", s, 5000, 1ull << 40, 0);
    differential<Heap>("many-ties", s, 5000, 8, 0);
    differential<Heap>("max-to-min", s, 3000, 1ull << 20, 1);
    differential<Heap>("below-min", s, 3000, 1ull << 20, 2);
  }
  std::printf("%-14s done\n", Heap::name());
}

int main() {
  // indirect layout (ids in the heap array, keys in key_[id])
  suite<BinaryHeap>();
  suite<QuaternaryHeap>();
  suite<DaryHeap<8>>();
  // inline layout ({key, id} pairs in the heap array)
  suite<BinaryHeapInline>();
  suite<QuaternaryHeapInline>();
  suite<DaryHeapInline<8>>();

  suite<PairingHeap>();
  suite<LPHeap>();
  std::printf(failures ? "\n%d FAILURE(S)\n" : "\nall tests passed\n", failures);
  return failures ? 1 : 0;
}