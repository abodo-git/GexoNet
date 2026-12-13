#include "flutter_window.h"

#include <flutter/standard_method_codec.h>

#include <algorithm>
#include <optional>

#include "flutter/generated_plugin_registrant.h"

FlutterWindow::FlutterWindow(const flutter::DartProject& project)
    : project_(project) {}

FlutterWindow::~FlutterWindow() {}

bool FlutterWindow::OnCreate() {
  if (!Win32Window::OnCreate()) {
    return false;
  }

  RECT frame = GetClientArea();

  // The size here must match the window dimensions to avoid unnecessary surface
  // creation / destruction in the startup path.
  flutter_controller_ = std::make_unique<flutter::FlutterViewController>(
      frame.right - frame.left, frame.bottom - frame.top, project_);
  // Ensure that basic setup of the controller was successful.
  if (!flutter_controller_->engine() || !flutter_controller_->view()) {
    return false;
  }
  RegisterPlugins(flutter_controller_->engine());

  /* The window's minimum size, asked for by the app because only the app knows
   * the text size it is drawing at: the rail carries words, words grow with
   * Windows' text size, and a fixed minimum clipped them at 225 percent. */
  window_channel_ = std::make_unique<flutter::MethodChannel<flutter::EncodableValue>>(
      flutter_controller_->engine()->messenger(), "gexonet/window",
      &flutter::StandardMethodCodec::GetInstance());
  window_channel_->SetMethodCallHandler(
      [this](const flutter::MethodCall<flutter::EncodableValue>& call,
             std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>> result) {
        if (call.method_name() != "setMinSize") {
          result->NotImplemented();
          return;
        }
        const auto* args = std::get_if<flutter::EncodableMap>(call.arguments());
        if (args == nullptr) {
          result->Error("bad_args", "setMinSize needs a width and a height");
          return;
        }
        auto width = args->find(flutter::EncodableValue("width"));
        auto height = args->find(flutter::EncodableValue("height"));
        if (width == args->end() || height == args->end()) {
          result->Error("bad_args", "setMinSize needs a width and a height");
          return;
        }
        const auto* w = std::get_if<double>(&width->second);
        const auto* h = std::get_if<double>(&height->second);
        if (w == nullptr || h == nullptr) {
          result->Error("bad_args", "setMinSize takes numbers");
          return;
        }
        min_width_ = static_cast<int>(*w + 0.5);
        min_height_ = static_cast<int>(*h + 0.5);
        /* A floor that only applies to the next drag would leave this window
         * smaller than its own layout needs until someone touched it. */
        HWND handle = GetHandle();
        RECT rect = {};
        if (handle != nullptr && ::GetWindowRect(handle, &rect)) {
          const int have_w = rect.right - rect.left;
          const int have_h = rect.bottom - rect.top;
          if (have_w < min_width_ || have_h < min_height_) {
            ::SetWindowPos(handle, nullptr, 0, 0,
                           std::max(have_w, min_width_),
                           std::max(have_h, min_height_),
                           SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
          }
        }
        result->Success();
      });
  SetChildContent(flutter_controller_->view()->GetNativeWindow());

  flutter_controller_->engine()->SetNextFrameCallback([&]() {
    this->Show();
  });

  // Flutter can complete the first frame before the "show window" callback is
  // registered. The following call ensures a frame is pending to ensure the
  // window is shown. It is a no-op if the first frame hasn't completed yet.
  flutter_controller_->ForceRedraw();

  return true;
}

void FlutterWindow::OnDestroy() {
  if (flutter_controller_) {
    flutter_controller_ = nullptr;
  }

  Win32Window::OnDestroy();
}

LRESULT
FlutterWindow::MessageHandler(HWND hwnd, UINT const message,
                              WPARAM const wparam,
                              LPARAM const lparam) noexcept {
  // Give Flutter, including plugins, an opportunity to handle window messages.
  if (flutter_controller_) {
    std::optional<LRESULT> result =
        flutter_controller_->HandleTopLevelWindowProc(hwnd, message, wparam,
                                                      lparam);
    if (result) {
      return *result;
    }
  }

  switch (message) {
    case WM_GETMINMAXINFO: {
      if (min_width_ > 0 && min_height_ > 0) {
        auto* info = reinterpret_cast<MINMAXINFO*>(lparam);
        /* Track sizes are whole windows, not client areas, so the frame is
         * added back: without it the client would be the frame narrower than
         * the size the app asked for. */
        RECT window_rect = {};
        RECT client_rect = {};
        if (::GetWindowRect(hwnd, &window_rect) && ::GetClientRect(hwnd, &client_rect)) {
          const int frame_w = (window_rect.right - window_rect.left) -
                              (client_rect.right - client_rect.left);
          const int frame_h = (window_rect.bottom - window_rect.top) -
                              (client_rect.bottom - client_rect.top);
          info->ptMinTrackSize.x = min_width_ + frame_w;
          info->ptMinTrackSize.y = min_height_ + frame_h;
        }
        return 0;
      }
      break;
    }
    case WM_FONTCHANGE:
      flutter_controller_->engine()->ReloadSystemFonts();
      break;
  }

  return Win32Window::MessageHandler(hwnd, message, wparam, lparam);
}
