#include "editing_internal.h"
#include "settings_internal.h"
namespace gpui_kit {
using namespace composition;
namespace {
constexpr unsigned next_match = 114, hover_info = 112, go_to = 123;
constexpr size_t max_actions = 8;
constexpr float popup_width = 250;
constexpr std::string_view fold_mark = " ...";
}  // namespace
Editor::Editor(gpui::TextSystem& sys, bool wrap)
    : system(sys), input(sys, widgets_defaults::width, true, false, wrap), wrapped(wrap) {}
void Editor::index() {
  lines.assign(1, 0);
  for (size_t at = 0; (at = text().find('\n', at)) != std::string::npos;)
    lines.push_back(++at);
  problems.clear();
  tokens.clear();
  actions.clear();
  hint.clear();
  last_match.reset();
}
void Editor::notify() {
  index();
  if (auto fn = changed)
    fn(text());
}
void Editor::set_text(std::string s) {
  unfold();
  detail::replace(input, std::move(s));
  input.clear_history();
  input.select({});
  index();
}
void Editor::select(gpui::TextRange r) {
  editing::check(text(), r);
  unfold();
  input.select(r);
}
void Editor::mark(std::optional<gpui::TextRange> range, std::string s, gpui::TextRange relative) {
  if (read_only || disabled)
    return;
  unfold();
  input.mark(range, std::move(s), relative);
  index();
}
void Editor::commit(std::string s) {
  if (read_only || disabled)
    return;
  unfold();
  input.commit(std::move(s));
  notify();
}
void Editor::cancel() {
  input.cancel();
  index();
}
bool Editor::replace(gpui::TextRange r, std::string s) {
  if (read_only || disabled)
    return false;
  select(r);
  commit(std::move(s));
  return true;
}
bool Editor::find(std::string_view query, bool backwards, bool sensitive, bool whole) {
  if (query.empty())
    return false;
  auto folded = sensitive ? std::string{} : lower(text());
  auto target = sensitive ? std::string(query) : lower(query);
  std::string_view source = sensitive ? text() : folded;
  auto current = input.model().selection();
  auto valid = [&](size_t i) {
    auto end = i + target.size();
    return editing::boundary(source, i) && editing::boundary(source, end) &&
           (!whole || ((!i || !editing::word(source[i - 1])) && (end == source.size() || !editing::word(source[end]))));
  };
  size_t at = std::string::npos;
  for (size_t i = 0; (i = source.find(target, i)) != std::string::npos; ++i) {
    if (!valid(i))
      continue;
    if (backwards) {
      if (i + target.size() <= current.first || at == std::string::npos || at >= current.first)
        at = i;
    } else {
      if (at == std::string::npos)
        at = i;
      if (i >= current.last) {
        at = i;
        break;
      }
    }
  }
  if (at == std::string::npos)
    return false;
  last_match = gpui::TextRange{at, at + target.size()};
  select(*last_match);
  return true;
}
size_t Editor::replace_all(std::string_view query, std::string_view insertion) {
  if (query.empty() || read_only || disabled)
    return 0;
  size_t count = 0, start = 0;
  std::string result;
  while (true) {
    auto pos = text().find(query, start);
    if (pos == std::string::npos)
      break;
    editing::check(text(), {pos, pos + query.size()});
    result.append(text(), start, pos - start);
    result += insertion;
    start = pos + query.size();
    ++count;
  }
  if (count) {
    result.append(text(), start);
    replace({0, text().size()}, std::move(result));
  }
  return count;
}
Rect Editor::candidate() const {
  auto r = input.candidate();
  auto content = Input::editor_content(frame);
  r.x += content.x;
  r.y += content.y;
  return r;
}
bool Editor::transfer(Editor& target, size_t byte, Input::Drop action_type) {
  if (disabled || target.disabled || target.read_only || (read_only && action_type == Input::Drop::move))
    return false;
  if (!input.transfer(target.input, byte, action_type))
    return false;
  target.unfold();
  target.index();
  if (this == &target || action_type == Input::Drop::copy) {
    if (auto fn = target.changed)
      fn(target.text());
    return true;
  }
  unfold();
  index();
  auto destination = target.changed;
  auto result = destination ? target.text() : std::string{};
  if (auto fn = changed)
    fn(text());
  if (destination)
    destination(std::move(result));
  return true;
}
bool Editor::fold(size_t first_line, size_t last_line) {
  if (first_line >= last_line || last_line >= lines.size() || input.model().composition())
    return false;
  hidden = {lines[first_line + 1] - 1, last_line + 1 < lines.size() ? lines[last_line + 1] - 1 : text().size()};
  auto display = text();
  display.replace(hidden.first, hidden.last - hidden.first, fold_mark);
  projection = std::make_unique<Input>(system.get(), widgets_defaults::width, true, false, wrapped);
  detail::replace(*projection, std::move(display));
  projection->select({hidden.first, hidden.first});
  return true;
}
void Editor::unfold() {
  projection.reset();
}
void Editor::diagnostics(std::vector<Diagnostic> data) {
  for (auto& d : data)
    editing::check(text(), d.range);
  problems = std::move(data);
}
void Editor::inline_tokens(std::vector<InputToken> data) {
  size_t end = 0;
  for (auto& token : data) {
    editing::check(text(), token.range);
    if (token.range.first < end || token.range.first == token.range.last)
      throw std::invalid_argument("inline token");
    end = token.range.last;
  }
  tokens = std::move(data);
}
bool Editor::request(bool fixes) {
  auto fn = fixes ? code_actions : completions;
  if (!fn || read_only)
    return false;
  auto next = fn(text(), input.model().selection().last);
  if (next.size() > max_actions)
    next.resize(max_actions);
  for (auto& entry : next)
    editing::check(text(), entry.replace);
  action = 0;
  actions = std::move(next);
  return !actions.empty();
}
bool Editor::handle(const Event& e, Id root, Id target) {
  if (disabled)
    return false;
  auto key = is_binding_key(e);
  if (e.kind == Kind::wheel) {
    auto delta = -e.y * row;
    return (projection ? *projection : input).wheel(delta) != delta;
  }
  if (key && e.code == key_code::escape && (!actions.empty() || !hint.empty() || projection)) {
    actions.clear();
    hint.clear();
    unfold();
    return true;
  }
  if (!actions.empty()) {
    if (key && (e.code == key_code::down || e.code == key_code::up)) {
      action = (action + (e.code == key_code::down ? 1 : actions.size() - 1)) % actions.size();
      return true;
    }
    if ((key && e.code == key_code::enter && !e.repeat) ||
        (is_direct_activation(e) && target > root && target - root <= actions.size())) {
      auto entry = actions[key ? action : size_t(target - root - 1)];
      return replace(entry.replace, std::move(entry.insertion));
    }
  }
  if (projection && e.kind == Kind::down) {
    auto r = Input::editor_content(frame);
    auto offset = projection->hit_test(e.x - r.x, e.y - r.y);
    if (offset > hidden.first)
      offset = offset <= hidden.first + fold_mark.size() ? hidden.first
                                                         : offset - fold_mark.size() + hidden.last - hidden.first;
    select({offset, offset});
    return true;
  }
  if (key || e.kind == Kind::input || e.kind == Kind::replace_text)
    unfold();
  auto selected = input.model().selection();
  if (key && !input.model().composition()) {
    if (e.control && e.code == key_code::space)
      return request(false);
    if (e.control && e.code == '.')
      return request(true);
    if (e.code == hover_info && hover) {
      hint = hover(text(), selected.last);
      return !hint.empty();
    }
    if (e.code == go_to && definition) {
      auto r = definition(text(), selected.last);
      if (!r)
        return false;
      select(*r);
      return true;
    }
    if (e.code == next_match && last_match)
      return find(std::string_view(text()).substr(last_match->first, last_match->last - last_match->first), e.shift);
    if (e.code == key_code::tab && tab_size && !e.shift && !e.control) {
      auto line = *(std::upper_bound(lines.begin(), lines.end(), selected.first) - 1);
      return replace(selected, std::string(tab_size - (selected.first - line) % tab_size, ' '));
    }
    if (e.code == key_code::enter) {
      auto line = *(std::upper_bound(lines.begin(), lines.end(), selected.first) - 1);
      auto end = std::min(selected.first, text().find_first_not_of(" \t", line));
      return replace(selected, "\n" + text().substr(line, end - line));
    }
  }
  bool edit = e.kind == Kind::input || e.kind == Kind::replace_text || e.kind == Kind::backspace ||
              (key && (e.code == key_code::del || (e.control && (e.code == 'Y' || e.code == 'Z')) ||
                       input.model().composition()));
  if (edit && read_only)
    return false;
  if (edit)
    unfold();
  if (e.kind == Kind::input && auto_pairs && !input.model().composition() && e.text.size() == 1) {
    constexpr std::string_view open = "([{", close = ")]}";
    auto at = open.find(e.text.front());
    if (at != std::string_view::npos) {
      input.commit(e.text + input.model().selected_text() + close[at]);
      input.select({selected.first + 1, selected.last + 1});
      notify();
      return true;
    }
  }
  if (!detail::field_event(input, e, frame))
    return false;
  if (edit && key && e.code == key_code::escape)
    index();
  else if (edit)
    notify();
  return true;
}
void Editor::paint(Scene& s, Id root, Rect box, const ThemeTokens& t, Id focus) {
  auto& model = projection ? *projection : input;
  float gutter = line_numbers ? std::min(editing_defaults::gutter, box.w) : 0;
  frame = axis(box, gutter, box.w - gutter, false, rtl);
  auto content = Input::editor_content(frame);
  model.focus(!disabled && focus == root);
  auto node = detail::field(root, frame, model, t, focus == root, disabled);
  node.accessibleName = name;
  node.aria_placeholder(placeholder);
  auto start = s.nodes.size();
  model.paint_editor(s, std::move(node), root + editing_defaults::content);
  auto end = s.nodes.size();
  auto& shape = model.model().shaped();
  for (auto i = start + 1; i < end; ++i) {
    auto& n = s.nodes[i];
    if (!n.textAtOrigin || n.text.empty())
      continue;
    if (!language.empty())
      n.runs = languages.runs(language, n.text, colors);
  }
  if (line_numbers) {
    // A paint fragment can span many logical lines. Locate the first line
    // once, then visit visible source starts, skipping the folded interval.
    auto byte = shape.hit(0, model.scroll_offset());
    if (projection && byte > hidden.first) {
      byte =
          byte <= hidden.first + fold_mark.size() ? hidden.first : byte - fold_mark.size() + hidden.last - hidden.first;
    }
    auto it = std::upper_bound(lines.begin(), lines.end(), byte) - 1;
    while (it != lines.end()) {
      auto offset = *it;
      if (projection && offset > hidden.first) {
        if (offset <= hidden.last) {
          it = std::upper_bound(it, lines.end(), hidden.last);
          continue;
        }
        offset = offset - hidden.last + hidden.first + fold_mark.size();
      }
      auto caret = shape.caret(offset);
      Rect r = axis(box, 0, gutter, false, rtl);
      r.y = content.y + caret.y - model.scroll_offset();
      r.h = caret.h;
      if (r.y >= content.bottom())
        break;
      auto num = label(0, r, t, std::to_string(it - lines.begin() + 1));
      num.foreground = t.muted;
      num.clip = Rect{r.x, content.y, gutter, content.h};
      num.parent = root;
      s.add(std::move(num));
      ++it;
    }
  }
  if (!projection) {
    auto lo = model.hit_test(0, 0), hi = model.hit_test(content.w, content.h);
    auto decorate = [&](gpui::TextRange range, unsigned color, const std::string& tip, bool underline) {
      if (range.last < lo || range.first > hi)
        return;
      for (auto r : shape.selection(std::max(lo, range.first), std::min(hi, range.last))) {
        r.x += content.x - model.horizontal_offset();
        r.y += content.y - model.scroll_offset();
        if (underline) {
          r.y = r.bottom() - 2;
          r.h = 2;
        }
        auto mark = editing::fill(r, color);
        mark.clip = content;
        mark.help = tip;
        mark.fillOpacity = underline ? 1 : half;
        s.add(std::move(mark));
      }
    };
    for (auto& d : problems)
      decorate(d.range, d.severity == Diagnostic::Severity::error ? t.danger : t.accent, d.message, true);
    for (auto& token : tokens)
      decorate(token.range, token.color, token.label, false);
  }
  auto caret = model.candidate();
  caret.x += content.x;
  caret.y += content.y;
  if (!actions.empty() || !hint.empty()) {
    auto menu =
        position(
            caret, box, popup_width, row * float(actions.empty() ? 1 : actions.size()), Placement::bottom, Align::start)
            .bounds;
    if (actions.empty()) {
      auto n = label(0, menu, t, hint);
      n.fillOpacity = 1;
      s.defer(std::move(n), 2);
    } else
      for (size_t i = 0; i < actions.size(); ++i) {
        auto n = Button{root + i + 1, actions[i].label, false, i == action}.present(
            axis(menu, float(i) * row, row, true, false), t);
        n.clip = menu;
        s.defer(std::move(n), 2);
      }
  }
}
}  // namespace gpui_kit
