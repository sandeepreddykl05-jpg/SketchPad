#pragma once
#include <memory>

#include "sketchcore/Scene.hpp"
#include "sketchpad/Command.hpp"

namespace sketchpad {

// Adds a shape. While the command is undone, it owns the shape again.
class AddShapeCommand final : public Command {
public:
    AddShapeCommand(sketchcore::Scene& scene, std::unique_ptr<sketchcore::Shape> shape);
    void execute() override;
    void undo() override;
    std::string description() const override;
    sketchcore::ShapeId id() const { return id_; }  // valid after the first execute()

private:
    sketchcore::Scene& scene_;
    std::unique_ptr<sketchcore::Shape> held_;
    std::string name_;
    sketchcore::ShapeId id_ = 0;
    std::size_t index_ = 0;
};

// Removes a shape and keeps it (and its z-position) so undo restores it exactly.
class RemoveShapeCommand final : public Command {
public:
    RemoveShapeCommand(sketchcore::Scene& scene, sketchcore::ShapeId id) : scene_(scene), id_(id) {}
    void execute() override;
    void undo() override;
    std::string description() const override { return "Delete " + name_; }

private:
    sketchcore::Scene& scene_;
    sketchcore::ShapeId id_;
    std::unique_ptr<sketchcore::Shape> held_;
    std::string name_ = "shape";
    std::size_t index_ = 0;
};

// Applies an affine transform (move/rotate/scale). Undo restores a saved copy of the
// original shape, so repeated undo/redo never accumulates floating-point drift.
class TransformShapeCommand final : public Command {
public:
    TransformShapeCommand(sketchcore::Scene& scene, sketchcore::ShapeId id, sketchcore::Matrix3 m,
                          std::string label = "Transform")
        : scene_(scene), id_(id), matrix_(m), label_(std::move(label)) {}
    void execute() override;
    void undo() override;
    std::string description() const override { return label_ + " " + name_; }

private:
    sketchcore::Scene& scene_;
    sketchcore::ShapeId id_;
    sketchcore::Matrix3 matrix_;
    std::string label_;
    std::string name_ = "shape";
    std::unique_ptr<sketchcore::Shape> before_;
};

}  // namespace sketchpad
