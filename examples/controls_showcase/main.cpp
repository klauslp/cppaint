// cppaint v0.2 / v0.9 Example — Controls Showcase
//
// Demonstrates:
// - Splitter with draggable divider handle and resize cursor
// - ScrollView with mouse-wheel & scrollbar thumb scrolling
// - Checkbox, RadioButton group, Slider, ProgressBar, Button, hover Tooltips,
//   and Tab / Shift+Tab keyboard focus navigation

#include <cmath>
#include <deque>
#include <string>

#include "cppaint/core/application.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/layout/scroll_view.hpp"
#include "cppaint/layout/splitter.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/checkbox.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/progress_bar.hpp"
#include "cppaint/widgets/radio_button.hpp"
#include "cppaint/widgets/slider.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

class ShowcaseWindow : public cppaint::Window {
 public:
  ShowcaseWindow() {
    SetTitle("cppaint — Controls Showcase");
    SetSize({680.0f, 420.0f});
    SetTheme(cppaint::Theme::Dark());

    // Left pane: scrollable checklist using pointer-stable std::deque.
    left_list_.SetPadding({12.0f, 12.0f, 12.0f, 12.0f});
    left_list_.SetSpacing(8.0f);
    left_header_.SetText("Scrollable Checklist (Mouse Wheel)");
    left_list_.Add(left_header_);

    for (int i = 1; i <= 16; ++i) {
      auto& item = checklist_.emplace_back("Task #" + std::to_string(i),
                                           (i % 3 == 0));
      item.on_changed = [this](bool) { UpdateSummary(); };
      left_list_.Add(item);
    }
    scroll_view_.SetContent(left_list_);

    // Right pane: interactive controls + Tab focus navigation.
    right_pane_.SetPadding({16.0f, 16.0f, 16.0f, 16.0f});
    right_pane_.SetSpacing(10.0f);

    right_header_.SetText("Controls & Focus (Try Tab / Arrows / Space)");
    slider_label_.SetText("Value: 50%");

    slider_.SetRange(0.0f, 100.0f);
    slider_.SetStep(5.0f);
    slider_.SetValue(50.0f);
    slider_.SetTooltip("Drag or use Left/Right arrows to adjust value");
    slider_.on_changed = [this](float val) {
      slider_label_.SetText(
          "Value: " + std::to_string(static_cast<int>(std::lround(val))) + "%");
      progress_.SetValue(val / 100.0f);
    };

    progress_.SetShowPercentage(true);
    progress_.SetValue(0.50f);

    enable_slider_cb_.SetText("Enable Slider");
    enable_slider_cb_.SetChecked(true);
    enable_slider_cb_.on_changed = [this](bool enabled) {
      slider_.SetEnabled(enabled);
    };

    // RadioButton group for live theme selection (includes Dark Title Bar!).
    theme_dark_rb_.SetText("Dark Theme");
    theme_dark_rb_.SetGroupId(1);
    theme_dark_rb_.SetSelected(true);
    theme_dark_rb_.on_selected = [this]() { SetTheme(cppaint::Theme::Dark()); };

    theme_light_rb_.SetText("Light Theme");
    theme_light_rb_.SetGroupId(1);
    theme_light_rb_.on_selected = [this]() {
      SetTheme(cppaint::Theme::Light());
    };

    theme_row_.SetSpacing(16.0f);
    theme_row_.Add(theme_dark_rb_);
    theme_row_.Add(theme_light_rb_);

    reset_btn_.SetText("Reset Slider to 50%");
    reset_btn_.SetTooltip("Resets both the Slider and ProgressBar to 50%");
    reset_btn_.on_click = [this]() {
      slider_.SetValue(50.0f);
      slider_label_.SetText("Value: 50%");
      progress_.SetValue(0.50f);
    };

    right_pane_.Add(right_header_);
    right_pane_.Add(enable_slider_cb_);
    right_pane_.Add(slider_label_);
    right_pane_.Add(slider_);
    right_pane_.Add(progress_);
    right_pane_.Add(theme_row_);
    right_pane_.Add(summary_label_, {.flex = 1.0f});
    right_pane_.Add(reset_btn_);

    splitter_.SetRatio(0.42f);
    splitter_.SetMinPaneSize(160.0f);
    splitter_.SetPanes(scroll_view_, right_pane_);

    UpdateSummary();
    SetRoot(&splitter_);
  }

 private:
  void UpdateSummary() {
    int done = 0;
    for (const auto& cb : checklist_) {
      if (cb.IsChecked()) {
        ++done;
      }
    }
    summary_label_.SetText("Completed tasks: " + std::to_string(done) + " / " +
                           std::to_string(checklist_.size()));
  }

  cppaint::Splitter splitter_{cppaint::SplitOrientation::kHorizontal};
  cppaint::ScrollView scroll_view_;
  cppaint::VBox left_list_;
  cppaint::Label left_header_;
  std::deque<cppaint::Checkbox> checklist_;

  cppaint::VBox right_pane_;
  cppaint::Label right_header_;
  cppaint::Checkbox enable_slider_cb_;
  cppaint::Label slider_label_;
  cppaint::Slider slider_;
  cppaint::ProgressBar progress_;
  cppaint::HBox theme_row_;
  cppaint::RadioButton theme_dark_rb_;
  cppaint::RadioButton theme_light_rb_;
  cppaint::Label summary_label_;
  cppaint::Button reset_btn_;
};

}  // namespace

int main() {
  cppaint::Application app;
  ShowcaseWindow window;
  window.Show();
  return app.Run();
}
