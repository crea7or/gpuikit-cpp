#include "key_codes.h"
#include "composition_internal.h"
#include "motion.h"
#include <gpui_kit/widgets.h>

#include <cmath>
#include <deque>
#include <ranges>
#include <utility>
namespace gpui_kit {
namespace {
constexpr auto menu_height = 224.f;
constexpr auto option_height = 32.f;
constexpr auto toggle_duration_ms = 160;
constexpr auto thumb_radius = 8;
constexpr auto thumb_diameter = 16;
double track_fraction(double f, bool rtl) {
  return rtl ? 1 - f : f;
}
float thumb_center(const Slider& mapping, double value, Rect box, bool rtl) {
  return box.x + static_cast<float>(track_fraction(mapping.fraction(value), rtl)) * box.w;
}
constexpr auto window_radius = 6;
constexpr auto resize_border = 8;
constexpr auto tooltip_gap = 5;
constexpr auto tooltip_height = 32;
constexpr auto tooltip_width = 200;
constexpr auto panel_duration_ms = 200;
constexpr auto button_height = 36.f;
constexpr auto dialog_layer = 10;
}  // namespace

using gpui::Element;
using gpui::Kind;
using gpui::Role;
struct WindowRoot::State {
  struct Entry {
    Panel panel;
    uint64_t token;
    TextSelection selection;
    float progress = 0;
  };
  std::deque<Entry> stack;
  std::optional<Entry> departing;
  Root focus;
  TextSelection base;
  std::function<void()> redraw;
  uint64_t serial = 0;
  HoverCard tip;
  Id tooltip = 0;
  Rect anchor{};
  Time now{};
  std::string text;
  std::weak_ptr<void> owner;
  bool visible = false, closing = false, tooltip_enabled = true, focus_pending = false;
  Placement tip_side = Placement::top;
  Align tip_align = Align::center;
  Time grace{}, grace_end{};
  float gap = tooltip_gap;
  std::set<uint64_t> checking;
  bool remove(uint64_t token) {
    auto it = std::ranges::find(stack, token, &Entry::token);
    if (it == stack.end())
      return false;
    if (token == stack.back().token)
      return dismiss(token, DialogChangeReason::programmatic);
    auto callback = std::move(it->panel.changed);
    auto guard = it->panel.owner.lock();
    focus.remove(it->panel.layer.key);
    stack.erase(it);
    invalidate();
    if (guard && callback)
      callback(DialogChangeReason::programmatic);
    return true;
  }
  // Block new panels while closing, even if an application callback throws.
  struct Closing {
    explicit Closing(State& s) : state(s), previous(std::exchange(s.closing, true)) {}
    ~Closing() { state.closing = previous; }
    Closing(Closing&&) = delete;
    Closing& operator=(Closing&&) = delete;
    Closing(const Closing&) = delete;
    Closing& operator=(const Closing&) = delete;

