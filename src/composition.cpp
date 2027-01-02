#include "composition_internal.h"
namespace gpui_kit {
using namespace composition;
bool Link::handle(const Event& e) const {
  if (!is_activation(e))
    return false;
  if (item.disabled)
    return true;
  auto action = item.clicked;
  auto strategy = open;
  if (strategy && !href.empty())
    strategy(href);
  if (action)
    action();
  return true;
}
void Link::paint(Scene& s, Rect box, const ThemeTokens& t, bool focused) const {
  auto n = command(item, box, t, false, focused);
  n.role = Role::link;
  n.underline = true;
  n.foreground = item.disabled ? t.disabled : t.accent;
  n.fillOpacity = 0;
  n.hitTest = true;
  style.apply(n);
  s.add(std::move(n));
}
bool Breadcrumb::handle(const Event& e, Id target) const {
  return invoke(e, target, items);
}
void Breadcrumb::paint(Scene& s, Id id, Rect box, const ThemeTokens& t, std::string name, bool rtl) const {
  group_node(s, id, box, t, std::move(name));
  if (items.empty())
    return;
  auto width = box.w / float(items.size());
  for (size_t i = 0; i < items.size(); ++i) {
    auto cell = axis(box, float(i) * width, width, false, rtl);
    if (i) {
      auto sep = axis(cell, 0, std::min(width, t.font_size), false, rtl);
      s.add(label(0, sep, t, separator));
      if (!rtl)
        cell.x += sep.w;
      cell.w -= sep.w;
    }
    auto node = command(items[i], cell, t, i + 1 == items.size());
    node.role = Role::link;
    node.parent = id;
    node.fillOpacity = 0;
    s.add(std::move(node));
  }
}
GroupBoxVariant GroupBox::parse(std::string_view name) {
  auto value = lower(name);
  if (value == "outline")
    return GroupBoxVariant::outline;
  return value == "fill" ? GroupBoxVariant::fill : GroupBoxVariant::normal;
}
void GroupBox::paint(Scene& s, Id id, Rect box, const ThemeTokens& t) const {
  group_node(s, id, box, t, title);
  auto& n = s.nodes.back();
  n.radius = t.radius;
  n.fillOpacity = variant == GroupBoxVariant::fill ? 1 : 0;
  n.borderColor = t.border;
  n.borderWidth = variant == GroupBoxVariant::outline ? 1 : 0;
  if (!title.empty()) {
    s.add(label(0, {box.x, box.y, box.w, row}, t, title, Role::heading));
    box.y += row;
    box.h = std::max(0.f, box.h - row);
  }
  slot(s, content, box, t, id);
}
void Empty::paint(Scene& s, Id id, Rect box, const ThemeTokens& t) const {
  group_node(s, id, box, t, title);
  auto side = std::clamp(media_width, 0.f, std::max(0.f, std::min(box.w, box.h)));
  constexpr float text_rows = 2;
  const auto content_height = (media ? side : 0.f) + text_rows * row + (actions ? row : 0.f);
  auto y = box.y + std::max(0.f, (box.h - content_height) * half);
  if (media) {
    slot(s, media, {box.x + (box.w - side) * half, y, side, side}, t, id);
    y += side;
  }
  s.add(label(0, {box.x, y, box.w, row}, t, title, Role::heading));
  s.add(label(0, {box.x, y + row, box.w, row}, t, description));
  slot(s, actions, {box.x, y + row * 2, box.w, row}, t, id);
}
bool Alert::handle(const Event& e, Id first, Id target) const {
  if (target != first + 1 || !closed || !is_activation(e))
    return false;
  auto fn = closed;
  fn();
  return true;
}
void Alert::paint(Scene& s, Id first, Rect box, const ThemeTokens& t) const {
  constexpr unsigned success = 0x15803d, warning = 0xd97706;
  const std::array colors{t.border, t.accent, success, warning, t.danger};
  group_node(s, first, box, t, title);
  auto& n = s.nodes.back();
  n.borderWidth = 1;
  n.radius = t.radius;
  n.borderColor = colors.at(static_cast<size_t>(variant));
  n.fillOpacity = 1;
  if (closed) {
    auto side = std::min(box.w, row);
    auto close = Button{first + 1, "×"}.present({box.right() - side, box.y, side, box.h}, t);
    close.accessibleName = close_label;
    close.parent = first;
    close.fillOpacity = 0;
    close.align = gpui::TextAlign::center;
    s.add(std::move(close));
    box.w -= side;
  }
  if (!title.empty()) {
    box.h *= half;
    s.add(label(0, box, t, title, Role::heading));
    box.y += box.h;
  }
  s.add(label(0, box, t, message));
}
float paint_collapsible(
    Collapsible& panel, Scene& s, Id id, Rect box, const ThemeTokens& t, Time dt, const Content& body) {
  auto progress = panel.advance(1.f, dt, t.reduced_motion);
  if (progress == 0)
    return 0;
  auto mask = box;
  mask.h *= progress;
  group_node(s, id, mask, t, {});
  auto start = s.nodes.size();
  slot(s, body, box, t, id);
  clip(s, start, mask, id, !panel.children_focusable());
  return mask.h;
}
bool Accordion::handle(const Event& e, Id target) {
  if (disabled || !is_activation(e))
    return false;
  for (auto& i : items)
    if (i.header.id == target && !i.header.disabled) {
      i.open = !i.open;
      if (i.open && !multiple)
        for (auto& other : items)
          if (&other != &i)
            other.open = false;
      if (auto notify = changed)
        notify(target, i.open);
      return true;
    }
  return false;
}
bool Accordion::animating() const {
  return std::ranges::any_of(items, [](const Disclosure& i) {
    return i.progress != (i.open ? 1.f : 0.f);
  });
}
float Accordion::paint(Scene& s, Rect box, const ThemeTokens& t, Time dt, Id focus) {
  auto y = box.y;
  bool retained = false;
  for (size_t index = 0; index < items.size(); ++index) {
    auto& i = items[index];
    auto start = s.nodes.size();
    auto header = i.header;
    header.disabled |= disabled;
    auto n = command(header, {box.x, y, box.w, row}, t, false, header.id == focus);
    n.text = (i.open ? "▾ " : "▸ ") + n.text;
    n.aria_expanded(i.open);
    if (bordered && n.borderWidth == 0) {
      n.borderWidth = 1;
      n.borderColor = t.border;
    }
    s.add(std::move(n));
    y += row;
    Collapsible panel{i.open, i.progress};
    y += paint_collapsible(panel, s, i.panel, {box.x, y, box.w, i.height}, t, dt, i.body);
    i.progress = panel.progress;
    if (focus && !header.disabled) {
      auto nodes = std::span(s.nodes).subspan(start);
      auto it = std::ranges::find(nodes, focus, &Element::id);
      if (it != nodes.end() && it->focusable) {
        focused_header = header.id;
        focused_index = index;
        retained = true;
      }
    }
  }
  if (!retained && last_focus && focus == last_focus) {
    Id destination = 0;
    if (!disabled && !items.empty()) {
      auto start = std::min(focused_index, items.size() - 1);
      for (size_t k = 0; k < items.size(); ++k) {
        auto& candidate = items[(start + k) % items.size()].header;
        if (candidate.disabled)
          continue;
        if (!destination || candidate.id == focused_header)
          destination = candidate.id;
      }
    }
    s.focus_on_commit(destination);
  }
  last_focus = retained ? focus : 0;
  return y - box.y;
}
namespace {
// Reserve complete cells, wrapping before a span that cannot fit.
struct Grid {
  Rect bounds;
  size_t columns = 1, used = 0;
  float height = 0;
  Rect take(size_t requested, float h) {
    size_t span = std::clamp(requested, size_t{1}, columns);
    if (span > columns - used) {
      bounds.y += height;
      used = 0;
      height = 0;
    }
    float unit = bounds.w / float(columns);
    Rect cell{bounds.x + float(used) * unit, bounds.y, float(span) * unit, h};
    used += span;
    height = std::max(height, h);
    return cell;
  }
};
Rect split(Scene& s, Rect box, const ThemeTokens& t, const std::string& text, bool vertical, float width) {
  auto name = box;
  if (vertical) {
    name.h = row;
    box.y += row;
    box.h -= row;
  } else {
    name.w = std::clamp(width, 0.f, box.w);
    box.x += name.w;
    box.w -= name.w;
  }
  auto n = label(0, name, t, text);
  n.align = gpui::TextAlign::leading;
  s.add(std::move(n));
  return box;
}
}  // namespace
float DescriptionList::paint(Scene& s, Rect box, const ThemeTokens& t) const {
  Grid grid{box, std::max(size_t{1}, columns)};
  for (auto& i : items) {
    if (i.separator) {
      auto line = label(0, grid.take(grid.columns, 1), t, "");
      line.fillOpacity = 1;
      line.color = t.border;
      s.add(std::move(line));
      continue;
    }
    auto cell = grid.take(i.span, vertical ? row * 2 : row);
    if (bordered) {
      auto frame = label(0, cell, t, "");
      frame.borderWidth = 1;
      frame.borderColor = t.border;
      s.add(std::move(frame));
    }
    auto value = split(s, cell, t, i.label, vertical, label_width);
    if (i.content)
      slot(s, i.content, value, t);
    else
      s.add(label(0, value, t, i.value));
  }
  return grid.bounds.y + grid.height - box.y;
}
float Form::paint(Scene& s, Rect box, const ThemeTokens& t) const {
  Grid grid{box, std::max(size_t{1}, columns)};
  for (auto& f : fields) {
    if (f.hidden)
      continue;
    auto& hint = f.error.empty() ? f.description : f.error;
    bool named = indent || !f.label.empty();
    auto area = grid.take(f.span, row + (named && vertical ? row : 0) + (hint.empty() ? 0 : t.font_size + t.spacing));
    if (named)
      area = split(s, area, t, f.label + (f.required ? " *" : ""), vertical, label_width);
    area.h = row;
    auto start = s.nodes.size();
    slot(s, f.control, area, t, 0, f.disabled);
    for (auto& n : std::span(s.nodes).subspan(start)) {
      if (f.disabled)
        n.aria_disabled();
      if (n.id == f.id) {
        if (n.accessibleName.empty())
          n.accessibleName = f.label;
        n.help = hint;
      }
    }
    if (!hint.empty()) {
      area.y += row;
      area.h = t.font_size + t.spacing;
      auto n = label(0, area, t, hint);
      n.foreground = f.error.empty() ? t.muted : t.danger;
      n.align = gpui::TextAlign::leading;
      s.add(std::move(n));
    }
  }
  auto height = grid.bounds.y + grid.height - box.y;
  if (footer) {
    auto w = std::clamp(footer_width, 0.f, box.w);
    slot(s, footer, {box.right() - w, box.y + height, w, row}, t);
    height += row;
  }
  return height;
}
}  // namespace gpui_kit
