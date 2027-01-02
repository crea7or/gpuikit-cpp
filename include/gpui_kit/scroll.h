#pragma once
#include <gpui/ui.h>

#include <unordered_map>
#include <unordered_set>
namespace gpui_kit {
namespace scroll_defaults {
inline constexpr auto fade_end_ms = 2200;
inline constexpr auto overdraw = 400;
}  // namespace scroll_defaults

class Scrollbar {
  std::chrono::milliseconds idle{scroll_defaults::fade_end_ms};
  double extent_ = 0, view_ = 0, pos_ = 0;
  std::optional<double> grip;

 public:
  void reveal() { idle = std::chrono::milliseconds::zero(); }
  float opacity(std::chrono::milliseconds elapsed, bool hovered, bool reduced_motion = false);
  void resize(double content, double viewport);
  double offset() const { return pos_; }
  double limit() const { return std::max(0., extent_ - view_); }
  double wheel(double delta);
  // Scroll as little as needed to show a span of the content.
  void show(double first, double last);
  std::pair<double, double> thumb(double track) const;
  void press(double at, double track);
  void drag(double at, double track);
  void cancel() { grip.reset(); }
  bool dragging() const { return grip.has_value(); }
};
struct Row {
  gpui::Id key;
  double height;
};
struct VisibleRow {
  Row row;
  double top;
};
struct MessageRenderers {
  std::function<gpui::Element(Row, gpui::Rect)> row;
  gpui::Id thumb_id, jump_id;
  std::function<gpui::Element(gpui::Rect)> jump = {};
};
struct MessageScrollerOptions {
  bool scrollbar = true, jump_button = true;
};
class MessageScroller : public MessageScrollerOptions {
  std::vector<Row> rows;
  // Positions are stored relative to origin with modular arithmetic. Adding
  // rows at either end then leaves every existing entry unchanged.
  std::unordered_map<gpui::Id, size_t> index;
  size_t origin = 0;
  size_t row_at(gpui::Id key) const { return index.at(key) - origin; }
  std::optional<size_t> find(gpui::Id key) const {
    auto it = index.find(key);
    return it == index.end() ? std::nullopt : std::optional(it->second - origin);
  }
  // Complete binary tree of row heights. Index 1 is the total.
  std::vector<double> sums{0, 0};
  double prefix(size_t) const;
  double position = 0, viewport = 0;
  bool tail = true;
  uint64_t epoch = 0;
  uint64_t revision = 0;
  size_t scan = 0;
  std::optional<gpui::Id> search;
  std::unordered_map<gpui::Id, uint64_t> measured;
  Scrollbar bar;
  std::optional<gpui::Rect> track;
  std::unordered_set<gpui::Id> unseen;
  float last_thumb_y = 0;
  float progress = 0;
  size_t first(double y) const;
  void restore(double desired);
  void sync_bar();
  bool append_rows(std::span<const Row>, std::unordered_map<gpui::Id, size_t>&);
  void forget(size_t start, size_t inserted);

 public:
  static constexpr int transition_ms = 200;
  uint64_t generation() const { return epoch; }
  size_t size() const { return rows.size(); }
  double limit() const { return std::max(0., sums[1] - viewport); }
  double offset() const { return position; }
  bool following_tail() const { return tail; }
  bool scrolled_up() const { return position < limit(); }
  bool splice(size_t start, size_t remove, std::span<const Row> insert);
  bool append(std::span<const Row> batch) { return splice(size(), 0, batch); }
  bool prepend(std::span<const Row> batch) { return splice(0, 0, batch); }
  bool reset(std::span<const Row>);
  bool remeasure(uint64_t generation, std::span<const Row> batch);
  bool invalidate_range(size_t start, size_t count);
  void resize(double height);
  void seek(double y);
  bool jump(gpui::Id key);
  bool reconcile(gpui::Id temporary, gpui::Id permanent);
  size_t unread() const { return unseen.size(); }
  size_t measure(uint64_t layout_revision,
                 size_t budget,
                 const std::function<double(gpui::Id)>&,
                 size_t background_budget = static_cast<size_t>(-1));
  double wheel(double delta);
  bool handle(const gpui::Event&, gpui::Id, const MessageRenderers&);
  float transition(std::chrono::milliseconds, bool reduced = false);
  void end() {
    search.reset();
    unseen.clear();
    tail = true;
    position = limit();
  }
  std::vector<VisibleRow> visible(double overdraw = scroll_defaults::overdraw) const;
  void present(gpui::Scene&, gpui::Rect, const MessageRenderers&, double overdraw = scroll_defaults::overdraw);
};
}  // namespace gpui_kit
