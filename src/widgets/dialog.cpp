#include "cppaint/widgets/dialog.hpp"

#include <stdexcept>

#include "cppaint/core/application.hpp"

namespace cppaint {

namespace {

IPlatformFactory& RequireAppFactory() {
  Application* app = Application::Current();
  if (app == nullptr) {
    throw std::runtime_error(
        "cppaint::Dialog requires an active cppaint::Application instance.");
  }
  return app->PlatformFactory();
}

}  // namespace

Dialog::Dialog() : Dialog(RequireAppFactory()) {}

Dialog::Dialog(IPlatformFactory& factory)
    : Window(factory, NonRegisteringTag{}) {}

int Dialog::ShowModal(Window& owner) {
  SetTheme(owner.CurrentTheme());
  result_ = static_cast<int>(DialogResult::kNone);
  modal_running_ = true;

  owner.PlatformWindow().SetEnabled(false);
  Show();

  PlatformFactory().RunModalLoop([this]() { return modal_running_; });

  owner.PlatformWindow().SetEnabled(true);
  Hide();
  return result_;
}

void Dialog::EndDialog(int result) {
  result_ = result;
  modal_running_ = false;
  Hide();
}

bool Dialog::OnCloseRequested() {
  EndDialog(DialogResult::kCancel);
  // Prevent destroying the native HWND so the Dialog object can be reopened or
  // safely destroyed by C++ scope.
  return false;
}

}  // namespace cppaint
