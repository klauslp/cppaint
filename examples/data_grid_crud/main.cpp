// cppaint v0.5 Target API Example — DataGrid with CRUD Callbacks
//
// Demonstrates:
// - Decoupled tabular data via IDataGridModel (DIP / zero per-cell widgets)
// - Create, Read (selection), Update (inline edit validation), and Delete hooks
// - Explicit model-to-view notifications (NotifyRowInserted / Updated / Removed)

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cppaint/core/application.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/data_grid.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

struct Contact {
  std::string name;
  std::string email;
  std::string role;
};

class ContactTableModel : public cppaint::IDataGridModel {
 public:
  ContactTableModel()
      : rows_{
            {"Alice Jensen", "alice@example.com", "Architect"},
            {"Bob Nielsen", "bob@example.com", "Developer"},
            {"Clara Holm", "clara@example.com", "Designer"},
        } {}

  size_t RowCount() const override { return rows_.size(); }
  size_t ColumnCount() const override { return 3; }

  cppaint::ColumnDef Column(size_t col) const override {
    switch (col) {
      case 0:
        return {.header = "Name", .width = 160.0f, .editable = true};
      case 1:
        return {.header = "Email", .width = 220.0f, .editable = true};
      case 2:
        return {.header = "Role", .width = 120.0f, .editable = true};
      default:
        return {};
    }
  }

  std::string CellText(size_t row, size_t col) const override {
    const Contact& c = rows_[row];
    switch (col) {
      case 0:
        return c.name;
      case 1:
        return c.email;
      case 2:
        return c.role;
      default:
        return {};
    }
  }

  size_t AddEmptyRow() {
    rows_.push_back({"New Contact", "name@example.com", "Member"});
    return rows_.size() - 1;
  }

  bool UpdateCell(size_t row, size_t col, std::string_view value) {
    if (value.empty()) {
      return false;  // Reject empty values; grid reverts the cell.
    }
    Contact& c = rows_[row];
    switch (col) {
      case 0:
        c.name = std::string(value);
        return true;
      case 1:
        c.email = std::string(value);
        return true;
      case 2:
        c.role = std::string(value);
        return true;
      default:
        return false;
    }
  }

  bool RemoveRow(size_t row) {
    if (row >= rows_.size()) {
      return false;
    }
    rows_.erase(rows_.begin() + static_cast<std::ptrdiff_t>(row));
    return true;
  }

 private:
  std::vector<Contact> rows_;
};

class ContactsWindow : public cppaint::Window {
 public:
  ContactsWindow() {
    SetTitle("cppaint — DataGrid CRUD");
    SetSize({580.0f, 360.0f});
    SetTheme(cppaint::Theme::Dark());

    grid_.SetModel(&model_);
    status_label_.SetText("Select a row or double-click a cell to edit.");

    // READ: selection change
    grid_.on_selection_changed = [this](std::optional<size_t> row) {
      selected_row_ = row;
      if (row.has_value()) {
        status_label_.SetText("Selected: " + model_.CellText(*row, 0));
      } else {
        status_label_.SetText("No row selected.");
      }
    };

    // CREATE: triggered by Insert key or the Add button
    grid_.on_row_create = [this]() -> bool {
      const size_t new_row = model_.AddEmptyRow();
      grid_.NotifyRowInserted(new_row);
      grid_.SelectRow(new_row);
      return true;
    };

    // UPDATE: triggered when inline cell edit is committed
    grid_.on_cell_commit = [this](size_t row, size_t col,
                                  std::string_view new_value) -> bool {
      if (!model_.UpdateCell(row, col, new_value)) {
        status_label_.SetText("Invalid value (cannot be empty).");
        return false;
      }
      grid_.NotifyRowUpdated(row);
      status_label_.SetText("Updated row " + std::to_string(row + 1) + ".");
      return true;
    };

    // DELETE: triggered by Delete key or the Delete button (with confirmation)
    grid_.on_row_delete = [this](size_t row) -> bool {
      const auto confirm = ShowMessageBox(
          "Confirm Delete",
          "Delete contact \"" + model_.CellText(row, 0) + "\"?",
          cppaint::MessageBoxButtons::kYesNo,
          cppaint::MessageBoxIcon::kQuestion);
      if (confirm != cppaint::MessageBoxResult::kYes) {
        status_label_.SetText("Delete cancelled.");
        return false;
      }
      if (!model_.RemoveRow(row)) {
        return false;
      }
      grid_.NotifyRowRemoved(row);
      status_label_.SetText("Deleted row.");
      return true;
    };

    add_button_.SetText("Add Row (Ctrl+N)");
    add_button_.SetTooltip("Append a new contact row (Insert or Ctrl+N)");
    add_button_.on_click = [this]() { grid_.TriggerCreate(); };

    delete_button_.SetText("Delete Selected");
    delete_button_.SetTooltip("Delete the currently selected contact (Delete)");
    delete_button_.on_click = [this]() {
      if (selected_row_.has_value()) {
        grid_.TriggerDelete(*selected_row_);
      }
    };

    AddShortcut({.key_code = 'N', .ctrl = true},
                [this]() { grid_.TriggerCreate(); });

    toolbar_.SetSpacing(8.0f);
    toolbar_.Add(add_button_);
    toolbar_.Add(delete_button_);

    root_layout_.SetPadding({12.0f, 12.0f, 12.0f, 12.0f});
    root_layout_.SetSpacing(8.0f);
    root_layout_.Add(toolbar_, {.align = cppaint::Alignment::kStart});
    root_layout_.Add(grid_, {.flex = 1.0f});
    root_layout_.Add(status_label_, {.align = cppaint::Alignment::kStart});

    SetRoot(&root_layout_);
  }

 private:
  ContactTableModel model_;
  std::optional<size_t> selected_row_;

  cppaint::VBox root_layout_;
  cppaint::HBox toolbar_;
  cppaint::Button add_button_;
  cppaint::Button delete_button_;
  cppaint::DataGrid grid_;
  cppaint::Label status_label_;
};

}  // namespace

int main() {
  cppaint::Application app;
  ContactsWindow window;
  window.Show();
  return app.Run();
}
