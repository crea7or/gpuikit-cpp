#include "require.h"
#include <gpui_kit/indicators.h>
#include <limits>
#include <memory>

namespace {
using namespace gpui_kit;
using Kind = PageItem::Kind;
constexpr size_t many = 10000;
constexpr size_t last = 10;
constexpr size_t visible_pages = 7;
constexpr size_t selected = 5;
constexpr size_t range_end = 8;
constexpr Rect bounds{0, 0, 100, 8};
// gpui-base 1.1.0 pagination.rs: controlled boundaries, item ranges and change validation.
void pages(const ThemeTokens& theme) {
  Pagination empty(0, 0);
  REQUIRE(empty.total() == 1 && empty.current() == 1);
  REQUIRE(empty.items() == std::vector<PageItem>{{Kind::previous, 0}, {Kind::next, 0}});
  Pagination p(selected, last);
  p.visible_pages(visible_pages);
  auto items = p.items();
  REQUIRE(items == std::vector<PageItem>{{Kind::previous, 4},
                                         {Kind::page, 1},
                                         {Kind::more, 2, 3},
                                         {Kind::page, 3},
                                         {Kind::page, 4},
                                         {Kind::page, 5},
                                         {Kind::page, 6},
                                         {Kind::page, 7},
                                         {Kind::more, 8, last},
                                         {Kind::page, last},
                                         {Kind::next, 6}});
  REQUIRE(p.present(items[selected], 1, bounds, theme).selected == true);
  REQUIRE(p.present(items[2], 2, bounds, theme).accessibleName == "More pages");
  REQUIRE(p.present(items.front(), 3, bounds, theme, true).text == p.present(items.back(), 4, bounds, theme).text);
  REQUIRE(p.present(items.front(), 3, bounds, theme).accessibleName == "Previous page");
  REQUIRE(p.present(items.back(), 4, bounds, theme).accessibleName == "Next page");
  REQUIRE(!p.request(4));
  size_t requested = 0;
  p.on_change([&](size_t page) {
    requested = page;
  });
  REQUIRE(!p.request(0) && !p.request(last + 1) && !p.request(p.current()) && !requested);
  REQUIRE(p.request(4) && requested == 4 && p.current() == selected);
  p.set_disabled(true);
  REQUIRE(!p.request(2) && requested == 4 && p.menu_pages(items[2]).empty());
  REQUIRE(!p.present(items[1], 1, bounds, theme).hitTest);
  p.set_compact(true);
  REQUIRE(p.items() == empty.items());
  Pagination end(many, last);
  REQUIRE(end.current() == last && end.items().front().first == last - 1 && !end.items().back().first);
  REQUIRE(Pagination(1, 2).items().size() == 4);
  auto owner = std::make_unique<Pagination>(1, 2);
  owner->on_change([&](size_t) {
    owner.reset();
  });
  REQUIRE(owner->request(2) && !owner);
}
// gpui-component 1.1.0 pagination.rs: test_ellipsis_menu_pages.
void gaps() {
  constexpr size_t limit = 100;
  Pagination p(1, many);
  REQUIRE(p.menu_pages({Kind::more, 2, range_end}) == std::vector<size_t>{2, 3, 4, 5, 6, 7});
  auto ahead = p.menu_pages({Kind::more, 4, many});
  REQUIRE(ahead.size() == limit && ahead.front() == 4 && ahead.back() == limit + 3);
  Pagination end(many, many);
  auto behind = end.menu_pages({Kind::more, 2, many - 3});
  REQUIRE(behind.size() == limit && behind.front() == many - 3 - limit && behind.back() == many - 4);
  REQUIRE(p.menu_pages({Kind::next, 2}).empty() && p.menu_pages({Kind::more, 0, 1}).empty());
  REQUIRE(p.menu_pages({Kind::more, 3, 2}).empty() && p.menu_pages({Kind::more, 2, many + 1}).empty());
  constexpr auto maximum = std::numeric_limits<size_t>::max();
  Pagination huge(maximum, maximum);
  huge.visible_pages(0);
  REQUIRE(huge.items().size() == 7 && huge.items().back().first == 0);
  // Numeric buttons and half-open gaps partition the entire range exactly once.
  for (size_t n = 2; n <= limit; ++n)
    for (size_t current = 1; current <= n; ++current) {
      Pagination page(current, n);
      page.visible_pages(visible_pages);
      size_t next = 1;
      for (auto item : page.items()) {
        if (item.kind == Kind::previous || item.kind == Kind::next)
          continue;
        REQUIRE(item.first == next);
        next = item.kind == Kind::page ? next + 1 : item.end;
      }
      REQUIRE(next == n + 1);
    }
}
// gpui-base 1.1.0 progress.rs: numeric projection and indeterminate semantics.
void progress(ThemeTokens theme) {
  constexpr auto inf = std::numeric_limits<float>::infinity();
  constexpr auto nan = std::numeric_limits<float>::quiet_NaN();
  constexpr float maximum = 100;
  for (auto [value, expected] : {std::pair{nan, 0.f}, {-inf, 0.f}, {inf, maximum}, {maximum / 4, maximum / 4}}) {
    gpui::Scene scene;
    Progress{value, "Upload"}.paint(scene, 1, 2, bounds, theme, {}, true);
    const auto& track = scene.nodes.front();
    REQUIRE(track.accessibleName == "Upload" && track.role == gpui::Role::progress);
    REQUIRE(track.range && track.range->readOnly && track.range->value == expected && track.range->maximum == maximum &&
            track.range->minimum == 0);
    if (expected == 0)
      REQUIRE(scene.nodes.size() == 1);
    else
      REQUIRE(scene.nodes.back().bounds == Rect{maximum - expected, 0, expected, bounds.h});
  }
  const auto moving = [&](Time elapsed) {
    gpui::Scene scene;
    Progress{std::nullopt, "Loading"}.paint(scene, 1, 2, bounds, theme, elapsed);
    REQUIRE(!scene.nodes.front().range && scene.nodes.size() == 2);
    REQUIRE(!scene.nodes.back().hitTest && scene.nodes.back().parent == 1);
    return scene.nodes.back().bounds;
  };
  constexpr Time later{400};
  REQUIRE(moving({}).x < moving(later).x);
  theme.reduced_motion = true;
  REQUIRE(moving({}) == moving(later) && moving({}).x > 0);
}
}  // namespace
void indicators() {
  auto theme = Theme{}.snapshot();
  pages(*theme);
  gaps();
  progress(*theme);
}
