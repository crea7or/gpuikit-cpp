#pragma once
#include <gpui_kit/cache.h>
#include <algorithm>
#include <list>
namespace gpui_kit::detail {
// Limit both entry count and cost. Sample distinct demand over a window so
// a short burst of hits does not immediately evict the rest of a working set.
template <class Item>
class Store {
  struct Entry {
    Item item;
    size_t cost, stamp;
  };
  std::list<Entry> recent;
  size_t limit, budget, tick = 0, distinct = 0;
  static constexpr size_t window = 32, contraction = 4;
  void pop() {
    stats.bytes -= recent.back().cost;
    recent.pop_back();
    --stats.entries;
    ++stats.evictions;
  }

  CacheStats stats;

 public:
  CacheStats snapshot() const noexcept { return stats; }
  const Item* victim(size_t cost) const {
    if (recent.empty() || (recent.size() < limit && stats.bytes + cost <= budget))
      return nullptr;
    return &recent.back().item;
  }
  void reused() noexcept {
    --stats.misses;
    ++stats.hits;
  }
  Store(size_t count, size_t bytes) : limit(count), budget(bytes) {}
  void trim(size_t keep) {
    while (recent.size() > keep)
      pop();
  }
  template <class Match>
  const Item* find(Match match) {
    auto it = std::ranges::find_if(recent, match, &Entry::item);
    const bool hit = it != recent.end();
    if (hit) {
      if (it->stamp / window != tick / window)
        ++distinct;
      it->stamp = tick;
      recent.splice(recent.begin(), recent, it);
      ++stats.hits;
    } else {
      ++distinct;
      ++stats.misses;
    }
    if (++tick % window == 0) {
      if (distinct * contraction <= window && distinct < recent.size())
        trim(distinct);
      distinct = 0;
    }
    return hit ? &recent.front().item : nullptr;
  }
  void insert(Item item, size_t cost) {
    if (!limit || cost > budget)
      return;
    recent.push_front({std::move(item), cost, tick - 1});
    stats.bytes += cost;
    ++stats.entries;
    while (stats.bytes > budget || recent.size() > limit)
      pop();
  }
};
// Drop storage only after a sustained contraction.
class Demand {
  size_t peak = 0, quiet = 0;

 public:
  bool smaller(size_t current) {
    constexpr size_t frames = 8, factor = 4, floor = 32;
    peak = std::max(peak, current);
    if (peak < floor || current > peak / factor)
      quiet = 0;
    else if (++quiet == frames) {
      peak = current;
      quiet = 0;
      return true;
    }
    return false;
  }
};
}  // namespace gpui_kit::detail
