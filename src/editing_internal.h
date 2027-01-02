#pragma once
#include <array>
#include <gpui_kit/editing.h>
#include "composition_internal.h"
namespace gpui_kit::editing {
inline bool boundary(std::string_view s, size_t i) {
  return i == s.size() || (i < s.size() && !gpui::is_utf8_continuation(s[i]));
}
inline void check(std::string_view s, gpui::TextRange r) {
  if (r.first > r.last || !boundary(s, r.first) || !boundary(s, r.last))
    throw std::invalid_argument("text range");
}
inline constexpr unsigned non_ascii = 128;
inline bool word(char c) {
  return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || static_cast<unsigned char>(c) >= non_ascii;
}
inline gpui::Element fill(Rect r, unsigned color) {
  gpui::Element n{0, r, "", gpui::Role::label, color};
  n.radius = 0;
  n.hitTest = n.tabStop = false;
  return n;
}
}  // namespace gpui_kit::editing
