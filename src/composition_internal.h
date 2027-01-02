#pragma once
#include <gpui_kit/composition.h>
#include "display_internal.h"
#include "motion.h"
#include "key_codes.h"
#include <cctype>
namespace gpui_kit::composition {
using namespace composition_defaults;
using gpui::Kind;
using gpui::Role;
using gpui::Scene;
using gpui::Event;
using gpui::Element;
constexpr float half = .5f;
inline std::string lower(std::string_view text) {
  std::string result(text);
  for (auto& ch : result)
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return result;
}
inline Element label(Id id, Rect area, const ThemeTokens& t, std::string text, Role role = Role::label) {
  auto node = detail::passive(id, area, t, text);
  node.accessibleName = std::move(text);
  // Anonymous decorations cannot have an interactive key in GPUI.
  node.role = id ? role : Role::label;
  node.bold = role == Role::heading;
  node.ellipsis = true;
  return node;
}
inline void group_node(Scene& s, Id id, Rect box, const ThemeTokens& t, std::string name, Role role = Role::group) {
  auto n = label(id, box, t, std::move(name), role);
  n.text.clear();
  s.add(std::move(n));
}
inline void clip(Scene& s, size_t start, Rect mask, Id parent = 0, bool inert = false) {
  for (auto& n : std::span(s.nodes).subspan(start)) {
    if (n.deferredPaint && !inert)
      continue;
    n.clip = n.clip ? n.clip->intersect(mask) : mask;
    if (!n.parent)
      n.parent = parent;
    if (inert || n.clip->intersect(n.bounds).is_empty())
      n.hitTest = n.tabStop = n.focusable = false;
  }
}
inline void slot(Scene& s, const Content& content, Rect area, const ThemeTokens& t, Id parent = 0, bool inert = false) {
  if (!content)
    return;
  auto start = s.nodes.size();
  content(s, area, t);
  clip(s, start, area, parent, inert);
}
inline Element command(
    const CommandItem& i, Rect box, const ThemeTokens& t, bool selected = false, bool focused = false) {
  auto text = i.icon.empty() ? i.label : i.icon + " " + i.label;
  auto node = Button{i.id, text, i.disabled, selected}.present(box, t, focused);
  node.accessibleName = i.accessible_name.empty() ? i.label : i.accessible_name;
  node.ellipsis = true;
  node.align = gpui::TextAlign::center;
  return node;
}
inline bool invoke(const Event& e, Id id, std::span<const CommandItem> items) {
  if (!is_activation(e))
    return false;
  auto it = std::ranges::find(items, id, &CommandItem::id);
  if (it == items.end() || it->disabled)
    return false;
  if (auto fn = it->clicked)
    fn();
  return true;
}
inline float reveal_axis(float offset, float start, float length, float viewport) {
  if (start < offset || length > viewport)
    return start;
  return std::max(offset, start + length - viewport);
}
inline Rect axis(Rect box, float start, float length, bool vertical, bool rtl) {
  if (vertical)
    return {box.x, box.y + start, box.w, length};
  return {rtl ? box.right() - start - length : box.x + start, box.y, length, box.h};
}
inline bool scroll(float& offset, float limit, float delta) {
  auto old = offset;
  offset = std::clamp(offset - delta, 0.f, limit);
  return old != offset;
}
}  // namespace gpui_kit::composition
