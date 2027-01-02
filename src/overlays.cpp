#include "composition_internal.h"
#include <gpui_kit/overlays.h>
#ifdef GPUI_HAS_WINDOWS
#include "windows_drag.h"
#include <UIAutomation.h>
#include <wrl/client.h>
#endif
namespace gpui_kit {
using namespace composition;
namespace {
constexpr int popup_layer = 10000;
constexpr float caption_width = 46;
using Control = gpui::WindowControl;
constexpr std::array controls_order{Control::minimize, Control::maximize, Control::close};
}  // namespace
Rect WindowBorder::paint(Scene& s, Rect box, const ThemeTokens& t) const {
  auto metrics = WindowMetrics::resolve(scale, maximized, fullscreen);
  if (!client || metrics.border == 0)
    return box;
  auto radius = t.radius;
  Element frame = label(0, box, t, "");
  frame.corners = gpui::Corners{
      left || top ? 0 : radius, top || right ? 0 : radius, right || bottom ? 0 : radius, bottom || left ? 0 : radius};
  frame.borderWidth = metrics.border;
  frame.borderColor = t.border;
  frame.shadowBlur = frame.corners->max() > 0 ? t.shadow : 0;
  s.add(std::move(frame));
  auto pad = metrics.border;
  return {box.x + pad, box.y + pad, std::max(0.f, box.w - 2 * pad), std::max(0.f, box.h - 2 * pad)};
}
void WindowChrome::paint(Scene& s, Id first, Rect area, const ThemeTokens& t, const Services* services) {
  bar.bounds = area;
  bar.children.clear();
  auto caption = label(first, area, t, title, Role::group);
  caption.control = Control::caption;
  caption.hitTest = true;
  caption.focusable = false;
  caption.fillOpacity = 1;
  caption.align = gpui::TextAlign::leading;
  s.add(std::move(caption));
  if (!controls || fullscreen)
    return;
  float x = area.right();
  for (size_t i = controls_order.size(); i > 0; --i) {
    auto control = controls_order.at(i - 1);
    if ((control == Control::minimize && !minimize) || (control == Control::maximize && !maximize))
      continue;
    auto side = std::min(caption_width, area.w / float(controls_order.size()));
    x -= side;
    Rect bounds{x, area.y, side, area.h};
    bar.children.emplace_back(bounds, control);
    std::string name = "Close", symbol = "×";
    if (control == Control::minimize) {
      name = "Minimize";
      symbol = "−";
    }
    if (control == Control::maximize) {
      name = maximized ? "Restore" : "Maximize";
      symbol = maximized ? "❐" : "□";
    }
    auto node = Button{first + i, symbol}.present(bounds, t);
    node.control = control;
    node.parent = first;
    node.align = gpui::TextAlign::center;
    node.accessibleName = services ? services->label(name) : name;
    if (control == Control::close)
      node.hoverColor = t.danger;
    s.add(std::move(node));
  }
}
bool WindowChrome::handle(const Event& e, Id first, Id target) const {
  if (!controls || fullscreen || !is_activation(e) || target <= first || target - first > controls_order.size())
    return false;
  auto c = controls_order.at(static_cast<size_t>(target - first - 1));
  if ((c == Control::minimize && !minimize) || (c == Control::maximize && !maximize))
    return false;
  if (auto fn = action)
    fn(c);
  return true;
}
Rect Positioner::resolve(Rect anchor, Rect viewport, float width, float height) const {
  auto bounds = work_area.value_or(viewport);
  auto inset = std::clamp(margin, 0.f, std::max(0.f, std::min(bounds.w, bounds.h) * half));
  bounds = {bounds.x + inset, bounds.y + inset, bounds.w - 2 * inset, bounds.h - 2 * inset};
  if (boundary)
    bounds = bounds.intersect(*boundary);
  if (corner)
    return corner_position(anchor.x, anchor.y, width, height, bounds, *corner);
  return position(anchor, bounds, width, height, side, align, rtl, gap).bounds;
}
Dialog::Dialog(Id id, std::weak_ptr<void> owner, std::string title, std::vector<Id> controls)
    : panel{{id, Layer::dialog, std::move(controls)}, std::move(owner)} {
  panel.title = std::move(title);
}
WindowRoot::Handle Dialog::show(WindowRoot& root) const {
  auto copy = panel;
  if (copy.close_id && std::ranges::find(copy.layer.controls, copy.close_id) == copy.layer.controls.end()) {
    auto& ids = copy.layer.controls;
    auto insert_before_cancel = (copy.actions || copy.layer.kind == Layer::alert) && !ids.empty();
    ids.insert(insert_before_cancel ? std::prev(ids.end()) : ids.end(), copy.close_id);
  }
  if (copy.layer.controls.empty())
    copy.layer.controls.push_back(copy.layer.key);
  return root.open(std::move(copy));
}
AlertDialog::AlertDialog(Id id, std::weak_ptr<void> owner, std::string title, Id confirm, Id cancel)
    : Dialog(id, std::move(owner), std::move(title), {confirm, cancel}) {
  panel.layer.kind = Layer::alert;
}
Sheet::Sheet(Id id, std::weak_ptr<void> owner, std::string title, Placement side, std::vector<Id> controls)
    : Dialog(id, std::move(owner), std::move(title), std::move(controls)) {
  panel.layer.kind = Layer::sheet;
  panel.side = side;
}
Popover::Popover(Id id, std::weak_ptr<void> owner, Rect anchor, std::vector<Id> controls)
    : Dialog(id, std::move(owner), {}, std::move(controls)) {
  panel.layer.kind = Layer::popover;
  panel.anchor = anchor;
  panel.modal = false;
}
Rect Popup::paint(Scene& s, Id id, Rect anchor, Rect viewport, const ThemeTokens& t) const {
  auto bounds = position.resolve(anchor, viewport, width, height);
  Element frame{id, bounds, "", Role::group, t.surface};
  frame.radius = t.radius;
  frame.shadowBlur = t.shadow;
  frame.accessibleName = name;
  frame.tabStop = false;
  s.defer(std::move(frame), popup_layer);
  Scene children;
  slot(children, content, bounds, t, id);
  for (auto& n : children.nodes)
    s.defer(std::move(n), popup_layer + 1);
  return bounds;
}
void Tooltip::show(WindowRoot& root, Id id, std::weak_ptr<void> owner, Rect box) const {
  root.tooltip_options(side, align, gap, grace, enabled);
  if (enabled)
    root.tooltip(id, std::move(owner), box, text, delay);
}
void HoverCardPopup::set(bool open) {
  closing = false;
  if (!open && !tap)
    trigger = 0;
  if (std::exchange(showing, open) == open)
    return;
  if (auto fn = changed)
    fn(open);
}
void HoverCardPopup::request(Id id, std::weak_ptr<void> token, Time now) {
  trigger = id;
  owner = std::move(token);
  closing = false;
  timer.request(id, now, delay);
}
void HoverCardPopup::leave(Time now, bool entering) {
  if (tap || !trigger || (!entering && closing))
    return;
  closing = !entering;
  if (!showing && !entering) {
    trigger = 0;
    closing = false;
    return;
  }
  if (closing)
    timer.request(trigger, now, linger);
}
bool HoverCardPopup::handle(const Event& e, Id target, Id card, Time now) {
  if (!trigger || owner.expired())
    return false;
  if (tap && target == trigger && is_activation(e)) {
    set(!showing);
    return true;
  }
  if (showing && ((e.kind == Kind::down && target != trigger && target != card) ||
                  (is_binding_key(e) && e.code == key_code::escape))) {
    set(false);
    return true;
  }
  if (!tap && e.kind == Kind::move) {
    leave(now, target == trigger || target == card);
    return true;
  }
  return false;
}
void HoverCardPopup::paint(Scene& s, Id id, Rect anchor, Rect viewport, const ThemeTokens& t, Time now) {
  if (!trigger)
    return;
  if (owner.expired()) {
    trigger = 0;
    set(false);
    return;
  }
  bool due = !tap && timer.visible(now) == trigger;
  if (due && closing) {
    set(false);
    return;
  }
  if (showing || due)
    popup.paint(s, id, anchor, viewport, t);
  if (due && !showing)
    set(true);
}
bool ClipboardButton::handle(const Event& e, gpui::Clipboard& clipboard) {
  if (disabled || !is_activation(e))
    return false;
  auto read = source;
  auto notify = copied;
  remaining = Time{overlay_defaults::feedback};
  clipboard.write(read ? read() : text);
  if (notify)
    notify();
  return true;
}
void ClipboardButton::paint(Scene& s, Id id, Rect box, const ThemeTokens& t, Time dt, const Services* services) {
  remaining -= std::clamp(dt, Time{}, remaining);
  auto& caption = remaining.count() ? copied_label : label;
  auto node = Button{id, services ? services->label(caption) : caption, disabled}.present(box, t);
  node.align = gpui::TextAlign::center;
  s.add(std::move(node));
}
bool LiveRegion::update(std::string value) {
  if (text == value)
    return false;
  text = std::move(value);
  if (text.empty())
    return false;
  if (auto fn = announce)
    fn(text, priority);
  return true;
}
void LiveRegion::paint(Scene& s, Id id, Rect area, const ThemeTokens& t) const {
  if (text.empty())
    return;
  auto node = label(id, area, t, text, Role::group);
  node.focusable = false;
  s.add(std::move(node));
}
#ifdef GPUI_HAS_WINDOWS
bool LiveRegion::notify_window(void* hwnd, std::string_view value, Politeness level) {
  if (!hwnd || value.empty() || value.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
    return false;
  Microsoft::WRL::ComPtr<IRawElementProviderSimple> provider;
  if (FAILED(UiaHostProviderFromHwnd(static_cast<HWND>(hwnd), &provider)) || !provider)
    return false;
  auto length = static_cast<int>(value.size());
  auto count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), length, nullptr, 0);
  if (!count)
    return false;
  std::unique_ptr<OLECHAR, decltype(&SysFreeString)> message(SysAllocStringLen(nullptr, static_cast<UINT>(count)),
                                                             SysFreeString);
  if (!message || !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), length, message.get(), count))
    return false;
  return SUCCEEDED(UiaRaiseNotificationEvent(
      provider.Get(),
      NotificationKind_Other,
      level == Politeness::assertive ? NotificationProcessing_ImportantMostRecent : NotificationProcessing_All,
      message.get(),
      nullptr));
}
#endif
}  // namespace gpui_kit
