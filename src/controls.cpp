#include "key_codes.h"
#include "motion.h"
#include <gpui_kit/backend.h>
#include <gpui_kit/controls.h>

#include <cmath>
#include <ranges>
namespace gpui_kit {
namespace {
constexpr auto collapse_ms = 200;
constexpr auto toast_height = 40;
constexpr auto toast_slide = 12;
constexpr auto toast_exit_ms = 200;
constexpr auto toast_enter_ms = 400;
constexpr auto toast_width = 320.f;
constexpr auto toast_bottom = 56;
constexpr auto digit_layer = 6;
constexpr auto focus_width = 2.f;
constexpr auto otp_layer = 5;
constexpr auto wide_zero = 0x90;
constexpr auto wide_nine = 0x99;
size_t cell_count(std::string_view text) {
  return text.size() - static_cast<size_t>(std::ranges::count_if(text, gpui::is_utf8_continuation));
}
size_t previous_cell(std::string_view text, size_t byte) {
  if (byte)
    --byte;
  while (byte && gpui::is_utf8_continuation(text[byte]))
    --byte;
  return byte;
}
size_t next_cell(std::string_view text, size_t byte) {
  if (byte < text.size())
    ++byte;
  while (byte < text.size() && gpui::is_utf8_continuation(text[byte]))
    ++byte;
  return byte;
}
constexpr auto slider_intervals = 100;
constexpr auto disabled_opacity = .5f;
constexpr auto center_fraction = .5f;
float constrained_extent(float size, float available) {
  return std::clamp(size, 0.f, std::max(0.f, available));
}
float constrained_origin(float origin, float boundary, float available, float size) {
  return boundary + constrained_extent(origin - boundary, available - size);
}
}  // namespace

#ifndef GPUI_HAS_WINDOWS
bool system_reduced_motion() {
  return false;
}
#endif
Rect corner_position(float x, float y, float width, float height, Rect boundary, Corner corner) {
  if (corner == Corner::top_right || corner == Corner::bottom_right)
    x -= width;
  if (corner == Corner::bottom_right || corner == Corner::bottom_left)
    y -= height;
  width = constrained_extent(width, boundary.w);
  height = constrained_extent(height, boundary.h);
  return {constrained_origin(x, boundary.x, boundary.w, width),
          constrained_origin(y, boundary.y, boundary.h, height),
          width,
          height};
}
Services& init(gpui::App& app) {
  if (!app.has_global<Services>()) {
    Services service{Theme{}, icon, {}};
    auto tokens = *service.theme.snapshot();
    tokens.reduced_motion = system_reduced_motion();
    service.theme.set(tokens);
    app.set_global(std::move(service));
  }
  return app.global<Services>();
}
void Theme::set(ThemeMode mode) {
  constexpr ThemeTokens dark{0x101820, 0x203040, 0xf4f8ff, 0x51d9ba, 0x94a9bf, 0xff7880, 0x225e65};
  constexpr ThemeTokens light{0xf0f4f8, 0xffffff, 0x172434, 0x036b60, 0x506273, 0xc02634, 0xbcefe7};
  auto tokens = mode == ThemeMode::dark ? dark : light;
  // A mode only chooses colors. Keep the user's motion preference and metrics.
  if (current) {
    tokens.radius = current->radius;
    tokens.spacing = current->spacing;
    tokens.font_size = current->font_size;
    tokens.reduced_motion = current->reduced_motion;
    tokens.shadow = current->shadow;
  }
  set(tokens);
}
ResolvedPosition position(Rect a, Rect v, float w, float h, Placement side, Align align, bool rtl, float gap) {
  w = constrained_extent(w, v.w);
  h = constrained_extent(h, v.h);
  bool vertical = side == Placement::top || side == Placement::bottom;
  bool before = side == Placement::top || side == Placement::left;
  float start = vertical ? a.y - v.y : a.x - v.x;
  float end = (vertical ? v.h - a.h : v.w - a.w) - start;
  start = std::max(start, 0.f);
  end = std::max(end, 0.f);
  // Base resolves a physical side before applying the visual offset.
  if ((before ? start : end) < (vertical ? h : w)) {
    if (start != end)
      before = start > end;
    else if (vertical)
      before = false;
  }
  float f = align == Align::center ? center_fraction : align == Align::start ? 0.f : 1.f;
  if (rtl && vertical)
    f = 1 - f;
  auto x = a.x + (vertical ? (a.w - w) * f : before ? -w - gap : a.w + gap);
  auto y = a.y + (!vertical ? (a.h - h) * f : before ? -h - gap : a.h + gap);
  side = vertical ? (before ? Placement::top : Placement::bottom) : (before ? Placement::left : Placement::right);
  return {side, {constrained_origin(x, v.x, v.w, w), constrained_origin(y, v.y, v.h, h), w, h}};
}
bool Root::focus(Id key, bool via) {
  for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
    if (std::ranges::find(it->controls, key) != it->controls.end())
      break;
    if (it->trap && it->kind != Layer::popover)
      return false;
  }
  focused = key;
  keyboard = via;
  return true;
}
bool Root::open(Overlay layer) {
  if (!layer.key || layer.controls.empty() || std::ranges::find(stack, layer.key, &Overlay::key) != stack.end())
    return false;
  layer.restore = focused;
  layer.restore_keyboard = keyboard;
  stack.push_back(std::move(layer));
  return focus(stack.back().controls.front(), true);
}
bool Root::dismiss(Id key) {
  if (!key || key != top())
    return false;
  focused = stack.back().restore;
  keyboard = stack.back().restore_keyboard;
  stack.pop_back();
  return true;
}
bool Root::remove(Id key) {
  if (key == top())
    return dismiss(key);
  auto it = std::ranges::find(stack, key, &Overlay::key);
  if (it == stack.end())
    return false;
  auto& next = *std::next(it);
  next.restore = it->restore;
  next.restore_keyboard = it->restore_keyboard;
  stack.erase(it);
  return true;
}
void Root::deactivate() {
  while (escape()) {}
  focused = 0;
  keyboard = false;
}
void Root::tab(bool reverse) {
  if (stack.empty())
    return;
  auto& ids = stack.back().controls;
  auto i = static_cast<size_t>(std::ranges::find(ids, focused) - ids.begin());
  // Enter at the nearest end when focus is outside this layer.
  if (i == ids.size())
    i = reverse ? i - 1 : 0;
  else
    i = (i + (reverse ? ids.size() - 1 : 1)) % ids.size();
  focus(ids[i], true);
}
bool Button::handle(const gpui::Event& e, bool inside) {
  using gpui::Kind;
  if (disabled || e.kind == Kind::cancel) {
    pressed = false;
    return false;
  }
  if (e.kind == Kind::down)
    pressed = inside;
  if (e.kind == Kind::up)
    return std::exchange(pressed, false) && inside && is_activation(e);
  return is_activation(e);
}
gpui::Element Button::present(Rect box, const ThemeTokens& t, bool focus_visible) const {
  gpui::Element e{id, box, label, gpui::Role::button, pressed ? t.accent : selected ? t.selection : t.surface};
  e.radius = t.radius;
  e.foreground = disabled ? t.disabled : t.foreground;
  e.hoverColor = t.selection;
  e.pressedColor = t.accent;
  e.selected = selected;
  e.fontSize = t.font_size;
  e.opacity = disabled ? disabled_opacity : 1.f;
  e.aria_disabled(disabled);
  e.tabStop = e.hitTest = !disabled;
  e.accessibleName = label;
  e.automationId = "button-" + std::to_string(id);
  if (focus_visible) {
    e.borderColor = t.accent;
    e.borderWidth = 2;
  }
  return e;
}
bool Checkbox::handle(const gpui::Event& event) {
  // GPUI follows a Space or Enter press with an activation. React only to the
  // latter, or a single press would toggle twice.
  if (disabled || !is_activation(event))
    return false;
  activate();
  return true;
}
gpui::Element Checkbox::present(Id id, std::string label, Rect box, gpui::Role role) const {
  gpui::Element e{id, box, label, role};
  e.automationId = "choice-" + std::to_string(id);
  e.accessibleName = label;
  if (role == gpui::Role::checkBox) {
    using namespace std::string_literals;
    e.text = (state == Check::on ? "☑ "s : state == Check::mixed ? "▣ "s : "☐ "s) + label;
  }
  if (state != Check::mixed)
    e.checked = state == Check::on;
  else
    e.accessibleName += " (mixed)";
  e.aria_disabled(disabled);
  e.hitTest = e.tabStop = !disabled;
  return e;
}
void Choices::reset(std::vector<Option> next) {
  std::set<Id> all, enabled;
  for (auto& o : next) {
    if (!o.id || !all.insert(o.id).second)
      throw std::invalid_argument("option id");
    if (!o.disabled)
      enabled.insert(o.id);
  }
  options = std::move(next);
  std::erase_if(chosen, [&](Id k) {
    return !enabled.contains(k);
  });
  if (!enabled.contains(active))
    active = first_enabled();
  if (mode == ChoiceMode::tabs && chosen.empty())
    accept();
}
Id Choices::first_enabled() const {
  const auto found = std::ranges::find(options, false, &Option::disabled);
  return found == options.end() ? 0 : found->id;
}
bool Choices::move(bool forward, bool rtl) {
  if (!active)
    return false;
  auto i = static_cast<size_t>(std::ranges::find(options, active, &Option::id) - options.begin());
  const auto delta = forward != rtl ? 1 : options.size() - 1;
  i = (i + delta) % options.size();
  while (options[i].disabled)
    i = (i + delta) % options.size();
  active = options[i].id;
  if (mode == ChoiceMode::radio || mode == ChoiceMode::tabs)
    accept();
  return true;
}
void Choices::accept() {
  if (!active)
    return;
  if (mode != ChoiceMode::toggle_group && selected(active))
    return;
  if (mode != ChoiceMode::toggle_group)
    chosen.clear();
  if (!chosen.erase(active))
    chosen.insert(active);
  auto notify = changed;
  if (notify)
    notify(active, selected(active));
}
const Option* Choices::selection() const {
  for (const auto& option : options)
    if (selected(option.id))
      return &option;
  return nullptr;
}
Id Choices::active_panel() const {
  const auto* option = selection();
  return option ? option->panel : 0;
}
bool Choices::handle(const gpui::Event& e, Id id, bool rtl) {
  if (is_binding_key(e) && e.code >= key_code::left && e.code <= key_code::down)
    return move(e.code >= key_code::right, rtl && (e.code == key_code::left || e.code == key_code::right));
  if (!is_activation(e))
    return false;
  auto item = std::ranges::find(options, id, &Option::id);
  if (item == options.end() || item->disabled)
    return false;
  active = id;
  accept();
  return true;
}
void Choices::cancel() {
  active = chosen.empty() ? first_enabled() : *chosen.begin();
}
gpui::Scene Choices::present(Rect box, float stride, size_t first, size_t count) const {
  gpui::Scene scene;
  first = std::min(first, options.size());
  const auto last = first + std::min(count, options.size() - first);
  const auto origin = box.y;
  for (auto i = first; i < last; ++i) {
    const auto& o = options[i];
    box.y = origin + static_cast<float>(i) * stride;
    auto role = mode == ChoiceMode::radio    ? gpui::Role::radio
                : mode == ChoiceMode::tabs   ? gpui::Role::tab
                : mode == ChoiceMode::select ? gpui::Role::menuItem
                                             : gpui::Role::button;
    auto e = Checkbox{selected(o.id) ? Check::on : Check::off, o.disabled}.present(o.id, o.label, box, role);
    e.selected = selected(o.id);
    e.tabStop = o.id == active;
    e.setPosition = static_cast<int>(i) + 1;
    e.setSize = static_cast<int>(options.size());
    scene.add(std::move(e));
  }
  return scene;
}
Slider::Slider(double min, double max, double increment, bool log)
    : low(min), high(max), step(increment), logarithmic(log) {
  if (step < 0 || !std::isfinite(step))
    step = 0;
  if (!(high > low) || !std::isfinite(high - low) || (log && low <= 0))
    throw std::invalid_argument("slider bounds");
}
Slider::Slider(
    double min, double max, std::function<double(double)> to, std::function<double(double)> from, double increment)
    : Slider(min, max, increment) {
  if (!to || !from)
    throw std::invalid_argument("slider mapping");
  normalize = std::move(to);
  denormalize = std::move(from);
}
double Slider::fraction(double v) const {
  if (!std::isfinite(v))
    v = low;
  v = std::clamp(v, low, high);
  if (normalize) {
    auto result = normalize(v);
    return std::isfinite(result) ? std::clamp(result, 0., 1.) : 0.;
  }
  if (!logarithmic)
    return (v - low) / (high - low);
  // Subtract logs when the ratio would overflow. For nearby endpoints
  // log1p preserves differences that would disappear in the subtraction.
  if (high - low < low)
    return std::log1p((v - low) / low) / std::log1p((high - low) / low);
  return (std::log(v) - std::log(low)) / (std::log(high) - std::log(low));
}
double Slider::value(double f) const {
  if (!std::isfinite(f))
    f = 0;
  f = std::clamp(f, 0., 1.);
  if (!denormalize && f == 1)
    return high;
  if (!denormalize && f == 0)
    return low;
  double v = denormalize ? denormalize(f) : std::lerp(low, high, f);
  if (!denormalize && logarithmic)
    v = high - low < low ? low + low * std::expm1(f * std::log1p((high - low) / low))
                         : std::exp(std::lerp(std::log(low), std::log(high), f));
  v = std::isfinite(v) ? std::clamp(v, low, high) : low;
  return step != 0 ? std::clamp(low + std::round((v - low) / step) * step, low, high) : v;
}
std::pair<double, double> Slider::range(double a, double b) const {
  return {value(fraction(std::min(a, b))), value(fraction(std::max(a, b)))};
}
gpui::AccessibleRange Slider::accessible_range(double v) const {
  return {value(fraction(v)), low, high, step != 0 ? step : (high - low) / slider_intervals};
}
gpui::Element Slider::present(Id id, Rect box, double v) const {
  gpui::Element e{id, box, {}, gpui::Role::slider};
  e.automationId = "slider-" + std::to_string(id);
  e.range = accessible_range(v);
  return e;
}
bool OtpInput::navigate(unsigned key) {
  if (disabled)
    return false;
  if (key == key_code::home)
    caret = 0;
  else if (key == key_code::end)
    caret = code.size();
  else if (key == key_code::left)
    caret = previous_cell(code, caret);
  else if (key == key_code::right)
    caret = next_cell(code, caret);
  else
    return false;
  return true;
}
OtpInput::Event OtpInput::edit(std::string_view s) {
  if (disabled)
    return Event::ignored;
  if (s == "backspace" || s == "delete") {
    if (s == "delete") {
      if (caret == code.size())
        return Event::ignored;
      navigate(key_code::right);
    }
    if (!caret)
      return Event::ignored;
    const auto i = previous_cell(code, caret);
    code.erase(i, caret - i);
    caret = i;
    return Event::change;
  }
  if (s.empty())
    return Event::ignored;
  std::string next;
  while (!s.empty()) {
    if (next.size() >= length)
      return Event::ignored;
    if (s[0] >= '0' && s[0] <= '9') {
      next += s[0];
      s.remove_prefix(1);
    } else if (s.size() >= 3 && s.starts_with("\xef\xbc") && static_cast<unsigned char>(s[2]) >= wide_zero &&
               static_cast<unsigned char>(s[2]) <= wide_nine) {
      next += static_cast<char>('0' + static_cast<unsigned char>(s[2]) - wide_zero);
      s.remove_prefix(3);
    } else
      return Event::ignored;
  }
  if (next.size() == length) {
    if (code == next)
      return Event::ignored;
    set(std::move(next));
  } else {
    if (cell_count(code) > length - next.size())
      return Event::ignored;
    code.insert(caret, next);
    caret += next.size();
  }
  return cell_count(code) == length ? Event::complete : Event::change;
}
void OtpInput::paint(gpui::Scene& scene, Id id, Rect box, const ThemeTokens& t, bool focused) const {
  // The caret is a byte offset. A full code keeps its last cell current.
  const auto current = std::min(cell_count(std::string_view(code).substr(0, caret)), length - 1);
  gpui::Element group{id, box, "", gpui::Role::group, t.surface};
  group.accessibleName = "Verification code";
  group.tabStop = group.hitTest = !disabled;
  group.aria_disabled(disabled);
  group.automationId = "otp-" + std::to_string(id);
  group.activeDescendant = id + 1 + current;
  scene.defer(std::move(group), otp_layer);
  auto stride = box.w / static_cast<float>(length);
  size_t byte = 0;
  for (size_t i = 0; i < length; ++i) {
    auto first = byte;
    byte = next_cell(code, byte);
    gpui::Element e{id + i + 1,
                    {box.x + float(i) * stride, box.y, std::max(0.f, stride - 3), box.h},
                    code.substr(first, byte - first),
                    gpui::Role::label,
                    t.background};
    e.parent = id;
    e.hitTest = e.tabStop = false;
    e.foreground = disabled ? t.disabled : t.foreground;
    e.setPosition = int(i + 1);
    e.setSize = int(length);
    e.accessibleName = "Digit " + std::to_string(i + 1);
    e.borderWidth = !disabled && focused && i == current ? focus_width : 1.f;
    e.borderColor = e.borderWidth > 1 ? t.accent : t.border;
    e.textAtOrigin = true;
    e.align = gpui::TextAlign::center;
    scene.defer(std::move(e), digit_layer);
  }
}
bool ToastManager::dismiss(Id id) {
  auto item = std::ranges::find(items, id, &Toast::id);
  if (item == items.end() || item->phase == ToastPhase::ending)
    return false;
  item->phase = ToastPhase::ending;
  item->age = {};
  return true;
}
std::vector<Id> ToastManager::dismiss_all() {
  std::vector<Id> changed;
  for (auto& item : items)
    if (item.phase != ToastPhase::ending) {
      changed.push_back(item.id);
      item.age = {};
      item.phase = ToastPhase::ending;
    }
  return changed;
}
std::optional<Toast> ToastManager::push(Toast t) {
  std::optional<Toast> replaced;
  auto item = std::ranges::find(items, t.id, &Toast::id);
  if (item != items.end()) {
    replaced = std::move(*item);
    items.erase(item);
  }
  t.age = {};
  t.phase = ToastPhase::starting;
  items.push_back(std::move(t));
  return replaced;
}
void ToastManager::pause(Id key, bool paused) {
  for (auto& item : items)
    if (item.id == key)
      item.paused = paused;
}
ToastChanges ToastManager::advance(Time dt, bool reduced) {
  if (dt < Time::zero())
    throw std::invalid_argument("negative time");
  ToastChanges changes;
  for (auto& item : items) {
    switch (item.phase) {
      case ToastPhase::starting:
        if (reduced || dt >= Time{toast_enter_ms} - item.age) {
          item.phase = ToastPhase::present;
          item.age = {};
          changes.presented.push_back(item.id);
        } else
          item.age += dt;
        break;
      case ToastPhase::present:
        if (item.paused || item.remaining == Time::max())
          break;
        if (dt >= item.remaining) {
          item.remaining = {};
          item.phase = ToastPhase::ending;
          changes.ending.push_back(item.id);
        } else
          item.remaining -= dt;
        break;
      case ToastPhase::ending:
        item.age += std::min(dt, Time{toast_exit_ms} - item.age);
        break;
    }
  }
  std::erase_if(items, [&](const auto& item) {
    if (item.phase != ToastPhase::ending || (!reduced && item.age < Time{toast_exit_ms}))
      return false;
    changes.removed.push_back(item.id);
    return true;
  });
  return changes;
}
std::vector<Toast> ToastManager::visible() const {
  std::vector<Toast> result;
  auto active = limit;
  for (auto it = items.rbegin(); it != items.rend(); ++it) {
    if (it->phase != ToastPhase::ending) {
      if (!active)
        continue;
      --active;
    }
    result.push_back(*it);
  }
  std::ranges::reverse(result);
  return result;
}
float Toast::opacity(bool reduced) const {
  if (reduced)
    return 1;
  if (phase == ToastPhase::starting)
    return float(age.count()) / toast_enter_ms;
  if (phase == ToastPhase::ending)
    return 1 - float(age.count()) / toast_exit_ms;
  return 1;
}
void ToastManager::paint(gpui::Scene& scene, Id base, Rect v, const ThemeTokens& theme) const {
  auto y = v.y + v.h - toast_bottom;
  auto width = std::min(toast_width, v.w);
  auto shown = visible();
  for (auto it = shown.rbegin(); it != shown.rend(); ++it) {
    auto opacity = it->opacity(theme.reduced_motion);
    gpui::Element e{base + it->id,
                    {v.x + (v.w - width) / 2, y + toast_slide * (1 - opacity), width, toast_height},
                    it->text,
                    gpui::Role::label,
                    theme.selection,
                    theme.radius,
                    opacity};
    e.foreground = theme.foreground;
    e.clip = v;
    e.shadowBlur = theme.shadow;
    e.tabStop = false;
    e.automationId = "toast-" + std::to_string(it->id);
    scene.defer(std::move(e), 2);
    y -= toast_height + theme.spacing;
  }
}
float Collapsible::advance(float h, Time dt, bool reduced) {
  progress = detail::advance_progress(progress, expanded, dt, collapse_ms, reduced);
  return h * progress;
}
gpui::WindowControl TitleBar::hit(float x, float y) const {
  for (auto& [box, kind] : children)
    if (box.contains(x, y))
      return kind;
  return bounds.contains(x, y) ? gpui::WindowControl::caption : gpui::WindowControl::client;
}
namespace {
// A submenu only opens other items, and disabling it disables all of them.
bool has_command(const gpui::MenuItem& item, unsigned id) {
  if (!item.enabled)
    return false;
  if (item.children.empty())
    return item.id == id;
  return std::ranges::any_of(item.children, [id](const auto& child) {
    return has_command(child, id);
  });
}
}  // namespace
void NativeMenu::add(gpui::MenuItem item, std::weak_ptr<void> owner, std::function<void()> action) {
  if (!action)
    return add(std::move(item), std::move(owner), std::function<void(unsigned)>{});
  add(std::move(item), std::move(owner), [action = std::move(action)](unsigned) {
    action();
  });
}
void NativeMenu::add(gpui::MenuItem item, std::weak_ptr<void> owner, std::function<void(unsigned)> action) {
  // Both presenters and invoke use the same eligibility, including submenus.
  auto prepare = [](auto& self, gpui::MenuItem& node) -> void {
    if (node.children.empty())
      node.enabled = node.enabled && node.id != 0 && !is_separator(node);
    for (auto& child : node.children)
      self(self, child);
  };
  prepare(prepare, item);
  item.enabled = item.enabled && static_cast<bool>(action);
  commands.push_back({std::move(item), std::move(owner), std::move(action)});
}
std::vector<gpui::MenuItem> NativeMenu::items() const {
  std::vector<gpui::MenuItem> result;
  for (auto& c : commands) {
    result.push_back(c.item);
    result.back().enabled &= !c.owner.expired();
  }
  return result;
}
bool NativeMenu::invoke(unsigned id) const {
  for (auto& c : commands)
    if (has_command(c.item, id))
      if (auto owner = c.owner.lock()) {
        auto action = c.action;
        action(id);
        return true;
      }
  return false;
}
}  // namespace gpui_kit
