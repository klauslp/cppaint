# cppaint

**cppaint** (`v1.1.0`) is a lightweight, modern C++20 custom-drawn GUI framework for Windows (Win32, Direct2D, DirectWrite, WIC). It combines zero external runtime dependencies and a [Ultimate++ (U++)](https://www.ultimatepp.org/)-inspired non-owning widget tree with explicit platform and rendering interfaces (`IPlatformFactory`, `IPlatformWindow`, `IRenderContext`, `ITextMeasurer`) for headless unit testing and future cross-platform backends.

## Screenshots

| Dining Philosophers (2D `Canvas` + 5 Threads) | Desktop Essentials (`MenuBar`, Dark Title Bar, Dialogs) |
| :---: | :---: |
| ![Dining Philosophers](doc/screenshots/dining_philosophers.png) | ![Desktop Essentials](doc/screenshots/desktop_essentials.png) |
| **Controls Showcase (`Splitter`, `ScrollView`, `Slider`, `ProgressBar`)** | **DataGrid CRUD (Virtualized Table + Inline Editing)** |
| ![Controls Showcase](doc/screenshots/controls_showcase.png) | ![DataGrid CRUD](doc/screenshots/data_grid_crud.png) |

| Grid & Surface Styling (`.theme` `SurfaceTokens` + `ISurfacePainter`) |
| :---: |
| ![Grid & Surface Styling](doc/screenshots/grid_and_styling.png) |

## Highlights

* **Zero external runtime dependencies:** Built purely on C++20 and native Windows APIs (`d2d1`, `dwrite`, `dwmapi`, `windowscodecs`, `shell32`, `user32`, `gdi32`, `ole32`).
* **Non-owning widget tree ([Ultimate++ / U++](https://www.ultimatepp.org/)-inspired):** Widgets are plain C++ member variables with RAII teardown — no mandatory `new`/`delete`, smart pointers, or code generators (`moc`).
* **2-pass Measure & Arrange layout engine:** `VBox`, `HBox` (with flex + height-for-width word-wrap), `Grid` (`Fixed`/`Auto`/`Star` tracks & spans), `ScrollView`, and collapsible `Splitter`.
* **Rich built-in controls:** `Label`, `Button`, `ToggleButton`, `Checkbox`, `RadioButton`, `ProgressBar`, `Slider`, `TextBox` (selection + clipboard), virtualized multi-line `TextArea` (line numbers, read-only log mode, pluggable `ISyntaxHighlighter`), unclipped `WS_POPUP` `ComboBox`, `ColorPicker`, `ContextMenu`, `MenuBar` & hover `Tooltip`, `TabBar`, `TabControl`, virtualized `TreeView` & sortable/horizontally scrollable CRUD `DataGrid` (with `Ctrl+Click` multi-column priority), `ImageView` (WIC PNG/JPEG/BMP/GIF/TIFF), and 2D vector/bitmap `Canvas`.
* **2D rendering & media:** Affine `Transform2D` stack, dashed strokes, `FillPolygon`, GPU bitmap/pixelbuffer APIs (`CreateBitmap`/`UpdateBitmap`/`UpdateBitmapRegion`/`DrawBitmap`) with nearest-neighbor or linear filtering and automatic `D2DERR_RECREATE_TARGET` shadow-buffer recovery.
* **Desktop & editor essentials:** Native `MessageBox` & `FileDialog` (Open/Save/Folder), custom modal `Dialog::ShowModal`, UI-thread `SetInterval`/`SetTimeout` timers, focus-safe `AddShortcut` (`ShortcutScope`), file drag-and-drop (`WM_DROPFILES`), window min-size/maximize/minimize controls, and automatic Windows 11 Dark Title Bar.
* **MVC / MVVM & Async ready:** UI-independent `Observable<T>`, `Command`, `AsyncCommand`, RAII `BindingScope`, thread-safe `Window::Post()`, `Window::RunAsync()`, and C++20 `co_await window.ResumeOnUiThread()`.
* **Pluggable styling & theming:** Built-in Dark/Light themes, external TOML-style theme loading (`Theme::LoadFromFile`) with `SurfaceTokens` (`surface_gloss`, `surface_gradient`, `shadow_alpha`, `border_width`), per-widget `StyleOverride`, and swappable `ISurfacePainter`.
* **DPI-aware & 0% CPU idle:** Per-Monitor V2 DPI in `float` DIPs, built-in default window icon, and zero-console GUI helper (`cppaint_configure_gui_target`).

## Quick Start

```cpp
#include <string>

#include "cppaint/core/application.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/window.hpp"

class MainWindow : public cppaint::Window {
 public:
  MainWindow() {
    SetTitle("cppaint — Hello World");
    SetSize({400.0f, 180.0f});
    SetTheme(cppaint::Theme::Dark());

    label_.SetText("Clicks: 0");
    button_.SetText("Click Me");
    button_.on_click = [this]() {
      label_.SetText("Clicks: " + std::to_string(++clicks_));
    };

    root_.SetPadding({16.0f, 16.0f, 16.0f, 16.0f});
    root_.SetSpacing(12.0f);
    root_.Add(label_, {.flex = 1.0f, .align = cppaint::Alignment::kCenter});
    root_.Add(button_);
    SetRoot(&root_);
  }

 private:
  int clicks_ = 0;

  // Non-owning member widgets: children automatically detach from their parent
  // in ~Widget() (declaring containers before children keeps teardown order
  // natural, though any member declaration order is RAII-safe).
  cppaint::VBox root_;
  cppaint::Label label_;
  cppaint::Button button_;
};

int main() {
  cppaint::Application app;
  MainWindow window;
  window.Show();
  return app.Run();
}
```

## Using cppaint in Your Project

### Option 1: CMake `FetchContent` (Fastest way to try it)

```cmake
include(FetchContent)
FetchContent_Declare(cppaint
  GIT_REPOSITORY https://github.com/klauslp/cppaint.git
  GIT_TAG v1.1.0
)
FetchContent_MakeAvailable(cppaint)

add_executable(my_app src/main.cpp)
target_link_libraries(my_app PRIVATE cppaint::cppaint)
cppaint_configure_gui_target(my_app)  # Hides Windows console window while keeping int main()
```

*(You can also vendor the repo and use `add_subdirectory(cppaint)` — examples and tests are disabled automatically when `cppaint` is not the top-level CMake project.)*

### Option 2: Local `cmake --install` + `find_package`

`cppaint` installs Release and Debug libraries into separate per-configuration folders (`lib/Release/cppaint.lib` and `lib/Debug/cppaint.lib`), so both configurations safely coexist in the same prefix without CRT mismatches:

```powershell
cmake --preset windows-vs-release
cmake --build --preset windows-vs-release --target cppaint
cmake --install build/windows-vs-release --config Release --prefix C:/deps/cppaint

cmake --build --preset windows-vs-debug --target cppaint
cmake --install build/windows-vs-debug --config Debug --prefix C:/deps/cppaint
```

Then in your consumer `CMakeLists.txt` (configure with `-DCMAKE_PREFIX_PATH="C:/deps/cppaint"`):

```cmake
find_package(cppaint CONFIG REQUIRED)

add_executable(my_app src/main.cpp)
target_link_libraries(my_app PRIVATE cppaint::cppaint)
cppaint_configure_gui_target(my_app)
```

## Documentation

* **[API Reference (Developer & AI Agent Guide)](doc/api_reference.md)** — Complete public API reference usable without reading `src/`.
* **[Technical Specification](doc/cppaint_spec.md)** — Architecture, design philosophy, and roadmap.
* **[Examples](examples/README.md)** — 11 runnable examples covering every milestone (`hello_world`, `controls_showcase`, `mvvm_counter`, `text_and_popups`, `data_grid_crud`, `grid_and_styling`, `dining_philosophers`, `menus_and_tabs`, `desktop_essentials`, `editor_workbench`, `code_and_table`).

## Upgrading from v0.9.0 to v1.0.0

`v1.0.0` includes breaking API changes to keep the core interfaces clean before freezing `v1.x`:

* **Painter abstraction unified (`IStylePainter` → `ISurfacePainter`):** `IStylePainter`, `DefaultStylePainter`, and `Window::SetStylePainter()` / `StylePainter()` have been replaced by the slim, widget-agnostic `ISurfacePainter` (`PaintControl`, `PaintCard`, `PaintBarFill`), `DefaultSurfacePainter`, and `Window::SetSurfacePainter()` / `SurfacePainter()`, driven by `Theme::SurfaceTokens` (`surface_gloss`, `surface_gradient`, `shadow_alpha`, `shadow_offset_y`, `border_width`). Most glossy/elevated themes can now be defined purely in `.theme` files without custom painter C++ code.
* **Custom backend / mock implementers:** `IRenderContext` added `FillRoundedRectGradient`, `FillPolygon`, `LineStyle`, `PushTransform`/`PopTransform`, and bitmap lifecycle methods; `IPlatformWindow`, `IWindowEventSink`, and `IPlatformFactory` added `OnKeyUp`, `OnFilesDropped`, `SetMinSize`, `Maximize`/`Minimize`/`Restore`/`IsMaximized`, `SetEnabled`, `SetAcceptFileDrop`, and `RunModalLoop`.

## Platform Support & Known Limitations

* **Tested on:** Windows 11 (x64, Visual Studio 2022 / MSVC, CMake 3.25+, C++20).
* **Supported OS:** Windows 10 (version 1703+ for Per-Monitor V2 DPI; version 2004+ for automatic Dark Title Bar) and Windows 11. Windows 7 / 8 are not supported.
* **Known Limitations (v1.1.0):**
  * **Windows-only backend** at present (Linux/macOS backends are not yet implemented, though OS/GPU calls are isolated behind abstract interfaces).
  * **No Windows UI Automation (UIA)** / screen-reader accessibility support yet.
  * **No advanced IME / Text Services Framework** (CJK composition / emoji picker).
  * **No foreign child `HWND` hosting** (e.g., embedded WebView2 or native 3D child viewports).

## Building & Running Tests

```powershell
cmake --preset windows-vs-debug
cmake --build --preset windows-vs-debug
ctest --test-dir build/windows-vs-debug -C Debug --output-on-failure
```

## Credits & Development Notes

* **Inspiration:** The non-owning, member-variable widget tree model is inspired by the [Ultimate++ (U++)](https://www.ultimatepp.org/) C++ GUI framework.
* **Spec-Driven & AI-Assisted Development:** This project was built using a specification-driven workflow ([`doc/cppaint_spec.md`](doc/cppaint_spec.md)) where architecture, design trade-offs, requirements, and real-world testing were directed by the author, and the C++ implementation, unit tests, and documentation were written with AI assistance. Every milestone is verified by automated headless unit tests (`ctest`) and validated in standalone consumer applications.

## License

`cppaint` is licensed under the [MIT License](LICENSE). Commercial and private use, modification, and distribution are permitted with attribution.
