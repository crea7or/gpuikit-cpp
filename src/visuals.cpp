#include "display_internal.h"
#include <gpui_kit/backend.h>
#include <array>
#include <format>
#include <numbers>
namespace gpui_kit {
namespace {
using namespace detail;
struct Asset {
  std::string_view name, source;
};
constexpr std::array<Asset, 1830> assets{{
#include "../third_party/lucide/icons.inc"
}};
constexpr float turn_degrees = 360.f;
constexpr auto pixel_bytes = 4;
constexpr unsigned svg_size = 512;
unsigned dimension(float length) {
  return length > 0 ? static_cast<unsigned>(std::min(std::ceil(length), float(svg_size))) : 0;
}
std::string hex_color(unsigned color) {
  return std::format("#{:06x}", color & white);
}
gpui::Bitmap ring(Rect box, unsigned color, float fraction, float rotation, std::optional<unsigned> track) {
  constexpr auto radius = 42;
  constexpr auto quarter = .25f;
  constexpr auto circumference = 2 * std::numbers::pi * radius;
  auto size = dimension(std::min(box.w, box.h));
  std::string svg = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100" fill="none" stroke-width="10">)";
  const std::string circle = R"(<circle cx="50" cy="50" r="42" stroke=")";
  if (track)
    svg += circle + hex_color(*track) + "\"/>";
  if (fraction > 0)
    svg += circle + hex_color(color) + "\" stroke-dasharray=\"" + std::to_string(circumference * fraction) + " " +
           std::to_string(circumference) + "\" transform=\"rotate(" +
           std::to_string((rotation - quarter) * turn_degrees) + " 50 50)\"/>";
  return icon(svg + "</svg>", size, size);
}
}  // namespace
gpui::Bitmap detail::transform_image(gpui::Bitmap image, float degrees, bool square) {
  if (!image)
    return {};
  const auto w = image->width, h = image->height;
  if (!std::isfinite(degrees))
    degrees = 0;
  if (degrees == 0 && (!square || w == h))
    return image;
  const auto width = square ? std::min(w, h) : w, height = square ? width : h;
  const auto rad = std::remainder(degrees, turn_degrees) * std::numbers::pi_v<float> * 2 / turn_degrees;
  const auto cosine = std::cos(rad), sine = std::sin(rad);
  std::vector<unsigned char> bytes(size_t(width) * height * pixel_bytes);
  for (unsigned y = 0; y < height; ++y)
    for (unsigned x = 0; x < width; ++x) {
      auto dx = float(x) + half - float(width) * half, dy = float(y) + half - float(height) * half;
      auto u = dx * cosine + dy * sine + float(w) * half, v = dy * cosine - dx * sine + float(h) * half;
      if (u >= 0 && u < float(w) && v >= 0 && v < float(h)) {
        const auto from = (static_cast<size_t>(v) * w + static_cast<size_t>(u)) * pixel_bytes;
        for (unsigned i = 0; i < pixel_bytes; ++i)
          bytes[(size_t(y) * width + x) * pixel_bytes + i] = image->bgra[from + i];
      }
    }
  return std::make_shared<gpui::Image>(width, height, std::move(bytes));
}
std::string_view Icon::lookup(std::string_view path) {
  if (path.starts_with("icons/"))
    path.remove_prefix(std::string_view("icons/").size());
  if (path.ends_with(".svg"))
    path.remove_suffix(std::string_view(".svg").size());
  auto found = std::ranges::lower_bound(assets, path, {}, &Asset::name);
  return found != std::end(assets) && found->name == path ? found->source : std::string_view{};
}
Icon Icon::from_svg(std::string data) {
  Icon value;
  value.svg = std::move(data);
  return value;
}
Icon Icon::from_bitmap(gpui::Bitmap data) {
  Icon value;
  value.bitmap = std::move(data);
  return value;
}
gpui::Element Icon::present(Id id, Rect box, const ThemeTokens& theme, const Services* resolver) const {
  auto node = passive(id, box, theme);
  node.role = gpui::Role::image;
  auto w = dimension(box.w), h = dimension(box.h);
  auto image = bitmap;
  if (!image && svg.empty() && resolver && resolver->icons)
    image = resolver->icons(name, w, h);
  if (!image) {
    std::string data = svg.empty() ? std::string(lookup(name)) : svg;
    constexpr std::string_view token = "currentColor";
    const auto replacement = hex_color(color.value_or(theme.foreground));
    for (size_t i = data.find(token); i != std::string::npos; i = data.find(token, i + replacement.size()))
      data.replace(i, token.size(), replacement);
    image = icon(data, w, h);
  }
  node.image = transform_image(std::move(image), degrees, false);
  return node;
}
float Spinner::turn(Time elapsed, bool reduced) const {
  if (reduced)
    return 0;
  float phase = cycle(elapsed, period);
  const float value = ease ? ease(phase) : half - half * std::cos(phase * 2 * std::numbers::pi_v<float>);
  return std::isfinite(value) ? value - std::floor(value) : 0;
}
gpui::Element Spinner::present(Id id, Rect box, const ThemeTokens& theme, Time elapsed) const {
  const auto rotation = turn(elapsed, theme.reduced_motion);
  auto node = passive(id, box, theme);
  if (image) {
    auto symbol = *image;
    symbol.degrees += rotation * turn_degrees;
    if (color)
      symbol.color = color;
    node = symbol.present(id, box, theme);
  } else {
    constexpr auto fraction = .75f;
    node.image = ring(box, color.value_or(theme.accent), fraction, rotation, {});
  }
  node.role = gpui::Role::progress;
  node.accessibleName = "Loading";
  return node;
}
gpui::Element ProgressCircle::present(Id id, Rect box, const ThemeTokens& theme, Time elapsed) const {
  constexpr Time period{1200};
  constexpr float segment = .25f;
  auto node = passive(id, box, theme);
  node.role = gpui::Role::progress;
  node.accessibleName = label;
  const auto value = percentage(percent.value_or(0));
  if (percent) {
    gpui::AccessibleRange range{value, 0, full};
    range.readOnly = true;
    node.range = range;
  }
  node.image = ring(box,
                    color.value_or(theme.accent),
                    percent ? value / full : segment,
                    percent || theme.reduced_motion ? 0 : cycle(elapsed, period),
                    theme.muted);
  return node;
}
gpui::Element Skeleton::present(Id id, Rect box, const ThemeTokens& theme, Time elapsed) const {
  constexpr Time period{2000};
  const auto pulse =
      theme.reduced_motion ? 0.f : half - half * std::cos(cycle(elapsed, period) * 2 * std::numbers::pi_v<float>);
  auto node = passive(id, box, theme);
  node.radius = theme.radius;
  node.color = theme.muted;
  node.fillOpacity = secondary ? half : 1;
  node.opacity = std::clamp(opacity, 0.f, 1.f) * (1 - half * pulse);
  return node;
}
bool ShimmerStyle::animating(Time elapsed, bool reduced) const {
  return !reduced && (!once || elapsed < std::max(duration, Time{1}));
}
gpui::Element ShimmerText::present(Id id, Rect box, const ThemeTokens& theme, Time elapsed) const {
  auto node = passive(id, box, theme, text);
  node.accessibleName = text;
  node.foreground = theme.disabled;
  if (!style.animating(elapsed, theme.reduced_motion) || !(box.w > 0 && style.spread > 0))
    return node;
  const auto spread = style.absolute ? style.spread / box.w : style.spread;
  const auto phase = cycle(elapsed, style.duration);
  const auto center = (style.reverse ? 1 - phase : phase) * (1 + 2 * spread) - spread;
  const auto count = std::ranges::count_if(text, [](char c) {
    return !gpui::is_utf8_continuation(c);
  });
  const auto light = style.highlight.value_or(contrast(theme.background));
  size_t index = 0;
  for (size_t i = 0; i < text.size();) {
    const auto end = next_byte(text, i);
    const float weight = 1 - std::abs((float(index++) + half) / float(count) - center) / spread;
    if (weight > 0) {
      gpui::TextRun run{i, end, theme.font_size};
      unsigned rgb = 0;
      for (auto shift : {0U, green, red})
        rgb |= static_cast<unsigned>(
                   std::lerp(float((theme.disabled >> shift) & byte_mask), float((light >> shift) & byte_mask), weight))
               << shift;
      run.color = rgb;
      node.runs.push_back(std::move(run));
    }
    i = end;
  }
  return node;
}
}  // namespace gpui_kit
