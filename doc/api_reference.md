# cppaint — Complete API Reference (v0.9)

> **Purpose:** This document is a self-contained reference for human developers and AI coding agents. It contains every public header, type, method, callback, and usage rule needed to build full **cppaint** applications without inspecting the library's `src/` files.

---

## 1. Consuming cppaint via CMake

If installed to e.g. `C:/cplusplus/libraries/cppaint/v0.9.0`:

```cmake
cmake_minimum_required(VERSION 3.25)
project(my_gui_app LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(cppaint CONFIG REQUIRED)

add_executable(my_gui_app src/main.cpp)
target_link_libraries(my_gui_app PRIVATE cppaint::cppaint)

# Optional: hides the Windows console window while keeping portable `int main()`.
cppaint_configure_gui_target(my_gui_app)
```

Configure with `-DCMAKE_PREFIX_PATH="C:/cplusplus/libraries/cppaint/v0.9.0"`.

---

## 2. Essential Rules & Invariants

1. **Non-owning widget tree (U++ model):** Declare widgets as plain member variables of your `Window` subclass. Never wrap widgets in `std::unique_ptr` just to add them to a layout.
2. **Dynamic widgets:** Store variable-count widgets in pointer-stable containers (`std::deque<T>` or `std::list<T>`), **never** `std::vector<T>` (reallocation invalidates pointers).
3. **Destruction order:** Safe regardless of C++ member declaration order (`~Widget()` detaches cleanly from parent and notifies `Window`).
4. **Coordinates:** All geometry uses `float` **DIPs** (Device Independent Pixels) in **parent-relative** coordinates.
5. **Single UI thread:** Only mutate widgets on the UI thread. From worker threads, call `window.Post([this, data] { ... })` (automatically dropped if the window closes before execution).
6. **No Win32 leaks:** Never include `<windows.h>` in UI code; all OS/Direct2D details live behind `cppaint` interfaces.
7. **Naming:** Google C++ Style Guide (`PascalCase` types/methods, `kPascalCase` enum values, `snake_case` public struct fields & callbacks).

---

## 3. Core Types & Geometry (`cppaint/core/geometry.hpp`)

```cpp
inline constexpr float kUnbounded = std::numeric_limits<float>::infinity();

struct Point  { float x = 0.0f; float y = 0.0f; };          // +, -, ==
struct Size   { float width = 0.0f; float height = 0.0f; }; // ==
struct Insets { float left = 0, top = 0, right = 0, bottom = 0; }; // Horizontal(), Vertical()
struct Rect   { float x = 0, y = 0, width = 0, height = 0; };
// Rect helpers: Origin(), GetSize(), LocalRect(), Right(), Bottom(), Contains(Point), Deflate(Insets)

struct Color {
  float r = 0, g = 0, b = 0, a = 1.0f;
  static constexpr Color FromRgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
};

enum class Alignment   { kStart, kCenter, kEnd, kStretch };
enum class FontWeight  { kRegular, kMedium, kSemiBold, kBold };
struct FontDesc        { std::string family = "Segoe UI"; float size = 14.0f; FontWeight weight = FontWeight::kRegular; };
struct SizeMetrics     { Size min; Size preferred; Size max; };
```

---

## 4. Events & Keys (`cppaint/core/events.hpp`)

```cpp
enum class EventResult { kIgnored, kHandled };
enum class MouseButton { kNone, kLeft, kRight, kMiddle };
enum class CursorType  { kArrow, kHand, kIBeam, kSizeHorizontal, kSizeVertical };

struct MouseEvent {
  Point position{};
  MouseButton button = MouseButton::kNone;
  bool shift = false, ctrl = false, alt = false;
  float wheel_delta = 0.0f;
};

struct KeyEvent {
  uint32_t key_code = 0;
  bool shift = false, ctrl = false, alt = false, repeat = false;
};

struct TextInputEvent { uint32_t codepoint = 0; };

namespace key_code {
  kBackspace, kTab, kEnter, kEscape, kSpace,
  kPageUp, kPageDown, kEnd, kHome, kLeft, kUp, kRight, kDown,
  kInsert, kDelete, kF2
}
```

---

## 5. Application & Window

### `Application` (`cppaint/core/application.hpp`)
Create one `Application` instance in `main()` before creating any `Window`.
* `Application()` — default Win32 + Direct2D/DirectWrite backend.
* `explicit Application(std::unique_ptr<IPlatformFactory>)` — DI constructor for headless tests.
* `int Run()` — runs the event loop (0% CPU when idle; exits when last top-level window closes).
* `void Quit(int exit_code = 0)`
* `void Post(std::function<void()> task)` — thread-safe FIFO UI-thread dispatch.
* `bool IsUiThread() const`
* `static std::filesystem::path ExecutableDir()` — platform-independent directory of the running executable (no `<windows.h>` needed in user code).
* `static std::optional<std::filesystem::path> ResolveResourcePath(const std::filesystem::path& relative)` — resolves a relative asset/theme path against `ExecutableDir()` or CWD.

