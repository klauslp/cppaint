// cppaint v1.1 Example — Code Editor (TextArea), Log Viewer & Sortable DataGrid
//
// Demonstrates:
// - Multi-line TextArea with line numbers, monospace font, Tab indentation,
//   and a pluggable ISyntaxHighlighter (Python rules live in app code — OCP!)
// - Read-only TextArea used as a live scrollable log viewer
// - Wide 8-column DataGrid with horizontal scrolling (Shift+Wheel / scrollbar)
// - Single-column and Ctrl+Click multi-column header sorting (with 1, 2 badges)

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <string_view>
#include <vector>

#include "cppaint/core/application.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/layout/splitter.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/data_grid.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/text_area.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

// App-side Python syntax highlighter: zero Python knowledge inside cppaint.
class PythonSyntaxHighlighter : public cppaint::ISyntaxHighlighter {
 public:
  void HighlightLine(size_t /*line_index*/, std::string_view line,
                     const cppaint::Theme& theme,
                     std::vector<cppaint::TextSpan>& out) const override {
    const auto kw_color = cppaint::Color::FromRgba8(198, 120, 221);
    const auto str_color = cppaint::Color::FromRgba8(152, 195, 121);
    const auto num_color = cppaint::Color::FromRgba8(209, 154, 102);
    const auto comment_color = theme.text_disabled;

    static constexpr std::array<std::string_view, 12> kKeywords{{
        "import", "as", "from", "def", "return", "for",
        "in", "if", "else", "True", "False", "None",
    }};

    size_t i = 0;
    while (i < line.size()) {
      const char c = line[i];
      if (c == '#') {
        out.push_back({i, line.size() - i, comment_color});
        return;
      }
      if (c == '"' || c == '\'') {
        const char quote = c;
        size_t j = i + 1;
        while (j < line.size()) {
          if (line[j] == '\\' && j + 1 < line.size()) {
            j += 2;
            continue;
          }
          if (line[j] == quote) {
            ++j;
            break;
          }
          ++j;
        }
        out.push_back({i, j - i, str_color});
        i = j;
        continue;
      }
      if (std::isdigit(static_cast<unsigned char>(c)) != 0) {
        size_t j = i + 1;
        while (j < line.size() &&
               (std::isdigit(static_cast<unsigned char>(line[j])) != 0 ||
                line[j] == '.')) {
          ++j;
        }
        out.push_back({i, j - i, num_color});
        i = j;
        continue;
      }
      if (std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_') {
        size_t j = i + 1;
        while (j < line.size() &&
               (std::isalnum(static_cast<unsigned char>(line[j])) != 0 ||
                line[j] == '_')) {
          ++j;
        }
        const std::string_view word = line.substr(i, j - i);
        for (std::string_view kw : kKeywords) {
          if (word == kw) {
            out.push_back({i, j - i, kw_color});
            break;
          }
        }
        i = j;
        continue;
      }
      ++i;
    }
  }
};

struct SensorRow {
  int id = 0;
  std::string timestamp;
  std::string location;
  double temp_c = 0.0;
  double humidity = 0.0;
  double pressure_hpa = 0.0;
  int battery_pct = 0;
  std::string note;
};

class SensorTableModel : public cppaint::IDataGridModel {
 public:
  SensorTableModel() {
    rows_ = {
        {101, "2027-01-01 10:00:00", "Living Room", 21.4, 48.2, 1013.2, 92, "Normal reading"},
        {102, "2027-01-01 10:05:00", "Kitchen", 22.8, 54.0, 1013.0, 88, "Cooking spike"},
        {103, "2027-01-01 10:05:00", "Living Room", 21.1, 47.9, 1013.1, 91, "Window opened"},
        {104, "2027-01-01 10:10:00", "Attic", 14.3, 61.5, 1012.8, 64, "Cold morning"},
        {105, "2027-01-01 10:15:00", "Kitchen", 22.1, 51.4, 1012.9, 87, "Stabilizing"},
        {106, "2027-01-01 10:20:00", "Basement", 15.8, 68.7, 1013.5, 79, "High humidity"},
        {107, "2027-01-01 10:25:00", "Attic", 14.9, 60.2, 1012.7, 63, "Sun warming roof"},
        {108, "2027-01-01 10:30:00", "Basement", 15.9, 67.3, 1013.6, 78, "Dehumidifier on"},
        {109, "2027-01-01 10:35:00", "Living Room", 21.6, 48.5, 1013.3, 90, "Steady state"},
        {110, "2027-01-01 10:40:00", "Kitchen", 21.9, 50.1, 1013.1, 86, "Normal reading"},
    };
  }

