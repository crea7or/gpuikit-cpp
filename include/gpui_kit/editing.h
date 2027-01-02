#pragma once
#include <gpui_kit/data.h>
#include <gpui_kit/flow.h>
#include <deque>
#include <gpui_kit/events.h>
#include <algorithm>
namespace gpui_kit {
namespace editing_defaults {
inline constexpr size_t history = 100, tab = 4;
inline constexpr float gutter = 52, handle = 18;
inline constexpr Id content = 32;
}  // namespace editing_defaults
template <class T>
class History {
  std::deque<T> past, future;
  size_t capacity;

 public:
  explicit History(size_t limit = editing_defaults::history) : capacity(limit) {}
  void push(T value) {
    future.clear();
    if (!capacity)
      return;
    past.push_back(std::move(value));
    if (past.size() > capacity)
      past.pop_front();
  }
  const T* current() const { return past.empty() ? nullptr : &past.back(); }
  bool can_back() const { return past.size() > 1; }
  bool can_forward() const { return !future.empty(); }
  const T* back() {
    if (!can_back())
      return nullptr;
    future.push_back(std::move(past.back()));
    past.pop_back();
    return current();
  }
  const T* forward() {
    if (!can_forward())
      return nullptr;
    past.push_back(std::move(future.back()));
    future.pop_back();
    return current();
  }
  void replace_current(T v) {
    if (past.empty())
      push(std::move(v));
    else
      past.back() = std::move(v);
  }
  std::optional<T> remove_current() {
    if (past.empty())
      return {};
    auto v = std::move(past.back());
    past.pop_back();
    return v;
  }
  template <class F>
  void retain(F keep) {
    for (auto* list : {&past, &future})
      std::erase_if(*list, [&](const T& v) {
        return !keep(v);
      });
  }
  const auto& entries() const { return past; }
  const auto& forward_entries() const { return future; }
  void clear() {
    past.clear();
    future.clear();
  }
};
template <class T>
class UndoHistory {
  using Group = std::vector<T>;
  std::deque<Group> past, future;
  size_t capacity;
  bool grouping{}, ignoring{};
  Time interval;
  std::optional<Time> previous;

 public:
  explicit UndoHistory(size_t limit = editing_defaults::history, Time merge = Time{-1})
      : capacity(limit), interval(merge) {}
  void start_grouping() { grouping = true; }
  void end_grouping() {
    grouping = false;
    previous.reset();
  }
  void set_ignoring(bool b) { ignoring = b; }
  bool can_undo() const { return !past.empty(); }
  bool can_redo() const { return !future.empty(); }
  void push(T v, Time now = std::chrono::duration_cast<Time>(std::chrono::steady_clock::now().time_since_epoch())) {
    if (ignoring)
      return;
    future.clear();
    if (!capacity)
      return;
    if (past.empty() || !(grouping || (previous && now >= *previous && now - *previous <= interval)))
      past.emplace_back();
    past.back().push_back(std::move(v));
    previous = now;
    if (past.size() > capacity)
      past.pop_front();
  }
  Group undo() {
    if (!can_undo())
      return {};
    Group result(past.back().rbegin(), past.back().rend());
    future.push_back(std::move(past.back()));
    past.pop_back();
    previous.reset();
    return result;
  }
  Group redo() {
    if (!can_redo())
      return {};
    past.push_back(std::move(future.back()));
    future.pop_back();
    previous.reset();
    return past.back();
  }
  void clear() {
    past.clear();
    future.clear();
    previous.reset();
  }
};
class SelectionModel {
  std::unordered_set<Id> keys;
  Id anchor_{}, lead_{};

 public:
  bool select(std::span<const Id> order, Id id, bool toggle = false, bool extend = false);
  void retain(std::span<const Id>);
  void clear();
  bool contains(Id id) const { return keys.contains(id); }
  std::vector<Id> selected(std::span<const Id>) const;
  Id anchor() const { return anchor_; }
  Id lead() const { return lead_; }
};
class MaskPattern {
  std::string pattern;
  std::optional<char> grouping;
  std::string convert(std::string_view, bool) const;

 public:
  static MaskPattern number(char separator = ',');
  explicit MaskPattern(std::string format) : pattern(std::move(format)) {}
  std::string mask(std::string_view s) const { return convert(s, true); }
  std::string unmask(std::string_view s) const { return convert(s, false); }
  bool valid(std::string_view s) const { return mask(s) == s; }
  std::string placeholder() const;
};
struct LanguageConfig {
  std::vector<std::string> keywords;
  std::string line_comment = "//";
  std::function<std::vector<HighlightSpan>(std::string_view)> parser = {};
};
class LanguageRegistry {
  std::unordered_map<std::string, LanguageConfig> languages;

