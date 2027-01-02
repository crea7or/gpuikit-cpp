#pragma once
#include <gpui/desktop.h>
#include <gpui/frame.h>
#include <gpui_kit/kit.h>
namespace composition_gallery {
using namespace gpui_kit;
constexpr int width = 820, height = 580;
constexpr float gap = 20, bar = 36, side = 172, banner = 72, deck = 164, action_width = 162;
constexpr Id home = 10, preferences = 11, library = 12, tabs_id = 20, overview = 21, details = 22, tools_id = 30,
             back = 31, ahead = 32, collapse = 33, side_id = 40, crumb_id = 50, root = 51, current = 52, notice = 60,
             slides = 70, one = 80, two = 81, three = 82, summary = 90, panel = 91, status_id = 100, state = 101,
             help = 102, search = 200, page = 300, group = 301, alerts = 400, number = 500, empty_id = 600, docs = 601;
struct Story final : gpui::View {
  Theme theme;
  std::unique_ptr<gpui::TextSystem> system = gpui::windows_text();
  Settings settings{*system};
  NumberInput count{*system, side};
  Checkbox check_box;
  Sidebar side_menu;
  Toolbar tools;
  TabBar tabs;
  NavStack nav;
  Breadcrumb path;
  StatusBar status;
  Accordion accordion;
  Alert alert;
  Carousel carousel;
  Link link;
  gpui::DesktopWindow desktop;
  Id focused = 0;
  bool check = false, painted = false, show_notice = true;
  std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
  Time elapsed{};
  Story() {
    auto palette = *theme.snapshot();
    palette.reduced_motion = system_reduced_motion();
    theme.set(palette);
    tabs.items = {{overview, "Overview"}, {details, "Details"}};
    tabs.selected = overview;
    tabs.flex = true;
    tools.items = {{back,
                    "←",
                    false,
                    [this] {
                      nav.pop(false);
                    }},
                   {ahead,
                    "→",
                    false,
                    [this] {
                      nav.forward(false);
                    }},
                   {collapse, "☰", false, [this] {
                      side_menu.collapsed = !side_menu.collapsed;
                    }}};
    side_menu.groups = {{"Workspace",
                         {{{home,
                            "Dashboard",
                            false,
                            [this] {
                              visit(home);
                            },
                            "⌂"}},
                          {{preferences,
                            "Preferences",
                            false,
                            [this] {
                              visit(preferences);
                            },
                            "⚙"}},
                          {{library,
                            "Library",
                            false,
                            [this] {
                              visit(library);
                            },
                            "◇"}}}}};
    status.left = {{state, "Local workspace"}};
    status.right = {{help, "Preferences", false, [this] {
                       visit(preferences);
                     }}};
    path.items = {{root,
                   "Workspace",
                   false,
                   [this] {
                     nav.pop_to_root(false);
                   }},
                  {current, "Dashboard", true}};
    alert.title = "Workspace ready";
    alert.message = "Use the arrows to switch projects or open Details for the project summary.";
    alert.variant = AlertVariant::info;
    alert.closed = [this] {
      show_notice = false;
    };
    carousel.slides = {{one, "Project A   /   Interface design"},
                       {two, "Project B   /   Documentation"},
                       {three, "Project C   /   Accessibility"}};
    carousel.looping = true;
    accordion.items = {{{summary, "Project information"},
                        panel,
                        [this](gpui::Scene& s, Rect b, const ThemeTokens& t) {
                          DescriptionList info;
                          info.items = {{"Project", carousel.slides.at(carousel.selected()).label},
                                        {"Access", "Private"}};
                          info.paint(s, b, t);
                        },
                        bar * 2,
                        true}};
    link.item = {docs, "Return to dashboard", false, [this] {
                   nav.pop_to_root(false);
                 }};
    count.editor.commit("1");
    settings.pages = {{page,
                       "General",
                       {{group,
                         "Notifications",
                         {{{alerts, "Email alerts", {}}, {}, {}, SettingField{alerts, check_box}},
                          {{number, "Daily limit", {}}, {}, {}, SettingField{number, count}}}}}}};
    visit(home);
  }
  void visit(Id id) {
    if (nav.current() == id)
      return;
    nav.push({id,
              [this, id](gpui::Scene& s, Rect b, const ThemeTokens& t) {
                if (id == preferences) {
                  settings.paint(s, search, b, t, focused);
                  return;
                }
                if (id == library) {
                  Empty{"No saved projects",
                        "Save a project to see it here.",
                        {},
                        [this](gpui::Scene& scene, Rect area, const ThemeTokens& tokens) {
                          link.paint(scene, area, tokens);
                        }}
                      .paint(s, empty_id, b, t);
                  return;
                }
                tabs.paint(s, tabs_id, {b.x, b.y, b.w, bar}, t, "Project views", focused);
                b.y += bar + gap;
                if (show_notice) {
                  alert.paint(s, notice, {b.x, b.y, b.w, banner}, t);
                  b.y += banner + gap;
                }
                if (tabs.selected == overview)
                  carousel.paint(s, slides, {b.x, b.y, b.w, deck}, t, elapsed, focused);
                else
                  accordion.paint(s, b, t, elapsed, focused);
              }},
             false);
  }
  std::string title() const override { return "GPUI Kit  /  Workspace"; }
  std::pair<int, int> initial_size() const override { return {width, height}; }
  void opened(gpui::DesktopWindow& w) override { desktop = w; }
  void drawn(gpui::DrawOutcome result) override {
    if (check && result.attempts) {
      painted = true;
      desktop.close();
    }
  }
  bool animating() const override {
    return (nav.current() == home && (tabs.selected == overview ? carousel.animating() : accordion.animating())) ||
           side_menu.progress != (side_menu.collapsed ? 1.f : 0.f);
  }
  bool route(const gpui::Event& e, Id id) {
    if (id >= home && id <= library)
      return side_menu.handle(e, id);
    if (id >= back && id <= collapse)
      return tools.handle(e, id);
    if (id == root)
      return path.handle(e, id);
    if (id == help)
      return status.handle(e, id);
    if (nav.current() == preferences)
      return settings.handle(e, search, id);
    if (nav.current() == library)
      return id == docs && link.handle(e);
    if (id == overview || id == details)
      return tabs.handle(e, id);
    if (id == notice + 1)
      return alert.handle(e, notice, id);
    if (id == summary)
      return accordion.handle(e, id);
    return id >= slides && id <= three && carousel.handle(e, slides, id);
  }
  bool intercept_key(const gpui::Event& e) override {
    if (!route(e, focused))
      return false;
    desktop.schedule_frame({gpui::FrameSource::application, true});
    return true;
  }
  void event(const gpui::Event& e, Id id) override {
    if (route(e, id))
      desktop.schedule_frame({gpui::FrameSource::application, true});
  }
  gpui::Scene render(float w, float h, Id focus) override {
    focused = focus;
    auto now = std::chrono::steady_clock::now();
    elapsed = std::chrono::duration_cast<Time>(now - last);
    last = now;
    auto snapshot = theme.snapshot();
    auto& t = *snapshot;
    gpui::Scene s;
    auto background = gpui::Element{1, {0, 0, w, h}, "", gpui::Role::label, t.background};
    background.tabStop = background.hitTest = false;
    s.add(std::move(background));
    side_menu.selected = nav.current();
    auto x = side_menu.paint(
                 s, side_id, {gap, gap, std::min(side, w / 3), h - bar - gap * 2}, t, "Workspace", elapsed, focus) +
             gap * 2;
    auto available = std::max(0.f, w - x - gap);
    auto actions = std::min(available / 2, action_width);
    path.items.back().label = nav.current() == home          ? "Dashboard"
                              : nav.current() == preferences ? "Preferences"
                                                             : "Library";
    path.paint(s, crumb_id, {x, gap, available - actions, bar}, t, "Location");
    tools.paint(s, tools_id, {x + available - actions, gap, actions, bar}, t, "Navigation", focus);
    nav.paint(s, {x, gap * 2 + bar, available, std::max(0.f, h - gap * 3 - bar * 2)}, t, elapsed, focus);
    status.paint(s, status_id, {gap, h - bar, std::max(0.f, w - gap * 2), bar}, t, "Workspace status");
    return s;
  }
};
}  // namespace composition_gallery
