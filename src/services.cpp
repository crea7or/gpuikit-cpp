#include <gpui_kit/flow.h>
#include "cache_store.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
namespace gpui_kit {
namespace {
constexpr auto max_language_bytes = 64;
constexpr auto max_source_bytes = 65536;
constexpr auto work_budget_ms = 50;
}  // namespace

struct Highlighter::Impl {
  struct Key {
    uint64_t revision, theme;
    std::string language, source;
    bool operator==(const Key&) const = default;
  };
  using Result = std::shared_ptr<const std::vector<HighlightSpan>>;
  struct Cached {
    Key key;
    Result result;
  };
  struct Work {
    gpui::Id id;
    std::weak_ptr<void> owner;
    uint64_t ticket;
    Key key;
    Result result;
  };
  // Callbacks can own UI objects. They never reach the worker, and stale ones
  // are destroyed on the calling thread after the lock is released.
  struct Request {
    uint64_t ticket;
    Callback callback;
  };
  using Requests = std::map<gpui::Id, Request>;
  std::mutex mutex;
  std::condition_variable_any ready;
  std::deque<Work> pending, completed;
  Requests current;
  static constexpr size_t byte_limit = 6 * 1024 * 1024;
  detail::Store<Cached> cache;
  size_t capacity;
  uint64_t serial = 0;
  std::jthread worker;
  explicit Impl(size_t n)
      : cache(n, byte_limit), capacity(n), worker([this](std::stop_token stop) {
          while (!stop.stop_requested()) {
            std::unique_lock lock(mutex);
            if (!ready.wait(lock, stop, [&] {
                  return !pending.empty();
                }))
              return;
            auto work = std::move(pending.front());
            pending.pop_front();
            lock.unlock();
            if (!work.owner.expired()) {
              auto start = std::chrono::steady_clock::now();
              auto spans = highlight(work.key.language, work.key.source);
              if (std::chrono::steady_clock::now() - start > std::chrono::milliseconds(work_budget_ms))
                spans.clear();
              spans.shrink_to_fit();
              work.result = std::make_shared<const std::vector<HighlightSpan>>(std::move(spans));
            }
            lock.lock();
            auto it = current.find(work.id);
            if (it != current.end() && it->second.ticket == work.ticket) {
              if (work.result) {
                const auto cost = sizeof(Cached) + work.key.source.capacity() + work.key.language.capacity() +
                                  work.result->capacity() * sizeof(HighlightSpan);
                cache.insert({std::move(work.key), work.result}, cost);
              }
              completed.push_back(std::move(work));
            }
          }
        }) {}
  // The caller must destroy the returned request without holding the mutex.
  [[nodiscard]] Requests::node_type clear(gpui::Id id) {
    auto matches = [id](auto& w) {
      return w.id == id;
    };
    std::erase_if(pending, matches);
    std::erase_if(completed, matches);
    return current.extract(id);
  }
};
Highlighter::Highlighter(size_t capacity) : impl(std::make_shared<Impl>(capacity)) {}
Highlighter::~Highlighter() = default;
bool Highlighter::request(gpui::Id id,
                          std::weak_ptr<void> owner,
                          uint64_t revision,
                          uint64_t theme,
                          std::string_view language,
                          std::string_view source,
                          Callback callback) {
  auto& p = *impl;
  Impl::Requests::node_type stale;
  std::lock_guard lock(p.mutex);
  stale = p.clear(id);
  if (!callback || owner.expired() || p.current.size() >= p.capacity || source.size() > max_source_bytes ||
      language.size() > max_language_bytes)
    return false;
  auto ticket = ++p.serial;
  const auto* hit = p.cache.find([&](const auto& item) {
    return item.key.revision == revision && item.key.theme == theme && item.key.language == language &&
           item.key.source == source;
  });
  if (hit)
    p.completed.push_back({id, owner, ticket, {}, hit->result});
  else
    p.pending.push_back({id, owner, ticket, {revision, theme, std::string(language), std::string(source)}, {}});
  p.current.emplace(id, Impl::Request{ticket, std::move(callback)});
  if (!hit)
    p.ready.notify_one();
  return true;
}
CacheStats Highlighter::stats() const {
  std::lock_guard lock(impl->mutex);
  return impl->cache.snapshot();
}
void Highlighter::clear_cache() {
  std::lock_guard lock(impl->mutex);
  impl->cache.trim(0);
}
void Highlighter::cancel(gpui::Id id) {
  Impl::Requests::node_type stale;
  std::lock_guard lock(impl->mutex);
  stale = impl->clear(id);
}
size_t Highlighter::dispatch() {
  // A callback may destroy this highlighter.
  const auto state = impl;
  size_t count = 0;
  while (state.use_count() > 1) {
    std::unique_lock lock(state->mutex);
    if (state->completed.empty())
      break;
    auto work = std::move(state->completed.front());
    state->completed.pop_front();
    auto request = state->current.extract(work.id);
    lock.unlock();
    if (auto owner = work.owner.lock()) {
      request.mapped().callback(*work.result);
      ++count;
    }
  }
  return count;
}
}  // namespace gpui_kit
