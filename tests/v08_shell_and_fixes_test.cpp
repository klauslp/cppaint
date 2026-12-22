#include <filesystem>
#include <string>

#include "cppaint/core/application.hpp"
#include "cppaint/core/events.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/data_grid.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/menu_bar.hpp"
#include "cppaint/widgets/tab_control.hpp"
#include "cppaint/widgets/text_box.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

namespace {

class ManyRowsModel : public cppaint::IDataGridModel {
 public:
  size_t RowCount() const override { return 100; }
  size_t ColumnCount() const override { return 2; }
  cppaint::ColumnDef Column(size_t col) const override {
    return {.header = col == 0 ? "Col A" : "Col B", .width = 100.0f};
  }
  std::string CellText(size_t row, size_t col) const override {
    return "R" + std::to_string(row) + "C" + std::to_string(col);
  }
};

}  // namespace

CPPAINT_TEST(DataGridScrollbarDragTrackClickAndKeyboardNavigation) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({300.0f, 170.0f});  // Header 30 + body ~139

  ManyRowsModel model;
  cppaint::DataGrid grid;
  grid.SetModel(&model);
  window.SetRoot(&grid);
  window.OnPaint();

  CPPAINT_EXPECT_TRUE(grid.MaxScrollY() > 1000.0f);

  // Select row 1 first.
  grid.SelectRow(1);
  CPPAINT_EXPECT_TRUE(grid.SelectedRow().has_value() && *grid.SelectedRow() == 1u);

  // Click on scrollbar track below thumb (x = 294, y = 140) -> page scroll,
  // and must NOT clear SelectedRow().
  window.OnMouseDown(
      {.position = {294.0f, 140.0f}, .button = cppaint::MouseButton::kLeft});
  window.OnMouseUp(
      {.position = {294.0f, 140.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_TRUE(grid.ScrollY() > 0.0f);
  CPPAINT_EXPECT_TRUE(grid.SelectedRow().has_value() && *grid.SelectedRow() == 1u);

  // Drag thumb from top down to bottom.
  grid.SetScrollY(0.0f);
  window.OnMouseDown(
      {.position = {294.0f, 36.0f}, .button = cppaint::MouseButton::kLeft});
  window.OnMouseMove({.position = {294.0f, 160.0f}});
  window.OnMouseUp(
      {.position = {294.0f, 160.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_NEAR(grid.ScrollY(), grid.MaxScrollY(), 1.0f);

  // Keyboard Home / End / PageDown / PageUp.
  window.SetFocus(&grid);
  window.OnKeyDown({.key_code = cppaint::key_code::kHome});
  CPPAINT_EXPECT_TRUE(grid.SelectedRow().has_value() && *grid.SelectedRow() == 0u);

  window.OnKeyDown({.key_code = cppaint::key_code::kPageDown});
  CPPAINT_EXPECT_TRUE(grid.SelectedRow().has_value() && *grid.SelectedRow() >= 4u);

  window.OnKeyDown({.key_code = cppaint::key_code::kEnd});
  CPPAINT_EXPECT_TRUE(grid.SelectedRow().has_value() && *grid.SelectedRow() == 99u);

  window.OnKeyDown({.key_code = cppaint::key_code::kPageUp});
  CPPAINT_EXPECT_TRUE(grid.SelectedRow().has_value() && *grid.SelectedRow() < 99u);
}

CPPAINT_TEST(SingleLineWidgetsUseEllipsisOrClipOverflow) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({200.0f, 80.0f});

  cppaint::TextBox tb;
  tb.SetPlaceholder("Very long placeholder text...");
  window.SetRoot(&tb);
  window.OnPaint();
  CPPAINT_EXPECT_EQ(factory.last_created->render_context.last_text_overflow,
                    cppaint::TextOverflow::kEllipsis);
}

CPPAINT_TEST(MenuBarOpensHoverSwitchesAndClosesOnEscape) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({400.0f, 200.0f});

  cppaint::VBox root;
  cppaint::MenuBar menu_bar;
  menu_bar.AddMenu("File", {{.label = "New"}, cppaint::MenuItem::Separator(),
                            {.label = "Exit"}});
  menu_bar.AddMenu("Edit", {{.label = "Copy", .shortcut = "Ctrl+C"}});
  root.Add(menu_bar);
  window.SetRoot(&root);
  window.OnPaint();

  // Click "File" (first item near x=16, y=14).
  window.OnMouseDown(
      {.position = {16.0f, 14.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_TRUE(menu_bar.OpenMenuIndex().has_value() &&
                      *menu_bar.OpenMenuIndex() == 0u);

  // Hover over "Edit" (second item near x=76, y=14) switches open menu to 1.
  window.OnMouseMove({.position = {76.0f, 14.0f}});
  CPPAINT_EXPECT_TRUE(menu_bar.OpenMenuIndex().has_value() &&
                      *menu_bar.OpenMenuIndex() == 1u);

  // Escape closes menu.
  menu_bar.OnKeyDown({.key_code = cppaint::key_code::kEscape});
  CPPAINT_EXPECT_TRUE(!menu_bar.OpenMenuIndex().has_value());
}

CPPAINT_TEST(TabControlSwitchesTabsHidesInactiveAndNavigatesKeys) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({320.0f, 200.0f});

  cppaint::TabControl tabs;
  cppaint::Label page0("Page 0");
  cppaint::Label page1("Page 1");
  tabs.AddTab("First", page0);
  tabs.AddTab("Second", page1);

  size_t last_tab = 99;
  tabs.on_tab_changed = [&](size_t idx) { last_tab = idx; };

  window.SetRoot(&tabs);
  window.OnPaint();

  CPPAINT_EXPECT_TRUE(page0.IsVisible());
  CPPAINT_EXPECT_TRUE(!page1.IsVisible());

  // Right arrow switches to tab 1.
  window.SetFocus(&tabs);
  window.OnKeyDown({.key_code = cppaint::key_code::kRight});
  CPPAINT_EXPECT_EQ(last_tab, 1u);
  CPPAINT_EXPECT_TRUE(!page0.IsVisible());
  CPPAINT_EXPECT_TRUE(page1.IsVisible());

  // Left arrow wraps back to tab 0.
  window.OnKeyDown({.key_code = cppaint::key_code::kLeft});
  CPPAINT_EXPECT_EQ(last_tab, 0u);
  CPPAINT_EXPECT_TRUE(page0.IsVisible());
}

CPPAINT_TEST(ApplicationExecutableDirReturnsExistingDirectory) {
  const std::filesystem::path dir = cppaint::Application::ExecutableDir();
  CPPAINT_EXPECT_TRUE(!dir.empty());
  CPPAINT_EXPECT_TRUE(std::filesystem::exists(dir));
  CPPAINT_EXPECT_TRUE(std::filesystem::is_directory(dir));
}
