#include <gpui_kit/calendar.h>
#include "composition_internal.h"
#include <format>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace gpui_kit {
using namespace composition;
namespace {
namespace dc = date_defaults;
namespace ch = std::chrono;
constexpr int columns = 3, year_columns = 5, years = dc::year_page, week_rows = 8;
constexpr unsigned page_up = 33, page_down = 34;
constexpr Id next_page = 3, cells = 4;
constexpr auto earliest = ch::year{1} / ch::January / 1,
               latest = CivilDate{ch::year{dc::last_year} / ch::December / ch::last};
auto month_of(CivilDate d) {
  return d.year() / d.month();
}
CivilDate clamp_day(ch::year_month m, ch::day d) {
  return m / std::min(d, (m / ch::last).day());
}
bool valid(CivilDate d) {
  return d.ok() && d >= earliest && d <= latest;
}
int weekday_index(CivilDate d, ch::weekday first) {
  return int((ch::weekday{ch::sys_days{d}} - first).count());
}
CivilDate local_day(ch::sys_seconds t, const std::string& zone) {
  auto tz = zone.empty() ? ch::current_zone() : ch::locate_zone(zone);
  return CivilDate{ch::floor<ch::days>(tz->to_local(t))};
}
auto clock_now() {
  return ch::floor<ch::seconds>(ch::system_clock::now());
}
}  // namespace
std::string iso_date(CivilDate d) {
  if (!valid(d))
    throw std::invalid_argument("civil date");
  return std::format("{:04}-{:02}-{:02}", int(d.year()), unsigned(d.month()), unsigned(d.day()));
}
CalendarLocale CalendarLocale::load(std::string_view tag) {
  CalendarLocale out;
#ifdef _WIN32
  std::wstring locale(tag.begin(), tag.end());
  auto read = [&](LCTYPE key) {
    std::array<wchar_t, LOCALE_NAME_MAX_LENGTH> buf{};
    int len = GetLocaleInfoEx(locale.c_str(), key, buf.data(), int(buf.size()));
    if (!len)
      throw std::invalid_argument("calendar locale");
    auto bytes = WideCharToMultiByte(CP_UTF8, 0, buf.data(), len - 1, nullptr, 0, nullptr, nullptr);
    std::string text(size_t(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, buf.data(), len - 1, text.data(), bytes, nullptr, nullptr);
    return text;
  };
  for (unsigned i = 0; i < dc::months; ++i)
    out.months.at(i) = read(LOCALE_SMONTHNAME1 + i);
  for (unsigned i = 0; i < dc::week; ++i)
    out.weekdays.at((i + 1) % dc::week) = read(LOCALE_SSHORTESTDAYNAME1 + i);
  out.first_day = ch::weekday{(unsigned(std::stoi(read(LOCALE_IFIRSTDAYOFWEEK))) + 1) % dc::week};
  out.year_first = read(LOCALE_IDATE) == "2";
#else
  if (tag != "en-US")
    throw std::invalid_argument("calendar locale");
  out.months = {"January",
                "February",
                "March",
                "April",
                "May",
                "June",
                "July",
                "August",
                "September",
                "October",
                "November",
                "December"};
  out.weekdays = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
#endif
  return out;
}
bool DateMatcher::rejects(CivilDate d) const {
  if (!valid(d) || (minimum && d < *minimum) || (maximum && d > *maximum))
    return true;
  if (std::ranges::find(weekdays, ch::weekday{ch::sys_days{d}}) != weekdays.end())
    return true;
  for (auto [a, b] : excluded)
    if (a <= d && d <= b)
      return true;
  return custom && custom(d);
}
Calendar::Calendar() : Calendar(local_day(clock_now(), {})) {
  follow_clock = true;
}
Calendar::Calendar(CivilDate d) : now(d), cursor(d), first(month_of(d)) {
  if (!valid(d))
    throw std::invalid_argument("today");
  follow_clock = false;
}
void Calendar::today(CivilDate d) {
  if (!valid(d))
    throw std::invalid_argument("today");
  follow_clock = false;
  if (!value.start && d != now)
    focus(d);
  now = d;
}
void Calendar::refresh(ch::sys_seconds t) {
  today(local_day(t, zone));
  refreshed = t;
}
void Calendar::time_zone(std::string next) {
  auto t = clock_now();
  auto day = local_day(t, next);
  zone = std::move(next);
  today(day);
  refreshed = t;
  follow_clock = true;
}
void Calendar::number_of_months(int n) {
  if (n < 1 || n > dc::months)
    throw std::invalid_argument("month count");
  panels = n;
  focus(cursor);
}
void Calendar::focus(CivilDate d) {
  cursor = d;
  first = std::min(month_of(d), month_of(latest) - ch::months{panels - 1});
}
bool Calendar::set_date(DateSelection next) {
  if ((next.start && limits.rejects(*next.start)) ||
      (next.end && (!next.range || !next.start || *next.end < *next.start || limits.rejects(*next.end))))
    return false;
  value = next;
  mode = CalendarView::day;
  auto lo = limits.minimum.value_or(earliest), hi = limits.maximum.value_or(latest);
  focus(value.start.value_or(lo <= hi && valid(lo) && valid(hi) ? std::clamp(now, lo, hi) : now));
  return true;
}
bool Calendar::activate(CivilDate d) {
  if (disabled || limits.rejects(d))
    return false;
  auto next = DateSelection{d, {}, value.range};
  if (value.range && value.start && !value.end && *value.start <= d)
    next = {value.start, d, true};
  value = next;
  cursor = d;
  mode = CalendarView::day;
  if (next.end)
    focus(*next.start);
  else if (month_of(d) < first || month_of(d) >= first + ch::months{panels})
    focus(d);
  if (auto fn = selected; fn && next.complete())
    fn(next);
  return true;
}
auto Calendar::days(int panel) const -> std::array<CivilDate, dc::week * dc::weeks> {
  if (panel < 0 || panel >= panels)
    throw std::out_of_range("panel");
  auto start = (first + ch::months{panel}) / 1;
  auto date = ch::sys_days{start} - ch::days{weekday_index(start, locale.first_day)};
  std::array<CivilDate, dc::week * dc::weeks> result{};
  for (auto& d : result) {
    d = CivilDate{date};
    date += ch::days{1};
  }
  return result;
}
int Calendar::page_start() const {
  int first_year = limits.minimum ? int(limits.minimum->year()) : 1;
  return first_year + std::max(0, int(cursor.year()) - first_year) / years * years;
}
bool Calendar::navigate(int delta) {
  auto lo = limits.minimum.value_or(earliest), hi = limits.maximum.value_or(latest);
  if (mode == CalendarView::month || hi < lo)
    return false;
  auto target = month_of(cursor) + ch::months{delta * (mode == CalendarView::year ? years * dc::months : 1)};
  if (mode == CalendarView::year) {
    auto page = page_start() + delta * years;
    if (page < int(lo.year()) || page > int(hi.year()))
      return false;
    target = std::clamp(target, month_of(lo), month_of(hi));
  }
  if (target < month_of(lo) || target > month_of(hi))
    return false;
  focus(std::clamp(clamp_day(target, cursor.day()), lo, hi));
  return true;
}
bool Calendar::choose(CivilDate d) {
  if (mode == CalendarView::day)
    return activate(d);
  if (!valid(d) || d < limits.minimum.value_or(earliest) || d > limits.maximum.value_or(latest))
    return false;
  focus(d);
  mode = CalendarView::day;
  return true;
}
bool Calendar::handle(const Event& e, Id root, Id target) {
  if (disabled)
    return false;
  if (is_direct_activation(e) && target > root) {
    auto index = target - root - 1;
    auto panel = int(index / dc::panel_ids);
    auto cell = index % dc::panel_ids;
    if (index >= Id(panels) * dc::panel_ids || (panel && mode != CalendarView::day))
      return false;
    if (cell == 0 || cell == next_page)
      return navigate(cell ? 1 : -1);
    if (cell < cells) {
      auto next = cell == 1 ? CalendarView::month : CalendarView::year;
      if (panel)
        focus(clamp_day(first + ch::months{panel}, cursor.day()));
      mode = mode == next ? CalendarView::day : next;
      return true;
    }
    auto i = cell - cells;
    if (mode == CalendarView::day) {
      if (i >= dc::weeks * dc::week)
        return false;
      auto d = days(panel).at(i);
      return month_of(d) == first + ch::months{panel} && activate(d);
    }
    if (i >= Id(mode == CalendarView::year ? years : dc::months))
      return false;
    auto month = mode == CalendarView::year ? ch::year{page_start() + int(i)} / cursor.month()
                                            : cursor.year() / ch::month{unsigned(i + 1)};
    auto d = clamp_day(month, cursor.day());
    if (mode == CalendarView::year) {
      if (limits.minimum && d.year() == limits.minimum->year())
        d = std::max(d, *limits.minimum);
      if (limits.maximum && d.year() == limits.maximum->year())
        d = std::min(d, *limits.maximum);
    } else {
      if (limits.minimum && month == month_of(*limits.minimum))
        d = std::max(d, *limits.minimum);
      if (limits.maximum && month == month_of(*limits.maximum))
        d = std::min(d, *limits.maximum);
    }
    return choose(d);
  }
  if (!is_binding_key(e))
    return false;
  if (e.keyboard_click())
    return !e.repeat && choose(cursor);
  if (e.code == page_up || e.code == page_down)
    return navigate((e.code == page_up ? -1 : 1) * (e.shift && mode == CalendarView::day ? dc::months : 1));
  if (e.code == key_code::escape && mode != CalendarView::day) {
    mode = CalendarView::day;
    return true;
  }
  int width = mode == CalendarView::day ? dc::week : mode == CalendarView::month ? columns : year_columns;
  int delta = (int(e.code == key_code::right) - int(e.code == key_code::left)) * (rtl ? -1 : 1) +
              (int(e.code == key_code::down) - int(e.code == key_code::up)) * width;
  if (mode == CalendarView::day && (e.code == key_code::home || e.code == key_code::end))
    delta = (e.code == key_code::home ? 0 : width - 1) - weekday_index(cursor, locale.first_day);
  if (!delta)
    return false;
  auto target_date =
      mode == CalendarView::day
          ? CivilDate{ch::sys_days{cursor} + ch::days{delta}}
          : clamp_day(month_of(cursor) + ch::months{delta * (mode == CalendarView::year ? dc::months : 1)},
                      cursor.day());
  if (target_date < limits.minimum.value_or(earliest) || target_date > limits.maximum.value_or(latest))
    return false;
  if (month_of(target_date) < first || month_of(target_date) >= first + ch::months{panels})
    focus(target_date);
  else
    cursor = target_date;
  return true;
}
void Calendar::paint(Scene& s, Id root, Rect box, const ThemeTokens& t, Id focused_id) {
  if (follow_clock) {
    auto tnow = clock_now();
    if (tnow != refreshed) {
      refresh(tnow);
      follow_clock = true;
    }
  }
  const auto start = s.nodes.size();
  auto group = label(root, box, t, name, Role::group);
  group.text.clear();
  group.aria_disabled(disabled);
  group.hitTest = group.focusable = group.tabStop = !disabled;
  group.fillOpacity = 1;
  s.add(std::move(group));
  auto lo = limits.minimum.value_or(earliest), hi = limits.maximum.value_or(latest);
  auto draw = [&](Id id,
                  Rect bounds,
                  std::string text,
                  std::string title,
                  bool off,
                  bool selected_day = false,
                  bool focused = false,
                  bool tint = false,
                  bool today_flag = false) {
    auto n = label(id, bounds, t, std::move(text), Role::button);
    n.accessibleName = std::move(title);
    n.parent = root;
    n.aria_disabled(disabled || off).aria_selected(selected_day);
    n.hitTest = !off && !disabled;
    n.fillOpacity = 1;
    n.radius = t.radius;
    n.color = selected_day ? t.accent : tint ? t.selection : t.surface;
    n.foreground = disabled || off ? t.disabled : selected_day ? detail::contrast(t.accent) : t.foreground;
    if (focused)
      s.nodes[start].activeDescendant = id;
    if (today_flag || (focused && focused_id == root)) {
      n.borderWidth = focused ? 2 : 1;
      n.borderColor = t.accent;
    }
    s.add(std::move(n));
  };
  bool day_view = mode == CalendarView::day, year_view = mode == CalendarView::year;
  int count = day_view ? panels : 1;
  float w = box.w / float(count), h = box.h / week_rows;
  for (int p = 0; p < count; ++p) {
    auto panel = axis(box, w * float(p), w, false, rtl);
    auto base = root + 1 + Id(p) * dc::panel_ids;
    auto month = day_view ? first + ch::months{p} : month_of(cursor);
    auto header = panel;
    header.h = h;
    float arrow = std::min(h, w / dc::week);
    auto half_width = (w - arrow * 2) * half;
    auto month_name = locale.months.at(unsigned(month.month()) - 1);
    auto year_name = std::to_string(int(month.year()));
    auto year_text = year_view ? std::to_string(page_start()) + " - " +
                                     std::to_string(std::min(page_start() + years - 1, int(hi.year())))
                               : year_name;
    for (bool after : {false, true}) {
      auto blocked = year_view
                         ? (after ? page_start() + years > int(hi.year()) : page_start() <= int(lo.year()))
                         : !day_view || (after ? first + ch::months{count - 1} >= month_of(hi) : first <= month_of(lo));
      if (after ? p == count - 1 : p == 0)
        draw(base + (after ? next_page : 0),
             axis(header, after ? w - arrow : 0, arrow, false, rtl),
             after != rtl ? ">" : "<",
             after ? "Next page" : "Previous page",
             blocked);
    }
    draw(base + 1,
         axis(header, arrow + (locale.year_first ? half_width : 0), half_width, false, rtl),
         month_name,
         "Month " + month_name,
         false);
    draw(base + 2,
         axis(header, arrow + (locale.year_first ? 0 : half_width), half_width, false, rtl),
         year_text,
         "Year " + year_text,
         false);
    auto cell = [&](int i, int cols, float top, float height) {
      float width = w / float(cols);
      auto r = axis(panel, width * float(i % cols), width, false, rtl);
      r.y += top + float(i / cols) * height;
      r.h = height;
      return r;
    };
    if (day_view) {
      for (int i = 0; i < dc::week; ++i) {
        auto index = (locale.first_day.c_encoding() + unsigned(i)) % dc::week;
        auto n = label(0, cell(i, dc::week, h, h), t, locale.weekdays.at(index));
        n.foreground = t.muted;
        s.add(std::move(n));
      }
      int i = 0;
      for (auto date : days(p)) {
        auto id = base + cells + Id(i);
        auto r = cell(i++, dc::week, 2 * h, h);
        if (month_of(date) != month)
          continue;
        auto active = date == value.start || date == value.end;
        draw(id,
             r,
             std::to_string(unsigned(date.day())),
             iso_date(date),
             limits.rejects(date),
             active,
             date == cursor,
             value.start && value.end && date > *value.start && date < *value.end,
             date == now);
      }
    } else {
      constexpr int picker_rows = 4;
      for (int i = 0; i < (year_view ? years : dc::months); ++i) {
        auto year = year_view ? ch::year{page_start() + i} : cursor.year();
        auto m = year_view ? cursor.month() : ch::month{unsigned(i + 1)};
        bool off =
            year_view ? (year < lo.year() || year > hi.year()) : (year / m < month_of(lo) || year / m > month_of(hi));
        auto text = year_view ? std::to_string(int(year)) : locale.months.at(size_t(i));
        bool active = year / m == month_of(cursor);
        draw(base + cells + Id(i),
             cell(i, year_view ? year_columns : columns, h, (panel.h - h) / picker_rows),
             text,
             text,
             off,
             active,
             active);
      }
    }
  }
  clip(s, start, box);
}
}  // namespace gpui_kit
