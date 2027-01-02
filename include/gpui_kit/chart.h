#pragma once
#include <gpui_kit/composition.h>
#include <map>
#include <limits>
namespace gpui_kit {
namespace chart_defaults {
inline constexpr float node_width = 16, node_padding = 10, bar_padding = .2f, bar_cap = 80;
inline constexpr size_t relaxation_passes = 6, ticks = 5;
}  // namespace chart_defaults
struct ScaleLinear {
  double low = 0, high = 0;
  float start = 0, end = 1;
  static ScaleLinear fit(std::span<const double>, float start, float end);
  std::optional<float> tick(double value) const;
};
struct ScalePoint {
  size_t count{};
  float start{}, end{};
  std::optional<float> tick(size_t) const;
  size_t nearest(float) const;
};
struct ScaleBand {
  size_t count{};
  float start{}, end{}, inner{}, outer{}, maximum = std::numeric_limits<float>::max();
  float step() const;
  float width() const;
  std::optional<float> tick(size_t) const;
  size_t nearest(float) const;
};
template <class T>
class ScaleOrdinal {
 public:
  ScaleOrdinal(std::span<const std::string> labels, std::vector<T> range) : values(std::move(range)) {
    for (auto& label : labels)
      indices.try_emplace(label, indices.size());
  }
  size_t size() const { return indices.size(); }
  std::optional<T> tick(std::string_view key) const {
    auto it = indices.find(key);
    if (it == indices.end() || values.empty())
      return {};
    return values[it->second % values.size()];
  }

 private:
  std::map<std::string, size_t, std::less<>> indices;
  std::vector<T> values;
};
struct PlotArc {
  size_t index{};
  float start{}, end{}, inner{}, outer{};
  gpui::Point center{};
  gpui::Point centroid() const;
  bool contains(gpui::Point) const;
};
std::vector<PlotArc> pie_arcs(std::span<const double>, gpui::Point center, float outer, float inner = 0);
struct StackPoint {
  double start{}, end{};
};
std::vector<std::vector<StackPoint>> stack_series(std::span<const std::vector<double>>);
enum class SankeyAlign { left, right, center, justify };
enum class SankeyValueScale { linear, sqrt };
struct SankeyLink {
  size_t source{}, target{};
  double value{};
};
struct SankeyNodeLayout {
  Rect bounds;
  size_t layer{};
  double value{};
};
struct SankeyLinkLayout {
  gpui::Point source, target;
  float source_width{}, target_width{};
};
struct SankeyGraph {
  std::vector<SankeyNodeLayout> nodes;
  std::vector<SankeyLinkLayout> links;
  size_t layers{};
};
struct Sankey {
  float width = chart_defaults::node_width, padding = chart_defaults::node_padding;
  SankeyAlign align = SankeyAlign::justify;
  SankeyValueScale scale = SankeyValueScale::linear;
  size_t iterations = chart_defaults::relaxation_passes;
  SankeyGraph layout(size_t nodes, std::span<const SankeyLink>, Rect) const;
  bool operator==(const Sankey&) const = default;
};
enum class PlotKind { line, area, bar, candlestick, pie, radar, sankey };
enum class PlotCurve { natural, linear, step_after };
struct Candle {
  double open{}, high{}, low{}, close{};
};
struct PlotSeries {
  std::string name;
  std::vector<double> values;
  std::optional<unsigned> color = {};
  std::optional<PlotKind> kind = {};
  std::vector<unsigned> colors = {};
  std::optional<unsigned> gradient = {};
};
struct PlotData {
  std::vector<std::string> labels = {};
  std::vector<PlotSeries> series = {};
  std::vector<Candle> candles = {};
  std::vector<SankeyLink> links = {};
};
struct PlotAxis {
  bool visible = true, inside = false;
  size_t ticks = chart_defaults::ticks;
  std::function<std::string(double)> format = {};
};
struct PlotOptions {
  PlotAxis value_axis = {}, category_axis = {};
  bool grid = true, horizontal = false, stacked = false, rtl = false, dots = false, labels = false;
  std::vector<float> dash = {};
  PlotCurve curve = PlotCurve::natural;
  float inner_radius = 0, bar_padding = chart_defaults::bar_padding, max_bar_width = chart_defaults::bar_cap,
        min_length = 0, corner_radius = 0, stroke = 2;
  size_t band_count = 0, grid_levels = 4, grid_columns = 0;
  float pad_angle = 0;
  std::optional<double> reference_line = {};
  std::function<std::pair<float, float>(size_t, float)> slice_radii = {};
  std::optional<std::pair<double, double>> domain = {};
  Sankey sankey = {};
};
struct PlotHit {
  size_t series{}, index{};
  double value{};
  gpui::Point position{};
  unsigned color{};
  bool link = false;
};
struct PlotAppearScope {
  std::optional<Id> completed;
};
struct PlotAppear {
  std::optional<Id> generation = {};
  Time duration{composition_defaults::duration};
  float stagger{};
  std::shared_ptr<PlotAppearScope> scope = {};
  float progress(Time elapsed, bool reduced) const;
  float mark(float progress, size_t index, size_t count) const;
};
struct ChartOptions {
  std::string name = "Chart";
  bool interactive = true, crosshair = true;
  PlotAppear appear;
  std::function<void(PlotHit)> selected = {};
  std::function<void(std::optional<PlotHit>)> hovered = {};
  std::function<std::string(const PlotHit&)> tooltip_text = {};
  std::function<void(gpui::Scene&, Rect, const ThemeTokens&, const PlotHit&)> tooltip_content = {};
};
class Plot : public ChartOptions {
 public:
  explicit Plot(PlotKind kind = PlotKind::line);
  void reset(PlotData);
  void configure(PlotOptions);
  const PlotData& data() const { return source; }
  const PlotOptions& options() const { return style; }
  void clear_cache();
  bool paint(gpui::Scene&, Id, Rect, const ThemeTokens&, Id focus = 0, Time elapsed = {});
  bool handle(const gpui::Event&);
  std::optional<PlotHit> hit_test(gpui::Point) const;
  std::optional<PlotHit> hover() const;
  size_t mark_count() const;

 private:
  struct Frame;
  PlotKind kind;
  PlotData source;
  PlotOptions style;
  std::shared_ptr<const Frame> frame;
  Rect bounds{};
  std::optional<size_t> active;
  std::optional<Id> generation;
  Time age{};
  std::optional<size_t> find(gpui::Point) const;
  bool update(std::optional<size_t>);
};
template <PlotKind K>
struct Chart final : Plot {
  Chart() : Plot(K) {}
};
using AreaChart = Chart<PlotKind::area>;
using BarChart = Chart<PlotKind::bar>;
using LineChart = Chart<PlotKind::line>;
using CandlestickChart = Chart<PlotKind::candlestick>;
using PieChart = Chart<PlotKind::pie>;
using RadarChart = Chart<PlotKind::radar>;
using SankeyChart = Chart<PlotKind::sankey>;
}  // namespace gpui_kit
