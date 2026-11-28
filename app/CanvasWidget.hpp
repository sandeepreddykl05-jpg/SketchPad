#pragma once
#include <QPointF>
#include <QWidget>
#include <memory>
#include <optional>
#include <vector>

#include "sketchcore/SketchCore.hpp"
#include "sketchpad/Document.hpp"

enum class Tool { Select, Line, Circle, Rectangle, Polygon };

// Drawing surface. Translates mouse input into Document commands; all geometry and
// undo/redo logic lives in SketchCore / sketchpad::Document, not here.
class CanvasWidget : public QWidget {
    Q_OBJECT
public:
    explicit CanvasWidget(sketchpad::Document& doc, QWidget* parent = nullptr);

    void setTool(Tool tool);
    Tool tool() const { return tool_; }

public slots:
    void resetView();
    void deleteSelection();
    // Call after the document changed behind the canvas' back (undo, redo, open, new).
    void refresh();

signals:
    void documentChanged();                 // an edit was made through the canvas
    void statusChanged(const QString& text);

protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void keyPressEvent(QKeyEvent*) override;

private:
    QPointF toScreen(sketchcore::Vec2 world) const;
    sketchcore::Vec2 toWorld(QPointF screen) const;
    double hitTolerance() const { return 6.0 / scale_; }  // 6 screen pixels, in world units

    void drawShape(QPainter& painter, const sketchcore::Shape& shape) const;
    void drawGrid(QPainter& painter) const;
    std::unique_ptr<sketchcore::Shape> makePreview() const;
    void finishPolygon();
    void cancelCreation();

    sketchpad::Document& doc_;
    Tool tool_ = Tool::Select;

    // View: screen = world * scale_ + offset_
    double scale_ = 1.0;
    QPointF offset_{0, 0};
    bool panning_ = false;
    QPointF lastMouse_;

    // Selection / dragging
    std::optional<sketchcore::ShapeId> selected_;
    bool dragging_ = false;
    sketchcore::Vec2 dragStart_;
    sketchcore::Vec2 dragDelta_;

    // Shape creation
    bool creating_ = false;                 // line / circle / rectangle drag in progress
    sketchcore::Vec2 anchor_;
    sketchcore::Vec2 cursor_;
    std::vector<sketchcore::Vec2> polyPoints_;  // polygon in progress
};
