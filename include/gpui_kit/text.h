#pragma once
#include <gpui/text.h>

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
    source = nullptr;
  }
  // Return the leftmost or rightmost stop in visual order.
  size_t edge(const gpui::TextLayout&, bool last);
  size_t step(const gpui::TextLayout&, size_t, bool right, std::optional<size_t> collapse = {});
};
class Input {
  VisualCarets visual;
  std::unique_ptr<gpui::TextSystem> paragraphs;
  gpui::TextClient client;
  bool multiline, masked, wrap;
  float shaped_width;
  std::optional<size_t> anchor;
  std::optional<float> desired;
  float scroll = 0, viewport = 0;
  float across = 0;
  // Enabled once a presenter has established the text viewport.
  bool pans = false;
  bool captured = false, focused = false;
  std::chrono::milliseconds elapsed{};
  std::optional<gpui::Kind> group;
  std::chrono::steady_clock::time_point last{};
  void interrupt() {
    client.end_edit_group();
    visual.clear();
    group.reset();
    anchor.reset();
    desired.reset();
    elapsed = {};
  }
  void reveal();
  void pan();
  size_t head() const;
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
  std::vector<gpui::TextRange> spelling;

 public:
  Input(gpui::TextSystem&, float width, bool multiline = false, bool masked = false, bool soft_wrap = true);
  void viewport_size(float width, float height);
  void paint(gpui::Scene&, gpui::Id, gpui::Rect, bool accessibility = true);
  void paint_editor(gpui::Scene&, gpui::Element, gpui::Id first_child);
  double wheel(double delta);
  bool handle(const gpui::Event&);
  void select(gpui::TextRange bytes) {
    client.select(bytes);
    interrupt();
    reveal();
  }
  void mark(std::optional<gpui::TextRange> utf16, std::string s, gpui::TextRange relative) {
    interrupt();
    client.replace_and_mark(utf16, std::move(s), relative);
    // An empty mark commits a deletion. Cancelling keeps the old ranges valid.
    if (!client.composition())
      spelling.clear();
    reveal();
  }
  void cancel() {
    client.cancel();
    interrupt();
    reveal();
  }
  void commit(std::string s);
  void copy(gpui::Clipboard& c) const {
    if (!masked)
      client.copy(c);
  }
  void paste(gpui::Clipboard&);
  bool undo() {
    interrupt();
    bool ok = client.undo();
    if (ok)
      spelling.clear();
    reveal();
    return ok;
  }
  bool redo() {
    interrupt();
    bool ok = client.redo();
    if (ok)
      spelling.clear();
    reveal();
    return ok;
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
  const gpui::TextClient& model() const { return client; }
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
struct Document {
  std::string source, display;
  std::vector<size_t> source_bytes, source_ends;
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
    std::function<std::shared_ptr<const Document>()> load;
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
