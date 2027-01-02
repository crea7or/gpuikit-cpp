#include <gpui_kit/chart.h>
#include <algorithm>
#include <cmath>
namespace gpui_kit {
namespace {
struct Vertex {
  std::vector<size_t> incoming, outgoing;
  double in{}, out{}, weight{};
  size_t pending{}, height{};
};
constexpr float half = .5f;
}  // namespace
SankeyGraph Sankey::layout(size_t count, std::span<const SankeyLink> edges, Rect r) const {
  SankeyGraph graph;
  auto& nodes = graph.nodes;
  nodes.resize(count);
  std::vector<Vertex> vertices(count);
  for (size_t i = 0; i < edges.size(); ++i) {
    auto [a, b, v] = edges[i];
    if (a >= count || b >= count || v < 0 || !std::isfinite(v))
      throw std::invalid_argument("invalid Sankey link");
    vertices[a].outgoing.push_back(i);
    vertices[b].incoming.push_back(i);
    vertices[a].out += v;
    vertices[b].in += v;
    if (!std::isfinite(vertices[a].out) || !std::isfinite(vertices[b].in))
      throw std::invalid_argument("Sankey flow overflow");
  }
  // Iterative topological order keeps long pipelines off the call stack.
  std::vector<size_t> order;
  for (size_t i = 0; i < count; ++i) {
    auto& v = vertices[i];
    v.pending = v.incoming.size();
    if (!v.pending)
      order.push_back(i);
    nodes[i].value = std::max(v.in, v.out);
    v.weight = scale == SankeyValueScale::sqrt ? std::sqrt(nodes[i].value) : nodes[i].value;
  }
  for (size_t i = 0; i < order.size(); ++i) {
    auto id = order[i];
    graph.layers = std::max(graph.layers, nodes[id].layer + 1);
    for (auto j : vertices[id].outgoing) {
      auto next = edges[j].target;
      nodes[next].layer = std::max(nodes[next].layer, nodes[id].layer + 1);
      if (!--vertices[next].pending)
        order.push_back(next);
    }
  }
  if (order.size() != count)
    throw std::invalid_argument("circular Sankey flow");
  for (auto it = order.rbegin(); it != order.rend(); ++it) {
    auto& v = vertices[*it];
    for (auto j : v.outgoing)
      v.height = std::max(v.height, vertices[edges[j].target].height + 1);
  }
  std::vector<std::vector<size_t>> columns(graph.layers);
  size_t tallest = 1;
  for (size_t i = 0; i < count; ++i) {
    auto& v = vertices[i];
    auto& layer = nodes[i].layer;
    if (align == SankeyAlign::right)
      layer = graph.layers - 1 - v.height;
    if (align == SankeyAlign::justify && v.outgoing.empty())
      layer = graph.layers - 1;
    if (align == SankeyAlign::center && v.incoming.empty() && !v.outgoing.empty()) {
      layer = graph.layers - 1;
      for (auto j : v.outgoing)
        layer = std::min(layer, nodes[edges[j].target].layer - 1);
    }
    auto& column = columns[layer];
    column.push_back(i);
    tallest = std::max(tallest, column.size());
  }
  float w = std::clamp(width, 0.f, std::max(0.f, r.w)), h = std::max(0.f, r.h);
  float gap = std::clamp(padding, 0.f, h / float(tallest));
  double unit = std::numeric_limits<double>::max();
  for (auto& column : columns) {
    double sum = 0;
    for (auto i : column)
      sum += vertices[i].weight;
    if (sum > 0)
      unit = std::min(unit, (h - gap * float(column.size() - 1)) / sum);
  }
  for (auto& column : columns) {
    float y = r.y;
    for (auto i : column) {
      auto& n = nodes[i];
      float x = graph.layers > 1 ? float(n.layer) / float(graph.layers - 1) : half;
      n.bounds = {r.x + x * (r.w - w), y, w, float(vertices[i].weight * unit)};
      y += n.bounds.h + gap;
    }
    float shift = (r.y + h - y + gap) * half;
    for (auto i : column)
      nodes[i].bounds.y += shift;
  }
  // Relax column centers toward connected flows, resolving collisions in both directions.
  constexpr size_t max_passes = 64;
  for (size_t pass = 0; pass < std::min(iterations, max_passes); ++pass) {
    bool forward = pass % 2 == 0;
    for (size_t k = 0; k < columns.size(); ++k) {
      auto& column = columns[forward ? k : columns.size() - 1 - k];
      if (column.size() < 2)
        continue;
      float floor = r.y;
      for (auto i : column) {
        auto& n = nodes[i].bounds;
        auto& v = vertices[i];
        double mean = 0;
        auto total = forward ? v.in : v.out;
        if (total > 0) {
          for (auto j : forward ? v.incoming : v.outgoing) {
            auto& e = edges[j];
            mean += nodes[forward ? e.source : e.target].bounds.center().y * (e.value / total);
          }
          n.y = std::lerp(n.y, float(mean) - n.h * half, half);
        }
        n.y = std::max(floor, n.y);
        floor = n.bottom() + gap;
      }
      float ceiling = r.y + h;
      for (auto it = column.rbegin(); it != column.rend(); ++it) {
        auto& n = nodes[*it].bounds;
        n.y = std::min(n.y, ceiling - n.h);
        ceiling = n.y - gap;
      }
    }
  }
  graph.links.resize(edges.size());
  for (size_t i = 0; i < count; ++i) {
    auto& v = vertices[i];
    auto box = nodes[i].bounds;
    for (bool out : {true, false}) {
      auto& list = out ? v.outgoing : v.incoming;
      auto total = out ? v.out : v.in;
      std::ranges::stable_sort(list, {}, [&](size_t j) {
        return nodes[out ? edges[j].target : edges[j].source].bounds.y;
      });
      float y = box.y;
      for (auto j : list) {
        auto& ribbon = graph.links[j];
        float thickness = total > 0 ? box.h * float(edges[j].value / total) : 0;
        (out ? ribbon.source_width : ribbon.target_width) = thickness;
        (out ? ribbon.source : ribbon.target) = {out ? box.right() : box.x, y + thickness * half};
        y += thickness;
      }
    }
  }
  return graph;
}
}  // namespace gpui_kit
