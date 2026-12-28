// step_hook.h - how long the game's steps of its world take, for the debug setting's table of frames.
// The game makes a step of its world in two functions, and works out what it draws between two steps in a third
// (src/gamedata/player_places.h, `findStepFunctions`). Hooks on the three read the clock before and after: what a frame
// spent in each tells which part makes a frame late. Nothing is hooked without the debug setting.
#pragma once
#include <cstddef>

namespace dtvr::gamedata {

// Milliseconds spent in the game's functions since the times were last taken.
struct StepTimes {
    double first = 0.0;        // the steps' first parts, without the second part of the step before, which they call
    double second = 0.0;       // the steps' second parts
    double between = 0.0;      // working out what is drawn between two steps
    int firsts = 0;            // how many first parts ran
    int seconds = 0;           // how many second parts ran that had a step to end
    bool otherThread = false;  // one of them was called by another thread than the first call's, ever
};

// Once, with the debug setting, before the game plays: finds the functions in the game's code and hooks them. False
// when they are not found or cannot be hooked, with the reason in the log: the game is then as it was.
bool timeSteps();

// While it lives, the time is none of the game's functions', though one is running: the mod's own end of a frame, which
// the game's first part comes to as it sends its commands. On the game's render thread; nothing when nothing is hooked.
class StepPause {
  public:
    StepPause();
    ~StepPause();
    StepPause(const StepPause &) = delete;
    StepPause &operator=(const StepPause &) = delete;
    StepPause(StepPause &&) = delete;
    StepPause &operator=(StepPause &&) = delete;

  private:
    bool paused_ = false;
    std::size_t running_ = 0;  // whose time it was
};

// On the game's render thread, once a frame, within a StepPause: the times since the last call, then none. Zeros when
// nothing is hooked.
StepTimes takeStepTimes();

}  // namespace dtvr::gamedata
