#pragma once
#include <QMainWindow>
#include <QString>

#include "CanvasWidget.hpp"
#include "sketchpad/Document.hpp"

class QAction;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();

private:
    void buildActions();
    void updateActions();
    bool saveAs();
    bool save();
    void open();
    void newDocument();
    void doUndo();
    void doRedo();
    void setCurrentPath(const QString& path);

    sketchpad::Document doc_;  // declared before canvas_: the canvas keeps a reference
    CanvasWidget* canvas_ = nullptr;
    QString path_;

    QAction* undoAct_ = nullptr;
    QAction* redoAct_ = nullptr;
    QAction* deleteAct_ = nullptr;
};
