#include <gpui_kit/diff.h>
#include "editing_internal.h"
namespace gpui_kit {
using namespace composition;
namespace {
constexpr float tint = .15f;
constexpr float height = 30, number_width = 52, character_width = 10;
constexpr Id stride = 4;
constexpr unsigned f7 = 118;
using Side = DiffSide;

std::string_view body(std::string_view s) {
  if (s.ends_with('\n'))
    s.remove_suffix(1);
  if (s.ends_with('\r'))
    s.remove_suffix(1);
  return s;
}
gpui::TextRange difference(std::string_view text, std::string_view other) {
  size_t start = 0;
  while (start < std::min(text.size(), other.size()) && text[start] == other[start])
    ++start;
  while (start && !editing::boundary(text, start))
    --start;
  auto end = text.size(), j = other.size();
  while (end > start && j > start && text[end - 1] == other[j - 1]) {
    --end;
    --j;
  }
  while (!editing::boundary(text, end))
    ++end;
  return {start, end};
}
}  // namespace
void Diff::reset(std::vector<DiffFile> data) {
  files = std::move(data);
  collapsed.clear();
  notes.clear();
  anchor.reset();
  lead.reset();
  dragging = false;
  horizontal = overflow = 0;
  layout = VirtualList{};
  rebuild();
}
void Diff::mode(DiffMode mode) {
  mode_ = mode;
  rebuild();
  if (lead)
    reveal(*lead);
}
void Diff::context_lines(std::optional<size_t> n) {
  context = n;
  rebuild();
}
void Diff::collapse(size_t file, bool yes) {
  if (file >= files.size())
    throw std::out_of_range("diff file");
  if (yes)
    collapsed.insert(file);
  else
    collapsed.erase(file);
  rebuild();
}
void Diff::decorate(std::vector<DiffDecoration> next) {
  for (auto& note : next) {
    auto pos = note.position;
    auto& lines = files.at(pos.file).lines;
    auto it = std::ranges::find_if(lines, [&](auto& line) {
      return pos.line && line.number(pos.side) == pos.line;
    });
    if (it == lines.end())
      throw std::invalid_argument("diff annotation");
    if (note.highlight)
      editing::check(body(it->text), *note.highlight);
  }
  notes = std::move(next);
  rebuild();
}
void Diff::rebuild() {
  display.clear();
  changes.clear();
  commands.clear();
  hits.clear();
  for (size_t f = 0; f < files.size(); ++f) {
    auto& file = files[f];
    auto& lines = file.lines;
    display.push_back({KindOfRow::header, f});
    if (collapsed.contains(f))
      continue;
    auto add = [&](Display r) {
      display.push_back(r);
      for (size_t i = 0; i < notes.size(); ++i) {
        auto& p = notes[i].position;
        auto at = p.side == Side::original ? r.left : r.right;
        if (p.file == f && at && lines[*at].number(p.side) == p.line)
          display.push_back({KindOfRow::note, f, {}, {}, i});
      }
    };
    size_t conflict = 0;
    for (size_t i = 0; i < lines.size();) {
      if (conflict < file.conflicts.size() && file.conflicts[conflict].start == i) {
        changes.push_back(display.size());
        display.push_back({KindOfRow::conflict, f, {}, {}, conflict++});
      }
      if (!lines[i].changed()) {
        auto end = i + 1;
        while (end < lines.size() && !lines[end].changed() &&
               (conflict == file.conflicts.size() || file.conflicts[conflict].start != end))
          ++end;
        if (context && file.conflicts.empty()) {
          auto leading = i ? std::min(*context, end - i) : 0;
          auto trailing = end < lines.size() ? std::min(*context, end - i - leading) : 0;
          auto begin = i + leading;
          for (; i < begin; ++i)
            add({KindOfRow::line, f, i, i});
          if (i < end - trailing) {
            display.push_back({KindOfRow::gap, f, {}, {}, end - trailing - i});
            i = end - trailing;
          }
        }
        for (; i < end; ++i)
          add({KindOfRow::line, f, i, i});
        continue;
      }
      changes.push_back(display.size());
      auto removed = i;
      while (i < lines.size() && !lines[i].modified)
        ++i;
      auto added = i;
      while (i < lines.size() && !lines[i].original)
        ++i;
      if (mode_ == DiffMode::unified) {
        for (auto j = removed; j < added; ++j)
          add({KindOfRow::line, f, j, {}});
        for (auto j = added; j < i; ++j)
          add({KindOfRow::line, f, {}, j});
      } else {
        // A leading insertion or removal should not displace a closer
        // replacement on the next line. Look ahead one row in the longer run.
        auto common = [&](size_t x, size_t y) {
          auto a = body(lines[x].text), b = body(lines[y].text);
          auto range = difference(a, b);
          return range.first + a.size() - range.last;
        };
        auto left = removed, right = added;
        while (left < added || right < i) {
          Display r{KindOfRow::line, f};
          if (left == added)
            r.right = right++;
          else if (right == i)
            r.left = left++;
          else if (i - right > added - left && common(left, right + 1) > common(left, right))
            r.right = right++;
          else if (added - left > i - right && common(left + 1, right) > common(left, right))
            r.left = left++;
          else {
            r.left = left++;
            r.right = right++;
          }
          add(r);
        }
      }
    }
  }
  std::vector<Row> rows;
  rows.reserve(display.size());
  for (size_t i = 0; i < display.size(); ++i)
    rows.push_back({Id(i + 1), height});
  layout.reset(rows);
}
bool Diff::resolve(size_t file, size_t at, DiffConflictResolution choice) {
  auto& item = files.at(file).conflicts.at(at);
  if (item.resolution == choice)
    return false;
  item.resolution = choice;
  if (auto fn = resolved)
    fn(file, at, choice);
  return true;
}
std::optional<size_t> Diff::index(DiffPosition p) const {
  for (size_t i = 0; i < display.size(); ++i) {
    auto& row_data = display[i];
    auto line = p.side == Side::original ? row_data.left : row_data.right;
    if (row_data.file == p.file && line && files[p.file].lines[*line].number(p.side) == p.line)
      return i;
  }
  return {};
}
bool Diff::reveal(DiffPosition p) {
  if (p.file >= files.size() || !p.line)
    return false;
  auto at = index(p);
  if (!at) {
    if (std::ranges::none_of(files[p.file].lines, [&](auto& line) {
          return line.number(p.side) == p.line;
        }))
      return false;
    collapsed.erase(p.file);
    context.reset();
    rebuild();
    at = index(p);
  }
  return at && layout.reveal(*at + 1);
}
bool Diff::select(DiffPosition p, bool extend) {
  if (!reveal(p))
    return false;
  if (!extend || !anchor || anchor->file != p.file || anchor->side != p.side)
    anchor = p;
  lead = p;
  return true;
}
std::string Diff::copy() const {
  return lead ? files[lead->file].copy(lead->side, anchor->line, lead->line) : std::string{};
}
bool Diff::next_change(bool previous) {
  if (changes.empty())
    return false;
  auto n = lead ? index(*lead) : std::nullopt;
  auto it = n ? std::ranges::upper_bound(changes, *n) : changes.begin();
  if (previous) {
    it = n ? std::ranges::lower_bound(changes, *n) : changes.end();
    if (it == changes.begin())
      it = changes.end();
    --it;
  } else if (it == changes.end())
    it = changes.begin();
  auto& entry = display[*it];
  if (entry.kind == KindOfRow::conflict)
    return layout.reveal(*it + 1);
  auto side = entry.right ? Side::modified : Side::original;
  auto line = entry.right ? *entry.right : *entry.left;
  return select({entry.file, side, files[entry.file].lines[line].number(side)});
}
bool Diff::handle(const Event& e, Id first, Id target) {
  if (disabled)
    return false;
  if (e.kind == Kind::wheel) {
    auto d = -height * e.y;
    return e.shift ? scroll(horizontal, overflow, e.y * height) : layout.wheel(d) != d;
  }
  if (is_binding_key(e)) {
    if (e.code == f7)
      return next_change(e.shift);
    if (e.control && e.code == 'C' && lead) {
      if (auto fn = copy_requested)
        fn(copy());
      return true;
    }
    if (e.code == key_code::escape) {
      anchor.reset();
      lead.reset();
      dragging = false;
      return true;
    }
    if (e.code == key_code::up || e.code == key_code::down) {
      bool forward = e.code == key_code::down;
      auto at = lead ? index(*lead) : std::nullopt;
      auto i = at ? *at + size_t(forward) : forward ? 0 : display.size();
      while (forward ? i < display.size() : i > 0) {
        auto& entry = display[forward ? i++ : --i];
        auto side = lead ? lead->side : Side::modified;
        auto line = side == Side::modified ? entry.right : entry.left;
        if (line)
          return select({entry.file, side, files[entry.file].lines[*line].number(side)}, e.shift);
      }
    }
    return false;
  }
  if (e.kind == Kind::cancel) {
    dragging = false;
    return true;
  }
  if (is_direct_activation(e) && commands.contains(target)) {
    auto [index_value, action] = commands.at(target);
    auto entry = display[index_value];
    if (entry.kind == KindOfRow::header)
      collapse(entry.file, !collapsed.contains(entry.file));
    else if (entry.kind == KindOfRow::gap)
      context_lines({});
    else
      return resolve(entry.file, entry.extra, DiffConflictResolution(action));
    return true;
  }
  if (dragging && (e.kind == Kind::move || e.kind == Kind::up)) {
    if (e.kind == Kind::up)
      dragging = false;
    for (auto& [id, hit] : hits)
      if (hit.area.contains(e.x, e.y) && anchor && hit.pos.side == anchor->side && hit.pos.file == anchor->file)
        return select(hit.pos, true);
    return true;
  }
  if (target != first && hits.contains(target)) {
    auto pos = hits.at(target).pos;
    if (e.kind == Kind::mouse_double) {
      if (auto fn = reviewed)
        fn(pos);
      return true;
    }
    if (e.kind == Kind::down || is_direct_activation(e)) {
      dragging = e.kind == Kind::down;
      return select(pos, e.shift);
    }
  }
  return false;
}
void Diff::paint(Scene& s, Id first, Rect box, const ThemeTokens& t, Id focus) {
  auto root = label(first, box, t, name, Role::group);
  root.text.clear();
  root.aria_disabled(disabled);
  root.hitTest = root.tabStop = root.focusable = !disabled;
  root.fillOpacity = 1;
  if (focus == first) {
    root.borderWidth = 1;
    root.borderColor = t.accent;
  }
  s.add(std::move(root));
  hits.clear();
  commands.clear();
  auto start = s.nodes.size();
  layout.paint(s, box, t, [&](Scene& scene, Id key, Rect line, const ThemeTokens& theme) {
    auto i = size_t(key - 1);
    auto& entry = display[i];
    auto& file = files[entry.file];
    auto base = first + 1 + stride * i;
    auto command_button = [&](Id id, std::string title, Rect area, size_t action = 0, bool active = false) {
      auto n = Button{id, title, disabled, active}.present(area, theme);
      n.tabStop = false;
      n.ellipsis = true;
      commands.emplace(id, std::pair{i, action});
      scene.add(std::move(n));
    };
    if (entry.kind == KindOfRow::header) {
      command_button(
          base, (collapsed.contains(entry.file) ? "+ " : "- ") + file.path + (file.binary ? " (binary)" : ""), line);
      return;
    }
    if (entry.kind == KindOfRow::gap) {
      command_button(base, std::to_string(entry.extra) + " unchanged lines", line);
      return;
    }
    if (entry.kind == KindOfRow::note) {
      scene.add(label(0, line, t, notes[entry.extra].annotation));
      return;
    }
    if (entry.kind == KindOfRow::conflict) {
      constexpr std::array<std::string_view, 3> labels{"Current", "Incoming", "Both"};
      auto w = line.w / float(labels.size());
      for (size_t j = 0; j < labels.size(); ++j)
        command_button(base + j,
                       std::string(labels.at(j)),
                       axis(line, float(j) * w, w, false, rtl),
                       j,
                       file.conflicts[entry.extra].resolution == DiffConflictResolution(j));
      return;
    }
    auto part = [&](Side side, std::optional<size_t> at, Rect area) {
      if (!at)
        return;
      auto& source = file.lines[*at];
      auto num = source.number(side);
      DiffPosition pos{entry.file, side, num};
      bool right = side == Side::modified;
      auto id = base + Id(right);
      hits.emplace(id, Hit{area.intersect(box), pos});
      bool selected = lead && lead->file == entry.file && lead->side == side &&
                      num >= std::min(anchor->line, lead->line) && num <= std::max(anchor->line, lead->line);
      auto text = body(source.text);
      auto title = std::to_string(num) + (source.changed() ? (right ? " +" : " -") : "");
      auto n = label(id, area, t, title, Role::row);
      n.text.clear();
      n.accessibleName = title + " " + std::string(text);
      n.hitTest = !disabled;
      n.aria_disabled(disabled).aria_selected(selected);
      n.fillOpacity = selected ? 1 : source.changed() ? tint : 0;
      n.color = selected ? t.selection : right ? t.accent : t.danger;
      scene.add(std::move(n));
      auto width = std::min(number_width, area.w);
      auto gutter = axis(area, 0, width, false, rtl);
      auto number_node = label(0, gutter, t, title);
      number_node.foreground = t.muted;
      scene.add(std::move(number_node));
      auto frame = axis(area, width, area.w - width, false, rtl);
      auto size = std::max(frame.w, float(text.size()) * character_width + number_width);
      overflow = std::max(overflow, size - frame.w);
      auto code = label(0, axis(frame, -horizontal, size, false, rtl), t, std::string(text));
      code.align = gpui::TextAlign::leading;
      code.clip = frame;
      code.runs = languages.runs(file.language, text);
      std::optional<gpui::TextRange> mark;
      if (source.changed() && entry.left && entry.right)
        mark = difference(text, body(file.lines[right ? *entry.left : *entry.right].text));
      for (auto& note : notes)
        if (note.position == pos && note.highlight)
          mark = note.highlight;
      if (mark && mark->first < mark->last) {
        // Intersect emphasis with syntax runs. GPUI requires disjoint ranges.
        std::vector<gpui::TextRun> merged;
        auto append = [&](size_t a, size_t b, std::optional<unsigned> color, bool emphasis) {
          if (a >= b)
            return;
          gpui::TextRun run{a, b};
          run.underline = run.bold = emphasis;
          run.color = color;
          merged.push_back(std::move(run));
        };
        auto cursor = mark->first;
        for (auto& token : code.runs) {
          append(token.first, std::min(token.last, mark->first), token.color, false);
          append(cursor, std::min(token.first, mark->last), {}, true);
          append(std::max(token.first, mark->first), std::min(token.last, mark->last), token.color, true);
          append(std::max(token.first, mark->last), token.last, token.color, false);
          cursor = std::max(cursor, token.last);
        }
        append(cursor, mark->last, {}, true);
        code.runs = std::move(merged);
      }
      scene.add(std::move(code));
    };
    if (mode_ == DiffMode::split) {
      part(Side::original, entry.left, axis(line, 0, line.w * half, false, rtl));
      part(Side::modified, entry.right, axis(line, line.w * half, line.w * half, false, rtl));
    } else if (entry.right)
      part(Side::modified, entry.right, line);
    else
      part(Side::original, entry.left, line);
  });
  clip(s, start, box, first, disabled);
}
}  // namespace gpui_kit
