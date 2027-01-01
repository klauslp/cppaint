#include <string>
#include <utility>
#include <vector>

#include "cppaint/core/events.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/data_grid.hpp"
#include "cppaint/widgets/text_area.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

namespace {

class WideSortableModel : public cppaint::IDataGridModel {
 public:
  size_t RowCount() const override { return 4; }
  size_t ColumnCount() const override { return 6; }

  cppaint::ColumnDef Column(size_t col) const override {
    // Column 5 is intentionally non-sortable.
    return {
        .header = "Col" + std::to_string(col),
        .width = 120.0f,
        .min_width = 60.0f,
        .sortable = (col != 5),
    };
  }

  std::string CellText(size_t row, size_t col) const override {
    return "R" + std::to_string(row) + "C" + std::to_string(col);
  }
};

class CountingHighlighter : public cppaint::ISyntaxHighlighter {
 public:
  mutable int calls = 0;
  mutable std::vector<size_t> highlighted_lines;

  void HighlightLine(size_t line_index, std::string_view line_text,
                     const cppaint::Theme& theme,
                     std::vector<cppaint::TextSpan>& out_spans) const override {
    ++calls;
    highlighted_lines.push_back(line_index);
    if (line_text.size() >= 3) {
      out_spans.push_back({0, 3, theme.accent});
    }
  }
};

}  // namespace

