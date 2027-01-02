#pragma once
#include <gpui_kit/composition.h>
#include <gpui_kit/scroll.h>

namespace gpui_kit {
struct IndexPath {
  size_t section{}, row{}, column{};
  bool operator==(const IndexPath&) const = default;
  std::string element_id() const;
};
struct AutoScroll {
  float delta{};
  void update(float y, Rect bounds);
  void stop() { delta = 0; }
};
struct ScrollSurface {
  Scrollbar x, y;
  bool horizontal_only = false, bounce = false, reduced_motion = false;
  float stretch{};
  Id reveal_focus{};
  bool returning{};
  void resize(Rect content, Rect viewport);
  void reveal(Rect local);
  gpui::Point wheel(float dx, float dy, bool precise = false);
  bool advance(std::chrono::milliseconds);
  bool handle(const gpui::Event&, Id first, Id target, Rect box);
  void paint(gpui::Scene&, Id first, Rect box, Rect content, const ThemeTokens&, const Content&, bool rtl = false);
};
struct VisibleRange {
  size_t first{}, end{};
  bool operator==(const VisibleRange&) const = default;
};
class VirtualList {
  std::vector<double> edges{0};
  std::unordered_map<Id, size_t> positions;
  std::vector<Id> keys;
  double spacing{}, viewport{};
  Scrollbar bar;
  Id pending{};

 public:
  void reset(std::span<const Row>, double gap = 0, double scale = 1);
  void resize(double);
  double offset() const { return bar.offset(); }
  double extent() const { return keys.empty() ? 0 : edges.back() - spacing; }
  double start(size_t i) const { return edges.at(i) - offset(); }
  double length(size_t i) const { return edges.at(i + 1) - edges.at(i) - spacing; }
  bool reveal(Id);
  double wheel(double d);
  Scrollbar& scrollbar() { return bar; }
  VisibleRange visible() const;
  using Renderer = std::function<void(gpui::Scene&, Id, Rect, const ThemeTokens&)>;
  void paint(gpui::Scene&, Rect, const ThemeTokens&, const Renderer&, bool horizontal = false, bool rtl = false);
};
struct ListItem {
  Id id{};
  std::string label;
  bool disabled = false;
  double height = composition_defaults::row;
  Content content = {};
  bool hidden = false;
};
struct ListSection {
  std::string heading;
  std::vector<ListItem> items;
  std::string footer = {};
};
struct ListOptions {
  std::string name = "Items";
  Id scrollbar_id{};
  bool multiple = false, disabled = false, loading = false, rtl = false, hold_height = false;
  std::function<void(std::vector<Id>)> changed;
  std::function<void(Id)> confirmed, context;
  std::function<bool(const std::vector<Id>&)> will_change;
};
class List : public ListOptions {
  std::vector<ListSection> sections;
  std::unordered_map<Id, IndexPath> paths;
  std::unordered_map<Id, size_t> positions;
  std::vector<Id> rows, values;
  std::vector<size_t> numbers;
  std::unordered_map<Id, std::string> chrome;
  VirtualList layout;
  std::string query;
  Id current{}, anchor{}, secondary{};
  size_t count{};

  double held{};
  Rect viewport{};
  bool commit(std::vector<Id>, Id);
  void rebuild();

 protected:
  Id at_row(size_t index) const { return sections.front().items.at(index).id; }
  bool owns(Id id) const { return positions.contains(id); }
  void clear_cursor() { current = anchor = 0; }
  size_t pinned_count() const;
  virtual size_t frozen() const { return 0; }
  bool choose(Id, const gpui::Event&, bool confirm);
  virtual void accepted() {}
  virtual void decorate(gpui::Element&, Id) const {}

 public:
  List() = default;
  List(const List&) = delete;
  List& operator=(const List&) = delete;
  List(List&&) = delete;
  List& operator=(List&&) = delete;
  virtual ~List() = default;
  void reset(std::vector<ListSection>);
  void filter(std::string_view);
  void set_selected(std::span<const Id>);
  const auto& selected() const { return values; }
  const ListItem& item(Id) const;
  IndexPath path(Id id) const { return paths.at(id); }
  Id cursor() const { return current; }
  size_t matched_count() const { return count; }
  bool reveal(Id);
  bool handle(const gpui::Event&, Id target);
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, Id focus = 0, gpui::Role role = gpui::Role::list);
};
class SearchableList : public List {
  Input editor;
  Rect field{};

