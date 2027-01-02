#include "branch_cases.h"
#include "../src/key_codes.h"
namespace {
using namespace cases;
using gpui::Scene;
constexpr Id base = 100, a = 10, b = 20, c = 30, d = 40, first = 200, second = 201, third = 202;
constexpr float column = 80, line = 36;
const Event click{Kind::activate}, down{Kind::down}, up{Kind::up};
auto& get(const Scene& s, Id id) {
  auto it = std::ranges::find(s.nodes, id, &gpui::Element::id);
  REQUIRE(it != s.nodes.end());
  return *it;
}
// gpui-base tree.rs and gpui-component tree.rs.
void trees(const ThemeTokens& t) {
  Tree tree;
  fails([&] {
    tree.reset({{{a, ""}}, {{a, ""}}});
  });
  int expansions = 0;
  tree.expansion_changed = [&](Id, bool) {
    ++expansions;
  };
  tree.reset({{{a, "A"}, {{{b, "B", true}}, {{c, "C"}}}}, {{d, "D"}, {}, false, true}});
  REQUIRE(!expansions && !tree.cursor() && tree.matched_count() == 2 && !tree.reveal(base));
  REQUIRE(!tree.handle(down, a) && tree.handle(key(key_code::down), base) && tree.selected().front() == a);
  REQUIRE(tree.handle(key(key_code::right), base) && tree.expanded(a) && expansions == 1);
  REQUIRE(tree.handle(key(key_code::right), base) && tree.cursor() == c);
  REQUIRE(!tree.handle(key(key_code::right), base));
  REQUIRE(tree.handle(key(key_code::left), base) && tree.cursor() == a);
  REQUIRE(tree.handle(key(key_code::left), base) && !tree.expanded(a));
  REQUIRE(!tree.expand(c, true) && !tree.expand(base, true) && !tree.expand(a, false));
  REQUIRE(tree.reveal(c) && tree.expanded(a) && tree.selected().front() == a);
  REQUIRE(tree.handle(click, a) && !tree.expanded(a));
  std::vector<Id> ids{b, c, d};
  tree.set_selected(ids);
  REQUIRE(tree.expanded(a) && tree.cursor() == c);
  tree.rtl = true;
  tree.multiple = true;
  auto ctrl = click;
  ctrl.control = true;
  REQUIRE(tree.handle(ctrl, a) && tree.expanded(a));
  tree.set_selected(ids);
  REQUIRE(tree.selected() == std::vector<Id>{c, d});
  Scene s;
  tree.paint(s, base, view, t, base);
  REQUIRE(get(s, c).ariaLevel == 2 && get(s, a).role == gpui::Role::treeItem);
  REQUIRE(tree.handle(click, d) && tree.expanded(d) && !tree.handle(key(key_code::left), base));
  REQUIRE(tree.handle(key(key_code::home), base) && tree.cursor() == a);
  REQUIRE(tree.handle(key(key_code::end), base) && tree.cursor() == d);
  REQUIRE(!tree.handle(key(key_code::down), base));
  REQUIRE(tree.handle(key(key_code::up), base) && tree.cursor() == c);
  REQUIRE(tree.handle(key(key_code::down, false, true), base) && tree.selected().size() == 2);
  REQUIRE(!tree.handle(click, b));
  tree.loading = true;
  REQUIRE(!tree.handle(click, a));
  tree.loading = false;
  tree.expansion_changed = {};
  tree.reset({{{a, "Empty", false}, {}, true, true}, {{b, "Next"}}});
  REQUIRE(tree.handle(click, a) && !tree.expanded(a));
  tree.paint(s, base, view, t);
  REQUIRE(tree.expand(a, true) && !tree.handle(key(key_code::left), base));
  REQUIRE(tree.handle(key(key_code::right), 0) && !tree.expanded(a));
  tree.reset({{{a, "None", true}, {}, false, true}});
  REQUIRE(!tree.expand(a, true));
  tree.disabled = true;
  REQUIRE(!tree.handle(click, a));
}
// gpui-base table.rs and gpui-component table/{state,data_table,stripe_fill}.rs.
void tables(const ThemeTokens& t) {
  Table table;
  std::vector<Column> cols{{first, "Name", column, true, false},
                           {second, "Rank", column},
                           {third, "Team", column, false, true, true, "Group"}};
  std::vector<TableRow> rows{{a, {"Z", "0", "0"}}, {b, {"B", "2", "1"}}, {c, {"C", "1", "1"}}, {d, {"D", "1", "2"}}};
  fails([&] {
    table.reset(cols, {{a, {}}});
  });
  fails([&] {
    table.reset({cols.front(), cols.front()}, {});
  });
  table.frozen_rows = 1;
  table.caption = "Test";
  table.reset(cols, rows);
  table.cell_id = [](Id id, Id col) {
    return id * base + col;
  };
  auto draw = [&](float w, float h) {
    Scene s;
    table.paint(s, base, {0, 0, w, h}, t, base);
    return s;
  };
  auto s = draw(column * 2, line * 3);
  REQUIRE(get(s, base).ariaRowCount == 5 && get(s, base).ariaColumnCount == 3);
  REQUIRE(get(s, a * base + second).ariaColumnIndex == 2 && get(s, a).ariaRowIndex == 2);
  REQUIRE(std::ranges::find(s.nodes, third, &gpui::Element::id) == s.nodes.end());
  REQUIRE(table.handle(click, b * base + second) && table.selected().front() == b);
  REQUIRE(!table.sort(first) && !table.sort(base) && table.handle(click, second));
  table.move_column(second, 2);
  REQUIRE(table.column_at(2) == 1 && table.sort(third, true) && table.sorting().front().id == second);
  REQUIRE(table.path(c).row == 1 && table.path(a).row == 0);
  REQUIRE(table.sort(third, true) && table.path(d).row == 1);
  fails([&] {
    table.move_column(first, 1);
  });
  fails([&] {
    table.move_column(base, 1);
  });
  REQUIRE(table.reveal(b));
  s = draw(column * 2, line * 3);
  REQUIRE(get(s, a).bounds.y == line && get(s, b).bounds.y == line * 2);
  REQUIRE(table.handle({Kind::wheel, -1, 0}, base));
  s = draw(column * 2, line * 3);
  REQUIRE(get(s, second).clip->x == column);
  REQUIRE(table.handle({Kind::down, column, 1}, first));
  REQUIRE(table.handle({Kind::move, column * 2, 1}, first));
  REQUIRE(get(draw(view.w, view.h), first).bounds.w == column * 2);
  REQUIRE(table.handle({Kind::cancel}, first));
  REQUIRE(get(draw(view.w, view.h), first).bounds.w == column);
  REQUIRE(table.handle({Kind::down, column, 1}, first) && table.handle(up, first));
  table.reset(cols, rows);
  table.filter("B");
  s = draw(view.w, view.h);
  REQUIRE(s.nodes.back().bounds.bottom() <= view.h);
  table.column_selection = true;
  cols[1].selectable = false;
  table.filter("");
  table.reset(cols, rows);
  REQUIRE(!table.reveal_column(base) && table.reveal_column(third));
  s = draw(column * 2, line * 3);
  REQUIRE(get(s, third).bounds.x == column);
  REQUIRE(table.handle(key(key_code::right), base) && table.selected_column() == first);
  REQUIRE(table.handle(key(key_code::right), base) && table.selected_column() == third);
  REQUIRE(!table.handle(key(key_code::right), base));
  REQUIRE(table.handle(key(key_code::left), base) && table.selected_column() == first);
  s = draw(view.w, view.h);
  REQUIRE(!table.handle(click, a * base + second));
  REQUIRE(table.handle(click, a * base + third) && table.selected_column() == third);
  REQUIRE(table.handle(key(key_code::end), base) && table.selected().front() == b);
  REQUIRE(!table.handle(key(key_code::down), base));
  REQUIRE(table.handle(key(key_code::home), base) && table.cursor() == a);
  REQUIRE(table.handle(key(key_code::down), base) && table.handle(key(key_code::up), base));
  REQUIRE(table.handle(key(key_code::down, false, true), base));
  REQUIRE(table.sort(third, true) && !table.sorting().back().descending);
  cols[1].sortable = false;
  cols.pop_back();
  table.reset(cols, {{a, {"A", "1"}, true}, {b, {"B", "1"}}});
  REQUIRE(table.sorting().empty());
  table.focus_ring = table.striped = false;
  table.rtl = true;
  s = draw(view.w, view.h);
  REQUIRE(!table.handle(click, a * base + first));
  REQUIRE(!table.handle(down, b * base + second));
  REQUIRE(!table.handle(down, first));
  REQUIRE(table.handle({Kind::down, view.w - column, 1}, first));
  REQUIRE(table.handle({Kind::move, view.w - column * 2, 1}, first));
  REQUIRE(table.handle(up, first));
  table.cell_id = {};
  REQUIRE(table.reveal_column(second));
  draw(column, line);
  draw(view.w, view.h);
  Event wheel{Kind::wheel, 0, -1};
  wheel.shift = true;
  REQUIRE(!table.handle(wheel, base));
  REQUIRE(!table.handle({Kind::wheel, 0, 1}, base));
  fails([&] {
    table.move_column(first, cols.size());
  });
  fails([&] {
    table.reset({{0, "invalid"}}, {});
  });
  fails([&] {
    table.reset({{a, "invalid", 0}}, {});
  });
  fails([&] {
    table.reset({{a, "invalid", float(inf)}}, {});
  });
  fails([&] {
    table.reset({}, {{0, {}}});
  });
  fails([&] {
    table.reset({}, {{a, {}}, {a, {}}});
  });
  Table empty;
  Scene blank;
  empty.paint(blank, base, view, t);
  REQUIRE(!empty.handle(key(key_code::down), base) && !empty.cursor());
  empty.reset({{a, "Equal"}}, {{b, {"same"}}, {c, {"same"}}});
  REQUIRE(empty.sort(a) && empty.path(c).row == 1);
  empty.loading = true;
  empty.paint(blank, base, view, t);
  empty.loading = false;
  empty.paint(blank, base, {0, 0, 0, line * 2}, t);
  table.disabled = true;
  REQUIRE(!table.handle(click, first));
}
// gpui-base grid_layout/{layout,state,grid_layout}.rs.
void grids(const ThemeTokens& t) {
  GridLayout grid;
  fails([&] {
    grid.reset(0, {});
  });
  fails([&] {
    grid.reset(1, {{{a}, ""}, {{a}, ""}});
  });
  fails([&] {
    grid.reflow(0);
  });
  grid.reset(2, {{{a, 0, 2}, "Left"}, {{b, 1, 2}, "Right"}, {{c, 0, 4, 2, 1, 1, 1, 0, 0, true}, "Locked"}});
  REQUIRE(grid.layout()[0].row == 0 && grid.layout()[1].row == 0);
  auto copy = grid.reflow(1);
  REQUIRE(copy[1].row == 1 && grid.layout()[1].row == 0);
  int changes = 0, selections = 0;
  grid.changed = [&](auto areas) {
    ++changes;
    REQUIRE(areas == grid.layout());
  };
  grid.selected = [&](Id) {
    ++selections;
  };
  REQUIRE(!grid.move(c, 1, 1) && !grid.move(base, 1, 1) && !grid.move(a, 0, 4));
  grid.prevent_collision = true;
  REQUIRE(!grid.move(a, 1, 0));
  grid.prevent_collision = false;
  REQUIRE(grid.move(a, 1, 0) && grid.layout()[1].row == 1);
  REQUIRE(grid.move(b, 0, -1) && grid.layout()[0].row == 1);
  REQUIRE(!grid.resize(b, 2, 0) && grid.resize(b, 0, 1));
  REQUIRE(changes == 3);
  grid.compact = Compaction::horizontal;
  grid.reset(2, {{{a, 1, 0}, "A"}, {{b, 1, 0}, "B"}});
  REQUIRE(grid.layout()[0].col == 0 && grid.layout()[1].col == 1);
  grid.gap = 0;
  grid.row_height = line;
  auto draw = [&](int n = 0) {
    Scene s;
    grid.paint(s, base, {0, 0, column * 2, line * 3}, t, n);
    return s;
  };
  draw(1);
  REQUIRE(!grid.handle(down, a) && !grid.move(a, 0, 1));
  draw();
  REQUIRE(grid.handle(down, a) && grid.handle({Kind::move, 0, line}, a));
  REQUIRE(get(draw(), a).bounds.y == line && grid.layout()[0].row == 0);
  REQUIRE(grid.handle(key(key_code::escape), a) && get(draw(), a).bounds.y == 0);
  REQUIRE(grid.handle(down, a) && grid.handle({Kind::move, 0, line}, a) && grid.handle(up, a));
  REQUIRE(grid.layout()[0].row == 1 && selections == 1);
  REQUIRE(grid.handle({Kind::down, column, line * 2}, a) && grid.handle({Kind::move, column * 2, line * 2}, a) &&
          grid.handle(up, a));
  REQUIRE(grid.layout()[0].col_span == 2);
  REQUIRE(grid.handle(key(key_code::left, false, true), a) && grid.handle(key(key_code::right), a));
  REQUIRE(!grid.handle(key(key_code::tab), a) && !grid.handle(up, a) && !grid.handle(down, base));
  grid.compact = Compaction::none;
  grid.reset(2, {{{a}, "A"}, {{b}, "B"}});
  REQUIRE(grid.layout()[1].row == 1);
  GridLayout bounded;
  constexpr int maximum = 1000000;
  fails([&] {
    bounded.reset(maximum + 1, {});
  });
  fails([&] {
    bounded.reset(2, {{{0}, ""}});
  });
  fails([&] {
    bounded.reflow(maximum + 1);
  });
  fails<std::length_error>([&] {
    bounded.reset(1, {{{a, 0, 0, 1, maximum}, "A"}, {{b}, "B"}, {{c}, "C"}});
  });
  bounded.reset(2, {{{a, 0, 0, 1, maximum}, "A"}, {{b, 1, 0}, "B"}});
  fails<std::length_error>([&] {
    bounded.reflow(1);
  });
  bounded.rtl = true;
  bounded.reset(2,
                {{{a, 0, 0, 1, 1, 1, 1, 1, 1},
                  "A",
                  [](auto& scene, Rect area, auto& theme) {
                    scene.add(Button{c, "Child"}.present(area, theme));
                  }},
                 {{b, 1, 0, 1, 1, 1, 1, 0, 0, true}, "B"}});
  REQUIRE(!bounded.resize(a, 1, 1));
  REQUIRE(bounded.handle(down, b) && bounded.handle(down, a));
  Scene child;
  bounded.paint(child, base, view, t);
  REQUIRE(get(child, c).parent == a);
  REQUIRE(bounded.handle({Kind::down, view.w / 2, line}, a) && bounded.handle({Kind::move, 0, line}, a) &&
          bounded.handle({Kind::cancel}, a));
  REQUIRE(bounded.handle(down, a) && bounded.handle(up, a));
  REQUIRE(bounded.handle(key(key_code::down), a) && bounded.layout().front().row == 1);
  bounded.disabled = true;
  bounded.paint(child, base, view, t, 2);
  REQUIRE(!bounded.handle(down, a) && !bounded.move(a, 1, 0));
  bounded.row_height = 0;
  fails([&] {
    bounded.paint(child, base, view, t);
  });
  grid.gap = -1;
  fails([&] {
    draw();
  });
}
}  // namespace
void data_views() {
  auto t = Theme{}.snapshot();
  trees(*t);
  tables(*t);
  grids(*t);
}
