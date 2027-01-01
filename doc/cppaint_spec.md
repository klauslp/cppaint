# cppaint — Technical Specification (v1.1)

**cppaint** is a lightweight, modern C++20 GUI framework targeting **Windows** (with an architecture designed for future cross-platform backends). It is *custom-drawn* (self-rendered) in Retained Mode and combines zero external runtime dependencies with a U++-inspired, non-owning widget model.

* **Namespace:** `cppaint`
* **Language Standard:** C++20 (designed with future C++26 static reflection in mind)
* **Style Guide:** Google C++ Style Guide (`PascalCase` types and functions, `snake_case_` private members, `kPascalCase` constants/enumerators, `.hpp` headers)
* **Build System:** CMake (with optional vcpkg manifest for test dependencies)
* **Platform (v1.0):** Windows 10/11 (Win32, Direct2D, DirectWrite, WIC)

---

## 1. Design Philosophy

1. **Zero external runtime dependencies:** Built exclusively on standard C++20 and native Windows APIs (Win32, Direct2D, DirectWrite, WIC, DWM, Shell).
2. **Non-owning widget tree (U++ model):** Widgets are plain C++ member variables inside the user's window classes. No mandatory `new`/`delete`, `std::unique_ptr`, or custom preprocessors (`moc`).
3. **Strict OS / UI separation (SOLID / DIP):** Win32 types (`HWND`, `WPARAM`, `LPARAM`) and Direct2D/DirectWrite interfaces (`ID2D1RenderTarget`, `IDWriteTextLayout`) must never leak into `Widget`, layout code, or user code.
4. **0% CPU when idle:** Strictly event-driven redrawing via dirty flags and `InvalidateRect` (`WM_PAINT`).
5. **DPI-correct from day one:** All geometry, layout, and rendering use `float` **DIPs** (Device Independent Pixels) with `DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2`.
6. **Testable core:** Layout, hit-testing, focus, and widget logic can be unit-tested headlessly using mock implementations of `IPlatformWindow`, `IRenderContext`, and `ITextMeasurer`.

---

## 2. Layered Architecture

```text
┌────────────────────────────────────────────────────────────────┐
│  User Code (Windows, Dialogs, Application Logic)               │
├────────────────────────────────────────────────────────────────┤
│  Widgets & Layouts (Button, Label, TextBox, HBox, VBox, ...)   │
├────────────────────────────────────────────────────────────────┤
│  Core (Window, Widget Tree, Layout Engine, Events, Theme)      │
├──────────────────────┬────────────────────┬────────────────────┤
│  IRenderContext      │  ITextMeasurer     │  IPlatformWindow   │
│  (Abstract)          │  (Abstract)        │  + IPlatformFactory│
├──────────────────────┴────────────────────┼────────────────────┤
│  Direct2D + DirectWrite Backend           │  Win32 Backend     │
└───────────────────────────────────────────┴────────────────────┘
```

### Runtime Boundary Between `Application`, `Window`, and Platform

```text
Application ──► IPlatformFactory ──► Win32PlatformFactory
     │                                       │
     ├──► IUiDispatcher ◄───────── (Worker Threads: Post())
     ▼                                       ▼
  Window ◄── IWindowEventSink ────── Win32PlatformWindow (HWND)
     │
     ├──► IPlatformWindow  (Invalidate, SetCapture, SetCursor, ClientToScreen, Dpi)
     ├──► IRenderContext   (Direct2DRenderContext)
     ├──► ITextMeasurer    (DirectWriteTextMeasurer)
     └──► Root Widget Tree
```

*Future cross-platform path:* Keeping all OS and GPU interactions behind `IPlatformFactory`, `IPlatformWindow`, `IRenderContext`, and `ITextMeasurer` allows adding e.g. **SDL3 + Skia/Blend2D + HarfBuzz** for Linux and macOS without modifying the core or any widgets.

---

## 3. Core Value Types & Coordinate System

All coordinates and dimensions are expressed in `float` **DIPs**:

