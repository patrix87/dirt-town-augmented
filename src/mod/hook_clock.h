// hook_clock.h - how long the mod's hooks on the game's many short calls take, with the debug setting: read from the
// processor's own counter of cycles, as such a hook takes less than a tick of Windows' clock (100 ns), and reading
// that clock twice costs more than the hook.
// On the game's render thread.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <intrin.h>

namespace dtvr {

// The hooks that are timed call by call.
enum class Hook : std::uint8_t {
    uniforms,  // the game's shader constants, while its renderer runs for an eye or for the seat
    draws,     // its draws, then
    passes,    // its passes, then
    outside,   // the same three, in what the game draws outside those runs
    panels,    // the game's interface repeated for its panel in the headset
};

class HookClock {
  public:
    static constexpr std::size_t kHooks = 5;

    // Measures what a reading of the counter costs, and notes the counter and Windows' clock, to tell later how fast
    // the counter runs. Once, a fraction of a millisecond.
    void start();

    // The counter now: some 25 cycles of the processor.
    static std::uint64_t now() {
        return __rdtsc();
    }

    // A call of a hook took so long, by the counter.
    void add(Hook hook, std::uint64_t ticks) {
        ticks_.at(static_cast<std::size_t>(hook)) += ticks;
        calls_.at(static_cast<std::size_t>(hook))++;
    }

    // Milliseconds.
    struct Frame {
        std::array<double, kHooks> hooks{};  // without the share of the readings that fell between the two of a call
        double measuring = 0.0;              // what the readings themselves took, which is the game's loss
    };

    // The hooks' times since the last call, then none.
    Frame take();

  private:
    std::array<std::uint64_t, kHooks> ticks_{};
    std::array<std::uint32_t, kHooks> calls_{};
    std::uint64_t reading_ = 0;     // counter ticks from one reading to the next with nothing between
    std::uint64_t startTicks_ = 0;  // the counter at start()
    std::int64_t startClock_ = 0;   // Windows' clock then
    std::int64_t clockPerSecond_ = 0;
};

// The time from its making until it goes, counted for a hook; nothing with no clock.
class HookTime {
  public:
    HookTime(HookClock *clock, Hook hook)
        : clock_(clock), hook_(hook), before_(clock != nullptr ? HookClock::now() : 0) {}

    ~HookTime() {
        if (clock_ != nullptr) {
            clock_->add(hook_, HookClock::now() - before_);
        }
    }

    HookTime(const HookTime &) = delete;
    HookTime &operator=(const HookTime &) = delete;
    HookTime(HookTime &&) = delete;
    HookTime &operator=(HookTime &&) = delete;

  private:
    HookClock *clock_;
    Hook hook_;
    std::uint64_t before_;
};

}  // namespace dtvr