 public:
  explicit SearchableList(gpui::TextSystem&);
  void set_query(std::string);
  std::string_view query() const;
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&, Id focus = 0);
};
class Combobox : public SearchableList {
  bool showing{}, pending{};
  void accepted() override {
    if (!multiple)
      dismiss();
  }

 public:
  using SearchableList::SearchableList;
  bool expanded() const { return showing; }
  bool open();
  bool dismiss();
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(gpui::Scene&, Id first, Rect, Rect viewport, const ThemeTokens&, Id focus = 0);
};
using SearchableSelect = Combobox;
struct TreeItem {
  ListItem item;
  std::vector<TreeItem> children = {};
  bool expanded = false, folder = false;
};
struct TreeOptions {
  std::function<void(Id, bool)> expansion_changed;
};
class Tree : public List, public TreeOptions {
  struct Entry {
    Id parent;
    int level;
    bool folder, open;
  };
  std::unordered_map<Id, Entry> nodes;
  std::vector<TreeItem> roots;
  void flatten();
  void decorate(gpui::Element&, Id) const override;

 public:
  void reset(std::vector<TreeItem>);
  bool expand(Id, bool);
  bool expanded(Id id) const { return nodes.at(id).open; }
  bool reveal(Id);
  void set_selected(std::span<const Id>);
  bool handle(const gpui::Event&, Id target);
  void paint(gpui::Scene& s, Id id, Rect r, const ThemeTokens& t, Id focus = 0) {
    List::paint(s, id, r, t, focus, gpui::Role::tree);
  }
};
struct Column {
  Id id{};
  std::string label;
  float width = composition_defaults::text_width;
  bool fixed = false, sortable = true, resizable = true;
  std::string group = {};
  bool selectable = true;
};
struct TableRow {
  Id id{};
  std::vector<std::string> cells;
  bool disabled = false;
};
struct ColumnSort {
  Id id{};
  bool descending = false;
};
struct TableOptions {
  size_t frozen_rows{};
  bool striped = true, focus_ring = true, column_selection = false;
  std::string caption;
  std::function<Id(Id, Id)> cell_id;
};
class Table : public List, public TableOptions {
  std::vector<Column> columns;
  std::vector<TableRow> records;
  std::vector<size_t> order;
  std::vector<float> edges;
  size_t fixed{};
  std::unordered_map<Id, Rect> headers;
  std::unordered_map<Id, std::pair<Id, Id>> hits;
  Id selected_col{}, pending_col{};
  void measure();
  std::vector<ColumnSort> sorts;
  Scrollbar horizontal;
  Id resizing{};
  float origin{}, initial{};
  void rebuild_rows();
  size_t frozen() const override { return frozen_rows; }

 public:
  void reset(std::vector<Column>, std::vector<TableRow>);
  bool sort(Id, bool additive = false);
  const auto& sorting() const { return sorts; }
  void move_column(Id, size_t);
  bool reveal_column(Id);
  Id selected_column() const { return selected_col; }
  size_t column_at(size_t index) const { return order.at(index); }
  bool handle(const gpui::Event&, Id target);
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, Id focus = 0);
};
using DataTable = Table;
struct GridArea {
  Id id{};
  int col{}, row{}, col_span = 1, row_span = 1;
  int min_col_span = 1, min_row_span = 1, max_col_span = 0, max_row_span = 0;
  bool locked = false;
  bool operator==(const GridArea&) const = default;
};
struct GridItem {
  GridArea area;
  std::string label;
  Content content = {};
};
enum class Compaction { none, vertical, horizontal };
struct GridOptions {
  Compaction compact = Compaction::vertical;
  bool prevent_collision = false, rtl = false, disabled = false;
  float gap = controls_defaults::spacing, row_height = composition_defaults::row;
  std::function<void(std::vector<GridArea>)> changed;
  std::function<void(Id)> selected;
};
class GridLayout : public GridOptions {
  int columns = 1;
  std::vector<GridItem> items;
  std::vector<GridArea> areas, preview;
  Id active{}, drag{};
  bool sizing{}, stacked{};
  float step{}, x{}, y{};
  Rect frame{};
  std::vector<GridArea> propose(Id, int, int, bool) const;
  bool apply(std::vector<GridArea>);

 public:
  void reset(int, std::vector<GridItem>);
  const auto& layout() const { return areas; }
  std::vector<GridArea> reflow(int) const;
  bool move(Id, int dx, int dy);
  bool resize(Id, int dw, int dh);
  bool handle(const gpui::Event&, Id target);
  void paint(gpui::Scene&, Id, Rect, const ThemeTokens&, int display_columns = 0);
};
}  // namespace gpui_kit
