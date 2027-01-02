#pragma once
#include <gpui_kit/settings.h>
#include <span>

namespace gpui_kit {
namespace composition_defaults {
inline constexpr float row = 36, text_width = 120, rail = 180, compact = 48;
inline constexpr int duration = 180;
}  // namespace composition_defaults
// A slot paints into its assigned bounds. The owner retains state and routes input.
using Content = std::function<void(gpui::Scene&, Rect, const ThemeTokens&)>;
struct CommandItem {
  Id id{};
  std::string label;
  bool disabled = false;
  std::function<void()> clicked = {};
  std::string icon = {}, accessible_name = {};
  float extent = 0;
};
struct Link {
  CommandItem item;
  std::string href;
  std::function<void(std::string)> open;
  ControlStyle style;
  bool handle(const gpui::Event&) const;
  void paint(gpui::Scene&, Rect, const ThemeTokens&, bool focused = false) const;
};
struct Breadcrumb {
  std::vector<CommandItem> items;
  std::string separator = "›";
  bool handle(const gpui::Event&, Id) const;
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, std::string label, bool rtl = false) const;
};
enum class GroupBoxVariant { normal, fill, outline };
struct GroupBox {
  std::string title;
  GroupBoxVariant variant = GroupBoxVariant::normal;
  Content content = {};
  static GroupBoxVariant parse(std::string_view);
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&) const;
};
struct Empty {
  std::string title, description;
  Content media = {}, actions = {};
  float media_width = composition_defaults::compact;
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&) const;
};
enum class AlertVariant { normal, info, success, warning, error };
struct Alert {
  std::string title, message;
  AlertVariant variant = AlertVariant::normal;
  std::function<void()> closed;
  std::string close_label = "Close";
  bool handle(const gpui::Event&, Id first, Id target) const;
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&) const;
};
struct Disclosure {
  CommandItem header;
  Id panel{};
  Content body;
  float height = composition_defaults::row;
  bool open = false;
  float progress = 0;
};
struct Accordion {
  std::vector<Disclosure> items;
  bool multiple = false, disabled = false, bordered = false;
  std::function<void(Id, bool)> changed;
  Id last_focus = 0, focused_header = 0;
  size_t focused_index = 0;
  bool handle(const gpui::Event&, Id);
  float paint(gpui::Scene&, Rect, const ThemeTokens&, Time elapsed, Id focus = 0);
  bool animating() const;
};
float paint_collapsible(Collapsible&, gpui::Scene&, Id, Rect, const ThemeTokens&, Time elapsed, const Content&);
struct DescriptionItem {
  std::string label, value;
  size_t span = 1;
  bool separator = false;
  Content content = {};
};
struct DescriptionList {
  std::vector<DescriptionItem> items;
  size_t columns = 1;
  bool vertical = false, bordered = false;
  float label_width = composition_defaults::text_width;
  float paint(gpui::Scene&, Rect, const ThemeTokens&) const;
};
struct Field {
  Id id{};
  std::string label;
  Content control;
  std::string description = {}, error = {};
  bool hidden = false, disabled = false, required = false;
  size_t span = 1;
};
struct Form {
  std::vector<Field> fields;
  size_t columns = 1;
  bool vertical = false, indent = true;
  float label_width = composition_defaults::text_width;
  Content footer;
  float footer_width = composition_defaults::rail;
  float paint(gpui::Scene&, Rect, const ThemeTokens&) const;
};
// Editors borrow the supplied control. Keep it at a stable address.
class SettingField {
  std::function<void(gpui::Scene&, Rect, const ThemeTokens&, Id, Rect)> render;
  std::function<bool(const gpui::Event&, Id, Rect)> route;
  Rect bounds{};

 public:
  SettingField() = default;
  SettingField(Id, Checkbox&);
  SettingField(Id, Switch&);
  SettingField(Id, Input&);
  SettingField(Id, NumberInput&);
  SettingField(Id, Select&);
  Content content(Id focus, Rect viewport);
  bool handle(const gpui::Event&, Id);
};
struct SettingItem {
  Field field;
  std::function<void()> reset = {};
  std::string keywords = {};
  SettingField editor = {};
};
struct SettingGroup {
  Id id{};
  std::string title;
  std::vector<SettingItem> items;
  Content footer = {};
  std::optional<GroupBoxVariant> variant = {};
};
struct SettingPage {
  Id id{};
  std::string title;
  std::vector<SettingGroup> groups;
  std::string section = {};
  bool folded = false;
};
struct SettingsOptions {
  std::vector<SettingPage> pages;
  bool searchable = true;
  GroupBoxVariant variant = GroupBoxVariant::normal;
  std::string placeholder = "Search settings";
};
class Settings : public SettingsOptions {
  Input search;
  Id page{}, group{}, pending{}, restore{}, last_field{};
  float menu_offset = 0;
  float offset = 0, limit = 0;
  Rect search_rect{};
  std::vector<std::pair<Id, float>> positions;
  std::map<Id, Id> owner;

