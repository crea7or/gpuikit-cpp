#pragma once
#include "../src/windows_drag.h"

// COM headers require the Windows types above.
#include <wrl/client.h>
#include <array>

namespace {
constexpr int menu_x = 10, menu_y = 15, title_capacity = 30;
BOOL WINAPI inspect_menu(HMENU menu, UINT flags, int x, int y, int, HWND, LPCRECT) {
  std::array<wchar_t, title_capacity> title{};
  if (!(flags & TPM_RETURNCMD) || x != menu_x || y != menu_y || GetMenuItemCount(menu) != 3 ||
      !GetMenuStringW(menu, 1, title.data(), title_capacity, MF_BYCOMMAND) ||
      std::wstring_view(title.data()) != L"Копировать" || !(GetMenuState(menu, 1, MF_BYCOMMAND) & MF_CHECKED) ||
      !(GetMenuState(menu, 2, MF_BYCOMMAND) & MF_GRAYED) || GetMenuItemCount(GetSubMenu(menu, 2)) != 1)
    return 0;
  return 1;
}
// Windows returns the ID of the chosen item at any depth.
BOOL WINAPI choose_child(HMENU menu, UINT, int, int, int, HWND, LPCRECT) {
  return static_cast<BOOL>(GetMenuItemID(GetSubMenu(menu, 2), 0));
}
BOOL WINAPI inspect_separator(HMENU menu, UINT, int, int, int, HWND, LPCRECT) {
  const auto child = GetSubMenu(menu, 2);
  return GetMenuItemCount(menu) == 3 && (GetMenuState(menu, 1, MF_BYPOSITION) & MF_SEPARATOR) &&
         GetMenuItemCount(child) == 2 && (GetMenuState(child, 0, MF_BYPOSITION) & MF_SEPARATOR);
}
void verify_menu() {
  using namespace gpui_kit;
  NativeMenu menu;
  auto owner = std::make_shared<int>(0);
  menu.add({1, "Копировать", true, true}, owner, [&] {
    ++*owner;
  });
  menu.add({2, "Disabled", false}, owner, [] {});
  NativeMenu divided;
  divided.add({1, "Copy"}, owner, [&] {
    ++*owner;
  });
  divided.add(gpui::MenuItem::separator(), owner, [] {});
  divided.add({2, "More", true, false, {gpui::MenuItem::separator(), {3, "Item"}}}, owner, [] {});
  if (!detail::track_menu(divided, GetDesktopWindow(), menu_x, menu_y, inspect_separator) || *owner != 1)
    throw std::runtime_error("native menu separator");
  *owner = 0;
  unsigned chosen = 0;
  menu.add({3, "Group", true, false, {{4, "Item"}}}, owner, [&](unsigned id) {
    chosen = id;
  });
  if (!detail::track_menu(menu, GetDesktopWindow(), menu_x, menu_y, inspect_menu) || *owner != 1)
    throw std::runtime_error("native menu dispatch");
  if (!detail::track_menu(menu, GetDesktopWindow(), menu_x, menu_y, choose_child) || chosen != 4)
    throw std::runtime_error("native submenu dispatch");
  owner.reset();
  if (detail::track_menu(menu, GetDesktopWindow(), menu_x, menu_y, choose_child))
    throw std::runtime_error("expired submenu action");
  if (detail::track_menu(menu, GetDesktopWindow(), menu_x, menu_y, inspect_menu))
    throw std::runtime_error("expired menu action");
}
HRESULT WINAPI receive_payload(HWND, IDataObject* data, IDropSource*, DWORD permitted, DWORD* effect) {
  FORMATETC format{CF_UNICODETEXT, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
  STGMEDIUM medium{};
  if (FAILED(data->GetData(&format, &medium)))
    return E_FAIL;
  auto text = static_cast<const wchar_t*>(GlobalLock(gpui_kit::detail::global_memory(medium)));
  bool ok = text && std::wstring_view(text) == L"Я😀 draft";
  if (text)
    GlobalUnlock(gpui_kit::detail::global_memory(medium));
  ReleaseStgMedium(&medium);
  if (!ok)
    return E_FAIL;
  *effect = permitted & DROPEFFECT_MOVE ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
  return DRAGDROP_S_DROP;
}
HRESULT WINAPI reject_payload(HWND, IDataObject*, IDropSource*, DWORD, DWORD*) {
  return DRAGDROP_S_CANCEL;
}
HRESULT WINAPI route_payload(HWND hwnd, IDataObject* data, IDropSource*, DWORD permitted, DWORD* effect) {
  using namespace gpui_kit;
  Microsoft::WRL::ComPtr<IDropTarget> target;
  bool received = false;
  target.Attach(detail::make_text_target(
      hwnd,
      [](float x, float) {
        return x >= 0;
      },
      [&](float, float, std::string text, Input::Drop choice) {
        received = text == "Я😀 draft" && choice == Input::Drop::copy;
        return received;
      }));
  auto rejected = [&](DWORD keys, POINTL p) {
    *effect = permitted;
    return SUCCEEDED(target->DragOver(keys, p, effect)) && !*effect;
  };
  *effect = permitted;
  constexpr LONG outside_x = -100;
  if (FAILED(target->DragEnter(data, MK_CONTROL, {1, 1}, effect)) || *effect != DROPEFFECT_COPY ||
      !rejected(MK_SHIFT, {1, 1}) || !rejected(0, {outside_x, 1}))
    return E_FAIL;
  *effect = permitted;
  if (FAILED(target->Drop(data, MK_CONTROL, {1, 1}, effect)) || !received || *effect != DROPEFFECT_COPY)
    return E_FAIL;
  return DRAGDROP_S_DROP;
}
void drag_payload() {
  using namespace gpui_kit;
  STGMEDIUM empty{};
  REQUIRE(detail::global_memory(empty) == nullptr);
  using Drop = Input::Drop;
  auto hwnd = GetDesktopWindow();
  if (detail::send_text(hwnd, "Я😀 draft", false, route_payload) != Drop::copy ||
      detail::send_text(hwnd, "Я😀 draft", true, receive_payload) != Drop::move ||
      detail::send_text(hwnd, "Я😀 draft", false, receive_payload) != Drop::copy ||
      detail::send_text(hwnd, "Я😀 draft", true, reject_payload) != Drop::cancel ||
      drag_text(nullptr, "x") != Drop::cancel ||
      detail::send_text(hwnd, "\xff", false, receive_payload) != Drop::cancel)
    throw std::runtime_error("OLE text payload round trip");
}
}  // namespace
