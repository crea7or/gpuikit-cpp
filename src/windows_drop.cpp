#include "windows_drag.h"

// COM headers require the Windows types above.
#include <wrl/client.h>

#include <atomic>
#include <utility>

namespace gpui_kit {
namespace {
constexpr auto standard_dpi = 96;
}

namespace {
using Microsoft::WRL::ComPtr;
struct Apartment {
  Apartment(const Apartment&) = delete;
  Apartment& operator=(const Apartment&) = delete;
  Apartment(Apartment&&) = delete;
  Apartment& operator=(Apartment&&) = delete;

  Apartment() {
    if (FAILED(OleInitialize(nullptr)))
      throw std::runtime_error("OLE requires a UI apartment");
  }
  ~Apartment() { OleUninitialize(); }
};
FORMATETC unicode_text() {
  return {CF_UNICODETEXT, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
}
std::optional<std::string> read_text(IDataObject& object) {
  auto format = unicode_text();
  STGMEDIUM data{};
  if (FAILED(object.GetData(&format, &data)))
    return {};
  struct ReleaseData {
    explicit ReleaseData(STGMEDIUM& v) : value(&v) {}
    ReleaseData(const ReleaseData&) = delete;
    ReleaseData& operator=(const ReleaseData&) = delete;
    ReleaseData(ReleaseData&&) = delete;
    ReleaseData& operator=(ReleaseData&&) = delete;
    STGMEDIUM* value;
    ~ReleaseData() { ReleaseStgMedium(value); }
  } release{data};
  const auto storage = detail::global_memory(data);
  if (!storage)
    return {};
  auto count = GlobalSize(storage) / sizeof(wchar_t);
  constexpr size_t max_units = 16 * 1024 * 1024;
  if (!count || count > max_units)
    return {};
  auto ptr = static_cast<const wchar_t*>(GlobalLock(storage));
  if (!ptr)
    return {};
  struct Unlock {
    explicit Unlock(HGLOBAL v) : value(v) {}
    Unlock(const Unlock&) = delete;
    Unlock& operator=(const Unlock&) = delete;
    Unlock(Unlock&&) = delete;
    Unlock& operator=(Unlock&&) = delete;

    HGLOBAL value;
    ~Unlock() { GlobalUnlock(value); }
  } unlock{storage};
  const std::wstring_view buffer(ptr, count);
  const auto end = buffer.find(L'\0');
  if (end == buffer.npos || end == 0)
    return {};
  auto length = static_cast<int>(end);
  int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, ptr, length, nullptr, 0, nullptr, nullptr);
  if (!n)
    return {};
  std::string result(n, 0);
  if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, ptr, length, result.data(), n, nullptr, nullptr) != n)
    return {};
  return result;
}
struct Target final : IDropTarget {
  std::atomic<ULONG> refs{1};
  HWND window;
  TextDropTarget::Accept accept;
  TextDropTarget::Receive receive;
  bool supports = false;
  Target(HWND w, TextDropTarget::Accept a, TextDropTarget::Receive r)
      : window(w), accept(std::move(a)), receive(std::move(r)) {}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) noexcept override {
    if (!out)
      return E_POINTER;
    *out = nullptr;
    if (iid != IID_IUnknown && iid != IID_IDropTarget)
      return E_NOINTERFACE;
    *out = static_cast<IDropTarget*>(this);
    AddRef();
    return S_OK;
  }
  ULONG STDMETHODCALLTYPE AddRef() noexcept override { return ++refs; }
  ULONG STDMETHODCALLTYPE Release() noexcept override {
    auto n = --refs;
    if (!n)
      delete this;
    return n;
  }
  HRESULT STDMETHODCALLTYPE DragLeave() noexcept override {
    supports = false;
    return S_OK;
  }
  HRESULT route(POINTL point, DWORD keys, DWORD* effect, IDataObject* data) noexcept {
    if (!effect)
      return E_POINTER;
    auto allowed = *effect;
    *effect = DROPEFFECT_NONE;
    try {
      POINT p{point.x, point.y};
      if (!window || !supports || !ScreenToClient(window, &p))
        return S_OK;
      auto scale = float(GetDpiForWindow(window)) / standard_dpi;
      if (scale <= 0)
        return S_OK;
      float x = float(p.x) / scale, y = float(p.y) / scale;
      auto accepts = accept;
      if (!accepts || !accepts(x, y) || !window)
        return S_OK;
      DWORD choice = keys & MK_CONTROL           ? DROPEFFECT_COPY
                     : keys & MK_SHIFT           ? DROPEFFECT_MOVE
                     : allowed & DROPEFFECT_COPY ? DROPEFFECT_COPY
                                                 : DROPEFFECT_MOVE;
      if (!(allowed & choice))
        return S_OK;
      if (data) {
        auto text = read_text(*data);
        auto deliver = receive;
        if (!text || !window || !deliver ||
            !deliver(x, y, std::move(*text), choice == DROPEFFECT_MOVE ? Input::Drop::move : Input::Drop::copy))
          return S_OK;
      }
      *effect = choice;
      return S_OK;
    } catch (...) {
      return E_FAIL;
    }
  }
  HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD keys, POINTL p, DWORD* effect) noexcept override {
    auto f = unicode_text();
    supports = data && data->QueryGetData(&f) == S_OK;
    return route(p, keys, effect, nullptr);
  }
  HRESULT STDMETHODCALLTYPE DragOver(DWORD keys, POINTL p, DWORD* effect) noexcept override {
    return route(p, keys, effect, nullptr);
  }
  HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD keys, POINTL p, DWORD* effect) noexcept override {
    if (!data)
      supports = false;
    auto result = route(p, keys, effect, data);
    supports = false;
    return result;
  }
};
}  // namespace
IDropTarget* detail::make_text_target(HWND hwnd, TextDropTarget::Accept accept, TextDropTarget::Receive receive) {
  return std::make_unique<Target>(hwnd, std::move(accept), std::move(receive)).release();
}
struct TextDropTarget::Registration {
  Registration(const Registration&) = delete;
  Registration& operator=(const Registration&) = delete;
  Registration(Registration&&) = delete;
  Registration& operator=(Registration&&) = delete;

  Apartment apartment;
  ComPtr<Target> target;
  Registration(HWND window, Accept accept, Receive receive) {
    if (!IsWindow(window) || !accept || !receive)
      throw std::invalid_argument("drop registration");
    target.Attach(std::make_unique<Target>(window, std::move(accept), std::move(receive)).release());
    if (FAILED(RegisterDragDrop(window, target.Get())))
      throw std::runtime_error("RegisterDragDrop failed");
  }
  ~Registration() {
    auto hwnd = std::exchange(target->window, nullptr);
    target->accept = {};
    target->receive = {};
    if (IsWindow(hwnd))
      RevokeDragDrop(hwnd);
  }
};
TextDropTarget::TextDropTarget(void* window, Accept accept, Receive receive)
    : registration(std::make_unique<Registration>(static_cast<HWND>(window), std::move(accept), std::move(receive))) {}
TextDropTarget::~TextDropTarget() = default;
}  // namespace gpui_kit
