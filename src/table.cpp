#include <gpui_kit/data.h>
#include "composition_internal.h"
#include <numeric>
namespace gpui_kit {
using namespace composition;
namespace {
constexpr float grip = 6;
}
void Table::measure() {
  edges = {0};
  for (auto i : order)
    edges.push_back(edges.back() + columns[i].width);
  headers.clear();
}
void Table::reset(std::vector<Column> cols, std::vector<TableRow> data) {
  std::unordered_set<Id> ids;
  for (auto& c : cols)
    if (!c.id || !ids.insert(c.id).second || !std::isfinite(c.width) || c.width <= 0)
      throw std::invalid_argument("table column");
  for (auto& r : data)
    if (!r.id || !ids.insert(r.id).second || r.cells.size() != cols.size())
      throw std::invalid_argument("table row");
  columns = std::move(cols);
  records = std::move(data);
  order.resize(columns.size());
  std::iota(order.begin(), order.end(), size_t{});
  fixed = size_t(std::stable_partition(order.begin(),
                                       order.end(),
                                       [&](size_t i) {
                                         return columns[i].fixed;
                                       }) -
                 order.begin());
  measure();
  hits.clear();
  resizing = selected_col = pending_col = 0;
  std::erase_if(sorts, [&](auto key) {
    auto it = std::ranges::find(columns, key.id, &Column::id);
    return it == columns.end() || !it->sortable;
  });
  rebuild_rows();
}
void Table::rebuild_rows() {
  std::vector<std::pair<size_t, bool>> keys;
  for (auto sort : sorts)
    keys.emplace_back(size_t(std::ranges::find(columns, sort.id, &Column::id) - columns.begin()), sort.descending);
  if (!keys.empty())
    std::stable_sort(
        records.begin() + std::ptrdiff_t(std::min(frozen_rows, records.size())), records.end(), [&](auto& a, auto& b) {
          for (auto [i, desc] : keys)
            if (a.cells[i] != b.cells[i])
              return desc ? a.cells[i] > b.cells[i] : a.cells[i] < b.cells[i];
          return false;
        });
  ListSection section{};
  for (auto& record : records) {
    std::string text;
    for (auto& cell : record.cells) {
      if (!text.empty())
        text += " ";
      text += cell;
    }
    section.items.push_back({record.id, std::move(text), record.disabled});
  }
  std::vector<ListSection> data;
  data.push_back(std::move(section));
  List::reset(std::move(data));
}
bool Table::sort(Id id, bool additive) {
  auto col = std::ranges::find(columns, id, &Column::id);
  if (col == columns.end() || !col->sortable)
    return false;
  auto it = std::ranges::find(sorts, id, &ColumnSort::id);
  bool desc = it != sorts.end() && !it->descending;
  if (!additive)
    sorts = {{id, desc}};
  else if (it == sorts.end())
    sorts.push_back({id});
  else
    it->descending = desc;
  rebuild_rows();
  return true;
}
void Table::move_column(Id id, size_t index) {
  auto it = std::ranges::find_if(order, [&](size_t i) {
    return columns[i].id == id;
  });
  if (it == order.end() || index >= order.size() || columns[*it].fixed != (index < fixed))
    throw std::invalid_argument("table position");
  auto value = *it;
  order.erase(it);
  order.insert(order.begin() + std::ptrdiff_t(index), value);
  measure();
}
bool Table::reveal_column(Id id) {
  auto it = std::ranges::find(columns, id, &Column::id);
  if (it == columns.end())
    return false;
  if (!it->fixed)
    pending_col = id;
  return true;
}
bool Table::handle(const Event& e, Id target) {
  if (disabled)
    return false;
  if (column_selection && is_binding_key(e) && (e.code == key_code::right || e.code == key_code::left)) {
    bool next = (e.code == key_code::right) != rtl;
    size_t i = next ? 0 : order.size();
    if (selected_col) {
      auto pos = std::ranges::find_if(order, [&](size_t j) {
        return columns[j].id == selected_col;
      });
      i = size_t(pos - order.begin()) + size_t(next);
    }
    while (next ? i < order.size() : i > 0) {
      auto& c = columns[order[next ? i++ : --i]];
      if (c.selectable) {
        selected_col = c.id;
        return reveal_column(c.id);
      }
    }
    return false;
  }
  if (resizing) {
    auto& c = *std::ranges::find(columns, resizing, &Column::id);
    if (e.kind == Kind::move) {
      c.width = std::max(row, initial + (rtl ? -1.f : 1.f) * (e.x - origin));
      measure();
      return true;
    }
    if (e.kind == Kind::cancel) {
      c.width = initial;
      measure();
    }
    if (e.kind == Kind::up || e.kind == Kind::cancel) {
      resizing = 0;
      return true;
    }
  }
  if (e.kind == Kind::wheel && (e.shift || e.x != 0)) {
    auto d = -(e.shift ? e.y : e.x) * row;
    return horizontal.wheel(d) != d;
  }
  if (headers.contains(target)) {
    auto& col = *std::ranges::find(columns, target, &Column::id);
    auto r = headers.at(target);
    if (e.kind == Kind::down && col.resizable && std::abs(e.x - (rtl ? r.x : r.right())) <= grip) {
      resizing = target;
      origin = e.x;
      initial = col.width;
      return true;
    }
    if (is_activation(e))
      return sort(target, e.shift);
  }
  if (hits.contains(target)) {
    auto [record, col] = hits.at(target);
    if (column_selection && is_direct_activation(e)) {
      if (!std::ranges::find(columns, col, &Column::id)->selectable || item(record).disabled)
        return false;
      selected_col = col;
    }
    target = record;
  }
  if (is_binding_key(e) && !e.shift &&
      (e.code == key_code::up || e.code == key_code::down || e.code == key_code::home || e.code == key_code::end)) {
    if (!List::handle(e, target))
      return false;
    return choose(cursor(), e, false);
  }
  return List::handle(e, target);
}
void Table::paint(Scene& s, Id root, Rect box, const ThemeTokens& t, Id focus) {
  if (edges.empty())
    measure();
  headers.clear();
  hits.clear();
  auto body = box;
  body.y += row;
  body.h = std::max(0.f, box.h - row);
  auto start = s.nodes.size();
  List::paint(s, root, body, t, focus_ring ? focus : 0, Role::table);
  auto& table = s.nodes[start];
  table.bounds = box;
  table.aria_row_count(int(matched_count() + 1)).aria_column_count(int(order.size()));
  if (!caption.empty())
    table.accessibleName = caption;
  const auto end = s.nodes.size();
  const float pinned = edges[fixed];
  horizontal.resize(edges.back() - pinned, std::max(0.f, box.w - pinned));
  if (pending_col && box.w > pinned) {
    auto it = std::ranges::find_if(order, [&](size_t i) {
      return columns[i].id == pending_col;
    });
    auto index = size_t(it - order.begin());
    horizontal.show(edges[index] - pinned, edges[index + 1] - pinned);
    pending_col = 0;
  }
  auto offset = float(horizontal.offset());
  auto first = size_t(std::upper_bound(edges.begin(), edges.end(), offset + pinned) - edges.begin() - 1);
  auto scroll_mask = axis(box, pinned, std::max(0.f, box.w - pinned), false, rtl);
  auto cells = [&](Rect line, Id parent, size_t number, const TableRow* record, Rect mask) {
    for (size_t i = 0; i < order.size();) {
      if (i == fixed)
        i = first;
      if (i >= order.size())
        break;
      auto& c = columns[order[i]];
      auto left = edges[i] - (i < fixed ? 0 : offset);
      if (left >= box.w)
        break;
      auto area = axis(line, left, c.width, false, rtl);
      auto limit = i < fixed ? mask : mask.intersect(scroll_mask);
      auto id = c.id;
      std::string text;
      if (record) {
        text = record->cells[order[i]];
        id = cell_id ? cell_id(parent, c.id) : 0;
        if (id)
          hits.emplace(id, std::pair{parent, c.id});
      } else {
        headers.emplace(c.id, area);
        text = c.group.empty() ? c.label : c.group + " / " + c.label;
        auto key = std::ranges::find(sorts, c.id, &ColumnSort::id);
        if (key != sorts.end())
          text += (key->descending ? " v" : " ^") + std::to_string(key - sorts.begin() + 1);
      }
      auto node = label(id, area, t, std::move(text), record ? Role::cell : Role::button);
      node.parent = parent;
      if (record && column_selection && id) {
        node.hitTest = !disabled && !record->disabled;
        node.aria_selected(selected_col == c.id);
        if (selected_col == c.id) {
          node.borderWidth = 1;
          node.borderColor = t.accent;
        }
      }
      node.clip = limit;
      node.aria_row_index(int(number)).aria_column_index(int(i + 1));
      if (!record) {
        node.hitTest = node.tabStop = node.focusable = !disabled;
        node.fillOpacity = 1;
        node.color = t.background;
        node.bold = true;
        node.aria_disabled(disabled);
      }
      s.add(std::move(node));
      ++i;
    }
  };
  cells({box.x, box.y, box.w, row}, root, 1, nullptr, box);
  float bottom = body.y;
  for (auto i = start + 1; i < end; ++i) {
    auto& n = s.nodes[i];
    if (n.role != Role::row)
      continue;
    auto index = path(n.id).row;
    auto number = size_t(n.setPosition) + 1;
    n.text.clear();
    n.aria_row_index(int(number));
    if (striped && number % 2 && !n.selected.value_or(false))
      n.color = t.background;
    bottom = std::max(bottom, n.bounds.bottom());
    cells(n.bounds, n.id, number, &records[index], n.clip.value_or(body));
  }
  if (striped && matched_count() && !loading) {
    bool stripe = matched_count() % 2;
    for (float y = bottom; y < body.bottom(); y += row) {
      if (stripe) {
        auto filler = label(0, {box.x, y, box.w, std::min(row, body.bottom() - y)}, t, "");
        filler.fillOpacity = 1;
        filler.color = t.background;
        s.add(std::move(filler));
      }
      stripe = !stripe;
    }
  }
}
}  // namespace gpui_kit
