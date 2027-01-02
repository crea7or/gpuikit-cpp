#pragma once
#include <gpui_kit/composition.h>
namespace gpui_kit {
namespace overlay_defaults {
inline constexpr int grace = 250, delay = 500, linger = 150, timeout = 5000, feedback = 1500;
inline constexpr float menu_width = 224, menu_row = 32;
}  // namespace overlay_defaults
struct WindowBorder {
  bool client = true, maximized = false, fullscreen = false;
  bool left = false, top = false, right = false, bottom = false;
  float scale = 1;
  Rect paint(gpui::Scene&, Rect, const ThemeTokens&) const;
};
struct WindowChrome {
  TitleBar bar;
  std::string title;
  bool controls = true, minimize = true, maximize = true, maximized = false, fullscreen = false;
  std::function<void(gpui::WindowControl)> action;
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&, const Services* = nullptr);
  bool handle(const gpui::Event&, Id first, Id target) const;
};
// Screen work area is in the same logical coordinate system as the anchor.
struct Positioner {
  Placement side = Placement::bottom;
  Align align = Align::start;
  bool rtl = false;
  float gap = 0, margin = 0;
  std::optional<Rect> boundary = {}, work_area = {};
  std::optional<Corner> corner = {};
  Rect resolve(Rect anchor, Rect viewport, float width, float height) const;
};
struct Dialog {
  Panel panel;
  Dialog(Id, std::weak_ptr<void>, std::string title, std::vector<Id> controls = {});
  WindowRoot::Handle show(WindowRoot&) const;
};
struct AlertDialog : Dialog {
  AlertDialog(Id, std::weak_ptr<void>, std::string title, Id confirm, Id cancel);
};
struct Sheet : Dialog {
  Sheet(Id, std::weak_ptr<void>, std::string title, Placement, std::vector<Id> controls = {});
};
struct Popover : Dialog {
  Popover(Id, std::weak_ptr<void>, Rect anchor, std::vector<Id> controls = {});
};
struct Popup {
  Positioner position;
  Content content;
  float width = widgets_defaults::width, height = widgets_defaults::height;
  std::string name;
  Rect paint(gpui::Scene&, Id, Rect anchor, Rect viewport, const ThemeTokens&) const;
};
struct Tooltip {
  std::string text;
  Time delay{overlay_defaults::delay}, grace{overlay_defaults::grace};
  Placement side = Placement::top;
  Align align = Align::center;
  float gap = controls_defaults::spacing;
  bool enabled = true;
  void show(WindowRoot&, Id, std::weak_ptr<void>, Rect) const;
};
struct HoverCardOptions {
  Popup popup;
  Time delay{overlay_defaults::delay}, linger{overlay_defaults::linger};
  bool tap = false;
  std::function<void(bool)> changed;
};
class HoverCardPopup : public HoverCardOptions {
  HoverCard timer;
  Id trigger = 0;
  std::weak_ptr<void> owner;
  bool showing = false, closing = false;
  void set(bool);

 public:
  bool visible() const { return showing; }
  bool waiting() const { return !tap && trigger && (!showing || closing); }
  void request(Id, std::weak_ptr<void>, Time now);
  void leave(Time now, bool entering_card = false);
  bool handle(const gpui::Event&, Id target, Id card, Time now);
  void paint(gpui::Scene&, Id, Rect anchor, Rect viewport, const ThemeTokens&, Time now);
};
struct ClipboardButton {
  std::string text, label = "Copy", copied_label = "Copied";
  bool disabled = false;
  Time remaining{};
  std::function<std::string()> source;
  std::function<void()> copied;
  bool handle(const gpui::Event&, gpui::Clipboard&);
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, Time dt, const Services* = nullptr);
};
enum class Politeness { polite, assertive };
struct LiveRegion {
  std::string text;
  Politeness priority = Politeness::polite;
  std::function<void(std::string, Politeness)> announce;
  bool update(std::string);
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&) const;
#ifdef GPUI_HAS_WINDOWS
  static bool notify_window(void* hwnd, std::string_view, Politeness);
