#include <gpui_kit/calendar.h>
#include "composition_internal.h"
namespace gpui_kit {
using namespace composition;
namespace {
using namespace date_defaults;
using Part = TimeSegment;
constexpr int decimal = 10, backspace_key = 8;
constexpr Id toggle_id = field_ids, list_id = toggle_id + 1, slot_id = list_id + 1;
constexpr int day_minutes = hours * minutes;
std::string two(int v) {
  return (v < decimal ? "0" : "") + std::to_string(v);
}
int& unit(ClockTime& v, Part part) {
  if (part == Part::second)
    return v.second;
  return part == Part::minute ? v.minute : v.hour;
}
int period_size(Part part) {
  return part == Part::hour ? hours : minutes;
}
constexpr std::array<std::string_view, 4> names{"Hour", "Minute", "Second", "Period"};
}  // namespace
bool ClockTime::valid() const {
  return hour >= 0 && hour < hours && minute >= 0 && minute < minutes && second >= 0 && second < minutes;
}
void TimeField::configure(TimePrecision precision, HourCycle cycle) {
  precision_ = precision;
  cycle_ = cycle;
  active = Part::hour;
  set_time(current);
}
void TimeField::set_time(ClockTime next) {
  if (!next.valid())
    throw std::invalid_argument("time");
  if (precision_ == TimePrecision::minute)
    next.second = 0;
  current = next;
  pending.reset();
}
std::vector<TimeSegment> TimeField::segments() const {
  std::vector parts{Part::hour, Part::minute};
  if (precision_ == TimePrecision::second)
    parts.push_back(Part::second);
  if (cycle_ == HourCycle::h12)
    parts.push_back(Part::period);
  return parts;
}
std::string TimeField::label_text(Part part) const {
  if (part == Part::period)
    return current.hour < half_day ? "AM" : "PM";
  if (part == Part::hour && cycle_ == HourCycle::h12)
    return two((current.hour + half_day - 1) % half_day + 1);
  auto v = current;
  return two(unit(v, part));
}
std::string TimeField::text() const {
  std::string result;
  for (auto part : segments()) {
    if (!result.empty())
      result += part == Part::period ? " " : separator;
    result += label_text(part);
  }
  return result;
}
bool TimeField::select(Part part) {
  auto parts = segments();
  if (std::ranges::find(parts, part) == parts.end())
    return false;
  active = part;
  pending.reset();
  return true;
}
bool TimeField::move(int delta) {
  auto parts = segments();
  auto index = int(std::ranges::find(parts, active) - parts.begin()) + delta;
  pending.reset();
  if (index < 0 || index >= int(parts.size()))
    return false;
  active = parts[size_t(index)];
  return true;
}
bool TimeField::type(char ch) {
  if (active == Part::period) {
    if (ch != 'a' && ch != 'p' && ch != 'A' && ch != 'P')
      return false;
    current.hour = current.hour % half_day + ((ch == 'p' || ch == 'P') ? half_day : 0);
    return true;
  }
  if (ch < '0' || ch > '9')
    return false;
  bool twelve = active == Part::hour && cycle_ == HourCycle::h12;
  int max_value = twelve ? half_day : period_size(active) - 1;
  auto digit = ch - '0';
  auto pair = pending.value_or(-1) * decimal + digit;
  bool valid_pair = pair >= int(twelve) && pair <= max_value;
  auto value = valid_pair ? pair : digit;
  unit(current, active) = twelve ? value % half_day + current.hour / half_day * half_day : value;
  if (valid_pair || digit * decimal > max_value)
    move(1);
  else
    pending = digit;
  return true;
}
bool TimeField::handle(const Event& e, Id root, Id target) {
  if (disabled)
    return false;
  if (e.kind == Kind::down || e.kind == Kind::activate) {
    if (target < root || target >= root + field_ids)
      return false;
    focus_pending = true;
    return select(target == root ? Part::hour : Part(target - root - 1));
  }
  auto before = current;
  if (e.kind == Kind::input) {
    bool handled = false;
    for (auto c : e.text)
      handled = type(c) || handled;
    if (!handled)
      return false;
  } else {
    if (!is_binding_key(e) || e.control || e.alt)
      return false;
    if (e.code == key_code::tab)
      return move(e.shift ? -1 : 1);
    if (e.code == key_code::left || e.code == key_code::right)
      return move((e.code == key_code::right) != rtl ? 1 : -1);
    if (e.code == key_code::up || e.code == key_code::down || e.code == key_code::del || e.code == backspace_key) {
      pending.reset();
      auto& n = unit(current, active);
      bool clear = e.code == key_code::del || e.code == backspace_key;
      if (active == Part::period)
        n = clear ? n % half_day : (n + half_day) % hours;
      else {
        int modulus = period_size(active);
        n = clear ? 0 : (n + modulus + (e.code == key_code::up ? 1 : -1)) % modulus;
      }
    } else if (e.code > 'Z' || !type(char(e.code)))
      return false;
  }
  if (auto fn = changed; fn && before != current)
    fn(current);
  return true;
}
void TimeField::paint(Scene& s, Id root, Rect box, const ThemeTokens& t, Id focus) {
  auto n = label(root, box, t, name, Role::group);
  n.text.clear();
  n.aria_disabled(disabled).aria_value(text());
  n.tabStop = n.focusable = n.hitTest = !disabled;
  n.fillOpacity = 1;
  n.radius = t.radius;
  n.borderColor = focus == root ? t.accent : t.border;
  n.borderWidth = 1;
  n.activeDescendant = root + 1 + Id(active);
  s.add(std::move(n));
  if (std::exchange(focus_pending, false) && !disabled)
    s.focus_on_commit(root);
  auto parts = segments();
  float slot_width = box.w / float(parts.size());
  constexpr float gutter = 12;
  auto gap = std::min(gutter, slot_width * half);
  for (size_t i = 0; i < parts.size(); ++i) {
    auto part = parts[i];
    auto start = slot_width * float(i);
    if (i && part != Part::period) {
      // GPUI reserves text insets even for passive labels. Center a wider
      // transparent label over the gap while keeping the hit boxes disjoint.
      auto width = std::min(slot_width, gap + 2 * row);
      auto mark = label(0, axis(box, start - width * half, width, false, rtl), t, separator);
      mark.parent = root;
      s.add(std::move(mark));
    }
    auto area = axis(box, start + gap * half, slot_width - gap, false, rtl);
    auto child = label(root + 1 + Id(part), area, t, label_text(part), Role::spinner);
    child.accessibleName = std::string(names.at(size_t(part)));
    child.parent = root;
    child.hitTest = !disabled;
    child.aria_disabled(disabled).aria_value(child.text).aria_selected(part == active);
    if (focus == root && active == part) {
      child.fillOpacity = 1;
      child.color = t.selection;
    }
    if (disabled)
      child.foreground = t.disabled;
    s.add(std::move(child));
  }
}
TimePicker::TimePicker(int interval_minutes, HourCycle hour_cycle) : step(interval_minutes), cycle(hour_cycle) {
  if (step < 1 || step > day_minutes)
    throw std::invalid_argument("time interval");
  field.configure(TimePrecision::minute, cycle);
  field.changed = [this](ClockTime next) {
    if (auto fn = changed)
      fn(next);
  };
  options.confirmed = [this](Id id) {
    auto total = int(id - origin - slot_id) * step;
    auto before = time();
    set_time({total / minutes, total % minutes});
    showing = false;
    pending = true;
    if (auto fn = changed; fn && before != time())
      fn(time());
  };
}
void TimePicker::set_time(ClockTime value) {
  field.set_time(value);
}
bool TimePicker::handle(const Event& e, Id first, Id target) {
  if (disabled)
    return false;
  auto key = is_binding_key(e);
  if ((target == first + toggle_id && is_activation(e)) || (key && e.alt && e.code == key_code::down && !e.repeat)) {
    showing = !showing;
    pending = true;
    if (showing && origin == first) {
      auto id = first + slot_id + Id((time().hour * minutes + time().minute) / step);
      options.set_selected({&id, 1});
      options.reveal(id);
    }
    return true;
  }
  if (showing) {
    if ((key && e.code == key_code::escape) ||
        (e.kind == Kind::down && (target < first || target >= first + slot_id + Id((day_minutes - 1) / step + 1)))) {
      showing = false;
      pending = true;
      return true;
    }
    if (key || target >= first + list_id)
      return options.handle(e, target);
  }
  return field.handle(e, first, target);
}
void TimePicker::paint(Scene& s, Id first, Rect box, Rect viewport, const ThemeTokens& t, Id focus) {
  if (disabled && showing) {
    showing = false;
    pending = false;
  }
  if (first != origin || separator != cached_separator) {
    cached_separator = separator;
    origin = first;
    ListSection section{};
    TimeField formatter;
    formatter.separator = separator;
    formatter.configure(TimePrecision::minute, cycle);
    for (int i = 0; i < day_minutes; i += step) {
      formatter.set_time({i / minutes, i % minutes});
      section.items.push_back({first + slot_id + Id(i / step), formatter.text()});
    }
    std::vector<ListSection> rows;
    rows.push_back(std::move(section));
    options.reset(std::move(rows));
    if (showing) {
      auto id = first + slot_id + Id((time().hour * minutes + time().minute) / step);
      options.set_selected({&id, 1});
      options.reveal(id);
    }
  }
  auto size = std::min(box.w, box.h);
  field.name = name;
  field.separator = separator;
  field.disabled = disabled;
  field.rtl = rtl;
  field.paint(s, first, axis(box, 0, box.w - size, false, rtl), t, focus);
  auto n = Button{first + toggle_id, "v", disabled}.present(axis(box, box.w - size, size, false, rtl), t);
  n.accessibleName = "Choose time";
  n.aria_expanded(showing);
  s.add(std::move(n));
  if (std::exchange(pending, false))
    s.focus_on_commit(showing ? first + list_id : first);
  if (!showing)
    return;
  constexpr float max_rows = 6;
  auto height = std::min(row * max_rows, std::max(box.y - viewport.y, viewport.bottom() - box.bottom()));
  if (height <= 0)
    return;
  auto area = position(box, viewport, box.w, height, Placement::bottom, Align::start).bounds;
  Scene popup;
  options.name = name;
  options.rtl = rtl;
  options.paint(popup, first + list_id, area, t, focus);
  for (auto& node : popup.nodes)
    s.defer(std::move(node), 2);
}
}  // namespace gpui_kit
