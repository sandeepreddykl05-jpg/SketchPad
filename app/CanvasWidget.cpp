#include "CanvasWidget.hpp"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

using namespace sketchcore;

namespace {
constexpr double kMinScale = 0.05;
constexpr double kMaxScale = 100.0;
constexpr double kMinShapeSize = 1e-6;  // ignore accidental zero-size drags (world units)
}  // namespace

CanvasWidget::CanvasWidget(sketchpad::Document& doc, QWidget* parent) : QWidget(parent), doc_(doc) {
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);  // rubber-band preview while placing polygon points
    setMinimumSize(400, 300);
}

// ---- coordinate mapping -------------------------------------------------------------
QPointF CanvasWidget::toScreen(Vec2 w) const { return QPointF(w.x * scale_, w.y * scale_) + offset_; }
Vec2 CanvasWidget::toWorld(QPointF s) const {
    const QPointF p = (s - offset_) / scale_;
    return {p.x(), p.y()};
}

// ---- public API ---------------------------------------------------------------------
void CanvasWidget::setTool(Tool tool) {
    cancelCreation();
    tool_ = tool;
    setCursor(tool == Tool::Select ? Qt::ArrowCursor : Qt::CrossCursor);
    update();
}

void CanvasWidget::resetView() {
    scale_ = 1.0;
    offset_ = QPointF(0, 0);
    update();
}

void CanvasWidget::refresh() {
    if (selected_ && !doc_.scene().find(*selected_)) selected_.reset();  // e.g. undo removed it
    cancelCreation();
    update();
}

void CanvasWidget::deleteSelection() {
    if (!selected_) return;
    doc_.removeShape(*selected_);
    selected_.reset();
    emit documentChanged();
    update();
}

void CanvasWidget::cancelCreation() {
    creating_ = false;
    dragging_ = false;
    polyPoints_.clear();
}

// ---- painting -----------------------------------------------------------------------
void CanvasWidget::drawGrid(QPainter& p) const {
    double step = 50.0;
    while (step * scale_ < 12.0) step *= 5.0;  // keep the grid readable when zoomed out
    const Vec2 tl = toWorld(QPointF(0, 0));
    const Vec2 br = toWorld(QPointF(width(), height()));
    p.setPen(QPen(QColor(230, 230, 230), 1));
    for (double x = std::floor(tl.x / step) * step; x <= br.x; x += step)
        p.drawLine(QPointF(toScreen({x, 0}).x(), 0), QPointF(toScreen({x, 0}).x(), height()));
    for (double y = std::floor(tl.y / step) * step; y <= br.y; y += step)
        p.drawLine(QPointF(0, toScreen({0, y}).y()), QPointF(width(), toScreen({0, y}).y()));
    p.setPen(QPen(QColor(200, 200, 200), 1));  // axes
    p.drawLine(QPointF(toScreen({0, 0}).x(), 0), QPointF(toScreen({0, 0}).x(), height()));
    p.drawLine(QPointF(0, toScreen({0, 0}).y()), QPointF(width(), toScreen({0, 0}).y()));
}

void CanvasWidget::drawShape(QPainter& p, const Shape& s) const {
    if (const auto* l = dynamic_cast<const Line*>(&s)) {
        p.drawLine(toScreen(l->a()), toScreen(l->b()));
    } else if (const auto* c = dynamic_cast<const Circle*>(&s)) {
        p.drawEllipse(toScreen(c->center()), c->radius() * scale_, c->radius() * scale_);
    } else if (const auto* r = dynamic_cast<const sketchcore::Rectangle*>(&s)) {
        QPolygonF poly;
        for (Vec2 v : r->corners()) poly << toScreen(v);
        p.drawPolygon(poly);
    } else if (const auto* g = dynamic_cast<const sketchcore::Polygon*>(&s)) {
        QPolygonF poly;
        for (Vec2 v : g->vertices()) poly << toScreen(v);
        p.drawPolygon(poly);
    }
}

void CanvasWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), Qt::white);
    drawGrid(p);

    const QPen normal(QColor(30, 30, 30), 2);
    const QPen selectedPen(QColor(0, 110, 230), 3);
    p.setBrush(Qt::NoBrush);

    for (const auto& entry : doc_.scene().entries()) {
        const bool isSelected = selected_ && *selected_ == entry.id;
        p.setPen(isSelected ? selectedPen : normal);
        if (isSelected && dragging_) {
            auto moved = entry.shape->clone();  // live preview of the move; committed on release
            moved->translate(dragDelta_);
            drawShape(p, *moved);
        } else {
            drawShape(p, *entry.shape);
        }
    }

    // In-progress shapes
    p.setPen(QPen(QColor(220, 90, 20), 2, Qt::DashLine));
    if (creating_) {
        if (auto preview = makePreview()) drawShape(p, *preview);
    }
    if (!polyPoints_.empty()) {
        QPolygonF line;
        for (Vec2 v : polyPoints_) line << toScreen(v);
        line << toScreen(cursor_);
        p.drawPolyline(line);
    }
}

