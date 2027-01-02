#pragma once
#include <gpui_kit/indicators.h>
#include <functional>
#include <gpui_kit/widgets.h>

namespace gpui_kit {
struct Icon {
  std::string name;
  std::optional<unsigned> color;
  float degrees = 0;
  std::string svg;
  gpui::Bitmap bitmap;
  static Icon from_svg(std::string);
  static Icon from_bitmap(gpui::Bitmap);
  static std::string_view lookup(std::string_view);
  gpui::Element present(Id, Rect, const ThemeTokens&, const Services* resolver = nullptr) const;
};
struct Spinner {
  static constexpr Time default_period{800};
  Time period = default_period;
  std::optional<unsigned> color;
  std::optional<Icon> image;
  std::function<float(float)> ease;
  float turn(Time, bool reduced) const;
  gpui::Element present(Id, Rect, const ThemeTokens&, Time) const;
};
struct ProgressCircle {
  std::optional<float> percent;
  std::string label;
  std::optional<unsigned> color;
  gpui::Element present(Id, Rect, const ThemeTokens&, Time elapsed = {}) const;
};
struct Skeleton {
  bool secondary = false;
  float opacity = 1;
  gpui::Element present(Id, Rect, const ThemeTokens&, Time) const;
};
struct ShimmerStyle {
  static constexpr Time default_duration{2000};
  static constexpr float default_spread = .3f;
  Time duration = default_duration;
  float spread = default_spread;
  bool absolute = false, reverse = false, once = false;
  std::optional<unsigned> highlight;
  bool animating(Time, bool reduced) const;
};
struct ShimmerText {
  std::string text;
  ShimmerStyle style;
  gpui::Element present(Id, Rect, const ThemeTokens&, Time) const;
};
struct Separator {
  bool vertical = false, dashed = false;
  std::string label;
  std::optional<unsigned> color;
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&) const;
};
struct Label {
  std::string text, secondary, highlight;
  bool prefix = false, masked = false, selectable = false;
  static std::vector<gpui::TextRange> matches(std::string_view text, std::string_view query, bool prefix = false);
  gpui::Element present(Id, Rect, const ThemeTokens&) const;
  std::shared_ptr<const Document> selection_document() const;
};
struct Kbd {
  std::string label;
  bool outline = false, appearance = true;
  static std::string format(std::string_view stroke);
  gpui::Element present(Id, Rect, const ThemeTokens&) const;
};
struct Badge {
  static constexpr size_t default_maximum = 99;
  size_t count = 0, maximum = default_maximum;
  bool dot = false;
  std::optional<Icon> image;
  std::optional<unsigned> color;
  std::optional<gpui::Element> present(Id, Rect, const ThemeTokens&) const;
};
enum class TagVariant { primary, secondary, danger, success, warning, info, custom };
struct Tag {
  std::string text;
  TagVariant variant = TagVariant::secondary;
  bool outline = false, rounded = true, pill = false;
  std::optional<unsigned> color, foreground, border;
  gpui::Element present(Id, Rect, const ThemeTokens&) const;
};
struct Avatar {
  std::string name;
  gpui::Bitmap image;
  std::optional<Icon> placeholder;
  std::string initials() const;
  gpui::Element present(Id, Rect, const ThemeTokens&) const;
};
struct AvatarGroup {
  std::vector<Avatar> avatars;
  size_t limit = 3;
  bool ellipsis = false;
  void paint(gpui::Scene&, Id first, Rect first_box, const ThemeTokens&, bool rtl = false) const;
};
struct Marker {
  enum class Variant { plain, separator, border };
  enum class Loading { none, spinner, shimmer };
  std::string text;
  Variant variant = Variant::plain;
  Loading loading = Loading::none;
  std::optional<Align> alignment;
  std::optional<Icon> image;
  ShimmerStyle shimmer;
  bool dashed = false;
  gpui::Role role = gpui::Role::label;
  Align resolved_alignment() const;
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&, Time elapsed = {}, bool rtl = false) const;
};
class PaginationBar {
  struct Target {
    Id id = 0;
    PageItem item;
  };
  std::vector<Target> targets;
  std::vector<size_t> pages;
  Select popup;
  Id trigger = 0, menu = 0, restore = 0;
  size_t current = 0;
  bool return_focus = false, skip_enter = false;

 public:
  bool expanded() const { return popup.expanded(); }
  void paint(gpui::Scene&,
             const Pagination&,
             Id first,
             Rect row,
             Rect viewport,
             const ThemeTokens&,
             bool rtl = false,
             const Services* labels = nullptr);
  bool handle(const gpui::Event&, Id target, const Pagination&);
};
}  // namespace gpui_kit