   private:
    State& state;
    bool previous;
  };
  void invalidate() {
    // The callback may destroy the root, which clears the stored function.
    auto notify = redraw;
    if (notify)
      notify();
  }
  bool dismiss(uint64_t token, DialogChangeReason why) {
    if (stack.empty() || stack.back().token != token)
      return false;
    auto& p = stack.back().panel;
    if (why == DialogChangeReason::confirm && !p.confirm_enabled)
      return false;
    if (why != DialogChangeReason::owner_gone && !p.owner.expired() && p.allow_close) {
      auto gate = p.allow_close;
      if (!checking.insert(token).second)
        return false;
      bool allowed = false;
      try {
        allowed = gate(why);
      } catch (...) {
        checking.erase(token);
        throw;
      }
      checking.erase(token);
      if (!allowed || stack.empty() || stack.back().token != token)
        return false;
    }
    auto& current = stack.back().panel;
    auto callback = std::move(current.changed);
    auto guard = current.owner.lock();
    focus.dismiss(current.layer.key);
    focus_pending = true;
    if (current.layer.kind == Layer::sheet && stack.back().progress > 0 && why != DialogChangeReason::owner_gone) {
      departing = std::move(stack.back());
      departing->selection = {};
    }
    stack.pop_back();
    invalidate();
    if (guard && callback)
      callback(why);
    return true;
  }
};
WindowRoot::WindowRoot(std::function<void()> f) : state(std::make_shared<State>()) {
  state->redraw = std::move(f);
}
WindowRoot::~WindowRoot() {
  state->closing = true;
  state->redraw = {};
  state->stack.clear();
}
bool WindowRoot::Handle::remove() const {
  auto s = state.lock();
  return s && s->remove(revision);
}
bool WindowRoot::Handle::active() const {
  auto s = state.lock();
  return s && std::ranges::any_of(s->stack, [&](auto& e) {
           return e.token == revision;
         });
}
bool WindowRoot::Handle::dismiss(DialogChangeReason why) const {
  auto s = state.lock();
  return s && s->dismiss(revision, why);
}
Root& WindowRoot::focus() {
  return state->focus;
}
TextSelection& WindowRoot::selection() {
  return state->stack.empty() ? state->base : state->stack.back().selection;
}
WindowRoot::Handle WindowRoot::open(Panel p) {
  auto s = state;
  Handle h;
  if (s->closing || p.owner.expired() || p.width < 0 || p.height < 0 || p.layer.controls.empty())
    return h;
  if (p.layer.kind == Layer::alert && p.layer.controls.size() < 2)
    return h;
  if (std::ranges::find(p.layer.controls, Id{}) != p.layer.controls.end())
    return h;
  if (!std::isfinite(p.width) || !std::isfinite(p.height) || (p.actions && p.layer.controls.size() < 2))
    return h;
  p.layer.trap = p.modal;
  if (!s->focus.open(p.layer))
    return h;
  s->departing.reset();
  s->focus_pending = true;
  h.state = s;
  h.revision = ++s->serial;
  s->stack.push_back({std::move(p), h.revision, {}});
  s->tooltip = 0;
  s->visible = false;
  s->invalidate();
  return h;
}
void WindowRoot::tooltip(Id id, std::weak_ptr<void> owner, Rect anchor, std::string text, Time delay) {
  auto& s = *state;
  if (!s.tooltip_enabled || !id || text.empty() || owner.expired())
    return;
  if (s.tooltip == id && s.text == text && !s.owner.expired()) {
    s.anchor = anchor;
    return;
  }
  if (s.visible || s.now < s.grace_end)
    delay = Time{};
  s.tooltip = id;
  s.owner = owner;
  s.anchor = anchor;
  s.text = std::move(text);
  s.tip.request(id, s.now, delay);
  s.visible = false;
  s.invalidate();
}
void WindowRoot::tooltip_options(Placement side, Align align, float gap, Time grace, bool enabled) {
  auto& s = *state;
  s.tip_side = side;
  s.tip_align = align;
  s.gap = gap;
  s.grace = grace;
  s.tooltip_enabled = enabled;
  if (!enabled)
    cancel_tooltip();
}
void WindowRoot::cancel_tooltip() {
  auto& s = *state;
  if (!s.tooltip)
    return;
  if (s.visible)
    s.grace_end = s.now + s.grace;
  s.tip.leave(s.tooltip);
  s.tooltip = 0;
  s.visible = false;
  s.invalidate();
}
void WindowRoot::deactivate() {
  auto s = state;
  const State::Closing closing(*s);
  while (!s->stack.empty())
    s->dismiss(s->stack.back().token, DialogChangeReason::owner_gone);
  s->focus.deactivate();
  s->departing.reset();
  s->tooltip = 0;
  s->visible = false;
}
bool WindowRoot::route(const gpui::Event& e, Id target, Input* editor, const std::function<bool()>& suggestion) {
  auto s = state;
  if (e.kind == Kind::wheel || e.kind == Kind::cancel || e.kind == Kind::leave || e.kind == Kind::down)
    cancel_tooltip();
  if (editor && (s->stack.empty() || s->focus.focus() == target) && editor->handle(e))
    return true;
  if (e.kind == Kind::key_down && !is_binding_key(e))
    return false;
  if (e.keyboard_click() && e.code == key_code::enter && suggestion) {
    auto accept = suggestion;
    if (e.repeat || accept())
      return true;
  }
  if (s->stack.empty())
    return false;
  auto& entry = s->stack.back();
  auto& p = entry.panel;
  auto token = entry.token;
  if (p.owner.expired())
    return s->dismiss(token, DialogChangeReason::owner_gone);
  if (e.kind == Kind::key_down) {
    if (e.code == key_code::escape) {
      if (p.escape_enabled)
        s->dismiss(token, DialogChangeReason::escape);
      return true;
    }
    if (e.code == key_code::tab) {
      if (!p.modal)
        return false;
      s->focus.tab(e.shift);
      s->focus_pending = true;
      s->invalidate();
      return true;
    }
    if (e.keyboard_click())
      target = s->focus.focus();
    else
      return false;
  } else if (e.kind == Kind::down) {
    if (target != p.layer.key && std::ranges::find(p.layer.controls, target) == p.layer.controls.end()) {
      const bool modal = p.modal;
      if (e.y >= p.dismiss_below && p.outside_close.value_or(p.layer.kind != Layer::alert))
        s->dismiss(token, DialogChangeReason::outside);
      return modal;
    }
    if (target != p.layer.key)
      s->focus.focus(target, false);
    return false;
  } else if (!is_direct_activation(e))
    return false;
  if (p.close_id && target == p.close_id) {
    if (!e.repeat)
      s->dismiss(token, DialogChangeReason::cancel);
    return true;
  }
  if (p.layer.kind == Layer::alert || p.actions) {
    // The key that opened the alert may still be held down. It must not answer.
    if (e.repeat && (target == p.layer.controls.front() || target == p.layer.controls.back()))
      return true;
    if (target == p.layer.controls.front()) {
      s->dismiss(token, DialogChangeReason::confirm);
      return true;
    }
    if (target == p.layer.controls.back()) {
      s->dismiss(token, DialogChangeReason::cancel);
      return true;
    }
  }
  return false;
}
bool WindowRoot::animating() const {
  auto& s = *state;
  return s.departing.has_value() || (s.tooltip && !s.visible) || std::ranges::any_of(s.stack, [](auto& e) {
           return e.progress < 1;
         });
}
void WindowRoot::paint(gpui::Scene& scene, Rect viewport, const ThemeTokens& t, Time dt) {
  auto s = state;
  if (dt < Time::zero())
    throw std::invalid_argument("negative time");
  s->now += dt;
  while (true) {
    auto it = std::ranges::find_if(s->stack, [](auto& entry) {
      return entry.panel.owner.expired();
    });
    if (it == s->stack.end())
      break;
    auto first = static_cast<size_t>(it - s->stack.begin());
    const State::Closing closing(*s);
    while (s->stack.size() > first)
      s->dismiss(s->stack.back().token, DialogChangeReason::owner_gone);
  }
  int z = dialog_layer;
  // A modal must cover deferred content already painted by its host.
  if (!s->stack.empty())
    for (auto& node : scene.nodes) {
      if (node.deferredPaint && node.zIndex >= z) {
        // Leave room for the complete overlay stack even for external priorities.
        constexpr int max_background = std::numeric_limits<int>::max() / 2;
        node.zIndex = std::min(node.zIndex, max_background);
        z = std::max(z, node.zIndex + 1);
      }
    }
  auto paint_entry = [&](State::Entry& entry, bool exiting) {
    auto guard = entry.panel.owner.lock();
    if (!guard)
      return;
    const auto p = entry.panel;
    const auto start = scene.nodes.size();
    auto w = std::min({p.width, viewport.w, std::max(0.f, p.max_width.value_or(p.width))}),
         h = std::min(p.height, viewport.h);
    if (!exiting)
      entry.progress = detail::advance_progress(entry.progress, true, dt, panel_duration_ms, t.reduced_motion);
    Rect box{viewport.x + (viewport.w - w) / 2, viewport.y + (viewport.h - h) / 2, w, h};
    if (p.layer.kind == Layer::popover)
      box = position(p.anchor, viewport, w, h, p.side, p.align, p.rtl, 4).bounds;
    else {
      if (p.margin_top)
        box.y = viewport.y + std::clamp(*p.margin_top, 0.f, viewport.h - h);
      if (!exiting && p.modal)
        for (auto& node : scene.nodes)
          node.hitTest = node.tabStop = false;
      if (p.layer.kind == Layer::sheet) {
        bool left = (p.side == Placement::left) != p.rtl;
        if (p.side == Placement::top || p.side == Placement::bottom)
          box = {viewport.x,
                 p.side == Placement::top ? viewport.y - h * (1 - entry.progress)
                                          : viewport.y + viewport.h - h * entry.progress,
                 viewport.w,
                 h};
        else
          box = {left ? viewport.x - w * (1 - entry.progress) : viewport.x + viewport.w - w * entry.progress,
                 viewport.y,
                 w,
                 viewport.h};
      }
    }
    const bool custom = p.content || !p.description.empty() || p.close_id;
    const bool dialog = p.layer.kind == Layer::dialog || p.layer.kind == Layer::alert;
    const float opacity = dialog ? entry.progress : 1.f;
    if (dialog) {
      constexpr float edge = 16, travel = 8;
      const auto margin = std::min(edge, (viewport.h - box.h) / 2);
      const auto first = viewport.y + margin;
      box.y = std::clamp(box.y, first, viewport.bottom() - box.h - margin);
      box.y -= std::min(travel, box.y - first) * (1 - opacity);
    }
    if (custom && p.modal && p.layer.kind != Layer::popover && !exiting) {
      constexpr float scrim_opacity = .28f;
      auto backdrop = composition::label(0, viewport, t, "");
      backdrop.fillOpacity = scrim_opacity;
      backdrop.color = t.foreground;
      scene.defer(std::move(backdrop), z++);
    }
    Element panel{p.layer.key, box, custom ? std::string{} : p.title, Role::group, t.surface};
    panel.foreground = t.foreground;
    panel.accessibleName = p.title;
    panel.clip = viewport;
    panel.tabStop = false;
    panel.hitTest = !exiting;
    panel.shadowBlur = t.shadow;
    panel.radius = t.radius;
    scene.defer(std::move(panel), z++);
    bool actions = p.layer.kind == Layer::alert || p.actions;
    if (custom) {
      auto body = box;
      auto header = std::min(body.h, button_height);
      auto line = [&](const std::string& text, bool bold) {
        auto n = composition::label(
            0, {body.x, body.y, std::max(0.f, body.w - (bold && p.close_id ? header : 0.f)), header}, t, text);
        n.bold = bold;
        n.parent = p.layer.key;
        n.clip = box;
        scene.defer(std::move(n), z++);
        body.y += header;
        body.h -= header;
      };
      if (!p.title.empty() || p.close_id)
        line(p.title, true);
      if (p.close_id) {
        auto close = Button{p.close_id, "×"}.present(
            {box.right() - header, box.y, header, header}, t, s->focus.focus() == p.close_id);
        close.parent = p.layer.key;
        close.accessibleName = p.close_label;
        close.tabStop = close.hitTest = !exiting;
        scene.defer(std::move(close), z++);
      }
      if (!p.description.empty())
        line(p.description, false);
      body.h = std::max(0.f, body.h - (actions ? button_height : 0.f));
      gpui::Scene children;
      composition::slot(children, p.content, body, t, p.layer.key, exiting);
      // Keep popups above their siblings even when the trigger paints first.
      std::stable_sort(children.nodes.begin(), children.nodes.end(), [](const auto& a, const auto& b) {
        return std::pair{a.deferredPaint, a.zIndex} < std::pair{b.deferredPaint, b.zIndex};
      });
      for (auto& node : children.nodes)
        scene.defer(std::move(node), z++);
    }
    if (actions) {
      for (unsigned k = 0; k < 2; ++k) {
        Id key = k ? p.layer.controls.back() : p.layer.controls.front();
        Button button{key, k ? p.cancel : p.confirm, !k && !p.confirm_enabled};
        auto bh = std::min(button_height, h);
        auto action = button.present(
            {box.x + static_cast<float>(p.rtl ? 1 - k : k) * box.w / 2, box.bottom() - bh, box.w / 2, bh},
            t,
            key == s->focus.focus());
        action.parent = p.layer.key;
        action.align = gpui::TextAlign::center;
        if (exiting)
          action.hitTest = action.tabStop = false;
        scene.defer(std::move(action), z++);
      }
    }
    if (opacity < 1)
      for (auto& node : std::span(scene.nodes).subspan(start))
        node.opacity *= opacity;
  };
  // Painting a custom child may synchronously dismiss or replace its panel.
  std::vector<uint64_t> tokens;
  for (auto& entry : s->stack)
    tokens.push_back(entry.token);
  for (auto token : tokens) {
    auto it = std::ranges::find(s->stack, token, &State::Entry::token);
    if (it != s->stack.end())
      paint_entry(*it, false);
  }
  if (s->departing) {
    auto& e = *s->departing;
    e.progress = detail::advance_progress(e.progress, false, dt, panel_duration_ms, t.reduced_motion);
    if (e.progress <= 0 || e.panel.owner.expired())
      s->departing.reset();
    else
      paint_entry(e, true);
  }
  if (std::exchange(s->focus_pending, false))
    scene.focus_on_commit(s->focus.focus());
  if (s->owner.expired())
    s->tooltip = 0;
  if (s->tooltip && s->tip.visible(s->now)) {
    auto bounds =
        position(s->anchor, viewport, tooltip_width, tooltip_height, s->tip_side, s->tip_align, false, s->gap).bounds;
    Element tip{s->tooltip, bounds, s->text, Role::label, t.foreground};
    tip.foreground = t.surface;
    tip.hitTest = tip.tabStop = false;
    constexpr auto tooltip_layer = 30000;
    scene.defer(std::move(tip), std::max(z, tooltip_layer));
    s->visible = true;
  }
}
WindowMetrics WindowMetrics::resolve(float scale, bool maximized, bool fullscreen) {
  if (!std::isfinite(scale) || scale <= 0)
    throw std::invalid_argument("scale");
  if (fullscreen)
    return {};
  return maximized ? WindowMetrics{0, 0, 0} : WindowMetrics{1 / scale, resize_border, window_radius};
}
bool SliderState::set_accessible(double value, unsigned thumb) {
  if (disabled || !std::isfinite(value) || thumb > unsigned(second.has_value()))
    return false;
  auto next = mapping.value(mapping.fraction(value));
  if (second)
    next = thumb ? std::max(first, next) : std::min(*second, next);
  auto& target = thumb ? *second : first;
  if (target == next)
    return false;
  target = next;
  auto release = released;
  if (auto notify = changed)
    notify(first, second);
  if (release)
    release();
  return true;
}
bool SliderState::handle(const gpui::Event& e, Rect box, bool rtl) {
  if (disabled || e.kind == Kind::cancel) {
    captured = undecided = false;
    return false;
  }
  if (box.w <= 0)
    return false;
  const auto f = track_fraction(std::clamp(double((e.x - box.x) / box.w), 0., 1.), rtl);
  if (e.kind == Kind::down) {
    captured = true;
    press_x = e.x;
    undecided = second && first == *second;
    active = second && std::abs(mapping.fraction(*second) - f) < std::abs(mapping.fraction(first) - f) ? 1 : 0;
  }
  double next{};
  if (is_binding_key(e)) {
    const auto current = active && second ? *second : first;
    const auto range = mapping.accessible_range(current);
    const auto delta = range.step;
    if (e.code == key_code::home)
      next = range.minimum;
    else if (e.code == key_code::end)
      next = range.maximum;
    else if (e.code >= key_code::left && e.code <= key_code::down)
      next =
          current + ((e.code == key_code::up || e.code == (rtl ? key_code::left : key_code::right)) ? delta : -delta);
    else
      return false;
    next = mapping.value(mapping.fraction(next));
  } else if (captured && (e.kind == Kind::move || e.kind == Kind::down || e.kind == Kind::up)) {
    next = mapping.value(f);
    // Neither of two coinciding thumbs is nearer. Take the one that can follow
    // the pointer in its first direction.
    if (e.kind == Kind::up)
      captured = false;
    if (undecided) {
      const auto thumb_x = thumb_center(mapping, first, box, rtl);
      // Track clicks jump immediately. Inside the thumb, ignore the grab
      // offset until the pointer can move a value in the drag direction.
      if (std::abs(press_x - thumb_x) <= thumb_radius &&
          (e.x == press_x || next == first || (next > first) != ((e.x > press_x) != rtl))) {
        undecided = captured;
        return false;
      }
      active = next > first ? 1 : 0;
      undecided = false;
    }
  } else
    return false;
  if (second)
    next = active ? std::max(next, first) : std::min(next, *second);
  double& current = active && second ? *second : first;
  const auto release = e.kind == Kind::up ? released : std::function<void()>{};
  if (next == current) {
    if (release)
      release();
    return false;
  }
  current = next;
  // The callback may replace itself or destroy the slider.
  if (auto notify = changed)
    notify(first, second);
  if (release)
    release();
  return true;
}
void SliderState::paint(gpui::Scene& scene, Id id, Rect box, const ThemeTokens& t, std::string label, bool rtl) const {
  auto x = [&](double n) {
    return thumb_center(mapping, n, box, rtl);
  };
  auto track = Rect{box.x, box.y + box.h / 2 - 2, box.w, 4};
  auto track_node = Element{id, track, "", Role::group, t.muted};
  track_node.tabStop = false;
  track_node.hitTest = !disabled;
  track_node.aria_disabled(disabled);
  scene.add(std::move(track_node));
  // A single value fills the track from its starting edge.
  const auto from = second ? x(first) : rtl ? box.right() : box.x;
  const auto to = x(second.value_or(first));
  scene.add({id + 1, {std::min(from, to), track.y, std::abs(to - from), 4}, "", Role::label, t.accent});
  scene.nodes.back().tabStop = false;
  scene.nodes.back().hitTest = !disabled;
  for (unsigned i = 0; i < (second ? 2u : 1u); ++i) {
    auto v = i ? *second : first;
    auto thumb = mapping.present(
        id + 2 + i, {x(v) - thumb_radius, box.y + box.h / 2 - thumb_radius, thumb_diameter, thumb_diameter}, v);
    thumb.color = disabled ? t.disabled : t.accent;
    thumb.aria_disabled(disabled);
    thumb.hitTest = thumb.tabStop = !disabled;
    thumb.radius = thumb_radius;
    thumb.accessibleName = label + (second ? (i ? " maximum" : " minimum") : "");
    scene.add(std::move(thumb));
  }
}
bool Switch::handle(const gpui::Event& e) {
  return value.handle(e);
}
void Switch::paint(gpui::Scene& scene, Id id, Rect box, std::string label, const ThemeTokens& t, Time dt) {
  auto on = value.state == Check::on;
  position = detail::advance_progress(position, on, dt, toggle_duration_ms, t.reduced_motion);
  auto track = value.present(id, label, box, Role::toggleSwitch);
  track.text.clear();
  track.color = on ? t.accent : t.muted;
  track.radius = box.h / 2;
  scene.add(track);
  auto diameter = std::max(0.f, box.h - 4);
  Element thumb{
      id + 1, {box.x + 2 + position * (box.w - box.h), box.y + 2, diameter, diameter}, "", Role::label, t.surface};
  thumb.radius = diameter / 2;
  thumb.hitTest = thumb.tabStop = false;
  scene.add(thumb);
}
void Switch::paint_labeled(gpui::Scene& scene,
                           Id id,
                           Rect box,
                           std::string label,
                           const ThemeTokens& theme,
                           Time dt,
                           bool label_first,
                           std::optional<unsigned> accent) {
  auto t = theme;
  if (accent)
    t.accent = *accent;
  const auto w = std::min(box.w, 2 * box.h);
  Rect track{label_first ? box.right() - w : box.x, box.y, w, box.h};
  paint(scene, id, track, label, t, dt);
  Rect text{label_first ? box.x : track.right() + t.spacing, box.y, std::max(0.f, box.w - w - t.spacing), box.h};
  auto caption = Element{id + 2, text, std::move(label), Role::label, t.surface};
  caption.foreground = value.disabled ? t.disabled : t.foreground;
  caption.parent = id;
  caption.tabStop = false;
  caption.hitTest = !value.disabled;
  caption.fillOpacity = 0;
  scene.add(std::move(caption));
}
void Select::reset(std::vector<Option> next) {
  options.reset(std::move(next));
  if (!options.cursor())
    showing = false;
  reveal = showing;
}
bool Select::open() {
  showing = options.cursor() != 0;
  reveal = true;
  return showing;
}
std::optional<Id> Select::value() const {
  const auto* item = options.selection();
  return item ? std::optional(item->id) : std::nullopt;
}
bool Select::handle(const gpui::Event& e) {
  // Legacy event-only routing reserves Space for the trigger.
  if (e.kind == Kind::key_down && e.code == key_code::space)
    return false;
  // Legacy callers encode a choice in the narrow event code. Never guess
  // which item they meant if truncating a wider ID would alias that code.
  if (showing && is_direct_activation(e) && std::ranges::any_of(options.items(), [&](const Option& item) {
        return item.id != e.code && static_cast<unsigned>(item.id) == e.code;
      }))
    return false;
  return handle(e, e.code);
}
bool Select::handle(const gpui::Event& e, Id target) {
  // GPUI activates the focused trigger when Enter or Space is released. That
  // event carries the key code instead of an option ID.
  if (showing && is_direct_activation(e)) {
    const auto& items = options.items();
    const auto item = std::ranges::find(items, target, &Option::id);
    if (item != items.end() && !item->disabled) {
      // Close first. The change callback may reopen or replace the options.
      showing = false;
      return options.handle(e, item->id);
    }
  }
  if (e.kind == Kind::wheel && showing) {
    scroll.wheel(-e.y * option_height);
    return true;
  }
  // Holding Enter must not accept an option right after opening the list.
  const bool confirm = e.code == key_code::enter || e.code == key_code::space;
  if (!is_binding_key(e) || (confirm && (!e.keyboard_click() || e.repeat)))
    return false;
  if (!showing)
    return (confirm || e.code == key_code::down || e.code == key_code::up) && open();
  if (e.code == key_code::escape) {
    options.cancel();
    showing = false;
    return true;
  }
  if (confirm) {
    showing = false;
    options.accept();
    return true;
  }
  if (e.code == key_code::up || e.code == key_code::down) {
    reveal = true;
    return options.move(e.code == key_code::down);
  }
  return false;
}
void Select::paint(gpui::Scene& scene, Id id, Rect trigger, Rect viewport, const ThemeTokens& t) {
  const auto& items = options.items();
  const auto* selected = options.selection();
  const std::string label = selected ? selected->label : "Select";
  auto button = Button{id, label, !options.cursor()}.present(trigger, t);
  button.aria_expanded(showing);
  if (showing)
    button.activeDescendant = options.cursor();
  scene.add(std::move(button));
  if (!showing)
    return;
  auto h = option_height * float(items.size());
  auto box =
      position(
          trigger,
          viewport,
          trigger.w,
          std::min({h, menu_height, std::max({0.f, trigger.y - viewport.y, viewport.bottom() - trigger.bottom()})}),
          Placement::bottom,
          Align::start)
          .bounds;
  scroll.resize(h, box.h);
  if (reveal) {
    const auto y = option_height * double(std::ranges::find(items, options.cursor(), &Option::id) - items.begin());
    scroll.show(y, y + option_height);
    reveal = false;
  }
  const auto first = static_cast<size_t>(scroll.offset() / option_height);
  const auto count = static_cast<size_t>(std::ceil(box.h / option_height)) + 1;
  auto rows = options.present({box.x, box.y, box.w, option_height}, option_height, first, count);
  for (auto& row : rows.nodes) {
    row.bounds.y -= float(scroll.offset());
    if (!box.intersects(row.bounds))
      continue;
    row.clip = box;
    row.color = row.id == options.cursor() ? t.selection : t.surface;
    row.foreground = t.foreground;
    scene.defer(row, 2);
  }
}
gpui::Scene NativeMenuPopup::fallback(Rect box, float height, const ThemeTokens& t) const {
  constexpr float indent = 16;
  gpui::Scene scene;
  box.h = height;
  // Submenus have no separate popup here. Show each one as an inactive heading
  // with its commands indented below it.
  auto add = [&](auto& self, const std::vector<gpui::MenuItem>& items, float inset, bool enabled) -> void {
    for (const auto& item : items) {
      if (NativeMenu::is_separator(item)) {
        Element line{0, {box.x + inset, box.y + height / 2, std::max(0.f, box.w - inset), 1}, "", Role::label, t.muted};
        line.radius = 0;
        line.hitTest = line.tabStop = false;
        scene.add(std::move(line));
        box.y += height;
        continue;
      }
      const bool available = enabled && item.enabled;
      const bool heading = !item.children.empty();
      const Rect row{box.x + inset, box.y, std::max(0.f, box.w - inset), box.h};
      auto node = Button{item.id, item.title, !available || heading, item.checked}.present(row, t);
      // A heading may lack an ID, which interactive roles require.
      node.role = item.id ? Role::menuItem : Role::label;
      node.checked = item.checked;
      scene.add(std::move(node));
      box.y += height;
      self(self, item.children, inset + indent, available);
    }
  };
  add(add, menu.items(), 0, true);
  return scene;
}
}  // namespace gpui_kit
