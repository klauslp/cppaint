#include <string>
#include <utility>
#include <vector>

#include "cppaint/core/events.hpp"
#include "cppaint/widgets/data_grid.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

namespace {

class TestTableModel : public cppaint::IDataGridModel {
 public:
  explicit TestTableModel(size_t count = 3) {
    for (size_t i = 0; i < count; ++i) {
      rows.push_back({"Item " + std::to_string(i), "Val " + std::to_string(i)});
    }
  }

  size_t RowCount() const override { return rows.size(); }
  size_t ColumnCount() const override { return 2; }

  cppaint::ColumnDef Column(size_t col) const override {
    if (col == 0) {
      return {.header = "Name", .width = 120.0f, .editable = true};
    }
    return {.header = "Value", .width = 100.0f, .editable = true};
  }

  std::string CellText(size_t row, size_t col) const override {
    ++cell_queries;
    return col == 0 ? rows[row].first : rows[row].second;
  }

  std::vector<std::pair<std::string, std::string>> rows;
  mutable int cell_queries = 0;
};

}  // namespace

CPPAINT_TEST(DataGridVirtualizesLargeTables) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({300.0f, 170.0f});  // Header 30 + body 140 (~5 rows visible)

  TestTableModel huge_model(10000);
  cppaint::DataGrid grid;
  grid.SetModel(&huge_model);
  window.SetRoot(&grid);
  window.OnPaint();

  // Only visible rows (~5-7 rows * 2 cols = ~14 queries) should be read,
  // never all 10,000 rows (20,000 queries).
  CPPAINT_EXPECT_TRUE(huge_model.cell_queries > 0);
  CPPAINT_EXPECT_TRUE(huge_model.cell_queries < 40);
}

CPPAINT_TEST(DataGridCrudCallbacksCreateReadUpdateDelete) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({300.0f, 200.0f});

  TestTableModel model(2);
  cppaint::DataGrid grid;
  grid.SetModel(&model);

  std::optional<size_t> last_selected;
  grid.on_selection_changed = [&](std::optional<size_t> row) {
    last_selected = row;
  };
  grid.on_row_create = [&]() -> bool {
    model.rows.push_back({"New", "0"});
    grid.NotifyRowInserted(model.rows.size() - 1);
    grid.SelectRow(model.rows.size() - 1);
    return true;
  };
  grid.on_cell_commit = [&](size_t row, size_t col,
                            std::string_view val) -> bool {
    if (val.empty()) {
      return false;
    }
    if (col == 0) {
      model.rows[row].first = std::string(val);
    } else {
      model.rows[row].second = std::string(val);
    }
    grid.NotifyRowUpdated(row);
    return true;
  };
  grid.on_row_delete = [&](size_t row) -> bool {
    model.rows.erase(model.rows.begin() + static_cast<std::ptrdiff_t>(row));
    grid.NotifyRowRemoved(row);
    return true;
  };

  window.SetRoot(&grid);
  window.OnPaint();
  window.SetFocus(&grid);

  // CREATE via Insert key.
  window.OnKeyDown({.key_code = cppaint::key_code::kInsert});
  CPPAINT_EXPECT_EQ(model.RowCount(), 3u);
  CPPAINT_EXPECT_TRUE(last_selected.has_value() && *last_selected == 2u);

  // UPDATE via F2 inline editor -> replace text -> Enter.
  window.OnKeyDown({.key_code = cppaint::key_code::kF2});
  CPPAINT_EXPECT_TRUE(grid.IsEditing());
  window.OnTextInput({.codepoint = 'X'});
  window.OnKeyDown({.key_code = cppaint::key_code::kEnter});
  CPPAINT_EXPECT_TRUE(!grid.IsEditing());
  CPPAINT_EXPECT_EQ(model.rows[2].first, "X");

  // ESCAPE cancels inline edit without mutating model.
  grid.BeginEdit(2, 0);
  window.OnTextInput({.codepoint = 'Z'});
  window.OnKeyDown({.key_code = cppaint::key_code::kEscape});
  CPPAINT_EXPECT_TRUE(!grid.IsEditing());
  CPPAINT_EXPECT_EQ(model.rows[2].first, "X");

  // DELETE via Delete key.
  window.OnKeyDown({.key_code = cppaint::key_code::kDelete});
  CPPAINT_EXPECT_EQ(model.RowCount(), 2u);
}

CPPAINT_TEST(DataGridHeaderDividerCursorAndResize) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({300.0f, 200.0f});

  TestTableModel model(2);
  cppaint::DataGrid grid;
  grid.SetModel(&model);
  window.SetRoot(&grid);
  window.OnPaint();

  // First column divider sits at x = 1 + 120 = 121, y in [0..30].
  window.OnMouseMove({.position = {121.0f, 15.0f}});
  CPPAINT_EXPECT_EQ(factory.last_created->last_cursor,
                    cppaint::CursorType::kSizeHorizontal);

  // Drag divider +40 DIPs to the right.
  window.OnMouseDown(
      {.position = {121.0f, 15.0f}, .button = cppaint::MouseButton::kLeft});
  window.OnMouseMove({.position = {161.0f, 15.0f}});
  window.OnMouseUp(
      {.position = {161.0f, 15.0f}, .button = cppaint::MouseButton::kLeft});

  // Divider should now be at x = 161.
  window.OnMouseMove({.position = {161.0f, 15.0f}});
  CPPAINT_EXPECT_EQ(factory.last_created->last_cursor,
                    cppaint::CursorType::kSizeHorizontal);
}
