#pragma once
#include <gpui_kit/controls.h>
#include <optional>
#include <utility>
#include <vector>

namespace gpui_kit {
struct Progress {
  std::optional<float> percent;
  std::string label;
  std::optional<unsigned> color = {};
  void paint(gpui::Scene&, Id track, Id indicator, Rect, const ThemeTokens&, Time elapsed = {}, bool rtl = false) const;
};

struct PageItem {
  enum class Kind { previous, page, more, next };
  Kind kind = Kind::page;
  size_t first = 0;
  size_t end = 0;  // Exclusive for more. Zero first means unavailable navigation.
  bool operator==(const PageItem&) const = default;
};

// Controlled pagination. Requests leave the selection with the owner.
class Pagination {
  size_t total_, current_;
  size_t visible = default_visible;
  bool disabled = false;
  bool compact = false;
  std::function<void(size_t)> changed;

 public:
  static constexpr size_t default_visible = 5;
  explicit Pagination(size_t current, size_t total);
  size_t current() const { return current_; }
  size_t total() const { return total_; }
  void visible_pages(size_t count) { visible = count; }
  void set_disabled(bool value) { disabled = value; }
  bool disabled_state() const { return disabled; }
  void set_compact(bool value) { compact = value; }
  void on_change(std::function<void(size_t)> callback) { changed = std::move(callback); }
  std::vector<PageItem> items() const;
  std::vector<size_t> menu_pages(PageItem) const;
  bool request(size_t) const;
  gpui::Element present(PageItem, Id, Rect, const ThemeTokens&, bool rtl = false) const;
};
}  // namespace gpui_kit
