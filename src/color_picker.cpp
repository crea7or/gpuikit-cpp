#include "settings_internal.h"
#include "display_internal.h"
#include "key_codes.h"
#include <cctype>
#include <format>

namespace gpui_kit {
namespace {
using namespace detail;
using gpui::Kind;
constexpr unsigned nibble = 4, duplicate = 17, opaque = 255;
constexpr auto rgb_digits = 6U, rgba_digits = 8U;
constexpr auto sectors = 6.;
constexpr float width = 288, row = 32, padding = 8;
constexpr size_t columns = 8, tab_palette = 2, tab_custom = 3, hex_id = 4, apply_id = 5, slider_base = 6, stride = 3,
                 swatches = slider_base + stride * 4;
constexpr std::array<std::string_view, 4> channel_names{"Hue", "Saturation", "Lightness", "Alpha"};
double unit(double v) {
  return std::isfinite(v) ? std::clamp(v, 0., 1.) : 0.;
}
unsigned quantize(double v) {
  return static_cast<unsigned>(std::round(unit(v) * opaque));
}
Hsla normalized(Hsla color) {
  return {unit(color.hue), unit(color.saturation), unit(color.lightness), unit(color.alpha)};
}
Hsla from_rgb(unsigned color, double alpha) {
  const auto component = [&](unsigned shift) {
    return double((color >> shift) & byte_mask) / opaque;
  };
  const auto r = component(red), g = component(green), b = component(0);
  const auto lo = std::min({r, g, b}), hi = std::max({r, g, b}), diff = hi - lo, l = (hi + lo) / 2;
  if (diff == 0)
    return {0, 0, l, alpha};
  constexpr double blue_sector = 4;
  auto h = hi == r ? (g - b) / diff : hi == g ? (b - r) / diff + 2 : (r - g) / diff + blue_sector;
  if (h < 0)
    h += sectors;
  return {h / sectors, diff / (1 - std::abs(2 * l - 1)), l, alpha};
}
Rect line(Rect panel, size_t index) {
  return {panel.x + padding, panel.y + padding + row * float(index), panel.w - 2 * padding, row};
}
Rect track(Rect panel, size_t channel) {
  auto r = line(panel, channel + 1);
  constexpr auto caption = 96.f;
  r.x += caption;
  r.w -= caption + padding;
  return r;
}
constexpr auto field_row = 5;
}  // namespace
std::optional<Hsla> Hsla::parse(std::string_view text) {
  if (text.starts_with('#'))
    text.remove_prefix(1);
  const bool short_hex = text.size() == 3 || text.size() == 4;
  const bool alpha = text.size() == 4 || text.size() == rgba_digits;
  if (!short_hex && text.size() != rgb_digits && text.size() != rgba_digits)
    return {};
  unsigned value = 0;
  for (char ch : text) {
    constexpr std::string_view digits = "0123456789abcdef";
    const auto index = digits.find(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    if (index == std::string_view::npos)
      return {};
    const auto digit = static_cast<unsigned>(index);
    value = short_hex ? (value << green) | (digit * duplicate) : (value << nibble) | digit;
  }
  if (!alpha)
    return from_rgb(value, 1);
  return from_rgb(value >> green, double(value & byte_mask) / opaque);
}
unsigned Hsla::rgb() const {
  const auto l = unit(lightness), a = unit(saturation) * std::min(l, 1 - l);
  constexpr auto circle = 12., peak = 3., trough = 9., g = 8., b = 4.;
  const auto component = [&](double offset) {
    const auto k = std::fmod(offset + circle * unit(hue), circle);
    return quantize(l - a * std::clamp(std::min(k - peak, trough - k), -1., 1.));
  };
  return (component(0) << red) | (component(g) << green) | component(b);
}
std::string Hsla::hex() const {
  const auto a = quantize(alpha);
  return a == opaque ? std::format("#{:06X}", rgb()) : std::format("#{:06X}{:02X}", rgb(), a);
}
gpui::Element ColorSwatch::present(Id id, Rect box, const ThemeTokens& theme) const {
  auto node = Button{id, "", disabled, selected}.present(box, theme);
  node.accessibleName = color.hex();
  node.color = color.rgb();
  node.fillOpacity = static_cast<float>(unit(color.alpha));
  node.borderWidth = selected ? 2 : 1;
  node.borderColor = selected ? theme.foreground : theme.border;
  node.hoverColor.reset();
  return node;
}
ColorPicker::ColorPicker(gpui::TextSystem& system) : ColorFields(system, width) {
  constexpr std::array defaults{0x000000U,
                                0x475569U,
                                0x94a3b8U,
                                0xffffffU,
                                0xef4444U,
                                0xf97316U,
                                0xeab308U,
                                0x16a34aU,
                                0x047857U,
                                0x0891b2U,
                                0x2563ebU,
                                0x4f46e5U,
                                0x9333eaU,
                                0xdb2777U,
                                0xa16207U,
                                0x78350fU};
  for (auto rgb : defaults)
    options.palette.push_back(from_rgb(rgb, 1));
  sync();
}
void ColorPicker::sync() {
  const auto value = committed.value_or(Hsla{});
  channels = {value.hue, value.saturation, value.lightness, value.alpha};
  preview.reset();
  replace(hex_editor, committed ? value.hex() : std::string{});
  hex_editor.clear_history();
}
void ColorPicker::set_value(std::optional<Hsla> color) {
  committed = color;
  if (color)
    committed = normalized(*color);
  sync();
}
void ColorPicker::set_open(bool open) {
  if (open && options.disabled)
    return;
  if (showing == open)
    return;
  restore = !open;
  showing = open;
  adjusting = false;
  sync();
}
bool ColorPicker::preview_hex(std::string_view text) {
  auto color = Hsla::parse(text);
  if (!color || options.disabled)
    return false;
  preview = color;
  return true;
}
void ColorPicker::accept(Hsla color, bool close) {
  set_value(color);
  if (close)
    set_open(false);
  if (auto notify = options.changed)
    notify(color);
}
bool ColorPicker::commit_hex(std::string_view text) {
  if (!preview_hex(text))
    return false;
  accept(*preview, true);
  return true;
}
bool ColorPicker::handle(const gpui::Event& e, Id first, Id target) {
  if (options.disabled)
    return false;
  const auto index = target - first;
  if (showing && is_binding_key(e) && e.code == key_code::escape) {
    set_open(false);
    return true;
  }
  if (!adjusting && index == 0 && is_activation(e)) {
    set_open(!showing);
    return true;
  }
  if (!showing)
    return false;
  const auto count = options.featured.size() + options.palette.size();
  if (e.kind == Kind::cancel || (e.kind == Kind::down && index >= swatches + count)) {
    set_open(false);
    return true;
  }
  if (!adjusting && is_activation(e) && (index == tab_custom || index == tab_palette)) {
    custom_panel(index == tab_custom);
    return true;
  }
  if (!custom && index >= swatches && index - swatches < count) {
    auto i = index - swatches;
    const auto color = i < options.featured.size() ? options.featured[i] : options.palette[i - options.featured.size()];
    if (e.kind == Kind::move) {
      preview = color;
      return true;
    }
    if (e.kind == Kind::leave) {
      preview.reset();
      return true;
    }
    if (is_activation(e)) {
      accept(color, true);
      return true;
    }
  }
  if (!custom)
    return false;
  if (!adjusting && index == hex_id) {
    if (is_binding_key(e) && e.code == key_code::enter && !hex_editor.model().composition())
      return commit_hex(hex_editor.model().text());
    if (!field_event(hex_editor, e, line(panel, field_row)))
      return false;
    preview_hex(hex_editor.model().text());
    return true;
  }
  if (!adjusting && index == apply_id && is_activation(e))
    return commit_hex(hex_editor.model().text());
  if (!adjusting) {
    if (index < slider_base || index >= swatches)
      return false;
    channel = static_cast<size_t>((index - slider_base) / stride);
  }
  constexpr double step = .01;
  SliderState slider{Slider(0, 1, step), channels.at(channel), {}};
  slider.captured = adjusting;
  const auto moved = slider.handle(e, track(panel, channel));
  adjusting = slider.captured;
  if (moved) {
    channels.at(channel) = slider.first;
    accept({channels[0], channels[1], channels[2], channels[3]}, false);
  }
  return moved || adjusting || e.kind == Kind::up;
}
void ColorPicker::paint(gpui::Scene& scene,
                        Id first,
                        Rect trigger,
                        Rect viewport,
                        const ThemeTokens& theme,
                        Id focus,
                        const Services* services) {
  if (options.disabled)
    set_open(false);
  auto translate = [&](std::string_view label) {
    return services ? services->label(label) : std::string(label);
  };
  auto value = displayed();
  auto name = options.label.empty() ? (value ? value->hex() : options.placeholder) : options.label;
  auto head = Button{first, name, options.disabled}.present(trigger, theme, focus == first);
  options.style.apply(head);
  head.aria_expanded(showing);
  if (value) {
    head.color = value->rgb();
    head.foreground = contrast(head.color);
  }
  if (options.icon)
    head.image = options.icon->present(first, trigger, theme, services).image;
  scene.add(std::move(head));
  if (restore) {
    if (!options.disabled)
      scene.focus_on_commit(first);
    restore = false;
  }
  if (!showing)
    return;
  const auto count = options.featured.size() + options.palette.size();
  const auto rows = custom ? field_row + 2 : 1 + (count + columns - 1) / columns;
  const bool right = options.anchor == Corner::top_right || options.anchor == Corner::bottom_right;
  const bool above = options.anchor == Corner::bottom_left || options.anchor == Corner::bottom_right;
  panel = corner_position(right ? trigger.right() : trigger.x,
                          above ? trigger.y : trigger.bottom(),
                          width,
                          row * float(rows) + 2 * padding,
                          viewport,
                          options.anchor);
  gpui::Scene content;
  auto container = gpui::Element{first + 1, panel, "", gpui::Role::group, theme.surface};
  container.tabStop = false;
  container.accessibleName = translate("Color picker");
  content.add(std::move(container));
  auto tabs = line(panel, 0);
  tabs.w /= 2;
  content.add(Button{first + tab_palette, translate("Palette"), false, !custom}.present(tabs, theme));
  tabs.x += tabs.w;
  content.add(Button{first + tab_custom, translate("Custom"), false, custom}.present(tabs, theme));
  if (custom) {
    for (size_t i = 0; i < channels.size(); ++i) {
      auto label = translate(channel_names.at(i));
      auto bar = track(panel, i);
      auto box = line(panel, i + 1);
      box.w = bar.x - box.x;
      content.add(passive(0, box, theme, label));
      SliderState slider{Slider(0, 1), channels.at(i), {}};
      slider.paint(content, first + slider_base + i * stride, bar, theme, label);
    }
    const auto area = line(panel, field_row);
    hex_editor.focus(focus == first + hex_id);
    auto field_node = field(first + hex_id, area, hex_editor, theme, focus == first + hex_id, false);
    field_node.accessibleName = translate("Hex color");
    hex_editor.paint_editor(content, std::move(field_node), first + swatches + count);
    content.add(Button{first + apply_id, translate("Apply"), !Hsla::parse(hex_editor.model().text())}.present(
        line(panel, field_row + 1), theme));
  } else {
    for (size_t i = 0; i < count; ++i) {
      const auto color =
          i < options.featured.size() ? options.featured[i] : options.palette[i - options.featured.size()];
      auto cell = line(panel, 1 + i / columns);
      cell.w /= columns;
      cell.x += cell.w * float(i % columns);
      cell.w -= 2;
      cell.h -= 2;
      content.add(ColorSwatch{color, false, committed == color}.present(first + swatches + i, cell, theme));
    }
  }
  for (auto& node : content.nodes) {
    if (!node.parent && node.id != first + 1)
      node.parent = first + 1;
    node.clip = node.clip ? node.clip->intersect(panel) : panel;
    scene.defer(std::move(node), 2);
  }
}
}  // namespace gpui_kit
