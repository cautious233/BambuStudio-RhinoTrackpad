// Tracks one view's physical scroll sequence. AppKit emits MayBegin on contact
// with a trackpad, but not for a Magic Mouse (NSEvent.phase documentation).
#pragma once

#include <chrono>

namespace Slic3r::GUI {

enum class MacScrollPhase { None, MayBegin, Began, Changed, Ended, Cancelled };

struct MacScrollInput {
    MacScrollPhase phase = MacScrollPhase::None;
    bool precise = false;
    bool momentum = false;
    bool inverted = false;
    double dx = 0, dy = 0;
};

class MacTrackpadSequence {
public:
    enum class Action { Forward, Navigate, Ignore };

    using Clock = std::chrono::steady_clock;

    void note_pinch(Clock::time_point now = Clock::now())
    {
        // AppKit can resume a scroll after magnification without a fresh MayBegin.
        // Allow that first sequence to start before touch callbacks catch up.
        pinch_until = now + std::chrono::milliseconds(750);
    }

    Action route(bool precise, MacScrollPhase phase, bool momentum,
                 bool touching = false, Clock::time_point now = Clock::now())
    {
        if (!precise) {
            *this = {};
            return Action::Forward;
        }
        if (momentum)
            return handled ? Action::Ignore : Action::Forward;

        // Some drivers omit phases. Only live contacts can identify those deltas.
        if (phase == MacScrollPhase::None && touching)
            return Action::Navigate;

        if (phase == MacScrollPhase::MayBegin) {
            awaiting_begin = true;
            tracking = handled = false;
        } else if (phase == MacScrollPhase::Began || phase == MacScrollPhase::Changed) {
            if (phase == MacScrollPhase::Began)
                tracking = handled = false;
            tracking = tracking || awaiting_begin || touching || now < pinch_until;
            awaiting_begin = false;
            pinch_until = Clock::time_point::min();
        } else {
            awaiting_begin = tracking = false;
            if (phase != MacScrollPhase::Ended)
                handled = false;
            return Action::Forward;
        }
        return tracking ? Action::Navigate : Action::Forward;
    }
    void set_handled(bool value) { handled = value; }

private:
    Clock::time_point pinch_until = Clock::time_point::min();
    bool awaiting_begin = false;
    bool tracking = false;
    bool handled = false;
};

} // namespace Slic3r::GUI
