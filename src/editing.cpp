#include "editing_internal.h"
#include "settings_internal.h"
namespace gpui_kit {
using namespace composition;
bool SelectionModel::select(std::span<const Id> order, Id id, bool toggle, bool extend) {
  auto it = std::ranges::find(order, id);
  if (!id || it == order.end())
    return false;
  auto previous = keys;
  auto base = std::ranges::find(order, anchor_);
  if (!toggle)
    keys.clear();
  if (extend && base != order.end())
    keys.insert(std::min(base, it), std::max(base, it) + 1);
  else {
    anchor_ = id;
    if (!toggle || !keys.erase(id))
      keys.insert(id);
  }
  lead_ = id;
  return previous != keys;
}
void SelectionModel::retain(std::span<const Id> order) {
  std::unordered_set<Id> live(order.begin(), order.end());
  std::erase_if(keys, [&](Id id) {
    return !live.contains(id);
  });
  if (!live.contains(anchor_))
    anchor_ = 0;
  if (!live.contains(lead_))
    lead_ = 0;
}
void SelectionModel::clear() {
  keys.clear();
  anchor_ = lead_ = 0;
}
std::vector<Id> SelectionModel::selected(std::span<const Id> order) const {
  std::vector<Id> result;
  for (auto id : order)
    if (keys.contains(id))
      result.push_back(id);
  return result;
}
namespace {
bool token(char c) {
  return c == '9' || c == 'A' || c == '#' || c == '*';
}
bool matches(char rule, char ch) {
  auto c = static_cast<unsigned char>(ch);
  if (rule == '*')
    return true;
  if (c >= editing::non_ascii)
    return false;
  return rule == '9' ? std::isdigit(c) : rule == 'A' ? std::isalpha(c) : std::isalnum(c);
}
std::string number_text(std::string_view s, char sep, bool mask) {
  std::string digits, fraction;
  bool dot = false, negative = s.starts_with('-');
  for (auto ch : s) {
    if (ch == '.')
      dot = true;
    else if (ch >= '0' && ch <= '9')
      (dot ? fraction : digits).push_back(ch);
  }
  if (digits.empty() && dot)
    digits = "0";
  std::string out = negative ? "-" : "";
  constexpr size_t group = 3;
  for (size_t i = 0; i < digits.size(); ++i) {
    if (mask && sep && i && (digits.size() - i) % group == 0)
      out += sep;
    out += digits[i];
  }
  if (dot && (mask || fraction.find_first_not_of('0') != std::string::npos))
    out += "." + fraction;
  return out;
}
}  // namespace
MaskPattern MaskPattern::number(char sep) {
  MaskPattern result("");
  result.grouping = sep;
  return result;
}
std::string MaskPattern::placeholder() const {
  auto result = pattern;
  for (auto& c : result)
    if (token(c))
      c = '_';
  return result;
}
std::string MaskPattern::convert(std::string_view s, bool format) const {
  if (grouping)
    return number_text(s, *grouping, format);
  if (pattern.empty())
    return std::string(s);
  std::string result;
  size_t i = 0;
  for (auto rule : pattern) {
    if (i == s.size())
      break;
    if (!token(rule)) {
      if (format)
        result += rule;
      if (s[i] == rule)
        ++i;
      continue;
    }
    while (i < s.size()) {
      auto start = i++;
      while (i < s.size() && gpui::is_utf8_continuation(s[i]))
        ++i;
      if (matches(rule, s[start])) {
        result += s.substr(start, i - start);
        break;
      }
    }
  }
  return result;
}
void LanguageRegistry::add(std::string name, LanguageConfig config) {
  if (name.empty())
    throw std::invalid_argument("empty language");
  languages.insert_or_assign(lower(name), std::move(config));
}
std::vector<HighlightSpan> LanguageRegistry::parse(std::string_view lang, std::string_view s) const {
  auto key = lower(lang);
  auto it = languages.find(key);
  if (it == languages.end())
    return highlight(key, s);
  auto& cfg = it->second;
  std::vector<HighlightSpan> spans;
  if (auto parser = cfg.parser) {
    spans = parser(s);
    size_t last = 0;
    for (auto& span : spans) {
      editing::check(s, span.range);
      if (span.range.first == span.range.last || span.range.first < last)
        throw std::invalid_argument("overlapping tokens");
      last = span.range.last;
    }
    return spans;
  }
  using KindType = HighlightSpan::Kind;
  for (size_t i = 0; i < s.size();) {
    auto first = i;
    if (!cfg.line_comment.empty() && s.substr(i).starts_with(cfg.line_comment)) {
      i = std::min(s.size(), s.find('\n', i));
      spans.push_back({{first, i}, KindType::comment});
    } else if (s[i] == '"' || s[i] == '\'') {
      auto quote = s[i++];
      while (i < s.size()) {
        auto c = s[i++];
        if (c == quote)
          break;
        if (c == '\\' && i < s.size())
          ++i;
      }
    } else if (editing::word(s[i])) {
      while (i < s.size() && editing::word(s[i]))
        ++i;
      if (std::isdigit(static_cast<unsigned char>(s[first])))
        spans.push_back({{first, i}, KindType::number});
      else if (std::ranges::find(cfg.keywords, s.substr(first, i - first)) != cfg.keywords.end())
        spans.push_back({{first, i}, KindType::keyword});
    } else
      ++i;
  }
  return spans;
}
std::vector<gpui::TextRun> LanguageRegistry::runs(std::string_view lang,
                                                  std::string_view s,
                                                  HighlightTheme theme) const {
  std::vector<gpui::TextRun> result;
  for (auto span : parse(lang, s)) {
    gpui::TextRun r{span.range.first, span.range.last};
    r.color = span.kind == HighlightSpan::Kind::comment  ? theme.comment
              : span.kind == HighlightSpan::Kind::number ? theme.number
                                                         : theme.keyword;
    result.push_back(std::move(r));
  }
  return result;
}
void InputGroup::paint(Scene& s, Id first, Rect r, const ThemeTokens& t, Id focus) {
  auto& input = source.get();
  auto size = std::min(r.h, r.w / 2);
  float before = leading ? size : 0, after = trailing ? size : 0;
  slot(s, leading, axis(r, 0, before, false, rtl), t, 0, disabled);
  slot(s, trailing, axis(r, r.w - after, after, false, rtl), t, 0, disabled);
  field = axis(r, before, r.w - before - after, false, rtl);
  input.focus(!disabled && focus == first);
  auto n = detail::field(first, field, input, t, focus == first, disabled);
  n.accessibleName = name;
  n.aria_placeholder(mask && placeholder.empty() ? mask->placeholder() : placeholder);
  input.paint_editor(s, std::move(n), first + 1);
}
bool InputGroup::handle(const Event& e) {
  auto& input = source.get();
  if (disabled)
    return false;
  if (mask && (e.kind == Kind::input || e.kind == Kind::replace_text || e.kind == Kind::backspace ||
               (is_binding_key(e) && e.code == key_code::del))) {
    auto text = input.model().text();
    auto r = input.model().selection();
    if (e.kind == Kind::replace_text)
      r = {0, text.size()};
    else if (r.first == r.last) {
      if (e.kind == Kind::backspace && r.first) {
        auto count = mask->unmask(std::string_view(text).substr(0, r.first)).size();
        --r.first;
        while (r.first && (!editing::boundary(text, r.first) ||
                           mask->unmask(std::string_view(text).substr(0, r.first)).size() == count))
          --r.first;
      } else if (e.kind == Kind::key_down && r.last < text.size()) {
        auto count = mask->unmask(std::string_view(text).substr(0, r.last)).size();
        ++r.last;
        while (r.last < text.size() && (!editing::boundary(text, r.last) ||
                                        mask->unmask(std::string_view(text).substr(0, r.last)).size() == count))
          ++r.last;
      }
    }
    text.replace(r.first, r.last - r.first, e.text);
    auto next = mask->mask(text);
    auto cursor = std::min(next.size(), mask->mask(std::string_view(text).substr(0, r.first + e.text.size())).size());
    detail::replace(input, std::move(next));
    input.select({cursor, cursor});
    return true;
  }
  return detail::field_event(input, e, field);
}
}  // namespace gpui_kit
