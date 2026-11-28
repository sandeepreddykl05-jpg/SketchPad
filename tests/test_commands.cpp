#include <gtest/gtest.h>

#include "sketchcore/SketchCore.hpp"
#include "sketchpad/Document.hpp"

using namespace sketchcore;
using namespace sketchpad;

namespace {
std::unique_ptr<Shape> circle(double x, double r = 1.0) { return std::make_unique<Circle>(Vec2{x, 0}, r); }
}  // namespace

TEST(Document, AddUndoRedo) {
    Document doc;
    const ShapeId id = doc.addShape(circle(0));
    EXPECT_EQ(doc.scene().size(), 1u);
    EXPECT_TRUE(doc.canUndo());
    EXPECT_FALSE(doc.canRedo());

    EXPECT_TRUE(doc.undo());
    EXPECT_EQ(doc.scene().size(), 0u);
    EXPECT_TRUE(doc.canRedo());

    EXPECT_TRUE(doc.redo());
    ASSERT_EQ(doc.scene().size(), 1u);
    EXPECT_EQ(doc.scene().entries()[0].id, id);  // redo restores the *same* id
}

TEST(Document, UndoRedoOnEmptyHistoryReturnFalse) {
    Document doc;
    EXPECT_FALSE(doc.undo());
    EXPECT_FALSE(doc.redo());
    EXPECT_EQ(doc.undoText(), "");
}

TEST(Document, RemoveUndoRestoresShapeAndZOrder) {
    Document doc;
    const ShapeId a = doc.addShape(circle(0));
    const ShapeId b = doc.addShape(circle(10));
    const ShapeId c = doc.addShape(circle(20));
    doc.removeShape(b);
    ASSERT_EQ(doc.scene().size(), 2u);

    doc.undo();
    ASSERT_EQ(doc.scene().size(), 3u);
    EXPECT_EQ(doc.scene().entries()[0].id, a);
    EXPECT_EQ(doc.scene().entries()[1].id, b);
    EXPECT_EQ(doc.scene().entries()[2].id, c);
    EXPECT_TRUE(doc.scene().find(b)->contains({10, 0}));
}

TEST(Document, RemoveUnknownIdThrowsAndRecordsNothing) {
    Document doc;
    EXPECT_THROW(doc.removeShape(123), std::out_of_range);
    EXPECT_FALSE(doc.canUndo());
}

TEST(Document, MoveUndoRestoresExactCoordinates) {
    Document doc;
    const ShapeId id = doc.addShape(std::make_unique<Line>(Vec2{0.1, 0.2}, Vec2{0.3, 0.7}));
    doc.moveShape(id, {1.1, -2.3});
    const auto* l = doc.scene().find(id);
    EXPECT_TRUE(l->boundingBox().min.approxEquals({1.2, -2.1}));

    doc.undo();
    const auto* restored = static_cast<const Line*>(doc.scene().find(id));
    EXPECT_EQ(restored->a().x, 0.1);  // bit-exact, no floating-point drift
    EXPECT_EQ(restored->a().y, 0.2);
    EXPECT_EQ(restored->b().x, 0.3);
    EXPECT_EQ(restored->b().y, 0.7);
}

TEST(Document, ManyUndoRedoCyclesDoNotDrift) {
    Document doc;
    const ShapeId id = doc.addShape(std::make_unique<Circle>(Vec2{0.1, 0.1}, 0.3));
    doc.transformShape(id, Matrix3::rotation(0.123, {1, 1}) * Matrix3::scaling(1.1, 1.1), "Transform");
    const Vec2 afterFirst = static_cast<const Circle*>(doc.scene().find(id))->center();
    for (int i = 0; i < 500; ++i) { doc.undo(); doc.redo(); }
    const Vec2 afterLoop = static_cast<const Circle*>(doc.scene().find(id))->center();
    EXPECT_EQ(afterFirst.x, afterLoop.x);
    EXPECT_EQ(afterFirst.y, afterLoop.y);
}

TEST(Document, NewEditAfterUndoDiscardsRedoBranch) {
    Document doc;
    doc.addShape(circle(0));
    doc.addShape(circle(1));
    doc.undo();
    EXPECT_TRUE(doc.canRedo());
    doc.addShape(circle(2));
    EXPECT_FALSE(doc.canRedo());
    EXPECT_EQ(doc.scene().size(), 2u);
}

TEST(Document, UndoIsUnlimited) {
    Document doc;
    constexpr int kN = 2000;
    for (int i = 0; i < kN; ++i) doc.addShape(circle(i));
    EXPECT_EQ(doc.history().undoDepth(), static_cast<std::size_t>(kN));
    int undone = 0;
    while (doc.undo()) ++undone;
    EXPECT_EQ(undone, kN);
    EXPECT_EQ(doc.scene().size(), 0u);
    int redone = 0;
    while (doc.redo()) ++redone;
    EXPECT_EQ(redone, kN);
    EXPECT_EQ(doc.scene().size(), static_cast<std::size_t>(kN));
}

TEST(Document, MixedHistoryUnwindsInReverseOrder) {
    Document doc;
    const ShapeId a = doc.addShape(circle(0));
    const ShapeId b = doc.addShape(circle(5));
    doc.moveShape(a, {100, 0});
    doc.removeShape(b);
    // Undo everything, checking each intermediate state.
    doc.undo();  // un-remove b
    EXPECT_TRUE(doc.scene().find(b) != nullptr);
    doc.undo();  // un-move a
    EXPECT_TRUE(doc.scene().find(a)->contains({0, 0}));
    doc.undo();  // un-add b
    EXPECT_TRUE(doc.scene().find(b) == nullptr);
    doc.undo();  // un-add a
    EXPECT_EQ(doc.scene().size(), 0u);
}

TEST(Document, DescriptionsDescribeNextUndoRedo) {
    Document doc;
    const ShapeId id = doc.addShape(circle(0));
    EXPECT_EQ(doc.undoText(), "Add circle");
    doc.moveShape(id, {1, 1});
    EXPECT_EQ(doc.undoText(), "Move circle");
    doc.undo();
    EXPECT_EQ(doc.redoText(), "Move circle");
}

TEST(Document, ReplaceSceneClearsHistory) {
    Document doc;
    doc.addShape(circle(0));
    Scene fresh;
    fresh.emplace<Line>(Vec2{0, 0}, Vec2{1, 1});
    doc.replaceScene(std::move(fresh));
    EXPECT_EQ(doc.scene().size(), 1u);
    EXPECT_FALSE(doc.canUndo());
    EXPECT_FALSE(doc.canRedo());
}

TEST(Document, AddNullShapeThrows) {
    Document doc;
    EXPECT_THROW(doc.addShape(nullptr), std::invalid_argument);
    EXPECT_FALSE(doc.canUndo());
}
