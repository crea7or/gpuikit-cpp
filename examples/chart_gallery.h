#pragma once
#include <gpui/desktop.h>
#include <gpui/frame.h>
#include <gpui_kit/kit.h>
namespace chart_gallery {
using namespace gpui_kit;
constexpr int width = 960, height = 660;
constexpr float margin = 18, top = 66, heading = 34, button_width = 166;
constexpr Id page = 2, base = 20;
constexpr size_t tiles = 4;
struct Story final : gpui::View {
  Theme theme;
  std::array<Plot, tiles * 2> charts{
      LineChart{}, AreaChart{}, BarChart{}, CandlestickChart{}, PieChart{}, RadarChart{}, SankeyChart{}, BarChart{}};
  gpui::DesktopWindow desktop;
  bool check = false, painted = false, expanded = false;
  Id focused{};
  Story() {
    constexpr std::array titles{"Daily visits",
                                "Signups",
                                "Net change",
                                "Market range",
                                "Traffic sources",
                                "Quality scores",
                                "Customer flow",
                                "Sales by region"};
    constexpr std::array visits{12., 26., 21., 36., 28., 43.}, signups{8., 18., 15., 27., 25., 31.},
        change{10., -6., 14., -9., 4., 12.};
    constexpr std::array prices{Candle{10, 19, 7, 17},
                                Candle{17, 22, 13, 15},
                                Candle{15, 24, 12, 20},
                                Candle{20, 26, 17, 22},
                                Candle{22, 24, 12, 15},
                                Candle{15, 20, 11, 19}};
    constexpr std::array flow{SankeyLink{0, 2, 32}, SankeyLink{1, 2, 18}, SankeyLink{2, 3, 36}, SankeyLink{2, 4, 14}};
    size_t i = 0;
    for (auto& chart : charts)
      chart.name = titles.at(i++);
    PlotData data{{"Mon", "Tue", "Wed", "Thu", "Fri", "Sat"}, {{"Visits", {visits.begin(), visits.end()}}}};
    PlotOptions options;
    options.category_axis.ticks = visits.size();
    options.dots = true;
    auto& chart = charts.front();
    chart.configure(options);
    chart.reset(data);
    data.series = {{"Users", {signups.begin(), signups.end()}}};
    options.dots = false;
    options.curve = PlotCurve::linear;
    auto current = charts.begin() + 1;
    current->configure(options);
    current->reset(data);
    constexpr unsigned positive = 0x118476, negative = 0xce526a;
    data.series = {{"Delta", {change.begin(), change.end()}}};
    for (auto n : change)
      data.series.front().colors.push_back(n > 0 ? positive : negative);
    constexpr float rounding = 3, donut = .52f;
    options.corner_radius = rounding;
    ++current;
    current->configure(options);
    current->reset(data);
    data.candles.assign(prices.begin(), prices.end());
    ++current;
    current->configure(options);
    current->reset(data);
    options.labels = true;
    options.inner_radius = donut;
    data = {{"Direct", "Search", "Email", "Social", "Other", "Ads"}, {{"Visits", {visits.begin(), visits.end()}}}};
    ++current;
    current->configure(options);
    current->reset(data);
    data.labels = {"Speed", "Clarity", "Design", "Reach", "Value", "Trust"};
    data.series.push_back({"Previous", {signups.begin(), signups.end()}});
    ++current;
    current->reset(data);
    ++current;
    current->configure(options);
    current->reset({{"Direct", "Search", "Trials", "Paid", "Free"}, {}, {}, {flow.begin(), flow.end()}});
    options.horizontal = true;
    options.stacked = true;
    options.labels = false;
    data.labels = {"North", "South", "East", "West", "Central", "Online"};
    data.series[0].name = "Retail";
    data.series[1].name = "Trade";
    ++current;
    current->configure(options);
    current->reset(data);
  }
  std::string title() const override { return "GPUI Kit / Charts"; }
  std::pair<int, int> initial_size() const override { return {width, height}; }
  void opened(gpui::DesktopWindow& w) override { desktop = w; }
  void drawn(gpui::DrawOutcome frame) override {
    if (check && frame.attempts) {
      painted = true;
      desktop.close();
    }
  }
  bool route(const gpui::Event& e, Id id) {
    if (id == page && is_activation(e)) {
      expanded = !expanded;
      return true;
    }
    bool redraw = false;
    for (size_t i = 0; i < tiles; ++i) {
      auto& chart = charts.at((expanded ? tiles : 0) + i);
      if (id == base + i)
        redraw |= chart.handle(e);
      else if (e.kind == gpui::Kind::move || e.kind == gpui::Kind::leave)
        redraw |= chart.handle({gpui::Kind::leave});
    }
    return redraw;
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
    auto t = theme.snapshot();
    gpui::Scene s;
    auto tile = [&](Rect box, std::string text, unsigned fill) {
      gpui::Element n{0, box, text, gpui::Role::label, fill};
      n.hitTest = n.tabStop = false;
      n.foreground = t->foreground;
      n.bold = true;
      n.align = gpui::TextAlign::leading;
      s.add(std::move(n));
    };
    tile({0, 0, w, h}, "", t->background);
    tile({margin, margin, button_width, heading}, expanded ? "Breakdown" : "Weekly report", t->background);
    s.add(Button{page, expanded ? "Show trends" : "Show breakdown"}.present(
        {w - margin - button_width, margin, button_width, heading}, *t));
    auto cell_w = std::max(1.f, (w - margin - 2 * margin) / 2), cell_h = std::max(1.f, (h - top - 2 * margin) / 2);
    for (size_t i = 0; i < tiles; ++i) {
      auto& chart = charts.at((expanded ? tiles : 0) + i);
      Rect box{margin + float(i % 2) * (cell_w + margin), top + float(i / 2) * (cell_h + margin), cell_w, cell_h};
      tile(box, "", t->surface);
      tile({box.x, box.y, box.w, heading}, chart.name, t->surface);
      chart.paint(s, base + i, {box.x, box.y + heading, box.w, box.h - heading}, *t, focus);
    }
    return s;
  }
};
}  // namespace chart_gallery
