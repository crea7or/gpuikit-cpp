#include "settings_internal.h"
#include "display_internal.h"
#include "key_codes.h"
#include <charconv>
#include <format>

namespace gpui_kit {
namespace {
using gpui::Kind;
std::string_view trimmed(std::string_view text) {
  constexpr std::string_view spaces = " \t\r\n";
  auto start = text.find_first_not_of(spaces);
  if (start == text.npos)
    return {};
  return text.substr(start, text.find_last_not_of(spaces) - start + 1);
}
std::optional<double> parse_number(std::string_view text) {
  text = trimmed(text);
  if (text.starts_with('+')) {
    text.remove_prefix(1);
    if (text.starts_with('-'))
      return {};
  }
  if (text.empty())
    return {};
  double value = 0;
  const auto end = text.data() + text.size();
  auto parsed = std::from_chars(text.data(), end, value);
  if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(value))
    return {};
  return value;
}
int precision(std::string_view s) {
  constexpr int max_digits = 324;
  const auto dot = s.find('.');
  const auto exp = s.find_first_of("eE");
  auto places = dot == s.npos ? 0 : static_cast<int>(std::min<size_t>(max_digits, std::min(exp, s.size()) - dot - 1));
  if (exp != s.npos) {
    auto power = parse_number(s.substr(exp + 1)).value_or(0);
    places -= static_cast<int>(std::clamp(power, -double(max_digits), double(max_digits)));
  }
  return std::clamp(places, 0, max_digits);
}
void validate(const NumberStep& step) {
  if (!(step.amount > 0 && std::isfinite(step.amount)) || (step.minimum && !std::isfinite(*step.minimum)) ||
      (step.maximum && !std::isfinite(*step.maximum)) ||
      (step.minimum && step.maximum && *step.minimum > *step.maximum))
    throw std::invalid_argument("number step or bounds");
}
Rect number_box(const NumberInput& control, Rect box) {
  const float side = std::min(box.h, box.w / 4);
  if (control.stepper) {
    if (!control.controls_right)
      box.x += side;
    box.w -= side * 2;
  }
  if (!control.prefix.empty()) {
    box.x += side;
    box.w -= side;
  }
  if (!control.suffix.empty())
    box.w -= side;
  return box;
}
}  // namespace
std::optional<std::string> NumberStep::next(std::string_view text, bool increment) const {
  validate(*this);
  const auto current = parse_number(text);
  if (!current && !increment && minimum)
    return {};
  const double start = current.value_or(0);
  const auto operation = custom;
  double result = operation ? operation(start, increment) : start + (increment ? amount : -amount);
  if (!std::isfinite(result))
    return {};
  auto digits = std::max(current ? precision(trimmed(text)) : 0, operation ? 0 : precision(std::format("{}", amount)));
  if (minimum && result < *minimum)
    result = *minimum;
  if (maximum && result > *maximum)
    result = *maximum;
  if (current && (increment ? result <= start : result >= start))
    return {};
  if (operation || (minimum && result == *minimum) || (maximum && result == *maximum))
    digits = std::max(digits, precision(std::format("{}", result)));
  auto formatted = std::format("{:.{}f}", result, digits);
  if (current && parse_number(formatted) == current)
    return {};
  return formatted;
}
NumberInput::NumberInput(gpui::TextSystem& system, float width) : editor(system, width) {}
bool NumberInput::handle(const gpui::Event& e, Id first, Id target, Rect box) {
  if (disabled)
    return false;
  if (style.size)
    box.h = style.size->row_height();
  const bool arrow = target == first && is_binding_key(e) && !editor.model().composition() &&
                     (e.code == key_code::up || e.code == key_code::down);
  const bool pressed = stepper && is_activation(e) && (target == first + 1 || target == first + 2);
  const auto old = editor.model().text();
  if (pressed || arrow) {
    auto next = step.next(old, arrow ? e.code == key_code::up : target == first + 2);
    if (!next)
      return false;
    detail::replace(editor, std::move(*next));
  } else if (target != first || !detail::field_event(editor, e, number_box(*this, box)))
    return false;
  if (old != editor.model().text())
    if (auto notify = changed)
      notify(editor.model().text());
  return true;
}
void NumberInput::paint(
    gpui::Scene& scene, Id first, Rect box, const ThemeTokens& t, bool focused, const Services* services) {
  validate(step);
  if (style.size)
    box.h = style.size->row_height();
  const auto side = std::min(box.h, box.w / 4);
  const auto area = number_box(*this, box);
  editor.focus(focused && !disabled);
  auto field = detail::field(first, area, editor, t, focused, disabled);
  field.role = gpui::Role::spinner;
  field.aria_placeholder(placeholder);
  field.accessibleName = services ? services->label("Number") : "Number";
  style.apply(field);
  auto current = parse_number(editor.model().text());
  if (current && step.minimum && step.maximum)
    field.range = gpui::AccessibleRange{
        std::clamp(*current, *step.minimum, *step.maximum), *step.minimum, *step.maximum, step.amount};
  if (stepper) {
    auto button = [&](bool plus) {
      const auto limit = plus ? step.maximum : step.minimum;
      const bool bound = limit && (current ? (plus ? *current >= *limit : *current <= *limit) : !plus);
      Rect rect{plus ? box.right() - side : controls_right ? box.right() - side * 2 : box.x, box.y, side, box.h};
      auto node = Button{first + (plus ? 2 : 1), plus ? "+" : "−", disabled || bound}.present(rect, t);
      node.accessibleName = plus ? "Increment" : "Decrement";
      if (services)
        node.accessibleName = services->label(node.accessibleName.str());
      node.focusable = node.tabStop = false;
      node.align = gpui::TextAlign::center;
      scene.add(std::move(node));
    };
    button(false);
    button(true);
  }
  if (!prefix.empty())
    scene.add(detail::passive(first + 3, {area.x - side, box.y, side, box.h}, t, prefix));
  if (!suffix.empty())
    scene.add(detail::passive(first + 4, {area.right(), box.y, side, box.h}, t, suffix));
  constexpr auto child_start = 5;
  editor.paint_editor(scene, std::move(field), first + child_start);
}
}  // namespace gpui_kit
