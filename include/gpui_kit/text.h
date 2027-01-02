#pragma once
#include <gpui/text.h>

#include <cmath>
#include <map>
namespace gpui_kit {
class VisualCarets {
  std::vector<size_t> order, rank;
  const gpui::TextLayout* source = nullptr;
  void index(const gpui::TextLayout&);

 public:
  void clear() {
    order.clear();
    rank.clear();
    constexpr size_t idle_limit = 4096;
    if (order.capacity() > idle_limit)
      std::vector<size_t>().swap(order);
    if (rank.capacity() > idle_limit)
      std::vector<size_t>().swap(rank);
    source = nullptr;
  }
  size_t storage_bytes() const { return sizeof(size_t) * (order.capacity() + rank.capacity()); }
  // Return the leftmost or rightmost stop in visual order.
  size_t edge(const gpui::TextLayout&, bool last);
  size_t step(const gpui::TextLayout&, size_t, bool right, std::optional<size_t> collapse = {});
};
class Input {
 public:
  // GPUI batches edits for incremental shaping. Kit owns the undo boundaries.
  class Model final : public gpui::TextClient {
    friend class Input;
    Model(gpui::TextSystem& engine, float w, bool keeps_history) : TextClient(engine, w), remembers(keeps_history) {}
    struct Change {
      size_t at, count;
      std::string restore;
    };
    struct Step {
      gpui::TextRange selected;
      std::vector<Change> changes;
      size_t restored = 0;
      void append(Change change);
      size_t bytes() const noexcept { return sizeof(Step) + changes.size() * sizeof(Change) + restored; }
    };
    static constexpr size_t history_limit = 100;
    // False for passwords, whose earlier values must not be recoverable.
    bool remembers;
    std::vector<Step> history;
    size_t retained = 0;
    size_t cursor = 0;
    std::optional<Step> pending;
    bool batching = false;
    void choose(gpui::TextRange range) {
      select(range);
      batching = false;
    }
    Change capture(gpui::TextRange range, size_t length) const;
    Step prepare(Change change);
    void record(Step step);
    void trim() noexcept;
    void forget();
    void change(std::string value, bool join = false, gpui::Kind kind = gpui::Kind::input);
    void compose(std::optional<gpui::TextRange>, std::string, gpui::TextRange);
    void finish();
    void discard() {
      cancel();
      pending.reset();
    }
    bool replay(bool forward);

   public:
    // Bytes of replaced text kept for undo and redo. The nearest step in each
    // direction is kept even when it is larger.
    static constexpr size_t history_bytes = size_t{16} << 20;
    bool can_undo() const noexcept { return pending || cursor != 0; }
    bool can_redo() const noexcept { return !pending && cursor < history.size(); }
  };

 private:
  VisualCarets visual;
  std::shared_ptr<const gpui::TextLayout> visual_pin;
  std::unique_ptr<gpui::TextSystem> paragraphs;
  Model client;
  std::optional<gpui::Id> painted_id;
  float painted_width = 0;
  bool multiline, masked, wrap;
  float shaped_width;
  std::optional<size_t> anchor;
  std::optional<float> desired;
  float scroll = 0, viewport = 0;
  float across = 0;
  // Enabled once a presenter has established the text viewport.
  bool pans = false;
  // Show a caret at a soft line break after the end of the upper line.
  bool upstream = false;
  bool captured = false, focused = false;
  std::chrono::milliseconds elapsed{};
  std::optional<gpui::Kind> group;
  std::chrono::steady_clock::time_point last{};
  void interrupt() {
    visual.clear();
    visual_pin.reset();
    group.reset();
    anchor.reset();
    desired.reset();
    upstream = false;
    elapsed = {};
  }
  void reveal();
  void pan();
  void prepare_view(float width, float height, bool allow_pan);
  void filter_line_breaks(std::string&, gpui::TextRange* relative = nullptr) const;
  size_t head() const;
  gpui::Point content_point(float x, float y) const;
  size_t hit(float x, float y);
  std::optional<gpui::Rect> upper_caret(size_t byte) const;
  gpui::Rect caret(size_t byte) const;
  void paint_contents(gpui::Scene&, gpui::Id, gpui::Rect, std::optional<unsigned>, gpui::Id);
  std::string display_text() const;
  void move(unsigned key, bool extend, bool word);
  size_t word_stop(size_t byte, bool forward) const;
  size_t visual_step(size_t byte, bool right, std::optional<size_t> collapse);
  float row_width(size_t byte) const;
  // Bytes of the paragraphs in view, or all of them for a zero height.
  gpui::TextRange visible_bytes(float height) const;
  bool boundary(size_t byte) const {
    return byte <= client.text().size() && client.shaped().ceiling_stop(byte, client.text().size()) == byte;
  }
  void edit(const gpui::Event&);
  bool replay(bool forward) {
    interrupt();
    const bool ok = client.replay(forward);
    if (ok)
      spelling.clear();
    reveal();
    return ok;
  }
  std::vector<gpui::TextRange> spelling;

