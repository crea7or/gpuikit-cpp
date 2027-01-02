#include <gpui_kit/calendar.h>
#include "composition_internal.h"
namespace gpui_kit {
using namespace composition;
namespace {
constexpr Id calendar_id = 2, time_id = calendar_id + date_defaults::calendar_ids,
             preset_id = time_id + date_defaults::field_ids;
}
DatePicker::DatePicker(bool range) {
  committed.range = range;
  grid.set_date(committed);
  grid.selected = [this](DateSelection next) {
    auto same = next == committed;
    committed = next;
    if (!with_time || same)
      dismiss();
    if (!same)
      notify();
  };
  field.changed = [this](ClockTime) {
    if (committed.complete())
      notify();
  };
}
void DatePicker::enable_time(TimePrecision precision, HourCycle cycle, ClockTime initial) {
  if (committed.range || !initial.valid())
    throw std::invalid_argument("date time");
  with_time = true;
  field.configure(precision, cycle);
  field.set_time(initial);
}
bool DatePicker::set_value(DateTimeValue next) {
  if (next.date.range != committed.range || (next.time && (!with_time || !next.time->valid())) ||
      !grid.set_date(next.date))
    return false;
  committed = next.date;
  if (next.time)
    field.set_time(*next.time);
  return true;
}
DateTimeValue DatePicker::value() const {
  return {committed, with_time && committed.complete() ? std::optional{field.time()} : std::nullopt};
}
void DatePicker::notify() {
  if (auto fn = changed)
    fn(value());
}
bool DatePicker::apply(DateTimeValue next) {
  auto previous = value();
  if (!set_value(next))
    return false;
  dismiss();
  if (value() != previous)
    notify();
  return true;
}
std::string DatePicker::text() const {
  if (!committed.start)
    return {};
  auto display = [&](CivilDate d) {
    return format ? format(d) : iso_date(d);
  };
  auto result = display(*committed.start);
  if (committed.end)
    result += " - " + display(*committed.end);
  if (with_time)
    result += " " + field.text();
  return result;
}
bool DatePicker::open() {
  if (disabled || showing)
    return false;
  if (!grid.set_date(committed))
    grid.set_date({{}, {}, committed.range});
  showing = pending = true;
  return true;
}
bool DatePicker::dismiss() {
  if (!showing)
    return false;
  pending = true;
  showing = false;
  return true;
}
bool DatePicker::handle(const Event& e, Id root, Id target) {
  if (disabled)
    return false;
  bool key = is_binding_key(e);
  if (target == root &&
      (is_direct_activation(e) || (key && !e.repeat && (e.keyboard_click() || e.code == key_code::down))))
    return showing ? dismiss() : open();
  if (cleanable && ((target == root + 1 && is_activation(e)) || (key && target == root && e.code == key_code::del)))
    return apply({{{}, {}, committed.range}});
  if (!showing)
    return false;
  if ((key && e.code == key_code::escape) ||
      (e.kind == Kind::down && (target < root || target >= root + preset_id + presets.size())))
    return dismiss();
  if (target >= root + preset_id) {
    auto index = target - root - preset_id;
    return index < presets.size() && is_activation(e) && apply(presets[index].value);
  }
  if (target >= root + time_id)
    return with_time && field.handle(e, root + time_id, target);
  return grid.handle(e, root + calendar_id, target);
}
void DatePicker::paint(Scene& s, Id root, Rect trigger, Rect viewport, const ThemeTokens& t, Id focus) {
  if (disabled && showing)
    dismiss();
  auto value_text = text();
  float clear_width = cleanable && committed.start ? std::min(trigger.h, trigger.w) : 0;
  auto trigger_width = trigger.w - clear_width;
  auto n = Button{root, value_text.empty() ? placeholder : value_text, disabled}.present(
      axis(trigger, 0, trigger_width, false, grid.rtl), t, focus == root);
  n.accessibleName = name;
  n.aria_expanded(showing).aria_value(value_text);
  n.ellipsis = true;
  s.add(std::move(n));
  if (clear_width > 0) {
    auto clear = Button{root + 1, "x", disabled}.present(axis(trigger, trigger_width, clear_width, false, grid.rtl), t);
    clear.accessibleName = "Clear " + name;
    s.add(std::move(clear));
  }
  if (std::exchange(pending, false))
    s.focus_on_commit(showing ? root + calendar_id : root);
  if (!showing)
    return;
  auto extra = float(int(with_time) + int(!presets.empty())) * row;
  float h = std::min(date_defaults::calendar_height + extra,
                     std::max(trigger.y - viewport.y, viewport.bottom() - trigger.bottom()));
  if (h <= 0)
    return;
  auto width = std::max(trigger.w, date_defaults::panel_width * float(grid.number_of_months()));
  auto popup = position(trigger, viewport, width, h, Placement::bottom, Align::start, grid.rtl).bounds;
  auto box = popup;
  box.h -= std::min(extra, box.h * half);
  auto remaining = popup.h - box.h;
  Scene menu;
  grid.paint(menu, root + calendar_id, box, t, focus);
  if (with_time) {
    field.rtl = grid.rtl;
    box.y += box.h;
    box.h = presets.empty() ? remaining : remaining * half;
    field.paint(menu, root + time_id, box, t, focus);
    remaining -= box.h;
  }
  if (!presets.empty()) {
    box.y += box.h;
    box.h = remaining;
    auto w = box.w / float(presets.size());
    for (size_t i = 0; i < presets.size(); ++i) {
      auto& preset = presets[i];
      auto area = axis(box, float(i) * w, w, false, grid.rtl);
      auto button = Button{root + preset_id + i, preset.label, disabled}.present(area, t);
      button.ellipsis = true;
      menu.add(std::move(button));
    }
  }
  if (menu.focusIntent)
    s.focusIntent = menu.focusIntent;
  clip(menu, 0, popup);
  for (auto& node : menu.nodes)
    s.defer(std::move(node), 2);
}
}  // namespace gpui_kit
