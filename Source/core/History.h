#pragma once
// Undo / redo of complete sounds (all parameter values). The owner records a snapshot after
// each finished edit; undo and redo hand back the snapshot to apply.
#include "core/Params.h"

#include <deque>
#include <optional>

namespace strata
{
class History
{
public:
    explicit History (size_t maxSteps = 200) : limit (maxSteps) {}

    // Forgets every step; `now` becomes the starting point.
    void reset (const Values& now)
    {
        past.clear();
        future.clear();
        current = now;
    }

    // Records `now` as a new step if it differs from the last one. Clears redo.
    bool record (const Values& now)
    {
        if (same (now, current))
            return false;
        past.push_back (current);
        if (past.size() > limit)
            past.pop_front();
        future.clear();
        current = now;
        return true;
    }

    std::optional<Values> undo()
    {
        if (past.empty())
            return std::nullopt;
        future.push_back (current);
        current = past.back();
        past.pop_back();
        return current;
    }

    std::optional<Values> redo()
    {
        if (future.empty())
            return std::nullopt;
        past.push_back (current);
        current = future.back();
        future.pop_back();
        return current;
    }

    bool canUndo() const { return ! past.empty(); }
    bool canRedo() const { return ! future.empty(); }

private:
    static bool same (const Values& x, const Values& y)
    {
        for (int i = 0; i < Count; ++i)
            if (std::abs (x[(size_t) i] - y[(size_t) i]) > (defs[(size_t) i].max - defs[(size_t) i].min) * 1.0e-5f)
                return false;
        return true;
    }

    size_t limit;
    std::deque<Values> past, future;
    Values current = defaults();
};
} // namespace strata
