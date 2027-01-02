#pragma once
#include <gpui/desktop.h>
#include <gpui/frame.h>
#include <gpui_kit/kit.h>
namespace date_gallery {
using namespace gpui_kit;
constexpr int width = 720, height = 488;
constexpr float margin = 28, panel = 318, line = 40, top = 108, heading = 58, calendar_top = 176;
constexpr Id picker = 100, schedule = 1000, inline_calendar = 3000;
struct Story final : gpui::View {
  Theme theme;
  DatePicker range{true};
  TimePicker time;
  Calendar calendar;
  gpui::DesktopWindow desktop;
  Id focused{};
  bool check = false, painted = false;
  Story() {
    constexpr int year = 2028, day = 22, hour = 9;
    auto start = std::chrono::year{year} / std::chrono::February / day;
    auto end = std::chrono::year{year} / std::chrono::February / std::chrono::last;
    range.name = "Travel dates";
    range.cleanable = true;
    range.number_of_months(2);
    range.calendar().locale.first_day = std::chrono::Monday;
    range.set_value({{start, CivilDate{end}, true}});
    range.presets = {{"Last week of February", range.value()}};
    calendar.locale.first_day = std::chrono::Monday;
    calendar.set_date(range.value().date);
    calendar.number_of_months(2);
    range.changed = [this](auto value) {
      calendar.set_date(value.date);
    };
    calendar.selected = [this](auto value) {
      range.set_value({value});
    };
    time.set_time({hour, 0});
  }
  std::string title() const override { return "GPUI Kit / Schedule"; }
  std::pair<int, int> initial_size() const override { return {width, height}; }
  void opened(gpui::DesktopWindow& w) override { desktop = w; }
  void drawn(gpui::DrawOutcome frame) override {
    if (check && frame.attempts) {
      painted = true;
      desktop.close();
    }
  }
  bool route(const gpui::Event& e, Id id) {
    if (range.expanded() || id < schedule)
      return range.handle(e, picker, id);
    if (time.expanded() || id < inline_calendar)
      return time.handle(e, schedule, id);
    return calendar.handle(e, inline_calendar, id);
  }
  bool intercept_key(const gpui::Event& e) override {
    if (!route(e, focused))
      return false;
    desktop.schedule_frame({gpui::FrameSource::application, true});
    return true;
  }
  void event(const gpui::Event& e, Id id) override {
    if (route(e, id))
      desktop.schedule_frame({gpui::FrameSource::application, true});
  }
  gpui::Scene render(float w, float h, Id focus) override {
    focused = focus;
    auto snapshot = theme.snapshot();
    auto& t = *snapshot;
    gpui::Scene s;
    Rect viewport{0, 0, w, h};
    gpui::Element bg{1, viewport, "", gpui::Role::label, t.background};
    bg.hitTest = bg.tabStop = false;
    s.add(std::move(bg));
    auto heading_node = [&](Id id, float x, std::string text) {
      gpui::Element n{id, {x, heading, panel, line}, std::move(text), gpui::Role::heading, t.background};
      n.hitTest = n.tabStop = false;
      n.foreground = t.foreground;
      n.bold = true;
      s.add(std::move(n));
    };
    heading_node(2, margin, "Travel dates");
    heading_node(3, w - panel - margin, "Departure time");
    if (!range.expanded())
      calendar.paint(s,
                     inline_calendar,
                     {margin, calendar_top, std::max(0.f, w - 2 * margin), std::max(0.f, h - calendar_top - margin)},
                     t,
                     focus);
    range.paint(s, picker, {margin, top, panel, line}, viewport, t, focus);
    time.paint(s, schedule, {w - panel - margin, top, panel, line}, viewport, t, focus);
    return s;
  }
};
}  // namespace date_gallery
