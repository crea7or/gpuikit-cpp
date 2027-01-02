#pragma once
#include <gpui/desktop.h>
#include <gpui/frame.h>
#include <gpui_kit/kit.h>
namespace dock_gallery {
using namespace gpui_kit;
constexpr int width = 900, height = 600;
constexpr float margin = 16, toolbar = 56, button_width = 106, sidebar = 208, console = 144;
constexpr Id save_id = 1, load_id = 2, workspace = 10, documents = 20, outline = 21, output = 22, readme = 30,
             source = 31, files = 32, log = 33;
struct Story final : gpui::View {
  Theme theme;
  DockArea dock;
  PanelRegistry registry;
  std::string saved;
  gpui::DesktopWindow desktop;
  bool check = false, painted = false;
  Id focused{};
  Story() {
    registry["text"] = [](const PanelState& p) {
      DockPanel view;
      view.content = [text = p.payload](gpui::Scene& s, Rect r, const ThemeTokens& t) {
        gpui::Element e{0, r, text, gpui::Role::label, t.surface};
        e.foreground = t.foreground;
        e.hitTest = e.tabStop = false;
        s.add(std::move(e));
      };
      return view;
    };
    DockAreaState layout;
    layout.center = {documents,
                     {{readme, "text", "Overview", "Drag a tab to the edge to split the view."},
                      {source, "text", "main.cpp", "int main() { return 0; }"}}};
    layout.left = Dock{{outline, {{files, "text", "Explorer", "src / main.cpp"}}}, sidebar};
    layout.bottom = Dock{{output, {{log, "text", "Build", "Build succeeded"}}}, console};
    dock.close_buttons = true;
    dock.restore(layout, registry);
    saved = layout.encode();
  }
  std::string title() const override { return "GPUI Kit / Workspace"; }
  std::pair<int, int> initial_size() const override { return {width, height}; }
  void opened(gpui::DesktopWindow& w) override { desktop = w; }
  void drawn(gpui::DrawOutcome frame) override {
    if (check && frame.attempts) {
      painted = true;
      desktop.close();
    }
  }
  bool route(const gpui::Event& e, Id id) {
    if (is_activation(e) && id == save_id) {
      saved = dock.dump().encode();
      return true;
    }
    if (is_activation(e) && id == load_id) {
      dock.restore(DockAreaState::decode(saved), registry);
      return true;
    }
    return dock.handle(e, id);
  }
  bool intercept_key(const gpui::Event& e) override {
    if (!route(e, focused))
      return false;
    desktop.schedule_frame({gpui::FrameSource::application, true});
    return true;
  }
  void event(const gpui::Event& e, Id id) override {
    if (route(e, id))
      desktop.schedule_frame({gpui::FrameSource::application, true});
  }
  gpui::Scene render(float w, float h, Id focus) override {
    focused = focus;
    auto t = theme.snapshot();
    gpui::Scene s;
    s.add(Button{save_id, "Save layout"}.present({margin, margin, button_width, toolbar - 2 * margin}, *t));
    s.add(Button{load_id, "Restore"}.present({2 * margin + button_width, margin, button_width, toolbar - 2 * margin},
                                             *t));
    dock.paint(
        s, workspace, {margin, toolbar, std::max(0.f, w - 2 * margin), std::max(0.f, h - toolbar - margin)}, *t, focus);
    return s;
  }
};
}  // namespace dock_gallery