#endif
};
enum class NotificationType { normal, info, success, warning, error };
enum class NotificationDelivery { in_app, system, both };
struct Notification {
  Id id{};
  std::string message;
  std::string title = {}, category = {};
  NotificationType type = NotificationType::normal;
  NotificationDelivery delivery = NotificationDelivery::in_app;
  Corner corner = Corner::top_right;
  Time timeout{overlay_defaults::timeout};
  bool closable = true;
  std::function<void()> clicked = {}, closed = {};
  std::string system_tag() const;
};
struct NotificationOptions {
  std::function<void(const Notification&)> send_system;
  std::string close_label = "Close";
};
class NotificationList : public NotificationOptions {
  ToastManager clock;
  std::map<Id, Notification> entries;
  Id hovered = 0;

 public:
  explicit NotificationList(size_t limit = 3) : clock(limit) {}
  void push(Notification);
  bool dismiss(Id);
  size_t dismiss_category(std::string_view);
  void clear();
  bool handle(const gpui::Event&, Id);
  bool animating() const;
  size_t size() const { return entries.size(); }
  void paint(gpui::Scene&, Rect, const ThemeTokens&, Time dt, Id focus = 0);
};
struct MenuStyle {
  std::string shortcut = {}, accessible_name = {}, icon = {};
  bool danger = false;
};
struct PopupMenuOptions {
  NativeMenu menu;
  std::map<unsigned, MenuStyle> styles;
  std::string label = "Menu";
  bool occlude = true, rtl = false;
  float width = overlay_defaults::menu_width;
};
class PopupMenu : public PopupMenuOptions {
  struct Level {
    std::vector<gpui::MenuItem> items;
    size_t cursor = 0;
    float offset = 0, limit = 0;
    bool reveal = true;
  };
  struct Hit {
    size_t depth, index;
  };
  std::vector<Level> levels;
  std::map<Id, Hit> hits;
  Rect anchor{};
  Id restore = 0;
  bool focus_pending = false;
  Id menu_focus = 0;
  bool enter(size_t depth, size_t index, bool hover);
  bool push(std::vector<gpui::MenuItem>);

 public:
  bool open(Rect, Id trigger);
  bool expanded() const { return !levels.empty(); }
  bool dismiss();
  bool handle(const gpui::Event&, Id target);
  bool context(const gpui::Event&, Id trigger, Rect);
  bool dropdown(const gpui::Event&, Id trigger, Rect);
  void paint(gpui::Scene&, Id first, Rect viewport, const ThemeTokens&);
};
using ContextMenu = PopupMenu;
using DropdownMenu = PopupMenu;
struct AppMenuBar {
  struct Entry {
    CommandItem trigger;
    NativeMenu menu;
  };
  std::vector<Entry> items;
  PopupMenu popup;
  Id current = 0, context = 0;
  std::map<Id, Rect> bounds;
  bool handle(const gpui::Event&, Id target, Id focus);
  void paint(gpui::Scene&, Id first, Rect bar, Rect viewport, const ThemeTokens&);
};
struct CommandEntry {
  CommandItem item;
  std::string keywords = {}, shortcut = {};
  Content content = {};
};
struct CommandGroup {
  std::string title;
  std::vector<CommandEntry> items;
};
struct CommandOptions {
  std::string placeholder = "Search commands", empty = "No results";
  bool searchable = true, filterable = true, loading = false, highlight_matches = true;
  std::function<void(std::string)> query_changed;
  std::function<void(Id)> selected, confirmed;
  std::function<void()> cancelled;
};
class CommandPalette : public CommandOptions {
  Input editor;
  std::vector<CommandGroup> groups;
  struct Match {
    size_t group, item;
  };
  std::vector<Match> rows;
  std::optional<size_t> cursor;
  float offset = 0, limit = 0;
  Rect field{};
  bool reveal = true, filtered = true;
  const CommandEntry& entry(size_t) const;
  void choose(size_t);
  bool confirm(size_t);
  void filter(bool);

 public:
  explicit CommandPalette(gpui::TextSystem&);
  void reset(std::vector<CommandGroup>);
  void set_query(std::string);
  std::string_view query() const;
  Id selection() const;
  size_t matched_count() const { return rows.size(); }
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&, Id focus = 0);
};
}  // namespace gpui_kit
