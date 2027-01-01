#include <bit>
#include "key_codes.h"
#include <gpui_kit/events.h>
#include <gpui_kit/text.h>
#include "markdown_flags.h"

#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <functional>
#include <numeric>
#include <ranges>
// This C header has no linkage guard. Its own includes come first, above.
extern "C" {
#include <entity.h>
}
namespace gpui_kit {
void SourceOffsets::append(size_t count, size_t value, bool linear) {
  if (!count)
    return;
  if (runs.empty() || runs.back().linear != linear ||
      runs.back().value + (linear ? length - runs.back().first : 0) != value)
    runs.push_back({length, value, linear});
  length += count;
}
void SourceOffsets::pop_back() {
  if (--length == runs.back().first)
    runs.pop_back();
}
size_t SourceOffsets::at(size_t index) const {
  if (index >= length)
    throw std::out_of_range("source offset");
  const auto& run = *std::prev(std::ranges::upper_bound(runs, index, {}, &Run::first));
  return run.value + (run.linear ? index - run.first : 0);
}
namespace {
constexpr auto max_source_bytes = 65536;
constexpr auto comment_color = 0x8192a3u;
constexpr auto number_color = 0x277c60u;
constexpr auto keyword_color = 0x9955ccu;
constexpr auto alphabet_size = 26;
constexpr auto last_control = 0x9f;
constexpr auto delete_code = 0x7f;
constexpr auto space_code = 0x20;
constexpr auto surrogate_last = 0xdfff;
constexpr auto surrogate_first = 0xd800;
constexpr auto max_scalar = 0x10ffff;
constexpr auto payload_bits = 6;
constexpr auto two_payloads = 12;
constexpr auto three_payloads = 18;
constexpr auto four_byte_prefix = 0xf0;
constexpr auto three_byte_prefix = 0xe0;
constexpr auto four_byte_min = 0x10000;
constexpr auto two_byte_prefix = 0xc0;
constexpr auto three_byte_min = 0x800;
constexpr auto continuation = 0x80;
constexpr auto payload_mask = 0x3f;
constexpr auto editor_padding = 12;
}  // namespace

void Input::filter_line_breaks(std::string& s, gpui::TextRange* relative) const {
  if (multiline || s.find_first_of("\r\n") == s.npos)
    return;
  if (relative) {
    if (relative->first > relative->last)
      throw std::out_of_range("marked selection");
    // The IME reports offsets in UTF-16 units of the unfiltered string.
    const auto original = *relative;
    size_t units = 0;
    for (char c : s) {
      if (gpui::is_utf8_continuation(c))
        continue;
      if (c == '\r' || c == '\n') {
        if (units < original.first)
          --relative->first;
        if (units < original.last)
          --relative->last;
      }
      units += static_cast<unsigned char>(c) >= four_byte_prefix ? 2 : 1;
    }
  }
  std::erase_if(s, [](char c) {
    return c == '\r' || c == '\n';
  });
}
void Input::mark(std::optional<gpui::TextRange> utf16, std::string s, gpui::TextRange relative) {
  filter_line_breaks(s, &relative);
  interrupt();
  client.compose(utf16, std::move(s), relative);
  if (!client.composition())
    spelling.clear();
  reveal();
}
void Input::commit(std::string s) {
  interrupt();
  filter_line_breaks(s);
  client.change(std::move(s));
  spelling.clear();
  reveal();
}
void Input::paste(gpui::Clipboard& c) {
  if (auto s = c.read())
    commit(*s);
}
bool Input::handle(const gpui::Event& e) {
  using gpui::Kind;
  if (e.kind == Kind::input || e.kind == Kind::backspace) {
    edit(e);
    return true;
  }
  if (e.kind == Kind::replace_text) {
    // Accessibility clients can replace the value during a composition.
    if (client.composition())
      cancel();
    select({0, client.text().size()});
    commit(e.text);
    return true;
  }
  if (!is_binding_key(e))
    return false;
  if (client.composition() && e.code != key_code::enter && e.code != key_code::escape)
    return false;
  if (e.control && e.code == 'Z')
    return e.shift ? redo() : undo();
  if (e.control && e.code == 'Y')
    return redo();
  if (e.control && e.code == 'A') {
    select({0, client.text().size()});
    return true;
  }
  if (e.code >= key_code::end && e.code <= key_code::down) {
    move(e.code, e.shift, e.control);
    return true;
  }
  if (e.code == key_code::del) {
    edit(e);
    return true;
  }
  if (e.code == key_code::enter && client.composition()) {
    client.finish();
    interrupt();
    spelling.clear();
    reveal();
    return true;
  }
  if (e.code == key_code::escape && client.composition()) {
    cancel();
    return true;
  }
  return false;
}
void Input::viewport_size(float w, float h) {
  w = std::max(1.f, w);
  h = std::max(0.f, h);
  if (w == shaped_width && h == viewport)
    return;
  if (w != shaped_width) {
    visual.clear();
    visual_pin.reset();
    client.resize(w);
    shaped_width = w;
  }
  viewport = h;
  reveal();
}
void Input::prepare_view(float width, float height, bool allow_pan) {
  viewport_size(width, height);
  if (allow_pan && !wrap && !pans) {
    pans = true;
    pan();
  }
}
std::string Input::display_text() const {
  return masked ? std::string(client.shaped().stops().size() - 1, '*') : client.text();
}
gpui::Element Input::present(gpui::Id id, float w, float cap) {
  // Hosts can pass content width or full editor width. Only reuse the
  // painted inset when the same editor was actually laid out at this width.
  const bool full_box = multiline && painted_id == id && painted_width == w;
  painted_id.reset();
  const float width = full_box ? editor_content({0, 0, w, cap}).w : w;
  prepare_view(multiline ? width : w - editor_padding, cap - editor_padding, !multiline);
  const auto& shape = client.shaped();
  gpui::Element e{id, {0, 0, w, std::min(cap, shape.height() + editor_padding)}, display_text(), gpui::Role::edit};
  if (!multiline && across > 0) {
    // Keep the full accessible value. In a right-to-left line the clipped
    // left edge is the logical suffix, not the prefix.
    auto first = shape.hit(across, 0);
    const bool reversed = !masked && shape.caret(0).x > shape.caret(e.text.size()).x;
    if (shape.caret(first).x < across)
      first = shape.adjacent_stop(first, !reversed);
    const auto& stops = shape.stops();
    const auto count = masked ? static_cast<size_t>(std::ranges::lower_bound(stops, first) - stops.begin()) : first;
    gpui::TextRun hidden{reversed ? count : 0, reversed ? e.text.size() : count};
    if (hidden.first < hidden.last) {
      if (reversed)
        across = shape.caret(first).x;
      hidden.object = gpui::InlineMetrics{std::max(0.f, shape.caret(first).x - across), 0, 0};
      e.runs.push_back(std::move(hidden));
    }
  }
  e.wrap = wrap;
  e.automationId = "input-" + std::to_string(id);
  return e;
}
namespace {
constexpr std::string_view replacement = "\xef\xbf\xbd";
void append_utf8(std::string& out, uint32_t code) {
  auto tail = [&](unsigned shift) {
    out += static_cast<char>(continuation | ((code >> shift) & payload_mask));
  };
  if (code < continuation) {
    out += static_cast<char>(code);
  } else if (code < three_byte_min) {
    out += static_cast<char>(two_byte_prefix | (code >> payload_bits));
    tail(0);
  } else if (code < four_byte_min) {
    out += static_cast<char>(three_byte_prefix | (code >> two_payloads));
    tail(payload_bits);
    tail(0);
  } else {
    out += static_cast<char>(four_byte_prefix | (code >> three_payloads));
    tail(two_payloads);
    tail(payload_bits);
    tail(0);
  }
}
// Follow markdown-rs, which replaces control characters and invalid scalars.
bool displayable(uint32_t code) {
  return code <= max_scalar && !(code >= surrogate_first && code <= surrogate_last) &&
         !(code < space_code && code != '\t' && code != '\n' && code != '\f' && code != '\r') &&
         !(code >= delete_code && code <= last_control);
}
// The parser passes a complete reference, including '&' and ';'.
std::string decode_entity(std::string_view reference) {
  std::string out;
  if (reference.starts_with("&#") && reference.ends_with(';')) {
    auto digits = reference.substr(2, reference.size() - 3);
    const bool hex = digits.starts_with('x') || digits.starts_with('X');
    if (hex)
      digits.remove_prefix(1);
    uint32_t code = 0;
    const auto* const end = digits.data() + digits.size();
    const auto parsed = std::from_chars(digits.data(), end, code, hex ? 16 : 10);
    if (parsed.ec == std::errc{} && parsed.ptr == end && displayable(code))
      append_utf8(out, code);
    else
      out = replacement;
    return out;
  }
  const auto* entity = entity_lookup(reference.data(), reference.size());
  if (!entity)
    return std::string(reference);
  for (const auto code : entity->codepoints)
    if (code)
      append_utf8(out, code);
  return out;
}
std::string attribute(const MD_ATTRIBUTE& a) {
  std::string out;
  if (!a.size)
    return out;
  const std::string_view text(a.text, a.size);
  // The parser terminates the offsets with the attribute size.
  const auto end = std::ranges::find(a.substr_offsets, std::unreachable_sentinel, a.size);
  const std::span offsets(a.substr_offsets, std::next(end));
  const std::span types(a.substr_types, offsets.size() - 1);
  for (size_t i = 0; i < types.size(); ++i) {
    const auto first = offsets[i];
    const auto part = text.substr(first, offsets[i + 1] - first);
    if (types[i] == MD_TEXT_ENTITY)
      out += decode_entity(part);
    else if (types[i] == MD_TEXT_NULLCHAR)
      out += replacement;
    else
      out += part;
  }
  return out;
}
struct List {
  bool ordered;
  unsigned start;
  uint64_t next;
};
// Rust numbers the outer list and letters the nested ones.
std::string ordinal(const List& list, size_t depth) {
  if (depth == 0 || list.start == 0)
    return std::to_string(list.next) + ". ";
  std::string label;
  for (auto n = list.next; n > 0; n = (n - 1) / alphabet_size)
    label.insert(label.begin(), static_cast<char>((depth == 1 ? 'A' : 'a') + (n - 1) % alphabet_size));
  return label + ". ";
}
// Only materialize a bounded number of trailing blanks across all tables.
constexpr size_t filled_cells = 1024;
constexpr size_t source_bytes_per_filled_cell = 8;
struct Parser {
  Document doc;
  // Blank cells wait until the row shows whether they separate any content.
  size_t blank_cells = 0, spare_cells = filled_cells;
  size_t columns = 0, remaining = 0;
  bool cell_waiting = false, row_has_cells = false;
  std::vector<List> lists;
  std::exception_ptr error;
  std::vector<std::optional<size_t>> stack;
  bool break_line = false;
  bool in_code = false;
  std::string indent;
  size_t cursor = 0;
  template <class F>
  static int guard(void* data, F fn) noexcept {
    auto& p = *static_cast<Parser*>(data);
    try {
      fn(p);
      return 0;
    } catch (...) {
      p.error = std::current_exception();
      return 1;
    }
  }
  void add(std::string_view s, size_t offset, bool original = false, size_t end = 0) {
    if (original) {
      // Each displayed byte is one source byte.
      doc.source_bytes.append(s.size(), offset, true);
      doc.source_ends.append(s.size(), offset + 1, true);
      doc.display += s;
      return;
    }
    auto& source = doc.source;
    if (s == "\n" || s == " ") {
      auto start = source.find_first_of("\r\n", offset);
      if (start != source.npos) {
        offset = start;
        end = start + 1;
        if (source[start] == '\r' && end < source.size() && source[end] == '\n')
          ++end;
      }
    } else if (s == "\t") {
      auto sep = source.find_first_of("|\r\n", offset);
      if (sep != source.npos && source[sep] == '|') {
        offset = sep;
        end = sep + 1;
      }
    }
    cursor = end = std::max(offset, end);
    substitute(s, offset, end);
  }
  // Text inside code can still contain NUL characters.
  void add_source(std::string_view s, size_t offset) {
    for (auto nul = s.find('\0'); nul != s.npos; nul = s.find('\0')) {
      add(s.substr(0, nul), offset, true);
      offset += nul;
      substitute(replacement, offset, offset + 1);
      ++offset;
      s.remove_prefix(nul + 1);
    }
    add(s, offset, true);
  }
  // Map every displayed byte to the whole source construct it came from.
  void substitute(std::string_view s, size_t first, size_t last) {
    doc.source_bytes.append(s.size(), first, false);
    doc.source_ends.append(s.size(), last, false);
    doc.display += s;
  }
  // The parser expands the indentation of a code line into spaces of its own.
  // Map them to the source whitespace before the line's content.
  void flush_indent(std::optional<size_t> content) {
    if (indent.empty())
      return;
    const std::string_view source = doc.source;
    auto first = cursor, last = cursor;
    if (content) {
      const auto before = source.substr(0, *content).find_last_not_of(" \t");
      first = before == source.npos ? 0 : before + 1;
      last = *content;
    } else {
      last = std::min(source.find_first_not_of(" \t", cursor), source.size());
    }
    substitute(std::exchange(indent, {}), first, last);
  }
  void flush() {
    if (break_line && !doc.display.empty() && doc.display.back() != '\n')
      add("\n", cursor);
    break_line = false;
  }
  void begin(std::optional<NodeKind> kind, std::string target = {}) {
    if (!kind) {
      stack.emplace_back();
      return;
    }
    flush();
    stack.emplace_back(doc.nodes.size());
    doc.nodes.push_back({*kind, {doc.display.size(), 0}, std::move(target)});
  }
  void finish() {
    if (auto index = stack.back())
      doc.nodes[*index].display.last = doc.display.size();
    stack.pop_back();
  }
  void finish_cell() {
    finish();
    add("\t", cursor);
    row_has_cells = true;
  }
  void add_blank_cells(size_t count) {
    for (; count; --count) {
      begin(NodeKind::cell);
      finish_cell();
    }
  }
  // Called before the content of a cell.
  void open_cell() {
    if (!std::exchange(cell_waiting, false))
      return;
    add_blank_cells(std::exchange(blank_cells, 0));
    begin(NodeKind::cell);
  }
  void finish_row() {
    const auto count = std::min(std::exchange(blank_cells, 0) + remaining, spare_cells);
    spare_cells -= count;
    add_blank_cells(count);
    // Remove the separator after the last cell of this row.
    if (std::exchange(row_has_cells, false)) {
      doc.display.pop_back();
      doc.source_bytes.pop_back();
      doc.source_ends.pop_back();
    }
  }
  static int block(MD_BLOCKTYPE type, void* detail, void* data) {
    return guard(data, [&](Parser& p) {
      using enum NodeKind;
      switch (type) {
        case MD_BLOCK_P:
          p.begin(paragraph);
          break;
        case MD_BLOCK_H:
          p.begin(heading);
          break;
        case MD_BLOCK_UL:
          p.begin(list);
          p.lists.push_back({false, 0, 0});
          break;
        case MD_BLOCK_OL: {
          p.begin(list);
          const auto start = static_cast<MD_BLOCK_OL_DETAIL*>(detail)->start;
          p.lists.push_back({true, start, start});
          break;
        }
        case MD_BLOCK_LI: {
          p.begin(item);
          auto li = static_cast<MD_BLOCK_LI_DETAIL*>(detail);
          auto& source = p.doc.source;
          auto marker = source.find_first_not_of(" \r\n\t>", p.cursor);
          if (marker == source.npos)
            marker = p.cursor;
          auto end = li->is_task ? size_t(li->task_mark_offset) + 2 : source.find_first_of(" \t\r\n", marker);
          if (end == source.npos)
            end = marker;
          while (end < source.size() && (source[end] == ' ' || source[end] == '\t'))
            ++end;
          auto& current = p.lists.back();
          std::string label = "• ";
          if (li->is_task)
            label = li->task_mark == ' ' ? "[ ] " : "[x] ";
          else if (current.ordered)
            label = ordinal(current, p.lists.size() - 1);
          ++current.next;
          p.add(label, marker, false, end);
          break;
        }
        case MD_BLOCK_QUOTE:
          p.begin(quote);
          break;
        case MD_BLOCK_CODE:
          p.in_code = true;
          p.begin(code, attribute(static_cast<MD_BLOCK_CODE_DETAIL*>(detail)->lang));
          break;
        case MD_BLOCK_TABLE:
          p.columns = static_cast<MD_BLOCK_TABLE_DETAIL*>(detail)->col_count;
          p.begin(table);
          break;
        case MD_BLOCK_TR:
          p.remaining = p.columns;
          p.begin({});
          break;
        case MD_BLOCK_TH:
        case MD_BLOCK_TD:
          --p.remaining;
          p.cell_waiting = true;
          break;
        default:
          p.begin({});
          break;
      }
    });
  }
  static int leave_block(MD_BLOCKTYPE type, void*, void* data) {
    return guard(data, [&](Parser& p) {
      if (type == MD_BLOCK_TD || type == MD_BLOCK_TH) {
        if (std::exchange(p.cell_waiting, false))
          ++p.blank_cells;
        else
          p.finish_cell();
        return;
      }
      if (type == MD_BLOCK_TR)
        p.finish_row();
      if (type == MD_BLOCK_CODE)
        p.in_code = false;
      p.finish();
      if (type == MD_BLOCK_UL || type == MD_BLOCK_OL)
        p.lists.pop_back();
      p.break_line = true;
    });
  }
  static int span(MD_SPANTYPE type, void* detail, void* data) {
    return guard(data, [&](Parser& p) {
      using enum NodeKind;
      p.open_cell();
      switch (type) {
        case MD_SPAN_A:
          p.begin(link, attribute(static_cast<MD_SPAN_A_DETAIL*>(detail)->href));
          break;
        case MD_SPAN_IMG:
          p.begin(image, attribute(static_cast<MD_SPAN_IMG_DETAIL*>(detail)->src));
          break;
        case MD_SPAN_DEL:
          p.begin(strike);
          break;
        case MD_SPAN_STRONG:
          p.begin(strong);
          break;
        case MD_SPAN_EM:
          p.begin(emphasis);
          break;
        case MD_SPAN_CODE:
          p.begin(inline_code);
          break;
        default:
          p.begin({});
          break;
      }
    });
  }
  static int text(MD_TEXTTYPE type, const char* s, MD_SIZE n, void* data) {
    return guard(data, [&](Parser& p) {
      p.open_cell();
      p.flush();
      if (type == MD_TEXT_BR || type == MD_TEXT_SOFTBR) {
        p.add(type == MD_TEXT_BR ? "\n" : " ", p.cursor);
        return;
      }
      // MD4C reports a NUL in a code block here and again with the next text.
      if (p.in_code && type == MD_TEXT_NULLCHAR)
        return;
      auto base = std::bit_cast<uintptr_t>(p.doc.source.data());
      auto offset = std::bit_cast<uintptr_t>(s) - base;
      bool original = offset <= p.doc.source.size() && n <= p.doc.source.size() - offset;
      if (p.in_code && type == MD_TEXT_CODE && !original && std::string_view(s, n) != "\n") {
        p.indent.append(s, n);
        return;
      }
      p.flush_indent(original ? std::optional<size_t>(offset) : std::nullopt);
      if (type == MD_TEXT_NULLCHAR)
        p.add("�", p.cursor, false, std::min(p.cursor + 1, p.doc.source.size()));
      else if (type == MD_TEXT_ENTITY && original)
        p.substitute(decode_entity({s, n}), offset, offset + n);
      else if (original)
        p.add_source({s, n}, offset);
      else
        p.add({s, n}, p.cursor);
      if (original)
        p.cursor = offset + n;
    });
  }
};
}  // namespace
Document markdown(std::string source, const MarkdownExtensions& ext) {
  if (source.size() > std::numeric_limits<MD_SIZE>::max())
    throw std::length_error("markdown");
  Parser p;
  p.doc.source = std::move(source);
  p.spare_cells += p.doc.source.size() / source_bytes_per_filled_cell;
  p.doc.revision = ext.context.revision;
  MD_PARSER parser{};
  parser.flags = detail::markdown_flags;
  parser.enter_block = Parser::block;
  parser.leave_block = Parser::leave_block;
  parser.enter_span = Parser::span;
  parser.leave_span = [](MD_SPANTYPE, void*, void* data) {
    return Parser::guard(data, [](Parser& state) {
      state.finish();
    });
  };
  parser.text = Parser::text;
  if (md_parse(p.doc.source.data(), static_cast<MD_SIZE>(p.doc.source.size()), &parser, &p)) {
    if (p.error)
      std::rethrow_exception(p.error);
    throw std::runtime_error("markdown parse failed");
  }
  p.doc.source_bytes.append(1, p.doc.source.size(), true);
  for (auto& node : p.doc.nodes) {
    auto a = node.display.first, b = node.display.last;
    node.source.first = p.doc.source_bytes.at(a);
    node.source.last = a == b ? node.source.first : std::min(p.doc.source.size(), p.doc.source_ends.at(b - 1));
    for (auto& plugin : ext.plugins) {
      auto r = node.display;
      if (auto object = plugin(ext.context, node, std::string_view(p.doc.display).substr(r.first, r.last - r.first))) {
        if ((p.doc.object_ranges.empty() || p.doc.object_ranges.rbegin()->second.last <= r.first) && r.last > r.first &&
            object->height >= object->baseline && object->baseline >= 0 && object->width >= 0 &&
            std::isfinite(object->width + object->height)) {
          p.doc.objects.emplace(r.first, std::move(*object));
          p.doc.object_ranges.emplace(r.first, r);
        }
        break;
      }
    }
  }
  return std::move(p.doc);
}
namespace {
// Sweep the style boundaries once. Testing every span against every style is
// quadratic in the number of links and emphasized words.
std::vector<gpui::TextRun> style_runs(std::span<const MarkdownNode> nodes, float size) {
  enum Style : size_t { bold, italic, strike, underline, style_count };
  struct Edge {
    size_t at;
    Style style;
    bool begin;
  };
  std::vector<Edge> edges;
  for (const auto& node : nodes) {
    Style style{};
    switch (node.kind) {
      case NodeKind::heading:
      case NodeKind::strong:
        style = bold;
        break;
      case NodeKind::emphasis:
        style = italic;
        break;
      case NodeKind::strike:
        style = Style::strike;
        break;
      case NodeKind::link:
        style = underline;
        break;
      default:
        continue;
    }
    if (node.display.last <= node.display.first)
      continue;
    edges.push_back({node.display.first, style, true});
    edges.push_back({node.display.last, style, false});
  }
  std::ranges::sort(edges, {}, &Edge::at);
  std::vector<gpui::TextRun> runs;
  std::array<size_t, style_count> open{};
  size_t previous = 0;
  for (const auto& edge : edges) {
    const bool styled = std::ranges::any_of(open, std::identity{});
    if (styled && edge.at > previous) {
      gpui::TextRun run{previous, edge.at, size};
      run.bold = open[bold] > 0;
      run.italic = open[italic] > 0;
      run.strike = open[Style::strike] > 0;
      run.underline = open[underline] > 0;
      runs.push_back(std::move(run));
    }
    previous = edge.at;
    // Unsigned wrap is harmless: every opened style closes at a later edge.
    if (edge.begin)
      ++open.at(edge.style);
    else
      --open.at(edge.style);
  }
  return runs;
}
}  // namespace
gpui::Element Document::present(gpui::Id id, gpui::Rect box, float size) const {
  gpui::Element e{id, box, display, gpui::Role::label};
  e.wrap = true;
  e.fontSize = size;
  e.textAtOrigin = true;
  e.runs = runs(size);
  return e;
}
std::vector<gpui::TextRun> Document::runs(float size) const {
  auto styles = style_runs(nodes, size);
  for (auto& node : nodes) {
    auto r = node.display;
    if (node.kind != NodeKind::code || r.first == r.last)
      continue;
    auto code = std::string_view(display).substr(r.first, r.last - r.first);
    for (auto span : highlight(node.target, code)) {
      gpui::TextRun run{r.first + span.range.first, r.first + span.range.last, size};
      using enum HighlightSpan::Kind;
      run.color = span.kind == keyword ? keyword_color : span.kind == number ? number_color : comment_color;
      styles.push_back(std::move(run));
    }
  }
  std::ranges::sort(styles, {}, &gpui::TextRun::first);
  std::vector<gpui::TextRun> result;
  size_t cursor = 0, index = 0;
  auto emit = [&](size_t end) {
    while (index < styles.size() && styles[index].first < end) {
      auto run = styles[index];
      run.first = std::max(cursor, run.first);
      run.last = std::min(end, run.last);
      if (run.first < run.last)
        result.push_back(std::move(run));
      if (styles[index].last > end)
        break;
      ++index;
    }
  };
  for (auto& [start, child] : objects) {
    emit(start);
    cursor = object_ranges.at(start).last;
    gpui::TextRun run{start, cursor, size};
    run.object = gpui::InlineMetrics{child.width, child.height, child.baseline};
    result.push_back(std::move(run));
  }
  emit(display.size());
  return result;
}
std::string Document::copy(gpui::TextRange r, bool raw) const {
  if (r.first > r.last || r.last > display.size())
    throw std::out_of_range("selection");
  for (auto i : {r.first, r.last})
    if (i < display.size() && gpui::is_utf8_continuation(display[i]))
      throw std::invalid_argument("UTF-8 boundary");
  if (!raw) {
    auto cursor = r.first;
    std::string result;
    for (auto it = objects.lower_bound(cursor); it != objects.end() && it->first < r.last; ++it) {
      auto span = object_ranges.at(it->first);
      if (span.first < cursor || span.last > r.last)
        continue;
      result.append(display, cursor, span.first - cursor);
      result += it->second.fallback;
      cursor = span.last;
    }
    result.append(display, cursor, r.last - cursor);
    return result;
  }
  if (r.first == r.last)
    return {};
  if (!r.first && r.last == display.size())
    return source;
  auto start = source_bytes.at(r.first);
  auto end = std::min(source.size(), source_ends.at(r.last - 1));
  return source.substr(start, end > start ? end - start : 0);
}
TextView::TextView(std::shared_ptr<const Document> doc, gpui::TextSystem& system, float width, bool rtl)
    : document(std::move(doc)) {
  if (!document)
    throw std::invalid_argument("document");
  reflow(system, width, rtl);
}
void TextView::reflow(gpui::TextSystem& system, float width, bool rtl) {
  visual.clear();
  layout = system.shape_styled(
      {document->display, std::max(width, 1.f), true, gpui::uiDefaults::fontSize, rtl, document->runs()});
}
std::vector<gpui::Rect> TextView::rectangles() const {
  auto range = selection();
  return layout->selection(range.first, range.last);
}
void TextView::pointer(gpui::Kind kind, float x, float y, bool extend) {
  using gpui::Kind;
  if (kind == Kind::cancel) {
    dragging = false;
    return;
  }
  if (kind == Kind::down) {
    dragging = true;
    active = layout->hit(x, y);
    if (!extend)
      anchor = active;
  } else if (dragging && (kind == Kind::move || kind == Kind::up)) {
    active = layout->hit(x, y);
    if (kind == Kind::up)
      dragging = false;
  }
}
void TextView::move(bool right, bool extend) {
  active = visual.step(*layout, active, right, !extend && active != anchor ? std::optional{anchor} : std::nullopt);
  if (!extend)
    anchor = active;
}
bool TextView::activate(float x, float y, const std::function<void(std::string_view)>& open) const {
  if (anchor != active)
    return false;
  for (auto& node : document->nodes) {
    auto r = node.display;
    auto object = document->objects.find(r.first);
    if (object != document->objects.end() && document->object_ranges.at(r.first).last != r.last)
      continue;
    if (object == document->objects.end() && node.kind != NodeKind::link)
      continue;
    for (auto rect : layout->selection(r.first, r.last))
      if (rect.contains(x, y)) {
        if (object != document->objects.end() && object->second.activate) {
          auto action = object->second.activate;
          action();
          return true;
        }
        if (node.kind == NodeKind::link && open) {
          auto target = node.target;
          open(target);
          return true;
        }
      }
  }
  return false;
}
void TextSelection::detach(gpui::Id key) {
  if (auto found = orders.find(key); found != orders.end()) {
    entries.erase(found->second);
    orders.erase(found);
  }
}
void TextSelection::attach(size_t order, gpui::Id key, std::shared_ptr<const Document> doc) {
  if (!doc)
    throw std::invalid_argument("document");
  attach_lazy(order, key, [doc = std::move(doc)] {
    return doc;
  });
}
void TextSelection::attach_lazy(size_t order, gpui::Id key, std::function<std::shared_ptr<const Document>()> load) {
  if (!load)
    throw std::invalid_argument("document loader");
  auto loader = std::make_shared<const Entry::Loader>(std::move(load));
  auto existing = orders.find(key);
  auto occupied = entries.find(order);
  if (occupied != entries.end() && occupied->second.key != key) {
    auto other = occupied->second.key;
    auto replacement = existing == orders.end() ? order : existing->second;
    if (existing == orders.end()) {
      while (entries.contains(replacement)) {
        if (replacement == std::numeric_limits<size_t>::max())
          throw std::overflow_error("selection order");
        ++replacement;
      }
      while (replacement > order) {
        auto& entry = entries.at(replacement - 1);
        orders.at(entry.key) = replacement;
        entries.insert_or_assign(replacement, std::move(entry));
        --replacement;
      }
    } else {
      orders.at(other) = replacement;
      entries.at(replacement) = std::move(occupied->second);
    }
  } else if (existing != orders.end() && existing->second != order)
    entries.erase(existing->second);
  orders[key] = order;
  entries.insert_or_assign(order, Entry{key, std::move(loader)});
}
std::string TextSelection::copy(Endpoint a, Endpoint b, bool raw) const {
  auto find = [&](auto k) {
    return orders.contains(k) ? entries.find(orders.at(k)) : entries.end();
  };
  auto first = find(a.key), last = find(b.key);
  if (first == entries.end() || last == entries.end())
    return {};
  if (first->first > last->first || (first == last && a.byte > b.byte)) {
    std::swap(first, last);
    std::swap(a, b);
  }
  // Loaders may detach or reorder entries, including their own.
  const std::vector<std::pair<size_t, Entry>> snapshot(first, std::next(last));
  std::string result;
  for (const auto& entry : snapshot) {
    auto doc = (*entry.second.load)();
    if (!doc)
      return {};
    auto& d = *doc;
    if (entry.first != snapshot.front().first)
      result += '\n';
    result +=
        d.copy({entry.second.key == a.key ? a.byte : 0, entry.second.key == b.key ? b.byte : d.display.size()}, raw);
  }
  return result;
}
std::vector<HighlightSpan> highlight(std::string_view lang, std::string_view s) {
  std::vector<HighlightSpan> out;
  if (s.size() > max_source_bytes || (lang != "cpp" && lang != "c++" && lang != "rs" && lang != "rust"))
    return out;
  for (size_t i = 0; i < s.size();) {
    auto start = i;
    if (s.substr(i, 2) == "//") {
      i = std::min(s.size(), s.find('\n', i));
      out.push_back({{start, i}, HighlightSpan::Kind::comment});
      continue;
    }
    while (i < s.size() && (std::isalnum(static_cast<unsigned char>(s[i])) || s[i] == '_'))
      ++i;
    if (start == i) {
      ++i;
      continue;
    }
    auto word = s.substr(start, i - start);
    if (std::isdigit(static_cast<unsigned char>(word.front())))
      out.push_back({{start, i}, HighlightSpan::Kind::number});
    else if (word == "int" || word == "auto" || word == "fn" || word == "let" || word == "return" || word == "if" ||
             word == "else" || word == "struct")
      out.push_back({{start, i}, HighlightSpan::Kind::keyword});
  }
  return out;
}
}  // namespace gpui_kit