* `Point { float x = 0.0f; float y = 0.0f; }`
* `Size { float width = 0.0f; float height = 0.0f; }`
* `Rect { float x = 0.0f; float y = 0.0f; float width = 0.0f; float height = 0.0f; }`
* `Insets { float left = 0.0f; float top = 0.0f; float right = 0.0f; float bottom = 0.0f; }`
* `Color { float r = 0.0f; float g = 0.0f; float b = 0.0f; float a = 1.0f; }` (linear/sRGB `0.0f..1.0f`, with `FromRgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)` helper)
* `Transform2D { float m11, m12, m21, m22, dx, dy; }` (row-vector 3×2 affine matrix matching Direct2D `Matrix3x2F`, with `Identity`, `Translation`, `Scale`, `Rotation`, `Multiply`, `TransformPoint`)
* `FontDesc { std::string family; float size = 14.0f; FontWeight weight = FontWeight::kRegular; }`

### Parent-Relative Coordinates & Transform Stack
* Each `Widget` stores its arranged `bounds_` in **parent-relative** DIPs.
* During rendering, `Window` traverses the widget tree and calls `ctx.PushOffset(child.Bounds().Origin())` and optionally `ctx.PushClip(child.Bounds().LocalRect())` (balanced with `PopOffset()` / `PopClip()`). Internally `PushOffset`/`PopOffset` delegate to a unified 3×2 affine `PushTransform`/`PopTransform` stack so `Canvas` can apply rotation, scale, and pivot transforms seamlessly.
* Every widget paints in its own local coordinate space `(0, 0) .. (width, height)`. This makes scrolling containers (`ScrollView`) and nested layouts O(1) to offset without re-arranging subtrees.
* Coordinate conversion helpers:
  * `Widget::LocalToWindow(Point local) const` walks up `parent_` summing origins.
  * `IPlatformWindow::ClientToScreen(Point client_dip) const` converts window DIPs to physical/virtual screen coordinates for positioning popups.

---

## 4. Widget Tree & Ownership Model

* **Intrusive doubly-linked list:** `Widget` stores tree links directly (`parent_`, `first_child_`, `last_child_`, `prev_sibling_`, `next_sibling_`), requiring zero heap allocations for tree membership.
* **Non-copyable and non-movable:** `Widget` deletes copy/move constructors and assignment operators to guarantee pointer stability throughout the tree.
* **RAII safe teardown (destruction-order independent):**
  * `~Widget()` automatically detaches itself from `parent_`, invokes `parent_->OnChildRemoved(this)`, detaches all remaining children (clearing their `parent_` and `window_` pointers), and calls `window_->NotifyWidgetDestroyed(this)` so `Window` immediately clears `hovered_`, `pressed_`, `captured_`, or `focused_` pointers.
  * Because C++ destroys member variables in reverse declaration order, widgets remain safe regardless of whether a container is declared before or after its children.
* **Container-specific layout metadata (OCP):**
  * `Widget` itself does **not** store container-specific fields (like `flex` or `grid_row`).
  * Instead, each layout container (`HBox`, `VBox`, future `Grid`) owns its own metadata entries paired with child `Widget*` pointers and removes the entry in `OnChildRemoved(Widget* child)`. This keeps `Widget` closed for modification when new layout containers are added.
* **Dynamic widgets:** When the widget count is not known at compile time, user code stores widgets in pointer-stable containers such as `std::deque<T>` (never `std::vector<T>`, which invalidates pointers on reallocation).

---

## 5. Layout Engine (2-Pass Measure & Arrange)

Layout containers (`HBox`, `VBox`, `Grid`, `Splitter`, `Padding`) are `Widget` subclasses with no visual rendering of their own.

### 5.1 Measure & Arrange Contracts (ISP)
* `MeasureContext` exposes read-only access to `const Theme&` and `ITextMeasurer&` (never drawing primitives).
* `SizeMetrics Measure(const MeasureContext& ctx, Size available)`:
  * Returns `SizeMetrics { Size min; Size preferred; Size max; }`.