 public:
  explicit Settings(gpui::TextSystem&);
  Id selected_page() const { return page; }
  Id selected_group() const { return group; }
  void set_query(std::string);
  std::string_view query() const;
  bool select(Id);
  bool reveal_item(Id);
  std::vector<Id> results() const;
  void reset_visible() const;
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&, Id focus = 0);
};
enum class NavEvent { pushed, popped, forwarded, replaced, cleared };
struct NavPage {
  Id id{};
  Content content;
  Id focus = 0;
};
struct NavStackOptions {
  std::function<void(NavEvent)> changed;
};
class NavStack : public NavStackOptions {
  std::vector<NavPage> history;
  size_t cursor = 0;
  std::optional<NavPage> outgoing;
  float progress = 1;
  bool restore = false, backwards = false;
  void transition(NavPage, NavEvent, bool);

 public:
  size_t depth() const { return history.empty() ? 0 : cursor + 1; }
  Id current() const { return history.empty() ? 0 : history[cursor].id; }
  bool animating() const { return outgoing.has_value(); }
  void push(NavPage, bool animate = true);
  void replace(NavPage, bool animate = true);
  bool pop(bool animate = true);
  bool pop_to_root(bool animate = true);
  bool forward(bool animate = true);
  void clear();
  void paint(gpui::Scene&, Rect, const ThemeTokens&, Time elapsed, Id focus = 0);
};
// Keeps one keyboard stop and resolves removed items by logical position.
struct RovingFocus {
  Id active = 0, pending = 0;
  size_t position = 0;
  bool move(const gpui::Event&, Id, std::span<const CommandItem>, bool vertical, bool rtl);
  void reconcile(gpui::Scene&, std::span<const CommandItem>, Id focus, Id preferred = 0);
};
struct Toolbar {
  std::vector<CommandItem> items;
  RovingFocus cursor;
  bool vertical = false, disabled = false;
  ControlSize size{};
  bool handle(const gpui::Event&, Id, bool rtl = false);
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, std::string label, Id focus = 0, bool rtl = false);
};
using ToolbarGroup = Toolbar;
struct StatusBar {
  std::vector<CommandItem> left, right;
  bool handle(const gpui::Event&, Id) const;
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, std::string label, bool rtl = false) const;
};
enum class SidebarMode { none, icon, offcanvas };
struct SidebarItem {
  CommandItem item;
  std::vector<SidebarItem> children = {};
  bool expanded = false;
};
struct SidebarGroup {
  std::string label;
  std::vector<SidebarItem> items;
  std::string suffix = {};
};
struct Sidebar {
  std::vector<SidebarGroup> groups;
  std::function<void(Id)> context_menu;
  Content header, footer;
  SidebarMode mode = SidebarMode::icon;
  bool collapsed = false;
  Id selected = 0;
  RovingFocus cursor;
  float offset = 0, limit = 0, progress = 0, previous_height = 0;
  bool handle(const gpui::Event&, Id, bool rtl = false);
  float paint(
      gpui::Scene&, Id, Rect, const ThemeTokens&, std::string label, Time elapsed, Id focus = 0, bool rtl = false);
};
enum class TabVariant { tab, outline, pill, segmented, underline, folder };
struct TabBar {
  std::vector<CommandItem> items;
  Id selected = 0;
  RovingFocus cursor;
  TabVariant variant = TabVariant::tab;
  bool vertical = false, flex = false, tab_stop = true;
  float offset = 0, limit = 0, max_width = 0, previous_length = 0;
  Id previous_focus = 0;
  Id reveal = 0;
  std::function<void(Id)> changed, context_menu;
  std::function<void(Id, size_t)> reordered;
  bool handle(const gpui::Event&, Id, bool rtl = false);
  bool reorder(Id source, Id target, bool after);
  std::vector<Id> overflow;
  Id menu_id = 0, drag_id = 0;
  bool menu_open = false;
  std::vector<Rect> geometry;
  void paint_overflow(gpui::Scene&, Id first, Rect trigger, Rect viewport, const ThemeTokens&);
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, std::string label, Id focus = 0, bool rtl = false);
};
using Tabs = TabBar;
using Tab = CommandItem;
struct CarouselOptions {
  std::vector<CommandItem> slides;
  bool vertical = false, looping = false;
  float gap = 0;
  std::string previous_label = "Previous", next_label = "Next";
  std::function<void(size_t)> changed;
};
class Carousel : public CarouselOptions {
  std::vector<float> points;
  float cycle = 0, viewport = 0, offset = 0, origin = 0, destination = 0, progress = 1, primary = 0, cross = 0;
  size_t index = 0;
  bool dragging = false, locked = false, wheeling = false;
  Time quiet{};
  Id pending = 0, selected_id = 0;
  bool go(size_t, int direction, bool notify);
  bool settle(bool notify = true);
  float snap(size_t) const;

 public:
  size_t selected() const { return index; }
  float scroll_offset() const { return offset; }
  bool animating() const { return progress < 1 || wheeling; }
  void layout(float length);
  void set_index(size_t);
  bool next();
  bool previous();
  bool handle(const gpui::Event&, Id first, Id target, bool rtl = false);
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&, Time elapsed, Id focus = 0, bool rtl = false);
};
}  // namespace gpui_kit
