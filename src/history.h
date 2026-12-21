// Undo and redo: the windows as they were after each change.
#pragma once
#include <SDL.h>
#include <memory>
#include <vector>
#include "tileset.h"

// The history is a list of states, each every window as a save keeps it (content, name, position,
// order), and the one shown. Windows a change leaves alone are shared with the state before, so
// a step costs only the windows it changed. The view, the selection and the tools are not part
// of it.
struct History {
    // Forget every state and start from `sets`.
    void reset(const std::vector<Tileset>& sets);

    // Record `sets` as a new state if it differs from the one shown, dropping the states that
    // could have been redone, and the oldest beyond MAX_UNDO steps or MAX_UNDO_BYTES. True if
    // recorded.
    bool commit(const std::vector<Tileset>& sets);

    bool canUndo() const { return current > 0; }
    bool canRedo() const { return current + 1 < (int)states.size(); }

    // Make `sets` the state before (undo) or after (redo) the one shown. Tilesets keep their
    // texture where their size has not changed, else get a new one; animation viewers keep
    // their playback. False (and unchanged) if there is no such state or SDL fails.
    bool undo(SDL_Renderer* r, std::vector<Tileset>& sets);
    bool redo(SDL_Renderer* r, std::vector<Tileset>& sets);

private:
    using State = std::vector<std::shared_ptr<const Tileset>>;
    std::vector<State> states;
    int current = -1;  // index of the state shown

    bool restore(SDL_Renderer* r, std::vector<Tileset>& sets, int index);
    size_t bytes() const;  // memory held by the states' pixels and cells
};
