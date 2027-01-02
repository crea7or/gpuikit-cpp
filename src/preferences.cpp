#include "composition_internal.h"
#include "settings_internal.h"
namespace gpui_kit {
using namespace composition;
namespace {
struct Matches {
  std::string term;
  bool accepts(const SettingItem& i) const {
    auto& f = i.field;
    return !f.hidden &&
           (term.empty() || lower(f.label).find(term) != std::string::npos ||
            lower(f.description).find(term) != std::string::npos || lower(i.keywords).find(term) != std::string::npos);
  }
  bool accepts(const SettingGroup& g) const {
    return std::ranges::any_of(g.items, [&](auto& i) {
      return accepts(i);
    });
  }
  bool accepts(const SettingPage& p) const {
    return std::ranges::any_of(p.groups, [&](auto& g) {
      return accepts(g);
    });
  }
};
template <class Visit>
void each_visible(const Settings& state, Visit visit) {
  Matches filter{lower(state.query())};
  for (auto& p : state.pages)
    if (!filter.term.empty() || p.id == state.selected_page())
      for (auto& g : p.groups)
        for (auto& i : g.items)
          if (filter.accepts(i))
            visit(i);
}
template <class Visit>
void walk(std::vector<SidebarItem>& items, size_t depth, Visit& visit) {
  for (auto& i : items) {
    visit(i, depth);
    if (i.expanded)
      walk(i.children, depth + 1, visit);
  }
}
std::vector<CommandItem> commands(Sidebar& side) {
  std::vector<CommandItem> list;
  auto add = [&](SidebarItem& i, size_t) {
    list.push_back(i.item);
  };
  for (auto& g : side.groups)
    walk(g.items, 0, add);
  return list;
}
}  // namespace
SettingField::SettingField(Id id, Checkbox& value) {
  render = [id, &value](Scene& s, Rect area, const ThemeTokens& t, Id, Rect) {
    auto n = value.present(id, "", area);
    n.color = t.surface;
    n.foreground = t.foreground;
    s.add(std::move(n));
  };
  route = [&value](const Event& e, Id, Rect) {
    return value.handle(e);
  };
}
SettingField::SettingField(Id id, Switch& value) {
  render = [id, &value](Scene& s, Rect area, const ThemeTokens& t, Id, Rect) {
    area.w = std::min(area.w, compact);
    value.paint(s, id, area, "", t, Time{duration});
  };
  route = [&value](const Event& e, Id, Rect) {
    return value.handle(e);
  };
}
SettingField::SettingField(Id id, Input& value) {
  render = [id, &value](Scene& s, Rect area, const ThemeTokens& t, Id focus, Rect) {
    value.focus(id == focus);
    value.paint_editor(s, detail::field(id, area, value, t, id == focus, false), id + 1);
  };
  route = [&value](const Event& e, Id, Rect area) {
    return detail::field_event(value, e, area);
  };
}
SettingField::SettingField(Id id, NumberInput& value) {
  render = [id, &value](Scene& s, Rect area, const ThemeTokens& t, Id focus, Rect) {
    value.paint(s, id, area, t, id == focus);
  };
  route = [id, &value](const Event& e, Id target, Rect area) {
    return value.handle(e, id, target, area);
  };
}
SettingField::SettingField(Id id, Select& value) {
  render = [id, &value](Scene& s, Rect area, const ThemeTokens& t, Id, Rect viewport) {
    value.paint(s, id, area, viewport, t);
  };
  route = [id, &value, skip = false](const Event& e, Id target, Rect) mutable {
    if (skip && e.click) {
      skip = false;
      return true;
    }
    if (e.kind == Kind::key_down)
      skip = e.keyboard_click() && e.code == key_code::enter;
    if (target == id && is_activation(e)) {
      if (value.expanded()) {
        value.dismiss();
        return true;
      }
      return value.open();
    }
    return value.handle(e, target);
  };
}
Content SettingField::content(Id focus, Rect viewport) {
  if (!render)
    return {};
  return [this, focus, viewport](Scene& s, Rect area, const ThemeTokens& t) {
    bounds = area;
    render(s, area, t, focus, viewport);
  };
}
bool SettingField::handle(const Event& e, Id id) {
  return route && route(e, id, bounds);
}
Settings::Settings(gpui::TextSystem& system) : search(system, rail) {}
std::string_view Settings::query() const {
  return search.model().text();
}
void Settings::set_query(std::string value) {
  detail::replace(search, std::move(value));
  offset = 0;
  pending = 0;
}
std::vector<Id> Settings::results() const {
  std::vector<Id> ids;
  each_visible(*this, [&](auto& i) {
    ids.push_back(i.field.id);
  });
  return ids;
}
void Settings::reset_visible() const {
  std::vector<std::function<void()>> callbacks;
  each_visible(*this, [&](auto& i) {
    if (i.reset && !i.field.disabled)
      callbacks.push_back(i.reset);
  });
  for (auto& fn : callbacks)
    fn();
}
bool Settings::select(Id id) {
  for (auto& p : pages) {
    auto it = std::ranges::find(p.groups, id, &SettingGroup::id);
    if (p.id != id && it == p.groups.end())
      continue;
    page = p.id;
    p.folded = false;
    group = it == p.groups.end() ? 0 : id;
    pending = group ? group : p.id;
    offset = 0;
    return true;
  }
  return false;
}
bool Settings::reveal_item(Id id) {
  for (auto& p : pages)
    for (auto& g : p.groups)
      for (auto& i : g.items)
        if (i.field.id == id && !i.field.hidden) {
          set_query({});
          page = p.id;
          p.folded = false;
          group = g.id;
          pending = id;
          return true;
        }
  return false;
}
bool Settings::handle(const Event& e, Id first, Id target) {
  if (auto it = owner.find(target); it != owner.end()) {
    for (auto& p : pages)
      for (auto& g : p.groups)
        for (auto& i : g.items)
          if (i.field.id == it->second && !i.field.disabled && !i.field.hidden)
            if (i.editor.handle(e, target))
              return true;
  }
  if (is_binding_key(e) && e.code == key_code::escape && !query().empty()) {
    set_query({});
    return true;
  }
  if (e.kind == Kind::wheel) {
    pending = 0;
    if (!scroll(offset, limit, e.y * row))
      return false;
    for (auto [id, y] : positions)
      if (y <= offset)
        group = id;
    return true;
  }
  if (searchable && target == first) {
    if (!detail::field_event(search, e, search_rect))
      return false;
    offset = 0;
    pending = 0;
    return true;
  }
  if (is_activation(e)) {
    for (auto& p : pages)
      if (p.id == target && page == target) {
        p.folded = !p.folded;
        return true;
      }
    return select(target);
  }
  if (!is_binding_key(e))
    return false;
  Matches filter{lower(query())};
  std::vector<CommandItem> entries;
  for (auto& p : pages)
    if (filter.accepts(p)) {
      entries.push_back({p.id, p.title});
      if (!p.folded)
        for (auto& g : p.groups)
          if (filter.accepts(g))
            entries.push_back({g.id, g.title});
    }
  RovingFocus cursor;
  if (!cursor.move(e, target, entries, true, false))
    return false;
  restore = cursor.active;
  return select(restore);
}
void Settings::paint(Scene& s, Id first, Rect box, const ThemeTokens& t, Id focus) {
  if (!pages.empty() && std::ranges::find(pages, page, &SettingPage::id) == pages.end())
    select(pages.front().id);
  auto w = std::min(rail, box.w * half);
  Rect menu{box.x, box.y, w, box.h};
  Rect body{box.x + w + t.spacing, box.y, std::max(0.f, box.w - w - t.spacing), box.h};
  auto y = menu.y;
  if (searchable) {
    search_rect = {menu.x, y, w, row};
    search.focus(focus == first);
    auto input = detail::field(first, search_rect, search, t, focus == first, false);
    input.accessibleName = placeholder;
    input.aria_placeholder(placeholder);
    search.paint_editor(s, std::move(input), first + 1);
    y += row;
  }
  Matches filter{lower(query())};
  std::string section;
  auto menu_start = s.nodes.size();
  for (auto& p : pages)
    if (filter.accepts(p)) {
      if (!p.section.empty() && section != p.section) {
        section = p.section;
        s.add(label(0, {menu.x, y, w, row}, t, section, Role::heading));
        y += row;
      }
      auto n = Button{p.id, p.title, false, page == p.id}.present({menu.x, y, w, row}, t, p.id == focus);
      n.aria_expanded(!p.folded);
      s.add(std::move(n));
      y += row;
      if (!p.folded)
        for (auto& g : p.groups)
          if (filter.accepts(g)) {
            s.add(Button{g.id, g.title, false, group == g.id}.present(
                {menu.x + t.spacing, y, w - t.spacing, row}, t, g.id == focus));
            y += row;
          }
    }
  auto rows = std::span(s.nodes).subspan(menu_start);
  auto target = restore ? restore : focus;
  for (auto& n : rows)
    if (n.id && n.id == target)
      menu_offset = reveal_axis(menu_offset, n.bounds.y - menu.y, row, menu.h);
  menu_offset = std::clamp(menu_offset, 0.f, std::max(0.f, y - menu.bottom()));
  for (auto& n : rows)
    n.bounds.y -= menu_offset;
  clip(s, menu_start, menu);
  if (restore)
    s.focus_on_commit(std::exchange(restore, Id{}));
  struct Block {
    const SettingGroup* group;
    Form form;
    float y, height;
  };
  std::vector<Block> blocks;
  owner.clear();
  positions.clear();
  float height = 0;
  for (auto& p : pages)
    if (!filter.term.empty() || p.id == page) {
      if (pending == p.id)
        offset = height;
      for (auto& g : p.groups)
        if (filter.accepts(g)) {
          Block b{&g, {}, height, row};
          positions.emplace_back(g.id, height);
          if (pending == g.id)
            offset = height;
          b.form.footer = g.footer;
          b.form.footer_width = body.w;
          for (auto& i : g.items)
            if (filter.accepts(i)) {
              auto& f = i.field;
              if (pending == f.id)
                offset = height + b.height;
              if (!pending && focus == f.id && focus != last_field)
                offset = reveal_axis(offset, height + b.height, row, body.h);
              b.form.fields.push_back(f);
              if (auto field = i.editor.content(focus, box)) {
                b.form.fields.back().control = [&, field, id = f.id](
                                                   Scene& scene, Rect area, const ThemeTokens& theme) {
                  auto start = scene.nodes.size();
                  field(scene, area, theme);
                  for (auto& n : std::span(scene.nodes).subspan(start))
                    if (n.id)
                      owner[n.id] = id;
                };
              }
              b.height += row + ((f.error.empty() && f.description.empty()) ? 0 : t.font_size + t.spacing);
            }
          if (g.footer)
            b.height += row;
          height += b.height + t.spacing;
          blocks.push_back(std::move(b));
        }
    }
  limit = std::max(0.f, height - body.h);
  offset = std::clamp(offset, 0.f, limit);
  for (auto& b : blocks) {
    Rect area{body.x, body.y + b.y - offset, body.w, b.height};
    auto start = s.nodes.size();
    GroupBox frame{
        b.group->title, b.group->variant.value_or(variant), [&](Scene& scene, Rect region, const ThemeTokens& theme) {
          b.form.paint(scene, region, theme);
        }};
    frame.paint(s, 0, area, t);
    clip(s, start, body);
    for (auto& n : std::span(s.nodes).subspan(start))
      if (pending && n.id == pending && n.tabStop) {
        s.focus_on_commit(pending);
        n.borderColor = t.accent;
        n.borderWidth = 2;
      }
  }
  if (focus && focus == last_field &&
      !std::ranges::any_of(blocks,
                           [&](auto& b) {
                             return std::ranges::find(b.form.fields, focus, &Field::id) != b.form.fields.end();
                           }) &&
      !s.focusIntent)
    s.focus_on_commit(searchable ? first : page);
  last_field = 0;
  for (auto& b : blocks)
    for (auto& f : b.form.fields)
      if (focus == f.id)
        last_field = focus;
  pending = 0;
}
bool Sidebar::handle(const Event& e, Id id, bool rtl) {
  if (e.kind == Kind::wheel)
    return scroll(offset, limit, e.y * row);
  auto items = commands(*this);
  if (cursor.move(e, id, items, true, false))
    return true;
  SidebarItem* target = nullptr;
  auto pick = [&](SidebarItem& i, size_t) {
    if (i.item.id == id)
      target = &i;
  };
  for (auto& g : groups)
    walk(g.items, 0, pick);
  if (!target || target->item.disabled)
    return false;
  if (e.kind == Kind::mouse_press && e.code == static_cast<unsigned>(gpui::MouseButton::right)) {
    if (auto fn = context_menu) {
      fn(id);
      return true;
    }
    return false;
  }
  if (!target->children.empty()) {
    if (is_activation(e))
      target->expanded = !target->expanded;
    else if (is_binding_key(e) && (e.code == key_code::right || e.code == key_code::left))
      target->expanded = e.code == (rtl ? key_code::left : key_code::right);
    else
      return false;
    return true;
  }
  if (!is_activation(e))
    return false;
  selected = id;
  cursor.pending = id;
  return invoke(e, id, items);
}
float Sidebar::paint(Scene& s, Id id, Rect box, const ThemeTokens& t, std::string name, Time dt, Id focus, bool rtl) {
  bool hide = collapsed && mode != SidebarMode::none;
  progress = detail::advance_progress(progress, hide, dt, duration, t.reduced_motion);
  auto end = mode == SidebarMode::icon ? std::min(compact, box.w) : 0.f;
  auto width = box.w + (end - box.w) * progress;
  box = axis(box, 0, width, false, rtl);
  if (width <= 0)
    return 0;
  group_node(s, id, box, t, std::move(name), Role::tree);
  if (header) {
    slot(s, header, {box.x, box.y, width, row}, t, id);
    box.h -= row;
    box.y += row;
  }
  if (footer) {
    box.h -= row;
    slot(s, footer, {box.x, box.bottom(), width, row}, t, id);
  }
  box.h = std::max(0.f, box.h);
  auto list = commands(*this);
  bool reveal = cursor.pending || (focus && (cursor.active != focus || previous_height != box.h));
  previous_height = box.h;
  const auto previous = cursor.active;
  cursor.reconcile(s, list, focus, selected);
  reveal |= focus && previous == focus && cursor.active != previous;
  bool icons = hide && mode == SidebarMode::icon;
  auto start = s.nodes.size();
  float y = 0;
  auto add = [&](SidebarItem& i, size_t depth) {
    auto& item = i.item;
    auto inset = icons ? 0.f : std::min(width, t.spacing * float(depth + 1));
    auto n = command(item,
                     axis({box.x, box.y + y, width, row}, inset, width - inset, false, rtl),
                     t,
                     selected == item.id,
                     focus == item.id);
    n.role = Role::treeItem;
    n.tabStop &= item.id == cursor.active;
    if (icons && !item.icon.empty()) {
      n.text = item.icon;
      n.help = item.label;
    }
    if (!i.children.empty()) {
      n.aria_expanded(i.expanded);
      if (!icons)
        n.text += i.expanded ? " ▾" : " ▸";
    }
    if (reveal && cursor.active == item.id)
      offset = reveal_axis(offset, y, row, box.h);
    s.add(std::move(n));
    y += row;
  };
  for (auto& g : groups) {
    if (!icons && !g.label.empty()) {
      s.add(label(0, {box.x, box.y + y, width, row}, t, g.label + "  " + g.suffix, Role::heading));
      y += row;
    }
    walk(g.items, 0, add);
  }
  limit = std::max(0.f, y - box.h);
  offset = std::clamp(offset, 0.f, limit);
  for (auto& n : std::span(s.nodes).subspan(start))
    n.bounds.y -= offset;
  clip(s, start, box, id);
  return width;
}
}  // namespace gpui_kit
