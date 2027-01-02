#include "branch_cases.h"
#include "../src/chart_internal.h"
#include "../src/key_codes.h"
#include <cmath>
namespace {
using namespace cases;
using gpui::Scene;
using gpui::Point;
constexpr float span = 100, mid = 50, step = 10, quarter = .25f, half = .5f, third = 30, range = 90;
constexpr size_t three = 3, four = 4, many = 10000;
constexpr double nan_value = std::numeric_limits<double>::quiet_NaN(), large = std::numeric_limits<double>::max();
constexpr Id chart_id = 8;
constexpr unsigned red = 0xdc3131, blue = 0x3185dc;
constexpr Rect area{step, step, span * 4, span * 2};
bool near(double a, double b) {
  constexpr double tolerance = .001;
  return std::abs(a - b) < tolerance;
}
Scene draw(Plot& plot, Rect r = area) {
  Scene scene;
  plot.paint(scene, chart_id, r, *Theme{}.snapshot(), chart_id);
  if (!r.is_empty()) {
    auto& image = scene.nodes.front();
    REQUIRE(image.role == gpui::Role::image && image.image && image.id == chart_id);
  }
  return scene;
}
PlotHit at(Plot& plot, unsigned code) {
  plot.handle(key(code));
  REQUIRE(plot.hover());
  return *plot.hover();
}
// gpui-base plot/scale/{linear,point,band,ordinal}.rs and shape/{arc,pie,stack}.rs.
void scales() {
  constexpr std::array values{inf, 3., 1., 2., nan_value};
  auto line = ScaleLinear::fit(values, 0, span);
  REQUIRE(line.tick(1) == 0 && line.tick(3) == span && line.tick(2) == mid && !line.tick(inf));
  REQUIRE(!ScaleLinear::fit({}, 0, span).tick(0));
  REQUIRE(ScaleLinear{-large, large, 0, span}.tick(0) == mid);
  REQUIRE(!ScaleLinear{0, 1, 0, span}.tick(large) && !ScaleLinear{0, 1, 0, span}.tick(large / span));
  ScalePoint points{three, span, 0};
  REQUIRE(points.tick(0) == span && points.tick(1) == mid && points.tick(2) == 0 && !points.tick(three));
  REQUIRE(points.nearest(-step) == 2 && points.nearest(span * 2) == 0 && points.nearest(mid) == 1);
  REQUIRE(ScalePoint{1, 0, span}.tick(0) == mid && ScalePoint{}.nearest(step) == 0 &&
          ScalePoint{2, 1, 1}.nearest(step) == 0);
  REQUIRE(points.nearest(float(inf)) == 0);
  ScaleBand band{three, 0, range};
  REQUIRE(band.step() == third && band.tick(2) == 2 * third && !band.tick(three) && band.width() == third);
  REQUIRE(band.nearest(third - 1) == 0 && band.nearest(third + 1) == 1);
  band.maximum = step;
  REQUIRE(band.width() == step && band.nearest(*band.tick(1)) == 1);
  REQUIRE(ScaleBand{}.nearest(1) == 0 && ScaleBand{}.width() == 0);
  std::vector<std::string> labels{"A", "B", "A", "C"};
  ScaleOrdinal<unsigned> colors(labels, {red, blue});
  REQUIRE(colors.size() == three && colors.tick("A") == red && colors.tick("C") == red && colors.tick("B") == blue &&
          !colors.tick("X"));
  REQUIRE(!ScaleOrdinal<int>(labels, {}).tick("A"));
  constexpr std::array weights{0., 1., inf, 2., -1.};
  auto arcs = pie_arcs(weights, {}, span, step);
  REQUIRE(arcs.size() == 2 && arcs.front().index == 1 && arcs.back().index == three);
  REQUIRE(arcs.front().contains(arcs.front().centroid()) && arcs.back().contains(arcs.back().centroid()));
  REQUIRE(!arcs.front().contains({}) && !arcs.back().contains({span * 2, 0}) &&
          !arcs.front().contains(arcs.back().centroid()));
  REQUIRE(pie_arcs({}, {}, 1).empty() && pie_arcs(std::array{1.}, {}, 0).empty());
  auto stacks = stack_series(std::vector<std::vector<double>>{{2, -1, nan_value}, {1, -2, 1}, {-1}});
  REQUIRE(stacks[1][0].start == 2 && stacks[1][1].end == -3 && stacks[1][2].end == 1 && stacks.back()[0].start == 0);
}
// gpui-base plot/shape/sankey.rs: long chains, cycles, column alignment, zero and imbalanced flows.
void graphs() {
  Sankey layout;
  auto build = [&](size_t n, std::vector<SankeyLink> links) {
    return layout.layout(n, links, area);
  };
  REQUIRE(build(0, {}).layers == 0 && build(2, {}).layers == 1);
  REQUIRE(build(2, {{0, 1, 0}}).nodes.front().bounds.h == 0);
  fails([&] {
    build(2, {{0, 1, 1}, {1, 0, 1}});
  });
  fails([&] {
    build(2, {{2, 1, 1}});
  });
  fails([&] {
    build(2, {{1, 2, 1}});
  });
  fails([&] {
    build(2, {{0, 1, -1}});
  });
  fails([&] {
    build(2, {{0, 1, inf}});
  });
  fails([&] {
    build(three, {{0, 1, large}, {0, 2, large}});
  });
  fails([&] {
    build(three, {{0, 2, large}, {1, 2, large}});
  });
  auto g = build(three, {{0, 1, step}, {1, 2, step - 1}});
  REQUIRE(g.layers == three && g.links.back().source_width > g.links.back().target_width);
  REQUIRE(g.links.back().source_width == g.nodes[1].bounds.h && near(g.links.back().target.y, area.center().y));
  std::vector<SankeyLink> chain;
  for (size_t i = 1; i < many; ++i)
    chain.push_back({i - 1, i, 1});
  REQUIRE(layout.layout(many, chain, area).layers == many);
  for (auto align : {SankeyAlign::left, SankeyAlign::center, SankeyAlign::right, SankeyAlign::justify}) {
    layout.align = align;
    layout.scale = SankeyValueScale::sqrt;
    auto graph = build(four, {{0, 1, 1}, {1, 2, 2}, {three, 2, 1}});
    REQUIRE(graph.nodes.back().layer == size_t(align == SankeyAlign::center || align == SankeyAlign::right));
    REQUIRE(near(graph.links[1].target_width + graph.links[2].target_width, graph.nodes[2].bounds.h));
    for (auto n : graph.nodes)
      REQUIRE(n.bounds.y >= area.y - 1 && n.bounds.bottom() <= area.bottom() + 1);
  }
}
// gpui-base plot/appear.rs and gpui-component chart/mod.rs.
void lifecycle() {
  LineChart line;
  line.name = "Samples";
  REQUIRE(!line.mark_count() && !line.handle({Kind::move}) && !line.hit_test({}));
  auto empty = draw(line);
  REQUIRE(empty.nodes.back().text == "No data");
  line.reset({{"A", "B", "C"}, {{"Value", {1, 2, 1}}}});
  auto t = *Theme{}.snapshot();
  Scene scene;
  constexpr auto duration = 100ms;
  line.appear = {chart_id, duration, half, std::make_shared<PlotAppearScope>()};
  REQUIRE(line.appear.mark(quarter, 2, three) == 0 && line.appear.mark(quarter, 0, 1) == quarter);
  REQUIRE(line.paint(scene, chart_id, area, t, 0, 25ms));
  auto initial = scene.nodes.front().image;
  scene = {};
  REQUIRE(!line.paint(scene, chart_id, area, t, 0, 100ms) && scene.nodes.front().image != initial);
  auto frame = scene.nodes.front().image;
  scene = {};
  REQUIRE(!line.paint(scene, chart_id, area, t) && frame == scene.nodes.front().image);
  auto replay = line.appear;
  LineChart another;
  another.appear = replay;
  REQUIRE(!another.paint(scene, chart_id, area, t));
  line.appear.generation = 1;
  REQUIRE(line.paint(scene, chart_id, area, t));
  t.reduced_motion = true;
  REQUIRE(!line.paint(scene, chart_id, area, t));
  line.appear.duration = 0ms;
  REQUIRE(line.appear.progress(0ms, false) == 1);
  line.appear.stagger = float(inf);
  fails([&] {
    draw(line);
  });
  line.appear.stagger = 0;
  fails([&] {
    line.paint(scene, 0, area, t);
  });
  line.clear_cache();
  REQUIRE(!line.mark_count());
  for (Rect r : {Rect{},
                 Rect{0, 0, float(inf), 1},
                 Rect{0, 0, 1, float(inf)},
                 Rect{0, 0, many, 1},
                 Rect{0, 0, 1, many},
                 Rect{0, 0, gpui::Image::maxEdge, gpui::Image::maxEdge}})
    REQUIRE(!line.paint(scene, chart_id, r, t));
  PlotOptions opt;
  for (auto domain : {std::pair{1., 1.}, std::pair{inf, 1.}, std::pair{0., inf}}) {
    opt.domain = domain;
    fails([&] {
      line.configure(opt);
    });
  }
  opt = {};
  opt.dash = {-1};
  fails([&] {
    line.configure(opt);
  });
  opt.dash = {float(inf)};
  fails([&] {
    line.configure(opt);
  });
  opt = {};
  opt.stroke = 0;
  fails([&] {
    line.configure(opt);
  });
  opt = {};
  opt.inner_radius = 2;
  fails([&] {
    line.configure(opt);
  });
  opt = {};
  opt.bar_padding = 2;
  fails([&] {
    line.configure(opt);
  });
  opt = {};
  opt.min_length = -1;
  fails([&] {
    line.configure(opt);
  });
  opt.min_length = float(inf);
  fails([&] {
    line.configure(opt);
  });
  fails([&] {
    line.reset({{}, {{"", {}, {}, PlotKind::pie}}});
  });
}
void events() {
  auto chart = std::make_unique<LineChart>();
  chart->reset({{}, {{"Series", {1, 2, 1}}}});
  int changes = 0;
  chart->hovered = [&](auto) {
    ++changes;
  };
  auto first = draw(*chart);
  REQUIRE(!chart->handle({Kind::activate}) && !chart->handle(key(key_code::up)));
  REQUIRE(at(*chart, key_code::left).index == 2 && at(*chart, key_code::right).index == 0);
  REQUIRE(!chart->handle(key(key_code::home)) && changes == 2);
  auto pos = at(*chart, key_code::end).position;
  REQUIRE(chart->hit_test(pos)->index == 2 && !chart->hit_test({area.right() + 1, 0}));
  REQUIRE(chart->handle({Kind::leave}) && chart->handle({Kind::move, pos.x, pos.y}));
  REQUIRE(!chart->handle({Kind::move, pos.x, pos.y}));
  auto tip = draw(*chart);
  REQUIRE(tip.nodes.size() > first.nodes.size() && tip.nodes.front().image == first.nodes.front().image);
  REQUIRE(chart->handle({Kind::cancel}) && at(*chart, key_code::right).index == 0);
  REQUIRE(chart->handle(key(key_code::escape)));
  chart->interactive = false;
  REQUIRE(!chart->hover() && !chart->handle({Kind::activate}) && !chart->hit_test(pos) &&
          !draw(*chart).nodes.front().hitTest);
  chart->interactive = true;
  PlotOptions opt;
  opt.rtl = true;
  chart->configure(opt);
  draw(*chart);
  REQUIRE(at(*chart, key_code::left).index == 0);
  chart->tooltip_text = [](auto&) {
    return "Custom value";
  };
  auto custom = draw(*chart);
  REQUIRE(std::ranges::any_of(custom.nodes, [](auto& n) {
    return n.text == "Custom value";
  }));
  bool painted = false;
  chart->tooltip_content = [&](Scene&, Rect r, const ThemeTokens&, const PlotHit& hit) {
    painted = r.w > 0 && hit.index == 0;
  };
  draw(*chart);
  REQUIRE(painted);
  REQUIRE(chart->handle({Kind::activate}));
  chart->selected = [&](auto hit) {
    REQUIRE(hit.index == 0);
    chart.reset();
  };
  REQUIRE(chart->handle({Kind::up, pos.x, pos.y}) && !chart);
}
// gpui-component chart/{area_chart,line_chart,bar_chart,candlestick_chart}.rs.
void cartesian() {
  // Equally spaced collinear samples must stay straight, including the last cubic.
  constexpr std::array samples{Point{0, 0}, Point{3, 3}, Point{6, 6}, Point{9, 9}};
  REQUIRE(plot_detail::curve(samples, PlotCurve::natural) == "M0 0 C1 1 2 2 3 3 C4 4 5 5 6 6 C7 7 8 8 9 9 ");
  REQUIRE(plot_detail::curve({}, PlotCurve::linear).empty());
  AreaChart chart;
  PlotOptions options;
  options.curve = PlotCurve::step_after;
  options.grid_columns = three;
  options.value_axis.format = [](double v) {
    return v == 0 ? "Zero" : "Tick";
  };
  options.domain = {{-step, step}};
  options.band_count = four;
  options.dash = {step, 1, 2};
  options.category_axis.inside = true;
  options.value_axis.inside = true;
  options.dots = true;
  chart.configure(options);
  chart.reset({{}, {{"Income", {1, 2, 1}}, {"Gap", {1, inf, 1}}, {"Overlay", {1, 1, 1}, red, PlotKind::line}}});
  auto s = draw(chart);
  REQUIRE(chart.mark_count() == 2 * three + 2);
  REQUIRE(std::ranges::any_of(s.nodes, [](auto& n) {
    return n.text == "Zero";
  }));
  REQUIRE(at(chart, key_code::end).position.x < area.right() - step);
  options.curve = PlotCurve::natural;
  options.stacked = true;
  options.domain.reset();
  chart.configure(options);
  draw(chart);
  options.curve = PlotCurve::linear;
  options.grid = false;
  options.category_axis.visible = options.value_axis.visible = false;
  chart.configure(options);
  draw(chart);
  std::vector<double> dense(many, 1);
  dense[many / 2] = span;
  dense[1] = -span;
  chart.reset({{}, {{"Dense", dense}}});
  draw(chart);
  REQUIRE(chart.mark_count() < many / 2 && at(chart, key_code::end).index == many - 1);
  auto peak = at(chart, key_code::home);
  for (size_t i = 0; i < chart.mark_count() && peak.value != span; ++i)
    peak = at(chart, key_code::right);
  REQUIRE(peak.value == span);
  dense[1] = nan_value;
  chart.reset({{}, {{"Gap", dense}}});
  draw(chart);
  REQUIRE(at(chart, key_code::home).index > 1);
  REQUIRE(chart.data().series.front().values.size() == many && !chart.options().grid);
  BarChart bars;
  options = {};
  options.horizontal = true;
  options.min_length = step;
  options.labels = true;
  options.grid_columns = three;
  options.category_axis.ticks = 0;
  options.value_axis.ticks = 1;
  bars.configure(options);
  bars.reset({{"a", "b"}, {{"x", {-quarter, span}, red, PlotKind::bar, {blue}, red}, {"y", {quarter, -span}}}});
  draw(bars);
  auto bar = at(bars, key_code::home);
  REQUIRE(bar.color == blue && bars.hit_test(bar.position)->value == -quarter);
  options.stacked = true;
  options.rtl = true;
  options.reference_line = step;
  bars.configure(options);
  draw(bars);
  bars.reset({{}, {{"", {0}}}});
  draw(bars);
  CandlestickChart candles;
  candles.reset({{},
                 {},
                 {{1, 2, 0, 2},
                  {2, three, 0, 1},
                  {1, 0, 0, 2},
                  {0, 1, 2, 1},
                  {nan_value, 1, 0, 1},
                  {0, inf, 0, 1},
                  {0, 1, -inf, 0},
                  {0, 1, 0, inf}}});
  draw(candles);
  REQUIRE(candles.mark_count() == 2);
  auto candle = at(candles, key_code::end);
  REQUIRE(candles.hit_test(candle.position)->index == 1);
  draw(candles);
  candles.reset({});
  REQUIRE(!draw(candles).nodes.empty());
}
// gpui-component chart/{pie_chart,radar_chart,sankey_chart}.rs.
void radial() {
  PieChart pie;
  draw(pie);
  REQUIRE(!pie.mark_count());
  pie.reset({{"one", "two"}, {{"Pie", {1, 2}, {}, {}, {red}}}});
  draw(pie);
  auto first = at(pie, key_code::home);
  REQUIRE(pie.hit_test(first.position)->index == 0);
  PlotOptions o;
  o.labels = true;
  o.inner_radius = half;
  o.pad_angle = quarter;
  o.slice_radii = [](size_t i, float r) {
    return i ? std::pair{-1.f, -1.f} : std::pair{r * quarter, r};
  };
  pie.configure(o);
  draw(pie);
  REQUIRE(!pie.hit_test(area.center()));
  at(pie, key_code::end);
  draw(pie);
  RadarChart radar;
  draw(radar);
  REQUIRE(!radar.mark_count());
  radar.reset({{}, {{"Scores", {1, 2, 1}}, {"Invalid", {inf}}}});
  o.grid_levels = 0;
  o.rtl = true;
  radar.configure(o);
  draw(radar);
  auto score = at(radar, key_code::end);
  REQUIRE(radar.hit_test(score.position)->index == 2);
  o.grid = false;
  o.category_axis.visible = false;
  o.domain = {{0., step}};
  radar.configure(o);
  draw(radar);
  SankeyChart flow;
  flow.reset({{"one", "two", "three"}, {}, {}, {{0, 1, 1}, {1, 2, 2}}});
  for (bool rtl : {false, true}) {
    o.rtl = rtl;
    o.labels = rtl;
    flow.configure(o);
    draw(flow);
    auto link = at(flow, key_code::home);
    REQUIRE(link.link && flow.hit_test(link.position)->link);
    draw(flow);
    auto node = at(flow, key_code::end);
    REQUIRE(!node.link && node.value == 2 && flow.hit_test(node.position)->index == 2);
    REQUIRE(!flow.hit_test({area.x + 1, area.y + 1}));
  }
}
}  // namespace
void chart_controls() {
  scales();
  graphs();
  lifecycle();
  events();
  cartesian();
  radial();
}