 public:
  Input(gpui::TextSystem&, float width, bool multiline = false, bool masked = false, bool soft_wrap = true);
  void viewport_size(float width, float height);
  void paint(gpui::Scene&, gpui::Id, gpui::Rect, bool accessibility = true);
  void paint_editor(gpui::Scene&, gpui::Element, gpui::Id first_child);
  static gpui::Rect editor_content(gpui::Rect bounds);
  // Local viewport coordinates, as for pointer(). Does not change selection.
  size_t hit_test(float x, float y) const;
  double wheel(double delta);
  bool handle(const gpui::Event&);
  void select(gpui::TextRange bytes) {
    client.choose(bytes);
    interrupt();
    reveal();
  }
  void mark(std::optional<gpui::TextRange> utf16, std::string s, gpui::TextRange relative);
  void cancel() {
    client.discard();
    interrupt();
    reveal();
  }
  void commit(std::string s);
  void copy(gpui::Clipboard& c) const {
    if (!masked)
      client.copy(c);
  }
  void paste(gpui::Clipboard&);
  bool undo() { return replay(false); }
  bool redo() { return replay(true); }
  // Release all undo and redo steps. The text and an active composition remain.
  void clear_history() {
    group.reset();
    client.forget();
  }
  void focus(bool);
  bool blink(std::chrono::milliseconds);
  void pointer(gpui::Kind, float x, float y, bool extend = false);
  float scroll_offset() const { return scroll; }
  float horizontal_offset() const { return across; }
  gpui::Rect candidate() const;
  void misspellings(std::vector<gpui::TextRange>);
  std::vector<gpui::Rect> decorations() const;
  enum class Drop { cancel, copy, move };
  Drop drag(const std::function<Drop(std::string_view)>&);
  bool transfer(Input& destination, size_t byte, Drop);
  const Model& model() const { return client; }
  gpui::Element present(gpui::Id, float width, float height_cap);
};
#ifdef GPUI_HAS_WINDOWS
Input::Drop drag_text(void* window, std::string_view, bool allow_move = true);
class TextDropTarget {
 public:
  using Accept = std::function<bool(float, float)>;
  using Receive = std::function<bool(float, float, std::string, Input::Drop)>;
  TextDropTarget(void* window, Accept, Receive);
  ~TextDropTarget();
  TextDropTarget(TextDropTarget&&) = delete;
  TextDropTarget& operator=(TextDropTarget&&) = delete;

  TextDropTarget(const TextDropTarget&) = delete;
  TextDropTarget& operator=(const TextDropTarget&) = delete;

