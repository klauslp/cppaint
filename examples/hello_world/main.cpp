// cppaint v0.1 Target API Example — Hello World
//
// Demonstrates:
// - Non-owning, member-variable widgets (U++ model, zero heap allocations)
// - Parent-relative VBox / HBox flex layout with C++20 designated initializers
// - C#-style std::function callbacks (on_click)
// - Live Dark / Light theme switching

#include <string>

#include "cppaint/core/application.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

class MainWindow : public cppaint::Window {
 public:
  MainWindow() {
    SetTitle("cppaint — Hello World");
    SetSize({420.0f, 220.0f});
    SetTheme(cppaint::Theme::Dark());

    title_label_.SetText("Welcome to cppaint!");
    counter_label_.SetText("Clicks: 0");

    increment_button_.SetText("Click Me");
    increment_button_.on_click = [this]() {
      ++click_count_;
      counter_label_.SetText("Clicks: " + std::to_string(click_count_));
    };

    theme_button_.SetText("Toggle Theme");
    theme_button_.on_click = [this]() {
      is_dark_ = !is_dark_;
      SetTheme(is_dark_ ? cppaint::Theme::Dark() : cppaint::Theme::Light());
    };

    // Compose layout using non-owning references to member widgets.
    button_row_.SetSpacing(8.0f);
    button_row_.Add(increment_button_, {.flex = 1.0f});
    button_row_.Add(theme_button_, {.flex = 1.0f});

    root_layout_.SetPadding({16.0f, 16.0f, 16.0f, 16.0f});
    root_layout_.SetSpacing(12.0f);
    root_layout_.Add(title_label_, {.align = cppaint::Alignment::kStart});
    root_layout_.Add(counter_label_, {.flex = 1.0f,
                                      .align = cppaint::Alignment::kCenter});
    root_layout_.Add(button_row_, {.align = cppaint::Alignment::kStretch});

    SetRoot(&root_layout_);
  }

 private:
  int click_count_ = 0;
  bool is_dark_ = true;

  // Widgets are plain member variables — no new/delete or smart pointers.
  // Safe regardless of member declaration order thanks to RAII teardown.
  cppaint::VBox root_layout_;
  cppaint::HBox button_row_;
  cppaint::Label title_label_;
  cppaint::Label counter_label_;
  cppaint::Button increment_button_;
  cppaint::Button theme_button_;
};

}  // namespace

int main() {
  cppaint::Application app;
  MainWindow window;
  window.Show();
  return app.Run();
}
