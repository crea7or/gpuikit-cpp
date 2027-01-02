#pragma once
#include <gpui_kit/composition.h>
#include <map>
#include <limits>
namespace gpui_kit {
inline constexpr float pane_minimum = 100;
enum class SplitAxis { horizontal, vertical };
struct ResizablePanel {
  Id id{};
  float size = 0, minimum = pane_minimum, maximum = std::numeric_limits<float>::max();
  bool fixed = false, hidden = false;
  Content content = {};
};
struct ResizeHandle {
  Id id{};
  Rect bounds;
  bool vertical = false;
  void paint(gpui::Scene&, const ThemeTokens&, bool active, bool focused, float value) const;
};
struct ResizableOptions {
  SplitAxis axis = SplitAxis::horizontal;
  bool rtl = false, disabled = false;
  std::function<void()> changed;
};
class ResizablePanelGroup : public ResizableOptions {
 public:
  void reset(std::vector<ResizablePanel>);
  bool hide(Id, bool);
  std::span<const ResizablePanel> panels() const { return items; }
  std::span<const Rect> layout(Rect);
  bool resize(Id, float delta);
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, Id focus = 0);
  bool handle(const gpui::Event&, Id target);

 private:
  std::vector<ResizablePanel> items;
  std::vector<Rect> boxes;
  Rect frame{};
  Id pressed{};
  float origin{};
};
enum class DockPlacement { center, left, right, bottom };
enum class DockEdge { center, left, right, top, bottom };
DockEdge dock_edge(Rect, float x, float y);
Rect dock_indicator(Rect, DockEdge);
struct PanelState {
  Id id{};
  std::string type, title, payload = {};
  bool hidden = false, closable = true, zoomable = true, title_bar = true;
  bool operator==(const PanelState&) const = default;
};
struct DockPanel {
  Content content = {};
  std::function<void(bool)> active = {}, zoomed = {};
  std::function<void()> removed = {};
  std::function<std::string()> save = {};
  std::function<void(Rect)> menu = {};
};
using PanelRegistry = std::map<std::string, std::function<DockPanel(const PanelState&)>>;
struct PaneNode {
  Id id{};
  std::vector<PanelState> tabs = {};
  size_t active{};
  SplitAxis axis = SplitAxis::horizontal;
  std::vector<PaneNode> children = {};
  float size{};
  bool operator==(const PaneNode&) const = default;
};
struct Dock {
  PaneNode root;
  float size = pane_minimum;
  bool open = true, collapsible = true;
  bool operator==(const Dock&) const = default;
};
struct DockAreaState {
  PaneNode center{1};
  std::optional<Dock> left = {}, right = {}, bottom = {};
  bool span_bottom = false;
  bool operator==(const DockAreaState&) const = default;
  std::string encode() const;
  static DockAreaState decode(std::string_view);
};
struct DockTarget {
  Id group{};
  DockEdge edge{};
  std::optional<size_t> index = {};
};
struct DockOptions {
  bool rtl = false, locked = false, allow_empty = false, close_buttons = false;
  float min_width = pane_minimum, min_height = pane_minimum;
  std::string name = "Workspace";
  std::function<void()> changed;
  std::function<void(Id)> request_focus;
};
class DockArea : public DockOptions {
 public:
  void restore(DockAreaState, const PanelRegistry& registry = {});
  DockAreaState dump() const;
  bool select(Id);
  bool hide(Id, bool hidden);
  bool close(Id);
  bool zoom(Id group);
  bool toggle(DockPlacement);
  bool resize(DockPlacement, float size);
  bool set_sizes(Id split, std::span<const float>);
  bool move(Id panel, DockTarget);
  bool insert(PanelState, DockPanel, Id group, bool activate = true);
  bool transfer(DockArea& destination, Id panel, Id group);
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, Id focus = 0);
  bool handle(const gpui::Event&, Id target);
  std::optional<DockTarget> target(float x, float y) const;
  Id zoomed() const { return enlarged; }

 private:
  enum class Action { tab, close, zoom, toggle, divider, edge, body, menu };
  struct Hit {
    Action action;
    Id id, group, panel;
    Rect box;
    DockPlacement side;
    size_t index{};
  };
  struct Gesture {
    Hit hit;
    float x, y;
    bool moved = false;
  };
  DockAreaState state;
  std::map<Id, DockPanel> views;
  std::vector<Id> displayed;
  Id enlarged{}, large_panel{}, base{};
  Rect bounds{};
  std::vector<Hit> hits;
  std::optional<Gesture> drag;
  std::optional<DockTarget> preview;
  std::map<Id, ResizablePanelGroup> splits;
  using Events = std::vector<std::function<void()>>;
  Events reconcile(Id focus = 0);
  static bool notify(Events);
  void paint_node(gpui::Scene&, PaneNode&, Rect, const ThemeTokens&, Id, DockPlacement, bool);
  bool adjust(const Hit&, float);
};
}  // namespace gpui_kit
