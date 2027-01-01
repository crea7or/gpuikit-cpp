#include <gpui_kit/events.h>
#include <gpui_kit/scroll.h>

#include <bit>
#include <cmath>
namespace gpui_kit {
using namespace std::chrono_literals;
namespace {
constexpr auto jump_height = 32.f;
constexpr auto jump_width = 110.f;
constexpr auto bar_width = 6.f;
constexpr auto min_thumb_length = 18.;
constexpr auto rounding = 1e-6;
constexpr auto fade_duration_ms = 200.f;
constexpr auto fade_end = 2200ms;
constexpr auto fade_start = 2000ms;
}  // namespace

namespace {
void dimension(double x) {
  if (!std::isfinite(x) || x < 0)
    throw std::invalid_argument("dimension");
}
bool valid(Row row) {
  return row.key && row.height > 0 && std::isfinite(row.height);
}
// Update the hidden part of the first visible row when its height changes. If
// the row no longer reaches the view, keep the rows below it in place.
double hidden_part(double hidden, double before, double after) {
  return hidden < after ? hidden : std::max(0., after - (before - hidden));
}
}  // namespace
float Scrollbar::opacity(std::chrono::milliseconds dt, bool hovered, bool reduced) {
  using namespace std::chrono_literals;
  if (dt < 0ms)
    throw std::invalid_argument("negative frame time");
  if (hovered || grip)
    reveal();
  else
    idle += std::min(fade_end - idle, dt);
  if (idle < fade_start)
    return 1;
  if (reduced)
    return 0;
  return static_cast<float>((fade_end - idle).count()) / fade_duration_ms;
}
void Scrollbar::resize(double content, double viewport) {
  dimension(content);
  dimension(viewport);
  extent_ = content;
  view_ = viewport;
  pos_ = std::min(pos_, limit());
  if (limit() == 0)
    cancel();
}
double Scrollbar::wheel(double delta) {
  if (!std::isfinite(delta))
    throw std::invalid_argument("wheel");
  auto before = pos_;
  pos_ = std::clamp(pos_ + delta, 0., limit());
  if (pos_ != before)
    reveal();
  return delta - (pos_ - before);
}
std::pair<double, double> Scrollbar::thumb(double track) const {
  dimension(track);
  auto len = limit() != 0 ? std::min(track, std::max(min_thumb_length, track * view_ / extent_)) : track;
  return {limit() != 0 ? (track - len) * pos_ / limit() : 0., len};
}
void Scrollbar::press(double at, double track) {
  cancel();
  auto [top, len] = thumb(track);
  if (at < top || at > top + len)
    wheel(at < top ? -view_ : view_);
  else if (len > 0)
    grip = (at - top) / len;
}
void Scrollbar::drag(double at, double track) {
  auto len = thumb(track).second;
  if (grip && track > len && std::isfinite(at)) {
    const auto travel = track - len, top = at - *grip * len;
    // Rounding must not leave the thumb just short of the end.
    pos_ = travel - top < rounding ? limit() : std::max(0., top / travel) * limit();
  }
}
double MessageScroller::prefix(size_t i) const {
  if (i == size())
    return sums[1];
  double value = 0;
  for (i += sums.size() / 2; i > 1; i /= 2)
    if (i % 2)
      value += sums[i - 1];
  return value;
}
size_t MessageScroller::first(double y) const {
  if (y >= sums[1])
    return size();
  size_t node = 1;
  while (node < sums.size() / 2) {
    node *= 2;
    if (y >= sums[node])
      y -= sums[node++];
  }
  return node - sums.size() / 2;
}
void MessageScroller::restore(double y) {
  if (search)
    if (auto target = find(*search))
      y = prefix(*target);
  position = tail ? limit() : std::clamp(y, 0., limit());
  // The end can reach the view when rows shrink or the view grows. Follow it
  // again, unless a jump still holds its target.
  if (!tail && !search && position >= limit()) {
    tail = true;
    unseen.clear();
  }
}
void MessageScroller::resize(double h) {
  dimension(h);
  viewport = h;
  restore(position);
}
void MessageScroller::seek(double y) {
  if (!std::isfinite(y))
    throw std::invalid_argument("offset");
  // Scrolling up cannot leave the end while every row fits in the view.
  tail = std::max(y, 0.) >= limit();
  search.reset();
  if (tail)
    unseen.clear();
  restore(y);
}
bool MessageScroller::jump(gpui::Id key) {
  auto i = find(key);
  if (!i)
    return false;
  tail = false;
  search = key;
  restore(prefix(*i));
  return true;
}
bool MessageScroller::reset(std::span<const Row> batch) {
  MessageScroller next;
  next.viewport = viewport;
  next.epoch = epoch;
  next.scrollbar = scrollbar;
  next.jump_button = jump_button;
  if (!next.append(batch))
    return false;
  next.epoch = epoch + 1;
  *this = std::move(next);
  return true;
}
// Recompute the ancestors of an inclusive range of leaves.
void MessageScroller::refresh_sums(size_t first, size_t last) {
  const auto base = sums.size() / 2;
  for (first += base, last += base; first > 1;) {
    first /= 2;
    last /= 2;
    for (auto n = first; n <= last; ++n)
      sums[n] = sums[2 * n] + sums[2 * n + 1];
  }
}
// Schedule new rows and their neighbors for measurement.
void MessageScroller::forget(size_t start, size_t inserted) {
  scan = std::min(scan, start);
  const auto last = std::min(size(), start + inserted + 1);
  for (auto i = start ? start - 1 : 0; i < last; ++i)
    measured.erase(rows[i].key);
  if (!rows.empty())
    measured.erase(rows.back().key);
  if (scan)
    --scan;
}
bool MessageScroller::append_rows(std::span<const Row> batch, std::unordered_map<gpui::Id, size_t>& added) {
  const auto start = size(), count = start + batch.size();
  decltype(unseen) incoming;
  if (!tail) {
    for (const auto& row : batch)
      incoming.insert(row.key);
    unseen.reserve(unseen.size() + incoming.size());
  }
  // Reserve all storage first so that publication cannot fail.
  if (rows.capacity() < count)
    rows.reserve(std::max(count, 2 * start));
  if (static_cast<double>(index.bucket_count()) * index.max_load_factor() < static_cast<double>(count))
    index.reserve(std::max(count, 2 * start));
  if (const auto base = sums.size() / 2; base < count) {
    const auto wider = std::bit_ceil(count);
    std::vector<double> tree(2 * wider);
    std::ranges::copy(std::span(sums).subspan(base, start), tree.begin() + static_cast<std::ptrdiff_t>(wider));
    sums.swap(tree);
    if (start)
      refresh_sums(0, start - 1);
  }
  const auto leaf = sums.size() / 2 + start;
  for (size_t i = 0; i < batch.size(); ++i)
    sums[leaf + i] = batch[i].height;
  refresh_sums(start, count - 1);
  if (!std::isfinite(sums[1])) {
    std::fill_n(sums.begin() + static_cast<std::ptrdiff_t>(leaf), batch.size(), 0.);
    refresh_sums(start, count - 1);
    return false;
  }
  rows.insert(rows.end(), batch.begin(), batch.end());
  index.merge(added);
  if (!incoming.empty())
    unseen.merge(incoming);
  forget(start, batch.size());
  ++epoch;
  restore(position);
  return true;
}
bool MessageScroller::splice(size_t start, size_t remove, std::span<const Row> insert) {
  if (start > size() || remove > size() - start)
    return false;
  if (!remove && insert.empty())
    return true;
  // Replacing rows in place only changes their heights and measurement state.
  // The existing transaction validates all heights and rolls back overflow.
  if (remove == insert.size() &&
      std::ranges::equal(insert, std::span(rows).subspan(start, remove), {}, &Row::key, &Row::key)) {
    if (!remeasure(epoch, insert))
      return false;
    forget(start, remove);
    ++epoch;
    return true;
  }
  // The rows before the splice move when it is closer to the beginning.
  const auto head = start, rest = size() - start - remove;
  const bool shift_head = head < rest;
  const auto next_origin = shift_head ? origin + remove - insert.size() : origin;
  decltype(index) added;
  added.reserve(insert.size());
  for (size_t i = 0; i < insert.size(); ++i) {
    const auto& row = insert[i];
    if (!valid(row) || !added.emplace(row.key, start + i + next_origin).second)
      return false;
    if (auto old = find(row.key); old && (*old < start || *old - start >= remove))
      return false;
  }
  if (start == size())
    return append_rows(insert, added);
  std::vector<Row> next;
  next.reserve(size() - remove + insert.size());
  next.insert(next.end(), rows.begin(), rows.begin() + static_cast<std::ptrdiff_t>(start));
  next.insert(next.end(), insert.begin(), insert.end());
  next.insert(next.end(), rows.begin() + static_cast<std::ptrdiff_t>(start + remove), rows.end());
  auto base = std::bit_ceil(next.size());
  std::vector<double> tree(2 * base);
  for (size_t i = 0; i < next.size(); ++i)
    tree[base + i] = next[i].height;
  for (auto i = base; --i;)
    tree[i] = tree[i * 2] + tree[i * 2 + 1];
  if (!std::isfinite(tree[1]))
    return false;
  // Map a current row to its place after the splice.
  auto locate = [&](size_t i) -> std::optional<size_t> {
    if (i < start)
      return i;
    if (i - start >= remove)
      return i - remove + insert.size();
    auto found = added.find(rows[i].key);
    return found == added.end() ? std::nullopt : std::optional(found->second - next_origin);
  };
  auto desired = position;
  if (!tail && !rows.empty()) {
    auto anchor = std::min(first(position), size() - 1);
    auto i = anchor;
    while (i < size() && !locate(i))
      ++i;
    if (i == size()) {
      i = anchor;
      while (i && !locate(i))
        --i;
    }
    if (auto found = locate(i)) {
      desired = i == anchor ? hidden_part(position - prefix(i), rows[i].height, tree[base + *found]) : 0;
      for (auto n = base + *found; n > 1; n /= 2)
        if (n % 2)
          desired += tree[n - 1];
    } else
      desired = 0;
  }
  // Preserve each retained key's status, even when a reload changes order.
  // New replacements inherit the region's status. At a pure insertion
  // boundary the preceding row determines which region receives new rows.
  decltype(unseen) incoming;
  bool unread_region = remove ? unseen.contains(rows[start].key) : start && unseen.contains(rows[start - 1].key);
  for (const auto& row : insert) {
    if (index.contains(row.key))
      unread_region = unseen.contains(row.key);
    else if (unread_region)
      incoming.insert(row.key);
  }
  index.reserve(next.size());
  if (!incoming.empty())
    unseen.reserve(unseen.size() + incoming.size());
  // Allocations are complete. Publish the new rows, index and heights.
  for (size_t i = start; i < start + remove; ++i) {
    if (!added.contains(rows[i].key)) {
      unseen.erase(rows[i].key);
      if (search == rows[i].key)
        search.reset();
    }
    measured.erase(rows[i].key);
    index.erase(rows[i].key);
  }
  index.merge(added);
  rows.swap(next);
  sums.swap(tree);
  origin = next_origin;
  unseen.merge(incoming);
  if (remove != insert.size()) {
    const auto from = shift_head ? size_t{} : start + insert.size();
    const auto to = shift_head ? start : size();
    for (auto i = from; i < to; ++i)
      index.find(rows[i].key)->second = i + origin;
  }
  forget(start, insert.size());
  ++epoch;
  restore(desired);
  return true;
}
bool MessageScroller::remeasure(uint64_t generation, std::span<const Row> batch) {
  if (generation != epoch)
    return false;
  // Validate the whole transaction before changing any measured height.
  std::unordered_map<size_t, double> updates;
  auto start = size();
  for (auto r : batch) {
    if (!valid(r) || !index.contains(r.key))
      return false;
    auto i = row_at(r.key);
    updates[i] = r.height;
    start = std::min(start, i);
  }
  if (start == size())
    return true;
  auto anchor = first(position);
  auto within = position - prefix(anchor);
  auto update = [&](size_t i, double value) {
    auto n = sums.size() / 2 + i;
    sums[n] = value;
    while ((n /= 2) != 0)
      sums[n] = sums[2 * n] + sums[2 * n + 1];
  };
  for (auto [i, h] : updates)
    update(i, h);
  if (!std::isfinite(sums[1])) {
    for (auto& entry : updates)
      update(entry.first, rows[entry.first].height);
    return false;
  }
  if (const auto changed = updates.find(anchor); changed != updates.end())
    within = hidden_part(within, rows[anchor].height, changed->second);
  for (auto [i, h] : updates)
    rows[i].height = h;
  restore(prefix(anchor) + within);
  return true;
}
bool MessageScroller::reconcile(gpui::Id old, gpui::Id key) {
  if (!key || !index.contains(old) || index.contains(key))
    return false;
  auto i = row_at(old);
  auto entry = index.extract(old);
  entry.key() = key;
  index.insert(std::move(entry));
  rows[i].key = key;
  if (auto unread_key = unseen.extract(old); !unread_key.empty()) {
    unread_key.value() = key;
    unseen.insert(std::move(unread_key));
  }
  measured.erase(old);
  scan = std::min(scan, i);
  if (search == old)
    search = key;
  ++epoch;
  return true;
}
bool MessageScroller::invalidate_range(size_t start, size_t count) {
  if (start > size() || count > size() - start)
    return false;
  if (!count)
    return true;
  for (size_t i = start; i < start + count; ++i)
    measured.erase(rows[i].key);
  scan = std::min(scan, start);
  ++epoch;
  return true;
}
size_t MessageScroller::measure(uint64_t rev,
                                size_t budget,
                                const std::function<double(gpui::Id)>& fn,
                                size_t background_budget) {
  if (revision != rev) {
    revision = rev;
    scan = 0;
    decltype(measured){}.swap(measured);
    ++epoch;
  }
  if (!budget || !fn)
    return 0;
  auto version = epoch;
  std::vector<Row> updates;
  std::vector<gpui::Id> keys;
  auto add = [&](Row row) {
    if (version != epoch || measured.contains(row.key) || keys.size() == budget)
      return;
    keys.push_back(row.key);
    auto h = fn(row.key);
    if (version != epoch)
      return;
    if (!valid({row.key, h}))
      throw std::invalid_argument("row measurement");
    if (h != row.height)
      updates.push_back({row.key, h});
  };
  // Fill the viewport before spending the remaining budget offscreen.
  auto visible_rows = visible(0);
  for (auto item : visible_rows)
    add(item.row);
  budget = keys.size() + std::min(budget - keys.size(), background_budget);
  if (keys.size() < budget) {
    auto overscan = visible();
    for (auto item : overscan) {
      if (keys.size() == budget)
        break;
      if (item.top >= viewport || item.top + item.row.height <= 0)
        add(item.row);
    }
    visible_rows.swap(overscan);
  }
  auto cursor = scan;
  while (version == epoch && cursor < rows.size() && keys.size() < budget) {
    auto row = rows[cursor++];
    if (!std::ranges::any_of(visible_rows, [&](auto item) {
          return item.row.key == row.key;
        }))
      add(row);
  }
  if (!remeasure(version, updates))
    return 0;
  for (auto key : keys)
    measured[key] = rev;
  scan = cursor;
  return keys.size();
}
double MessageScroller::wheel(double delta) {
  if (!std::isfinite(delta))
    throw std::invalid_argument("wheel");
  auto old = position;
  if (delta != 0)
    seek(position + delta);
  return delta - (position - old);
}
float MessageScroller::transition(std::chrono::milliseconds elapsed, bool reduced) {
  if (elapsed.count() < 0)
    throw std::invalid_argument("negative duration");
  auto step = reduced ? 1.f : float(elapsed.count()) / transition_ms;
  progress = std::clamp(progress + (scrolled_up() ? step : -step), 0.f, 1.f);
  return progress;
}
bool MessageScroller::handle(const gpui::Event& e, gpui::Id target, const MessageRenderers& slots) {
  using gpui::Kind;
  if (e.kind == Kind::cancel) {
    bar.cancel();
    return false;
  }
  if (jump_button && target == slots.jump_id && is_activation(e)) {
    end();
    return true;
  }
  if (!scrollbar || !track || target != slots.thumb_id)
    return false;
  if (e.kind != Kind::down && e.kind != Kind::move && e.kind != Kind::up)
    return false;
  // Hovering must not move the list or stop it from following its tail.
  if (e.kind != Kind::down && !bar.dragging())
    return e.kind == Kind::up;
  // Rows or the offset can have changed since the last frame.
  sync_bar();
  const auto before = bar.offset();
  if (e.kind == Kind::down) {
    bar.press(e.y - track->y, track->h);
  } else {
    // A new message can resize the thumb while the pointer is stationary.
    if (e.y != last_thumb_y)
      bar.drag(e.y - track->y, track->h);
    if (e.kind == Kind::up)
      bar.cancel();
  }
  last_thumb_y = e.y;
  // The synchronized offset can differ from the position by a rounding error.
  if (bar.offset() != before)
    seek(bar.offset());
  return true;
}
void MessageScroller::sync_bar() {
  bar.resize(sums[1], viewport);
  bar.wheel(position - bar.offset());
}
std::vector<VisibleRow> MessageScroller::visible(double overdraw) const {
  dimension(overdraw);
  std::vector<VisibleRow> result;
  if (viewport == 0)
    return result;
  const auto shift = std::max(0., viewport - sums[1]) - position;
  for (auto i = first(-shift - overdraw); i < size(); ++i) {
    const auto top = prefix(i) + shift;
    if (top >= viewport + overdraw)
      break;
    result.push_back({rows[i], top});
  }
  return result;
}
void MessageScroller::present(gpui::Scene& scene, gpui::Rect box, const MessageRenderers& slots, double overdraw) {
  resize(std::max(0.f, box.h));
  track.reset();
  if (box.w <= 0 || box.h <= 0)
    return;
  for (auto [row, top] : visible(overdraw)) {
    auto item = slots.row(row, {box.x, box.y + static_cast<float>(top), box.w, static_cast<float>(row.height)});
    item.clip = box;
    if (item.automationId.empty())
      item.automationId = "message-" + std::to_string(row.key);
    if (size() <= std::numeric_limits<int>::max())
      item.position_in_set(static_cast<int>(row_at(row.key) + 1), static_cast<int>(size()));
    scene.add(std::move(item));
  }
  if (scrollbar && limit() > 0) {
    track = box;
    sync_bar();
    auto [y, h] = bar.thumb(viewport);
    auto w = std::min(bar_width, box.w);
    gpui::Element thumb{slots.thumb_id,
                        {box.x + box.w - w, box.y + static_cast<float>(y), w, static_cast<float>(h)},
                        "",
                        gpui::Role::slider};
    thumb.range = gpui::AccessibleRange{position, 0, limit()};
    thumb.accessibleName = "Scroll";
    scene.defer(std::move(thumb), 1);
  }
  if (jump_button && scrolled_up()) {
    auto w = std::min(box.w, jump_width), h = std::min(box.h, jump_height);
    gpui::Rect bounds{box.x + (box.w - w) / 2, box.y + box.h - h, w, h};
    scene.defer(slots.jump ? slots.jump(bounds) : gpui::Element{slots.jump_id, bounds, "Jump to end"}, 2);
  }
}
}  // namespace gpui_kit