### `Window` (`cppaint/widgets/window.hpp`)
* `SetTitle(std::string_view)`
* `SetSize(Size size_dip)` / `Size GetSize() const`
* `SetTheme(Theme)` / `const Theme& CurrentTheme() const`
* `SetStylePainter(std::shared_ptr<IStylePainter>)` / `const IStylePainter& StylePainter() const`
* `SetRoot(Widget* root)` / `Widget* Root() const`
* `SetFocus(Widget*)` / `Widget* FocusedWidget() const` / `FocusNext(bool reverse = false)`
* `Show()` / `Hide()` / `Close()`
* `Point ClientToScreen(Point client_dip) const`
* **Timers (UI thread, 0% CPU idle):**
  * `uint32_t SetInterval(uint32_t interval_ms, std::function<void()> callback)`
  * `uint32_t SetTimeout(uint32_t delay_ms, std::function<void()> callback)`
  * `void ClearTimer(uint32_t timer_id)`
* **Global Shortcuts:**
  * `AddShortcut(Window::KeyChord{.key_code = 'R', .ctrl = true}, std::function<void()>)` / `ClearShortcuts()`
* **Native System Dialogs (`cppaint/platform/dialogs.hpp`):**
  * `ShowMessageBox(title, message, MessageBoxButtons, MessageBoxIcon) -> MessageBoxResult`
  * `OpenFileDialog(title, filters) -> std::optional<std::filesystem::path>`
  * `SaveFileDialog(title, default_name, filters) -> std::optional<std::filesystem::path>`
  * `SelectFolderDialog(title) -> std::optional<std::filesystem::path>`
* **Automatic Dark Title Bar:** `SetTheme(...)` automatically enables Windows 11 `DWMWA_USE_IMMERSIVE_DARK_MODE` for dark themes.
* **Threading & Async:**
  * `Post(std::function<void()> task)` — thread-safe UI dispatch; auto-dropped if `Window` closes first.
  * `std::stop_token StopToken() const` — stop requested automatically in `~Window()`.
  * `UiThreadAwaiter ResumeOnUiThread()` — C++20 `co_await` to switch back to UI thread (cancels safely on window close).
  * `RunAsync(work_fn, on_complete_fn)` — runs `work_fn(std::stop_token)` on a background thread and invokes `on_complete_fn(result)` on the UI thread.

---

## 6. Widget Base (`cppaint/widgets/widget.hpp`)

All controls and layouts inherit from `Widget` (non-copyable, non-movable):
* `Bounds() const -> Rect` (parent-relative DIPs)
* `LocalToWindow(Point local) const -> Point`
* `SetVisible(bool)` / `IsVisible() const`
* `SetEnabled(bool)` / `IsEnabled() const`
* `SetFocusable(bool)` / `IsFocusable() const`
* `SetStyleOverride(StyleOverride)` / `Style() const`
* `SetTooltip(std::string)` / `Tooltip() const` (automatic unclipped `WS_POPUP` hover tooltip after 450 ms)
* `State() const -> const WidgetState&` (`hovered`, `pressed`, `focused`, `disabled`)
* `MarkLayoutDirty()` / `MarkPaintDirty()`
* Virtual hooks for custom subclasses: `MeasureCore(ctx, available)`, `Arrange(bounds)`, `PaintSelf(ctx)`, `CursorAt(local_pt)`, `OnMouseDown/Move/Up/Wheel`, `OnKeyDown`, `OnTextInput`, `OnFocusGained/Lost`.

---

## 7. Layout Containers

### `VBox` & `HBox` (`cppaint/layout/box_layout.hpp`)
```cpp
struct FlexItem {
  float flex = 0.0f;                      // 0 = preferred size, >0 = proportional share
  Alignment align = Alignment::kStretch;  // Cross-axis alignment
  std::optional<float> min_width, max_width, min_height, max_height;
  Insets margin{};
};
```
* `Add(Widget& child, FlexItem item = {})`
* `SetSpacing(float)` / `SetPadding(Insets)`

### `Grid` (`cppaint/layout/grid_layout.hpp`)
```cpp
TrackSize::Fixed(float dips)
TrackSize::Auto()
TrackSize::Star(float weight = 1.0f)

struct GridItem {
  size_t row = 0, col = 0, row_span = 1, col_span = 1;
  Alignment h_align = Alignment::kStretch, v_align = Alignment::kStretch;
  Insets margin{};
};
```
* `SetColumns(std::vector<TrackSize>)` / `SetRows(std::vector<TrackSize>)`
* `SetSpacing(float col_spacing, float row_spacing)` / `SetPadding(Insets)`
* `Add(Widget& child, GridItem item = {})`

