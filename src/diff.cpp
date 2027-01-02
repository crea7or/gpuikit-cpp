#include <gpui_kit/diff.h>
#include <charconv>
#include <algorithm>
namespace gpui_kit {
namespace {
using Lines = std::vector<std::string_view>;
Lines split_lines(std::string_view text) {
  Lines out;
  while (!text.empty()) {
    auto at = text.find('\n');
    auto n = at == text.npos ? text.size() : at + 1;
    out.push_back(text.substr(0, n));
    text.remove_prefix(n);
  }
  return out;
}
std::string_view strip(std::string_view line) {
  while (line.ends_with('\n') || line.ends_with('\r'))
    line.remove_suffix(1);
  return line;
}
void require_patch(bool valid) {
  if (!valid)
    throw std::invalid_argument("malformed unified diff");
}
std::string path_name(std::string_view s) {
  s = strip(s.substr(0, s.find('\t')));
  std::string out;
  if (s.starts_with('"')) {
    require_patch(s.size() >= 2 && s.ends_with('"'));
    for (size_t i = 1; i < s.size() - 1; ++i) {
      char c = s[i];
      if (c == '\\') {
        require_patch(++i < s.size() - 1);
        c = s[i];
        if (c >= '0' && c <= '7') {
          constexpr int octal = 8;
          unsigned n{};
          constexpr size_t digits = 3;
          auto oct = s.substr(i, std::min(digits, s.size() - i - 1));
          auto ptr = oct.data();
          auto result = std::from_chars(ptr, oct.substr(oct.size()).data(), n, octal);
          require_patch(n <= std::numeric_limits<unsigned char>::max());
          c = char(n);
          i += size_t(result.ptr - ptr) - 1;
        } else if (c == 't')
          c = '\t';
        else if (c == 'n')
          c = '\n';
      }
      out += c;
    }
  } else
    out = s;
  require_patch(!out.empty() && out.find('\0') == std::string::npos);
  return out;
}
void paths(DiffFile& file, std::string before, std::string after) {
  bool added = before == "/dev/null", deleted = after == "/dev/null";
  if ((added || before.starts_with("a/")) && (deleted || after.starts_with("b/"))) {
    if (!added)
      before.erase(0, 2);
    if (!deleted)
      after.erase(0, 2);
  }
  require_patch(!(added && deleted) && !before.empty() && !after.empty());
  file.original_path = added ? "" : before;
  file.path = deleted ? before : after;
  if (added)
    file.status = DiffFileStatus::added;
  if (deleted)
    file.status = DiffFileStatus::deleted;
}
struct Span {
  size_t start{}, count = 1;
};
Span span(std::string_view& s, char sign) {
  require_patch(s.starts_with(sign));
  s.remove_prefix(1);
  auto read = [&] {
    size_t n{};
    auto result = std::from_chars(s.data(), s.substr(s.size()).data(), n);
    require_patch(result.ec == std::errc{});
    s.remove_prefix(size_t(result.ptr - s.data()));
    return n;
  };
  Span r{read()};
  if (s.starts_with(',')) {
    s.remove_prefix(1);
    r.count = read();
  }
  require_patch((!r.count || r.start) && r.count <= std::numeric_limits<size_t>::max() - r.start);
  return r;
}
void hunk(DiffFile& file, const Lines& input, size_t& pos, size_t& left, size_t& right) {
  constexpr size_t prefix = 3;
  auto head = input[pos++].substr(prefix);
  auto a = span(head, '-');
  require_patch(head.starts_with(' '));
  head.remove_prefix(1);
  auto b = span(head, '+');
  require_patch(head.starts_with(" @@"));
  require_patch(a.start >= left && b.start >= right);
  left = a.start + a.count;
  right = b.start + b.count;
  while (a.count || b.count) {
    require_patch(pos < input.size());
    auto line = input[pos++];
    char c = line.front();
    require_patch(c == ' ' || c == '-' || c == '+' || c == '\n' || c == '\r');
    bool old = c != '+', fresh = c != '-';
    require_patch((!old || a.count) && (!fresh || b.count));
    if (old)
      --a.count;
    if (fresh)
      --b.count;
    if (c != '\n' && c != '\r')
      line.remove_prefix(1);
    if (pos < input.size() && strip(input[pos]) == "\\ No newline at end of file") {
      ++pos;
      line = strip(line);
    }
    file.lines.push_back({old ? a.start++ : 0, fresh ? b.start++ : 0, std::string(line)});
  }
}
}  // namespace
std::vector<DiffFile> DiffFile::parse(std::string_view patch) {
  auto input = split_lines(patch);
  std::vector<DiffFile> result;
  constexpr std::string_view git = "diff --git ", rename = "rename to ", copy_to = "copy to ";
  constexpr size_t path_start = 4;
  size_t left = 0, right = 0;
  bool git_header = false;
  for (size_t i = 0; i < input.size();) {
    auto line = strip(input[i]);
    if (line.starts_with(git)) {
      line.remove_prefix(git.size());
      auto at = line.starts_with('"') ? line.find("\" ") : line.find(' ');
      require_patch(at != line.npos);
      if (line.starts_with('"'))
        ++at;
      result.emplace_back();
      paths(result.back(), path_name(line.substr(0, at)), path_name(line.substr(at + 1)));
      git_header = true;
      left = right = 0;
    } else if (line.starts_with("--- ")) {
      require_patch(i + 1 < input.size() && input[i + 1].starts_with("+++ "));
      if (!git_header)
        result.emplace_back();
      paths(result.back(), path_name(line.substr(path_start)), path_name(input[++i].substr(path_start)));
      git_header = false;
      left = right = 0;
    } else if (line.starts_with("@@ ")) {
      require_patch(!result.empty());
      git_header = false;
      hunk(result.back(), input, i, left, right);
      continue;
    } else if (!result.empty() && (line.starts_with(rename) || line.starts_with(copy_to))) {
      auto moved = line.starts_with(rename);
      result.back().status = moved ? DiffFileStatus::renamed : DiffFileStatus::copied;
      result.back().path = path_name(line.substr(moved ? rename.size() : copy_to.size()));
    } else if (!result.empty() && (line.starts_with("Binary files ") || line == "GIT binary patch"))
      result.back().binary = true;
    else if (line.starts_with("@@") || line.starts_with("+++ ") ||
             (!result.empty() && !result.back().lines.empty() &&
              (line.starts_with('+') || (line.starts_with('-') && line != "-- "))))
      require_patch(false);
    ++i;
  }
  require_patch(!result.empty() || patch.empty());
  return result;
}
DiffFile DiffFile::compare(std::string path, std::string_view before, std::string_view after) {
  DiffFile file{std::move(path)};
  file.original_path = file.path;
  if (before == after)
    file.status = DiffFileStatus::unchanged;
  else if (before.empty())
    file.status = DiffFileStatus::added;
  else if (after.empty())
    file.status = DiffFileStatus::deleted;
  auto a = split_lines(before), b = split_lines(after);
  size_t old = a.size(), fresh = b.size();
  while (old && fresh && a[old - 1] == b[fresh - 1]) {
    --old;
    --fresh;
  }
  size_t i = 0, j = 0;
  auto same = [&] {
    file.lines.push_back({i + 1, j + 1, std::string(a[i])});
    ++i;
    ++j;
  };
  while (i < old && j < fresh && a[i] == b[j])
    same();
  // Bound the LCS table. Large replacements still preserve every byte on both sides.
  constexpr size_t budget = 1024 * 1024;
  size_t width = fresh - j + 1, height = old - i + 1;
  std::vector<size_t> table;
  if (width <= budget / height && width > 1 && height > 1) {
    table.resize(width * height);
    for (size_t x = 1; x < height; ++x)
      for (size_t y = 1; y < width; ++y) {
        auto p = x * width + y;
        table[p] = a[old - x] == b[fresh - y] ? table[p - width - 1] + 1 : std::max(table[p - 1], table[p - width]);
      }
  }
  while (i < old || j < fresh) {
    auto p = (old - i) * width + fresh - j;
    if (i < old && j < fresh && a[i] == b[j])
      same();
    else if (i < old && (j == fresh || table.empty() || table[p - width] >= table[p - 1])) {
      file.lines.push_back({i + 1, 0, std::string(a[i])});
      ++i;
    } else {
      file.lines.push_back({0, j + 1, std::string(b[j])});
      ++j;
    }
  }
  while (i < a.size())
    same();
  return file;
}
DiffFile DiffFile::parse_conflicts(std::string path, std::string_view working) {
  auto file = compare(std::move(path), working, working);
  for (size_t i = 0; i < file.lines.size(); ++i) {
    if (!file.lines[i].text.starts_with("<<<<<<<"))
      continue;
    DiffConflict conflict{i, i, {}, {}};
    bool base = false, incoming = false;
    for (++i; i < file.lines.size(); ++i) {
      auto& line = file.lines[i].text;
      if (line.starts_with(">>>>>>>"))
        break;
      if (line.starts_with("|||||||"))
        base = true;
      else if (strip(line) == "=======")
        incoming = true;
      else if (incoming)
        conflict.incoming += line;
      else if (!base)
        conflict.current += line;
    }
    if (i == file.lines.size() || !incoming)
      break;
    conflict.end = i + 1;
    file.conflicts.push_back(std::move(conflict));
    file.status = DiffFileStatus::conflicted;
  }
  return file;
}
size_t DiffFile::additions() const {
  return size_t(std::ranges::count(lines, 0, &DiffLine::original));
}
size_t DiffFile::deletions() const {
  return size_t(std::ranges::count(lines, 0, &DiffLine::modified));
}
std::string DiffFile::copy(DiffSide side, size_t first, size_t last) const {
  if (first > last)
    std::swap(first, last);
  first = std::max(size_t{1}, first);
  last = std::max(last, first);
  std::string result;
  for (auto& line : lines) {
    auto n = line.number(side);
    if (n >= first && n <= last)
      result += line.text;
  }
  return result;
}
std::optional<std::string> DiffFile::resolved_text() const {
  std::string text;
  size_t i = 0;
  for (auto& conflict : conflicts) {
    if (!conflict.resolution)
      return {};
    while (i < conflict.start)
      text += lines.at(i++).text;
    if (*conflict.resolution != DiffConflictResolution::incoming)
      text += conflict.current;
    if (*conflict.resolution != DiffConflictResolution::current)
      text += conflict.incoming;
    i = conflict.end;
  }
  while (i < lines.size())
    text += lines[i++].text;
  return text;
}
}  // namespace gpui_kit
