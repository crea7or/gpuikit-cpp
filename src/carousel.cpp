#include "composition_internal.h"
#include <cmath>
namespace gpui_kit {
using namespace composition;
namespace {
constexpr float threshold = 4;
constexpr Time settle_delay{120};
float wrapped(float value, float cycle) {
  if (cycle == 0)
    return value;
  return value - std::round(value / cycle) * cycle;
}
}  // namespace
float Carousel::snap(size_t i) const {
  return points.at(i);
}
void Carousel::layout(float length) {
  viewport = std::max(0.f, length);
  auto spacing = std::max(0.f, gap);
  auto old = points.empty() ? 0 : snap(index);
  points.clear();
  float total = 0;
  for (auto& i : slides) {
    points.push_back(total);
    total += (i.extent > 0 ? i.extent : viewport) + spacing;
  }
  if (points.empty()) {
    selected_id = 0;
    index = 0;
    offset = origin = destination = cycle = 0;
    progress = 1;
    dragging = locked = wheeling = false;
    return;
  }
  cycle = looping && points.size() > 1 && total > viewport ? total : 0;
  if (cycle == 0)
    for (auto& x : points)
      x = std::min(x, std::max(0.f, total - spacing - viewport));
  if (index >= slides.size() || slides[index].id != selected_id) {
    auto it = std::ranges::find(slides, selected_id, &CommandItem::id);
    index = it == slides.end() ? std::min(index, points.size() - 1) : static_cast<size_t>(it - slides.begin());
  }
  selected_id = slides[index].id;
  auto delta = snap(index) - old;
  if (dragging || wheeling) {
    offset += delta;
    origin += delta;
  } else if (progress == 1)
    offset = snap(index);
  else if (delta != 0) {
    origin = offset;
    destination = snap(index);
    progress = 0;
  }
}
bool Carousel::go(size_t i, int direction, bool notify) {
  dragging = locked = wheeling = false;
  if (i >= points.size() || i >= slides.size())
    return false;
  bool different = index != i;
  index = i;
  selected_id = slides.at(index).id;
  origin = offset;
  destination = offset + wrapped(snap(i) - offset, cycle);
  if (cycle != 0 && direction && different) {
    if (direction > 0 && destination <= origin)
      destination += cycle;
    if (direction < 0 && destination >= origin)
      destination -= cycle;
  }
  progress = origin == destination ? 1 : 0;
  if (notify && different)
    if (auto fn = changed)
      fn(index);
  return different;
}
void Carousel::set_index(size_t i) {
  layout(viewport);
  if (!points.empty())
    go(std::min(i, points.size() - 1), 0, false);
}
bool Carousel::next() {
  for (auto i = index + 1; i < points.size(); ++i)
    if (snap(i) > snap(index))
      return go(i, 1, true);
  return go(cycle != 0 ? 0 : index, 1, true);
}
bool Carousel::previous() {
  auto i = index;
  while (i && snap(i - 1) == snap(index))
    --i;
  if (i)
    return go(i - 1, -1, true);
  return go(cycle != 0 ? points.size() - 1 : index, -1, true);
}
bool Carousel::settle(bool notify) {
  size_t nearest = 0;
  float distance = std::numeric_limits<float>::infinity();
  for (size_t i = 0; i < points.size(); ++i) {
    auto d = std::abs(wrapped(snap(i) - offset, cycle));
    if (d < distance) {
      distance = d;
      nearest = i;
    }
  }
  return go(nearest, 0, notify);
}
bool Carousel::handle(const Event& e, Id first, Id target, bool rtl) {
  if (points.empty())
    return false;
  auto sign = !vertical && rtl ? -1.f : 1.f;
  if (is_binding_key(e)) {
    if (e.code == key_code::home)
      return go(0, 0, true);
    if (e.code == key_code::end)
      return go(points.size() - 1, 0, true);
    if (e.code == (vertical ? key_code::up : rtl ? key_code::right : key_code::left))
      return previous();
    if (e.code == (vertical ? key_code::down : rtl ? key_code::left : key_code::right))
      return next();
    return false;
  }
  if (e.kind == Kind::cancel) {
    go(index, 0, false);
    return true;
  }
  if (e.kind == Kind::wheel || e.kind == Kind::horizontal_wheel) {
    auto delta = (e.kind == Kind::wheel ? e.y : e.x) * sign;
    if (e.scrollSource != gpui::ScrollSource::touchpad)
      return delta > 0 ? previous() : delta < 0 && next();
    if (e.phase == gpui::GesturePhase::cancelled) {
      go(index, 0, false);
      return true;
    }
    auto value = offset - delta;
    if (cycle == 0)
      value = std::clamp(value, 0.f, points.back());
    if (!wheeling && value == offset)
      return false;
    offset = value;
    wheeling = true;
    progress = 1;
    quiet = {};
    if (e.phase == gpui::GesturePhase::end)
      settle();
    return true;
  }
  auto along = (vertical ? e.y : e.x) * sign;
  auto across = vertical ? e.x : e.y;
  if (e.kind == Kind::down) {
    pending = first;
    if (target == first || std::ranges::find(slides, target, &CommandItem::id) != slides.end()) {
      primary = along;
      cross = across;
      origin = offset;
      dragging = true;
      locked = wheeling = false;
      progress = 1;
    }
    return true;
  }
  if (dragging && (e.kind == Kind::move || e.kind == Kind::up)) {
    auto delta = primary - along;
    if (!locked && std::abs(across - cross) > std::max(threshold, std::abs(delta))) {
      dragging = false;
      return false;
    }
    locked |= std::abs(delta) > threshold;
    if (locked) {
      offset = cycle != 0 ? origin + delta : std::clamp(origin + delta, 0.f, points.back());
      if (e.kind == Kind::up)
        settle();
      return true;
    }
    if (e.kind == Kind::up)
      dragging = false;
  }
  if (!is_activation(e))
    return false;
  pending = first;
  if (target == first + 1)
    return previous();
  if (target == first + 2)
    return next();
  auto dot = target - first - 3;
  if (dot < points.size())
    return go(static_cast<size_t>(dot), 0, true);
  return invoke(e, target, slides);
}
void Carousel::paint(Scene& s, Id first, Rect box, const ThemeTokens& t, Time dt, Id focus, bool rtl) {
  auto controls = std::min(row, box.h);
  auto bar = Rect{box.x, box.bottom() - controls, box.w, controls};
  box.h -= controls;
  layout(vertical ? box.h : box.w);
  const bool settled = wheeling && (quiet += dt) >= settle_delay && settle(false);
  if (progress < 1) {
    progress = detail::advance_progress(progress, true, dt, duration, t.reduced_motion);
    offset = progress == 1 ? snap(index) : origin + (destination - origin) * progress;
  }
  auto root = Button{first, "", slides.empty()}.present(box, t, focus == first);
  root.role = Role::group;
  root.accessibleName = "Carousel";
  s.add(std::move(root));
  if (slides.empty())
    return;
  if (pending)
    s.focus_on_commit(std::exchange(pending, Id{}));
  float start_position = 0;
  for (size_t i = 0; i < slides.size(); ++i) {
    auto w = slides[i].extent > 0 ? slides[i].extent : viewport;
    auto pos = start_position - offset;
    start_position += w + std::max(0.f, gap);
    if (cycle != 0) {
      pos = std::fmod(pos, cycle);
      if (pos <= -w)
        pos += cycle;
      if (pos >= viewport)
        pos -= cycle;
    }
    auto n = command(slides[i], axis(box, pos, w, vertical, rtl), t, i == index);
    n.clip = box;
    n.tabStop = false;
    n.parent = first;
    n.position_in_set(static_cast<int>(i + 1), static_cast<int>(slides.size()));
    s.add(std::move(n));
  }
  auto side = std::min(controls, bar.w * half);
  auto button = [&](Id id, Rect area, std::string text, std::string name, bool disabled, bool selected) {
    auto n = Button{id, std::move(text), disabled, selected}.present(area, t);
    n.align = gpui::TextAlign::center;
    n.accessibleName = std::move(name);
    n.parent = first;
    n.tabStop = false;
    s.add(std::move(n));
  };
  button(first + 1,
         axis(bar, 0, side, false, rtl),
         vertical ? std::string{"↑"}
         : rtl    ? std::string{"›"}
                  : std::string{"‹"},
         previous_label,
         cycle == 0 && snap(index) == 0,
         false);
  button(first + 2,
         axis(bar, bar.w - side, side, false, rtl),
         vertical ? std::string{"↓"}
         : rtl    ? std::string{"‹"}
                  : std::string{"›"},
         next_label,
         cycle == 0 && snap(index) == points.back(),
         false);
  auto w = std::min(side, (bar.w - side * 2) / float(slides.size()));
  auto start = (bar.w - w * float(slides.size())) * half;
  for (size_t i = 0; i < slides.size(); ++i)
    button(first + 3 + i,
           axis(bar, start + float(i) * w, w, false, rtl),
           i == index ? "●" : "○",
           slides[i].label,
           false,
           i == index);
  if (settled)
    if (auto fn = changed)
      fn(index);
}
}  // namespace gpui_kit
