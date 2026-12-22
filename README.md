# cppaint

**cppaint** is a lightweight, modern C++20 custom-drawn GUI framework for Windows (Win32, Direct2D, DirectWrite), built with zero external runtime dependencies, a U++-inspired non-owning widget model, and strict SOLID boundaries for headless unit testing and future cross-platform backends.

## Screenshots

| Dining Philosophers (2D `Canvas` + 5 Threads) | Desktop Essentials (`MenuBar`, Dark Title Bar, Dialogs) |
| :---: | :---: |
| ![Dining Philosophers](doc/screenshots/dining_philosophers.png) | ![Desktop Essentials](doc/screenshots/desktop_essentials.png) |
| **Controls Showcase (`Splitter`, `ScrollView`, `Slider`, `ProgressBar`)** | **DataGrid CRUD (Virtualized Table + Inline Editing)** |
| ![Controls Showcase](doc/screenshots/controls_showcase.png) | ![DataGrid CRUD](doc/screenshots/data_grid_crud.png) |

## Highlights

* **Zero external runtime dependencies:** Built purely on C++20 and native Windows APIs (`d2d1`, `dwrite`, `dwmapi`, `user32`, `gdi32`, `ole32`).
* **Non-owning widget tree ([Ultimate++ / U++](https://www.ultimatepp.org/)-inspired):** Widgets are plain C++ member variables with RAII teardown — no mandatory `new`/`delete`, smart pointers, or code generators (`moc`).
* **2-pass Measure & Arrange layout engine:** `VBox`, `HBox` (with flex + height-for-width word-wrap), `Grid` (`Fixed`/`Auto`/`Star` tracks & spans), `ScrollView`, and `Splitter`.
* **Rich built-in controls:** `Label`, `Button`, `Checkbox`, `RadioButton`, `ProgressBar`, `Slider`, `TextBox` (selection + clipboard), unclipped `WS_POPUP` `ComboBox`, `ContextMenu`, `MenuBar` & hover `Tooltip`, `TabControl`, virtualized CRUD `DataGrid`, and 2D vector `Canvas`.
* **Desktop essentials:** Native `MessageBox` & `FileDialog` (Open/Save/Folder), UI-thread `SetInterval`/`SetTimeout` timers, global `AddShortcut` accelerators, and automatic Windows 11 Dark Title Bar.
* **MVC / MVVM & Async ready:** UI-independent `Observable<T>`, `Command`, `AsyncCommand`, RAII `BindingScope`, thread-safe `Window::Post()`, `Window::RunAsync()`, and C++20 `co_await window.ResumeOnUiThread()`.
* **Pluggable styling & theming:** Built-in Dark/Light themes, external TOML-style theme loading (`Theme::LoadFromFile`), per-widget `StyleOverride`, and swappable `IStylePainter`.
* **DPI-aware & 0% CPU idle:** Per-Monitor V2 DPI in `float` DIPs, built-in default window icon, and zero-console GUI helper (`cppaint_configure_gui_target`).

## Quick Start

```cpp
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

## Documentation

* **[API Reference (Developer & AI Agent Guide)](doc/api_reference.md)** — Complete public API reference usable without reading `src/`.
* **[Technical Specification](doc/cppaint_spec.md)** — Architecture, design philosophy, and roadmap.
* **[Examples](examples/README.md)** — 9 runnable examples covering every milestone (`hello_world`, `controls_showcase`, `mvvm_counter`, `text_and_popups`, `data_grid_crud`, `grid_and_styling`, `dining_philosophers`, `menus_and_tabs`, `desktop_essentials`).

## Platform Support & Requirements

* **Tested on:** Windows 11 (x64, Visual Studio 2022 / MSVC, CMake 3.25+, C++20).
* **Supported OS:** Windows 10 (version 1703+ for Per-Monitor V2 DPI; version 2004+ for automatic Dark Title Bar) and Windows 11. Windows 7 / 8 are not supported.
* **Future backends:** All OS and GPU calls sit behind abstract interfaces (`IPlatformFactory`, `IPlatformWindow`, `IRenderContext`, `ITextMeasurer`) to allow future Linux/macOS backends without changing core or widget code.

## Building & Testing (Windows / MSVC)

```powershell
cmake --preset windows-vs-debug
cmake --build --preset windows-vs-debug
ctest --test-dir build/windows-vs-debug -C Debug --output-on-failure
```

## Installing & Using in Another Project

Install `cppaint` (headers, static library, CMake config, docs, and examples) to a local prefix:

```powershell
cmake --preset windows-vs-release
cmake --build --preset windows-vs-release --target cppaint
cmake --install build/windows-vs-release --config Release --prefix C:/cplusplus/libraries/cppaint/v0.9.0
cmake --build --preset windows-vs-debug --target cppaint
cmake --install build/windows-vs-debug --config Debug --prefix C:/cplusplus/libraries/cppaint/v0.9.0
```

Then consume it in any CMake project:

```cmake
find_package(cppaint CONFIG REQUIRED)

add_executable(my_app src/main.cpp)
target_link_libraries(my_app PRIVATE cppaint::cppaint)
cppaint_configure_gui_target(my_app)  # Hides Windows console window while keeping int main()
```

Configure your consumer project with `-DCMAKE_PREFIX_PATH="C:/cplusplus/libraries/cppaint/v0.9.0"`.

## Credits & Development Notes

* **Inspiration:** The non-owning, member-variable widget tree model is inspired by the [Ultimate++ (U++)](https://www.ultimatepp.org/) C++ GUI framework.
* **Spec-Driven & AI-Assisted Development:** This project was built using a specification-driven workflow ([`doc/cppaint_spec.md`](doc/cppaint_spec.md)) where architecture, design trade-offs, requirements, and real-world testing were directed by the author, and the C++ implementation, unit tests, and documentation were written with AI assistance. Every milestone is verified by automated headless unit tests (`ctest`) and validated in standalone consumer applications.

## License

`cppaint` is licensed under the [MIT License](LICENSE). Commercial and private use, modification, and distribution are permitted with attribution.
