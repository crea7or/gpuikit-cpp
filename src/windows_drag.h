#pragma once
#include <gpui_kit/controls.h>
#include <gpui_kit/text.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <ole2.h>
#include <windows.h>
namespace gpui_kit::detail {
class OleApartment final {
  HRESULT result = OleInitialize(nullptr);

 public:
  OleApartment() noexcept = default;
  OleApartment(const OleApartment&) = delete;
  OleApartment& operator=(const OleApartment&) = delete;
  OleApartment(OleApartment&&) = delete;
  OleApartment& operator=(OleApartment&&) = delete;
  [[nodiscard]] bool initialized() const noexcept { return SUCCEEDED(result); }
  ~OleApartment() {
    if (initialized())
      OleUninitialize();
  }
};
// STGMEDIUM is a tagged Win32 union. Only access the active HGLOBAL arm.
inline HGLOBAL global_memory(const STGMEDIUM& medium) noexcept {
  if (medium.tymed != TYMED_HGLOBAL)
    return nullptr;
  return medium.hGlobal;  // NOLINT(cppcoreguidelines-pro-type-union-access)
}
inline void set_global_memory(STGMEDIUM& medium, HGLOBAL storage) noexcept {
  medium.tymed = TYMED_HGLOBAL;
  medium.hGlobal = storage;  // NOLINT(cppcoreguidelines-pro-type-union-access)
}
using DragTransport = HRESULT(WINAPI*)(HWND, IDataObject*, IDropSource*, DWORD, DWORD*);
Input::Drop send_text(void*, std::string_view, bool, DragTransport);
bool track_menu(const NativeMenu&, HWND, int, int, decltype(&TrackPopupMenu));
// COM ownership transfers to the caller, as with CoCreateInstance.
IDropTarget* make_text_target(HWND, TextDropTarget::Accept, TextDropTarget::Receive);
}  // namespace gpui_kit::detail
