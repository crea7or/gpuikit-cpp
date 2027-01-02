#pragma once
#include <gpui_kit/data.h>
#include <array>
#include <chrono>

namespace gpui_kit {
namespace date_defaults {
inline constexpr int months = 12, weeks = 6, week = 7, year_page = 20, last_year = 9999, minutes = 60, hours = 24,
                     half_day = 12;
inline constexpr Id panel_ids = 48, calendar_ids = 1 + months * panel_ids, field_ids = 5;
inline constexpr float panel_width = 294, calendar_height = 288;
}  // namespace date_defaults
using CivilDate = std::chrono::year_month_day;
std::string iso_date(CivilDate);
struct DateSelection {
  std::optional<CivilDate> start = {}, end = {};
  bool range = false;
  bool complete() const { return start && (!range || end); }
  bool operator==(const DateSelection&) const = default;
};
struct CalendarLocale {
  std::array<std::string, date_defaults::months> months;
  std::array<std::string, date_defaults::week> weekdays;
  std::chrono::weekday first_day = std::chrono::Sunday;
  bool year_first = false;
  static CalendarLocale load(std::string_view tag = "en-US");
};
struct DateMatcher {
  std::optional<CivilDate> minimum = {}, maximum = {};
  std::vector<std::pair<CivilDate, CivilDate>> excluded;
  std::vector<std::chrono::weekday> weekdays;
  std::function<bool(CivilDate)> custom;
  bool rejects(CivilDate) const;
};
enum class CalendarView { day, month, year };
struct CalendarOptions {
  CalendarLocale locale = CalendarLocale::load();
  DateMatcher limits;
  bool rtl = false, disabled = false;
  std::string name = "Calendar";
};
struct CalendarEvents {
  std::function<void(DateSelection)> selected;
};
class Calendar : public CalendarOptions, public CalendarEvents {
  CivilDate now{}, cursor{};
  DateSelection value;
  CalendarView mode = CalendarView::day;
  int panels = 1;
  std::string zone;
  std::chrono::year_month first;
  std::optional<std::chrono::sys_seconds> refreshed;
  bool follow_clock = true;
  void focus(CivilDate);
  bool navigate(int);
  bool choose(CivilDate);
  int page_start() const;

 public:
  Calendar();
  explicit Calendar(CivilDate today);
  void today(CivilDate);
  CivilDate today() const { return now; }
  void time_zone(std::string);
  void refresh(std::chrono::sys_seconds);
  void number_of_months(int);
  int number_of_months() const { return panels; }
  CivilDate focused() const { return cursor; }
  CalendarView view() const { return mode; }
  void view(CalendarView v) { mode = v; }
  DateSelection date() const { return value; }
  bool set_date(DateSelection);
  bool activate(CivilDate);
  std::array<CivilDate, date_defaults::week * date_defaults::weeks> days(int panel = 0) const;
  bool handle(const gpui::Event&, Id first_id, Id target);
  void paint(gpui::Scene&, Id first_id, Rect, const ThemeTokens&, Id focused_id = 0);
};
enum class TimePrecision { minute, second };
enum class HourCycle { h23, h12 };
enum class TimeSegment { hour, minute, second, period };
struct ClockTime {
  int hour{}, minute{}, second{};
  bool operator==(const ClockTime&) const = default;
  bool valid() const;
};
struct TimeFieldOptions {
  std::string name = "Time", separator = ":";
  bool rtl = false, disabled = false;
  std::function<void(ClockTime)> changed;
};
class TimeField : public TimeFieldOptions {
  ClockTime current{};
  TimePrecision precision_ = TimePrecision::minute;
  HourCycle cycle_ = HourCycle::h23;
  TimeSegment active = TimeSegment::hour;
  std::optional<int> pending;
  bool focus_pending{};
  std::vector<TimeSegment> segments() const;
  std::string label_text(TimeSegment) const;
  bool move(int);
  bool type(char);

 public:
  void configure(TimePrecision, HourCycle = HourCycle::h23);
  void set_time(ClockTime);
  ClockTime time() const { return current; }
  std::string text() const;
  TimeSegment segment() const { return active; }
  bool select(TimeSegment);
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&, Id focus = 0);
};
struct DateTimeValue {
  DateSelection date;
  std::optional<ClockTime> time = {};
  bool operator==(const DateTimeValue&) const = default;
};
struct DateRangePreset {
  std::string label;
  DateTimeValue value;
};
struct DatePickerOptions {
  std::string name = "Date", placeholder = "Select date";
  bool disabled = false, cleanable = false;
  std::vector<DateRangePreset> presets;
  std::function<void(DateTimeValue)> changed;
  std::function<std::string(CivilDate)> format;
};
class DatePicker : public DatePickerOptions {
  Calendar grid;
  TimeField field;
  DateSelection committed;
  bool showing{}, pending{}, with_time{};

  void notify();
  bool apply(DateTimeValue);

 public:
  explicit DatePicker(bool range = false);
  DatePicker(const DatePicker&) = delete;
  DatePicker& operator=(const DatePicker&) = delete;
  DatePicker(DatePicker&&) = delete;
  DatePicker& operator=(DatePicker&&) = delete;
  ~DatePicker() = default;
  CalendarOptions& calendar() { return grid; }
  void number_of_months(int n) { grid.number_of_months(n); }
  void time_zone(std::string zone) { grid.time_zone(std::move(zone)); }
  void enable_time(TimePrecision, HourCycle = HourCycle::h23, ClockTime initial = {});
  bool set_value(DateTimeValue);
  DateTimeValue value() const;
  std::string text() const;
  bool expanded() const { return showing; }
  bool open();
  bool dismiss();
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(gpui::Scene&, Id first, Rect, Rect viewport, const ThemeTokens&, Id focus = 0);
};
class TimePicker : public TimeFieldOptions {
  TimeField field;
  List options;
  int step{};
  bool showing{}, pending{};
  HourCycle cycle;
  Id origin{};
  std::string cached_separator;

 public:
  explicit TimePicker(int interval_minutes = date_defaults::minutes / 2, HourCycle = HourCycle::h23);
  void set_time(ClockTime);
  ClockTime time() const { return field.time(); }
  bool expanded() const { return showing; }
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(gpui::Scene&, Id first, Rect, Rect viewport, const ThemeTokens&, Id focus = 0);
};
}  // namespace gpui_kit