 private:
  struct Registration;
  std::unique_ptr<Registration> registration;
};
#endif
enum class NodeKind {
  paragraph,
  heading,
  list,
  item,
  quote,
  code,
  table,
  cell,
  strong,
  emphasis,
  strike,
  link,
  image,
  inline_code
};
struct MarkdownNode {
  NodeKind kind;
  gpui::TextRange display;
  std::string target;
  gpui::TextRange source{};
};
namespace detail {
inline bool valid_metrics(float width, float height, float baseline) {
  return width >= 0 && height >= baseline && baseline >= 0 && std::isfinite(width + height);
}
}  // namespace detail
struct InlineElement {
  std::string fallback;
  float width, height, baseline;
  std::function<void()> activate;
};
struct MarkdownParseContext {
  uint64_t revision = 0;
};
using MarkdownPlugin =
    std::function<std::optional<InlineElement>(MarkdownParseContext, const MarkdownNode&, std::string_view)>;
struct MarkdownExtensions {
  MarkdownParseContext context;
  std::vector<MarkdownPlugin> plugins;
};
// Source mappings are predominantly contiguous or repeated byte offsets.
class SourceOffsets {
  struct Run {
    size_t first, value;
    bool linear;
  };
  std::vector<Run> runs;
  size_t length = 0;

 public:
  struct iterator {
    using value_type = size_t;
    using difference_type = std::ptrdiff_t;
    using iterator_concept = std::forward_iterator_tag;
    using iterator_category = std::input_iterator_tag;
    const SourceOffsets* offsets{};
    size_t index{};
    size_t operator*() const { return (*offsets)[index]; }
    iterator& operator++() {
      ++index;
      return *this;
    }
    iterator operator++(int) {
      auto old = *this;
      ++*this;
      return old;
    }
    bool operator==(const iterator&) const = default;
  };
  iterator begin() const { return {this, 0}; }
  iterator end() const { return {this, length}; }
  size_t size() const { return length; }
  bool empty() const { return length == 0; }
  size_t storage_bytes() const { return runs.capacity() * sizeof(Run); }
  size_t at(size_t index) const;
  size_t operator[](size_t index) const { return at(index); }
  void append(size_t count, size_t value, bool linear);
  void pop_back();
};
struct Document {
  std::string source, display;
  SourceOffsets source_bytes, source_ends;
  std::vector<MarkdownNode> nodes;
  std::map<size_t, InlineElement> objects;
  std::map<size_t, gpui::TextRange> object_ranges;
  uint64_t revision = 0;
  gpui::Element present(gpui::Id, gpui::Rect, float size = gpui::uiDefaults::fontSize) const;
  // The runs that present uses, without a copy of the displayed text.
  std::vector<gpui::TextRun> runs(float size = gpui::uiDefaults::fontSize) const;
  std::string copy(gpui::TextRange, bool markdown = false) const;
};
Document markdown(std::string source, const MarkdownExtensions& extensions = {});
class TextView {
  VisualCarets visual;
  std::shared_ptr<const Document> document;
  std::unique_ptr<gpui::TextLayout> layout;
  size_t anchor = 0, active = 0;
  bool dragging = false;

 public:
  TextView(std::shared_ptr<const Document>, gpui::TextSystem&, float width, bool rtl = false);
  void reflow(gpui::TextSystem&, float width, bool rtl = false);
  gpui::TextRange selection() const { return {std::min(anchor, active), std::max(anchor, active)}; }
  std::vector<gpui::Rect> rectangles() const;
  std::string copy(bool raw = false) const { return document->copy(selection(), raw); }
  void pointer(gpui::Kind, float x, float y, bool extend = false);
  void move(bool right, bool extend);
  bool activate(float x, float y, const std::function<void(std::string_view)>& open) const;
};
struct Endpoint {
  gpui::Id key;
  size_t byte;
};
class TextSelection {
  struct Entry {
    gpui::Id key;
    using Loader = std::function<std::shared_ptr<const Document>()>;
    std::shared_ptr<const Loader> load;
  };
  std::map<size_t, Entry> entries;
  std::map<gpui::Id, size_t> orders;

 public:
  void attach(size_t order, gpui::Id, std::shared_ptr<const Document>);
  void attach_lazy(size_t order, gpui::Id, std::function<std::shared_ptr<const Document>()>);
  void detach(gpui::Id);
  std::string copy(Endpoint, Endpoint, bool markdown = false) const;
};
struct HighlightSpan {
  gpui::TextRange range;
  enum class Kind { keyword, number, comment } kind{};
};
std::vector<HighlightSpan> highlight(std::string_view language, std::string_view code);
}  // namespace gpui_kit
