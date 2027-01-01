#include <span>
#include "gallery_view.h"

namespace gallery_check {
inline constexpr auto close_x = 940;
inline constexpr auto caption_x = 200;
inline constexpr auto title_y = 20;
inline constexpr auto width = 980;
inline constexpr auto height = 560;
inline constexpr auto layout_width = 469;
inline constexpr auto last_key = 149;
inline constexpr auto narrow_width = 600;
inline constexpr auto narrow_height = 400;
inline constexpr auto min_nodes = 10;
inline constexpr auto extra_lines = 24;
inline constexpr auto wheel_fraction = .25f;
inline constexpr auto compact_width = 640;
inline constexpr auto compact_height = 480;
inline constexpr auto wheel_pixels = 25;
inline constexpr auto large_wheel = 10;
}  // namespace gallery_check
static int fail(int line) {
  std::cerr << "Gallery check failed at line " << line << '\n';
  return 1;
}
static bool check_editor_events(Gallery& view) {
  gpui::Window window;
  const auto draw = [&] {
    window.commit(view.render(gallery_check::width, gallery_check::height, window.focus));
  };
  window.focus = gallery_ui::thread_input;
  view.channel.draft.commit("drag to select");
  draw();
  const auto box = view.channel.composer;
  const auto x = box.x + gallery_ui::padding, y = box.y + gallery_ui::vertical_padding + 1;
  view.event({Kind::down, x, y}, gallery_ui::channel_input);
  window.focus = gallery_ui::channel_input;
  draw();
  // A captured drag can leave the field before release.
  view.event({Kind::move, x + gallery_check::wheel_pixels, y}, 0);
  view.event({Kind::up, x + gallery_check::wheel_pixels, y}, 0);
  if (view.channel.draft.model().selected_text().empty())
    return false;
  view.menu_selected(gallery_ui::sign_in);
  for (const auto id : {gallery_ui::login, gallery_ui::password}) {
    auto& field = id == gallery_ui::login ? view.login : view.password;
    field.commit("test value");
    draw();
    const auto item = std::ranges::find(window.scene.nodes, id, &Element::id);
    if (item == window.scene.nodes.end())
      return false;
    const auto left = item->bounds.x + gallery_ui::padding;
    const auto top = item->bounds.y + gallery_ui::vertical_padding + 1;
    view.event({Kind::down, left, top}, id);
    draw();
    view.event({Kind::up, left, top}, id);
    if (field.model().selection().first != 0)
      return false;
    view.event({Kind::down, left, top}, id);
    view.event({Kind::move, left + gallery_check::wheel_pixels, top}, 0);
    view.event({Kind::up, left + gallery_check::wheel_pixels, top}, 0);
    if (field.model().selected_text().empty())
      return false;
  }
  view.overlays.escape();
  draw();
  view.menu_selected(gallery_ui::settings);
  draw();
  for (const auto code : {gallery_ui::enter, gallery_ui::space}) {
    Event press{Kind::key_down};
    press.code = code;
    const auto before = view.theme.snapshot()->background;
    view.intercept_key(press);
    const auto after = view.theme.snapshot()->background;
    press.repeat = true;
    view.intercept_key(press);
    Event release{Kind::activate};
    release.code = code;
    release.click = KeyboardClick{code == gallery_ui::enter ? KeyboardButton::enter : KeyboardButton::space, {}};
    view.event(release, gallery_ui::theme_button);
    if (before == after || view.theme.snapshot()->background != after)
      return false;
  }
  return true;
}
int main(int argc, char** argv) try {
  const std::span arguments(argv, static_cast<size_t>(argc));
  App app;
  auto view = std::make_shared<Gallery>(app);
  if (argc == 2 && std::string_view(arguments[1]) == "--acceptance") {
    view->acceptance.emplace();
    std::cout << "Follow the live Windows checks in docs/preview.md. Close the gallery to report.\n";
    const auto status = windows()->run(app, {view}, Mode::automatic);
    return status ? status : view->acceptance->report();
  }
  if (argc == 2 && std::string_view(arguments[1]) == "--check") {
    view->menu_selected(gallery_ui::preview);
    auto preview = view->render(gallery_check::width, gallery_check::height, 0);
    preview.prepare();
    if (preview.hit(gallery_check::close_x, gallery_check::title_y) != gallery_ui::close_button ||
        view->hit_control(gallery_check::close_x, gallery_check::title_y) != WindowControl::client ||
        view->hit_control(gallery_check::caption_x, gallery_check::title_y) != WindowControl::caption)
      return fail(__LINE__);
    view->event({Kind::up}, gallery_ui::close_button);
    if (view->overlays.top())
      return fail(__LINE__);
    auto scene = view->render(gallery_check::width, gallery_check::height, 0);
    auto again = view->render(gallery_check::width, gallery_check::height, 0);
    gpui::Window window;
    window.commit(again);
    view->drawn({{}, 1, true});
    window.focus = gallery_ui::thread_input;
    window.commit(view->render(gallery_check::width, gallery_check::height, window.focus));
    for (const auto& [id, name] :
         {std::pair{gallery_ui::channel_input, "Channel draft"}, std::pair{gallery_ui::thread_input, "Thread draft"}}) {
      const auto& nodes = window.scene.nodes;
      auto node = std::ranges::find(nodes, id, &Element::id);
      if (node == nodes.end() || node->role != Role::edit || node->accessibleName != name)
        return fail(__LINE__);
    }
    view->menu_selected(gallery_ui::settings);
    window.commit(view->render(gallery_check::width, gallery_check::height, window.focus));
    if (window.focus != gallery_ui::theme_button)
      return fail(__LINE__);
    Event tab{Kind::key_down};
    tab.code = VK_TAB;
    view->intercept_key(tab);
    window.commit(view->render(gallery_check::width, gallery_check::height, window.focus));
    if (window.focus != gallery_ui::motion_button)
      return fail(__LINE__);
    tab.code = VK_ESCAPE;
    view->intercept_key(tab);
    window.commit(view->render(gallery_check::width, gallery_check::height, window.focus));
    if (window.focus != gallery_ui::thread_input)
      return fail(__LINE__);
    if (view->channel.measured || view->thread.measured || again.nodes.size() != scene.nodes.size())
      return fail(__LINE__);
    for (const auto& row : scene.nodes) {
      if (row.role != Role::row)
        continue;
      auto match = std::ranges::find(again.nodes, row.id, &Element::id);
      if (match == again.nodes.end() || match->text != row.text || match->runs.size() != row.runs.size() ||
          match->bounds.y != row.bounds.y)
        return fail(__LINE__);
    }
    for (Id key = gallery_check::last_key; key > 0; --key)
      view->thread.prepare(key, gallery_check::layout_width, view->theme.snapshot()->font_size);
    if (view->thread.prepared.size() != gallery_ui::cache_limit || !view->thread.prepared.contains(1) ||
        view->thread.prepared.contains(gallery_check::last_key))
      return fail(__LINE__);
    view->event({Kind::wheel, 0, 1}, gallery_ui::thread_message);
    view->event({Kind::input, 0, 0, "@"}, gallery_ui::channel_input);
    auto next = view->render(gallery_check::narrow_width, gallery_check::narrow_height, gallery_ui::channel_input);
    if (scene.nodes.size() < gallery_check::min_nodes ||
        std::ranges::none_of(next.nodes,
                             [](const Element& node) {
                               return node.id == gallery_ui::suggestion && node.text == "@Mira" && node.deferredPaint;
                             }) ||
        !view->thread.list.scrolled_up() || view->channel.list.scrolled_up())
      return fail(__LINE__);
    view->event({Kind::activate}, gallery_ui::suggestion);
    view->event({Kind::activate}, gallery_ui::send);
    view->menu_selected(gallery_ui::settings);
    view->event({Kind::activate}, gallery_ui::theme_button);
    view->event({Kind::activate}, gallery_ui::motion_button);
    if (view->theme.snapshot()->reduced_motion == kit::system_reduced_motion() ||
        view->render(gallery_check::compact_width, gallery_check::compact_height, 0).nodes.back().id !=
            gallery_ui::close_button)
      return fail(__LINE__);
    view->event({Kind::activate}, gallery_ui::close_button);
    view->menu_selected(gallery_ui::verification);
    for (unsigned key = '0'; key < '4'; ++key) {
      Event e{Kind::key_down};
      e.code = key;
      view->intercept_key(e);
    }
    if (view->overlays.top() || view->notifications.visible().size() != 1)
      return fail(__LINE__);
    // Finish the modal close before routing keys to the other pane.
    window.commit(view->render(gallery_check::compact_width, gallery_check::compact_height, window.focus));
    view->drawn({{}, 1, true});
    view->thread.draft.commit(std::string(gallery_check::extra_lines, '\n') + "end");
    view->render(gallery_check::compact_width, gallery_check::compact_height, gallery_ui::thread_input);
    const auto offset = view->thread.list.offset();
    const auto inside = view->thread.draft.scroll_offset();
    view->event({Kind::wheel, 0, gallery_check::wheel_fraction}, gallery_ui::thread_input);
    view->render(gallery_check::compact_width, gallery_check::compact_height, gallery_ui::thread_input);
    if (inside < gallery_check::wheel_pixels ||
        view->thread.draft.scroll_offset() != inside - gallery_check::wheel_pixels ||
        view->thread.list.offset() != offset)
      return fail(__LINE__);
    view->event({Kind::wheel, 0, gallery_check::large_wheel}, gallery_ui::thread_input);
    if (view->thread.draft.scroll_offset() != 0 || view->thread.list.offset() >= offset)
      return fail(__LINE__);
    if (!view->intercept_key({Kind::key_down, 0, 0, {}, Pointer::mouse, 0, 0, 'A', true}) ||
        view->thread.draft.model().selected_text() != view->thread.draft.model().text())
      return fail(__LINE__);
    if (!check_editor_events(*view))
      return fail(__LINE__);
    return view->channel.posts == std::vector<std::string>{"@Mira "} && view->thread.posts.empty() ? 0 : 1;
  }
  if (argc == 2 &&
      (std::string_view(arguments[1]) == "--native-check" || std::string_view(arguments[1]) == "--hardware-check")) {
    view->hidden_check = true;
    auto result =
        windows(false, true)
            ->run(app, {view}, std::string_view(arguments[1]) == "--hardware-check" ? Mode::hardware : Mode::warp);
    return view->painted ? result : 1;
  }
  return windows()->run(app, {view}, Mode::automatic);
} catch (const std::exception& e) {
  std::cerr << e.what();
  return fail(__LINE__);
}
