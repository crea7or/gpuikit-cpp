#include <gpui_kit/data.h>
#include "composition_internal.h"
#include <numeric>
namespace gpui_kit {
using namespace composition;
namespace {
constexpr int limit = 1000000;
constexpr float handle_size = 10;
bool overlaps(GridArea a, GridArea b) {
  return a.col < b.col + b.col_span && b.col < a.col + a.col_span && a.row < b.row + b.row_span &&
         b.row < a.row + a.row_span;
}
void fit(GridArea& a, int cols) {
  auto size = [](int n, int low, int high, int bound) {
    low = std::clamp(low, 1, bound);
    return std::clamp(n, low, high > 0 ? std::clamp(high, low, bound) : bound);
  };
  a.col_span = size(a.col_span, a.min_col_span, a.max_col_span, cols);
  a.row_span = size(a.row_span, a.min_row_span, a.max_row_span, limit);
  a.col = std::clamp(a.col, 0, cols - a.col_span);
  a.row = std::clamp(a.row, 0, limit);
}
void normalize(std::vector<GridArea>& data, Compaction compact, Id moving = 0) {
  std::vector<size_t> order(data.size());
  std::iota(order.begin(), order.end(), size_t{});
  std::stable_sort(order.begin(), order.end(), [&](size_t i, size_t j) {
    auto rank = [&](GridArea a) {
      return std::tuple{!a.locked, a.id != moving, a.row, a.col};
    };
    return rank(data[i]) < rank(data[j]);
  });
  std::vector<GridArea> placed;
  for (auto i : order) {
    auto& a = data[i];
    for (;;) {
      auto hit = std::ranges::find_if(placed, [&](auto other) {
        return overlaps(a, other);
      });
      if (hit == placed.end())
        break;
      a.row = hit->row + hit->row_span;
      if (a.row > limit)
        throw std::length_error("grid height");
    }
    if (!a.locked && a.id != moving && compact != Compaction::none) {
      bool vertical = compact == Compaction::vertical;
      int leading = 0;
      for (auto p : placed) {
        auto test = a;
        if (vertical) {
          test.row = p.row;
          if (p.row < a.row && overlaps(test, p))
            leading = std::max(leading, p.row + p.row_span);
        } else {
          test.col = p.col;
          if (p.col < a.col && overlaps(test, p))
            leading = std::max(leading, p.col + p.col_span);
        }
      }
      if (vertical)
        a.row = leading;
      else
        a.col = leading;
    }
    placed.push_back(a);
  }
}
}  // namespace
void GridLayout::reset(int cols, std::vector<GridItem> next) {
  if (cols < 1 || cols > limit)
    throw std::invalid_argument("grid columns");
  std::unordered_set<Id> ids;
  std::vector<GridArea> result;
  for (auto& it : next) {
    auto a = it.area;
    if (!a.id || !ids.insert(a.id).second)
      throw std::invalid_argument("grid item");
    fit(a, cols);
    result.push_back(a);
  }
  normalize(result, compact);
  columns = cols;
  items = std::move(next);
  areas = std::move(result);
  drag = active = 0;
  preview.clear();
  stacked = false;
}
std::vector<GridArea> GridLayout::reflow(int cols) const {
  if (cols < 1 || cols > limit)
    throw std::invalid_argument("grid columns");
  auto result = areas;
  std::stable_sort(result.begin(), result.end(), [](auto a, auto b) {
    return std::tie(a.row, a.col) < std::tie(b.row, b.col);
  });
  int top = 0;
  for (auto& a : result) {
    a.col = 0;
    a.col_span = cols;
    a.row = top;
    top += a.row_span;
    if (top > limit)
      throw std::length_error("grid height");
  }
  return result;
}
std::vector<GridArea> GridLayout::propose(Id id, int dx, int dy, bool size) const {
  auto result = areas;
  auto it = std::ranges::find(result, id, &GridArea::id);
  if (it == result.end() || it->locked || stacked || disabled)
    return areas;
  (size ? it->col_span : it->col) += std::clamp(dx, -limit, limit);
  (size ? it->row_span : it->row) += std::clamp(dy, -limit, limit);
  if (size)
    it->col_span = std::min(it->col_span, columns - it->col);
  fit(*it, columns);
  for (auto& a : areas)
    if (a.id != id && (a.locked || prevent_collision) && overlaps(*it, a))
      return areas;
  normalize(result, compact, id);
  return result;
}
bool GridLayout::apply(std::vector<GridArea> next) {
  if (next == areas)
    return false;
  areas = std::move(next);
  if (auto fn = changed)
    fn(areas);
  return true;
}
bool GridLayout::move(Id id, int dx, int dy) {
  return apply(propose(id, dx, dy, false));
}
bool GridLayout::resize(Id id, int dx, int dy) {
  return apply(propose(id, dx, dy, true));
}
bool GridLayout::handle(const Event& e, Id target) {
  if (disabled || stacked)
    return false;
  if (drag) {
    if (e.kind == Kind::cancel || (is_binding_key(e) && e.code == key_code::escape)) {
      drag = 0;
      preview.clear();
      return true;
    }
    if (e.kind == Kind::move) {
      auto delta = [](float distance, float pitch) {
        return int(std::round(std::clamp(distance / pitch, -float(limit), float(limit))));
      };
      preview = propose(drag, delta(rtl ? x - e.x : e.x - x, step), delta(e.y - y, row_height + gap), sizing);
      return true;
    }
    if (e.kind == Kind::up) {
      drag = 0;
      if (!preview.empty())
        apply(std::exchange(preview, {}));
      return true;
    }
  }
  auto it = std::ranges::find(areas, target, &GridArea::id);
  if (it == areas.end())
    return false;
  if (e.kind == Kind::down) {
    if (!it->locked && step > 0) {
      drag = target;
      x = e.x;
      y = e.y;
      sizing = e.y >= frame.y + float(it->row + it->row_span) * (row_height + gap) - gap - handle_size &&
               (rtl ? frame.right() - x : x - frame.x) >= float(it->col + it->col_span) * step - gap - handle_size;
    }
    if (std::exchange(active, target) != target) {
      if (auto fn = selected)
        fn(target);
    }
    return true;
  }
  if (!is_binding_key(e))
    return false;
  auto dx = (int(e.code == key_code::right) - int(e.code == key_code::left)) * (rtl ? -1 : 1);
  auto dy = int(e.code == key_code::down) - int(e.code == key_code::up);
  if (!dx && !dy)
    return false;
  return apply(propose(target, dx, dy, e.shift));
}
void GridLayout::paint(Scene& s, Id root, Rect box, const ThemeTokens& t, int display) {
  if (!(row_height > 0 && gap >= 0))
    throw std::invalid_argument("grid metrics");
  frame = box;
  stacked = display > 0 && display != columns;
  if (stacked || disabled) {
    drag = 0;
    preview.clear();
  }
  auto copy = stacked ? reflow(display) : std::vector<GridArea>{};
  step = (box.w + gap) / float(stacked ? display : columns);
  group_node(s, root, box, t, "Grid");
  auto& data = stacked ? copy : preview.empty() ? areas : preview;
  for (auto& a : data) {
    auto& it = *std::ranges::find_if(items, [&](auto& entry) {
      return entry.area.id == a.id;
    });
    auto r = axis(box, float(a.col) * step, float(a.col_span) * step - gap, false, rtl);
    r.y += float(a.row) * (row_height + gap);
    r.h = float(a.row_span) * (row_height + gap) - gap;
    auto n = Button{a.id, it.label, disabled || stacked, active == a.id}.present(r, t);
    n.parent = root;
    n.clip = box;
    n.aria_row_index(a.row + 1).aria_column_index(a.col + 1);
    if (it.content)
      n.text.clear();
    s.add(std::move(n));
    slot(s, it.content, r.intersect(box), t, a.id, disabled);
  }
}
}  // namespace gpui_kit
