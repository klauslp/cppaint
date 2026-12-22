// cppaint v0.3 Target API Example — MVVM Counter
//
// Demonstrates:
// - A pure C++ ViewModel with zero dependency on Widget, Window, or Win32
// - Observable<T> properties and Command (with automatic can_execute disabling)
// - Declarative one-way bindings via BindingScope (RAII cleanup on destroy)
// - Dependency Injection of the ViewModel into the View

#include <string>

#include "cppaint/core/application.hpp"
#include "cppaint/core/binding.hpp"
#include "cppaint/core/observable.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

// Pure C++ ViewModel — 100% unit-testable without creating any GUI or Window.
class CounterViewModel {
 public:
  CounterViewModel() {
    increment_command.SetAction([this]() { SetCount(count_ + 1); });
    decrement_command.SetAction([this]() {
      if (count_ > 0) {
        SetCount(count_ - 1);
      }
    });
    reset_command.SetAction([this]() { SetCount(0); });

    SyncState();
  }

  cppaint::Observable<std::string> count_text;
  cppaint::Observable<std::string> status_text;
  cppaint::Command increment_command;
  cppaint::Command decrement_command;
  cppaint::Command reset_command;

 private:
  void SetCount(int value) {
    count_ = value;
    SyncState();
  }

  void SyncState() {
    count_text.Set("Count: " + std::to_string(count_));
    status_text.Set(count_ == 0 ? "At minimum (0)." : "Active.");
    decrement_command.can_execute.Set(count_ > 0);
    reset_command.can_execute.Set(count_ > 0);
  }

  int count_ = 0;
};

// Thin View — owns only widgets and bindings; contains no business logic.
class CounterWindow : public cppaint::Window {
 public:
  explicit CounterWindow(CounterViewModel& view_model) {
    SetTitle("cppaint — MVVM Counter");
    SetSize({420.0f, 220.0f});
    SetTheme(cppaint::Theme::Dark());

    decrement_button_.SetText("-1");
    increment_button_.SetText("+1");
    reset_button_.SetText("Reset");

    // Declarative bindings — automatically disconnected when CounterWindow
    // is destroyed (RAII via BindingScope).
    bindings_.BindText(count_label_, view_model.count_text);
    bindings_.BindText(status_label_, view_model.status_text);
    bindings_.BindCommand(decrement_button_, view_model.decrement_command);
    bindings_.BindCommand(increment_button_, view_model.increment_command);
    bindings_.BindCommand(reset_button_, view_model.reset_command);

    button_row_.SetSpacing(8.0f);
    button_row_.Add(decrement_button_, {.flex = 1.0f});
    button_row_.Add(increment_button_, {.flex = 1.0f});
    button_row_.Add(reset_button_, {.flex = 1.0f});

    root_layout_.SetPadding({16.0f, 16.0f, 16.0f, 16.0f});
    root_layout_.SetSpacing(12.0f);
    root_layout_.Add(count_label_, {.flex = 1.0f,
                                    .align = cppaint::Alignment::kCenter});
    root_layout_.Add(button_row_, {.align = cppaint::Alignment::kStretch});
    root_layout_.Add(status_label_, {.align = cppaint::Alignment::kStart});

    SetRoot(&root_layout_);
  }

 private:
  // Widgets and bindings are plain member variables (no heap allocations).
  cppaint::VBox root_layout_;
  cppaint::HBox button_row_;
  cppaint::Label count_label_;
  cppaint::Label status_label_;
  cppaint::Button decrement_button_;
  cppaint::Button increment_button_;
  cppaint::Button reset_button_;
  cppaint::BindingScope bindings_;
};

}  // namespace

int main() {
  cppaint::Application app;
  CounterViewModel view_model;
  CounterWindow window(view_model);
  window.Show();
  return app.Run();
}