* `void Arrange(Rect bounds)`:
  * Assigns `bounds_` (parent-relative) and arranges children within `(0, 0, bounds.width, bounds.height)`.

### 5.2 Flex Layout (`HBox` / `VBox`)
Children are added with C++20 designated initializers via a `FlexItem` struct:
```cpp
struct FlexItem {
  float flex = 0.0f;  // 0.0f = fixed/preferred, > 0.0f = proportional share of remaining space
  Alignment align = Alignment::kStretch;  // kStart, kCenter, kEnd, kStretch
  std::optional<float> min_width;
  std::optional<float> max_width;
  std::optional<float> min_height;
  std::optional<float> max_height;
  Insets margin{};
};
```

### 5.3 Word-Wrap (*Height-for-Width*)
* `Measure(ctx, available)` always receives the available bounding box.
* Text widgets (`Label`) query `ctx.TextMeasurer().MeasureText(text_, font, available.width)` rather than touching DirectWrite directly.
* `Widget` exposes `virtual bool IsHeightForWidth() const { return false; }`. `HBox` uses this to run a fast second height pass for wrapping children once final flex widths are known.

### 5.4 Layout Caching & Dirty Tracking
* `Widget` caches the last `available` size and resulting `SizeMetrics` to prevent exponential `Measure()` cascades in deeply nested trees.
* Separate dirty flags:
  * `MarkLayoutDirty()`: invalidates the measure cache up to the root `Window` and schedules a layout + paint pass.
  * `MarkPaintDirty()`: schedules a repaint without re-running layout (e.g., hover state changes).

---

## 6. Input, Events, Hit-Testing, and Unclipped Popups

