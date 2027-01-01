#pragma once
#include <cstddef>
#include <functional>
namespace gpui_kit::detail {
// Complete, one-based tree. Callers handle the end sentinel before traversal.
template <class Tree, class Height = std::identity>
double prefix_height(const Tree& tree, size_t index, Height height = {}) {
  double sum = 0;
  for (auto node = tree.size() / 2 + index; node > 1; node /= 2)
    if (node % 2)
      sum += std::invoke(height, tree[node - 1]);
  return sum;
}
// Leave y relative to the selected leaf.
template <class Tree, class Height = std::identity>
size_t locate_height(const Tree& tree, double& y, Height height = {}) {
  size_t node = 1;
  while (node < tree.size() / 2) {
    node *= 2;
    const double left = std::invoke(height, tree[node]);
    if (y >= left) {
      y -= left;
      ++node;
    }
  }
  return node - tree.size() / 2;
}
}  // namespace gpui_kit::detail
