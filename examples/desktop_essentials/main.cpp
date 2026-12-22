// cppaint v0.9 Example — Desktop Essentials
//
// Demonstrates:
// - Automatic Windows 11 Dark Title Bar (tracks Dark / Light Theme)
// - Native system dialogs (MessageBox, OpenFileDialog, SaveFileDialog)
// - UI-thread Window::SetInterval timer driving an animated ProgressBar
// - Global keyboard shortcuts (Ctrl+R, Ctrl+O)
// - RadioButton mutual exclusion, hover Tooltips, and Issue #6 MenuBar fix

#include <array>
#include <string>

#include "cppaint/core/application.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/menu_bar.hpp"
#include "cppaint/widgets/progress_bar.hpp"
#include "cppaint/widgets/radio_button.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

class EssentialsWindow : public cppaint::Window {
 public:
  EssentialsWindow() {
    SetTitle("cppaint — v0.9 Desktop Essentials");
    SetSize({560.0f, 340.0f});
    SetTheme(cppaint::Theme::Dark());

    // MenuBar with live checkmark updates (exercises Issue #6 fix!).
    menu_bar_.AddMenu(
        "File",
        {
            {.label = "Open File...",
             .shortcut = "Ctrl+O",
             .on_click = [this]() { DoOpenFile(); }},
            {.label = "Save As...",
             .on_click = [this]() { DoSaveFile(); }},
            cppaint::MenuItem::Separator(),
            {.label = "Exit", .on_click = [this]() { Close(); }},
        });
    RebuildThemeMenu();

    // Global keyboard shortcuts.
    AddShortcut({.key_code = 'O', .ctrl = true}, [this]() { DoOpenFile(); });
    AddShortcut({.key_code = 'R', .ctrl = true}, [this]() { ResetProgress(); });

    // Dialog buttons with hover Tooltips.
    msg_btn_.SetText("MessageBox");
    msg_btn_.SetTooltip("Opens a native Windows Yes/No confirmation dialog");
    msg_btn_.on_click = [this]() {
      const auto res = ShowMessageBox(
          "cppaint Dialog", "Do you like the Dark Title Bar and native dialogs?",
          cppaint::MessageBoxButtons::kYesNo,
          cppaint::MessageBoxIcon::kQuestion);
      status_.SetText(res == cppaint::MessageBoxResult::kYes
                          ? "MessageBox result: Yes!"
                          : "MessageBox result: No.");
    };

    open_btn_.SetText("Open File (Ctrl+O)");
    open_btn_.SetTooltip("Opens the native Windows IFileOpenDialog");
    open_btn_.on_click = [this]() { DoOpenFile(); };

    folder_btn_.SetText("Select Folder");
    folder_btn_.SetTooltip("Opens the native folder picker dialog");
    folder_btn_.on_click = [this]() {
      if (auto dir = SelectFolderDialog("Choose a Folder")) {
        status_.SetText("Folder: " + dir->string());
      } else {
        status_.SetText("Folder selection cancelled.");
      }
    };

    dialog_row_.SetSpacing(8.0f);
    dialog_row_.Add(msg_btn_, {.flex = 1.0f});
    dialog_row_.Add(open_btn_, {.flex = 1.0f});
    dialog_row_.Add(folder_btn_, {.flex = 1.0f});

    // RadioButton group switching ProgressBar mode.
    radio_det_.SetText("Determinate (0-100%)");
    radio_det_.SetGroupId(1);
    radio_det_.SetSelected(true);
    radio_det_.on_selected = [this]() {
      progress_.SetIndeterminate(false);
      progress_.SetShowPercentage(true);
      status_.SetText("Progress mode: Determinate");
    };

    radio_indet_.SetText("Indeterminate (Busy Pulse)");
    radio_indet_.SetGroupId(1);
    radio_indet_.on_selected = [this]() {
      progress_.SetIndeterminate(true);
      status_.SetText("Progress mode: Indeterminate");
    };

    radio_row_.SetSpacing(16.0f);
    radio_row_.Add(radio_det_);
    radio_row_.Add(radio_indet_);

    progress_.SetShowPercentage(true);
    progress_.SetValue(0.35f);

    // 40ms UI-thread timer animating the ProgressBar (0 threads needed!).
    SetInterval(40, [this]() {
      if (progress_.IsIndeterminate()) {
        phase_ += 0.02f;
        if (phase_ >= 1.0f) phase_ -= 1.0f;
        progress_.SetIndeterminatePhase(phase_);
      } else {
        float next = progress_.Value() + 0.005f;
        if (next > 1.0f) next = 0.0f;
        progress_.SetValue(next);
      }
    });

    status_.SetText("Hover buttons for tooltips, or press Ctrl+O / Ctrl+R.");

    content_.SetPadding({16.0f, 16.0f, 16.0f, 16.0f});
    content_.SetSpacing(14.0f);
    content_.Add(dialog_row_);
    content_.Add(radio_row_);
    content_.Add(progress_);
    content_.Add(status_, {.flex = 1.0f});

    root_.Add(menu_bar_);
    root_.Add(content_, {.flex = 1.0f});
    SetRoot(&root_);
  }

 private:
  void RebuildThemeMenu() {
    std::vector<cppaint::MenuItem> items{
        {.label = "Dark Theme",
         .on_click =
             [this]() {
               is_dark_ = true;
               SetTheme(cppaint::Theme::Dark());
               RebuildThemeMenu();
               status_.SetText("Theme: Dark (with Dark Title Bar)");
             },
         .checkable = true,
         .checked = is_dark_},
        {.label = "Light Theme",
         .on_click =
             [this]() {
               is_dark_ = false;
               SetTheme(cppaint::Theme::Light());
               RebuildThemeMenu();
               status_.SetText("Theme: Light");
             },
         .checkable = true,
         .checked = !is_dark_},
    };
    if (menu_bar_.MenuCount() < 2) {
      menu_bar_.AddMenu("Theme", std::move(items));
    } else {
      menu_bar_.SetMenuItems(1, std::move(items));
    }
  }

  void DoOpenFile() {
    const std::array<cppaint::FileFilter, 2> filters{{
        {"Theme files", "*.theme"},
        {"All files", "*.*"},
    }};
    if (auto path = OpenFileDialog("Open File", filters)) {
      status_.SetText("Opened: " + path->string());
    } else {
      status_.SetText("Open File cancelled.");
    }
  }

  void DoSaveFile() {
    const std::array<cppaint::FileFilter, 1> filters{{{"CSV files", "*.csv"}}};
    if (auto path = SaveFileDialog("Save Export", "export.csv", filters)) {
      status_.SetText("Saved: " + path->string());
    } else {
      status_.SetText("Save cancelled.");
    }
  }

  void ResetProgress() {
    progress_.SetValue(0.0f);
    status_.SetText("Progress reset via Ctrl+R shortcut.");
  }

  bool is_dark_ = true;
  float phase_ = 0.0f;

  cppaint::VBox root_;
  cppaint::MenuBar menu_bar_;
  cppaint::VBox content_;
  cppaint::HBox dialog_row_;
  cppaint::Button msg_btn_;
  cppaint::Button open_btn_;
  cppaint::Button folder_btn_;
  cppaint::HBox radio_row_;
  cppaint::RadioButton radio_det_;
  cppaint::RadioButton radio_indet_;
  cppaint::ProgressBar progress_;
  cppaint::Label status_;
};

}  // namespace

int main() {
  cppaint::Application app;
  EssentialsWindow window;
  window.Show();
  return app.Run();
}
