#include "editing_internal.h"
namespace gpui_kit {
using namespace composition;
namespace {
constexpr size_t marker_length = 3;
constexpr Id copy_button = 3, select_all = 4;
constexpr float menu_width = 96, inspector_width = 288;
std::string_view trim(std::string_view value) {
  auto i = value.find_first_not_of(" \t\r");
  if (i == value.npos)
    return {};
  return value.substr(i, value.find_last_not_of(" \t\r") - i + 1);
}
}  // namespace
bool TouchSelection::handle(const Event& e, Id first, Id target, const std::function<size_t(float, float)>& hit) {
  if (e.kind == Kind::down) {
    dragging = target == first ? anchor <= head : target == first + 1 && anchor > head;
    if (target != first && target != first + 1) {
      head = hit(e.x, e.y);
      if (!e.shift)
        anchor = head;
    }
    return true;
  }
  if (!dragging)
    return false;
  if (e.kind == Kind::cancel) {
    dragging.reset();
    return true;
  }
  if (e.kind != Kind::move && e.kind != Kind::up)
    return false;
  (*dragging ? anchor : head) = hit(e.x, e.y);
  if (e.kind == Kind::up)
    dragging.reset();
  return true;
}
void TouchSelection::paint(Scene& s, Id first, Rect start, Rect end, const ThemeTokens& t) const {
  if (head == anchor)
    return;
  constexpr float size = editing_defaults::handle;
  for (bool trailing : {false, true}) {
    auto r = trailing ? end : start;
    Rect box{(trailing ? r.right() : r.x) - size * half, trailing ? r.bottom() : r.y - size, size, size};
    auto n = Button{first + Id(trailing), ""}.present(box, t);
    n.color = t.accent;
    n.radius = size * half;
    n.tabStop = false;
    n.accessibleName = trailing ? "Selection end" : "Selection start";
    s.add(std::move(n));
  }
}
RichText::RichText(gpui::TextSystem& system) : cache(system) {
  set_text({});
}
void RichText::reset(Document next) {
  auto doc = std::make_shared<Document>(std::move(next));
  auto layout = std::make_unique<InlineFlow>(doc);
  document = std::move(doc);
  flow = std::move(layout);
  marks.clear();
  selection = {};
  tasks.clear();
  metadata.clear();
  for (auto& n : document->nodes)
    if (n.kind == NodeKind::item) {
      auto offset = n.display.first;
      auto label_text = std::string_view(document->display).substr(offset, marker_length);
      if (label_text == "[ ]" || label_text == "[x]") {
        auto pos = document->source.find('[', document->source_bytes.at(offset));
        if (pos != std::string::npos)
          tasks.emplace_back(offset, pos + 1);
      }
    }
}
void RichText::set_text(std::string text) {
  Document d;
  d.display = text;
  d.source = std::move(text);
  d.source_bytes.append(d.display.size(), 0, true);
  d.source_ends.append(d.display.size(), 1, true);
  reset(std::move(d));
}
void RichText::set_markdown(std::string source, const MarkdownExtensions& ext, bool frontmatter) {
  std::vector<std::pair<std::string, std::string>> entries;
  auto body = source;
  if (frontmatter && trim(std::string_view(source).substr(0, source.find('\n'))) == "---") {
    auto pos = source.find('\n');
    while (pos != source.npos) {
      auto start = pos + 1;
      pos = source.find('\n', start);
      auto line = trim(std::string_view(source).substr(start, pos - start));
      if (line == "---") {
        if (!entries.empty())
          body = pos == source.npos ? "" : source.substr(pos + 1);
        break;
      }
      if (line.empty() || line.starts_with('#'))
        continue;
      auto colon = line.find(':');
      if (!colon || colon == line.npos) {
        entries.clear();
        break;
      }
      entries.emplace_back(trim(line.substr(0, colon)), trim(line.substr(colon + 1)));
      if (pos == source.npos)
        entries.clear();
    }
    if (body == source)
      entries.clear();
  }
  reset(markdown(std::move(body), ext));
  metadata = std::move(entries);
}
void RichText::highlight_ranges(std::vector<gpui::TextRange> ranges) {
  for (auto r : ranges)
    editing::check(document->display, r);
  marks = std::move(ranges);
}
void RichText::select(gpui::TextRange r) {
  editing::check(document->display, r);
  selection = {r.first, r.last, {}};
}
std::string RichText::copy(bool raw) const {
  return document->copy(selected(), raw);
}
bool RichText::handle(const Event& e, Id first, Id target) {
  if (disabled)
    return false;
  if (e.kind == Kind::wheel) {
    auto d = -row * e.y;
    return (e.shift ? flow->wheel(d) : flow->scroll(cache, d)) != d;
  }
  auto key = is_binding_key(e);
  if ((key && e.control && e.code == 'A') || (is_activation(e) && target == first + select_all)) {
    select({0, document->display.size()});
    return true;
  }
  if ((key && e.control && e.code == 'C') || (is_activation(e) && target == first + copy_button)) {
    if (auto fn = copy_requested)
      fn(copy(e.shift));
    return true;
  }
  if (key && e.code == key_code::escape) {
    select({});
    return true;
  }
  if (key && (e.code == key_code::right || e.code == key_code::left)) {
    auto& pos = selection.head;
    bool forward = (e.code == key_code::right) != style.rtl;
    auto& text = document->display;
    if (forward ? pos == text.size() : pos == 0)
      return false;
    if (forward && text[pos] == '\n')
      ++pos;
    else if (!forward && text[pos - 1] == '\n')
      --pos;
    else {
      // Use native cluster stops for only the active paragraph.
      auto start = pos ? text.rfind('\n', pos - 1) : std::string::npos;
      start = start == std::string::npos ? 0 : start + 1;
      auto end = text.find('\n', pos);
      auto shape = cache.layout_line(text.substr(start, end - start), style.size, style.rtl);
      pos = start + shape->adjacent_stop(pos - start, forward);
    }
    if (!e.shift)
      selection.anchor = pos;
    flow->reveal(cache, pos);
    return true;
  }
  if (target == first + copy_button || target == first + select_all)
    return false;
  auto hit = [&](float x, float y) {
    return flow->hit(x - frame.x, y - frame.y);
  };
  bool handled = selection.handle(e, first + 1, target, hit);
  if (is_direct_activation(e) && selection.head == selection.anchor) {
    auto at = hit(e.x, e.y);
    for (auto [offset, source] : tasks)
      if (at >= offset && at < offset + marker_length) {
        if (auto fn = task)
          fn(source, document->display[offset + 1] == ' ');
        return true;
      }
    for (auto& [pos, object] : document->objects)
      if (pos == at && object.activate) {
        auto fn = object.activate;
        fn();
        return true;
      }
    for (auto& n : document->nodes)
      if (n.kind == NodeKind::link && at >= n.display.first && at < n.display.last) {
        if (auto fn = link)
          fn(n.target);
        return true;
      }
  }
  return handled;
}
void RichText::paint(Scene& s, Id first, Rect box, const ThemeTokens& t) {
  frame = box;
  flow->layout(cache, box.w, box.h, style);
  auto n = label(first, box, t, name, Role::group);
  n.text.clear();
  n.hitTest = n.tabStop = n.focusable = !disabled;
  n.aria_disabled(disabled);
  s.add(std::move(n));
  auto regions = [&](gpui::TextRange r, unsigned color) {
    auto rects = flow->selection(r);
    for (auto& area : rects) {
      area.x += box.x;
      area.y += box.y;
      auto mark = editing::fill(area, color);
      mark.clip = box;
      mark.fillOpacity = half;
      mark.parent = first;
      s.add(std::move(mark));
    }
    return rects;
  };
  for (auto r : marks)
    regions(r, t.accent);
  auto rects = regions(selected(), t.selection);
  auto start = s.nodes.size();
  flow->paint(s, box, first + editing_defaults::content);
  for (auto& child : std::span(s.nodes).subspan(start)) {
    child.hitTest = child.tabStop = false;
    child.parent = first;
  }
  if (!disabled && touch && !rects.empty()) {
    auto a = rects.front(), b = rects.back();
    selection.paint(s, first + 1, a, b, t);
    if (!selection.dragging) {
      auto menu = position(a, box, 2 * menu_width, row, Placement::top).bounds;
      for (bool all : {false, true}) {
        auto area = axis(menu, all ? menu.w * half : 0, menu.w * half, false, style.rtl);
        s.defer(Button{first + (all ? select_all : copy_button), all ? "Select all" : "Copy"}.present(area, t), 2);
      }
    }
  }
}
void DivInspector::update(const Scene& s) {
  entries.clear();
  for (auto& n : s.nodes)
    if (n.id) {
      auto r = n.clip ? n.clip->intersect(n.bounds) : n.bounds;
      if (!r.is_empty())
        entries.push_back({n.id, n.parent, r, n.role, n.role == Role::edit ? "Edit" : n.accessibleName.str()});
    }
  if (std::ranges::find(entries, selected, &Entry::id) == entries.end())
    selected = 0;
}
bool DivInspector::handle(const Event& e) {
  if (e.kind == Kind::move || e.kind == Kind::down) {
    selected = 0;
    for (auto it = entries.rbegin(); it != entries.rend(); ++it)
      if (it->bounds.contains(e.x, e.y)) {
        selected = it->id;
        break;
      }
    return selected != 0;
  }
  if (!is_binding_key(e))
    return false;
  if (e.code == key_code::escape) {
    selected = 0;
    return true;
  }
  auto it = std::ranges::find(entries, selected, &Entry::id);
  if (it == entries.end() || e.code != key_code::up || !it->parent)
    return false;
  selected = it->parent;
  return true;
}
std::string DivInspector::description() const {
  auto it = std::ranges::find(entries, selected, &Entry::id);
  if (it == entries.end())
    return {};
  return it->name + " #" + std::to_string(selected) + "  " + std::to_string(int(it->bounds.w)) + " x " +
         std::to_string(int(it->bounds.h));
}
void DivInspector::paint(Scene& s, Rect frame, const ThemeTokens& t) const {
  auto it = std::ranges::find(entries, selected, &Entry::id);
  if (it == entries.end())
    return;
  auto border = editing::fill(it->bounds, t.accent);
  border.fillOpacity = 0;
  border.borderWidth = 2;
  border.borderColor = t.accent;
  border.clip = frame;
  s.add(std::move(border));
  auto info = label(0, position(it->bounds, frame, inspector_width, row, Placement::bottom).bounds, t, description());
  info.fillOpacity = 1;
  s.add(std::move(info));
}
}  // namespace gpui_kit
