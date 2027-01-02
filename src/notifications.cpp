#include "composition_internal.h"
#include <gpui_kit/overlays.h>
namespace gpui_kit {
using namespace composition;
namespace {
constexpr int notification_layer = 40000;
constexpr float height = 52;
constexpr unsigned success = 0x168448, warning = 0xd97706;
}  // namespace
std::string Notification::system_tag() const {
  return "gpui-kit/" + category + "/" + std::to_string(id);
}
void NotificationList::push(Notification n) {
  if (!n.id || n.id == std::numeric_limits<Id>::max() || n.timeout < Time{})
    throw std::invalid_argument("notification");
  if (n.delivery != NotificationDelivery::system) {
    if (entries.contains(n.id + 1) || entries.contains(n.id - 1))
      throw std::invalid_argument("notification ID overlap");
    auto id = n.id;
    clock.push({id, n.message, n.timeout});
    entries.insert_or_assign(id, n);
  }
  if (n.delivery != NotificationDelivery::in_app)
    if (auto send = send_system)
      send(n);
}
bool NotificationList::dismiss(Id id) {
  return clock.dismiss(id);
}
size_t NotificationList::dismiss_category(std::string_view category) {
  size_t count = 0;
  for (const auto& [id, n] : entries)
    if (n.category == category && dismiss(id))
      ++count;
  return count;
}
void NotificationList::clear() {
  clock.dismiss_all();
}
bool NotificationList::handle(const Event& e, Id target) {
  if (e.kind == Kind::leave)
    return std::exchange(hovered, Id{}) != 0;
  auto it = entries.find(target);
  if (it == entries.end())
    it = entries.find(target - 1);
  if (it == entries.end())
    return false;
  auto& [id, n] = *it;
  if (e.kind == Kind::move) {
    hovered = id;
    return true;
  }
  if (!is_activation(e))
    return false;
  if (target != id)
    return n.closable && dismiss(id);
  auto fn = n.clicked;
  if (!fn || !dismiss(id))
    return false;
  fn();
  return true;
}
bool NotificationList::animating() const {
  return std::ranges::any_of(clock.mounted(), [](const Toast& item) {
    return item.phase != ToastPhase::present || (!item.paused && item.remaining != Time::max());
  });
}
void NotificationList::paint(Scene& s, Rect viewport, const ThemeTokens& t, Time dt, Id focus) {
  for (auto& item : clock.mounted())
    clock.pause(item.id, item.id == hovered || focus == item.id || focus == item.id + 1);
  auto changes = clock.advance(dt, t.reduced_motion);
  std::vector<std::function<void()>> callbacks;
  for (auto id : changes.removed) {
    auto removed = entries.extract(id);
    if (removed.mapped().closed)
      callbacks.push_back(std::move(removed.mapped().closed));
    if (hovered == id)
      hovered = 0;
  }
  auto shown = clock.visible();
  auto priority = notification_layer;
  for (auto& node : s.nodes)
    if (node.deferredPaint && node.zIndex >= priority)
      priority = std::min(node.zIndex, std::numeric_limits<int>::max() - 2) + 1;
  std::array<float, 4> stacks{};
  const std::array colors{t.border, t.accent, success, warning, t.danger};
  auto width = std::clamp(viewport.w - 2 * t.spacing, 0.f, float(widgets_defaults::width));
  for (auto it = shown.rbegin(); it != shown.rend(); ++it) {
    auto& n = entries.at(it->id);
    auto& offset = stacks.at(static_cast<size_t>(n.corner));
    auto right = n.corner == Corner::top_right || n.corner == Corner::bottom_right;
    auto bottom = n.corner == Corner::bottom_left || n.corner == Corner::bottom_right;
    Rect area{right ? viewport.right() - width - t.spacing : viewport.x + t.spacing,
              bottom ? viewport.bottom() - height - offset - t.spacing : viewport.y + offset + t.spacing,
              width,
              height};
    offset += height + t.spacing;
    auto interactive = it->phase != ToastPhase::ending;
    auto text = n.title.empty() ? n.message : n.title + "   " + n.message;
    auto frame = Button{n.id, text}.present(area, t, focus == n.id);
    frame.role = n.clicked ? Role::button : Role::group;
    frame.opacity = it->opacity(t.reduced_motion);
    frame.tabStop = interactive && bool(n.clicked);
    frame.hitTest = interactive;
    frame.shadowBlur = t.shadow;
    frame.clip = viewport;
    frame.ellipsis = true;
    frame.borderWidth = 1;
    frame.borderColor = colors.at(static_cast<size_t>(n.type));
    auto side = std::min(width, row);
    if (n.closable)
      frame.bounds.w -= side;
    s.defer(std::move(frame), priority);
    if (n.closable) {
      auto close = Button{n.id + 1, "×"}.present({area.right() - side, area.y, side, height}, t, focus == n.id + 1);
      close.parent = n.id;
      close.accessibleName = close_label;
      close.tabStop = close.hitTest = interactive;
      close.opacity = it->opacity(t.reduced_motion);
      close.clip = viewport;
      close.align = gpui::TextAlign::center;
      s.defer(std::move(close), priority + 1);
    }
  }
  for (auto& fn : callbacks)
    fn();
}
}  // namespace gpui_kit
