#include "sketchpad/Document.hpp"

#include "sketchpad/Commands.hpp"

namespace sketchpad {

sketchcore::ShapeId Document::addShape(std::unique_ptr<sketchcore::Shape> shape) {
    auto cmd = std::make_unique<AddShapeCommand>(scene_, std::move(shape));
    const AddShapeCommand* raw = cmd.get();  // non-owning; the stack owns the command
    history_.execute(std::move(cmd));
    return raw->id();
}

void Document::removeShape(sketchcore::ShapeId id) {
    history_.execute(std::make_unique<RemoveShapeCommand>(scene_, id));
}

void Document::transformShape(sketchcore::ShapeId id, const sketchcore::Matrix3& m, const std::string& label) {
    history_.execute(std::make_unique<TransformShapeCommand>(scene_, id, m, label));
}

void Document::moveShape(sketchcore::ShapeId id, sketchcore::Vec2 delta) {
    transformShape(id, sketchcore::Matrix3::translation(delta.x, delta.y), "Move");
}

void Document::replaceScene(sketchcore::Scene scene) {
    history_.clear();  // commands reference shapes of the old scene
    scene_ = std::move(scene);
}

}  // namespace sketchpad
