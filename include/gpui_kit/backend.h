#pragma once
#include <gpui_kit/cache.h>
#include <gpui/layout.h>
#include <gpui/text.h>
namespace gpui_kit {
class LayoutTree {
  struct Impl;
  std::unique_ptr<Impl> impl;

 public:
  LayoutTree();
  ~LayoutTree();
  LayoutTree(const LayoutTree&) = delete;
  LayoutTree& operator=(const LayoutTree&) = delete;
  LayoutTree(LayoutTree&&) = delete;
  LayoutTree& operator=(LayoutTree&&) = delete;

  gpui::Scene compose(gpui::Layout&, float width, float height, float scale = 1);
  void clear();
};
gpui::Layout text_leaf(gpui::TextSystem&, gpui::Element);
gpui::Bitmap icon(std::string_view svg, unsigned width, unsigned height);
}  // namespace gpui_kit
