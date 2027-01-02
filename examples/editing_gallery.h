#pragma once
#include <gpui/desktop.h>
#include <gpui/frame.h>
#include <gpui_kit/kit.h>
namespace editing_gallery {
using namespace gpui_kit;
constexpr int width = 860, height = 570;
constexpr float margin = 24, top = 70, field_height = 170, break_y = 268, summary = 246;
constexpr Id mode_id = 10, inspect_id = 11, editor_id = 100, rich_id = 10000, diff_id = 20000;
struct Story final : gpui::View {
  Theme theme;
  std::unique_ptr<gpui::TextSystem> system = gpui::windows_text();
  Editor editor{*system};
  RichText rich{*system};
  Diff diff;
  DivInspector inspector;
  bool inspect = false;
  gpui::DesktopWindow desktop;
  Id focused{};
  bool check = false, painted = false;
  void review(std::string_view text) {
    auto file = DiffFile::compare("src/total.cpp", "int total(int count) {\n    return count * 2;\n}\n", text);
    file.language = "cpp";
    diff.reset({std::move(file)});
  }
  Story() {
    editor.name = "Working copy";
    editor.language = "cpp";
    editor.set_text("int total(int count) {\n    // Include the initial item\n    return count * 2 + 1;\n}\n");
    editor.changed = [this](auto text) {
      review(text);
    };
    editor.completions = [](auto, size_t pos) {
      return std::vector<EditorAction>{{"Return zero", {pos, pos}, "return 0;"}};
    };
    review(editor.text());
    rich.set_markdown(
        "**Review notes**\n\nEdit the working copy to refresh the comparison.\n\nPress F7 for the next change.");
    rich.touch = true;
  }
  std::string title() const override { return "GPUI Kit / Review"; }
  std::pair<int, int> initial_size() const override { return {width, height}; }
  void opened(gpui::DesktopWindow& w) override { desktop = w; }
  void drawn(gpui::DrawOutcome frame) override {
    if (check && frame.attempts) {
      painted = true;
      desktop.close();
    }
  }
  bool route(const gpui::Event& e, Id id) {
    if (id == inspect_id && is_activation(e)) {
      inspect = !inspect;
      return true;
    }
    if (inspect && inspector.handle(e))
      return true;
    if (id == mode_id && is_activation(e)) {
      diff.mode(diff.mode() == DiffMode::split ? DiffMode::unified : DiffMode::split);
      return true;
    }
    if (id >= diff_id)
      return diff.handle(e, diff_id, id);
    if (id >= rich_id)
      return rich.handle(e, rich_id, id);
    return id >= editor_id && editor.handle(e, editor_id, id);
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
    auto snapshot = theme.snapshot();
    auto& t = *snapshot;
    gpui::Scene s;
    Rect viewport{0, 0, w, h};
    gpui::Element bg{1, viewport, "", gpui::Role::label, t.background};
    bg.hitTest = bg.tabStop = false;
    s.add(std::move(bg));
    auto available = std::max(1.f, w - 2 * margin);
    auto side = std::min(summary, available / 2);
    s.add(Button{mode_id, diff.mode() == DiffMode::split ? "Unified view" : "Split view"}.present(
        {margin, margin, side / 2, top - margin - margin / 2}, t));
    s.add(Button{inspect_id, "Inspect", false, inspect}.present(
        {w - margin - side / 2, margin, side / 2, top - margin - margin / 2}, t));
    editor.paint(s, editor_id, {margin, top, std::max(1.f, available - side - margin), field_height}, t, focus);
    rich.paint(s, rich_id, {w - margin - side, top, side, field_height}, t);
    diff.paint(s, diff_id, {margin, break_y, available, std::max(1.f, h - break_y - margin)}, t, focus);
    if (inspect) {
      inspector.update(s);
      inspector.paint(s, viewport, t);
    }
    return s;
  }
};
}  // namespace editing_gallery