### `ScrollView` (`cppaint/layout/scroll_view.hpp`)
* `SetContent(Widget& content)`
* `SetScrollY(float)` / `ScrollY()` / `MaxScrollY()`
* Supports mouse wheel and draggable vertical scrollbar thumb with automatic clipping.

### `Splitter` (`cppaint/layout/splitter.hpp`)
* `Splitter(SplitOrientation::kHorizontal)` or `kVertical`
* `SetPanes(Widget& first, Widget& second)`
* `SetRatio(float)` (0.05..0.95) / `SetMinPaneSize(float)`
* Draggable divider handle with automatic ↔ / ↕ resize cursor.

---

## 8. Standard Controls

| Widget | Header | Key Methods | Callbacks |
| --- | --- | --- | --- |
| `Label` | `cppaint/widgets/label.hpp` | `SetText`, `Text`, `SetTextAlignment`, `SetWordWrap` | — |
| `Button` | `cppaint/widgets/button.hpp` | `SetText`, `Text` (focusable; Space/Enter activates) | `on_click()` |
| `Checkbox` | `cppaint/widgets/checkbox.hpp` | `SetText`, `SetChecked`, `IsChecked` | `on_changed(bool)` |
| `RadioButton` | `cppaint/widgets/radio_button.hpp` | `SetText`, `SetGroupId`, `SetSelected`, `IsSelected` (auto-deselects siblings in same group) | `on_selected()` |
| `ProgressBar` | `cppaint/widgets/progress_bar.hpp` | `SetValue(0..1)`, `SetIndeterminate(bool)`, `SetIndeterminatePhase(0..1)`, `SetShowPercentage(bool)` | — |
| `Slider` | `cppaint/widgets/slider.hpp` | `SetRange(min, max)`, `SetStep`, `SetValue`, `Value` | `on_changed(float)` |
| `TextBox` | `cppaint/widgets/text_box.hpp` | `SetText`, `Text`, `SetPlaceholder`, `SelectAll`, `SelectedText` (I-beam, Ctrl+A/C/X/V) | `on_text_changed(std::string_view)`, `on_submit(std::string_view)` |
| `ComboBox` | `cppaint/widgets/combo_box.hpp` | `SetItems`, `SetSelectedIndex`, `SelectedIndex`, `SelectedText`, `OpenPopup`, `ClosePopup` (unclipped `WS_POPUP`) | `on_selection_changed(size_t)` |
| `ContextMenu` | `cppaint/widgets/context_menu.hpp` | `AddItem(label, cb)`, `AddItem(MenuItem)`, `AddSeparator`, `SetItems`, `Clear`, `ShowAt(Window&, Point)`, `Close` (`MenuItem` supports `shortcut`, `separator`, `enabled`, `checkable`, `checked`) | per-item `on_click()`, `on_closed()` |
| `MenuBar` | `cppaint/widgets/menu_bar.hpp` | `AddMenu(title, std::vector<MenuItem>)`, `SetMenuItems`, `OpenMenu`, `CloseMenu`, `OpenMenuIndex` (unclipped `WS_POPUP` dropdowns + hover-switching) | per-item `on_click()` |
| `TabControl` | `cppaint/widgets/tab_control.hpp` | `AddTab(title, Widget&)`, `RemoveTab`, `TabCount`, `SetSelectedIndex`, `SelectedIndex` (`Left`/`Right` keyboard nav, hides inactive tabs) | `on_tab_changed(size_t)` |
| `Canvas` | `cppaint/widgets/canvas.hpp` | `SetPreferredSize`, `Redraw` (auto-clipped 2D surface) | `on_paint(IRenderContext&, Rect)`, `on_mouse_down/move/up/wheel` |

---

## 9. DataGrid & CRUD (`cppaint/widgets/data_grid.hpp`)

