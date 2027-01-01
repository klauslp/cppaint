cmake_minimum_required(VERSION 3.25)
project(cppaint VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CPPAINT_BUILD_EXAMPLES "Build cppaint examples" ${PROJECT_IS_TOP_LEVEL})
option(CPPAINT_BUILD_TESTS "Build cppaint unit tests" ${PROJECT_IS_TOP_LEVEL})

set(CPPAINT_CORE_SOURCES
  src/core/application.cpp
  src/core/style.cpp
  src/core/theme.cpp
  src/layout/box_layout.cpp
  src/layout/grid_layout.cpp
  src/layout/scroll_view.cpp
  src/layout/scrollbar_controller.cpp
  src/layout/splitter.cpp
  src/widgets/widget.cpp
  src/widgets/label.cpp
  src/widgets/button.cpp
  src/widgets/checkbox.cpp
  src/widgets/radio_button.cpp
  src/widgets/progress_bar.cpp
  src/widgets/slider.cpp
  src/widgets/text_area.cpp
  src/widgets/text_box.cpp
  src/widgets/combo_box.cpp
  src/widgets/context_menu.cpp
  src/widgets/menu_bar.cpp
  src/widgets/tab_bar.cpp
  src/widgets/tab_control.cpp
  src/widgets/toggle_button.cpp
  src/widgets/tree_view.cpp
  src/widgets/color_picker.cpp
  src/widgets/image_view.cpp
  src/widgets/data_grid.cpp
  src/widgets/canvas.cpp
  src/widgets/dialog.cpp
  src/widgets/window.cpp
)

set(CPPAINT_PLATFORM_SOURCES)
if(WIN32)
  list(APPEND CPPAINT_PLATFORM_SOURCES
    src/platform/win32/win32_default_icon.cpp
    src/platform/win32/win32_dispatcher.cpp
    src/platform/win32/win32_image_loader.cpp
    src/platform/win32/win32_text_measurer.cpp
    src/platform/win32/win32_render_context.cpp
    src/platform/win32/win32_platform_window.cpp
    src/platform/win32/win32_platform_factory.cpp
  )
endif()

add_library(cppaint STATIC
  ${CPPAINT_CORE_SOURCES}
  ${CPPAINT_PLATFORM_SOURCES}
)

add_library(cppaint::cppaint ALIAS cppaint)

