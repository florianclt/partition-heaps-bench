// Every heap in include/pqbench/heaps/ implements the same interface
// (static polymorphism, no virtual calls in the hot path):
//
//   static const char* name();
//   void init(u32 capacity);           items are integer ids in [0, capacity)
//   bool empty() const;
//   void insert(u32 id, u64 key);
//   void decrease(u32 id, u64 key);    new key <= current key
//   u32  pop(u64& key);                remove and return the minimum
//   void stats(Stats&) const;          optional structure-specific counters
//
// Keys are ordered as (key, id) pairs, so ties are broken identically in every
// heap and all heaps extract items in exactly the same order.
#pragma once

#include <cstdint>
#include <limits>
#include <map>
#include <string>

#if defined(__x86_64__) || defined(__i386__)
#include <x86intrin.h>
#endif
#include <chrono>

namespace pqbench {

using u32 = std::uint32_t;
using u64 = std::uint64_t;

inline constexpr u32 NIL = 0xFFFFFFFFu;
inline constexpr u64 INF = std::numeric_limits<u64>::max();

using Stats = std::map<std::string, double>;

inline bool key_less(u64 ka, u32 a, u64 kb, u32 b) {
  return ka < kb || (ka == kb && a < b);
}

// Time-stamp counter for per-operation latency (cycles on x86, ns elsewhere).
#if defined(__x86_64__) || defined(__i386__)
inline u64 ticks() { return __rdtsc(); }
inline constexpr const char* TICK_UNIT = "cycles";
#else
inline u64 ticks() {
  using namespace std::chrono;
  return (u64)duration_cast<nanoseconds>(
      steady_clock::now().time_since_epoch()).count();
}
#endif

}  // namespace pqbench