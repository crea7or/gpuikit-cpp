#pragma once

#include <bit>
#include <commctrl.h>
#include <imm.h>

#include <iostream>
#include <stdexcept>

// Only enabled by --acceptance. Observe the gallery's own edit control on
// its UI thread. Keep event flags only, never the text or clipboard contents.
class DesktopAcceptance {
 public:
  void frame(HWND window) {
    const auto dpi = GetDpiForWindow(window);
    const auto monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONULL);
    if (monitor && dpi) {
      if (!initial_) {
        initial_ = monitor;
        initial_dpi_ = dpi;
      } else if (initial_ != monitor && initial_dpi_ != dpi) {
        crossed_ = true;
      } else if (crossed_ && initial_ == monitor && initial_dpi_ == dpi) {
        returned_ = true;
      }
    }
    if (auto edit = FindWindowExW(window, nullptr, L"EDIT", nullptr)) {
      if (!SetWindowSubclass(edit, observe, 2, std::bit_cast<DWORD_PTR>(this)))
        throw std::runtime_error("Could not observe the gallery editor");
    }
  }

  void accessibility(bool active) { accessibility_ |= active; }
  void copied(bool sample) { copied_ = sample; }
  void pasted(bool sample) { pasted_ |= copied_ && sample; }

  int report() const {
    std::cout << "ime_commit=" << committed_ << " ime_cancel=" << cancelled_ << " clipboard=" << pasted_
              << " mixed_dpi_roundtrip=" << returned_ << " accessibility_client=" << accessibility_ << '\n';
    return committed_ && cancelled_ && pasted_ && returned_ && accessibility_ ? 0 : 1;
  }

 private:
  static LRESULT CALLBACK observe(HWND window, UINT message, WPARAM key, LPARAM data, UINT_PTR id, DWORD_PTR state) {
    auto& self = *std::bit_cast<DesktopAcceptance*>(state);
    switch (message) {
      case WM_IME_STARTCOMPOSITION:
        self.active_ = true;
        self.preview_ = self.result_ = false;
        break;
      case WM_IME_COMPOSITION:
        if (self.active_) {
          self.preview_ |= (data & GCS_COMPSTR) != 0;
          self.result_ |= (data & GCS_RESULTSTR) != 0;
        }
        break;
      case WM_IME_ENDCOMPOSITION:
        self.committed_ |= self.active_ && self.result_;
        self.cancelled_ |= self.active_ && self.preview_ && !self.result_;
        self.active_ = false;
        break;
      case WM_NCDESTROY:
        self.active_ = false;
        RemoveWindowSubclass(window, observe, id);
        break;
    }
    return DefSubclassProc(window, message, key, data);
  }

  HMONITOR initial_{};
  UINT initial_dpi_ = 0;
  bool crossed_ = false, returned_ = false;
  bool active_ = false, preview_ = false, result_ = false;
  bool committed_ = false, cancelled_ = false;
  bool copied_ = false, pasted_ = false, accessibility_ = false;
};
