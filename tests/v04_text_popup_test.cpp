#include <string>

#include "cppaint/core/binding.hpp"
#include "cppaint/core/events.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/combo_box.hpp"
#include "cppaint/widgets/context_menu.hpp"
#include "cppaint/widgets/text_box.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

CPPAINT_TEST(TextBoxTypingSelectionAndClipboard) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({300.0f, 100.0f});

  cppaint::VBox root;
  cppaint::TextBox tb;
  std::string last_text;
  tb.on_text_changed = [&](std::string_view sv) { last_text = std::string(sv); };

  root.Add(tb);
  window.SetRoot(&root);
  window.OnPaint();

  // Cursor over TextBox should be I-beam.
  window.OnMouseMove({.position = {20.0f, 12.0f}});
  CPPAINT_EXPECT_EQ(factory.last_created->last_cursor,
                    cppaint::CursorType::kIBeam);

  // Focus and type "Hello".
  window.SetFocus(&tb);
  for (char c : std::string("Hello")) {
    window.OnTextInput({.codepoint = static_cast<uint32_t>(c)});
  }
  CPPAINT_EXPECT_EQ(tb.Text(), "Hello");
  CPPAINT_EXPECT_EQ(last_text, "Hello");

  // Backspace removes 'o'.
  window.OnKeyDown({.key_code = cppaint::key_code::kBackspace});
  CPPAINT_EXPECT_EQ(tb.Text(), "Hell");

  // Ctrl+A, Ctrl+C, End, Ctrl+V duplicates "Hell" -> "HellHell".
  window.OnKeyDown({.key_code = 'A', .ctrl = true});
  CPPAINT_EXPECT_EQ(tb.SelectedText(), "Hell");

  window.OnKeyDown({.key_code = 'C', .ctrl = true});
  CPPAINT_EXPECT_EQ(factory.last_created->clipboard_text, "Hell");

  window.OnKeyDown({.key_code = cppaint::key_code::kEnd});
  window.OnKeyDown({.key_code = 'V', .ctrl = true});
  CPPAINT_EXPECT_EQ(tb.Text(), "HellHell");

  // Shift+Left selects last char, Ctrl+X cuts it.
  window.OnKeyDown({.key_code = cppaint::key_code::kLeft, .shift = true});
  window.OnKeyDown({.key_code = 'X', .ctrl = true});
  CPPAINT_EXPECT_EQ(tb.Text(), "HellHel");
  CPPAINT_EXPECT_EQ(factory.last_created->clipboard_text, "l");
}

CPPAINT_TEST(TextBoxTwoWayBindingWithObservable) {
  cppaint::Observable<std::string> name("Alice");
  cppaint::TextBox tb;
  cppaint::BindingScope bindings;
  bindings.BindValue(tb, name);

  CPPAINT_EXPECT_EQ(tb.Text(), "Alice");

  name.Set("Bob");
  CPPAINT_EXPECT_EQ(tb.Text(), "Bob");

  tb.OnTextInput({.codepoint = '!'});
  CPPAINT_EXPECT_EQ(name.Get(), "Bob!");
}

CPPAINT_TEST(ComboBoxOpensUnclippedPopupAndNavigates) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({300.0f, 120.0f});

  cppaint::VBox root;
  cppaint::ComboBox combo;
  combo.SetItems({"Alpha", "Beta", "Gamma"});
  size_t picked = 999;
  combo.on_selection_changed = [&](size_t idx) { picked = idx; };

  root.Add(combo);
  window.SetRoot(&root);
  window.OnPaint();

  // Click opens popup anchored in screen coordinates.
  window.OnMouseDown(
      {.position = {20.0f, 12.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_TRUE(combo.IsPopupOpen());
  CPPAINT_EXPECT_TRUE(factory.last_popup != nullptr);
  CPPAINT_EXPECT_TRUE(factory.last_popup->is_popup);
  CPPAINT_EXPECT_TRUE(factory.last_popup->visible);
  // Screen origin in MockPlatformWindow is (100, 50).
  CPPAINT_EXPECT_NEAR(factory.last_popup->last_popup_anchor.x, 100.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(factory.last_popup->last_popup_anchor.y, 50.0f, 0.1f);

  // Escape closes popup.
  window.OnKeyDown({.key_code = cppaint::key_code::kEscape});
  CPPAINT_EXPECT_TRUE(!combo.IsPopupOpen());

  // Down arrow selects item 0, then item 1.
  window.OnKeyDown({.key_code = cppaint::key_code::kDown});
  CPPAINT_EXPECT_EQ(picked, 0u);
  CPPAINT_EXPECT_EQ(combo.SelectedText(), "Alpha");

  window.OnKeyDown({.key_code = cppaint::key_code::kDown});
  CPPAINT_EXPECT_EQ(picked, 1u);
  CPPAINT_EXPECT_EQ(combo.SelectedText(), "Beta");
}

CPPAINT_TEST(ContextMenuOpensPopupAndClosesOnOwnerClick) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({300.0f, 200.0f});

  cppaint::ContextMenu menu;
  menu.AddItem("Copy", []() {});
  menu.AddItem("Paste", []() {});

  menu.ShowAt(window, {40.0f, 60.0f});
  CPPAINT_EXPECT_TRUE(menu.IsOpen());
  CPPAINT_EXPECT_TRUE(factory.last_popup != nullptr);
  CPPAINT_EXPECT_NEAR(factory.last_popup->last_popup_anchor.x, 140.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(factory.last_popup->last_popup_anchor.y, 110.0f, 0.1f);

  // Clicking in owner window auto-dismisses the context menu.
  window.OnMouseDown(
      {.position = {10.0f, 10.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_TRUE(!menu.IsOpen());
}
