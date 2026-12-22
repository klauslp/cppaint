// cppaint v0.4 Example — TextBox, Unclipped ComboBox & ContextMenu
//
// Demonstrates:
// - TextBox with caret, selection, placeholder, and Ctrl+C/X/V/A clipboard
// - ComboBox placed at the very bottom of the window so its WS_POPUP dropdown
//   renders completely unclipped outside the parent window's bounds
// - ContextMenu opened via button or right-click

#include <string>
#include <string_view>

#include "cppaint/core/application.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/combo_box.hpp"
#include "cppaint/widgets/context_menu.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/text_box.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

class TextPopupsWindow : public cppaint::Window {
 public:
  TextPopupsWindow() {
    SetTitle("cppaint — v0.4 Text & Unclipped Popups");
    SetSize({460.0f, 240.0f});
    SetTheme(cppaint::Theme::Dark());

    name_label_.SetText("Name (try typing, Shift+Arrows, Ctrl+C / Ctrl+V):");
    name_box_.SetPlaceholder("Enter your name...");
    name_box_.on_text_changed = [this](std::string_view text) {
      status_label_.SetText("Typing: " + std::string(text));
    };
    name_box_.on_submit = [this](std::string_view text) {
      status_label_.SetText("Submitted: " + std::string(text));
    };

    menu_.AddItem("Clear Name", [this]() {
      name_box_.SetText("");
      status_label_.SetText("Cleared via ContextMenu.");
    });
    menu_.AddItem("Select All", [this]() {
      SetFocus(&name_box_);
      name_box_.SelectAll();
      status_label_.SetText("Selected all text.");
    });
    menu_.AddItem("Toggle Dark / Light", [this]() {
      is_dark_ = !is_dark_;
      SetTheme(is_dark_ ? cppaint::Theme::Dark() : cppaint::Theme::Light());
    });

    menu_button_.SetText("Open Context Menu");
    menu_button_.on_click = [this]() {
      const cppaint::Point anchor =
          menu_button_.LocalToWindow({0.0f, menu_button_.Bounds().height});
      menu_.ShowAt(*this, anchor);
    };

    // ComboBox sits at the bottom of the window to demonstrate unclipped WS_POPUP.
    combo_label_.SetText("Bottom ComboBox (unclipped outside window):");
    combo_.SetItems({"Windows (Win32 + Direct2D)", "Linux (Future SDL3)",
                     "macOS (Future Metal)", "Headless Mock (Unit Tests)",
                     "Custom Embedded Backend"});
    combo_.SetSelectedIndex(0);
    combo_.on_selection_changed = [this](size_t) {
      status_label_.SetText("Selected: " + std::string(combo_.SelectedText()));
    };

    status_label_.SetText("Ready.");

    top_row_.SetSpacing(8.0f);
    top_row_.Add(name_box_, {.flex = 1.0f});
    top_row_.Add(menu_button_);

    root_.SetPadding({16.0f, 16.0f, 16.0f, 16.0f});
    root_.SetSpacing(10.0f);
    root_.Add(name_label_);
    root_.Add(top_row_);
    root_.Add(status_label_, {.flex = 1.0f});
    root_.Add(combo_label_);
    root_.Add(combo_);

    SetRoot(&root_);
  }

  void OnMouseDown(const cppaint::MouseEvent& event) override {
    if (event.button == cppaint::MouseButton::kRight) {
      menu_.ShowAt(*this, event.position);
      return;
    }
    cppaint::Window::OnMouseDown(event);
  }

 private:
  bool is_dark_ = true;

  cppaint::VBox root_;
  cppaint::HBox top_row_;
  cppaint::Label name_label_;
  cppaint::TextBox name_box_;
  cppaint::Button menu_button_;
  cppaint::Label status_label_;
  cppaint::Label combo_label_;
  cppaint::ComboBox combo_;
  cppaint::ContextMenu menu_;
};

}  // namespace

int main() {
  cppaint::Application app;
  TextPopupsWindow window;
  window.Show();
  return app.Run();
}
