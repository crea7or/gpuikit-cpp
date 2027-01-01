#include "key_codes.h"
#include <gpui_kit/text.h>

#include <cmath>
#include <numeric>
#include <ranges>
namespace gpui_kit {
using namespace std::chrono_literals;
namespace {
constexpr auto blink_interval_ms = 500;

constexpr auto blink_duration = 5000ms;
constexpr auto below_center = 1.5f;
constexpr auto above_center = .5f;
constexpr auto caret_width = 1.f;
constexpr auto undo_interval = 750ms;
}  // namespace

using namespace std::chrono_literals;
namespace {
// Match Rust's ASCII whitespace rule. std::isspace depends on the C locale.
constexpr bool is_space(char c) {
  return c == ' ' || (c >= '\t' && c <= '\r');
}
}  // namespace
void VisualCarets::index(const gpui::TextLayout& shape) {
  if (source == &shape && !order.empty())
    return;
  clear();
  std::vector<gpui::Rect> boxes;
  boxes.reserve(shape.stops().size());
  for (auto b : shape.stops())
    boxes.push_back(shape.caret(b));
  std::vector<size_t> sorted(boxes.size());
  std::iota(sorted.begin(), sorted.end(), size_t{});
  std::ranges::stable_sort(sorted, [&](size_t i, size_t j) {
    const auto &a = boxes[i], &b = boxes[j];
    return a.y == b.y ? a.x < b.x : a.y < b.y;
  });
  rank.resize(sorted.size());
  for (size_t i = 0; i < sorted.size(); ++i)
    rank[sorted[i]] = i;
  order = std::move(sorted);
  source = &shape;
}
size_t VisualCarets::edge(const gpui::TextLayout& shape, bool last) {
  auto& stops = shape.stops();
  if (stops.empty())
    return 0;
  index(shape);
  return stops[last ? order.back() : order.front()];
}
size_t VisualCarets::step(const gpui::TextLayout& shape, size_t byte, bool right, std::optional<size_t> collapse) {
  auto& stops = shape.stops();
  if (stops.empty())
    return byte;
  index(shape);
  auto position = [&](size_t b) {
    auto i = std::lower_bound(stops.begin(), stops.end(), b);
    return rank.at(std::min(stops.size() - 1, size_t(i - stops.begin())));
  };
  auto pos = position(byte);
  if (collapse)
    pos = right ? std::max(pos, position(*collapse)) : std::min(pos, position(*collapse));
  else if (right && pos + 1 < order.size())
    ++pos;
  else if (!right && pos)
    --pos;
  return stops[order[pos]];
}
void Input::Model::Step::append(Change change) {
  changes.push_back(std::move(change));
  restored += changes.back().restore.size();
}
Input::Model::Change Input::Model::capture(gpui::TextRange range, size_t length) const {
  return {range.first, length, remembers ? text().substr(range.first, range.last - range.first) : std::string{}};
}
Input::Model::Step Input::Model::prepare(Change change) {
  // Reserve before publication so an allocation failure preserves both stacks.
  if (remembers && cursor == history.capacity() && cursor < history_limit) {
    history.reserve(std::min(history_limit, cursor * 2 + 1));
  }
  Step step{selection(), {}};
  step.append(std::move(change));
  return step;
}
void Input::Model::record(Step step) {
  if (!remembers)
    return;
  while (history.size() > cursor) {
    retained -= history.back().bytes();
    history.pop_back();
  }
  if (history.size() == history_limit) {
    retained -= history.front().bytes();
    history.erase(history.begin());
  }
  history.push_back(std::move(step));
  retained += history.back().bytes();
  cursor = history.size();
  trim();
}
// Drop the steps farthest from the current text until the rest fit.
void Input::Model::trim() noexcept {
  while (retained > history_bytes) {
    const auto behind = cursor, ahead = history.size() - cursor;
    if (std::max(behind, ahead) <= 1)
      return;
    const bool oldest = behind >= ahead;
    const auto step = oldest ? history.begin() : std::prev(history.end());
    retained -= step->bytes();
    history.erase(step);
    if (oldest)
      --cursor;
  }
}
void Input::Model::forget() {
  history.clear();
  retained = 0;
  cursor = 0;
  // A pending composition reserved a slot before publishing its text.
  if (pending)
    return;
  std::vector<Step>().swap(history);
  // The host keeps a snapshot for the current insertion batch.
  editable(std::nullopt);
  batching = false;
}
void Input::Model::change(std::string value, bool join, gpui::Kind kind) {
  const bool erase = kind != gpui::Kind::input;
  join = join && remembers;
  if (pending) {
    if (erase) {
      discard();
      return;
    }
    const auto length = value.size();
    commit(std::move(value));
    pending->changes.front().count = length;
    finish();
    return;
  }
  auto range = selection();
  if (erase) {
    value.clear();
    if (range.first == range.last) {
      const bool forward = kind != gpui::Kind::backspace;
      (forward ? range.last : range.first) = shaped().adjacent_stop(range.first, forward);
      if (range.first == range.last)
        return;
    }
  }
  if (join && !erase) {
    auto& previous = history.back().changes.back();
    if (previous.at + previous.count == range.first) {
      const auto length = value.size();
      commit(std::move(value));
      previous.count += length;
      return;
    }
  }
  // Extend a group directly without allocating a temporary one-change vector.
  auto delta = capture(range, value.size());
  std::optional<Step> step;
  if (join) {
    auto& changes = history.back().changes;
    if (changes.size() == changes.capacity())
      changes.reserve(changes.size() * 2);
  } else if (remembers)
    step = prepare(std::move(delta));
  if (!batching || erase) {
    // Reset host snapshots at explicit selection and deletion boundaries.
    editable(std::nullopt);
    batching = !erase && remembers;
    if (batching)
      begin_edit_group();
  }
  if (!erase)
    commit(std::move(value));
  else if (kind == gpui::Kind::backspace)
    backspace();
  else
    delete_forward();
  // Only insertion batches benefit from retaining the host snapshot.
  // A replacement already owns the erased bytes in the inverse change.
  if (range.first != range.last || !remembers) {
    editable(std::nullopt);
    batching = false;
  }
  if (join) {
    auto& group = history.back();
    const auto before = group.bytes();
    group.append(std::move(delta));
    retained += group.bytes() - before;
    trim();
  } else if (step)
    record(std::move(*step));
}
void Input::Model::compose(std::optional<gpui::TextRange> units, std::string value, gpui::TextRange relative) {
  const auto length = value.size();
  if (!pending) {
    auto step = prepare(capture(units ? from_utf16(*units) : selection(), length));
    editable(std::nullopt);
    batching = false;
    replace_and_mark(units, std::move(value), relative);
    pending = std::move(step);
  } else {
    replace_and_mark(units, std::move(value), relative);
    pending->changes.front().count = length;
  }
  if (!composition())
    finish();
}
void Input::Model::finish() {
  unmark();
  editable(std::nullopt);
  record(std::move(*pending));
  pending.reset();
}
bool Input::Model::replay(bool forward) {
  if (forward ? !can_redo() : !can_undo())
    return false;
  if (pending) {
    discard();
    return true;
  }
  auto& step = history[forward ? cursor : cursor - 1];
  auto updated = text();
  Step inverse{selection(), {}};
  inverse.changes.reserve(step.changes.size());
  // Replay raw bytes in reverse. An insertion can join adjacent graphemes,
  // so intermediate offsets need not be valid caret stops.
  for (const auto& patch : std::views::reverse(step.changes)) {
    inverse.append({patch.at, patch.restore.size(), updated.substr(patch.at, patch.count)});
    updated.replace(patch.at, patch.count, patch.restore);
  }
  reset(std::move(updated));
  choose(step.selected);
  retained = retained - step.bytes() + inverse.bytes();
  step = std::move(inverse);
  cursor = forward ? cursor + 1 : cursor - 1;
  trim();
  return true;
}
void Input::edit(const gpui::Event& e) {
  auto now = std::chrono::steady_clock::now();
  auto r = client.selection();
  const bool simple = r.first == r.last && !client.composition() && e.text.find_first_of("\r\n") == std::string::npos;
  const bool continuing = simple && group == e.kind && now - last < undo_interval;
  if (!continuing)
    interrupt();
  const auto old = client.text().size();
  auto value = e.text;
  filter_line_breaks(value);
  client.change(std::move(value), continuing, e.kind);
  visual.clear();
  visual_pin.reset();
  anchor.reset();
  desired.reset();
  upstream = false;
  elapsed = {};
  if (client.text().size() != old && simple) {
    group = e.kind;
    last = now;
  } else
    interrupt();
  spelling.clear();
  reveal();
}
size_t Input::word_stop(size_t byte, bool forward) const {
  const auto& text = client.text();
  // A mask hides word boundaries. Treat the whole value as a single word.
  if (masked)
    return forward ? text.size() : 0;
  if (forward) {
    while (byte < text.size() && !is_space(text[byte]))
      ++byte;
    while (byte < text.size() && is_space(text[byte]))
      ++byte;
  } else {
    while (byte && is_space(text[byte - 1]))
      --byte;
    while (byte && !is_space(text[byte - 1]))
      --byte;
  }
  // A combining mark can attach to the space that ended the scan.
  if (boundary(byte))
    return byte;
  return client.shaped().adjacent_stop(byte, forward);
}
void Input::move(unsigned key, bool extend, bool word) {
  auto range = client.selection();
  auto fixed = anchor.value_or(range.first);
  size_t pos = fixed == range.first ? range.last : range.first;
  const auto caret = this->caret(pos);
  upstream = false;
  bool forward = key == key_code::right;
  if (key == key_code::up || key == key_code::down) {
    if (!desired)
      desired = caret.x;
    pos = hit(*desired, std::max(0.f, caret.y + (key == key_code::up ? -above_center : below_center) * caret.h));
  } else {
    desired.reset();
    if (key == key_code::end || key == key_code::home)
      pos = word ? (key == key_code::end ? client.text().size() : 0)
                 : hit(key == key_code::end ? row_width(pos) + 1 : 0, caret.y + caret.h / 2);
    else if (!extend && range.first != range.last)
      pos = visual_step(range.first, forward, range.last);
    else
      pos = word ? word_stop(pos, forward) : visual_step(pos, forward, {});
  }
  if (!extend)
    fixed = pos;
  anchor = fixed;
  client.choose({std::min(pos, fixed), std::max(pos, fixed)});
  group.reset();
  elapsed = {};
  reveal();
}
size_t Input::head() const {
  const auto r = client.selection();
  return anchor == r.last ? r.first : r.last;
}
// A soft line break has two caret places for one offset. Return the place after
// the upper line, or nothing when the offset does not begin a wrapped line.
std::optional<gpui::Rect> Input::upper_caret(size_t byte) const {
  const auto& text = client.text();
  if (!wrap || !byte || text[byte - 1] == '\n' || text[byte - 1] == '\r')
    return {};
  const auto& shape = client.shaped();
  const auto before = shape.adjacent_stop(byte, false);
  auto place = shape.caret(before);
  if (place.y >= shape.caret(byte).y)
    return {};
  const auto boxes = shape.selection(before, byte);
  if (boxes.empty())
    return {};
  // The far edge of the last cluster is on its left in right-to-left text.
  const auto left = boxes.back().x, right = boxes.back().right();
  const auto edge = std::abs(place.x - right) < std::abs(place.x - left) ? left : right;
  // Spaces before the break can extend past the field.
  place.x = std::clamp(edge, 0.f, std::max(0.f, shaped_width - caret_width));
  return place;
}
gpui::Rect Input::caret(size_t byte) const {
  if (upstream)
    if (const auto place = upper_caret(byte))
      return *place;
  return client.shaped().caret(byte);
}
// Find the caret for a point and stay on the line of that point.
size_t Input::hit(float x, float y) {
  const auto byte = client.shaped().hit(x, y);
  upstream = y < client.shaped().caret(byte).y && upper_caret(byte).has_value();
  return byte;
}
gpui::Rect Input::candidate() const {
  auto place = caret(head());
  place.x -= across;
  place.y -= scroll;
  return place;
}
// Keep the caret inside an unwrapped field. The row of the caret limits the
// range, since the widest row of a document would need every row measured.
void Input::pan() {
  if (!pans)
    return;
  const auto byte = head();
  const auto x = client.shaped().caret(byte).x;
  const auto end = std::max(row_width(byte), x) + caret_width;
  across = std::min(std::max(across, x + caret_width - shaped_width), x);
  across = std::clamp(across, 0.f, std::max(0.f, end - shaped_width));
}
void Input::reveal() {
  pan();
  if (!multiline || viewport <= 0) {
    scroll = 0;
    return;
  }
  auto caret = candidate();
  if (caret.y < 0)
    scroll += caret.y;
  else if (caret.y + caret.h > viewport)
    scroll += caret.y + caret.h - viewport;
  scroll = std::clamp(scroll, 0.f, std::max(0.f, client.shaped().height() - viewport));
}
double Input::wheel(double delta) {
  if (!std::isfinite(delta))
    throw std::invalid_argument("wheel");
  if (!multiline || viewport <= 0)
    return delta;
  const double limit = std::max(0.f, client.shaped().height() - viewport);
  const double old = scroll;
  scroll = static_cast<float>(std::clamp(old + delta, 0., limit));
  if (scroll > 0 && scroll < limit)
    return 0;
  return delta - (scroll - old);
}
void Input::focus(bool value) {
  // Pointer-down may already have focused this field and started a drag.
  if (value && focused)
    return;
  focused = value;
  captured = false;
  // Focus alone does not change the selection or its soft-break affinity.

  group.reset();
  desired.reset();
  elapsed = {};
  if (!value && client.composition())
    cancel();
  if (value)
    reveal();
}
bool Input::blink(std::chrono::milliseconds step) {
  if (step < 0ms)
    throw std::invalid_argument("negative time");
  elapsed += std::min(step, blink_duration - elapsed);
  return focused &&
         (client.composition() || elapsed >= blink_duration || (elapsed.count() / blink_interval_ms) % 2 == 0);
}
gpui::Point Input::content_point(float x, float y) const {
  return {x + across, std::max(0.f, y + scroll)};
}
size_t Input::hit_test(float x, float y) const {
  const auto point = content_point(x, y);
  return client.shaped().hit(point.x, point.y);
}
void Input::pointer(gpui::Kind kind, float x, float y, bool extend) {
  using gpui::Kind;
  if (kind == Kind::cancel) {
    captured = false;
    anchor.reset();
    return;
  }
  if (kind == Kind::down) {
    if (client.composition()) {
      client.finish();
      spelling.clear();
    }
    captured = true;
    focused = true;
    group.reset();
    desired.reset();
  }
  if (!captured)
    return;
  const auto point = content_point(x, y);
  const auto pos = hit(point.x, point.y);
  if (kind == Kind::down && !extend)
    anchor = pos;
  else if (!anchor)
    anchor = client.selection().first;
  client.choose({std::min(pos, *anchor), std::max(pos, *anchor)});
  if (kind == Kind::up)
    captured = false;
  elapsed = {};
  reveal();
}
void Input::misspellings(std::vector<gpui::TextRange> ranges) {
  for (auto r : ranges)
    if (r.first > r.last || !boundary(r.first) || !boundary(r.last))
      throw std::invalid_argument("spelling range");
  spelling = std::move(ranges);
}
std::vector<gpui::Rect> Input::decorations() const {
  std::vector<gpui::Rect> out;
  if (masked || client.composition())
    return out;
  const auto visible = visible_bytes(viewport);
  for (auto r : spelling) {
    const auto first = std::max(r.first, visible.first), last = std::min(r.last, visible.last);
    if (first >= last)
      continue;
    for (auto box : client.shaped().selection(first, last)) {
      box.x -= across;
      box.y += box.h - scroll - 1;
      box.h = 1;
      out.push_back(box);
    }
  }
  return out;
}
Input::Drop Input::drag(const std::function<Drop(std::string_view)>& sink) {
  if (masked || client.composition() || !sink)
    return Drop::cancel;
  auto payload = client.selected_text();
  if (payload.empty())
    return Drop::cancel;
  auto range = client.selection();
  auto before = client.text();
  auto result = sink(payload);
  if (result == Drop::move) {
    if (client.composition() || range != client.selection() || before != client.text())
      return Drop::copy;
    commit("");
  }
  return result;
}
bool Input::transfer(Input& target, size_t byte, Drop action) {
  if (action == Drop::cancel || masked || client.composition() || target.client.composition())
    return false;
  auto range = client.selection();
  auto text = client.selected_text();
  if (text.empty() || (!target.multiline && text.find_first_of("\r\n") != std::string::npos))
    return false;
  if (!target.boundary(byte))
    return false;
  if (this == &target && action == Drop::move) {
    if (byte >= range.first && byte <= range.last)
      return false;
    // Rewrite the span between the old and new positions as one undo step.
    // The caret follows the moved text, as it does after a cross-input drop.
    const auto& all = client.text();
    if (byte > range.last) {
      auto span = all.substr(range.last, byte - range.last) + text;
      select({range.first, byte});
      commit(std::move(span));
    } else {
      auto span = text + all.substr(byte, range.first - byte);
      select({byte, range.last});
      commit(std::move(span));
      const auto end = client.shaped().ceiling_stop(byte + text.size(), client.text().size());
      select({end, end});
    }
  } else {
    target.select({byte, byte});
    target.commit(text);
    if (action == Drop::move)
      commit("");
  }
  return true;
}
}  // namespace gpui_kit
