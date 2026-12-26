#pragma once

#include "cppaint/widgets/window.hpp"

namespace cppaint {

enum class DialogResult : int {
  kNone = 0,
  kOk = 1,
  kCancel = 2,
};

// Custom modal dialog window built with cppaint widgets. Uses
// NonRegisteringTag so closing a dialog never terminates the application.
class Dialog : public Window {
 public:
  Dialog();
  explicit Dialog(IPlatformFactory& factory);
  ~Dialog() override = default;

  int ShowModal(Window& owner);
  void EndDialog(int result);
  void EndDialog(DialogResult result) { EndDialog(static_cast<int>(result)); }

  int Result() const { return result_; }
  bool IsModalOpen() const { return modal_running_; }

  bool OnCloseRequested() override;

 private:
  bool modal_running_ = false;
  int result_ = static_cast<int>(DialogResult::kNone);
};

}  // namespace cppaint
