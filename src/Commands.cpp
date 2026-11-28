#include "sketchpad/Commands.hpp"

namespace sketchpad {

using sketchcore::Shape;

// ---- AddShapeCommand ----
AddShapeCommand::AddShapeCommand(sketchcore::Scene& scene, std::unique_ptr<Shape> shape)
    : scene_(scene), held_(std::move(shape)) {
    if (!held_) throw std::invalid_argument("AddShapeCommand: null shape");
    name_ = held_->name();
}

void AddShapeCommand::execute() {
    if (id_ == 0)
        id_ = scene_.add(std::move(held_));                 // first execution
    else
        scene_.insertAt(index_, id_, std::move(held_));     // redo: same id, same z-position
}

void AddShapeCommand::undo() { held_ = scene_.remove(id_, &index_); }

std::string AddShapeCommand::description() const { return "Add " + name_; }

// ---- RemoveShapeCommand ----
void RemoveShapeCommand::execute() {
    held_ = scene_.remove(id_, &index_);  // throws std::out_of_range if id is unknown
    name_ = held_->name();
}

void RemoveShapeCommand::undo() { scene_.insertAt(index_, id_, std::move(held_)); }

// ---- TransformShapeCommand ----
void TransformShapeCommand::execute() {
    Shape* shape = scene_.find(id_);
    if (!shape) throw std::out_of_range("TransformShapeCommand: unknown shape id");
    name_ = shape->name();
    before_ = shape->clone();
    shape->transform(matrix_);
}

void TransformShapeCommand::undo() { scene_.replace(id_, std::move(before_)); }

}  // namespace sketchpad
