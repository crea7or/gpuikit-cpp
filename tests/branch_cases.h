#pragma once
#include <gpui_kit/kit.h>
#include "require.h"

#include <array>
#include <limits>
#include <stdexcept>
namespace cases {
using namespace gpui_kit;
using gpui::Event;
using gpui::Kind;
using namespace std::chrono_literals;
template <class E = std::invalid_argument, class F>
void fails(F f) {
  try {
    f();
  } catch (const E&) {
    return;
  }
  throw std::runtime_error("expected exception");
}
inline Event key(unsigned code, bool control = false, bool shift = false) {
  Event e{Kind::key_down};
  e.code = code;
  e.control = control;
  e.shift = shift;
  return e;
}
constexpr auto inf = std::numeric_limits<double>::infinity();
constexpr Rect box{0, 0, 100, 30};
constexpr Rect view{0, 0, 600, 400};
void scrolling();
void native();
void regressions();
}  // namespace cases