### 6.1 Clean C++ Events & Callbacks
* `IPlatformWindow` translates Win32 messages (`WM_MOUSEMOVE`, `WM_LBUTTONDOWN`, `WM_KEYDOWN`, `WM_CHAR`, `WM_MOUSEWHEEL`, `WM_DPICHANGED`) into platform-neutral structs (`MouseEvent`, `KeyEvent`, `TextInputEvent`) delivered to `Window` via `IWindowEventSink`.
* Internal event handlers on `Widget` (`OnMouseDown`, `OnMouseUp`, `OnMouseMove`, `OnKeyDown`, `OnTextInput`) return `EventResult::kHandled` or `EventResult::kIgnored` (allowing unhandled events to bubble to the parent).
* **User-facing callbacks:** Widgets expose ergonomic `std::function` callbacks (familiar from C# delegates / Java lambdas), e.g.:
  * `Button::on_click` (`std::function<void()>`)
  * `Checkbox::on_changed` (`std::function<void(bool)>`)
  * `TextBox::on_text_changed` (`std::function<void(std::string_view)>`)

### 6.2 Hit-Testing, Capture, and Focus
* **Hit-testing:** Traverses visible, enabled widgets in reverse paint order (topmost first) using parent-relative bounds.
* **Mouse Capture:** Uses `IPlatformWindow::SetCapture()` during drags and button presses so release events are always delivered even if the cursor leaves the window.
* **Focus:** `Window` tracks a single focused `Widget*` for keyboard input and Tab-order navigation.

### 6.3 Unclipped Popups (Dropdowns, Context Menus, Tooltips)
A dropdown near the bottom of a window must **never** be clipped to the parent window's bounds.
* `Window` is designed as a generic host for a root widget tree + `IRenderContext`.
* Dropdowns, context menus, and tooltips are created as lightweight popup `Window` instances backed by a top-level Win32 popup:
  * `WS_POPUP` with `WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE` (renders outside the parent window's client area without stealing active window focus).
  * Parent window's `HWND` set as *owner* (preserves z-order and minimize/restore behavior).
  * Anchor positioning via `Widget::LocalToWindow()` + `IPlatformWindow::ClientToScreen()`, combined with monitor work-area clamping (`MonitorFromPoint` + `GetMonitorInfoW`) so popups automatically flip upward or inward at screen edges.

---

## 7. Rendering & Device-Lost Handling

* `IRenderContext` provides high-level 2D primitives in DIPs: `Clear`, `FillRect`, `FillRoundedRect`, `FillRoundedRectGradient`, `StrokeRect`, `StrokeRoundedRect`, `FillEllipse`, `StrokeEllipse`, `FillPolygon`, `DrawLine`, `DrawPolyline` (with optional `LineStyle::kSolid` / `kDashed`), `DrawString` (with `TextOverflow::kWrap` / `kClip` / `kEllipsis`), bitmap operations (`CreateBitmap`, `UpdateBitmap`, `UpdateBitmapRegion`, `DestroyBitmap`, `DrawBitmap` with nearest-neighbor or linear filtering), `PushOffset`/`PopOffset`, `PushTransform`/`PopTransform`, and `PushClip`/`PopClip`.
* Widgets never hold raw Direct2D brushes, bitmaps, or render targets. `Direct2DRenderContext` owns and caches device-dependent resources (solid color brushes, dashed `ID2D1StrokeStyle`, and GPU bitmaps converted to premultiplied `BGRA8`) internally, keeping a CPU shadow buffer per bitmap so `D2DERR_RECREATE_TARGET` recovery is transparent.
* When `EndDraw()` returns `D2DERR_RECREATE_TARGET`, `Direct2DRenderContext` discards and recreates its render target, cached brushes, and GPU bitmaps transparently, then triggers a full repaint. DirectWrite text formats/layouts are device-independent and survive target recreation.
* Platform image decoding (`LoadImageFromFile` returning straight `RGBA8` `ImageData`) is backed by Windows Imaging Component (WIC) with zero external runtime dependencies.

---

## 8. Styling and Theming

* **Semantic `Theme` struct from v0.1:** Widgets never hardcode colors or pixel constants; they read semantic tokens from `Theme` (`bg_window`, `bg_control`, `bg_hover`, `bg_pressed`, `border`, `accent`, `text_primary`, `text_disabled`, `corner_radius`, `padding_x`, `padding_y`, `font_size`, `font_family`).
* **State-driven rendering:** Each widget maintains a `WidgetState` (`hovered`, `pressed`, `focused`, `disabled`).
* **Live theme switching:** `Window::SetTheme(Theme)` invalidates both layout and paint across the tree so font size or padding changes immediately reflow the UI.
* **3-layer SOLID surface architecture (v1.0):**
  * **`Theme::SurfaceTokens` (data):** `gloss_alpha` (`surface_gloss`), `gradient_strength` (`surface_gradient`), `shadow_alpha`, `shadow_offset_y`, and `border_width` — all defaulting to flat `0.0f` / `1.0f` and loadable from TOML-style `.theme` files (`Theme::LoadFromString` / `LoadFromFile`).
  * **Per-widget `StyleOverride`:** Optional `background`, `foreground`, `border`, `corner_radius`, and `font_size` overrides falling back to the active `Theme`.
  * **Slim `ISurfacePainter` strategy:** `PaintControl` (with `ControlVariant::{kDefault, kInput, kTab}`), `PaintCard`, and `PaintBarFill`, injected via `Window::SetSurfacePainter(...)` and used by `Button`, `Label` cards, `ToggleButton`, `ComboBox`, `ColorPicker`, `TextBox`, `ProgressBar`, `Slider`, `TabBar`, and `TabControl`.

---

## 9. DataGrid & CRUD Data Binding (v0.5)

To present and edit tabular data without coupling the UI to application domain types (SRP / DIP), `DataGrid` separates **data access** from **presentation** and **mutation**:

### 9.1 Read-Only Data Model (`IDataGridModel`)
`DataGrid` does not instantiate a child `Widget` per cell. Instead, it paints only the visible row range directly through a slim `IDataGridModel` interface:
* `size_t RowCount() const`
* `size_t ColumnCount() const`
* `ColumnDef Column(size_t col) const` (`header`, `width`, `min_width`, `align`, `editable`, `sortable`)
* `std::string CellText(size_t row, size_t col) const`

Because cells are drawn directly via `IRenderContext` for the visible scroll window `[first_visible_row, last_visible_row]`, the grid has O(visible rows) paint cost and zero per-cell widget overhead. A single reusable inline `TextBox` is overlaid on the active cell only during editing.

### 9.2 CRUD Event Handlers
Mutations stay in user code via explicit `std::function` callbacks (returning `bool` to accept or reject changes):
* **Read / Navigation:**
  * `on_selection_changed` (`std::function<void(std::optional<size_t> row)>`)
  * `on_row_activated` (`std::function<void(size_t row)>` — double-click or `Enter`)
* **Create:**
  * `on_row_create` (`std::function<bool()>` — e.g., `Insert` key or user-triggered create action)
* **Update:**
  * `on_cell_commit` (`std::function<bool(size_t row, size_t col, std::string_view new_value)>` — returning `false` rejects invalid input and reverts the cell)
* **Delete:**
  * `on_row_delete` (`std::function<bool(size_t row)>` — e.g., `Delete` key or context menu; returning `true` confirms removal)

After mutating the backing data, user code notifies the grid via `NotifyDataChanged()`, `NotifyRowInserted(size_t row)`, `NotifyRowUpdated(size_t row)`, or `NotifyRowRemoved(size_t row)`.

---

## 10. Threading, Cross-Thread Dispatch & Async Calls

All `Widget`, `Window`, layout, and rendering operations are confined to the **UI thread**. Background threads and asynchronous operations marshal results safely back to the UI thread via `IUiDispatcher`:

### 10.1 Cross-Thread UI Dispatch (v0.1)
* **Thread-safe `Post` API:**
  * `Application::Post(std::function<void()> task)` enqueues a callable onto the UI thread (non-blocking, FIFO order).
  * `Window::Post(std::function<void()> task)` attaches a lightweight lifetime token (`std::weak_ptr<bool>` / generation handle) so queued callbacks are automatically dropped if the `Window` is destroyed before the UI thread drains them — preventing dangling-`this` crashes on window close.
  * `Application::IsUiThread() const` enables debug assertions on widget mutations to catch accidental cross-thread access immediately.
* **Win32 Wakeup (0% CPU idle & modal-loop safe):**
  * Tasks are stored in a mutex-protected queue. When the queue transitions from empty to non-empty, the dispatcher posts a single custom message (`PostMessageW`) to a hidden message-only window (`HWND_MESSAGE`) — avoiding `PostThreadMessageW`, which Windows drops during modal window drag/resize loops.
  * On receipt, the UI thread swaps the queue locally, releases the lock, and executes all pending tasks.
* **Headless testability (DIP):**
  * Unit tests inject a `ManualUiDispatcher` with a `Drain()` method to test asynchronous worker-to-UI flows deterministically without spawning OS message loops.

### 10.2 Asynchronous Method Calls (v0.3)
Built directly on top of `IUiDispatcher` and C++20 standard primitives (`<coroutine>`, `<stop_token>`):
* **C++20 Coroutines (`Task<T>`):** Supports `co_await` for non-blocking I/O, database queries, or background work, with `co_await window.ResumeOnUiThread()` to switch cleanly back to the UI thread before updating widgets.
* **Callback-based `RunAsync`:** For callers who prefer lambdas over coroutines, `window.RunAsync(work_fn, on_complete_fn)` runs `work_fn` off the UI thread and delivers the result to `on_complete_fn` on the UI thread.
* **Cooperative cancellation & lifetime safety:** Async operations accept a `std::stop_token` tied to the owning `Window`'s lifetime (or an explicit `std::stop_source`). If the window closes while a call is in flight, cancellation is requested and UI continuations are safely dropped.
* **MVVM integration:** `AsyncCommand` pairs an async action with `Observable<bool> is_busy` and `can_execute`, automatically disabling buttons while an operation is running.

---

## 11. Application Architecture Support (MVC & MVVM)

`cppaint` does not force a single application pattern, nor does it rely on macros or code generators (`moc`). Instead, it provides clean, opt-in primitives that keep business logic and ViewModels 100% decoupled from the UI (SRP / DIP):

### 11.1 MVC (Out of the Box)
* Views (`Window` / custom composite `Widget`s) expose clean setters and `std::function` callbacks.
* Controllers wire View callbacks to domain services and push updated state back into the View.

### 11.2 MVVM (Lightweight Reactive Primitives — v0.3)
A small, UI-independent reactive header (`include/cppaint/core/observable.hpp`) lets ViewModels remain plain C++ classes with **zero dependency on `Widget`, `Window`, or Win32**, making ViewModels trivially unit-testable:
* **`Observable<T>`:** Holds a value `T`, notifies subscribers only when `new_value != old_value`, and returns an RAII `ScopedConnection` so subscriptions are automatically cleaned up when a View is destroyed.
* **`Command`:** Pairs an `Execute()` action with an `Observable<bool> can_execute` flag (e.g., automatically enabling/disabling buttons when form validation state changes).
* **`BindingScope`:** A plain member variable on a `Window`/View (U++ style) that owns `ScopedConnection`s and provides one-way and two-way binding helpers (with re-entrancy guards):
  * `bindings_.BindText(label_, vm_.status_text);` (One-way: ViewModel → View)
  * `bindings_.BindCommand(save_btn_, vm_.save_command);` (Wires `on_click` + `SetEnabled`)
  * `bindings_.BindValue(name_box_, vm_.user_name);` (Two-way: ViewModel ↔ View)
* **Thread-safe bindings:** Works seamlessly with `IUiDispatcher` (§10) so ViewModel updates originating from worker threads can be marshaled safely to the UI thread.
* **C++26 reflection readiness:** `Observable<T>` and `BindingScope` provide the clean building blocks for future automatic form and `DataGrid` binding via C++26 static reflection.

---

## 12. Repository Structure

```text
cppaint/
├── CMakeLists.txt
├── CMakePresets.json
├── vcpkg.json
├── doc/
│   └── cppaint_spec.md
├── include/
│   └── cppaint/
│       ├── core/           # Types, Geometry, Events, Theme, Application, Observable, BindingScope
│       ├── platform/       # IPlatformWindow, IPlatformFactory, IWindowEventSink
│       ├── render/         # IRenderContext, ITextMeasurer
│       ├── layout/         # HBox, VBox, Padding, FlexItem
│       └── widgets/        # Widget, Window, Label, Button, Checkbox, Slider, TextBox, ComboBox, ContextMenu, DataGrid, Canvas
├── src/
│   ├── core/
│   ├── layout/
│   ├── widgets/
│   └── platform/
│       └── win32/          # Win32PlatformWindow, Direct2DRenderContext, DirectWriteTextMeasurer
├── examples/
│   ├── README.md
│   ├── hello_world/
│   │   └── main.cpp
│   ├── controls_showcase/
│   │   └── main.cpp
│   ├── mvvm_counter/
│   │   └── main.cpp
│   ├── text_and_popups/
│   │   └── main.cpp
│   ├── data_grid_crud/
│   │   └── main.cpp
│   ├── grid_and_styling/
│   │   └── main.cpp
│   ├── dining_philosophers/
│   │   └── main.cpp
│   ├── menus_and_tabs/
│   │   └── main.cpp
│   ├── desktop_essentials/
│   │   └── main.cpp
│   └── editor_workbench/
│       └── main.cpp
└── tests/                  # Headless unit tests (layout, hit-testing, tree lifetime)
```

---

## 13. Conscious Scope Limits for v0.1

To keep the initial codebase small and maintainable, the following are intentionally deferred past v0.1:
* Windows UI Automation (screen readers / accessibility).
* Advanced IME / Text Services Framework (emoji picker, CJK composition).
* Hosting foreign child `HWND`s (WebView2 / 3D viewports and airspace handling).
* `DataGrid` and virtualized tables (planned for v0.5, once `ScrollView` and `TextBox` are in place).

---

## 14. Roadmap (Milestones)

* **v0.1 — Core Foundation:** CMake library target, DPI-aware Win32 window, thread-safe `IUiDispatcher` (`Application::Post` / `Window::Post`), Direct2D/DirectWrite `IRenderContext` & `ITextMeasurer` (with `D2DERR_RECREATE_TARGET` handling), `Widget` base class, `VBox`/`HBox` flex layout, `Theme` (Dark/Light), `Label`, `Button`, headless unit tests, and `examples/hello_world`.
* **v0.2 — Input, Focus & Basic Controls:** Focus management, Tab navigation, `Checkbox`, `Slider`, `ScrollView`, and `Splitter`.
* **v0.3 — Architecture & Async (MVC / MVVM / Coroutines):** `Observable<T>`, `Command`, `AsyncCommand`, `BindingScope`, C++20 `Task<T>` + `ResumeOnUiThread()` / `RunAsync()` with `std::stop_token` cancellation, and `examples/mvvm_counter`.
* **v0.4 — Text Editing & Unclipped Popups:** `TextBox` (caret, selection, clipboard via `ITextLayout` hit-testing), `ComboBox`, tooltips, and context menus via unclipped `WS_POPUP` windows with monitor-edge clamping.
* **v0.5 — DataGrid & CRUD:** `DataGrid` (virtualized visible-row rendering, `IDataGridModel`, inline cell editing, column sorting/resizing, and CRUD callbacks) and `examples/data_grid_crud`.
* **v0.6 — Advanced Layouts & Styling:** `Grid` layout, pluggable surface painter abstraction (replaced by `ISurfacePainter` in v1.0), per-widget `std::optional` style overrides, and external JSON/TOML theme files with hot-reload.
* **v0.7 — Custom 2D Canvas & Concurrency Demo:** `Canvas` widget (`on_paint`, `on_mouse_*` callbacks with automatic clipping), extended `IRenderContext` vector primitives (`FillEllipse`, `StrokeEllipse`, `DrawPolyline`), and a multi-threaded graphical Dining Philosophers example (`examples/dining_philosophers`) exercising `std::jthread`, `std::stop_token`, and `Window::Post()`.
* **v0.8 — Desktop Shell Controls & Polish:** Reusable `ScrollbarController` with interactive `DataGrid` thumb drag, track page-scroll, and `PageUp`/`PageDown`/`Home`/`End` navigation; `TextOverflow` (`kWrap`/`kClip`/`kEllipsis`) single-line ellipsis trimming in DirectWrite; `MenuBar` (with richer `MenuItem` separators, checkable/disabled items, shortcuts, and hover-switching); `TabControl`; `Application::ExecutableDir()` / `ResolveResourcePath()`; and `examples/menus_and_tabs`.
* **v0.9 — Desktop Essentials & Reliability:** Fix `ContextMenu`/`MenuBar` deferred action lifetime (Issue #6), native system dialogs (`MessageBox`, `FileDialog` Open/Save/Folder via `IPlatformFactory`), UI-thread `Window::SetTimer`/`KillTimer`, global keyboard shortcuts (`Window::AddShortcut`), automatic Windows 11 Dark Title Bar (`DWMWA_USE_IMMERSIVE_DARK_MODE`), `ProgressBar`, `RadioButton`, `Tooltip`, and `examples/desktop_essentials`.
* **v1.0 — Rich Media, Trees, Editor Controls & Modal Dialogs:**
  * 2D rendering upgrades: `Transform2D` with unified `PushTransform`/`PopTransform` stack, `LineStyle::kDashed`, `FillPolygon`, bitmap/pixelbuffer APIs (`BitmapHandle`, `PixelFormat`, `BitmapInterpolation`, `CreateBitmap`/`UpdateBitmap`/`UpdateBitmapRegion`/`DestroyBitmap`/`DrawBitmap`) with CPU shadow-buffer device-lost recovery, WIC `ImageData`/`LoadImageFromFile`, and `ImageView` widget.
  * Input & windowing upgrades: `CursorType::kCrosshair`/`kMove`, `MouseEvent::click_count` (double-click via `CS_DBLCLKS`), `Widget::WantsTextInput()`/`OnKeyUp()`, focusable `Canvas` with `on_key_down`/`on_key_up`/`on_cursor_at`, `ShortcutScope` (`kGlobal` vs `kWhenNotEditingText`), `Window::SetMinSize`, `Maximize`/`Minimize`/`Restore`/`IsMaximized`, `SetAcceptFileDrop`/`on_files_dropped` (`WM_DROPFILES`), and `IPlatformFactory::RunModalLoop`.
  * Editor widgets & dialogs: collapsible `Splitter` (hides handle and gives visible pane 100% bounds while preserving `ratio_`, with automatic per-pane clipping), opt-in `Widget::SetClipChildren(bool)`, deferred popup teardown/callback safety for `ComboBox` and `ColorPicker`, pure header-only `TabBar`, `ToggleButton`, virtualized `TreeView` backed by `ITreeModel` (zero per-node widgets), unclipped `WS_POPUP` `ColorPicker` (presets + RGB(A) sliders), custom modal `Dialog::ShowModal(Window& owner)` / `EndDialog`, and `examples/editor_workbench`.
  * Surface styling architecture: `Theme::SurfaceTokens` (`surface_gloss`, `surface_gradient`, `shadow_alpha`, `shadow_offset_y`, `border_width`, all defaulting to flat `0.0f` / `1.0f`), `IRenderContext::FillRoundedRectGradient` (`ID2D1LinearGradientBrush`), and a single slim `ISurfacePainter` (`PaintControl` with `ControlVariant`, `PaintCard`, `PaintBarFill`) replacing `IStylePainter` across `Button`, `Label`, `ToggleButton`, `ComboBox`, `ColorPicker`, `TextBox`, `ProgressBar`, `Slider`, `TabBar`, and `TabControl`.
  * *Conscious non-goal:* Undo/Redo history stacks remain in application code (e.g., built on `cppaint::Command`) rather than being baked into the GUI library.
* **v1.1 — Multi-line TextArea & Sortable Wide Data Tables:**
  * Generalized `ScrollbarController` (`ScrollOrientation::{kVertical, kHorizontal}`) and `Widget::WantsTabInput()` (`Ctrl+Tab` always cycles focus).
  * Multi-line `TextArea` control: virtualized visible-line rendering, vertical and horizontal scrolling, caret navigation, multi-line mouse/keyboard selection and clipboard (`Ctrl+A`/`C`/`X`/`V`), `Enter`/`Backspace`/`Delete`/`Tab` indentation (`Shift+Tab` unindent), `WantsTextInput()` / `WantsTabInput()`, optional line-number gutter, read-only mode (for live scrollable logs), and a pluggable `ISyntaxHighlighter` interface (OCP — keeping language-specific syntax coloring outside `cppaint`).
  * Horizontal scrolling in `DataGrid` (`SetScrollX`/`ScrollX`/`MaxScrollX`, `Shift+MouseWheel`, coordinated vertical/horizontal scrollbars) for wide tables (e.g., `pandas.DataFrame` datasets with many columns).
  * `DataGrid` column header sorting (UI + callbacks, keeping actual data sorting in the app/model for SRP): `SortDirection` (`kAscending`/`kDescending`), `SortSpec { size_t column; SortDirection direction; }`, `on_header_click(size_t col, bool additive)` (`additive = event.ctrl`, fired on left-click on `sortable` headers outside the resize divider without clearing row selection), `SetSortIndicator(std::optional<size_t> col, SortDirection)` convenience helper, `SetSortIndicators(std::vector<SortSpec>)` / `SortIndicators()` for multi-column priority (`1`, `2`, ... badge shown when >1 column is active), hover highlight + `CursorType::kHand`, vector `▲`/`▼` indicators via `FillPolygon`, read-only header hit-test / column width access (`HitTestHeader` / `ColumnWidth`), and `examples/code_and_table`.