  size_t RowCount() const override { return rows_.size(); }
  size_t ColumnCount() const override { return 8; }

  cppaint::ColumnDef Column(size_t col) const override {
    switch (col) {
      case 0:
        return {.header = "ID", .width = 64.0f, .align = cppaint::TextAlignment::kTrailing, .sortable = true};
      case 1:
        return {.header = "Timestamp", .width = 165.0f, .sortable = true};
      case 2:
        return {.header = "Location", .width = 120.0f, .sortable = true};
      case 3:
        return {.header = "Temp (C)", .width = 96.0f, .align = cppaint::TextAlignment::kTrailing, .sortable = true};
      case 4:
        return {.header = "Humidity (%)", .width = 112.0f, .align = cppaint::TextAlignment::kTrailing, .sortable = true};
      case 5:
        return {.header = "Pressure (hPa)", .width = 124.0f, .align = cppaint::TextAlignment::kTrailing, .sortable = true};
      case 6:
        return {.header = "Battery (%)", .width = 100.0f, .align = cppaint::TextAlignment::kTrailing, .sortable = true};
      default:
        return {.header = "Note", .width = 180.0f, .sortable = false};
    }
  }

  std::string CellText(size_t row, size_t col) const override {
    if (row >= rows_.size()) {
      return {};
    }
    const SensorRow& r = rows_[row];
    switch (col) {
      case 0:
        return std::to_string(r.id);
      case 1:
        return r.timestamp;
      case 2:
        return r.location;
      case 3:
        return std::to_string(r.temp_c).substr(0, 4);
      case 4:
        return std::to_string(r.humidity).substr(0, 4);
      case 5:
        return std::to_string(r.pressure_hpa).substr(0, 6);
      case 6:
        return std::to_string(r.battery_pct);
      default:
        return r.note;
    }
  }

  void SortBy(const std::vector<cppaint::SortSpec>& specs) {
    if (specs.empty()) {
      return;
    }
    std::stable_sort(rows_.begin(), rows_.end(),
                     [&](const SensorRow& a, const SensorRow& b) {
                       for (const auto& spec : specs) {
                         const int cmp = Compare(a, b, spec.column);
                         if (cmp != 0) {
                           return spec.direction ==
                                          cppaint::SortDirection::kAscending
                                      ? cmp < 0
                                      : cmp > 0;
                         }
                       }
                       return false;
                     });
  }

 private:
  static int Compare(const SensorRow& a, const SensorRow& b, size_t col) {
    switch (col) {
      case 0:
        return (a.id < b.id) ? -1 : (a.id > b.id ? 1 : 0);
      case 1:
        return a.timestamp.compare(b.timestamp);
      case 2:
        return a.location.compare(b.location);
      case 3:
        return (a.temp_c < b.temp_c) ? -1 : (a.temp_c > b.temp_c ? 1 : 0);
      case 4:
        return (a.humidity < b.humidity) ? -1 : (a.humidity > b.humidity ? 1 : 0);
      case 5:
        return (a.pressure_hpa < b.pressure_hpa)
                   ? -1
                   : (a.pressure_hpa > b.pressure_hpa ? 1 : 0);
      case 6:
        return (a.battery_pct < b.battery_pct)
                   ? -1
                   : (a.battery_pct > b.battery_pct ? 1 : 0);
      default:
        return a.note.compare(b.note);
    }
  }

  std::vector<SensorRow> rows_;
};

