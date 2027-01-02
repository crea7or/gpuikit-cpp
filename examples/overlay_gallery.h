#pragma once
#include <gpui/desktop.h>
#include <gpui/frame.h>
#include <gpui_kit/kit.h>
namespace overlay_gallery {
using namespace gpui_kit;
constexpr int width = 720, height = 510;
constexpr float margin = 32, bar = 40, body = 300, card = 132;
constexpr Id search = 100, dialog = 200, accept = 201, cancel = 202, drawer = 210, close = 211, toast = 220, file = 230,
             menu_id = 240, live = 260, actions = 270;
constexpr unsigned ask = 10, show_sheet = 11, notify = 12;
struct Story final : gpui::View {
  std::shared_ptr<void> owner = std::make_shared<int>();
  std::unique_ptr<gpui::TextSystem> system = gpui::windows_text();
  Theme theme;
  CommandPalette palette{*system};
  WindowRoot root;
  NotificationList notes;
  AppMenuBar menus;
  LiveRegion status;
  gpui::DesktopWindow desktop;
  Id focused = 0;
  bool check = false, painted = false;
  std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
  Story() {
    auto tokens = *theme.snapshot();
    tokens.reduced_motion = system_reduced_motion();
    theme.set(tokens);
    palette.reset({{"Workspace",
                    {{{ask,
                       "Archive project",
                       false,
                       [this] {
                         run(ask);
                       }},
                      "confirm",
                      "Dialog"},
                     {{show_sheet,
                       "Show project details",
                       false,
                       [this] {
                         run(show_sheet);
                       }},
                      "inspect",
                      "Sheet"}}},
                   {"Activity",
                    {{{notify,
                       "Send an in-app notification",
                       false,
                       [this] {
                         run(notify);
                       }},
                      "message",
                      "Toast"}}}});
    NativeMenu commands;
    commands.add(gpui::MenuItem::action("Archive project", ask), owner, [this] {
      run(ask);
    });
    commands.add(gpui::MenuItem::separator(), owner, [] {});
    commands.add(gpui::MenuItem::action("Project details", show_sheet), owner, [this] {
      run(show_sheet);
    });
    menus.items.push_back({{file, "Project  ▾"}, commands});
    status.text = "Select a command or open the Project menu.";
  }
  void run(unsigned command) {
    if (command == notify) {
      notes.push({toast,
                  "Your changes are saved.",
                  "Project",
                  {},
                  NotificationType::success,
                  NotificationDelivery::in_app,
                  Corner::bottom_right});
      return;
    }
    if (!root.focus().top())
      root.focus().focus(search, true);
    if (command == ask) {
      AlertDialog panel(dialog, owner, "Archive this project?", accept, cancel);
      panel.panel.confirm = "Archive";
      panel.panel.description = "You can restore it from the archive.";
      panel.panel.height = card;
      panel.panel.changed = [this](DialogChangeReason why) {
        status.update(why == DialogChangeReason::confirm ? "Project archived." : "Archive cancelled.");
      };
      panel.show(root);
    } else {
      Sheet sheet(drawer, owner, "Project details", Placement::right, {actions});
      sheet.panel.close_id = close;
      sheet.panel.content = [](gpui::Scene& s, Rect b, const ThemeTokens& t) {
        DescriptionList info;
        info.items = {{"Name", "Design review"}, {"Visibility", "Private"}};
        auto used = info.paint(s, b, t);
        s.add(Button{actions, "Archive project"}.present({b.x, b.y + used, b.w, bar}, t));
      };
      sheet.show(root);
    }
  }
  std::string title() const override { return "GPUI Kit  /  Commands"; }
  std::pair<int, int> initial_size() const override { return {width, height}; }
  void opened(gpui::DesktopWindow& w) override { desktop = w; }
  void drawn(gpui::DrawOutcome frame) override {
    if (check && frame.attempts) {
      painted = true;
      desktop.close();
    }
  }
  bool animating() const override { return root.animating() || notes.animating(); }
  bool route(const gpui::Event& e, Id id) {
    if (root.focus().top()) {
      if (root.route(e, id))
        return true;
      if (id == actions && is_activation(e) && root.focus().top() == drawer) {
        run(ask);
        return true;
      }
      return false;
    }
    if (menus.popup.expanded() || id == file)
      return menus.handle(e, id, focused);
    if (id == toast || id == toast + 1)
      return notes.handle(e, id);
    return palette.handle(e, search, id);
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
    auto dt = std::chrono::duration_cast<Time>(now - last);
    last = now;
    auto snapshot = theme.snapshot();
    auto& t = *snapshot;
    gpui::Scene s;
    Rect viewport{0, 0, w, h};
    auto background = gpui::Element{1, viewport, "", gpui::Role::label, t.background};
    background.hitTest = background.tabStop = false;
    s.add(std::move(background));
    auto available = std::max(0.f, w - 2 * margin);
    palette.paint(s, search, {margin, margin + bar, available, body}, t, focus);
    status.paint(s, live, {margin, h - margin - bar, available, bar}, t);
    menus.paint(s, menu_id, {margin, margin, available, bar}, viewport, t);
    root.paint(s, viewport, t, dt);
    notes.paint(s, viewport, t, dt, focus);
    return s;
  }
};
}  // namespace overlay_gallery
