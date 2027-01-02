#include "display_internal.h"
#include <array>
#include <cctype>
#ifdef GPUI_HAS_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace gpui_kit {
namespace {
using namespace detail;
std::string mapped(std::string_view letter, bool upper) {
  if (letter.size() == 1) {
    auto ch = static_cast<unsigned char>(letter.front());
    return std::string(1, static_cast<char>(upper ? std::toupper(ch) : std::tolower(ch)));
  }
  if (!upper && letter == "İ")
    return "i\u0307";
  if (!upper && letter == "ẞ")
    return "ß";
  if (upper && letter == "ß")
    return "SS";
#ifdef GPUI_HAS_WINDOWS
  constexpr int units = 8, bytes = 32;
  std::array<wchar_t, units> source{}, dest{};
  std::array<char, bytes> utf8{};
  const auto count = MultiByteToWideChar(
      CP_UTF8, MB_ERR_INVALID_CHARS, letter.data(), static_cast<int>(letter.size()), source.data(), units);
  if (count) {
    const int length = LCMapStringEx(LOCALE_NAME_INVARIANT,
                                     upper ? LCMAP_UPPERCASE : LCMAP_LOWERCASE,
                                     source.data(),
                                     count,
                                     dest.data(),
                                     units,
                                     nullptr,
                                     nullptr,
                                     0);
    const int n = WideCharToMultiByte(CP_UTF8, 0, dest.data(), length, utf8.data(), bytes, nullptr, nullptr);
    if (n > 0)
      return {utf8.data(), static_cast<size_t>(n)};
  }
#endif
  return std::string(letter);
}
std::string lower(std::string_view text, std::vector<gpui::TextRange>* offsets = nullptr) {
  std::string result;
  for (size_t i = 0; i < text.size();) {
    const auto end = next_byte(text, i);
    const auto letter = text.substr(i, end - i);
    const bool final_sigma = letter == "Σ" && i && !std::isspace(static_cast<unsigned char>(text[i - 1])) &&
                             (end == text.size() || std::isspace(static_cast<unsigned char>(text[end])));
    result += final_sigma ? "ς" : mapped(letter, false);
    if (offsets)
      offsets->resize(result.size(), {i, end});
    i = end;
  }
  return result;
}
std::string full_text(const Label& label) {
  return label.secondary.empty() ? label.text : label.text + " " + label.secondary;
}
std::string title_case(std::string_view s) {
  if (s.empty())
    return {};
  auto end = next_byte(s, 0);
  return mapped(s.substr(0, end), true) + std::string(s.substr(end));
}
}  // namespace
std::vector<gpui::TextRange> Label::matches(std::string_view text, std::string_view query, bool prefix) {
  std::vector<gpui::TextRange> result;
  if (query.empty())
    return result;
  std::vector<gpui::TextRange> offsets;
  auto value = lower(text, &offsets), needle = lower(query);
  for (size_t i = value.find(needle); i != std::string::npos; i = value.find(needle, next_byte(value, i))) {
    if (prefix && i)
      break;
    result.push_back({offsets[i].first, offsets[i + needle.size() - 1].last});
    if (prefix)
      break;
  }
  return result;
}
gpui::Element Label::present(Id id, Rect box, const ThemeTokens& theme) const {
  auto node = passive(id, box, theme);
  node.align = gpui::TextAlign::leading;
  if (masked) {
    auto mask = [&](std::string_view s) {
      for (char c : s)
        if (!gpui::is_utf8_continuation(c))
          node.text += "•";
    };
    mask(text);
    if (!secondary.empty()) {
      node.text += "•";
      mask(secondary);
    }
    return node;
  }
  node.text = full_text(*this);
  node.accessibleName = node.text;
  node.hitTest = selectable && !node.text.empty();
  size_t cursor = 0;
  const auto secondary_run = [&](size_t end) {
    if (secondary.empty())
      return;
    const auto first = std::max(text.size(), cursor);
    if (first < end) {
      gpui::TextRun run{first, end, theme.font_size};
      run.color = theme.disabled;
      node.runs.push_back(std::move(run));
    }
  };
  for (auto range : matches(node.text, highlight, prefix)) {
    secondary_run(range.first);
    if (range.first < cursor)
      node.runs.back().last = range.last;
    else {
      gpui::TextRun run{range.first, range.last, theme.font_size};
      run.bold = true;
      run.color = theme.accent;
      node.runs.push_back(std::move(run));
    }
    cursor = range.last;
  }
  secondary_run(node.text.size());
  return node;
}
std::shared_ptr<const Document> Label::selection_document() const {
  if (!selectable || masked || (text.empty() && secondary.empty()))
    return {};
  auto doc = std::make_shared<Document>();
  doc->source = doc->display = full_text(*this);
  doc->source_bytes.append(doc->display.size(), 0, true);
  doc->source_ends.append(doc->display.size(), 1, true);
  return doc;
}
std::string Kbd::format(std::string_view stroke) {
  constexpr std::array<std::string_view, 5> names{"fn", "ctrl", "alt", "shift", "cmd"};
  constexpr std::array<std::string_view, 5> display{"Fn", "Ctrl", "Alt", "Shift", "Win"};
  std::array<bool, names.size()> active{};
  while (true) {
    auto dash = stroke.find('-');
    if (dash == std::string_view::npos || !dash)
      break;
    auto found = std::ranges::find(names, stroke.substr(0, dash));
    if (found == names.end())
      break;
    active.at(static_cast<size_t>(found - names.begin())) = true;
    stroke.remove_prefix(dash + 1);
  }
  std::string result;
  for (size_t i = 0; i < names.size(); ++i)
    if (active.at(i)) {
      result += display.at(i);
      result += '+';
    }
  if (stroke == "cmd")
    return result + "Win";
  if (stroke == "escape")
    return result + "Esc";
  if (stroke == "pageup")
    return result + "Page Up";
  if (stroke == "pagedown")
    return result + "Page Down";
  return result + title_case(stroke);
}
gpui::Element Kbd::present(Id id, Rect box, const ThemeTokens& theme) const {
  auto node = passive(id, box, theme, label);
  node.accessibleName = label;
  node.radius = theme.radius;
  if (appearance) {
    node.borderWidth = 1;
    node.borderColor = theme.border;
    node.fillOpacity = outline ? 0 : 1;
  }
  return node;
}
std::optional<gpui::Element> Badge::present(Id id, Rect box, const ThemeTokens& theme) const {
  if (!dot && !image && !count)
    return {};
  auto node = passive(id, box, theme);
  const auto fill = color.value_or(theme.danger);
  if (image) {
    auto symbol = *image;
    symbol.color = contrast(fill);
    node = symbol.present(id, box, theme);
  } else if (!dot) {
    node.text = std::to_string(std::min(count, maximum));
    if (count > maximum)
      node.text += '+';
    node.accessibleName = std::to_string(count);
  }
  node.radius = box.h * half;
  node.fillOpacity = 1;
  node.color = fill;
  node.foreground = contrast(fill);
  return node;
}
gpui::Element Tag::present(Id id, Rect box, const ThemeTokens& theme) const {
  constexpr unsigned success = 0x16834a, warning = 0xf7bc38, info = 0x2377c5;
  const auto base = [&] {
    switch (variant) {
      case TagVariant::primary:
        return theme.accent;
      case TagVariant::danger:
        return theme.danger;
      case TagVariant::success:
        return success;
      case TagVariant::warning:
        return warning;
      case TagVariant::info:
        return info;
      default:
        return theme.selection;
    }
  }();
  auto node = passive(id, box, theme, text);
  node.accessibleName = text;
  node.color = color.value_or(base);
  node.fillOpacity = outline ? 0 : 1;
  node.foreground = foreground.value_or(outline ? theme.foreground : contrast(node.color));
  node.borderColor = border.value_or(node.color);
  node.borderWidth = outline || border ? 1 : 0;
  node.radius = pill ? box.h * half : rounded ? theme.radius : 0;
  return node;
}
std::string Avatar::initials() const {
  std::string result;
  size_t first = name.find_first_not_of(' ');
  if (first == std::string::npos)
    return {};
  const auto end = next_byte(name, first);
  result = mapped(std::string_view(name).substr(first, end - first), true);
  const auto space = name.find(' ', end);
  auto second = space == std::string::npos ? space : name.find_first_not_of(' ', space);
  if (second == std::string::npos && end < name.size() && name[end] != ' ')
    second = end;
  if (second != std::string::npos)
    result += mapped(std::string_view(name).substr(second, next_byte(name, second) - second), true);
  return result;
}
gpui::Element Avatar::present(Id id, Rect box, const ThemeTokens& theme) const {
  auto node = passive(id, box, theme);
  node.role = gpui::Role::image;
  node.image = transform_image(image, 0, true);
  if (!node.image) {
    node.text = initials();
    if (node.text.empty()) {
      Icon fallback;
      fallback.name = "user";
      node = placeholder.value_or(fallback).present(id, box, theme);
    } else {
      constexpr unsigned mix = 16777619, seed = 2166136261U;
      unsigned hash = seed;
      for (char c : node.text)
        hash = (hash ^ static_cast<unsigned char>(c)) * mix;
      // Use a stable set of tints so similarly spelled initials stay legible.
      constexpr std::array palette{0xb6e7dfU, 0xc8d7fcU, 0xffd8aeU, 0xe3cbfaU, 0xffc8ccU, 0xcbe7aeU, 0xb7e1f3U};
      node.color = palette.at(hash % palette.size());
      node.foreground = contrast(node.color);
      node.fontSize = std::min(box.w, box.h) * half;
      node.borderWidth = 1;
      node.borderColor = theme.border;
    }
  }
  node.accessibleName = name;
  node.fillOpacity = 1;
  node.radius = std::min(box.w, box.h) * half;
  return node;
}
void AvatarGroup::paint(gpui::Scene& scene, Id first, Rect box, const ThemeTokens& theme, bool rtl) const {
  const size_t count = std::min(avatars.size(), limit);
  const auto place = [&](size_t i) {
    constexpr auto step = .7f;
    auto target = box;
    target.x += (rtl ? -1.f : 1.f) * box.w * step * float(i);
    return target;
  };
  if (ellipsis && avatars.size() > limit) {
    Avatar extra;
    extra.name = "⋯";
    auto node = extra.present(first + count, place(count), theme);
    node.color = theme.selection;
    node.foreground = theme.foreground;
    node.accessibleName = std::to_string(avatars.size() - count) + " more";
    scene.add(std::move(node));
  }
  for (size_t i = count; i > 0; --i)
    scene.add(avatars[i - 1].present(first + i - 1, place(i - 1), theme));
}
}  // namespace gpui_kit
