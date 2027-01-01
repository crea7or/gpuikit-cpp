#pragma once
#include <gpui/ui.h>

namespace gpui_kit {
// GPUI emits one activation on key release. Arrow navigation can repeat.
inline bool is_activation(const gpui::Event& e) {
  return !e.repeat && (e.kind == gpui::Kind::up || e.kind == gpui::Kind::activate);
}
// Controls that already act on key-down must skip its matching release.
inline bool is_direct_activation(const gpui::Event& e) {
  return is_activation(e) && !e.click;
}
// Windows delivers AltGr as Ctrl+Alt. Leave character input to the host.
inline bool is_binding_key(const gpui::Event& e) {
  return e.kind == gpui::Kind::key_down && e.preference == gpui::InputPreference::bindings && !(e.control && e.alt);
}
}  // namespace gpui_kit