Implement `IDataGridModel` (read-only, zero per-cell widgets — O(visible rows) rendering):
```cpp
struct ColumnDef {
  std::string header;
  float width = 120.0f, min_width = 48.0f;
  TextAlignment align = TextAlignment::kLeading;
  bool editable = false, sortable = false;
};

class IDataGridModel {
 public:
  virtual size_t RowCount() const = 0;
  virtual size_t ColumnCount() const = 0;
  virtual ColumnDef Column(size_t col) const = 0;
  virtual std::string CellText(size_t row, size_t col) const = 0;
};
```
`DataGrid` methods & CRUD callbacks:
* `SetModel(IDataGridModel*)`, `SetStretchLastColumn(bool)` (default `true`)
* `SelectRow(std::optional<size_t>)`, `SelectedRow()`
* `BeginEdit(row, col)`, `CommitEdit()`, `CancelEdit()`, `IsEditing()` (also triggered by double-click or `F2`, cancelled by `Escape`)
* `TriggerCreate()`, `TriggerDelete(size_t row)` (also triggered by `Insert` / `Delete`)
* `NotifyDataChanged()`, `NotifyRowInserted(row)`, `NotifyRowUpdated(row)`, `NotifyRowRemoved(row)`
* Callbacks:
  * `on_selection_changed(std::optional<size_t>)`
  * `on_row_activated(size_t)`
  * `on_row_create() -> bool`
  * `on_cell_commit(size_t row, size_t col, std::string_view new_value) -> bool` (return `false` to reject)
  * `on_row_delete(size_t row) -> bool`

---

## 10. Styling, Themes & Custom 2D Drawing

### `Theme` (`cppaint/core/theme.hpp`)
* Built-in presets: `Theme::Dark()`, `Theme::Light()`
* External loading (TOML-compatible `key = value`, `#RRGGBB` / `#RRGGBBAA`, `#` comments):
  * `Theme::LoadFromString(std::string_view, Theme base = Theme::Dark())`
  * `Theme::LoadFromFile(std::filesystem::path, Theme base = Theme::Dark())`
* Tokens: `bg_window`, `bg_control`, `bg_hover`, `bg_pressed`, `border`, `accent`, `text_primary`, `text_disabled`, `corner_radius`, `padding_x`, `padding_y`, `font_size`, `font_family`.

### `StyleOverride` & `IStylePainter` (`cppaint/core/style.hpp`)
* `widget.SetStyleOverride({.background = ..., .foreground = ..., .border = ..., .corner_radius = ..., .font_size = ...});`
* Subclass `IStylePainter` (or `DefaultStylePainter`) and call `window.SetStylePainter(std::make_shared<MyPainter>())`.

### `IRenderContext` 2D Primitives (`cppaint/render/render_context.hpp`)
* `Clear(Color)`
* `FillRect(Rect, Color)` / `StrokeRect(Rect, Color, float width = 1.0f)`
* `FillRoundedRect(Rect, float radius, Color)` / `StrokeRoundedRect(Rect, float radius, Color, float width = 1.0f)`
* `FillEllipse(Point center, float rx, float ry, Color)` / `StrokeEllipse(Point center, float rx, float ry, Color, float width = 1.0f)`
* `DrawLine(Point from, Point to, Color, float width = 1.0f)`
* `DrawPolyline(std::span<const Point>, Color, float width = 1.0f)`
* `DrawString(std::string_view, Rect, FontDesc, Color, TextAlignment h, TextAlignment v, TextOverflow overflow = TextOverflow::kWrap)` (`TextOverflow`: `kWrap`, `kClip`, `kEllipsis`)
* `PushOffset(Point)` / `PopOffset()`, `PushClip(Rect)` / `PopClip()`

---

## 11. MVVM & C++20 Async

### Reactive Primitives (`cppaint/core/observable.hpp` — UI-independent!)
* `Observable<T>`: `Get()`, `Set(T)`, `Subscribe(cb) -> ScopedConnection`, `SubscribeAndNotify(cb) -> ScopedConnection`
* `Command`: `SetAction(fn)`, `Execute()`, `Observable<bool> can_execute`
* `AsyncCommand`: `SetAction(fn)`, `Execute(stop_token)`, `Observable<bool> is_busy`, `Observable<bool> can_execute`

### `BindingScope` (`cppaint/core/binding.hpp`)
Plain member variable on a `Window` (auto-disconnects on destruction):
* `BindText(Label&, Observable<std::string>&)` / `BindText(Button&, Observable<std::string>&)`
* `BindEnabled(Widget&, Observable<bool>&)` / `BindVisible(Widget&, Observable<bool>&)`
* `BindCommand(Button&, Command&)` / `BindCommand(Button&, AsyncCommand&, std::stop_token)`
* `BindChecked(Checkbox&, Observable<bool>&)` (two-way)
* `BindValue(Slider&, Observable<float>&)` (two-way)
* `BindValue(TextBox&, Observable<std::string>&)` (two-way)

### Coroutines (`cppaint/core/async.hpp`)
```cpp
cppaint::AsyncTask LoadData(cppaint::Window& win, cppaint::Label& label) {
  co_await cppaint::ResumeOnBackgroundThread();
  std::string data = FetchFromNetwork();
  co_await win.ResumeOnUiThread();  // Safe: cancels if `win` was closed!
  label.SetText(std::move(data));
}
```
