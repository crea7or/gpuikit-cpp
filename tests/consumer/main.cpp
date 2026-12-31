#include <gpui_kit/kit.h>
#include <gpui/capture.h>

#include <string_view>
namespace smoke {
inline constexpr auto row_height = 30;
inline constexpr auto width = 100;
inline constexpr auto height = 40;
inline constexpr auto icon_size = 8;
}  // namespace smoke
int main() {
  static_assert(std::string_view(KIT_SDK_VERSION) == "0.0.1");
  gpui::App app;
  auto& services = gpui_kit::init(app);
  auto owner = std::make_shared<int>(0);
  gpui_kit::NativeMenu commands;
  commands.add({1, "Check"}, owner, [&] {
    ++*owner;
  });
  if (!commands.invoke(1) || *owner != 1 || services.label("kit") != "kit")
    return 2;
#ifdef GPUI_HAS_WINDOWS
  auto system = gpui::windows_text();
  gpui_kit::Input input(*system, 180);
  const std::string text = "A\xf0\x9f\x98\x80";
  input.commit(text);
  if (!input.undo() || !input.model().text().empty() || !input.redo() || input.model().text() != text)
    return 3;
  gpui_kit::Root dialogs;
  if (!dialogs.open({5, gpui_kit::Layer::dialog, {7}}))
    return 4;
  struct Dialog final : gpui::View {
    gpui::Bitmap image = gpui_kit::icon(
        "<svg xmlns='http://www.w3.org/2000/svg' width='8' height='8'><rect width='8' height='8' fill='red'/></svg>",
        8,
        8);
    gpui::Id target = 0;
    gpui::Scene render(float, float, gpui::Id) override {
      gpui::Scene s;
      gpui::Element label{7, {0, 0, 110, 35}, "Styled", gpui::Role::button, target ? 0x002244u : 0u, 0};
      label.runs = {{0, 6, 18}};
      label.runs.front().color = 0x00ff00;
      s.add(std::move(label));
      gpui::Element icon{8, {110, 0, 8, 8}, "", gpui::Role::label};
      icon.image = image;
      s.add(std::move(icon));
      s.focus_on_commit(target);
      return s;
    }
    void event(const gpui::Event&, gpui::Id) override {}
  } view;
  gpui::NativeCapture capture(120, 40, gpui::Mode::warp);
  std::vector<unsigned char> a, b;
  view.target = dialogs.focus();
  capture.draw(view, a);
  if (!view.image || capture.frame().window.focus != 7 || a.at(4 * 114) < 200 || !dialogs.escape())
    return 5;
  view.target = 0;
  capture.draw(view, b);
  if (a == b || capture.frame().window.focus)
    return 6;
#endif
  gpui_kit::LayoutTree tree;
  gpui::Layout root;
  root.style.height = smoke::row_height;
  root.element = gpui::Element{1, {}, "ok"};
  return tree.compose(root, smoke::width, smoke::height).nodes.size() == 1 &&
                 gpui_kit::markdown("**ok**").display == "ok" &&
                 gpui_kit::icon("<svg width='8' height='8'/>", smoke::icon_size, smoke::icon_size)
             ? 0
             : 1;
}