// ---- interaction --------------------------------------------------------------------
std::unique_ptr<Shape> CanvasWidget::makePreview() const {
    switch (tool_) {
        case Tool::Line:
            return std::make_unique<Line>(anchor_, cursor_);
        case Tool::Circle:
            return std::make_unique<Circle>(anchor_, distance(anchor_, cursor_));
        case Tool::Rectangle:
            return std::make_unique<sketchcore::Rectangle>(sketchcore::Rectangle::fromCorners(anchor_, cursor_));
        default:
            return nullptr;
    }
}

void CanvasWidget::mousePressEvent(QMouseEvent* e) {
    setFocus();
    lastMouse_ = e->position();

    if (e->button() == Qt::MiddleButton || e->button() == Qt::RightButton) {
        panning_ = true;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (e->button() != Qt::LeftButton) return;

    const Vec2 w = toWorld(e->position());
    cursor_ = w;

    switch (tool_) {
        case Tool::Select:
            selected_ = doc_.scene().hitTest(w, hitTolerance());
            if (selected_) {
                dragging_ = true;
                dragStart_ = w;
                dragDelta_ = {0, 0};
            }
            break;
        case Tool::Line:
        case Tool::Circle:
        case Tool::Rectangle:
            creating_ = true;
            anchor_ = w;
            break;
        case Tool::Polygon:
            polyPoints_.push_back(w);
            break;
    }
    update();
}

void CanvasWidget::mouseMoveEvent(QMouseEvent* e) {
    if (panning_) {
        offset_ += e->position() - lastMouse_;
    } else {
        cursor_ = toWorld(e->position());
        if (dragging_) dragDelta_ = cursor_ - dragStart_;
    }
    lastMouse_ = e->position();
    emit statusChanged(QStringLiteral("x: %1  y: %2  zoom: %3%")
                           .arg(cursor_.x, 0, 'f', 1)
                           .arg(cursor_.y, 0, 'f', 1)
                           .arg(scale_ * 100.0, 0, 'f', 0));
    update();
}

void CanvasWidget::mouseReleaseEvent(QMouseEvent* e) {
    if (panning_ && (e->button() == Qt::MiddleButton || e->button() == Qt::RightButton)) {
        panning_ = false;
        setCursor(tool_ == Tool::Select ? Qt::ArrowCursor : Qt::CrossCursor);
        return;
    }
    if (e->button() != Qt::LeftButton) return;

    cursor_ = toWorld(e->position());

    if (dragging_) {
        dragging_ = false;
        if (selected_ && dragDelta_.length() > kMinShapeSize) {
            doc_.moveShape(*selected_, dragDelta_);  // one undoable command per drag
            emit documentChanged();
        }
    } else if (creating_) {
        creating_ = false;
        if (distance(anchor_, cursor_) > kMinShapeSize) {
            selected_ = doc_.addShape(makePreview());
            emit documentChanged();
        }
    }
    update();
}

void CanvasWidget::mouseDoubleClickEvent(QMouseEvent* e) {
    // The first click of the double-click already added the last vertex.
    if (e->button() == Qt::LeftButton && tool_ == Tool::Polygon) finishPolygon();
}

void CanvasWidget::finishPolygon() {
    if (polyPoints_.size() >= 3) {
        selected_ = doc_.addShape(std::make_unique<sketchcore::Polygon>(polyPoints_));
        emit documentChanged();
    }
    polyPoints_.clear();
    update();
}

void CanvasWidget::wheelEvent(QWheelEvent* e) {
    const double factor = std::pow(1.0015, e->angleDelta().y());
    const double newScale = std::clamp(scale_ * factor, kMinScale, kMaxScale);
    const QPointF cursor = e->position();
    const Vec2 anchorWorld = toWorld(cursor);  // keep the point under the cursor fixed
    scale_ = newScale;
    offset_ = cursor - QPointF(anchorWorld.x * scale_, anchorWorld.y * scale_);
    update();
}

void CanvasWidget::keyPressEvent(QKeyEvent* e) {
    switch (e->key()) {
        case Qt::Key_Escape:
            cancelCreation();
            update();
            break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (tool_ == Tool::Polygon) finishPolygon();
            break;
        default:
            QWidget::keyPressEvent(e);
    }
}
