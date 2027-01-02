#include <gpui_kit/data.h>
#include "composition_internal.h"
#include "settings_internal.h"
namespace gpui_kit {
using namespace composition;
const ListItem& List::item(Id id) const {
  auto p = path(id);
  return sections[p.section].items[p.row];
}
size_t List::pinned_count() const {
  return std::min(frozen(), rows.size());
}
void List::reset(std::vector<ListSection> next) {
  std::unordered_map<Id, IndexPath> index;
  for (size_t i = 0; i < next.size(); ++i) {
    size_t j = 0;
    for (auto& it : next[i].items) {
      if (!it.id || !(it.height > 0) || !std::isfinite(it.height) || !index.emplace(it.id, IndexPath{i, j++}).second)
        throw std::invalid_argument("list item");
    }
  }
  sections = std::move(next);
  paths = std::move(index);
  std::erase_if(values, [&](Id id) {
    return !paths.contains(id) || item(id).disabled;
  });
  secondary = 0;
  rebuild();
}
void List::filter(std::string_view text) {
  auto key = lower(text);
  if (query == key)
    return;
  query = std::move(key);
  current = anchor = 0;
  rebuild();
  layout.wheel(-layout.offset());
}
void List::rebuild() {
  rows.clear();
  numbers.clear();
  positions.clear();
  chrome.clear();
  count = 0;
  Id decoration = std::numeric_limits<Id>::max();
  auto add = [&](const std::string& text) {
    if (text.empty())
      return;
    while (paths.contains(decoration))
      --decoration;
    chrome.emplace(decoration, text);
    rows.push_back(decoration--);
    numbers.push_back(0);
  };
  Id first{};
  for (auto& section : sections) {
    bool started = false;
    for (auto& it : section.items) {
      if (it.hidden || (!query.empty() && lower(it.label).find(query) == std::string::npos))
        continue;
      if (!started)
        add(section.heading);
      started = true;
      positions.emplace(it.id, rows.size());
      rows.push_back(it.id);
      numbers.push_back(++count);
      if (!first && !it.disabled)
        first = it.id;
    }
    if (started)
      add(section.footer);
  }
  if (!positions.contains(current) || item(current).disabled)
    current = first;
  if (!positions.contains(anchor))
    anchor = 0;
  std::vector<Row> sizes;
  double total = 0;
  for (size_t i = pinned_count(); i < rows.size(); ++i) {
    auto id = rows[i];
    auto h = chrome.contains(id) ? row : item(id).height;
    sizes.push_back({id, h});
    total += h;
  }
  held = hold_height ? std::max(held, total) : total;
  if (held > total) {
    while (paths.contains(decoration))
      --decoration;
    sizes.push_back({decoration, held - total});
  }
  layout.reset(sizes, 0, 2);
}
void List::set_selected(std::span<const Id> ids) {
  std::vector<Id> next;
  std::unordered_set<Id> seen;
  for (auto id : ids)
    if (paths.contains(id) && !item(id).disabled && seen.insert(id).second) {
      next.push_back(id);
      if (!multiple)
        break;
    }
  values = std::move(next);
  anchor = 0;
  if (!values.empty() && positions.contains(values.front()))
    current = anchor = values.front();
}
bool List::reveal(Id id) {
  if (!positions.contains(id))
    return false;
  if (positions.at(id) >= pinned_count())
    layout.reveal(id);
  return true;
}
bool List::commit(std::vector<Id> next, Id confirm) {
  auto different = next != values;
  if (different) {
    if (auto allow = will_change; allow && !allow(next))
      return false;
    values = next;
  }
  if (confirm)
    accepted();
  auto done = confirmed;
  if (auto fn = changed; different && fn)
    fn(std::move(next));
  if (confirm && done)
    done(confirm);
  return true;
}
bool List::choose(Id id, const Event& e, bool confirm) {
  if (!positions.contains(id) || item(id).disabled)
    return false;
  secondary = 0;
  current = id;
  reveal(id);
  std::vector<Id> next;
  if (multiple && e.shift && anchor && !confirm) {
    auto a = positions.at(anchor), b = positions.at(id);
    for (auto i = std::min(a, b); i <= std::max(a, b); ++i)
      if (numbers[i] && !item(rows[i]).disabled)
        next.push_back(rows[i]);
  } else {
    anchor = id;
    if (multiple && e.control && !confirm) {
      next = values;
      if (!std::erase(next, id))
        next.push_back(id);
    } else
      next.push_back(id);
  }
  return commit(std::move(next), confirm ? id : 0);
}
bool List::handle(const Event& e, Id target) {
  if (disabled || loading)
    return false;
  auto& bar = layout.scrollbar();
  if (scrollbar_id && target == scrollbar_id && e.kind == Kind::down) {
    bar.press(e.y - viewport.y, viewport.h);
    return true;
  }
  if (bar.dragging()) {
    if (e.kind == Kind::move) {
      bar.drag(e.y - viewport.y, viewport.h);
      return true;
    }
    if (e.kind == Kind::cancel || e.kind == Kind::up) {
      bar.cancel();
      return true;
    }
  }
  if (e.kind == Kind::wheel) {
    auto d = e.scroll ? -e.scroll->pixel_delta(row, {viewport.w, viewport.h}).y : -e.y * row;
    return layout.wheel(d) != d;
  }
  constexpr unsigned f10 = 121;
  bool key = is_binding_key(e);
  if (key && e.shift && e.code == f10)
    target = current;
  if ((key && e.shift && e.code == f10) || (e.kind == Kind::down && e.code == unsigned(gpui::MouseButton::right))) {
    if (!positions.contains(target) || item(target).disabled)
      return false;
    secondary = target;
    if (auto fn = context)
      fn(target);
    return true;
  }
  if (e.kind == Kind::down)
    secondary = 0;
  if (e.kind == Kind::up && e.code == unsigned(gpui::MouseButton::right))
    return false;
  if (is_direct_activation(e) || e.kind == Kind::mouse_double)
    return choose(target, e, !multiple || e.kind == Kind::mouse_double);
  if (!key)
    return false;
  if (e.keyboard_click()) {
    auto action = e;
    action.control = multiple && e.code == key_code::space;
    return !e.repeat && choose(current, action, e.code == key_code::enter);
  }
  if (multiple && e.control && e.code == 'A') {
    std::vector<Id> all;
    for (auto id : rows)
      if (!chrome.contains(id) && !item(id).disabled)
        all.push_back(id);
    return commit(std::move(all), 0);
  }
  constexpr unsigned page_up = 33, page_down = 34;
  bool page = e.code == page_up || e.code == page_down;
  const bool forward = e.code == key_code::down || e.code == key_code::home || e.code == page_down;
  if (!forward && !page && e.code != key_code::up && e.code != key_code::end)
    return false;
  size_t i = forward ? 0 : rows.size();
  if (current && e.code != key_code::home && e.code != key_code::end)
    i = positions.at(current) + size_t(forward);

  double distance = 0;
  Id candidate{};
  while (forward ? i < rows.size() : i > 0) {
    auto id = rows[forward ? i++ : --i];
    if (chrome.contains(id) || item(id).disabled)
      continue;
    candidate = id;
    distance += item(id).height;
    if (!page || distance >= viewport.h)
      break;
  }
  if (!candidate)
    return false;
  if (e.shift && multiple)
    return choose(candidate, e, false);
  current = candidate;
  reveal(candidate);
  return true;
}
void List::paint(Scene& s, Id root, Rect box, const ThemeTokens& t, Id focus, Role role) {
  auto n = label(root, box, t, name, role);
  n.text.clear();
  n.hitTest = n.tabStop = n.focusable = !disabled;
  n.aria_disabled(disabled);
  n.color = t.surface;
  n.fillOpacity = 1;
  if (focus == root) {
    n.borderWidth = 1;
    n.borderColor = t.accent;
  }
  auto index = s.nodes.size();
  s.add(std::move(n));
  if (loading || !count) {
    s.add(label(0, box, t, loading ? "Loading..." : "No results"));
    return;
  }
  auto draw = [&](Scene& scene, Id id, Rect r, const ThemeTokens& theme) {
    if (chrome.contains(id)) {
      scene.add(label(0, r, theme, chrome.at(id), Role::heading));
      return;
    }
    if (!positions.contains(id))
      return;
    auto& it = item(id);
    bool selected = std::ranges::find(values, id) != values.end();
    auto node = label(id, r, theme, it.label, role == Role::tree ? Role::treeItem : Role::row);
    node.position_in_set(int(numbers[positions.at(id)]), int(count))
        .aria_selected(selected)
        .aria_disabled(disabled || it.disabled);
    node.hitTest = !disabled && !it.disabled;
    node.parent = root;
    node.fillOpacity = 1;
    node.rtl = rtl;
    node.align = gpui::TextAlign::leading;
    node.color = selected || secondary == id ? theme.selection : theme.surface;
    if (!node.hitTest)
      node.foreground = theme.disabled;
    if (id == current && box.intersects(r)) {
      scene.nodes[index].activeDescendant = id;
      if (focus == root) {
        node.borderWidth = 1;
        node.borderColor = t.accent;
      }
    }
    if (it.content)
      node.text.clear();
    decorate(node, id);
    scene.add(std::move(node));
    slot(scene, it.content, r, t, id, disabled || it.disabled);
  };
  auto begin = s.nodes.size();
  auto mask = box;
  for (size_t i = 0; i < pinned_count() && box.h > 0; ++i) {
    auto h = float(item(rows[i]).height);
    draw(s, rows[i], {box.x, box.y, box.w, h}, t);
    box.y += h;
    box.h -= h;
  }
  clip(s, begin, mask, root);
  if (box.h > 0) {
    begin = s.nodes.size();
    viewport = box;
    layout.paint(s, box, t, draw);
    auto& bar = layout.scrollbar();
    if (scrollbar_id && bar.limit() > 0) {
      constexpr float width = 6;
      auto [pos, len] = bar.thumb(box.h);
      auto thumb = label(scrollbar_id,
                         {rtl ? box.x : box.right() - width, box.y + float(pos), width, float(len)},
                         t,
                         name + " scroll",
                         Role::slider);
      thumb.text.clear();
      thumb.hitTest = !disabled;
      thumb.fillOpacity = 1;
      thumb.color = t.muted;
      thumb.aria_numeric_value(bar.offset()).aria_min_numeric_value(0).aria_max_numeric_value(bar.limit());
      s.add(std::move(thumb));
    }
    clip(s, begin, box, root);
  }
}
SearchableList::SearchableList(gpui::TextSystem& system) : editor(system, widgets_defaults::width) {}
std::string_view SearchableList::query() const {
  return editor.model().text();
}
void SearchableList::set_query(std::string text) {
  detail::replace(editor, std::move(text));
  filter(query());
}
bool SearchableList::handle(const Event& e, Id first, Id target) {
  if (disabled)
    return false;
  if (target == first && e.kind != Kind::wheel &&
      !(is_binding_key(e) && (e.code == key_code::up || e.code == key_code::down || e.code == key_code::enter))) {
    if (!detail::field_event(editor, e, field))
      return false;
    filter(query());
    return true;
  }
  return List::handle(e, target);
}
void SearchableList::paint(Scene& s, Id first, Rect box, const ThemeTokens& t, Id focus) {
  field = box;
  field.h = std::min(row, box.h);
  editor.focus(focus == first);
  auto input = detail::field(first, field, editor, t, focus == first, disabled);
  input.accessibleName = name;
  input.aria_placeholder("Search");
  editor.paint_editor(s, std::move(input), first + 2);
  box.y += field.h;
  box.h -= field.h;
  if (box.h > 0)
    List::paint(s, first + 1, box, t, focus == first ? first + 1 : focus);
}
bool Combobox::open() {
  if (disabled || showing)
    return false;
  showing = pending = true;
  if (!selected().empty()) {
    auto id = selected().front();
    set_selected(selected());
    reveal(id);
  }
  return true;
}
bool Combobox::dismiss() {
  if (!showing)
    return false;
  showing = false;
  pending = true;
  return true;
}
bool Combobox::handle(const Event& e, Id first, Id target) {
  if (disabled)
    return false;
  if (target == first &&
      (is_direct_activation(e) ||
       (is_binding_key(e) && !e.repeat && (e.keyboard_click() || e.code == key_code::down || e.code == key_code::up))))
    return showing ? dismiss() : open();
  if (!showing)
    return false;
  if (e.kind == Kind::key_down && e.repeat && e.code == key_code::enter)
    return false;
  if (is_binding_key(e) && e.code == key_code::escape)
    return dismiss();
  if (e.kind == Kind::down && target != first && target != first + 1 && target != first + 2 &&
      (!scrollbar_id || target != scrollbar_id) && !owns(target))
    return dismiss();
  if (multiple &&
      ((is_direct_activation(e) && owns(target)) || (is_binding_key(e) && e.code == key_code::enter && !e.repeat))) {
    auto toggle = e;
    toggle.control = true;
    return choose(is_binding_key(e) ? cursor() : target, toggle, false);
  }
  return SearchableList::handle(e, first + 1, target);
}
void Combobox::paint(Scene& s, Id first, Rect trigger, Rect view, const ThemeTokens& t, Id focus) {
  std::string value;
  for (auto id : selected()) {
    if (!value.empty())
      value += ", ";
    value += item(id).label;
  }
  auto button = Button{first, value.empty() ? name : value, disabled}.present(trigger, t, focus == first);
  button.accessibleName = name;
  button.aria_value(value).aria_expanded(showing);
  button.ellipsis = true;
  s.add(std::move(button));
  if (pending) {
    s.focus_on_commit(showing ? first + 1 : first);
    pending = false;
  }
  if (!showing)
    return;
  constexpr float max_rows = 7;
  auto h = std::min(max_rows * row, std::max(trigger.y - view.y, view.bottom() - trigger.bottom()));
  if (h <= 0)
    return;
  auto box = position(trigger, view, trigger.w, h, Placement::bottom, Align::start).bounds;
  Scene popup;
  SearchableList::paint(popup, first + 1, box, t, focus);
  for (auto& node : popup.nodes)
    s.defer(std::move(node), 2);
}
}  // namespace gpui_kit
