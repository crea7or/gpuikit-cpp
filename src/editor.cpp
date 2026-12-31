#include "key_codes.h"
#include <gpui_kit/text.h>

#include <cmath>
#include <numeric>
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
void Input::edit(const gpui::Event& e) {
  auto now = std::chrono::steady_clock::now();
  auto r = client.selection();
  const bool simple = r.first == r.last && !client.composition() && e.text.find_first_of("\r\n") == std::string::npos;
  const bool continuing = simple && group == e.kind && now - last < undo_interval;
  if (!continuing) {
    interrupt();
    if (simple)
      client.begin_edit_group();
  }
  const auto old = client.text().size();
  if (e.kind == gpui::Kind::input) {
    auto value = e.text;
    if (!multiline)
      std::erase_if(value, [](char c) {
        return c == '\r' || c == '\n';
      });
    client.commit(std::move(value));
  } else if (e.kind == gpui::Kind::backspace)
    client.backspace();
  else
    client.delete_forward();
  visual.clear();
  anchor.reset();
  desired.reset();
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
  auto& shape = client.shaped();
  auto fixed = anchor.value_or(range.first);
  size_t pos = fixed == range.first ? range.last : range.first;
  auto caret = shape.caret(pos);
  bool forward = key == key_code::right;
  if (key == key_code::up || key == key_code::down) {
    if (!desired)
      desired = caret.x;
    pos = shape.hit(*desired, std::max(0.f, caret.y + (key == key_code::up ? -above_center : below_center) * caret.h));
  } else {
    desired.reset();
    if (key == key_code::end || key == key_code::home)
      pos = word ? (key == key_code::end ? client.text().size() : 0)
                 : shape.hit(key == key_code::end ? row_width(pos) + 1 : 0, caret.y + caret.h / 2);
    else if (!extend && range.first != range.last)
      pos = visual_step(range.first, forward, range.last);
    else
      pos = word ? word_stop(pos, forward) : visual_step(pos, forward, {});
  }
  if (!extend)
    fixed = pos;
  anchor = fixed;
  client.select({std::min(pos, fixed), std::max(pos, fixed)});
  group.reset();
  elapsed = {};
  reveal();
}
size_t Input::head() const {
  const auto r = client.selection();
  return anchor == r.last ? r.first : r.last;
}
gpui::Rect Input::candidate() const {
  auto caret = client.shaped().caret(head());
  caret.x -= across;
  caret.y -= scroll;
  return caret;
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
  focused = value;
  captured = false;
  interrupt();
  if (!value && client.composition())
    cancel();
}
bool Input::blink(std::chrono::milliseconds step) {
  if (step < 0ms)
    throw std::invalid_argument("negative time");
  elapsed += std::min(step, blink_duration - elapsed);
  return focused &&
         (client.composition() || elapsed >= blink_duration || (elapsed.count() / blink_interval_ms) % 2 == 0);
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
      client.unmark();
      spelling.clear();
    }
    captured = true;
    focused = true;
    group.reset();
    desired.reset();
    if (!extend)
      anchor = client.shaped().hit(x + across, y + scroll);
    else if (!anchor)
      anchor = client.selection().first;
  }
  if (!captured || !anchor)
    return;
  auto pos = client.shaped().hit(x + across, std::max(0.f, y + scroll));
  client.select({std::min(pos, *anchor), std::max(pos, *anchor)});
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
