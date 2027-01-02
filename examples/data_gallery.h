#pragma once
#include <gpui/desktop.h>
#include <gpui/frame.h>
#include <gpui_kit/kit.h>
namespace data_gallery {
using namespace gpui_kit;
constexpr int width = 800, height = 540;
constexpr float margin = 24, sidebar = 210, line = 40, top = 88, panel = 260;
constexpr Id picker = 100, tree_id = 200, folder = 201, leaf = 202, grid_id = 300, left = 301, right = 302,
             table_id = 400, project = 401, state = 402, first_record = 1000, first_choice = 20000, first_cell = 50000,
             records = 10000;
struct Story final : gpui::View {
  std::unique_ptr<gpui::TextSystem> system = gpui::windows_text();
  Theme theme;
  Combobox combo{*system};
  Tree tree;
  DataTable table;
  GridLayout grid;
  gpui::DesktopWindow desktop;
  bool check = false, painted = false;
  Id focused{};
  Story() {
    combo.name = "Find project";
    combo.scrollbar_id = tree_id - 1;
    ListSection choices{};
    std::vector<TableRow> data;
    for (Id i = 0; i < records; ++i) {
      auto text = "Project " + std::to_string(i + 1);
      choices.items.push_back({first_choice + i, text});
      data.push_back({first_record + i, {text, i % 2 ? "In review" : "Ready"}});
    }
    combo.reset({std::move(choices)});
    combo.confirmed = [this](Id id) {
      auto record = id - first_choice + first_record;
      table.set_selected({&record, 1});
      table.reveal(record);
    };
    tree.name = "Workspace";
    tree.reset(
        {{{folder, "Projects"}, {{{leaf, "All projects"}}, {{leaf + 1, "In review"}}, {{leaf + 2, "Ready"}}}, true}});
    tree.changed = [this](auto ids) {
      table.filter(ids.front() > leaf ? tree.item(ids.front()).label : "");
    };
    table.caption = "Projects";
    table.scrollbar_id = table_id + 3;
    table.cell_id = [](Id id, Id column) {
      return first_cell + 2 * id + column - project;
    };
    table.reset({{project, "Project", panel, true}, {state, "Status", sidebar}}, std::move(data));
    grid.reset(2, {{{left, 0, 0}, "Planning"}, {{right, 1, 0}, "Delivery"}});
  }
  std::string title() const override { return "GPUI Kit / Data"; }
  std::pair<int, int> initial_size() const override { return {width, height}; }
  void opened(gpui::DesktopWindow& w) override { desktop = w; }
  void drawn(gpui::DrawOutcome frame) override {
    if (check && frame.attempts) {
      painted = true;
      desktop.close();
    }
  }
  bool route(const gpui::Event& e, Id id) {
    if (combo.expanded() || id == picker)
      return combo.handle(e, picker, id);
    if (id >= grid_id && id < table_id)
      return grid.handle(e, id);
    if (id >= tree_id && id < grid_id)
      return tree.handle(e, id);
    return table.handle(e, id);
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
    auto available = std::max(0.f, w - sidebar - 3 * margin);
    gpui::Element title{2,
                        {sidebar + 2 * margin, margin, available, line},
                        std::to_string(table.matched_count()) + " projects",
                        gpui::Role::heading,
                        t.background};
    title.foreground = t.foreground;
    title.bold = true;
    title.hitTest = title.tabStop = false;
    s.add(std::move(title));
    tree.paint(s, tree_id, {margin, top, sidebar, panel}, t, focus);
    table.paint(s, table_id, {sidebar + 2 * margin, top, available, std::max(0.f, h - top - margin)}, t, focus);
    grid.paint(s, grid_id, {margin, top + panel + margin, sidebar, top}, t);
    combo.paint(s, picker, {margin, margin, sidebar, line}, viewport, t, focus);
    return s;
  }
};
}  // namespace data_gallery
