#include "MainWindow.hpp"

#include <QAction>
#include <QActionGroup>
#include <QFileDialog>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QToolBar>
#include <filesystem>
#include <functional>

#include "sketchpad/SketchIO.hpp"

namespace {
std::filesystem::path toFsPath(const QString& s) {
#ifdef _WIN32
    return std::filesystem::path(s.toStdWString());
#else
    return std::filesystem::path(s.toStdString());
#endif
}
const char* kFileFilter = "SketchPad files (*.json);;All files (*)";

// Creates a menu action. Built by hand (instead of QMenu::addAction overloads) because
// the argument order of those overloads differs between Qt 5.15 and Qt 6.3+.
// Not named addAction: inside MainWindow that would be hidden by QWidget::addAction.
QAction* makeAction(QMenu* menu, QObject* owner, const QString& text, const QKeySequence& shortcut,
                   std::function<void()> fn) {
    auto* action = new QAction(text, owner);  // owned by `owner` through Qt's object tree
    if (!shortcut.isEmpty()) action->setShortcut(shortcut);
    QObject::connect(action, &QAction::triggered, owner, [fn = std::move(fn)] { fn(); });
    menu->addAction(action);
    return action;
}
}  // namespace

MainWindow::MainWindow() {
    canvas_ = new CanvasWidget(doc_, this);  // parent-owned by Qt's object tree
    setCentralWidget(canvas_);
    buildActions();
    connect(canvas_, &CanvasWidget::documentChanged, this, [this] { updateActions(); });
    connect(canvas_, &CanvasWidget::statusChanged, this, [this](const QString& t) { statusBar()->showMessage(t); });
    setCurrentPath({});
    updateActions();
    resize(1000, 700);
}

void MainWindow::buildActions() {
    // File
    QMenu* file = menuBar()->addMenu(tr("&File"));
    makeAction(file, this, tr("&New"), QKeySequence::New, [this] { newDocument(); });
    makeAction(file, this, tr("&Open..."), QKeySequence::Open, [this] { open(); });
    makeAction(file, this, tr("&Save"), QKeySequence::Save, [this] { save(); });
    makeAction(file, this, tr("Save &As..."), QKeySequence::SaveAs, [this] { saveAs(); });
    file->addSeparator();
    makeAction(file, this, tr("&Quit"), QKeySequence::Quit, [this] { close(); });

    // Edit
    QMenu* edit = menuBar()->addMenu(tr("&Edit"));
    undoAct_ = makeAction(edit, this, tr("&Undo"), QKeySequence::Undo, [this] { doUndo(); });
    redoAct_ = makeAction(edit, this, tr("&Redo"), QKeySequence::Redo, [this] { doRedo(); });
    edit->addSeparator();
    deleteAct_ = makeAction(edit, this, tr("&Delete"), QKeySequence::Delete, [this] {
        canvas_->deleteSelection();
        updateActions();
    });

    // View
    QMenu* view = menuBar()->addMenu(tr("&View"));
    makeAction(view, this, tr("&Reset view"), QKeySequence(tr("Ctrl+0")), [this] { canvas_->resetView(); });

    // Tools
    QToolBar* tb = addToolBar(tr("Tools"));
    auto* group = new QActionGroup(this);
    group->setExclusive(true);
    struct Entry { const char* label; Tool tool; const char* key; };
    const Entry entries[] = {{"Select (V)", Tool::Select, "V"},
                             {"Line (L)", Tool::Line, "L"},
                             {"Circle (C)", Tool::Circle, "C"},
                             {"Rectangle (R)", Tool::Rectangle, "R"},
                             {"Polygon (P)", Tool::Polygon, "P"}};
    for (const Entry& en : entries) {
        QAction* a = tb->addAction(tr(en.label));
        a->setCheckable(true);
        a->setShortcut(QKeySequence(QString::fromLatin1(en.key)));
        group->addAction(a);
        const Tool t = en.tool;
        connect(a, &QAction::triggered, this, [this, t] { canvas_->setTool(t); });
        if (t == Tool::Select) a->setChecked(true);
    }
    statusBar()->showMessage(tr("Left-drag: draw/move   Wheel: zoom   Right/middle-drag: pan   "
                                "Polygon: click points, double-click or Enter to finish"));
}

void MainWindow::updateActions() {
    undoAct_->setEnabled(doc_.canUndo());
    redoAct_->setEnabled(doc_.canRedo());
    undoAct_->setText(doc_.canUndo() ? tr("&Undo %1").arg(QString::fromStdString(doc_.undoText())) : tr("&Undo"));
    redoAct_->setText(doc_.canRedo() ? tr("&Redo %1").arg(QString::fromStdString(doc_.redoText())) : tr("&Redo"));
    deleteAct_->setEnabled(!doc_.scene().empty());
}

void MainWindow::setCurrentPath(const QString& path) {
    path_ = path;
    setWindowTitle(path.isEmpty() ? tr("SketchPad - untitled") : tr("SketchPad - %1").arg(path));
}

void MainWindow::doUndo() {
    doc_.undo();
    canvas_->refresh();
    updateActions();
}

void MainWindow::doRedo() {
    doc_.redo();
    canvas_->refresh();
    updateActions();
}

void MainWindow::newDocument() {
    doc_.replaceScene(sketchcore::Scene{});
    setCurrentPath({});
    canvas_->refresh();
    updateActions();
}

void MainWindow::open() {
    const QString path = QFileDialog::getOpenFileName(this, tr("Open sketch"), {}, tr(kFileFilter));
    if (path.isEmpty()) return;
    try {
        doc_.replaceScene(sketchpad::loadScene(toFsPath(path)));
        setCurrentPath(path);
        canvas_->refresh();
        updateActions();
    } catch (const std::exception& e) {
        QMessageBox::critical(this, tr("Could not open file"), QString::fromUtf8(e.what()));
    }
}

bool MainWindow::save() {
    if (path_.isEmpty()) return saveAs();
    try {
        sketchpad::saveScene(doc_.scene(), toFsPath(path_));
        statusBar()->showMessage(tr("Saved %1").arg(path_), 3000);
        return true;
    } catch (const std::exception& e) {
        QMessageBox::critical(this, tr("Could not save file"), QString::fromUtf8(e.what()));
        return false;
    }
}

bool MainWindow::saveAs() {
    QString path = QFileDialog::getSaveFileName(this, tr("Save sketch"), {}, tr(kFileFilter));
    if (path.isEmpty()) return false;
    if (!path.contains('.')) path += ".json";
    setCurrentPath(path);
    return save();
}