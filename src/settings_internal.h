#pragma once
#include <gpui_kit/settings.h>
#include <algorithm>
namespace gpui_kit::detail {
inline constexpr float input_width = 160;
inline bool field_event(Input& input, const gpui::Event& e, Rect frame) {
  using gpui::Kind;
  if (e.kind == Kind::down || e.kind == Kind::move || e.kind == Kind::up || e.kind == Kind::cancel) {
    auto area = Input::editor_content(frame);
    input.pointer(e.kind, e.x - area.x, e.y - area.y, e.shift);
    return true;
  }
  return input.handle(e);
}
inline gpui::Element field(Id id, Rect box, const Input& input, const ThemeTokens& theme, bool focused, bool disabled) {
  gpui::Element node{id, box, input.model().text(), gpui::Role::edit, theme.surface};
  node.radius = theme.radius;
  node.foreground = disabled ? theme.disabled : theme.foreground;
  node.borderColor = focused ? theme.accent : theme.border;
  node.borderWidth = focused ? 2 : 1;
  node.aria_disabled(disabled);
  node.hitTest = node.tabStop = !disabled;
  return node;
}
inline void replace(Input& input, std::string text) {
  if (input.model().text() != text)
    input.handle({gpui::Kind::replace_text, 0, 0, std::move(text)});
}
}  // namespace gpui_kit::detail