class CodeAndTableWindow : public cppaint::Window {
 public:
  CodeAndTableWindow() {
    SetTitle("cppaint — v1.1 TextArea & Sortable Wide DataGrid");
    SetSize({920.0f, 620.0f});
    SetMinSize({640.0f, 420.0f});
    SetTheme(cppaint::Theme::Dark());

    run_btn_.SetText("Log Script Run");
    run_btn_.on_click = [this]() {
      ++run_count_;
      log_view_.AppendLine("[Run #" + std::to_string(run_count_) + "] " +
                           std::to_string(editor_.LineCount()) +
                           " lines ready, " +
                           std::to_string(model_.RowCount()) +
                           " table rows loaded.");
      log_view_.ScrollToBottom();
    };

    clear_sort_btn_.SetText("Clear Sort");
    clear_sort_btn_.on_click = [this]() {
      sort_specs_.clear();
      grid_.SetSortIndicators(sort_specs_);
      log_view_.AppendLine("Sort indicators cleared.");
      log_view_.ScrollToBottom();
    };

    hint_.SetText(
        "Click headers to sort | Ctrl+Click for multi-column priority | "
        "Shift+Wheel or bottom scrollbar scrolls wide columns | Ctrl+Tab leaves editor");

    toolbar_.SetSpacing(8.0f);
    toolbar_.Add(run_btn_);
    toolbar_.Add(clear_sort_btn_);
    toolbar_.Add(hint_, {.flex = 1.0f, .align = cppaint::Alignment::kCenter});

    editor_.SetShowLineNumbers(true);
    editor_.SetMonospace(true);
    editor_.SetSyntaxHighlighter(&highlighter_);
    editor_.SetText(
        "# Sample scraper script (highlight rules live outside cppaint)\n"
        "import pandas as pd\n"
        "\n"
        "def load_sensors(path):\n"
        "    df = pd.read_csv(path)\n"
        "    threshold = 20.5\n"
        "    return df[df['temp_c'] > threshold]\n"
        "\n"
        "if __name__ == '__main__':\n"
        "    print('Ready to run!')\n");

    log_view_.SetReadOnly(true);
    log_view_.SetMonospace(true);
    log_view_.SetText(
        "Log viewer (read-only TextArea):\n"
        "Try typing in the editor, Tab/Shift+Tab to indent, or sorting the grid below.");

    top_split_.SetRatio(0.62f);
    top_split_.SetPanes(editor_, log_view_);

    grid_.SetModel(&model_);
    grid_.SetStretchLastColumn(false);
    grid_.on_header_click = [this](size_t col, bool additive) {
      HandleHeaderClick(col, additive);
    };

    main_split_.SetRatio(0.50f);
    main_split_.SetPanes(top_split_, grid_);

    root_.SetPadding({12.0f, 12.0f, 12.0f, 12.0f});
    root_.SetSpacing(10.0f);
    root_.Add(toolbar_);
    root_.Add(main_split_, {.flex = 1.0f});

    SetRoot(&root_);
  }

 private:
  void HandleHeaderClick(size_t col, bool additive) {
    auto it = std::find_if(sort_specs_.begin(), sort_specs_.end(),
                           [col](const cppaint::SortSpec& s) {
                             return s.column == col;
                           });
    if (!additive) {
      cppaint::SortDirection next_dir = cppaint::SortDirection::kAscending;
      if (it != sort_specs_.end() && sort_specs_.size() == 1) {
        next_dir = (it->direction == cppaint::SortDirection::kAscending)
                       ? cppaint::SortDirection::kDescending
                       : cppaint::SortDirection::kAscending;
      }
      sort_specs_ = {{col, next_dir}};
    } else if (it != sort_specs_.end()) {
      it->direction = (it->direction == cppaint::SortDirection::kAscending)
                          ? cppaint::SortDirection::kDescending
                          : cppaint::SortDirection::kAscending;
    } else {
      sort_specs_.push_back({col, cppaint::SortDirection::kAscending});
    }

    model_.SortBy(sort_specs_);
    grid_.SetSortIndicators(sort_specs_);
    grid_.NotifyDataChanged();

    std::string summary = "Sorted by: ";
    for (size_t i = 0; i < sort_specs_.size(); ++i) {
      if (i > 0) summary += ", ";
      summary += std::to_string(i + 1) + ":" +
                 model_.Column(sort_specs_[i].column).header +
                 (sort_specs_[i].direction == cppaint::SortDirection::kAscending
                      ? " ASC"
                      : " DESC");
    }
    log_view_.AppendLine(summary);
    log_view_.ScrollToBottom();
  }

  int run_count_ = 0;
  PythonSyntaxHighlighter highlighter_;
  SensorTableModel model_;
  std::vector<cppaint::SortSpec> sort_specs_;

  cppaint::VBox root_;
  cppaint::HBox toolbar_;
  cppaint::Button run_btn_;
  cppaint::Button clear_sort_btn_;
  cppaint::Label hint_;
  cppaint::Splitter main_split_{cppaint::SplitOrientation::kVertical};
  cppaint::Splitter top_split_{cppaint::SplitOrientation::kHorizontal};
  cppaint::TextArea editor_;
  cppaint::TextArea log_view_;
  cppaint::DataGrid grid_;
};

}  // namespace

int main() {
  cppaint::Application app;
  CodeAndTableWindow window;
  window.Show();
  return app.Run();
}
