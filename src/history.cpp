#include "history.h"
#include "config.h"
#include <cstring>
#include <unordered_set>
#include <utility>

namespace {

// Whether two windows hold the same thing a save keeps (not textures or playback).
bool sameContent(const Tileset& a, const Tileset& b) {
    if (a.kind != b.kind || a.id != b.id || a.name != b.name || a.tilesetId != b.tilesetId ||
        a.x != b.x || a.y != b.y || a.w != b.w || a.h != b.h || a.tile != b.tile ||
        a.overlay.r != b.overlay.r || a.overlay.g != b.overlay.g || a.overlay.b != b.overlay.b ||
        a.tiles != b.tiles || a.frames != b.frames || a.pixels.size() != b.pixels.size())
        return false;
    return a.pixels.empty() ||
           std::memcmp(a.pixels.data(), b.pixels.data(), a.pixels.size() * sizeof(SDL_Color)) == 0;
}

// A copy of `t` to keep in a state: no texture, no playback.
std::shared_ptr<const Tileset> keep(const Tileset& t) {
    auto copy = std::make_shared<Tileset>(t);
    copy->tex = nullptr;
    copy->dirty = false;
    copy->frame = 0;
    copy->playing = false;
    copy->playClock = 0;
    return copy;
}

}  // namespace

void History::reset(const std::vector<Tileset>& sets) {
    State s;
    for (const Tileset& t : sets) s.push_back(keep(t));
    states.clear();
    states.push_back(std::move(s));
    current = 0;
}

bool History::commit(const std::vector<Tileset>& sets) {
    if (current < 0) { reset(sets); return true; }
    const State& shown = states[current];
    State next;
    next.reserve(sets.size());
    bool changed = sets.size() != shown.size();
    for (size_t i = 0; i < sets.size(); ++i) {
        const Tileset& t = sets[i];
        // The same window in the state shown: most likely at the same place in the order.
        std::shared_ptr<const Tileset> before;
        if (i < shown.size() && shown[i]->kind == t.kind && shown[i]->id == t.id) {
            before = shown[i];
        } else {
            changed = true;  // added, removed or reordered
            for (const auto& p : shown)
                if (p->kind == t.kind && p->id == t.id) { before = p; break; }
        }
        if (before && sameContent(*before, t)) {
            next.push_back(before);
        } else {
            next.push_back(keep(t));
            changed = true;
        }
    }
    if (!changed) return false;
    states.resize(current + 1);  // what could be redone is gone
    states.push_back(std::move(next));
    while (states.size() > 1 && ((int)states.size() > MAX_UNDO + 1 || bytes() > MAX_UNDO_BYTES))
        states.erase(states.begin());
    current = (int)states.size() - 1;
    return true;
}

size_t History::bytes() const {
    std::unordered_set<const Tileset*> seen;  // windows shared by several states count once
    size_t total = 0;
    for (const State& s : states)
        for (const auto& p : s)
            if (seen.insert(p.get()).second)
                total += p->pixels.size() * sizeof(SDL_Color) +
                         (p->tiles.size() + p->frames.size()) * sizeof(int);
    return total;
}

bool History::undo(SDL_Renderer* r, std::vector<Tileset>& sets) {
    return canUndo() && restore(r, sets, current - 1);
}

bool History::redo(SDL_Renderer* r, std::vector<Tileset>& sets) {
    return canRedo() && restore(r, sets, current + 1);
}

bool History::restore(SDL_Renderer* r, std::vector<Tileset>& sets, int index) {
    const State& target = states[index];
    std::vector<Tileset> next;
    next.reserve(target.size());
    std::vector<int> reuse;  // per new window: the window of `sets` whose texture it takes, or -1
    for (const auto& p : target) {
        Tileset t = *p;
        int old = findWindow(sets, WindowRef{t.kind, t.id});
        int from = -1;
        if (old >= 0 && t.isViewer()) {  // keep playing, on a frame that still exists
            const Tileset& o = sets[old];
            t.frame = SDL_min(o.frame, (int)t.frames.size() - 1);
            t.playing = o.playing;
            t.playClock = o.playClock;
        }
        if (t.paintable()) {
            if (old >= 0 && sets[old].tex && sets[old].w == t.w && sets[old].h == t.h) {
                from = old;
            } else if (!createTexture(r, t)) {
                for (size_t i = 0; i < next.size(); ++i)
                    if (reuse[i] < 0) SDL_DestroyTexture(next[i].tex);
                return false;
            }
        }
        next.push_back(std::move(t));
        reuse.push_back(from);
    }
    for (size_t i = 0; i < next.size(); ++i)
        if (reuse[i] >= 0) {
            next[i].tex = sets[reuse[i]].tex;
            sets[reuse[i]].tex = nullptr;
            next[i].dirty = true;  // upload its restored pixels
        }
    for (Tileset& t : sets) SDL_DestroyTexture(t.tex);  // windows gone or with a new size
    sets = std::move(next);
    current = index;
    return true;
}
