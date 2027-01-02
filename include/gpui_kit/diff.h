#pragma once
#include <gpui_kit/editing.h>
namespace gpui_kit {
enum class DiffSide { original, modified };
enum class DiffMode { unified, split };
enum class DiffFileStatus { added, deleted, modified, renamed, copied, unchanged, conflicted };
enum class DiffConflictResolution { current, incoming, both };
struct DiffLine {
  size_t original{}, modified{};
  std::string text;
  size_t number(DiffSide side) const { return side == DiffSide::original ? original : modified; }
  bool changed() const { return !original || !modified; }
};
struct DiffConflict {
  size_t start{}, end{};
  std::string current, incoming;
  std::optional<DiffConflictResolution> resolution = {};
};
struct DiffFile {
  std::string path, original_path = {}, language = {};
  DiffFileStatus status = DiffFileStatus::modified;
  bool binary = false;
  std::vector<DiffLine> lines = {};
  std::vector<DiffConflict> conflicts = {};
  static DiffFile compare(std::string path, std::string_view before, std::string_view after);
  static std::vector<DiffFile> parse(std::string_view patch);
  static DiffFile parse_conflicts(std::string path, std::string_view working);
  size_t additions() const;
  size_t deletions() const;
  std::string copy(DiffSide, size_t first, size_t last) const;
  std::optional<std::string> resolved_text() const;
};
struct DiffPosition {
  size_t file{};
  DiffSide side = DiffSide::modified;
  size_t line{};
  bool operator==(const DiffPosition&) const = default;
};
struct DiffDecoration {
  DiffPosition position;
  std::string annotation;
  std::optional<gpui::TextRange> highlight = {};
};
struct DiffOptions {
  bool disabled = false, rtl = false;
  std::string name = "Changes";
  LanguageRegistry languages;
  std::function<void(DiffPosition)> reviewed;
  std::function<void(size_t, size_t, DiffConflictResolution)> resolved;
  std::function<void(std::string)> copy_requested;
};
class Diff : public DiffOptions {
  enum class KindOfRow { header, gap, line, note, conflict };
  struct Display {
    KindOfRow kind{};
    size_t file{};
    std::optional<size_t> left = {}, right = {};
    size_t extra{};
  };
  std::vector<DiffFile> files;
  std::vector<Display> display;
  std::vector<DiffDecoration> notes;
  std::unordered_set<size_t> collapsed;
  std::vector<size_t> changes;
  VirtualList layout;
  DiffMode mode_ = DiffMode::split;
  std::optional<size_t> context;
  std::optional<DiffPosition> anchor, lead;
  bool dragging{};
  float horizontal{}, overflow{};
  struct Hit {
    Rect area;
    DiffPosition pos;
  };
  std::unordered_map<Id, Hit> hits;
  std::unordered_map<Id, std::pair<size_t, size_t>> commands;
  void rebuild();
  std::optional<size_t> index(DiffPosition) const;

 public:
  void reset(std::vector<DiffFile>);
  const auto& documents() const { return files; }
  void mode(DiffMode);
  DiffMode mode() const { return mode_; }
  void context_lines(std::optional<size_t>);
  void collapse(size_t file, bool);
  void decorate(std::vector<DiffDecoration>);
  bool resolve(size_t file, size_t index, DiffConflictResolution);
  bool select(DiffPosition, bool extend = false);
  std::optional<DiffPosition> selection() const { return lead; }
  std::string copy() const;
  bool reveal(DiffPosition);
  bool next_change(bool previous = false);
  bool handle(const gpui::Event&, Id first, Id target);
  void paint(gpui::Scene&, Id first, Rect, const ThemeTokens&, Id focus = 0);
};
}  // namespace gpui_kit