target_include_directories(cppaint
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

if(MSVC)
  target_compile_options(cppaint PRIVATE /W4 /permissive-)
else()
  target_compile_options(cppaint PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
  target_compile_definitions(cppaint PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
  )
  target_link_libraries(cppaint PRIVATE
    d2d1
    dwrite
    dwmapi
    shell32
    windowscodecs
    user32
    gdi32
    ole32
  )
endif()

# Configures an executable target as a native Windows GUI app (no console
# window) while still allowing standard portable `int main()`.
function(cppaint_configure_gui_target target_name)
  if(WIN32)
    set_target_properties(${target_name} PROPERTIES WIN32_EXECUTABLE TRUE)
    if(MSVC)
      target_link_options(${target_name} PRIVATE /ENTRY:mainCRTStartup)
    endif()
  endif()
endfunction()

if(CPPAINT_BUILD_EXAMPLES)
  add_executable(cppaint_hello_world examples/hello_world/main.cpp)
  target_link_libraries(cppaint_hello_world PRIVATE cppaint::cppaint)
  cppaint_configure_gui_target(cppaint_hello_world)

  add_executable(cppaint_controls_showcase examples/controls_showcase/main.cpp)
  target_link_libraries(cppaint_controls_showcase PRIVATE cppaint::cppaint)
  cppaint_configure_gui_target(cppaint_controls_showcase)

  add_executable(cppaint_mvvm_counter examples/mvvm_counter/main.cpp)
  target_link_libraries(cppaint_mvvm_counter PRIVATE cppaint::cppaint)
  cppaint_configure_gui_target(cppaint_mvvm_counter)

  add_executable(cppaint_text_and_popups examples/text_and_popups/main.cpp)
  target_link_libraries(cppaint_text_and_popups PRIVATE cppaint::cppaint)
  cppaint_configure_gui_target(cppaint_text_and_popups)

  add_executable(cppaint_data_grid_crud examples/data_grid_crud/main.cpp)
  target_link_libraries(cppaint_data_grid_crud PRIVATE cppaint::cppaint)
  cppaint_configure_gui_target(cppaint_data_grid_crud)

  add_executable(cppaint_grid_and_styling examples/grid_and_styling/main.cpp)
  target_link_libraries(cppaint_grid_and_styling PRIVATE cppaint::cppaint)
  cppaint_configure_gui_target(cppaint_grid_and_styling)

  add_executable(cppaint_dining_philosophers examples/dining_philosophers/main.cpp)
  target_link_libraries(cppaint_dining_philosophers PRIVATE cppaint::cppaint)
  cppaint_configure_gui_target(cppaint_dining_philosophers)

  add_executable(cppaint_menus_and_tabs examples/menus_and_tabs/main.cpp)
  target_link_libraries(cppaint_menus_and_tabs PRIVATE cppaint::cppaint)
  cppaint_configure_gui_target(cppaint_menus_and_tabs)

  add_executable(cppaint_desktop_essentials examples/desktop_essentials/main.cpp)
  target_link_libraries(cppaint_desktop_essentials PRIVATE cppaint::cppaint)
  cppaint_configure_gui_target(cppaint_desktop_essentials)

  add_executable(cppaint_editor_workbench examples/editor_workbench/main.cpp)
  target_link_libraries(cppaint_editor_workbench PRIVATE cppaint::cppaint)
  cppaint_configure_gui_target(cppaint_editor_workbench)

  add_executable(cppaint_code_and_table examples/code_and_table/main.cpp)
  target_link_libraries(cppaint_code_and_table PRIVATE cppaint::cppaint)
  cppaint_configure_gui_target(cppaint_code_and_table)
endif()

if(CPPAINT_BUILD_TESTS)
  enable_testing()
  add_executable(cppaint_tests
    tests/test_main.cpp
    tests/widget_tree_test.cpp
    tests/box_layout_test.cpp
    tests/window_interaction_test.cpp
    tests/v02_controls_test.cpp
    tests/v03_mvvm_async_test.cpp
    tests/v04_text_popup_test.cpp
    tests/v05_data_grid_test.cpp
    tests/v06_grid_styling_test.cpp
    tests/v07_canvas_test.cpp
    tests/v08_shell_and_fixes_test.cpp
    tests/v09_essentials_test.cpp
    tests/v10_editor_and_media_test.cpp
    tests/v11_textarea_and_datagrid_test.cpp
  )
  target_link_libraries(cppaint_tests PRIVATE cppaint::cppaint)

  # Auto-discover each CPPAINT_TEST(...) for CTest / Test Explorer.
  set(CPPAINT_DISCOVERED_TESTS_FILE
      "${CMAKE_CURRENT_BINARY_DIR}/cppaint_tests_discovered.cmake")
  file(WRITE "${CPPAINT_DISCOVERED_TESTS_FILE}"
       "# Populated on build by tests/discover_tests.cmake\n")
  add_custom_command(
    TARGET cppaint_tests
    POST_BUILD
    COMMAND ${CMAKE_COMMAND}
      -DTEST_EXE=$<TARGET_FILE:cppaint_tests>
      -DOUTPUT_FILE=${CPPAINT_DISCOVERED_TESTS_FILE}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/discover_tests.cmake
    COMMENT "Discovering individual cppaint unit tests for CTest"
  )
  set_property(DIRECTORY APPEND PROPERTY
    TEST_INCLUDE_FILES "${CPPAINT_DISCOVERED_TESTS_FILE}")
endif()

# ---------------------------------------------------------------------------
# Install & CMake package export (enables find_package(cppaint CONFIG))
# ---------------------------------------------------------------------------
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

install(TARGETS cppaint
  EXPORT cppaintTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}/$<CONFIG>
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/$<CONFIG>
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}/$<CONFIG>
)

install(DIRECTORY include/
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(DIRECTORY doc/
  DESTINATION ${CMAKE_INSTALL_DATADIR}/cppaint/docs
)

install(DIRECTORY examples/
  DESTINATION ${CMAKE_INSTALL_DATADIR}/cppaint/examples
)

install(EXPORT cppaintTargets
  FILE cppaintTargets.cmake
  NAMESPACE cppaint::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cppaint
)

configure_package_config_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/cmake/cppaintConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/cppaintConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cppaint
)

write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/cppaintConfigVersion.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion
)

install(FILES
  ${CMAKE_CURRENT_BINARY_DIR}/cppaintConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/cppaintConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cppaint
)
