#include "branch_cases.h"
#include "../src/key_codes.h"
namespace {
using namespace cases;
namespace ch = std::chrono;
using gpui::Scene;
using namespace gpui_kit::date_defaults;
using Part = TimeSegment;
constexpr Id root = 100, prev = root + 1, next = root + 4, month = root + 2, year = root + 3, cell = root + 5;
constexpr Id toggle = root + field_ids, slot = toggle + 2, calendar = root + 2, field = calendar + calendar_ids,
             preset = field + field_ids;
constexpr unsigned page_up = 33, page_down = 34;
constexpr int leap_year = 2024, normal = 2026, last_day = 31, leap_day = 29, thirty = 30, nine = 9, first_year = 2000,
              final_year = 2041;
constexpr auto jan = ch::year{normal} / ch::January, feb = ch::year{normal} / ch::February,
               leap = ch::year{leap_year} / ch::February, aug = ch::year{leap_year} / ch::August;
constexpr auto start_date = jan / thirty, end_date = feb / 1;
constexpr auto last_date = ch::year{last_year} / ch::December / last_day;

const Event click{Kind::activate}, down{Kind::down};
auto& get(const Scene& scene, Id id) {
  auto it = std::ranges::find(scene.nodes, id, &gpui::Element::id);
  if (it == scene.nodes.end())
    throw std::runtime_error("Missing date node " + std::to_string(id));
  return *it;
}
void send(TimeField& field_ctl, std::string text) {
  REQUIRE(field_ctl.handle({Kind::input, 0, 0, std::move(text)}, root, root));
}
// gpui-base calendar.rs and gpui-component time/calendar.rs.
void calendars(const ThemeTokens& t) {
  REQUIRE(iso_date(aug / 3) == "2024-08-03");
  fails([] {
    iso_date(feb / leap_day);
  });
  fails([] {
    Calendar invalid(feb / leap_day);
  });
  Calendar cal(start_date);
  REQUIRE(cal.today() == start_date && cal.focused() == start_date);
  auto press = [&](unsigned code, bool shift = false) {
    return cal.handle(key(code, false, shift), root, root);
  };
  auto hit = [&](Id id) {
    return cal.handle(click, root, id);
  };
  auto paint = [&] {
    Scene s;
    cal.paint(s, root, view, t, root);
    return s;
  };
  REQUIRE(cal.set_date({start_date}));
  REQUIRE(press(key_code::right) && press(key_code::right) && cal.focused() == end_date);
  REQUIRE(press(key_code::up) && cal.focused() == jan / 25);
  REQUIRE(press(page_down) && cal.focused() == feb / 25);
  REQUIRE(press(page_up, true) && cal.focused() == ch::year{2025} / 2 / 25);
  REQUIRE(press(key_code::home) && cal.focused() == ch::year{2025} / 2 / 23);
  REQUIRE(press(key_code::end) && cal.focused() == ch::year{2025} / 3 / 1);
  int calls = 0;
  cal.selected = [&](auto d) {
    REQUIRE(d.complete());
    ++calls;
  };
  REQUIRE(press(key_code::enter) && calls == 1);
  REQUIRE(!press('Z') && !hit(root) && !hit(root + calendar_ids));
  auto repeat = key(key_code::space);
  repeat.repeat = true;
  REQUIRE(!cal.handle(repeat, root, root));
  cal.today(aug / 1);
  REQUIRE(cal.focused() == ch::year{2025} / 3 / 1);
  REQUIRE(cal.set_date({}));
  cal.today(start_date);
  REQUIRE(cal.focused() == start_date);
  cal.rtl = true;
  REQUIRE(press(key_code::left) && cal.focused() == jan / 31);
  REQUIRE(press(key_code::right) && cal.focused() == start_date);
  REQUIRE(press(key_code::down) && cal.focused() == feb / 6);
  REQUIRE(cal.set_date({leap / leap_day}));
  REQUIRE(press(page_down, true) && cal.focused() == ch::year{2025} / 2 / 28);
  REQUIRE(cal.set_date({jan / 1}) && hit(prev) && cal.focused() == ch::year{2025} / 12 / 1 && hit(next));
  REQUIRE(cal.set_date({aug / 1}));
  cal.locale = CalendarLocale::load("ja-JP");
  REQUIRE(cal.locale.year_first);
  cal.rtl = false;
  auto s = paint();
  REQUIRE(get(s, year).bounds.x < get(s, month).bounds.x);
  cal.locale = CalendarLocale::load("fr-FR");
  REQUIRE(!cal.locale.year_first && cal.locale.first_day == ch::Monday);
  REQUIRE(cal.days().front() == ch::year{2024} / 7 / 29);
  cal.locale.first_day = ch::Sunday;
  REQUIRE(cal.set_date({ch::year{2025} / 3 / 1}));
  REQUIRE(cal.days().at(36) == ch::year{2025} / 3 / 31);
  REQUIRE(hit(month) && cal.view() == CalendarView::month && !hit(prev));
  REQUIRE(get(paint(), cell).text == cal.locale.months.front());
  REQUIRE(press(key_code::down) && cal.focused().month() == ch::June);
  REQUIRE(hit(cell) && cal.view() == CalendarView::day && cal.focused().month() == ch::January);
  REQUIRE(hit(year) && cal.view() == CalendarView::year);
  REQUIRE(press(key_code::up) && cal.focused().year() == ch::year{2020});
  REQUIRE(press(key_code::escape) && cal.view() == CalendarView::day);
  REQUIRE(hit(year) && hit(year) && cal.view() == CalendarView::day);
  cal.limits.minimum = ch::year{first_year} / 1 / 2;
  cal.limits.maximum = ch::year{final_year} / 2 / 1;
  REQUIRE(cal.set_date({start_date}) && hit(year) && hit(prev) && !hit(prev));
  REQUIRE(hit(next) && hit(next) && !hit(next));
  REQUIRE(get(paint(), cell + 2).ariaDisabled);
  REQUIRE(!hit(cell + 2) && hit(cell + 1) && cal.focused().year() == ch::year{final_year});
  REQUIRE(hit(month) && !hit(cell + 2) && hit(cell + 1));
  REQUIRE(!press(key_code::right) && !hit(next));
  REQUIRE(!cal.set_date({last_date}));
  cal.limits = {};
  REQUIRE(cal.set_date({last_date}) && !hit(next));
  paint();
  cal.number_of_months(2);
  REQUIRE(cal.number_of_months() == 2);
  REQUIRE(cal.days(1).at(10).month() == ch::December);
  REQUIRE(hit(month + panel_ids) && cal.view() == CalendarView::month);
  REQUIRE(!hit(month + panel_ids) && !hit(cell + months));
  cal.view(CalendarView::day);
  REQUIRE(cal.set_date({ch::year{1} / 1 / 1}) && !hit(prev));
  paint();
  fails([&] {
    cal.number_of_months(0);
  });
  fails([&] {
    cal.number_of_months(months + 1);
  });
  fails<std::out_of_range>([&] {
    cal.days(2);
  });
  cal.number_of_months(1);
  REQUIRE(cal.set_date({{}, {}, true}));
  calls = 0;
  REQUIRE(cal.activate(end_date) && !cal.date().complete() && cal.activate(start_date) && !calls);
  REQUIRE(cal.activate(end_date) && cal.date() == DateSelection{start_date, end_date, true} && calls == 1);
  s = paint();
  REQUIRE(cal.focused() == start_date);
  REQUIRE(get(s, cell + 34).accessibleName.str() == "2026-01-31" && get(s, cell + 34).color == t.selection);
  REQUIRE(cal.activate(end_date) && !cal.date().complete() && calls == 1);
  cal.limits.weekdays = {ch::Sunday};
  REQUIRE(!cal.activate(end_date) && get(paint(), cell).ariaDisabled);
  cal.limits.excluded = {{jan / 1, start_date}};
  REQUIRE(!cal.activate(start_date));
  cal.limits.custom = [](auto d) {
    return d == jan / last_day;
  };
  REQUIRE(!cal.activate(jan / last_day));
  REQUIRE(!cal.set_date({start_date, end_date, true}));
  cal.limits = {};
  REQUIRE(!cal.set_date({end_date, start_date, true}) && !cal.set_date({start_date, end_date, false}) &&
          !cal.set_date({{}, end_date, true}));
  cal.disabled = true;
  REQUIRE(!cal.activate(end_date) && !hit(month) && get(paint(), root).ariaDisabled);
  cal.disabled = false;
  REQUIRE(cal.set_date({end_date}) && hit(cell));
  fails([&] {
    cal.today(feb / leap_day);
  });
  fails([] {
    iso_date(ch::year{0} / 1 / 1);
  });
  fails([] {
    iso_date(ch::year{last_year + 1} / 1 / 1);
  });
  fails<std::out_of_range>([&] {
    cal.days(-1);
  });
  REQUIRE(!cal.activate(feb / leap_day));
  cal.limits.maximum = start_date;
  REQUIRE(!cal.set_date({start_date, end_date, true}));
  cal.limits.minimum = end_date;
  REQUIRE(cal.set_date({}) && !hit(next));
  cal.limits = {};
  cal.view(CalendarView::year);
  REQUIRE(hit(next) && hit(prev) && press(key_code::enter));
  REQUIRE(!press(key_code::escape));
  REQUIRE(!hit(cell + week * weeks));
  Calendar bounded(start_date);
  bounded.limits.minimum = end_date;
  REQUIRE(bounded.set_date({}) && bounded.focused() == end_date);
  bounded.limits.minimum = start_date;
  REQUIRE(bounded.handle(click, root, prev) && bounded.focused() == start_date);
  REQUIRE(!bounded.handle(click, root, cell));
  REQUIRE(bounded.handle(click, root, year) && bounded.handle(click, root, cell));
  REQUIRE(bounded.handle(click, root, month) && bounded.handle(click, root, cell));
  REQUIRE(bounded.focused() == start_date);
  REQUIRE(!bounded.handle(key(key_code::left), root, root));
  bounded.view(CalendarView::month);
  Scene restricted;
  bounded.paint(restricted, root, view, t);
  bounded.limits.minimum = end_date;
  REQUIRE(!bounded.handle(click, root, cell));
  bounded.view(CalendarView::day);
  bounded.limits = {};
  REQUIRE(bounded.set_date({start_date, jan / last_day, true}));
  bounded.paint(restricted, root, view, t);
  REQUIRE(get(restricted, cell + 34).selected.value());
  REQUIRE(bounded.activate(start_date));
  REQUIRE(cal.set_date({end_date}));
  cal.time_zone("Etc/UTC");
  auto instant = ch::sys_days{start_date} + ch::hours{1};
  cal.refresh(instant);
  REQUIRE(cal.today() == start_date && cal.focused() == end_date);
  cal.time_zone("America/New_York");
  cal.refresh(instant);
  REQUIRE(cal.today() == jan / 29);
}
// gpui-base time_field.rs and gpui-component time/time_field.rs.
void fields(const ThemeTokens& t) {
  TimeField f;
  Scene wide;
  f.paint(wide, root, view, t);
  auto mark = std::ranges::find(wide.nodes, ":", &gpui::Element::text);
  REQUIRE(mark != wide.nodes.end() && mark->parent == root && !mark->hitTest);
  REQUIRE(mark->bounds.center().x == view.center().x && mark->bounds.w >= 2 * t.font_size);
  auto press = [&](unsigned code, bool shift = false) {
    return f.handle(key(code, false, shift), root, root);
  };
  auto paint = [&] {
    Scene s;
    f.paint(s, root, box, t, root);
    return s;
  };
  int changes = 0;
  f.changed = [&](auto) {
    ++changes;
  };
  f.set_time({hours - 1, minutes - 1, nine});
  REQUIRE(!changes && f.text() == "23:59");
  REQUIRE(press(key_code::up) && f.time() == ClockTime{0, 59});
  REQUIRE(press(key_code::right) && press(key_code::up) && f.time() == ClockTime{});
  REQUIRE(press(key_code::down) && f.time().minute == 59);
  REQUIRE(!press(key_code::tab) && press(key_code::tab, true) && !press(key_code::left));
  REQUIRE(!f.select(Part::period) && !f.select(Part::second));
  send(f, "29");
  REQUIRE(f.time().hour == 9 && f.segment() == Part::minute);
  send(f, "7");
  REQUIRE(f.time().minute == 7);
  REQUIRE(press(key_code::del) && f.time() == ClockTime{9, 0});
  REQUIRE(f.handle(down, root, root) && f.segment() == Part::hour);
  REQUIRE(paint().focusIntent.has_value());
  f.configure(TimePrecision::second);
  send(f, "235958");
  REQUIRE(f.time() == ClockTime{23, 59, 58} && f.segment() == Part::second);
  f.separator = ".";
  REQUIRE(f.text() == "23.59.58" && get(paint(), root + 3).text == "58");
  REQUIRE(press(key_code::up) && press(key_code::up) && f.time() == ClockTime{23, 59, 0});
  REQUIRE(f.handle(click, root, root + 1) && press('0') && press('7') && f.time().hour == 7);
  REQUIRE(!press('P') && !press('Z') && !f.handle({Kind::input, 0, 0, "x"}, root, root));
  REQUIRE(!f.handle(click, root, root - 1) && !f.handle(click, root, root + field_ids));
  f.configure(TimePrecision::minute, HourCycle::h12);
  f.set_time({});
  f.separator = ":";
  REQUIRE(f.text() == "12:00 AM");
  send(f, "1230p");
  REQUIRE(f.time() == ClockTime{12, 30} && f.text() == "12:30 PM");
  REQUIRE(f.segment() == Part::period && !press('1') && press('A') && f.time().hour == 0);
  REQUIRE(press('P') && press(key_code::up) && f.time().hour == 0);
  REQUIRE(press(key_code::down) && press(key_code::del) && f.time().hour == 0);
  send(f, "p");
  REQUIRE(f.select(Part::hour));
  send(f, "9");
  REQUIRE(f.time().hour == 21);
  REQUIRE(f.select(Part::hour));
  send(f, "00");
  REQUIRE(f.segment() == Part::hour);
  f.set_time({half_day - 1, 0});
  REQUIRE(press(key_code::up) && f.text() == "12:00 PM");
  REQUIRE(press(key_code::down) && f.text() == "11:00 AM");
  f.rtl = true;
  REQUIRE(press(key_code::left) && f.segment() == Part::minute);
  REQUIRE(get(paint(), root + 1).bounds.x > get(paint(), root + 2).bounds.x);
  REQUIRE(!ClockTime{-1}.valid() && !ClockTime{0, -1}.valid() && !ClockTime{0, 0, -1}.valid());
  REQUIRE(!f.handle(key('A', true), root, root) && !f.handle({Kind::move}, root, root));
  auto alt_key = key('A');
  alt_key.alt = true;
  REQUIRE(!f.handle(alt_key, root, root));
  REQUIRE(!press(page_up) && !press(255));
  REQUIRE(press(8));
  REQUIRE(f.select(Part::period));
  send(f, "a");
  REQUIRE(f.handle(down, root, root));
  f.disabled = true;
  REQUIRE(!press('0') && get(paint(), root + 1).ariaDisabled);
  fails([&] {
    f.set_time({hours, 0});
  });
  fails([&] {
    f.set_time({0, minutes});
  });
  fails([&] {
    f.set_time({0, 0, minutes});
  });
}
// gpui-component time/date_picker.rs. Explicitly exercise focus, outside dismissal and callback teardown.
void pickers(const ThemeTokens& t) {
  DatePicker range(true);
  range.number_of_months(2);
  range.time_zone("Etc/UTC");
  range.name = "Booking";
  range.cleanable = true;
  range.presets = {{"Trip", {{start_date, end_date, true}}}};
  auto draw = [&] {
    Scene s;
    range.paint(s, root, box, view, t);
    return s;
  };
  auto hit = [&](Id id) {
    return range.handle(click, root, id);
  };
  REQUIRE(!range.dismiss() && !hit(preset));
  range.disabled = true;
  REQUIRE(!hit(root) && get(draw(), root).ariaDisabled);
  range.disabled = false;
  REQUIRE(hit(root) && range.expanded() && !range.open());
  REQUIRE(get(draw(), preset).deferredPaint);
  REQUIRE(hit(root) && !range.expanded());
  REQUIRE(range.open() && range.handle(down, root, 0) && !range.expanded());
  int changes = 0;
  range.changed = [&](auto) {
    ++changes;
  };
  REQUIRE(range.handle(key(key_code::down), root, root) && hit(preset));
  REQUIRE(!range.expanded() && changes == 1 && range.text() == "2026-01-30 - 2026-02-01");
  REQUIRE(get(draw(), root + 1).accessibleName.str() == "Clear Booking");
  REQUIRE(range.open() && range.handle(key(key_code::enter), root, calendar) && range.expanded());
  REQUIRE(range.handle(key(key_code::right), root, calendar) && range.handle(key(key_code::space), root, calendar));
  REQUIRE(!range.expanded() && range.value().date.end == jan / 31 && changes == 2);
  REQUIRE(hit(root + 1) && range.text().empty() && changes == 3);
  REQUIRE(range.open() && range.handle(key(key_code::escape), root, calendar));
  REQUIRE(!range.set_value({{start_date}}));
  fails([&] {
    range.enable_time(TimePrecision::minute);
  });
  DatePicker dt;
  dt.enable_time(TimePrecision::second, HourCycle::h12, {nine, thirty, 1});
  REQUIRE(dt.set_value({{start_date}}) && dt.text() == "2026-01-30 09:30:01 AM");
  dt.format = [](CivilDate date) {
    return std::to_string(unsigned(date.day()));
  };
  REQUIRE(dt.open());
  Scene scene;
  dt.paint(scene, root, box, view, t);
  REQUIRE(get(scene, field).deferredPaint && dt.text() == "30 09:30:01 AM");
  REQUIRE(dt.handle(key(key_code::up), root, field) && dt.value().time->hour == 10);
  REQUIRE(dt.handle(key(key_code::right), root, calendar) && dt.handle(key(key_code::enter), root, calendar) &&
          dt.expanded());
  REQUIRE(dt.handle(key(key_code::enter), root, calendar) && !dt.expanded());
  dt.calendar().limits.maximum = start_date;
  REQUIRE(!dt.set_value({{end_date}}) && !dt.set_value({{start_date}, ClockTime{hours}}));
  dt.cleanable = true;
  REQUIRE(dt.open());
  REQUIRE(dt.handle(down, root, field + 1));
  Scene edit_scene;
  dt.paint(edit_scene, root, box, view, t);
  REQUIRE(edit_scene.focusIntent.has_value());
  REQUIRE(dt.handle(key(key_code::del), root, root) && dt.text().empty());
  REQUIRE(dt.set_value({{start_date}, ClockTime{nine}}) && dt.value().time->hour == nine);
  dt.presets = {{"Invalid", {{end_date}}}};
  REQUIRE(dt.open() && !dt.handle(click, root, preset) && dt.expanded());
  dt.disabled = true;
  dt.paint(edit_scene, root, box, view, t);
  REQUIRE(!dt.expanded());
  auto owner = std::make_unique<DatePicker>();
  owner->changed = [&](auto) {
    owner.reset();
  };
  REQUIRE(owner->open() && owner->handle(key(key_code::enter), root, calendar) && !owner);
  fails([] {
    TimePicker invalid(0);
  });
  TimePicker picker;
  auto paint = [&] {
    Scene s;
    picker.paint(s, root, box, view, t);
    return s;
  };
  auto toggle_menu = [&] {
    return picker.handle(click, root, toggle);
  };
  paint();
  picker.set_time({nine, thirty});
  REQUIRE(toggle_menu() && picker.expanded());
  REQUIRE(get(paint(), slot + 19).selected.value());
  REQUIRE(picker.handle(key(key_code::down), root, toggle + 1) &&
          picker.handle(key(key_code::enter), root, toggle + 1));
  REQUIRE(!picker.expanded() && picker.time() == ClockTime{10, 0});
  REQUIRE(toggle_menu() && picker.handle(down, root, root - 1) && !picker.expanded());
  auto alt = key(key_code::down);
  alt.alt = true;
  REQUIRE(picker.handle(alt, root, root) && picker.handle(key(key_code::escape), root, root));
  picker.changed = [&](auto) {
    ++changes;
  };
  REQUIRE(picker.handle(key(key_code::up), root, root) && changes == 4);
  REQUIRE(toggle_menu() && picker.handle(click, root, slot) && picker.time() == ClockTime{} && changes == 5);
  picker.separator = ".";
  REQUIRE(toggle_menu());
  REQUIRE(get(paint(), slot).text == "00.00");
  REQUIRE(toggle_menu() && !picker.expanded());
  REQUIRE(toggle_menu());
  picker.disabled = true;
  paint();
  REQUIRE(!picker.expanded());
  REQUIRE(!toggle_menu());
  fails([] {
    TimePicker invalid(hours * minutes + 1);
  });
  TimePicker coarse(minutes, HourCycle::h12);
  REQUIRE(coarse.handle(click, root, toggle));
  Scene narrow;
  coarse.paint(narrow, root, box, box, t);
  REQUIRE(!coarse.handle(down, root, toggle));
  REQUIRE(coarse.handle(down, root, slot + hours));
  REQUIRE(!coarse.expanded());
  auto held = alt;
  held.repeat = true;
  REQUIRE(!coarse.handle(held, root, root));
  REQUIRE(coarse.handle(key(key_code::up), root, root));
  REQUIRE(coarse.handle(click, root, toggle));
  coarse.changed = [](auto) {
    throw std::runtime_error("redundant change");
  };
  REQUIRE(coarse.handle(click, root, slot + 1) && !coarse.expanded());
  DatePicker empty;
  empty.calendar().rtl = true;
  empty.cleanable = true;
  REQUIRE(!empty.set_value({{start_date}, ClockTime{}}));
  fails([&] {
    empty.enable_time(TimePrecision::minute, HourCycle::h23, {hours});
  });
  empty.enable_time(TimePrecision::minute);
  empty.presets = {{"Today", {{start_date}}}};
  REQUIRE(empty.handle(key(key_code::space), root, root));
  empty.paint(narrow, root, box, box, t);
  empty.paint(narrow, root, box, view, t);
  REQUIRE(empty.handle(key(key_code::down), root, field) && !empty.value().time);
  REQUIRE(!empty.handle(down, root, preset) && !empty.handle(click, root, preset + 1));
  REQUIRE(empty.handle(down, root, preset + 1) && !empty.expanded());
  REQUIRE(empty.handle(key(key_code::del), root, root));
  empty.disabled = true;
  REQUIRE(!empty.open());
}
}  // namespace
void date_controls() {
  auto theme = Theme{}.snapshot();
  calendars(*theme);
  fields(*theme);
  pickers(*theme);
}
