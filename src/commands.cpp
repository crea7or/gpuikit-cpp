#include "composition_internal.h"
#include "settings_internal.h"
#include <gpui_kit/overlays.h>
namespace gpui_kit {
using namespace composition;
namespace {
using overlay_defaults::menu_row;
constexpr unsigned f10 = 121;
constexpr int menu_layer = 20000;
bool actionable(const gpui::MenuItem& i) {
  return i.enabled && (i.id || !i.children.empty()) && !NativeMenu::is_separator(i);
}
bool right_click(const Event& e) {
  return e.kind == Kind::mouse_press && e.code == static_cast<unsigned>(gpui::MouseButton::right);
}
void hint(Scene& s, Element& n, Rect box, const ThemeTokens& t, const std::string& text, int layer) {
  if (text.empty())
    return;
  n.accelerator = text;
  auto note = label(0, box, t, text);
  note.align = gpui::TextAlign::trailing;
  note.foreground = t.muted;
  note.clip = n.clip;
  if (layer)
    s.defer(std::move(note), layer);
  else
    s.add(std::move(note));
}
}  // namespace
bool PopupMenu::push(std::vector<gpui::MenuItem> items) {
  auto it = std::ranges::find_if(items, [](auto& i) {
    return i.checked && actionable(i);
  });
  if (it == items.end())
    it = std::ranges::find_if(items, actionable);
  if (it == items.end())
    return false;
  auto index = static_cast<size_t>(it - items.begin());
  levels.push_back({std::move(items), index});
  focus_pending = true;
  return true;
}
bool PopupMenu::open(Rect box, Id trigger) {
  levels.clear();
  hits.clear();
  focus_pending = false;
  restore = trigger;
  anchor = box;
  return push(menu.items());
}
bool PopupMenu::dismiss() {
  if (!expanded())
    return false;
  levels.clear();
  hits.clear();
  focus_pending = true;
  return true;
}
bool PopupMenu::enter(size_t depth, size_t index, bool hover) {
  auto& level = levels.at(depth);
  auto& item = level.items.at(index);
  if (!actionable(item))
    return false;
  if (hover && level.cursor == index && levels.size() > depth + 1)
    return false;
  std::erase_if(hits, [&](const auto& pair) {
    return pair.second.depth > depth;
  });
  levels.resize(depth + 1);
  level.cursor = index;
  level.reveal = true;
  focus_pending = true;
  if (!item.children.empty())
    return push(item.children);
  if (hover)
    return true;
  auto id = item.id;
  dismiss();
  return menu.invoke(id);
}
bool PopupMenu::handle(const Event& e, Id target) {
  if (!expanded())
    return false;
  auto hit = hits.find(target);
  if (hit != hits.end() && (is_direct_activation(e) || e.kind == Kind::move)) {
    auto [depth, index] = hit->second;
    if (depth >= levels.size() || index >= levels[depth].items.size())
      return false;
    return enter(depth, index, e.kind == Kind::move);
  }
  if (e.kind == Kind::down && hit == hits.end()) {
    dismiss();
    return occlude;
  }
  if (e.kind == Kind::cancel)
    return dismiss();
  if (e.kind == Kind::wheel) {
    auto& level = levels.at(hit == hits.end() ? levels.size() - 1 : std::min(hit->second.depth, levels.size() - 1));
    level.reveal = false;
    return scroll(level.offset, level.limit, e.y * menu_row);
  }
  if (!is_binding_key(e))
    return false;
  auto& level = levels.back();
  auto close_key = rtl ? key_code::right : key_code::left;
  auto open_key = rtl ? key_code::left : key_code::right;
  if (e.code == key_code::escape || e.code == close_key) {
    if (levels.size() == 1)
      return dismiss();
    levels.pop_back();
    hits.clear();
    focus_pending = true;
    return true;
  }
  if (e.code == open_key && level.items[level.cursor].children.empty())
    return false;
  if (e.code == open_key || e.keyboard_click()) {
    if (e.repeat)
      return true;
    return enter(levels.size() - 1, level.cursor, false);
  }
  if (e.code != key_code::up && e.code != key_code::down && e.code != key_code::home && e.code != key_code::end)
    return false;
  auto count = level.items.size();
  bool forward = e.code == key_code::down || e.code == key_code::home;
  if (e.code == key_code::home)
    level.cursor = count - 1;
  if (e.code == key_code::end)
    level.cursor = 0;
  for (size_t k = 0; k < count; ++k) {
    level.cursor = (level.cursor + (forward ? 1 : count - 1)) % count;
    if (actionable(level.items[level.cursor]))
      break;
  }
  level.reveal = focus_pending = true;
  return true;
}
bool PopupMenu::context(const Event& e, Id trigger, Rect box) {
  if (right_click(e))
    return open({e.x, e.y, 0, 0}, trigger);
  if (is_binding_key(e) && e.shift && e.code == f10)
    return open({rtl ? box.right() : box.x, box.bottom(), 0, 0}, trigger);
  return false;
}
bool PopupMenu::dropdown(const Event& e, Id trigger, Rect box) {
  if (!is_activation(e) && !(is_binding_key(e) && !e.repeat && e.code == key_code::down))
    return false;
  return expanded() ? dismiss() : open(box, trigger);
}
void PopupMenu::paint(Scene& s, Id first, Rect viewport, const ThemeTokens& t) {
  hits.clear();
  menu_focus = restore;
  auto trigger = anchor;
  for (size_t d = 0; d < levels.size(); ++d) {
    auto& level = levels[d];
    auto h = menu_row * float(level.items.size());
    auto side = d == 0 ? Placement::bottom : rtl ? Placement::left : Placement::right;
    auto area = position(trigger, viewport, width, h, side, Align::start, rtl).bounds;
    level.limit = std::max(0.f, h - area.h);
    if (level.reveal)
      level.offset = reveal_axis(level.offset, float(level.cursor) * menu_row, menu_row, area.h);
    level.offset = std::clamp(level.offset, 0.f, level.limit);
    level.reveal = false;
    auto parent = first++;
    auto layer = menu_layer + static_cast<int>(d) * 3;
    Element frame{parent, area, "", Role::group, t.surface};
    frame.shadowBlur = t.shadow;
    frame.tabStop = frame.hitTest = false;
    frame.accessibleName = label;
    s.defer(std::move(frame), layer);
    for (size_t i = 0; i < level.items.size(); ++i) {
      auto id = first++;
      auto& item = level.items[i];
      bool selected = i == level.cursor;
      Rect box{area.x, area.y + float(i) * menu_row - level.offset, area.w, menu_row};
      if (selected) {
        trigger = box;
        menu_focus = id;
      }
      if (!box.intersects(area))
        continue;
      hits[id] = {d, i};
      if (NativeMenu::is_separator(item)) {
        box.y += menu_row * half;
        box.h = 1;
        auto line = composition::label(id, box, t, "");
        line.fillOpacity = 1;
        line.color = t.border;
        line.clip = area;
        s.defer(std::move(line), layer + 1);
        continue;
      }
      bool submenu = !item.children.empty();
      auto style = styles.contains(item.id) ? styles.at(item.id) : MenuStyle{};
      std::string text = item.title;
      if (item.checked)
        text = "✓ " + text;
      if (!style.icon.empty())
        text = style.icon + " " + text;
      if (submenu)
        text += rtl ? "  ‹" : "  ›";
      auto node = Button{id, text, !actionable(item), selected}.present(box, t);
      node.role = item.id || submenu ? Role::menuItem : Role::label;
      node.clip = area;
      node.parent = parent;
      node.ellipsis = true;
      node.tabStop &= selected && d + 1 == levels.size();
      node.rtl = rtl;
      node.accessibleName = style.accessible_name.empty() ? item.title : style.accessible_name;
      if (style.danger && actionable(item))
        node.foreground = t.danger;
      if (submenu)
        node.aria_expanded(selected && d + 1 < levels.size());
      if (item.checked)
        node.selected = true;
      node.accelerator = style.shortcut;
      s.defer(std::move(node), layer + 1);
      hint(s, s.nodes.back(), box, t, style.shortcut, layer + 2);
    }
  }
  if (std::exchange(focus_pending, false))
    s.focus_on_commit(menu_focus);
}
bool AppMenuBar::handle(const Event& e, Id target, Id focus) {
  auto item = std::ranges::find_if(items, [&](auto& i) {
    return i.trigger.id == target;
  });
  if (item != items.end() && !item->trigger.disabled && bounds.contains(target)) {
    if (e.kind == Kind::down)
      return true;
    if (is_activation(e) || (e.kind == Kind::move && popup.expanded() && current != target)) {
      if (current == target && popup.expanded())
        return popup.dismiss();
      if (!popup.expanded())
        context = focus;
      current = target;
      popup.menu = item->menu;
      popup.label = item->trigger.label;
      return popup.open(bounds.at(target), context);
    }
  }
  return popup.handle(e, target);
}
void AppMenuBar::paint(Scene& s, Id first, Rect bar, Rect viewport, const ThemeTokens& t) {
  bounds.clear();
  auto x = bar.x;
  for (auto& i : items) {
    auto w = std::min(
        bar.right() - x,
        i.trigger.extent > 0 ? i.trigger.extent : std::max(menu_row, float(i.trigger.label.size()) * t.font_size));
    auto area = Rect{x, bar.y, w, bar.h};
    x += w;
    bounds.emplace(i.trigger.id, area);
    bool active = current == i.trigger.id && popup.expanded();
    auto n = command(i.trigger, area, t, active);
    n.aria_expanded(active);
    s.add(std::move(n));
  }
  if (!bounds.contains(current))
    popup.dismiss();
  popup.paint(s, first, viewport, t);
}
CommandPalette::CommandPalette(gpui::TextSystem& system) : editor(system, widgets_defaults::width) {}
std::string_view CommandPalette::query() const {
  return editor.model().text();
}
const CommandEntry& CommandPalette::entry(size_t i) const {
  auto p = rows.at(i);
  return groups.at(p.group).items.at(p.item);
}
Id CommandPalette::selection() const {
  return cursor ? entry(*cursor).item.id : 0;
}
void CommandPalette::reset(std::vector<CommandGroup> model) {
  std::set<Id> ids;
  for (auto& g : model)
    for (auto& i : g.items)
      if (!i.item.id || !ids.insert(i.item.id).second)
        throw std::invalid_argument("command id");
  auto old = selection();
  groups = std::move(model);
  cursor.reset();
  filter(false);
  for (size_t i = 0; i < rows.size(); ++i)
    if (entry(i).item.id == old && !entry(i).item.disabled)
      cursor = i;
}
void CommandPalette::filter(bool notify) {
  auto old = selection();
  filtered = filterable && searchable;
  auto needle = filtered ? lower(query()) : std::string{};
  rows.clear();
  cursor.reset();
  offset = 0;
  reveal = true;
  for (size_t g = 0; g < groups.size(); ++g)
    for (size_t i = 0; i < groups[g].items.size(); ++i) {
      auto& command = groups[g].items[i];
      if (!needle.empty() && lower(command.item.label).find(needle) == std::string::npos &&
          lower(command.keywords).find(needle) == std::string::npos)
        continue;
      if (!cursor && !command.item.disabled)
        cursor = rows.size();
      rows.push_back({g, i});
    }
  if (!notify)
    return;
  auto id = selection();
  auto changed = query_changed;
  auto select = selected;
  std::string text(query());
  if (id != old && select)
    select(id);
  if (changed)
    changed(std::move(text));
}
void CommandPalette::set_query(std::string value) {
  if (query() == value)
    return;
  detail::replace(editor, std::move(value));
  filter(true);
}
void CommandPalette::choose(size_t index) {
  if (cursor == index)
    return;
  cursor = index;
  reveal = true;
  if (auto fn = selected)
    fn(selection());
}
bool CommandPalette::confirm(size_t index) {
  auto& command = entry(index).item;
  if (command.disabled || loading)
    return false;
  auto id = command.id;
  auto run = command.clicked;
  auto notify = confirmed;
  choose(index);
  if (run)
    run();
  if (notify)
    notify(id);
  return true;
}
bool CommandPalette::handle(const Event& e, Id first, Id target) {
  if (is_binding_key(e)) {
    if (e.code == key_code::escape) {
      if (auto fn = cancelled)
        fn();
      return true;
    }
    if (e.code == key_code::enter && e.keyboard_click())
      return e.repeat || (cursor && confirm(*cursor));
    if (e.code == key_code::up || e.code == key_code::down) {
      if (!cursor)
        return false;
      bool forward = e.code == key_code::down;
      auto i = *cursor;
      for (size_t k = 0; k < rows.size(); ++k) {
        i = (i + (forward ? 1 : rows.size() - 1)) % rows.size();
        if (!entry(i).item.disabled) {
          choose(i);
          return true;
        }
      }
    }
  }
  if (e.kind == Kind::wheel) {
    reveal = false;
    return scroll(offset, limit, e.y * menu_row);
  }
  if (target == first && searchable) {
    std::string before(query());
    if (!detail::field_event(editor, e, field))
      return false;
    if (before != query())
      filter(true);
    return true;
  }
  for (size_t i = 0; i < rows.size(); ++i)
    if (entry(i).item.id == target && !entry(i).item.disabled) {
      if (e.kind == Kind::move) {
        choose(i);
        return true;
      }
      if (is_direct_activation(e))
        return confirm(i);
    }
  return false;
}
void CommandPalette::paint(Scene& s, Id first, Rect box, const ThemeTokens& t, Id focus) {
  if (filtered != (filterable && searchable))
    filter(false);
  if (searchable) {
    field = {box.x, box.y, box.w, std::min(box.h, row)};
    editor.focus(focus == first);
    auto input = detail::field(first, field, editor, t, focus == first, false);
    input.accessibleName = placeholder;
    input.aria_placeholder(placeholder);
    if (cursor)
      input.activeDescendant = selection();
    editor.paint_editor(s, std::move(input), first + 1);
    box.y += field.h;
    box.h -= field.h;
  } else {
    group_node(s, first, box, t, placeholder, Role::list);
    s.nodes.back().tabStop = true;
  }
  if (loading || rows.empty()) {
    s.add(label(0, box, t, loading ? "…" : empty));
    return;
  }
  auto title = [&](size_t i) {
    return (!i || rows[i - 1].group != rows[i].group) && !groups[rows[i].group].title.empty();
  };
  float height = 0;
  for (size_t i = 0; i < rows.size(); ++i) {
    if (title(i))
      height += menu_row;
    if (reveal && cursor == i)
      offset = reveal_axis(offset, height, menu_row, box.h);
    height += menu_row;
  }
  reveal = false;
  limit = std::max(0.f, height - box.h);
  offset = std::clamp(offset, 0.f, limit);
  auto y = box.y - offset;
  auto needle = filtered && highlight_matches ? lower(query()) : std::string{};
  auto start = s.nodes.size();
  for (size_t i = 0; i < rows.size() && y < box.bottom(); ++i) {
    if (title(i)) {
      s.add(label(0, {box.x, y, box.w, menu_row}, t, groups[rows[i].group].title, Role::heading));
      y += menu_row;
    }
    Rect area{box.x, y, box.w, menu_row};
    y += menu_row;
    if (!area.intersects(box))
      continue;
    auto& item = entry(i);
    auto n = command(item.item, area, t, cursor == i);
    n.tabStop = false;
    n.role = Role::row;
    n.align = gpui::TextAlign::leading;
    n.position_in_set(static_cast<int>(i + 1), static_cast<int>(rows.size()));
    if (!needle.empty()) {
      auto match = lower(n.text).find(needle);
      if (match != std::string::npos) {
        gpui::TextRun run{match, match + needle.size(), t.font_size};
        run.bold = true;
        run.color = t.accent;
        n.runs.push_back(std::move(run));
      }
    }
    s.add(std::move(n));
    hint(s, s.nodes.back(), area, t, item.shortcut, 0);
    slot(s, item.content, area, t, item.item.id);
  }
  clip(s, start, box, first);
}
}  // namespace gpui_kit
