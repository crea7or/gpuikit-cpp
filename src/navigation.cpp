#include "composition_internal.h"
namespace gpui_kit {
using namespace composition;
void NavStack::transition(NavPage old, NavEvent event, bool animate) {
  outgoing.reset();
  backwards = event == NavEvent::popped;
  restore = true;
  if (animate && old.id && old.id != current()) {
    outgoing = std::move(old);
    progress = 0;
  }
  if (auto notify = changed)
    notify(event);
}
void NavStack::push(NavPage page, bool animate) {
  auto old = history.empty() ? NavPage{} : history[cursor];
  history.resize(depth());
  // gpui-base History retains the most recent thousand root-to-current entries.
  constexpr size_t capacity = 1000;
  if (history.size() == capacity)
    history.erase(history.begin());
  history.push_back(std::move(page));
  cursor = history.size() - 1;
  transition(std::move(old), NavEvent::pushed, animate);
}
void NavStack::replace(NavPage page, bool animate) {
  if (history.empty()) {
    push(std::move(page), animate);
    return;
  }
  auto old = std::exchange(history[cursor], std::move(page));
  transition(std::move(old), NavEvent::replaced, animate);
}
bool NavStack::pop(bool animate) {
  if (!cursor)
    return false;
  auto old = history[cursor--];
  transition(std::move(old), NavEvent::popped, animate);
  return true;
}
bool NavStack::pop_to_root(bool animate) {
  if (!cursor)
    return false;
  auto old = history[cursor];
  cursor = 0;
  transition(std::move(old), NavEvent::popped, animate);
  return true;
}
bool NavStack::forward(bool animate) {
  if (cursor + 1 >= history.size())
    return false;
  auto old = history[cursor++];
  transition(std::move(old), NavEvent::forwarded, animate);
  return true;
}
void NavStack::clear() {
  history.clear();
  cursor = 0;
  outgoing.reset();
  restore = false;
  if (auto notify = changed)
    notify(NavEvent::cleared);
}
void NavStack::paint(Scene& s, Rect box, const ThemeTokens& t, Time dt, Id focus) {
  if (history.empty())
    return;
  float dx = 0;
  if (outgoing) {
    progress = detail::advance_progress(progress, true, dt, duration, t.reduced_motion);
    if (progress == 1)
      outgoing.reset();
    else {
      auto direction = backwards ? -box.w : box.w;
      dx = direction * (1 - progress);
      auto begin = s.nodes.size();
      auto prior = s.focusIntent;
      slot(s, outgoing->content, axis(box, dx - direction, box.w, false, false), t);
      clip(s, begin, box, 0, true);
      s.focusIntent = prior;
    }
  }
  auto& page = history[cursor];
  auto start = s.nodes.size();
  slot(s, page.content, axis(box, dx, box.w, false, false), t);
  clip(s, start, box);
  auto nodes = std::span(s.nodes).subspan(start);
  auto contains = [&](Id id) {
    return id && std::ranges::any_of(nodes, [&](auto& n) {
             return n.id == id && n.focusable && !n.ariaDisabled;
           });
  };
  if (restore) {
    if (contains(page.focus)) {
      s.focus_on_commit(page.focus);
      restore = false;
    } else if (!outgoing) {
      auto first = std::ranges::find(nodes, true, &Element::tabStop);
      if (first != nodes.end())
        s.focus_on_commit(first->id);
      restore = false;
    }
  } else if (contains(focus))
    page.focus = focus;
}
namespace {
bool enabled(const CommandItem& i) {
  return !i.disabled;
}
auto find_id(std::span<const CommandItem> items, Id id) {
  return std::ranges::find(items, id, &CommandItem::id);
}
float extent(const CommandItem& i, const ThemeTokens& t) {
  return i.extent > 0 ? i.extent
                      : std::max(row, t.spacing * 2 + float(i.label.size() + i.icon.size()) * t.font_size * half);
}
}  // namespace
bool RovingFocus::move(const Event& e, Id id, std::span<const CommandItem> items, bool vertical, bool rtl) {
  if (!is_binding_key(e) || e.control || e.alt)
    return false;
  auto item = find_id(items, id);
  if (item == items.end() || item->disabled)
    return false;
  auto prev = vertical ? key_code::up : rtl ? key_code::right : key_code::left;
  auto next = vertical ? key_code::down : rtl ? key_code::left : key_code::right;
  bool forward = e.code == next || e.code == key_code::home;
  if (!forward && e.code != prev && e.code != key_code::end)
    return false;
  size_t count = items.size(), i = static_cast<size_t>(item - items.begin());
  if (e.code == key_code::home)
    i = count - 1;
  if (e.code == key_code::end)
    i = 0;
  const auto step = forward ? 1 : count - 1;
  i = (i + step) % count;
  while (items[i].disabled)
    i = (i + step) % count;
  position = i;
  pending = active = items[i].id;
  return true;
}
void RovingFocus::reconcile(Scene& s, std::span<const CommandItem> items, Id focus, Id preferred) {
  auto old = active;
  auto find = [&](Id id) {
    auto it = find_id(items, id);
    return it != items.end() && enabled(*it) ? it : items.end();
  };
  auto it = find(pending ? pending : focus);
  if (it == items.end())
    it = find(preferred);
  if (it == items.end())
    it = find(active);
  if (it == items.end() && !items.empty()) {
    auto begin = items.begin() + static_cast<std::ptrdiff_t>(std::min(position, items.size() - 1));
    it = std::find_if(begin, items.end(), enabled);
    if (it == items.end())
      it = std::ranges::find_if(items, enabled);
  }
  active = it != items.end() ? it->id : 0;
  position = active ? static_cast<size_t>(it - items.begin()) : 0;
  if (pending || (old && focus == old && active != old))
    s.focus_on_commit(active);
  pending = 0;
}
bool Toolbar::handle(const Event& e, Id id, bool rtl) {
  return !disabled && (cursor.move(e, id, items, vertical, rtl) || invoke(e, id, items));
}
void Toolbar::paint(Scene& s, Id id, Rect box, const ThemeTokens& t, std::string name, Id focus, bool rtl) {
  group_node(s, id, box, t, std::move(name));
  if (!disabled)
    cursor.reconcile(s, items, focus);
  auto length = vertical ? box.h : box.w;
  auto unit = length / float(std::max(size_t{1}, items.size()));
  auto height = size.at_most(ControlSize{}).row_height();
  for (size_t i = 0; i < items.size(); ++i) {
    auto item = items[i];
    item.disabled |= disabled;
    auto area = axis(box, float(i) * unit, unit, vertical, rtl);
    area.h = std::min(area.h, height);
    auto node = command(item, area, t, false, focus == item.id);
    node.parent = id;
    node.fillOpacity = 0;
    node.tabStop &= cursor.active == item.id;
    s.add(std::move(node));
  }
}
bool StatusBar::handle(const Event& e, Id id) const {
  return invoke(e, id, left) || invoke(e, id, right);
}
void StatusBar::paint(Scene& s, Id id, Rect box, const ThemeTokens& t, std::string name, bool rtl) const {
  group_node(s, id, box, t, std::move(name));
  auto put = [&](const CommandItem& i, bool end) {
    auto width = std::min(extent(i, t), box.w);
    auto n = command(i, axis(box, 0, width, false, end), t);
    n.parent = id;
    if (!i.clicked) {
      n.role = Role::label;
      n.hitTest = n.tabStop = false;
    }
    s.add(std::move(n));
    if (!end)
      box.x += width;
    box.w -= width;
  };
  for (auto& i : left)
    put(i, rtl);
  for (auto it = right.rbegin(); it != right.rend(); ++it)
    put(*it, !rtl);
}
void TabBar::paint_overflow(Scene& s, Id first, Rect trigger, Rect viewport, const ThemeTokens& t) {
  menu_id = overflow.empty() ? 0 : first;
  if (overflow.empty()) {
    menu_open = false;
    return;
  }
  auto n = Button{first, "…"}.present(trigger, t);
  n.accessibleName = "More tabs";
  n.aria_expanded(menu_open);
  s.add(std::move(n));
  if (!menu_open)
    return;
  auto area = position(trigger, viewport, rail, row * float(overflow.size()), Placement::bottom, Align::end).bounds;
  for (size_t i = 0; i < overflow.size(); ++i) {
    auto it = std::ranges::find(items, overflow[i], &CommandItem::id);
    if (it == items.end())
      continue;
    auto option = command(*it, axis(area, float(i) * row, row, true, false), t, it->id == selected);
    option.id = first + i + 1;
    option.role = Role::menuItem;
    option.clip = area;
    s.defer(std::move(option), 2);
  }
}
bool TabBar::handle(const Event& e, Id id, bool rtl) {
  if (e.kind == Kind::cancel || (is_binding_key(e) && e.code == key_code::escape)) {
    drag_id = 0;
    return std::exchange(menu_open, false);
  }
  if (menu_id && id == menu_id && is_activation(e)) {
    menu_open = !menu_open;
    return true;
  }
  if (menu_open && is_activation(e)) {
    auto i = id - menu_id - 1;
    menu_open = false;
    if (i >= overflow.size())
      return true;
    id = overflow[static_cast<size_t>(i)];
  }
  if (e.kind == Kind::up && drag_id) {
    auto source = std::exchange(drag_id, Id{});
    if (id != source) {
      auto target = std::ranges::find(items, id, &CommandItem::id);
      auto i = static_cast<size_t>(target - items.begin());
      if (i >= geometry.size())
        return false;
      auto box = geometry[i];
      return reorder(source, id, vertical ? e.y >= box.y + box.h * half : (e.x >= box.x + box.w * half) != rtl);
    }
  }
  if (e.kind == Kind::wheel || e.kind == Kind::horizontal_wheel) {
    reveal = 0;
    return scroll(offset, limit, (e.kind == Kind::wheel ? e.y : e.x) * row);
  }
  if (cursor.move(e, id, items, vertical, rtl)) {
    reveal = cursor.active;
    return true;
  }
  auto it = std::ranges::find(items, id, &CommandItem::id);
  if (it == items.end() || it->disabled)
    return false;
  if (e.kind == Kind::down && reordered) {
    drag_id = id;
    return true;
  }
  if (e.kind == Kind::mouse_press && e.code == static_cast<unsigned>(gpui::MouseButton::right)) {
    if (auto fn = context_menu) {
      fn(id);
      return true;
    }
    return false;
  }
  if (!is_activation(e))
    return false;
  cursor.pending = selected = reveal = id;
  if (auto fn = changed)
    fn(id);
  else if (auto click = it->clicked)
    click();
  return true;
}
bool TabBar::reorder(Id source, Id target, bool after) {
  auto from = std::ranges::find(items, source, &CommandItem::id);
  auto to = std::ranges::find(items, target, &CommandItem::id);
  if (from == items.end() || to == items.end() || from == to)
    return false;
  if (after)
    ++to;
  auto index = static_cast<size_t>(to - items.begin()) - (from < to ? 1 : 0);
  if (index == static_cast<size_t>(from - items.begin()))
    return false;
  if (from < to)
    std::rotate(from, from + 1, to);
  else
    std::rotate(to, from, from + 1);
  reveal = source;
  if (auto fn = reordered)
    fn(source, index);
  return true;
}
void TabBar::paint(Scene& s, Id id, Rect box, const ThemeTokens& t, std::string name, Id focus, bool rtl) {
  group_node(s, id, box, t, std::move(name));
  cursor.reconcile(s, items, focus, selected);
  if (selected && !std::ranges::any_of(items, [&](auto& i) {
        return i.id == selected && !i.disabled;
      }))
    selected = cursor.active;
  auto length = std::max(0.f, vertical ? box.h : box.w);
  auto width = [&](const CommandItem& i) {
    if (flex)
      return length / float(items.size());
    auto w = vertical ? row : extent(i, t);
    return max_width > 0 && !i.label.empty() ? std::min(max_width, w) : w;
  };
  auto target = reveal;
  if (!target && (previous_length != length || previous_focus != focus))
    target = focus;
  previous_length = length;
  previous_focus = focus;
  if (s.focusIntent && s.focusIntent->id == cursor.active)
    target = s.focusIntent->id;
  float total = 0;
  overflow.clear();
  geometry.clear();
  for (auto& i : items) {
    auto w = width(i);
    if (i.id == target && length > 0) {
      offset = reveal_axis(offset, total, w, length);
      reveal = 0;
    }
    total += w;
  }
  limit = std::max(0.f, total - length);
  offset = std::clamp(offset, 0.f, limit);
  auto x = -offset;
  for (size_t k = 0; k < items.size(); ++k) {
    auto& i = items[k];
    auto w = width(i);
    if (x < 0 || x + w > length)
      overflow.push_back(i.id);
    auto area = axis(box, x, w, vertical, rtl);
    geometry.push_back(area);
    x += w;
    bool chosen = i.id == selected;
    auto n = command(i, area, t, chosen, i.id == focus);
    n.role = Role::tab;
    n.parent = id;
    n.tabStop &= tab_stop && i.id == cursor.active;
    n.position_in_set(static_cast<int>(k + 1), static_cast<int>(items.size()));
    n.clip = box;
    if (variant == TabVariant::pill)
      n.radius = area.h * half;
    if (variant == TabVariant::outline) {
      n.borderWidth = 1;
      n.borderColor = chosen ? t.accent : t.border;
    }
    if (variant == TabVariant::segmented)
      n.radius = 0;
    if (variant == TabVariant::folder)
      n.color = chosen ? t.surface : t.background;
    if (variant == TabVariant::underline) {
      n.fillOpacity = 0;
      if (chosen) {
        n.underline = true;
        n.foreground = t.accent;
      }
    }
    s.add(std::move(n));
  }
}
}  // namespace gpui_kit
