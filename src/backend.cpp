#include <gpui_kit/backend.h>
#include <lunasvg.h>
#include <span>
#include <unordered_set>

#include <adapter.hpp>
#include "cache_store.h"
namespace gpui_kit {
namespace {
constexpr auto unwrapped_width = 100000;
constexpr auto layout_cache_entries = 8;
}  // namespace

struct LayoutTree::Impl {
  gpui::detail::TaffyAdapter adapter;
  detail::Demand demand;
};
void LayoutTree::clear() {
  impl = std::make_unique<Impl>();
}
LayoutTree::LayoutTree() : impl(std::make_unique<Impl>()) {}
LayoutTree::~LayoutTree() = default;
gpui::Scene LayoutTree::compose(gpui::Layout& root, float width, float height, float scale) {
  try {
    std::unordered_set<gpui::Id> ids;
    size_t nodes = 0;
    auto visit = [&](auto& self, const gpui::Layout& node) -> void {
      ++nodes;
      if (node.element && node.element->id && !ids.insert(node.element->id).second)
        throw std::invalid_argument("duplicate layout id");
      for (const auto& child : node.children)
        self(self, child);
    };
    visit(visit, root);
    constexpr size_t retained_nodes = 4096;
    if (impl->demand.smaller(nodes))
      clear();
    impl->adapter.compute(root, width, scale);
    auto scene = root.compose_bounds(width, height);
    if (nodes > retained_nodes)
      clear();
    return scene;
  } catch (...) {
    impl = std::make_unique<Impl>();
    throw;
  }
}
gpui::Layout text_leaf(gpui::TextSystem& system, gpui::Element e) {
  gpui::Layout node;
  auto shape = [cache = std::make_shared<TextCache>(system, layout_cache_entries),
                s = e.text,
                size = e.fontSize,
                runs = e.runs,
                rtl = e.rtl](float w, bool wrap) {
    return cache->styled(s, w, wrap, size, rtl, runs);
  };
  node.measure = [shape](float w) {
    auto layout = shape(std::max(1.f, w), true);
    return gpui::Metrics{layout->bounds().h, layout->baseline()};
  };
  node.minContent = [shape] {
    return shape(1, true)->bounds().w;
  };
  node.maxContent = [shape] {
    return shape(unwrapped_width, false)->bounds().w;
  };
  e.wrap = true;
  e.textAtOrigin = true;
  node.element = std::move(e);
  return node;
}
gpui::Bitmap icon(std::string_view svg, unsigned w, unsigned h) try {
  if (!w || !h || w > gpui::Image::maxEdge || h > gpui::Image::maxEdge || w * h > gpui::Image::maxPixels || svg.empty())
    return {};
  auto document = lunasvg::Document::loadFromData(svg.data(), svg.size());
  if (!document)
    return {};
  auto bitmap = document->renderToBitmap(static_cast<int>(w), static_cast<int>(h));
  if (bitmap.isNull())
    return {};
  std::vector<unsigned char> bytes;
  bytes.reserve(w * h * 4);
  const std::span pixels(bitmap.data(), size_t{h} * bitmap.stride());
  for (unsigned y = 0; y < h; ++y) {
    auto row = pixels.subspan(size_t{y} * bitmap.stride(), size_t{w} * 4);
    bytes.insert(bytes.end(), row.begin(), row.end());
  }
  return std::make_shared<gpui::Image>(w, h, std::move(bytes));
} catch (const std::bad_alloc&) {
  return {};
}
}  // namespace gpui_kit
