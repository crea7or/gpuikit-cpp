#pragma once
#include <gpui_kit/cache.h>
#include <gpui_kit/scroll.h>
#include <gpui_kit/text.h>

#include <limits>
namespace gpui_kit {
namespace flow_defaults {
inline constexpr auto font_size = 15;
inline constexpr auto foreground = 0x172434;
inline constexpr auto link = 0x007aaa;
inline constexpr auto code = 0x784f98;
inline constexpr auto keyword = 0x9955cc;
inline constexpr auto number = 0x277c60;
inline constexpr auto comment = 0x8192a3;
inline constexpr auto highlight_capacity = 16;
inline constexpr auto highlight_source_bytes = 65536;
}  // namespace flow_defaults

struct InlineRenderContext {
  gpui::Rect bounds;
  float baseline{};
  gpui::Id id{};
};
struct TextViewStyle {
  float size = flow_defaults::font_size, line_gap = 3;
  unsigned foreground = flow_defaults::foreground, link = flow_defaults::link, code = flow_defaults::code;
  bool rtl = false;
  bool operator==(const TextViewStyle&) const = default;
};
// A scrolled view of a document. Only the paragraphs near the view keep native
// layouts. The others keep a height, which is an estimate until measure reaches
// them. Points and rectangles are relative to the top of the view.
class InlineFlow {
  struct Child {
    gpui::TextRange bytes;
    gpui::Rect box;  // Relative to the piece.
    float baseline{};
    InlineElement object;
  };
  // A paragraph is one piece, or more when a line breaks after a URL scheme.
  struct Piece {
    gpui::TextRange bytes;
    float width, height, advance;
    std::shared_ptr<const gpui::TextLayout> shape;
    std::vector<gpui::TextRun> runs;
    std::vector<Child> children;
  };
  // A renderer can change the flow while paint reads the pieces. Replace them
  // instead of changing them, so that paint can finish with its own reference.
  using Pieces = std::shared_ptr<const std::vector<Piece>>;
  struct Paragraph {
    size_t first, last;
    bool wide;
    size_t run = 0;    // The first text run that can touch the paragraph.
    float height = 0;  // An estimate unless exact is set.
    // The last exact height. Estimating from an estimate would add up errors.
    float known = 0, known_width = 0;
    float natural = 0;  // The unwrapped width of a wide paragraph.
    bool exact = false;
    Pieces pieces = {};
  };
  struct Place {
    size_t anchor = 0, end = 0;  // The paragraphs in view.
    double within = 0;           // The part of the anchor above the view.
    // The same as a share of the height, until fill has laid out the anchor.
    std::optional<double> share = {};
    float height = 0;
  };
  // Complete binary tree of paragraph heights and widest unwrapped lines.
  struct Extent {
    double height = 0;
    float width = 0;
  };
  struct View {
    std::vector<Paragraph> paragraphs;
    std::vector<size_t> live;  // The paragraphs that have pieces.
    std::shared_ptr<const std::vector<gpui::TextRun>> runs;
    TextViewStyle style;
    float width = 0;
    std::vector<Extent> tree;
    static Extent combine(const Extent&, const Extent&);
    void rebuild();
    void update(size_t index);
    double prefix(size_t index) const;
    size_t locate(double& y) const;
    size_t pending = 0, cursor = 0;
    Place place;
  };
  std::shared_ptr<const Document> doc;
  View view;
  std::vector<size_t> resized;
  Scrollbar horizontal;
  std::map<size_t, InlineElement> overrides;

  void restyle(float width, TextViewStyle);
  void hold();
  void lay(LayoutSource, size_t index);
  double normalize_anchor(LayoutSource);
  template <class Visit>
  void visit_visible(Visit visit) const;
  double fill(LayoutSource);
  void trim();
  bool near_view(size_t index) const;
  size_t paragraph(size_t byte) const;
  template <class Change>
  auto attempt(Change);

 public:
  explicit InlineFlow(std::shared_ptr<const Document>);
  InlineFlow(InlineFlow&&) = delete;
  InlineFlow& operator=(InlineFlow&&) = delete;
  ~InlineFlow() = default;
  InlineFlow(const InlineFlow&) = delete;
  InlineFlow& operator=(const InlineFlow&) = delete;
  // Lay out the paragraphs in a view of this height. The first visible
  // paragraph stays in place when the width or the style changes.
  void layout(LayoutSource, float width, float height, TextViewStyle = {});
  // Lay out everything, for a flow inside a list that needs the exact height.
  void layout_all(LayoutSource cache, float width, TextViewStyle next = {}) {
    layout(cache, width, std::numeric_limits<float>::infinity(), next);
  }
  // Replace up to budget estimates by exact heights without moving the view.
  // Returns the number of estimates left.
  size_t measure(LayoutSource, size_t budget);
  bool settled() const { return view.pending == 0; }
  float height() const;
  double offset() const;
  // Returns the part of the movement that the document could not use.
  double scroll(LayoutSource, double delta);
  void scroll_to(LayoutSource, double offset);
  // Scroll as little as needed to show a caret, and return its place.
  gpui::Rect reveal(LayoutSource, size_t byte);
  // Scroll wide code and tables horizontally.
  double wheel(double delta) { return horizontal.wheel(delta); }
  double horizontal_offset() const { return horizontal.offset(); }
  size_t hit(float x, float y) const;
  std::vector<gpui::Rect> selection(gpui::TextRange) const;
  // IDs follow from the text position, so they survive layout and scrolling.
  // Reserve two IDs per displayed byte, beginning at first.
  void paint(gpui::Scene&,
             gpui::Rect clip,
             gpui::Id first,
             const std::function<gpui::Element(InlineRenderContext, const InlineElement&)>& renderer = {}) const;
  bool resize_object(size_t byte, float width, float height, float baseline);
};
struct HighlightTheme {
  unsigned keyword = flow_defaults::keyword, number = flow_defaults::number, comment = flow_defaults::comment;
};
class Highlighter {
  struct Impl;
  std::shared_ptr<Impl> impl;

 public:
  Highlighter(const Highlighter&) = delete;
  Highlighter& operator=(const Highlighter&) = delete;
  using Callback = std::function<void(std::span<const HighlightSpan>)>;
  explicit Highlighter(size_t capacity = flow_defaults::highlight_capacity);
  ~Highlighter();
  Highlighter(Highlighter&&) = delete;
  Highlighter& operator=(Highlighter&&) = delete;

  bool request(gpui::Id,
               std::weak_ptr<void>,
               uint64_t revision,
               uint64_t theme,
               std::string_view language,
               std::string_view source,
               Callback);
  CacheStats stats() const;
  void clear_cache();
  void cancel(gpui::Id);
  size_t dispatch();
};
}  // namespace gpui_kit
