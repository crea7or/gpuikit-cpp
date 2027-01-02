#pragma once
#include <gpui_kit/events.h>

#include <chrono>
#include <set>
namespace gpui_kit {
namespace controls_defaults {
inline constexpr auto corner_radius = 6;
inline constexpr auto spacing = 8;
inline constexpr auto font_size = 15;
inline constexpr auto border = 0xaabbcc;
inline constexpr auto disabled = 0x8192a3;
}  // namespace controls_defaults

using gpui::Id;
using gpui::Rect;
using Time = std::chrono::milliseconds;
enum class ThemeMode { light, dark };
struct ThemeTokens {
  unsigned background, surface, foreground, accent, muted, danger, selection;
  float radius = controls_defaults::corner_radius, spacing = controls_defaults::spacing,
        font_size = controls_defaults::font_size;
  bool reduced_motion = false;
  unsigned border = controls_defaults::border, disabled = controls_defaults::disabled;
  float shadow = controls_defaults::spacing;
};
class Theme {
  std::shared_ptr<const ThemeTokens> current;

 public:
  explicit Theme(ThemeMode mode = ThemeMode::light) { set(mode); }
  void set(ThemeMode);
  void set(ThemeTokens tokens) { current = std::make_shared<const ThemeTokens>(tokens); }
  auto snapshot() const { return current; }
};
struct Services {
  Theme theme;
  std::function<gpui::Bitmap(std::string_view, unsigned, unsigned)> icons;
  std::function<std::string(std::string_view)> translate;
  std::function<Time()> clock = []() {
    return std::chrono::duration_cast<Time>(std::chrono::steady_clock::now().time_since_epoch());
  };
  std::string label(std::string_view key) const {
    auto text = translate ? translate(key) : std::string{};
    return text.empty() ? std::string(key) : text;
  }
};
bool system_reduced_motion();
enum class Corner { top_left, top_right, bottom_left, bottom_right };
Rect corner_position(float x, float y, float width, float height, Rect boundary, Corner);
Services& init(gpui::App&);
enum class Placement { top, bottom, left, right };
enum class Align { start, center, end };
struct ResolvedPosition {
  Placement side{};
  Rect bounds;
};
ResolvedPosition position(
    Rect trigger, Rect viewport, float w, float h, Placement, Align = Align::center, bool rtl = false, float gap = 0);
enum class Layer { popover, dialog, alert, sheet };
struct Overlay {
  Id key;
  Layer kind;
  std::vector<Id> controls;
  Id restore = 0;
  bool restore_keyboard = false;
  bool trap = true;
};
class Root {
  std::vector<Overlay> stack;
  Id focused = 0;
  bool keyboard = false;

 public:
  Id focus() const { return focused; }
  bool focus_visible() const { return keyboard; }
  Id top() const { return stack.empty() ? 0 : stack.back().key; }
  bool focus(Id, bool via_keyboard);
  bool open(Overlay);
  bool dismiss(Id);
  bool remove(Id);
  bool escape() { return dismiss(top()); }
  void tab(bool reverse = false);
  void deactivate();
};
struct Button {
  Id id;
  std::string label;
  bool disabled = false, selected = false, pressed = false;
  bool handle(const gpui::Event&, bool inside = true);
  gpui::Element present(Rect, const ThemeTokens&, bool focus_visible = false) const;
};
enum class Check { off, mixed, on };
struct Checkbox {
  Check state = Check::off;
  bool disabled = false;
  std::function<void(Check)> changed = {};
  void activate() {
    if (disabled)
      return;
    state = state == Check::on ? Check::off : Check::on;
    auto notify = changed;
    if (notify)
      notify(state);
  }
  bool handle(const gpui::Event&);
  gpui::Element present(Id, std::string, Rect, gpui::Role role = gpui::Role::checkBox) const;
};
enum class ChoiceMode { radio, tabs, select, toggle_group };
struct Option {
  Id id;
  std::string label;
  bool disabled = false;
  Id panel = 0;
};
struct ChoiceEvents {
  std::function<void(Id, bool)> changed;
};
class Choices : public ChoiceEvents {
  ChoiceMode mode;
  std::vector<Option> options;
  std::set<Id> chosen;
  Id active = 0;
  Id first_enabled() const;

