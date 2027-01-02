#include <gpui_kit/data.h>
#include "composition_internal.h"
namespace gpui_kit {
using namespace composition;
void Tree::reset(std::vector<TreeItem> next) {
  std::unordered_map<Id, Entry> index;
  auto visit = [&](auto& self, const auto& branch, Id parent, int level) -> void {
    for (auto& it : branch) {
      auto id = it.item.id;
      bool folder = it.folder || !it.children.empty();
      if (!id || !index.emplace(id, Entry{parent, level, folder, folder && it.expanded}).second)
        throw std::invalid_argument("tree item");
      self(self, it.children, id, level + 1);
    }
  };
  visit(visit, next, 0, 1);
  nodes = std::move(index);
  roots = std::move(next);
  flatten();
  List::set_selected({});
  clear_cursor();
}
void Tree::flatten() {
  ListSection section{};
  auto walk = [&](auto& self, const auto& branch, bool hidden) -> void {
    for (auto& it : branch) {
      auto& entry = nodes.at(it.item.id);
      section.items.push_back(it.item);
      section.items.back().hidden = hidden;
      self(self, it.children, hidden || !entry.open);
    }
  };
  walk(walk, roots, false);
  std::vector<ListSection> data;
  data.push_back(std::move(section));
  List::reset(std::move(data));
}
void Tree::decorate(Element& n, Id id) const {
  auto& entry = nodes.at(id);
  n.aria_level(entry.level);
  std::string marker = "  ";
  if (entry.folder) {
    n.aria_expanded(entry.open);
    marker.front() = entry.open ? '-' : rtl ? '<' : '>';
  }
  auto prefix = std::string(size_t(entry.level - 1) * 2, ' ') + marker;
  n.text = rtl ? n.text + prefix : prefix + n.text;
}
bool Tree::expand(Id id, bool value) {
  auto it = nodes.find(id);
  if (it == nodes.end() || !it->second.folder || it->second.open == value || item(id).disabled)
    return false;
  it->second.open = value;
  flatten();
  if (auto fn = expansion_changed)
    fn(id, value);
  return true;
}
bool Tree::reveal(Id id) {
  if (!nodes.contains(id))
    return false;
  bool changed_path = false;
  for (auto p = nodes.at(id).parent; p; p = nodes.at(p).parent)
    if (!std::exchange(nodes.at(p).open, true))
      changed_path = true;
  if (changed_path)
    flatten();
  return List::reveal(id);
}
void Tree::set_selected(std::span<const Id> ids) {
  for (auto id : ids)
    if (nodes.contains(id) && !item(id).disabled) {
      reveal(id);
      if (!multiple)
        break;
    }
  List::set_selected(ids);
}
bool Tree::handle(const Event& e, Id target) {
  if (disabled || loading)
    return false;
  if (is_binding_key(e) && cursor() && (e.code == key_code::left || e.code == key_code::right)) {
    auto entry = nodes.at(cursor());
    bool forward = (e.code == key_code::right) != rtl;
    if (entry.folder && entry.open != forward)
      return expand(cursor(), forward);
    if (!forward)
      return choose(entry.parent, e, false);
    if (!entry.folder)
      return false;
    for (size_t i = path(cursor()).row + 1; i < nodes.size(); ++i) {
      auto id = at_row(i);
      auto& child = nodes.at(id);
      if (child.level <= entry.level)
        break;
      if (child.parent == cursor() && owns(id) && !item(id).disabled)
        return choose(id, e, false);
    }
    return false;
  }
  if (is_direct_activation(e) && e.code != unsigned(gpui::MouseButton::right) && owns(target) &&
      !item(target).disabled && nodes.at(target).folder && !(multiple && (e.control || e.shift))) {
    auto open = !nodes.at(target).open;
    nodes.at(target).open = open;
    flatten();
    auto fn = expansion_changed;
    auto result = choose(target, e, false);
    if (fn)
      fn(target, open);
    return result;
  }
  if (is_binding_key(e) && !e.shift &&
      (e.code == key_code::up || e.code == key_code::down || e.code == key_code::home || e.code == key_code::end)) {
    if (!List::handle(e, target))
      return false;
    return choose(cursor(), e, false);
  }
  return List::handle(e, target);
}
}  // namespace gpui_kit
