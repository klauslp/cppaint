#include "cppaint/layout/box_layout.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

CPPAINT_TEST(WidgetTreeReverseDestructionSafe) {
  // Case 1: Child declared BEFORE parent -> parent destroyed first.
  {
    cppaint::Label child("Hello");
    cppaint::VBox parent;
    parent.Add(child);
    CPPAINT_EXPECT_EQ(child.Parent(), &parent);
  }

  // Case 2: Parent declared BEFORE child -> child destroyed first.
  {
    cppaint::VBox parent;
    cppaint::Label child("World");
    parent.Add(child);
    CPPAINT_EXPECT_EQ(child.Parent(), &parent);
  }
}

CPPAINT_TEST(WidgetDestructionDetachesFromBoxLayout) {
  cppaint::VBox box;
  cppaint::Label first("First");
  box.Add(first);
  {
    cppaint::Label transient("Transient");
    box.Add(transient);
    CPPAINT_EXPECT_EQ(box.FirstChild(), &first);
    CPPAINT_EXPECT_EQ(box.LastChild(), &transient);
  }
  CPPAINT_EXPECT_EQ(box.FirstChild(), &first);
  CPPAINT_EXPECT_EQ(box.LastChild(), &first);
  CPPAINT_EXPECT_EQ(first.NextSibling(), nullptr);
}

CPPAINT_TEST(LocalToWindowAccumulatesParentOffsets) {
  cppaint::VBox outer;
  cppaint::HBox inner;
  cppaint::Button btn("OK");

  outer.Arrange({10.0f, 20.0f, 300.0f, 200.0f});
  outer.Add(inner);
  inner.Arrange({15.0f, 25.0f, 200.0f, 100.0f});
  inner.Add(btn);
  btn.Arrange({5.0f, 10.0f, 80.0f, 30.0f});

  const cppaint::Point pt = btn.LocalToWindow({2.0f, 3.0f});
  CPPAINT_EXPECT_NEAR(pt.x, 32.0f, 0.01f);
  CPPAINT_EXPECT_NEAR(pt.y, 58.0f, 0.01f);
}
