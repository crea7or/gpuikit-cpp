#include <gpui_kit/flow.h>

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
  struct Work {
    gpui::Id id;
    std::weak_ptr<void> owner;
    uint64_t ticket;
    Key key;
    std::vector<HighlightSpan> result;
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
  std::deque<std::pair<Key, std::vector<HighlightSpan>>> cache;
  size_t capacity;
  uint64_t serial = 0;
  std::jthread worker;
  explicit Impl(size_t n)
      : capacity(n), worker([this](std::stop_token stop) {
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
              auto hit = std::find_if(cache.begin(), cache.end(), [&](auto& entry) {
                return entry.first == work.key;
              });
              if (hit != cache.end())
                work.result = hit->second;
              else {
                auto start = std::chrono::steady_clock::now();
                work.result = highlight(work.key.language, work.key.source);
                if (std::chrono::steady_clock::now() - start > std::chrono::milliseconds(work_budget_ms))
                  work.result.clear();
                cache.emplace_front(work.key, work.result);
                if (cache.size() > capacity)
                  cache.pop_back();
              }
            }
            lock.lock();
            auto it = current.find(work.id);
            if (it != current.end() && it->second.ticket == work.ticket)
              completed.push_back(std::move(work));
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
                          std::string language,
                          std::string source,
                          Callback callback) {
  auto& p = *impl;
  Impl::Requests::node_type stale;
  std::lock_guard lock(p.mutex);
  stale = p.clear(id);
  if (!callback || owner.expired() || p.current.size() >= p.capacity || source.size() > max_source_bytes ||
      language.size() > max_language_bytes)
    return false;
  auto ticket = ++p.serial;
  p.pending.push_back({id, owner, ticket, {revision, theme, std::move(language), std::move(source)}, {}});
  p.current.emplace(id, Impl::Request{ticket, std::move(callback)});
  p.ready.notify_one();
  return true;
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
      request.mapped().callback(work.result);
      ++count;
    }
  }
  return count;
}
}  // namespace gpui_kit
