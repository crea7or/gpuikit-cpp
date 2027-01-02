#include "display_internal.h"
#include <algorithm>
#include <cmath>

namespace gpui_kit {
void Progress::paint(
    gpui::Scene& scene, Id track, Id indicator, Rect box, const ThemeTokens& theme, Time elapsed, bool rtl) const {
  constexpr float maximum = 100.f;
  constexpr float segment = .25f;
  constexpr Time period{1600};
  gpui::Element base{track, box, "", gpui::Role::progress, theme.muted};
  base.accessibleName = label;
  base.tabStop = base.hitTest = false;
  base.radius = theme.radius;
  float start = 0, width = segment;
  if (percent) {
    const float value = detail::percentage(*percent);
    width = value / maximum;
    gpui::AccessibleRange range{value, 0, maximum};
    range.readOnly = true;
    base.range = range;
  } else {
    const auto phase =
        static_cast<float>((std::max(elapsed, Time::zero()) % period).count()) / static_cast<float>(period.count());
    constexpr float center = .5f;
    start = (1 - segment) * (theme.reduced_motion ? center : 1 - std::abs(2 * phase - 1));
  }
  scene.add(std::move(base));
  if (width == 0)
    return;
  box.x += (rtl ? 1 - start - width : start) * box.w;
  box.w *= width;
  gpui::Element fill{indicator, box, "", gpui::Role::label, color.value_or(theme.accent)};
  fill.parent = track;
  fill.radius = theme.radius;
  fill.tabStop = fill.hitTest = false;
  scene.add(std::move(fill));
}

Pagination::Pagination(size_t current, size_t total)
    : total_(std::max<size_t>(1, total)), current_(std::clamp<size_t>(current, 1, total_)) {}
std::vector<PageItem> Pagination::items() const {
  using Kind = PageItem::Kind;
  std::vector<PageItem> out;
  out.push_back({Kind::previous, !disabled && current_ > 1 ? current_ - 1 : 0});
  if (!compact && total_ > 1) {
    const auto count = std::max(visible, default_visible);
    out.push_back({Kind::page, 1});
    size_t first = 2, last = total_ - 1;
    if (total_ > count) {
      // Match gpui-base pagination. Endpoints and overflow buttons are separate.
      const auto side = (count - 3) / 2;
      first = current_ <= side + 1 ? 2 : current_ >= total_ - side ? total_ - side - 1 : current_ - side;
      last = current_ >= total_ - side ? total_ - 1 : std::max(side + 2, current_ + side);
    }
    if (first > 2)
      out.push_back({Kind::more, 2, first});
    for (auto page = first; page <= last; ++page)
      out.push_back({Kind::page, page});
    if (last < total_ - 1)
      out.push_back({Kind::more, last + 1, total_});
    out.push_back({Kind::page, total_});
  }
  out.push_back({Kind::next, !disabled && current_ < total_ ? current_ + 1 : 0});
  return out;
}
std::vector<size_t> Pagination::menu_pages(PageItem item) const {
  constexpr size_t limit = 100;
  std::vector<size_t> pages;
  if (disabled || item.kind != PageItem::Kind::more || !item.first || item.end <= item.first || item.end > total_)
    return pages;
  const auto count = std::min(limit, item.end - item.first);
  const auto start = item.first > current_ ? item.first : item.end - count;
  pages.reserve(count);
  for (size_t i = 0; i < count; ++i)
    pages.push_back(start + i);
  return pages;
}
bool Pagination::request(size_t page) const {
  if (disabled || !page || page > total_ || page == current_ || !changed)
    return false;
  auto notify = changed;
  notify(page);
  return true;
}
gpui::Element Pagination::present(PageItem item, Id id, Rect bounds, const ThemeTokens& theme, bool rtl) const {
  using Kind = PageItem::Kind;
  const bool previous = item.kind == Kind::previous;
  const bool page = item.kind == Kind::page;
  const bool more = item.kind == Kind::more;
  using namespace std::string_literals;
  const auto text = page ? std::to_string(item.first) : more ? "…"s : previous != rtl ? "‹"s : "›"s;
  Button button{id, text, disabled || !item.first, page && item.first == current_};
  auto node = button.present(bounds, theme);
  if (!page)
    node.accessibleName = more ? "More pages" : previous ? "Previous page" : "Next page";
  return node;
}
}  // namespace gpui_kit
