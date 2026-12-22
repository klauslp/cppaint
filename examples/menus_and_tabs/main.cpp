// cppaint v0.8 Example — MenuBar, TabControl & Interactive DataGrid Scrollbar
//
// Demonstrates:
// - Classic top MenuBar (File / View / Theme / Help) with separators,
//   checkable items, disabled items, shortcuts, and hover-switching
// - Multi-page TabControl with keyboard Left/Right navigation
// - 200-row DataGrid with interactive draggable scrollbar, PageUp/PageDown,
//   and single-line ellipsis cell trimming
// - Platform-independent Application::ExecutableDir() with zero <windows.h>

#include <string>

#include "cppaint/core/application.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/checkbox.hpp"
#include "cppaint/widgets/data_grid.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/menu_bar.hpp"
#include "cppaint/widgets/tab_control.hpp"
#include "cppaint/widgets/text_box.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

class LargeDemoModel : public cppaint::IDataGridModel {
 public:
  size_t RowCount() const override { return 200; }
  size_t ColumnCount() const override { return 3; }

  cppaint::ColumnDef Column(size_t col) const override {
    switch (col) {
      case 0:
        return {.header = "ID", .width = 70.0f};
      case 1:
        return {.header = "Description (shrink to test ellipsis)",
                .width = 240.0f};
      case 2:
        return {.header = "Status", .width = 110.0f};
      default:
        return {};
    }
  }

  std::string CellText(size_t row, size_t col) const override {
    switch (col) {
      case 0:
        return "#" + std::to_string(row + 1);
      case 1:
        return "Sensor reading sample " + std::to_string(row + 1) +
               " — long single-line description";
      case 2:
        return (row % 5 == 0) ? "Warning" : "OK";
      default:
        return {};
    }
  }
};

class ShellDemoWindow : public cppaint::Window {
 public:
  ShellDemoWindow() {
    SetTitle("cppaint — v0.8 MenuBar, TabControl & Scrollbar");
    SetSize({640.0f, 440.0f});
    SetTheme(cppaint::Theme::Dark());

    // Build classic top MenuBar.
    menu_bar_.AddMenu(
        "File",
        {
            {.label = "New Workspace",
             .shortcut = "Ctrl+N",
             .on_click = [this]() { status_.SetText("Action: New Workspace"); }},
            {.label = "Export CSV (Disabled)", .enabled = false},
            cppaint::MenuItem::Separator(),
            {.label = "Exit",
             .shortcut = "Alt+F4",
             .on_click = [this]() { Close(); }},
        });

    menu_bar_.AddMenu(
        "View",
        {
            {.label = "Overview Tab",
             .on_click = [this]() { tabs_.SetSelectedIndex(0); }},
            {.label = "Data Table Tab",
             .on_click = [this]() { tabs_.SetSelectedIndex(1); }},
            {.label = "Settings Tab",
             .on_click = [this]() { tabs_.SetSelectedIndex(2); }},
            cppaint::MenuItem::Separator(),
            {.label = "Show Status Bar",
             .on_click =
                 [this]() {
                   show_status_ = !show_status_;
                   status_.SetVisible(show_status_);
                 },
             .checkable = true,
             .checked = true},
        });

    menu_bar_.AddMenu(
        "Theme",
        {
            {.label = "Dark Theme",
             .on_click = [this]() { SetTheme(cppaint::Theme::Dark()); }},
            {.label = "Light Theme",
             .on_click = [this]() { SetTheme(cppaint::Theme::Light()); }},
        });

    menu_bar_.AddMenu(
        "Help",
        {
            {.label = "About cppaint v0.8",
             .on_click = [this]() {
               status_.SetText("cppaint v0.8.0 — Zero-dependency C++20 GUI");
             }},
        });

    // Tab 1: Overview
    overview_tab_.SetPadding({16.0f, 16.0f, 16.0f, 16.0f});
    overview_tab_.SetSpacing(10.0f);
    overview_title_.SetText("Desktop Shell Showcase (v0.8)");
    overview_title_.SetStyleOverride({.font_size = 18.0f});
    overview_desc_.SetText(
        "Try opening File/View/Theme menus and hovering across top-level "
        "items, or switch to the Data Table tab to drag the scrollbar!");
    narrow_box_.SetPlaceholder(
        "Very long placeholder text that trims cleanly with ellipsis...");
    exe_dir_label_.SetText(
        "ExecutableDir(): " +
        cppaint::Application::ExecutableDir().string());

    overview_tab_.Add(overview_title_);
    overview_tab_.Add(overview_desc_);
    overview_tab_.Add(narrow_box_, {.align = cppaint::Alignment::kStart,
                                    .max_width = 240.0f});
    overview_tab_.Add(exe_dir_label_, {.flex = 1.0f});

    // Tab 2: 200-row DataGrid (interactive scrollbar + PageUp/PageDown)
    grid_.SetModel(&model_);
    grid_.on_selection_changed = [this](std::optional<size_t> row) {
      if (row.has_value()) {
        status_.SetText("Selected row #" + std::to_string(*row + 1));
      }
    };

    // Tab 3: Settings
    settings_tab_.SetPadding({16.0f, 16.0f, 16.0f, 16.0f});
    settings_tab_.SetSpacing(10.0f);
    settings_header_.SetText("Application Settings");
    stretch_cb_.SetText("Stretch last DataGrid column");
    stretch_cb_.SetChecked(true);
    stretch_cb_.on_changed = [this](bool stretch) {
      grid_.SetStretchLastColumn(stretch);
    };
    settings_tab_.Add(settings_header_);
    settings_tab_.Add(stretch_cb_);

    tabs_.AddTab("Overview", overview_tab_);
    tabs_.AddTab("Data Table (200 rows)", grid_);
    tabs_.AddTab("Settings", settings_tab_);
    tabs_.on_tab_changed = [this](size_t idx) {
      status_.SetText("Switched to tab #" + std::to_string(idx + 1));
    };

    status_.SetText("Ready.");

    root_.Add(menu_bar_);
    root_.Add(tabs_, {.flex = 1.0f});
    status_bar_.SetPadding({10.0f, 4.0f, 10.0f, 6.0f});
    status_bar_.Add(status_);
    root_.Add(status_bar_);

    SetRoot(&root_);
  }

 private:
  bool show_status_ = true;
  LargeDemoModel model_;

  cppaint::VBox root_;
  cppaint::MenuBar menu_bar_;
  cppaint::TabControl tabs_;

  cppaint::VBox overview_tab_;
  cppaint::Label overview_title_;
  cppaint::Label overview_desc_;
  cppaint::TextBox narrow_box_;
  cppaint::Label exe_dir_label_;

  cppaint::DataGrid grid_;

  cppaint::VBox settings_tab_;
  cppaint::Label settings_header_;
  cppaint::Checkbox stretch_cb_;

  cppaint::VBox status_bar_;
  cppaint::Label status_;
};

}  // namespace

int main() {
  cppaint::Application app;
  ShellDemoWindow window;
  window.Show();
  return app.Run();
}
