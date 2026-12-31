#include <bit>
#include "windows_drag.h"

#include <gpui_kit/controls.h>
#include <shlobj.h>
#include <windows.h>
#include <wrl/client.h>
namespace gpui_kit {
bool NativeMenu::popup(void* window, int x, int y) const {
  return detail::track_menu(*this, static_cast<HWND>(window), x, y, TrackPopupMenu);
}
bool detail::track_menu(const NativeMenu& commands, HWND owner, int x, int y, decltype(&TrackPopupMenu) track) {
  if (!IsWindow(owner))
    return false;
  using Menu = std::unique_ptr<std::remove_pointer_t<HMENU>, decltype(&DestroyMenu)>;
  auto build = [](auto& self, const std::vector<gpui::MenuItem>& list) -> Menu {
    Menu menu(CreatePopupMenu(), DestroyMenu);
    if (!menu)
      throw std::runtime_error("popup allocation");
    for (auto& item : list) {
      if (item.title.empty() && item.children.empty()) {
        if (!AppendMenuW(menu.get(), MF_SEPARATOR, 0, nullptr))
          throw std::runtime_error("menu separator");
        continue;
      }
      auto count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, item.title.c_str(), -1, nullptr, 0);
      if (!count)
        throw std::invalid_argument("menu title");
      std::wstring label(count, L'\0');
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, item.title.c_str(), -1, label.data(), count);
      UINT flags = MF_STRING | (item.enabled ? 0 : MF_GRAYED) | (item.checked ? MF_CHECKED : 0);
      Menu child(nullptr, DestroyMenu);
      UINT_PTR key = item.id;
      if (!item.children.empty()) {
        child = self(self, item.children);
        flags |= MF_POPUP;
        key = std::bit_cast<UINT_PTR>(child.get());
      }
      if (!AppendMenuW(menu.get(), flags, key, label.c_str()))
        throw std::runtime_error("menu item");
      child.release();
    }
    return menu;
  };
  auto snapshot = commands;
  auto menu = build(build, snapshot.items());
  auto command = track(menu.get(), TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, x, y, 0, owner, nullptr);
  return command && IsWindow(owner) && snapshot.invoke(unsigned(command));
}
bool system_reduced_motion() {
  BOOL enabled = TRUE;
  return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0) && !enabled;
}
Input::Drop drag_text(void* window, std::string_view text, bool allow_move) {
  return detail::send_text(window, text, allow_move, SHDoDragDrop);
}
Input::Drop detail::send_text(void* window, std::string_view text, bool allow_move, DragTransport transfer) {
  using Drop = Input::Drop;
  if (!window || text.empty() || text.size() > INT_MAX || text.find(char{}) != text.npos)
    return Drop::cancel;
  auto size = static_cast<int>(text.size());
  auto count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), size, nullptr, 0);
  if (!count)
    return Drop::cancel;
  auto hr = OleInitialize(nullptr);
  if (FAILED(hr))
    return Drop::cancel;
  struct Apartment {
    Apartment() = default;
    Apartment(const Apartment&) = delete;
    Apartment& operator=(const Apartment&) = delete;
    Apartment(Apartment&&) = delete;
    Apartment& operator=(Apartment&&) = delete;

    ~Apartment() { OleUninitialize(); }
  } apartment;
  Microsoft::WRL::ComPtr<IDataObject> data;
  if (FAILED(SHCreateDataObject(nullptr, 0, nullptr, nullptr, IID_PPV_ARGS(&data))))
    return Drop::cancel;
  FORMATETC format{CF_UNICODETEXT, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
  STGMEDIUM medium{};
  auto storage = GlobalAlloc(GHND, (static_cast<size_t>(count) + 1) * sizeof(wchar_t));
  if (!storage)
    return Drop::cancel;
  detail::set_global_memory(medium, storage);
  auto p = static_cast<wchar_t*>(GlobalLock(storage));
  if (!p) {
    ReleaseStgMedium(&medium);
    return Drop::cancel;
  }
  auto copied = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), size, p, count);
  GlobalUnlock(storage);
  if (copied != count || FAILED(data->SetData(&format, &medium, TRUE))) {
    ReleaseStgMedium(&medium);
    return Drop::cancel;
  }
  DWORD effect = 0;
  hr = transfer(
      static_cast<HWND>(window), data.Get(), nullptr, DROPEFFECT_COPY | (allow_move ? DROPEFFECT_MOVE : 0), &effect);
  if (hr != DRAGDROP_S_DROP)
    return Drop::cancel;
  if (allow_move && effect == DROPEFFECT_MOVE)
    return Drop::move;
  return effect == DROPEFFECT_COPY ? Drop::copy : Drop::cancel;
}
}  // namespace gpui_kit
