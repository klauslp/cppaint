# cppaint Examples

This directory contains small, self-contained examples designed to help new users learn the **cppaint** API. All examples build cleanly as CMake targets.

## Examples

| Example | Milestone | Demonstrates |
| --- | --- | --- |
| [`hello_world`](hello_world/main.cpp) | v0.1 | U++-style non-owning widget members, `VBox`/`HBox` flex layout, `Label`, `Button`, `std::function` callbacks, and live Dark/Light theme switching. |
| [`controls_showcase`](controls_showcase/main.cpp) | v0.2 | `Splitter`, `ScrollView`, `Checkbox`, `Slider`, and `Tab` / keyboard focus navigation. |
| [`mvvm_counter`](mvvm_counter/main.cpp) | v0.3 | Pure C++ ViewModel with `Observable<T>`, `Command` (`can_execute`), and RAII `BindingScope` injected into a thin View. |
| [`text_and_popups`](text_and_popups/main.cpp) | v0.4 | `TextBox` (caret, selection, clipboard), bottom-anchored unclipped `ComboBox`, and right-click `ContextMenu`. |
| [`data_grid_crud`](data_grid_crud/main.cpp) | v0.5 | `DataGrid` backed by `IDataGridModel`, inline cell editing, and Create/Read/Update/Delete callbacks. |
| [`grid_and_styling`](grid_and_styling/main.cpp) | v0.6 | `Grid` layout (`Fixed`/`Auto`/`Star` tracks & spans), `StyleOverride`, custom `IStylePainter`, and TOML-style theme loading. |
| [`dining_philosophers`](dining_philosophers/main.cpp) | v0.7 | Custom 2D `Canvas` + 5 real worker threads (`std::jthread`, `std::scoped_lock`, `Window::Post`) visualizing Dining Philosophers. |
| [`menus_and_tabs`](menus_and_tabs/main.cpp) | v0.8 | Classic top `MenuBar`, multi-page `TabControl`, 200-row `DataGrid` with draggable scrollbar & ellipsis, and `Application::ExecutableDir()`. |
| [`desktop_essentials`](desktop_essentials/main.cpp) | v0.9 | Automatic Dark Title Bar, native `MessageBox`/`FileDialog`, UI `SetInterval` timer, `ProgressBar`, `RadioButton`, hover `Tooltip`, and global `Ctrl+O`/`Ctrl+R` shortcuts. |
| [`editor_workbench`](editor_workbench/main.cpp) | v1.0 | Mini 2D sprite/rig editor showcasing `TabBar`, collapsible `Splitter`, `TreeView`, `ColorPicker`, `ToggleButton`, `ImageView`/bitmap rendering, `Transform2D`, dashed lines, `FillPolygon`, double-click & drag-and-drop, focus-safe shortcuts, and custom modal `Dialog::ShowModal`. |
| [`code_and_table`](code_and_table/main.cpp) | v1.1 | Multi-line `TextArea` code editor (line numbers, `Tab`/`Shift+Tab`, app-side Python `ISyntaxHighlighter`), read-only scrollable log viewer, and wide 8-column `DataGrid` with horizontal scrolling and `Ctrl+Click` multi-column sorting. |
