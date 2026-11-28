#pragma once
#include <memory>
#include <string>
#include <vector>

namespace sketchpad {

// Command pattern: every user-visible edit is an object that knows how to apply
// and reverse itself. Nothing here depends on Qt or on any GUI type.
class Command {
public:
    virtual ~Command() = default;
    virtual void execute() = 0;  // also used for redo
    virtual void undo() = 0;
    virtual std::string description() const = 0;
};

// Unlimited undo/redo history. Executing a new command discards the redo branch.
class CommandStack {
public:
    // If cmd->execute() throws, the command is not recorded.
    void execute(std::unique_ptr<Command> cmd) {
        cmd->execute();
        undo_.push_back(std::move(cmd));
        redo_.clear();
    }

    bool undo() {
        if (undo_.empty()) return false;
        undo_.back()->undo();  // only move once undo() succeeded
        redo_.push_back(std::move(undo_.back()));
        undo_.pop_back();
        return true;
    }

    bool redo() {
        if (redo_.empty()) return false;
        redo_.back()->execute();
        undo_.push_back(std::move(redo_.back()));
        redo_.pop_back();
        return true;
    }

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    std::size_t undoDepth() const { return undo_.size(); }
    std::size_t redoDepth() const { return redo_.size(); }
    std::string undoDescription() const { return undo_.empty() ? "" : undo_.back()->description(); }
    std::string redoDescription() const { return redo_.empty() ? "" : redo_.back()->description(); }

    void clear() {
        undo_.clear();
        redo_.clear();
    }

private:
    std::vector<std::unique_ptr<Command>> undo_;
    std::vector<std::unique_ptr<Command>> redo_;
};

}  // namespace sketchpad
