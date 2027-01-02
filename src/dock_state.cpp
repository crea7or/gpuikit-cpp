#include "dock_internal.h"
#include <iomanip>
#include <sstream>
namespace gpui_kit {
namespace {
constexpr size_t limit = 65536, depth_limit = 64, byte_limit = 16 * 1024 * 1024;
constexpr auto signature = "GPUI-Kit-Dock-1";
void require_state(bool ok) {
  if (!ok)
    throw std::invalid_argument("invalid dock layout");
}
struct Budget {
  size_t entries = limit;
  std::set<Id> keys;
  void take(Id id) {
    require_state(entries && id && id <= docking::max_key && keys.insert(id).second);
    --entries;
  }
};
void check_size(float value) {
  require_state(std::isfinite(value) && value >= 0);
}
void write_node(std::ostream& out, const PaneNode& n, Budget& budget, size_t depth) {
  require_state(depth <= depth_limit && (n.tabs.empty() || n.children.empty()));
  budget.take(n.id);
  check_size(n.size);
  out << n.id << ' ' << n.size << ' ' << (n.axis == SplitAxis::vertical) << ' ' << n.active << ' ' << n.tabs.size()
      << ' ' << n.children.size() << '\n';
  for (auto& p : n.tabs) {
    budget.take(p.id);
    out << p.id << ' ' << std::quoted(p.type) << ' ' << std::quoted(p.title) << ' ' << std::quoted(p.payload) << ' '
        << p.hidden << ' ' << p.closable << ' ' << p.zoomable << ' ' << p.title_bar << '\n';
  }
  for (auto& child : n.children)
    write_node(out, child, budget, depth + 1);
}
PaneNode read_node(std::istream& in, Budget& budget, size_t depth) {
  PaneNode n;
  bool vertical{};
  size_t tabs{}, children{};
  require_state(depth <= depth_limit && bool(in >> n.id >> n.size >> vertical >> n.active >> tabs >> children));
  budget.take(n.id);
  check_size(n.size);
  require_state((!tabs || !children) && std::max(tabs, children) <= budget.entries);
  n.axis = vertical ? SplitAxis::vertical : SplitAxis::horizontal;
  for (size_t i = 0; i < tabs; ++i) {
    PanelState p;
    require_state(bool(in >> p.id >> std::quoted(p.type) >> std::quoted(p.title) >> std::quoted(p.payload) >>
                       p.hidden >> p.closable >> p.zoomable >> p.title_bar));
    budget.take(p.id);
    n.tabs.push_back(std::move(p));
  }
  for (size_t i = 0; i < children; ++i)
    n.children.push_back(read_node(in, budget, depth + 1));
  return n;
}
}  // namespace
std::string DockAreaState::encode() const {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::setprecision(std::numeric_limits<float>::max_digits10);
  Budget budget;
  out << signature << ' ' << span_bottom << '\n';
  write_node(out, center, budget, 0);
  for (auto* region : {&left, &right, &bottom}) {
    out << region->has_value() << '\n';
    if (*region) {
      auto& d = **region;
      check_size(d.size);
      out << d.size << ' ' << d.open << ' ' << d.collapsible << '\n';
      write_node(out, d.root, budget, 0);
    }
  }
  require_state(out.view().size() <= byte_limit);
  return std::move(out).str();
}
DockAreaState DockAreaState::decode(std::string_view text) {
  require_state(text.size() <= byte_limit);
  std::istringstream in{std::string(text)};
  in.imbue(std::locale::classic());
  DockAreaState state;
  Budget budget;
  std::string tag;
  require_state(bool(in >> tag >> state.span_bottom) && tag == signature);
  state.center = read_node(in, budget, 0);
  for (auto* region : {&state.left, &state.right, &state.bottom}) {
    bool present{};
    require_state(bool(in >> present));
    if (present) {
      auto& d = region->emplace();
      require_state(bool(in >> d.size >> d.open >> d.collapsible));
      check_size(d.size);
      d.root = read_node(in, budget, 0);
    }
  }
  in >> std::ws;
  require_state(in.eof());
  return state;
}
}  // namespace gpui_kit