CPPAINT_TEST(DataGridSingleAndMultiColumnHeaderSorting) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({800.0f, 200.0f});

  WideSortableModel model;
  cppaint::DataGrid grid;
  grid.SetModel(&model);
  grid.SetStretchLastColumn(false);

  std::vector<std::pair<size_t, bool>> clicks;
  grid.on_header_click = [&](size_t col, bool additive) {
    clicks.emplace_back(col, additive);
  };

  window.SetRoot(&grid);
  window.OnPaint();

  // Select row 1 first and verify header clicks preserve selection.
  grid.SelectRow(1);
  CPPAINT_EXPECT_EQ(*grid.SelectedRow(), 1u);

  // Sortable header shows hand cursor; non-sortable header shows arrow.
  window.OnMouseMove({.position = {40.0f, 12.0f}});
  CPPAINT_EXPECT_EQ(factory.last_created->last_cursor,
                    cppaint::CursorType::kHand);
  window.OnMouseMove({.position = {650.0f, 12.0f}});
  CPPAINT_EXPECT_EQ(factory.last_created->last_cursor,
                    cppaint::CursorType::kArrow);

  // Plain left-click on Col 0 header -> additive == false.
  window.OnMouseDown(
      {.position = {40.0f, 12.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_EQ(clicks.size(), 1u);
  CPPAINT_EXPECT_EQ(clicks[0].first, 0u);
  CPPAINT_EXPECT_TRUE(!clicks[0].second);
  CPPAINT_EXPECT_EQ(*grid.SelectedRow(), 1u);

  // Ctrl+Click on Col 2 header -> additive == true.
  window.OnMouseDown({.position = {280.0f, 12.0f},
                      .button = cppaint::MouseButton::kLeft,
                      .ctrl = true});
  CPPAINT_EXPECT_EQ(clicks.size(), 2u);
  CPPAINT_EXPECT_EQ(clicks[1].first, 2u);
  CPPAINT_EXPECT_TRUE(clicks[1].second);

  // Clicking non-sortable Col 5 must NOT trigger on_header_click.
  window.OnMouseDown(
      {.position = {650.0f, 12.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_EQ(clicks.size(), 2u);

  // Clicking resize divider (between Col 0 and Col 1 at x = 121) must NOT sort.
  window.OnMouseDown(
      {.position = {121.0f, 12.0f}, .button = cppaint::MouseButton::kLeft});
  window.OnMouseUp(
      {.position = {121.0f, 12.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_EQ(clicks.size(), 2u);

  // SetSortIndicator and SetSortIndicators store active specs and paint cleanly.
  grid.SetSortIndicator(1, cppaint::SortDirection::kDescending);
  CPPAINT_EXPECT_EQ(grid.SortIndicators().size(), 1u);
  CPPAINT_EXPECT_EQ(grid.SortIndicators()[0].column, 1u);
  CPPAINT_EXPECT_EQ(grid.SortIndicators()[0].direction,
                    cppaint::SortDirection::kDescending);

  grid.SetSortIndicators({{0, cppaint::SortDirection::kAscending},
                          {2, cppaint::SortDirection::kDescending}});
  CPPAINT_EXPECT_EQ(grid.SortIndicators().size(), 2u);
  window.OnPaint();
  CPPAINT_EXPECT_TRUE(factory.last_created->render_context.fill_polygon_calls >= 2);
}

CPPAINT_TEST(DataGridHorizontalScrollingAndShiftedHitTesting) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({300.0f, 200.0f});

  WideSortableModel model;
  cppaint::DataGrid grid;
  grid.SetModel(&model);
  grid.SetStretchLastColumn(false);

  size_t clicked_header = 999;
  grid.on_header_click = [&](size_t col, bool) { clicked_header = col; };

  window.SetRoot(&grid);
  window.OnPaint();

  // 6 * 120 = 720 DIPs inside a 300 DIP viewport -> MaxScrollX > 0.
  CPPAINT_EXPECT_TRUE(grid.MaxScrollX() > 350.0f);

  // Shift+MouseWheel scrolls horizontally.
  window.OnMouseWheel({.position = {100.0f, 100.0f},
                       .shift = true,
                       .wheel_delta = -2.0f});
  CPPAINT_EXPECT_TRUE(grid.ScrollX() > 0.0f);

  // Jump to Col 3 (unscrolled offset 360) and verify HitTestHeader shifts.
  grid.SetScrollX(360.0f);
  CPPAINT_EXPECT_NEAR(grid.ColumnX(3), 1.0f, 0.1f);
  CPPAINT_EXPECT_EQ(*grid.HitTestHeader({20.0f, 12.0f}), 3u);

  window.OnMouseDown(
      {.position = {20.0f, 12.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_EQ(clicked_header, 3u);
}

CPPAINT_TEST(TextAreaMultiLineEditingIndentationAndClipboard) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({400.0f, 240.0f});

  cppaint::VBox root;
  cppaint::TextArea area("alpha\nbeta");
  cppaint::Button next_btn("Next");
  root.Add(area, {.flex = 1.0f});
  root.Add(next_btn);
  window.SetRoot(&root);
  window.OnPaint();

  window.SetFocus(&area);
  CPPAINT_EXPECT_TRUE(area.WantsTabInput());
  CPPAINT_EXPECT_TRUE(area.WantsTextInput());

  // Tab inserts indentation instead of moving focus away.
  area.SetCaretPos({0, 0});
  window.OnKeyDown({.key_code = cppaint::key_code::kTab});
  CPPAINT_EXPECT_EQ(window.FocusedWidget(), &area);
  CPPAINT_EXPECT_EQ(area.Line(0), "    alpha");

  // Shift+Tab unindents the line back.
  window.OnKeyDown({.key_code = cppaint::key_code::kTab, .shift = true});
  CPPAINT_EXPECT_EQ(area.Line(0), "alpha");

  // Ctrl+Tab cycles focus to the next widget.
  window.OnKeyDown({.key_code = cppaint::key_code::kTab, .ctrl = true});
  CPPAINT_EXPECT_EQ(window.FocusedWidget(), &next_btn);

  // Back to TextArea: Enter splits line, Backspace rejoins.
  window.SetFocus(&area);
  area.SetCaretPos({0, 2});
  window.OnKeyDown({.key_code = cppaint::key_code::kEnter});
  CPPAINT_EXPECT_EQ(area.LineCount(), 3u);
  CPPAINT_EXPECT_EQ(area.Line(0), "al");
  CPPAINT_EXPECT_EQ(area.Line(1), "pha");

  window.OnKeyDown({.key_code = cppaint::key_code::kBackspace});
  CPPAINT_EXPECT_EQ(area.LineCount(), 2u);
  CPPAINT_EXPECT_EQ(area.Line(0), "alpha");

  // Delete at end of line joins next line.
  area.SetCaretPos({0, 5});
  window.OnKeyDown({.key_code = cppaint::key_code::kDelete});
  CPPAINT_EXPECT_EQ(area.LineCount(), 1u);
  CPPAINT_EXPECT_EQ(area.Line(0), "alphabeta");

  // Ctrl+A, Ctrl+C, Ctrl+V with multi-line clipboard.
  window.OnKeyDown({.key_code = 'A', .ctrl = true});
  CPPAINT_EXPECT_EQ(area.SelectedText(), "alphabeta");
  window.OnKeyDown({.key_code = 'C', .ctrl = true});
  CPPAINT_EXPECT_EQ(factory.last_created->clipboard_text, "alphabeta");

  factory.last_created->clipboard_text = "x\ny";
  window.OnKeyDown({.key_code = 'V', .ctrl = true});
  CPPAINT_EXPECT_EQ(area.Text(), "x\ny");
}

CPPAINT_TEST(TextAreaReadOnlyVirtualizationAndSyntaxHighlighter) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({400.0f, 160.0f});

  cppaint::TextArea area;
  area.SetShowLineNumbers(true);
  area.SetReadOnly(true);
  CountingHighlighter hl;
  area.SetSyntaxHighlighter(&hl);

  std::string big;
  for (int i = 0; i < 5000; ++i) {
    if (i > 0) big.push_back('\n');
    big += "def fn_" + std::to_string(i) + "(): return " + std::to_string(i);
  }
  area.SetText(big);

  window.SetRoot(&area);
  auto& ctx = factory.last_created->render_context;
  ctx.draw_calls = 0;
  window.OnPaint();

  // Virtualized: only visible lines (~10) are highlighted and drawn.
  CPPAINT_EXPECT_TRUE(hl.calls < 25);
  CPPAINT_EXPECT_TRUE(ctx.draw_calls < 200);

  // Read-only blocks text input & edits, allows selection + copy.
  window.SetFocus(&area);
  CPPAINT_EXPECT_TRUE(!area.WantsTextInput());
  CPPAINT_EXPECT_TRUE(!area.WantsTabInput());
  window.OnTextInput({.codepoint = 'Z'});
  CPPAINT_EXPECT_EQ(area.Line(0), "def fn_0(): return 0");

  // AppendLine + ScrollToBottom.
  area.AppendLine("END_MARKER");
  CPPAINT_EXPECT_EQ(area.LineCount(), 5001u);
  area.ScrollToBottom();
  CPPAINT_EXPECT_NEAR(area.ScrollY(), area.MaxScrollY(), 0.5f);
}
