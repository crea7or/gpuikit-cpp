#pragma once
#include <gpui_kit/display.h>
#include <array>
#include <map>

namespace gpui_kit {
class ControlSize {
  enum class Kind { xs, sm, md, lg, custom };
  Kind kind = Kind::md;
  float pixels = 0;
  explicit ControlSize(Kind k) : kind(k) {}

 public:
  ControlSize() = default;
  explicit ControlSize(float);
  static ControlSize parse(std::string_view);
  std::string_view name() const;
  float row_height() const;
  ControlSize at_least(ControlSize) const;
  ControlSize at_most(ControlSize) const;
  bool operator==(const ControlSize&) const = default;
};
// Own both palettes independently, retaining user changes across mode switches.
class ThemeRegistry {
  std::map<std::string, ThemeTokens, std::less<>> entries;

 public:
  ThemeRegistry();
  void put(std::string name, ThemeTokens);
  bool apply(Theme&, std::string_view name) const;
};
struct ControlStyle {
  std::string accessible_name, tooltip, automation_id;
  std::optional<ControlSize> size;
  bool tab_stop = true;
  int tab_index = 0;
  void apply(gpui::Element&) const;
};
enum class ButtonVariant {
  normal,
  primary,
  secondary,
  danger,
  success,
  warning,
  info,
  ghost,
  link,
  text,
  custom_color
};
struct StyledButton {
  Button button{};
  ControlStyle style;
  ButtonVariant variant = ButtonVariant::normal;
  std::optional<Icon> icon;
  std::optional<unsigned> background, foreground, border, gradient, hover, active;
  std::optional<float> radius;
  bool outline = false, loading = false, open = false;
  std::function<void()> clicked;
  bool handle(const gpui::Event&, bool inside = true);
  void paint(gpui::Scene&, Rect, const ThemeTokens&, Time elapsed = {}, bool focused = false) const;
};
struct Toggle {
  StyledButton control;
  std::function<void(bool)> changed;
  bool handle(const gpui::Event&);
  void paint(gpui::Scene&, Rect, const ThemeTokens&, Time elapsed = {}) const;
};
struct ButtonGroup {
  std::vector<StyledButton> buttons;
  mutable Id pending_focus = 0;
  bool disabled = false, multiple = false, vertical = false, segmented = false, outline = false;
  std::function<void(std::vector<Id>)> changed;
  bool handle(const gpui::Event&, Id, bool rtl = false);
  void paint(gpui::Scene&, Id group, Rect, const ThemeTokens&, std::string label, bool rtl = false) const;
};
using ToggleGroup = ButtonGroup;
struct RadioGroup {
  Choices options{ChoiceMode::radio};
  mutable bool focus_cursor = false;
  bool disabled = false, vertical = false;
  bool handle(const gpui::Event&, Id, bool rtl = false);
  void paint(gpui::Scene&, Id group, Rect, const ThemeTokens&, std::string label, bool rtl = false) const;
};
struct DropdownButton {
  StyledButton action;
  Select menu;
  bool skip_enter = false;
  std::string menu_label = "More actions";
  std::function<void(Id)> selected;
  bool handle(const gpui::Event&, Id target);
  void paint(gpui::Scene&, Rect, Rect viewport, const ThemeTokens&, Time elapsed = {});
};
struct Rating {
  static constexpr size_t default_max = 5;
  size_t value = 0, maximum = default_max, hovered = 0;
  bool disabled = false;
  std::optional<unsigned> color;
  std::function<void(size_t)> changed;
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(
      gpui::Scene&, Id first, Rect, const ThemeTokens&, bool rtl = false, const Services* services = nullptr) const;
};
struct StepperItem {
  std::string label;
  bool disabled = false;
  std::optional<Icon> icon = {};
};
struct Stepper {
  std::vector<StepperItem> items;
  mutable Id pending_focus = 0;
  size_t selected = 0;
  bool disabled = false, vertical = false, center = true;
  std::function<void(size_t)> changed;
  bool handle(const gpui::Event&, Id group, Id target, bool rtl = false);
  void paint(gpui::Scene&, Id group, Rect, const ThemeTokens&, std::string label, bool rtl = false) const;
};
struct NumberStep {
  double amount = 1;
  std::optional<double> minimum = {}, maximum = {};
  std::function<double(double, bool)> custom = {};
  std::optional<std::string> next(std::string_view, bool increment) const;
};
struct NumberInput {
  Input editor;
  NumberStep step;
  ControlStyle style;
  bool disabled = false, stepper = true, controls_right = false;
  std::string placeholder, prefix, suffix;
  std::function<void(std::string)> changed;
  explicit NumberInput(gpui::TextSystem&, float width);
  bool handle(const gpui::Event&, Id first, Id target, Rect);
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&, bool focused, const Services* services = nullptr);
};
struct Hsla {
  double hue = 0, saturation = 0, lightness = 0, alpha = 1;
  static std::optional<Hsla> parse(std::string_view);
  std::string hex() const;
  unsigned rgb() const;
  bool operator==(const Hsla&) const = default;
};
struct ColorSwatch {
  Hsla color;
  bool disabled = false, selected = false;
  gpui::Element present(Id, Rect, const ThemeTokens&) const;
};
struct ColorOptions {
  std::vector<Hsla> palette, featured;
  std::string label, placeholder = "Select color";
  ControlStyle style;
  std::optional<Icon> icon;
  Corner anchor = Corner::top_left;
  bool disabled = false;
  std::function<void(Hsla)> changed;
};
struct ColorFields {
  ColorOptions options;
  Input hex_editor;
  explicit ColorFields(gpui::TextSystem& system, float width) : hex_editor(system, width) {}
};
class ColorPicker : public ColorFields {
  std::optional<Hsla> committed, preview;
  bool showing = false, restore = false;
  std::array<double, 4> channels{};
  bool adjusting = false;
  size_t channel = 0;
  bool custom = false;
  Rect panel{};
  void sync();
  void accept(Hsla, bool close);

 public:
  explicit ColorPicker(gpui::TextSystem&);
  void custom_panel(bool enabled) {
    custom = enabled;
    adjusting = false;
  }
  bool custom_panel() const { return custom; }
  void set_value(std::optional<Hsla>);
  auto value() const { return committed; }
  auto displayed() const { return preview ? preview : committed; }
  bool preview_hex(std::string_view);
  bool commit_hex(std::string_view);
  void set_open(bool);
  bool expanded() const { return showing; }
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(gpui::Scene&,
             Id first,
             Rect trigger,
             Rect viewport,
             const ThemeTokens&,
             Id focus = 0,
             const Services* services = nullptr);
};
using ColorSelect = ColorPicker;
}  // namespace gpui_kit
