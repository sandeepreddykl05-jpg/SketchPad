#pragma once
#include "sketchcore/Scene.hpp"
#include "sketchpad/Command.hpp"

namespace sketchpad {

// The model the GUI talks to: a Scene plus its undo/redo history. All edits go
// through commands; the geometry library knows nothing about this layer.
class Document {
public:
    Document() = default;
    // Commands hold a reference to scene_, so a Document must stay put.
    Document(const Document&) = delete;
    Document& operator=(const Document&) = delete;

    const sketchcore::Scene& scene() const { return scene_; }

    sketchcore::ShapeId addShape(std::unique_ptr<sketchcore::Shape> shape);
    void removeShape(sketchcore::ShapeId id);
    void transformShape(sketchcore::ShapeId id, const sketchcore::Matrix3& m, const std::string& label = "Transform");
    void moveShape(sketchcore::ShapeId id, sketchcore::Vec2 delta);

    bool undo() { return history_.undo(); }
    bool redo() { return history_.redo(); }
    bool canUndo() const { return history_.canUndo(); }
    bool canRedo() const { return history_.canRedo(); }
    std::string undoText() const { return history_.undoDescription(); }
    std::string redoText() const { return history_.redoDescription(); }
    const CommandStack& history() const { return history_; }

    // Replaces the contents (File > New / Open). Clears undo history.
    void replaceScene(sketchcore::Scene scene);

private:
    sketchcore::Scene scene_;
    CommandStack history_;
};

}  // namespace sketchpad