 public:
  void add(std::string, LanguageConfig);
  std::vector<HighlightSpan> parse(std::string_view, std::string_view) const;
  std::vector<gpui::TextRun> runs(std::string_view, std::string_view, HighlightTheme = {}) const;
};
struct Diagnostic {
  gpui::TextRange range;
  std::string message;
  enum class Severity { error, warning, info } severity = Severity::error;
};
struct InputToken {
  gpui::TextRange range;
  std::string label;
  unsigned color{};
};
struct EditorAction {
  std::string label;
  gpui::TextRange replace;
  std::string insertion;
};
struct EditorOptions {
  std::string name = "Editor", placeholder, language;
  bool disabled = false, read_only = false, line_numbers = true, auto_pairs = true, rtl = false;
  size_t tab_size = editing_defaults::tab;
  LanguageRegistry languages;
  HighlightTheme colors;
  std::function<void(std::string)> changed;
  std::function<std::vector<EditorAction>(std::string_view, size_t)> completions, code_actions;
  std::function<std::optional<gpui::TextRange>(std::string_view, size_t)> definition;
  std::function<std::string(std::string_view, size_t)> hover;
};
class Editor : public EditorOptions {
  std::reference_wrapper<gpui::TextSystem> system;
  Input input;
  std::vector<size_t> lines{0};
  bool wrapped;
  std::vector<Diagnostic> problems;
  std::vector<InputToken> tokens;
  std::vector<EditorAction> actions;
  size_t action{};
  std::string hint;
  std::optional<gpui::TextRange> last_match;
  Rect frame{};
  std::unique_ptr<Input> projection;
  gpui::TextRange hidden{};
  void index();
  bool replace(gpui::TextRange, std::string);
  bool request(bool);
  void notify();

 public:
  explicit Editor(gpui::TextSystem&, bool wrap = false);
  void set_text(std::string);
  const std::string& text() const { return input.model().text(); }
  const Input& control() const { return input; }
  void select(gpui::TextRange);
  void mark(std::optional<gpui::TextRange>, std::string, gpui::TextRange);
  void commit(std::string);
  void cancel();
  bool find(std::string_view, bool backwards = false, bool case_sensitive = true, bool whole_word = false);
  size_t replace_all(std::string_view, std::string_view);
  bool transfer(Editor& target, size_t byte, Input::Drop);
  Rect candidate() const;
  bool fold(size_t first_line, size_t last_line);
  void unfold();
  void diagnostics(std::vector<Diagnostic>);
  void inline_tokens(std::vector<InputToken>);
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&, Id focus = 0);
};
class Textarea : public Editor {
 public:
  explicit Textarea(gpui::TextSystem& system) : Editor(system, true) {
    line_numbers = auto_pairs = false;
    name = "Text";
  }
};
struct InputGroup {
  std::reference_wrapper<Input> source;
  std::string name, placeholder;
  Content leading = {}, trailing = {};
  bool disabled = false, rtl = false;
  std::optional<MaskPattern> mask = {};
  Rect field{};
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&, Id focus = 0);
  bool handle(const gpui::Event&);
};
struct TouchSelection {
  size_t anchor{}, head{};
  std::optional<bool> dragging;
  gpui::TextRange range() const { return {std::min(anchor, head), std::max(anchor, head)}; }
  bool handle(const gpui::Event&, Id first, Id target, const std::function<size_t(float, float)>& hit);
  void paint(gpui::Scene&, Id first, Rect start, Rect end, const ThemeTokens&) const;
};
struct RichOptions {
  TextViewStyle style;
  bool touch = false, disabled = false;
  std::string name = "Document";
  std::function<void(std::string)> link, copy_requested;
  std::function<void(size_t, bool)> task;
};
class RichText : public RichOptions {
  TextCache cache;
  std::shared_ptr<Document> document;
  std::unique_ptr<InlineFlow> flow;
  TouchSelection selection;
  Rect frame{};
  std::vector<gpui::TextRange> marks;
  std::vector<std::pair<size_t, size_t>> tasks;
  std::vector<std::pair<std::string, std::string>> metadata;

 public:
  explicit RichText(gpui::TextSystem&);
  void reset(Document);
  void set_markdown(std::string, const MarkdownExtensions& extensions = {}, bool frontmatter = false);
  void set_text(std::string);
  const auto& frontmatter() const { return metadata; }
  void highlight_ranges(std::vector<gpui::TextRange>);
  void select(gpui::TextRange);
  gpui::TextRange selected() const { return selection.range(); }
  std::string copy(bool raw = false) const;
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&);
};
using SelectableText = RichText;
struct DivInspector {
  struct Entry {
    Id id, parent;
    Rect bounds;
    gpui::Role role;
    std::string name;
  };
  std::vector<Entry> entries;
  Id selected{};
  void update(const gpui::Scene&);
  bool handle(const gpui::Event&);
  std::string description() const;
  void paint(gpui::Scene&, Rect, const ThemeTokens&) const;
};
}  // namespace gpui_kit
