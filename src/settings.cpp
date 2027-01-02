#include "display_internal.h"
#include "key_codes.h"
#include <gpui_kit/settings.h>
#include <cctype>
#include <format>

namespace gpui_kit {
namespace {
using gpui::Kind;
using gpui::Role;
constexpr std::array<std::string_view, 5> names{"xs", "sm", "md", "lg", "custom"};
constexpr std::array<float, 4> heights{26, 30, 32, 40};
constexpr auto pressed_opacity = .55f;
Rect cell(Rect row, size_t index, size_t count, bool vertical, bool rtl) {
  if (vertical) {
    row.h /= float(count);
    row.y += float(index) * row.h;
  } else {
    row.w /= float(count);
    row.x += float(rtl ? count - index - 1 : index) * row.w;
  }
  return row;
}
void group_node(
    gpui::Scene& scene, Id id, Rect row, std::string label, const ThemeTokens& theme, Role role = Role::group) {
  auto group = detail::passive(id, row, theme);
  group.role = role;
  group.accessibleName = std::move(label);
  scene.add(std::move(group));
}
void identify(gpui::Element& node, Id parent, size_t index, size_t count) {
  node.parent = parent;
  node.aria_position_in_set(static_cast<int>(index + 1)).aria_size_of_set(static_cast<int>(count));
}
template <class Enabled>
std::optional<size_t> destination(const gpui::Event& e, size_t index, size_t count, bool rtl, Enabled enabled) {
  if (index >= count || !enabled(index))
    return {};
  if (is_activation(e))
    return index;
  if (!is_binding_key(e) || e.code < key_code::left || e.code > key_code::down)
    return {};
  const bool forward = e.code == key_code::down || e.code == (rtl ? key_code::left : key_code::right);
  for (size_t n = 1; n < count; ++n) {
    const auto next = (index + (forward ? n : count - n)) % count;
    if (enabled(next))
      return next;
  }
  return {};
}
unsigned fill(ButtonVariant variant, const ThemeTokens& t) {
  constexpr unsigned success = 0x147747, warning = 0xefbb45, info = 0x235fbc;
  switch (variant) {
    case ButtonVariant::primary:
      return t.accent;
    case ButtonVariant::secondary:
      return t.selection;
    case ButtonVariant::danger:
      return t.danger;
    case ButtonVariant::success:
      return success;
    case ButtonVariant::warning:
      return warning;
    case ButtonVariant::info:
      return info;
    default:
      return t.surface;
  }
}
}  // namespace
ControlSize::ControlSize(float value) : kind(Kind::custom), pixels(value) {
  if (!(value > 0 && std::isfinite(value)))
    throw std::invalid_argument("control size");
}
ControlSize ControlSize::parse(std::string_view name) {
  constexpr std::array<std::string_view, 4> long_names{"xsmall", "small", "medium", "large"};
  std::string key(name);
  for (auto& c : key)
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  for (size_t i = 0; i < long_names.size(); ++i)
    if (names.at(i) == key || long_names.at(i) == key)
      return ControlSize(static_cast<Kind>(i));
  return {};
}
std::string_view ControlSize::name() const {
  return names.at(static_cast<size_t>(kind));
}
float ControlSize::row_height() const {
  return kind == Kind::custom ? pixels : heights.at(static_cast<size_t>(kind));
}
ControlSize ControlSize::at_least(ControlSize other) const {
  if ((kind == Kind::custom) != (other.kind == Kind::custom))
    return kind == Kind::custom ? *this : other;
  return row_height() < other.row_height() ? other : *this;
}
ControlSize ControlSize::at_most(ControlSize other) const {
  if ((kind == Kind::custom) != (other.kind == Kind::custom))
    return kind == Kind::custom ? *this : other;
  return row_height() > other.row_height() ? other : *this;
}
ThemeRegistry::ThemeRegistry() {
  put("light", *Theme{ThemeMode::light}.snapshot());
  put("dark", *Theme{ThemeMode::dark}.snapshot());
}
void ThemeRegistry::put(std::string name, ThemeTokens tokens) {
  if (name.empty() || !std::isfinite(tokens.font_size) || tokens.font_size <= 0 || !std::isfinite(tokens.radius) ||
      tokens.radius < 0 || !std::isfinite(tokens.spacing) || tokens.spacing < 0)
    throw std::invalid_argument("theme");
  entries.insert_or_assign(std::move(name), tokens);
}
bool ThemeRegistry::apply(Theme& theme, std::string_view name) const {
  auto found = entries.find(name);
  if (found == entries.end())
    return false;
  auto next = found->second;
  next.reduced_motion = theme.snapshot()->reduced_motion;
  theme.set(next);
  return true;
}
void ControlStyle::apply(gpui::Element& node) const {
  if (!accessible_name.empty())
    node.accessibleName = accessible_name;
  else if (node.accessibleName.empty())
    node.accessibleName = tooltip;
  if (!automation_id.empty())
    node.automationId = automation_id;
  node.help = tooltip;
  node.tabStop = node.tabStop && tab_stop;
  node.tabIndex = tab_index;
  if (size)
    node.bounds.h = size->row_height();
}
bool StyledButton::handle(const gpui::Event& e, bool inside) {
  if (loading) {
    button.pressed = false;
    return false;
  }
  if (!button.handle(e, inside))
    return false;
  if (auto notify = clicked)
    notify();
  return true;
}
void StyledButton::paint(gpui::Scene& scene, Rect box, const ThemeTokens& t, Time elapsed, bool focused) const {
  auto model = button;
  model.disabled |= loading;
  auto node = model.present(box, t, focused);
  style.apply(node);
  const auto tint = background.value_or(fill(variant, t));
  node.align = gpui::TextAlign::center;
  node.radius = radius.value_or(t.radius);
  node.color = button.selected || open ? t.selection : tint;
  node.hoverColor = hover.value_or(t.selection);
  node.pressedColor = active.value_or(t.accent);
  const bool transparent =
      outline || variant == ButtonVariant::ghost || variant == ButtonVariant::link || variant == ButtonVariant::text;
  node.fillOpacity = transparent && !button.selected && !open ? 0 : 1;
  node.foreground = foreground.value_or(variant == ButtonVariant::link ? t.accent
                                        : node.fillOpacity == 0        ? t.foreground
                                                                       : detail::contrast(node.color));
  node.underline = variant == ButtonVariant::link;
  if (variant == ButtonVariant::link)
    node.role = Role::link;
  if (outline || border) {
    node.borderWidth = 1;
    node.borderColor = border.value_or(tint == t.surface ? t.border : tint);
  }
  if (gradient)
    node.gradient = *gradient;
  if (open)
    node.aria_expanded(true);
  if (model.disabled) {
    node.hitTest = true;
    node.tabStop = false;
    node.opacity = pressed_opacity;
    node.foreground = t.disabled;
    node.hoverColor.reset();
    node.pressedColor.reset();
  }
  if (icon || loading) {
    const auto side = std::min({node.bounds.w, node.bounds.h, t.font_size});
    Rect area{0, 0, side, side};
    if (loading)
      node.image = Spinner{}.present(button.id, area, t, elapsed).image;
    else
      node.image = icon->present(button.id, area, t).image;
    if (!node.text.empty()) {
      const auto x = node.bounds.x + t.spacing;
      area.x = x;
      area.y = node.bounds.y + (node.bounds.h - side) / 2;
      auto symbol = detail::passive(0, area, t);
      symbol.image = std::move(node.image);
      symbol.hitTest = false;
      scene.add(std::move(node));
      scene.add(std::move(symbol));
      return;
    }
  }
  scene.add(std::move(node));
}
bool Toggle::handle(const gpui::Event& e) {
  if (control.button.disabled || control.loading || !is_activation(e))
    return false;
  const auto next = !control.button.selected;
  control.button.selected = next;
  if (auto notify = changed)
    notify(next);
  return true;
}
void Toggle::paint(gpui::Scene& scene, Rect box, const ThemeTokens& t, Time elapsed) const {
  auto i = scene.nodes.size();
  control.paint(scene, box, t, elapsed);
  scene.nodes[i].checked = control.button.selected;
}
bool ButtonGroup::handle(const gpui::Event& e, Id id, bool rtl) {
  if (disabled)
    return false;
  auto it = std::ranges::find_if(buttons, [&](const auto& b) {
    return b.button.id == id;
  });
  auto next =
      destination(e, static_cast<size_t>(it - buttons.begin()), buttons.size(), rtl && !vertical, [&](size_t i) {
        return !buttons[i].button.disabled && !buttons[i].loading;
      });
  if (!next)
    return false;
  auto& target = buttons[*next];
  pending_focus = is_binding_key(e) ? target.button.id : 0;
  const bool selected = multiple ? !target.button.selected : true;
  if (!multiple)
    for (auto& b : buttons)
      b.button.selected = false;
  target.button.selected = selected;
  if (auto notify = changed) {
    std::vector<Id> result;
    for (const auto& b : buttons)
      if (b.button.selected)
        result.push_back(b.button.id);
    notify(std::move(result));
  } else if (auto click = target.clicked)
    click();
  return true;
}
void ButtonGroup::paint(
    gpui::Scene& scene, Id group, Rect row, const ThemeTokens& theme, std::string label, bool rtl) const {
  group_node(scene, group, row, std::move(label), theme);
  const auto focus = std::exchange(pending_focus, Id{});
  for (size_t i = 0; i < buttons.size(); ++i) {
    auto item = buttons[i];
    item.button.disabled |= disabled;
    item.outline |= outline;
    if (segmented)
      item.radius = 0;
    const auto index = scene.nodes.size();
    item.paint(scene, cell(row, i, buttons.size(), vertical, rtl), theme);
    auto& node = scene.nodes[index];
    if (focus == node.id && node.tabStop)
      scene.focus_on_commit(focus);

    identify(node, group, i, buttons.size());
  }
}
bool RadioGroup::handle(const gpui::Event& e, Id id, bool rtl) {
  focus_cursor = is_binding_key(e) && e.code >= key_code::left && e.code <= key_code::down;
  return !disabled && options.handle(e, id, rtl && !vertical);
}
void RadioGroup::paint(
    gpui::Scene& scene, Id group, Rect row, const ThemeTokens& t, std::string label, bool rtl) const {
  group_node(scene, group, row, std::move(label), t);
  const auto& items = options.items();
  const bool focus = std::exchange(focus_cursor, false);
  for (size_t i = 0; i < items.size(); ++i) {
    const auto& item = items[i];
    const bool checked = options.selected(item.id);
    auto node = Checkbox{checked ? Check::on : Check::off, disabled || item.disabled}.present(
        item.id, item.label, cell(row, i, items.size(), vertical, rtl), Role::radio);
    // GPUI maps any checked value to a native checkbox. Radios expose selection instead.
    node.checked.reset();
    node.selected = checked;
    node.text = (checked ? std::string("◉ ") : std::string("○ ")) + item.label;
    node.foreground = node.ariaDisabled ? t.disabled : t.foreground;
    node.color = t.surface;
    node.tabStop &= item.id == options.cursor();
    if (focus && node.tabStop)
      scene.focus_on_commit(item.id);
    identify(node, group, i, items.size());
    scene.add(std::move(node));
  }
}
bool DropdownButton::handle(const gpui::Event& e, Id target) {
  if (action.button.disabled || action.loading)
    return false;
  if (skip_enter && e.click && e.click->button == gpui::KeyboardButton::enter) {
    skip_enter = false;
    return true;
  }
  if (e.kind == Kind::key_down || e.kind == Kind::down)
    skip_enter = false;
  if (menu.expanded()) {
    const bool handled = menu.handle(e, target);
    if (handled && !menu.expanded() && !(is_binding_key(e) && e.code == key_code::escape)) {
      skip_enter = e.keyboard_click();
      auto value = menu.value();
      if (value)
        if (auto notify = selected)
          notify(*value);
    }
    if (handled)
      return true;
    if (e.kind == Kind::cancel || is_activation(e)) {
      menu.dismiss();
      return true;
    }
    return false;
  }
  if (target == action.button.id)
    return action.handle(e);
  return target == action.button.id + 1 && is_activation(e) && menu.open();
}
void DropdownButton::paint(gpui::Scene& scene, Rect row, Rect viewport, const ThemeTokens& t, Time elapsed) {
  const auto arrow = std::min(row.w, row.h);
  row.w -= arrow;
  action.paint(scene, row, t, elapsed);
  const auto index = scene.nodes.size();
  if (action.button.disabled || action.loading)
    menu.dismiss();
  menu.paint(scene, action.button.id + 1, {row.x, row.y, row.w + arrow, row.h}, viewport, t);
  auto& trigger = scene.nodes[index];
  trigger.bounds = {row.right(), row.y, arrow, row.h};
  trigger.text = "▾";
  trigger.accessibleName = menu_label;
  trigger.aria_expanded(menu.expanded());
  if (action.button.disabled || action.loading) {
    trigger.aria_disabled();
    trigger.hitTest = trigger.tabStop = false;
  }
}
bool Rating::handle(const gpui::Event& e, Id first, Id target) {
  auto star = target - first;
  if (disabled || e.kind == Kind::leave || e.kind == Kind::cancel || star >= maximum)
    return std::exchange(hovered, 0) != 0;
  if (e.kind == Kind::move) {
    hovered = star + 1;
    return true;
  }
  if (!is_activation(e))
    return false;
  value = star + 1;
  if (auto notify = changed)
    notify(value);
  return true;
}
void Rating::paint(
    gpui::Scene& scene, Id first, Rect row, const ThemeTokens& theme, bool rtl, const Services* services) const {
  for (size_t i = 0; i < maximum; ++i) {
    const auto filled = i < value;
    auto node = Button{first + i, i < (!disabled && hovered ? hovered : value) ? "★" : "☆", disabled, filled}.present(
        cell(row, i, maximum, false, rtl), theme);
    node.align = gpui::TextAlign::center;
    node.foreground = disabled ? theme.disabled : color.value_or(theme.accent);

    node.accessibleName = (services ? services->label("Star") : std::string("Star")) + " " + std::to_string(i + 1) +
                          " / " + std::to_string(maximum);
    scene.add(std::move(node));
  }
}
bool Stepper::handle(const gpui::Event& e, Id group, Id target, bool rtl) {
  if (disabled)
    return false;
  auto next = destination(e, static_cast<size_t>(target - group - 1), items.size(), rtl && !vertical, [&](size_t i) {
    return !items[i].disabled;
  });
  if (!next)
    return false;
  selected = *next;
  pending_focus = is_binding_key(e) ? group + selected + 1 : 0;
  if (auto notify = changed)
    notify(selected);
  return true;
}
void Stepper::paint(
    gpui::Scene& scene, Id group, Rect row, const ThemeTokens& theme, std::string label, bool rtl) const {
  group_node(scene, group, row, std::move(label), theme, Role::list);
  const auto focus = std::exchange(pending_focus, Id{});
  for (size_t i = 0; i < items.size(); ++i) {
    const auto& item = items[i];
    auto box = cell(row, i, items.size(), vertical, rtl);
    auto node = Button{group + i + 1, item.label, disabled || item.disabled, i == selected}.present(box, theme);
    if (focus == node.id && node.tabStop)
      scene.focus_on_commit(focus);
    node.role = Role::row;

    node.text = (i < selected ? std::string("✓") : std::to_string(i + 1)) + "  " + item.label;
    node.align = center ? gpui::TextAlign::center : gpui::TextAlign::leading;
    identify(node, group, i, items.size());
    if (item.icon)
      node.image = item.icon->present(node.id, box, theme).image;
    scene.add(std::move(node));
  }
}
}  // namespace gpui_kit
