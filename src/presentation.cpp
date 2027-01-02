#include "display_internal.h"
namespace gpui_kit {
namespace {
using namespace detail;
void rule(gpui::Scene& scene, Id id, Rect box, const ThemeTokens& theme, bool vertical, bool dashed, unsigned color) {
  if (box.w <= 0 || box.h <= 0)
    return;
  auto node = passive(id, box, theme);
  node.color = color;
  node.fillOpacity = 1;
  if (dashed) {
    node.fillOpacity = 0;
    node.borderColor = color;
    node.borderWidth = 1;
    node.borderStyle = gpui::BorderStyle::dashed;
  }
  node.aria_orientation(vertical ? gpui::Element::Orientation::vertical : gpui::Element::Orientation::horizontal);
  scene.add(std::move(node));
}
float label_width(std::string_view text, const ThemeTokens& theme) {
  constexpr float unit = .6f;
  const auto count = std::ranges::count_if(text, [](char c) {
    return !gpui::is_utf8_continuation(c);
  });
  return float(count) * theme.font_size * unit;
}
}  // namespace
void Separator::paint(gpui::Scene& scene, Id first, Rect box, const ThemeTokens& theme) const {
  auto stroke = color.value_or(theme.border);
  const auto length = vertical ? box.h : box.w;
  const auto line = [&](Id id, float start, float size) {
    const Rect strip = vertical ? Rect{box.x + (box.w - 1) * half, box.y + start, 1, size}
                                : Rect{box.x + start, box.y + (box.h - 1) * half, size, 1};
    rule(scene, id, strip, theme, vertical, dashed, stroke);
  };
  if (label.empty()) {
    line(first, 0, length);
    return;
  }
  const auto side = (length - (vertical ? theme.font_size : label_width(label, theme))) * half - theme.spacing;
  line(first, 0, side);
  line(first + 1, length - side, side);
  auto node = passive(first + 2, box, theme, label);
  node.accessibleName = label;
  scene.add(std::move(node));
}
Align Marker::resolved_alignment() const {
  return alignment.value_or(variant == Variant::separator ? Align::center : Align::start);
}
void Marker::paint(gpui::Scene& scene, Id first, Rect box, const ThemeTokens& theme, Time elapsed, bool rtl) const {
  const auto align = resolved_alignment();
  const auto icon_width = image || loading == Loading::spinner ? std::min(box.h, theme.font_size) : 0.f;
  const auto gap = icon_width > 0 ? icon_width + theme.spacing : 0;
  const auto width = std::min(box.w, label_width(text, theme) + gap + theme.spacing);
  const auto offset =
      align == Align::center ? (box.w - width) * half : ((align == Align::end) != rtl ? box.w - width : 0.f);
  const auto left = box.x + offset;
  if (variant == Variant::separator) {
    const float y = box.y + box.h * half;
    rule(scene, first + 2, {box.x, y, offset - theme.spacing, 1}, theme, false, dashed, theme.border);
    rule(scene,
         first + 3,
         {left + width + theme.spacing, y, box.w - offset - width - theme.spacing, 1},
         theme,
         false,
         dashed,
         theme.border);
  } else if (variant == Variant::border)
    rule(scene, first + 2, {box.x, box.bottom() - 1, box.w, 1}, theme, false, dashed, theme.border);
  if (icon_width > 0) {
    Rect area{rtl ? left + width - icon_width : left, box.y + (box.h - icon_width) * half, icon_width, icon_width};
    scene.add(image ? image->present(first + 1, area, theme) : Spinner{}.present(first + 1, area, theme, elapsed));
  }
  Rect content{left + (rtl ? 0 : gap), box.y, std::max(0.f, width - gap), box.h};
  auto node = loading == Loading::shimmer ? ShimmerText{text, shimmer}.present(first, content, theme, elapsed)
                                          : passive(first, content, theme, text);
  node.role = role;
  node.accessibleName = text;
  node.rtl = rtl;
  scene.add(std::move(node));
}

void PaginationBar::paint(gpui::Scene& scene,
                          const Pagination& model,
                          Id first,
                          Rect row,
                          Rect viewport,
                          const ThemeTokens& theme,
                          bool rtl,
                          const Services* labels) {
  auto items = model.items();
  const auto count = items.size();
  constexpr Id max_menu = 100;
  if (!first || first > std::numeric_limits<Id>::max() - max_menu - count)
    throw std::invalid_argument("Pagination IDs");
  const auto label = [&](std::string_view name) {
    return labels ? labels->label(name) : std::string(name);
  };
  auto group = passive(first, row, theme);
  group.role = gpui::Role::group;
  group.accessibleName = label("Pagination");
  scene.add(std::move(group));
  const auto slot = row.w / float(count);
  if (expanded() &&
      (current != model.current() || targets.size() != count || menu != first + count + 1 || model.disabled_state()))
    popup = Select{};
  current = model.current();
  targets.clear();
  menu = first + count + 1;
  for (size_t i = 0; i < count; ++i) {
    auto id = first + i + 1;
    const auto item = items[i];
    const auto x = row.x + slot * float(rtl ? count - i - 1 : i);
    Rect box{x, row.y, slot, row.h};
    targets.push_back({id, item});
    auto button = model.present(item, id, box, theme, rtl);
    button.parent = first;
    button.align = gpui::TextAlign::center;
    if (item.kind != PageItem::Kind::page)
      button.accessibleName = label(item.kind == PageItem::Kind::more       ? "More pages"
                                    : item.kind == PageItem::Kind::previous ? "Previous page"
                                                                            : "Next page");
    if (id == trigger && expanded()) {
      if (item.kind != PageItem::Kind::more || model.menu_pages(item) != pages)
        popup = Select{};
      else {
        const auto start = scene.nodes.size();
        popup.paint(scene, id, box, viewport, theme);
        button.activeDescendant = scene.nodes[start].activeDescendant;
        button.aria_expanded(true);
        scene.nodes[start] = std::move(button);
        continue;
      }
    }
    scene.add(std::move(button));
  }
  if (return_focus) {
    scene.focus_on_commit(trigger);
    return_focus = false;
  }
  if (restore) {
    auto match = std::ranges::find_if(targets, [&](const auto& t) {
      return t.item.kind == PageItem::Kind::page && t.item.first == restore;
    });
    scene.focus_on_commit(match == targets.end() ? trigger : match->id);
    restore = 0;
  }
}
bool PaginationBar::handle(const gpui::Event& e, Id target, const Pagination& model) {
  if (skip_enter && e.click && e.click->button == gpui::KeyboardButton::enter) {
    skip_enter = false;
    return true;
  }
  if (e.kind == gpui::Kind::key_down || e.kind == gpui::Kind::down)
    skip_enter = false;
  if (model.disabled_state() || current != model.current())
    return false;
  if (expanded()) {
    if (e.kind == gpui::Kind::down && target == trigger)
      return true;
    if (is_activation(e) && target == trigger) {
      popup = Select{};
      return_focus = true;
      return true;
    }
    if (popup.handle(e, target)) {
      if (!expanded()) {
        auto value = popup.value();
        if (value) {
          skip_enter = e.keyboard_click();
          restore = pages.at(static_cast<size_t>(*value - menu));
          return model.request(restore);
        }
        restore = 0;
        return_focus = true;
      }
      return true;
    }
    if (e.kind == gpui::Kind::cancel || e.kind == gpui::Kind::down || is_direct_activation(e)) {
      if (target >= menu && target - menu < pages.size())
        return false;
      popup = Select{};
      return true;
    }
    return false;
  }
  if (!is_activation(e))
    return false;
  const auto it = std::ranges::find(targets, target, &Target::id);
  if (it == targets.end())
    return false;
  if (it->item.kind != PageItem::Kind::more) {
    const auto page = it->item.first;
    if (!page || page == current)
      return false;
    trigger = target;
    restore = page;
    return model.request(page);
  }
  pages = model.menu_pages(it->item);
  std::vector<Option> rows;
  for (size_t i = 0; i < pages.size(); ++i)
    rows.push_back({menu + i, std::to_string(pages[i])});
  trigger = target;
  popup = Select{};
  popup.reset(std::move(rows));
  return popup.open();
}
}  // namespace gpui_kit