 public:
  explicit Choices(ChoiceMode m) : mode(m) {}

  bool handle(const gpui::Event&, Id, bool rtl = false);
  // The first selected option, or null. Valid until the next reset.
  const Option* selection() const;
  Id active_panel() const;
  void reset(std::vector<Option>);
  bool move(bool forward, bool rtl = false);
  void accept();
  void cancel();
  Id cursor() const { return active; }
  const std::vector<Option>& items() const { return options; }
  bool selected(Id key) const { return chosen.contains(key); }
  gpui::Scene present(Rect, float stride, size_t first = 0, size_t count = static_cast<size_t>(-1)) const;
};
class Slider {
  double low, high, step;
  bool logarithmic;
  std::function<double(double)> normalize, denormalize;

 public:
  Slider(double min, double max, double increment = 0, bool log = false);
  Slider(double min,
         double max,
         std::function<double(double)> to_fraction,
         std::function<double(double)> from_fraction,
         double increment = 0);
  double fraction(double value) const;
  double value(double fraction) const;
  gpui::AccessibleRange accessible_range(double value) const;
  std::pair<double, double> range(double a, double b) const;
  gpui::Element present(Id, Rect, double) const;
};
class OtpInput {
  bool disabled = false;
  size_t length;
  std::string code;
  size_t caret = 0;

 public:
  explicit OtpInput(size_t count) : length(count) {
    if (!length)
      throw std::invalid_argument("length");
  }
  enum class Event { ignored, change, complete };
  void set_disabled(bool value) { disabled = value; }
  Event edit(std::string_view);
  void set(std::string s) {
    code = std::move(s);
    caret = code.size();
  }
  bool navigate(unsigned key);
  size_t cursor() const { return caret; }
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, bool focused) const;
  const auto& value() const { return code; }
};
class HoverCard {
  Id owner = 0;
  Time due{};

 public:
  void request(Id key, Time now, Time delay) {
    owner = key;
    due = now + delay;
  }
  void leave(Id key, bool entering_card = false) {
    if (owner == key && !entering_card)
      owner = 0;
  }
  Id visible(Time now) const { return now >= due ? owner : 0; }
};
enum class ToastPhase { starting, present, ending };
struct Toast {
  Id id;
  std::string text;
  Time remaining;
  bool paused = false;
  Time age{};
  ToastPhase phase = ToastPhase::starting;
  float opacity(bool reduced) const;
};
struct ToastChanges {
  std::vector<Id> presented, ending, removed;
};
class ToastManager {
  std::vector<Toast> items;
  size_t limit;

 public:
  explicit ToastManager(size_t count = 3) : limit(count) {}
  std::optional<Toast> push(Toast);
  void pause(Id, bool);
  bool dismiss(Id);
  std::vector<Id> dismiss_all();
  ToastChanges advance(Time elapsed, bool reduced = false);
  void paint(gpui::Scene&, Id base, Rect viewport, const ThemeTokens&) const;
  std::vector<Toast> visible() const;
  std::span<const Toast> mounted() const { return items; }
};
struct Collapsible {
  bool expanded = false;
  float progress = 0;
  float advance(float height, Time elapsed, bool reduced = false);
  bool children_focusable() const { return expanded; }
};
struct TitleBar {
  Rect bounds;
  std::vector<std::pair<Rect, gpui::WindowControl>> children;
  gpui::WindowControl hit(float x, float y) const;
};
class NativeMenu {
  struct Command {
    gpui::MenuItem item;
    std::weak_ptr<void> owner;
    std::function<void(unsigned)> action;
  };
  std::vector<Command> commands;

 public:
  // An item with children is a submenu. Its action runs for the chosen
  // descendant. Accept an unsigned argument to receive the ID of that command.
  static bool is_separator(const gpui::MenuItem& item) { return item.children.empty() && item.title.empty(); }
  void add(gpui::MenuItem, std::weak_ptr<void>, std::function<void()>);
  void add(gpui::MenuItem, std::weak_ptr<void>, std::function<void(unsigned)>);
  std::vector<gpui::MenuItem> items() const;
  bool invoke(unsigned) const;
#ifdef GPUI_HAS_WINDOWS
  bool popup(void* window, int screen_x, int screen_y) const;
#endif
};
}  // namespace gpui_kit
