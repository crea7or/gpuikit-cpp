#include <gpui_kit/kit.h>

#include <iostream>

namespace example {
inline constexpr auto row_height = 40;
}
int main() {
  gpui::App app;
  gpui_kit::init(app);
  gpui_kit::LayoutTree layout;
  gpui::Layout root;
  root.style.height = example::row_height;
  root.element = gpui::Element{1, {}, gpui_kit::markdown("Hello **Kit**").display};
  const auto scene = layout.compose(root, 240, 40);
  if (scene.nodes.size() != 1 || scene.nodes.front().text != "Hello Kit")
    return 1;
  std::cout << scene.nodes.front().text << '\n';
}
