#pragma once
#include <gpui_kit/controls.h>
#include <gpui_kit/flow.h>
namespace gpui_kit {
namespace widgets_defaults {
inline constexpr auto width = 320;
inline constexpr auto height = 180;
inline constexpr auto tooltip_delay_ms = 500;
}  // namespace widgets_defaults

enum class DialogChangeReason { confirm, cancel, escape, outside, programmatic, owner_gone };
struct Panel {
  Overlay layer;
  std::weak_ptr<void> owner;
  Rect anchor{};
  float width = widgets_defaults::width, height = widgets_defaults::height;
  Placement side = Placement::bottom;
  bool rtl = false, confirm_enabled = true;
  std::string title, confirm = "OK", cancel = "Cancel";
  std::function<void(DialogChangeReason)> changed;
  std::string description = {}, close_label = "Close";
  Id close_id = 0;
  bool modal = true, escape_enabled = true, actions = false;
  std::optional<bool> outside_close = {};
  float dismiss_below = 0;
  std::optional<float> margin_top = {}, max_width = {};
  Align align = Align::start;
  std::function<bool(DialogChangeReason)> allow_close = {};
  std::function<void(gpui::Scene&, Rect, const ThemeTokens&)> content = {};
};
class WindowRoot {
  struct State;
  std::shared_ptr<State> state;

 public:
  class Handle {
    friend class WindowRoot;
    std::weak_ptr<State> state;
    uint64_t revision = 0;

   public:
    bool dismiss(DialogChangeReason = DialogChangeReason::programmatic) const;
    bool active() const;
    bool remove() const;
  };
  explicit WindowRoot(std::function<void()> invalidate = {});
  ~WindowRoot();
  WindowRoot(WindowRoot&&) = delete;
  WindowRoot& operator=(WindowRoot&&) = delete;

  WindowRoot(const WindowRoot&) = delete;
  WindowRoot& operator=(const WindowRoot&) = delete;
  Handle open(Panel);
  Root& focus();
  TextSelection& selection();
  void tooltip(Id, std::weak_ptr<void>, Rect, std::string, Time delay = Time{widgets_defaults::tooltip_delay_ms});
  void cancel_tooltip();
  void tooltip_options(Placement, Align, float gap, Time grace, bool enabled = true);
  void deactivate();
  bool route(const gpui::Event&, Id, Input* editor = nullptr, const std::function<bool()>& accept_suggestion = {});
  void paint(gpui::Scene&, Rect, const ThemeTokens&, Time delta);
  bool animating() const;
};
struct WindowMetrics {
  float border, corner, padding;
  static WindowMetrics resolve(float scale, bool maximized, bool fullscreen);
};
struct SliderState {
  Slider mapping;
  double first;
  std::optional<double> second;
  unsigned active = 0;
  bool captured = false;
  std::function<void(double, std::optional<double>)> changed;
  // Set from a press on coinciding thumbs until the pointer moves away.
  bool undecided = false;
  float press_x = 0;
  bool disabled = false;
  std::function<void()> released = {};
  bool set_accessible(double value, unsigned thumb = 0);
  bool handle(const gpui::Event&, Rect, bool rtl = false);
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, std::string label, bool rtl = false) const;
};
struct Switch {
  Checkbox value;
  float position = 0;
  bool handle(const gpui::Event&);
  void paint(gpui::Scene&, Id, Rect, std::string, const ThemeTokens&, Time);
  void paint_labeled(gpui::Scene&,
                     Id,
                     Rect,
                     std::string,
                     const ThemeTokens&,
                     Time,
                     bool label_first = false,
                     std::optional<unsigned> accent = {});
};
class Select {
  Choices options{ChoiceMode::select};
  Scrollbar scroll;
  bool showing = false;
  bool reveal = false;

 public:
  void reset(std::vector<Option>);
  bool open();
  void dismiss() {
    options.cancel();
    showing = false;
  }
  bool handle(const gpui::Event&);
  bool handle(const gpui::Event&, Id target);
  std::optional<Id> value() const;
  bool expanded() const { return showing; }
  void paint(gpui::Scene&, Id, Rect trigger, Rect viewport, const ThemeTokens&);
};
struct NativeMenuPopup {
  NativeMenu menu;
  gpui::Scene fallback(Rect, float row_height, const ThemeTokens&) const;
};
}  // namespace gpui_kit
