// Tracks one view's physical scroll sequence. AppKit emits MayBegin on contact
// with a trackpad, but not for a Magic Mouse (NSEvent.phase documentation).
#pragma once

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

    Action route(bool precise, MacScrollPhase phase, bool momentum)
    {
        if (!precise)
            return Action::Forward;
        if (momentum)
            return handled ? Action::Ignore : Action::Forward;

        if (phase == MacScrollPhase::MayBegin) {
            awaiting_begin = true;
            tracking = handled = false;
        } else if (phase == MacScrollPhase::Began) {
            tracking = awaiting_begin;
            awaiting_begin = handled = false;
        } else if (phase != MacScrollPhase::Changed) {
            awaiting_begin = tracking = false;
            if (phase != MacScrollPhase::Ended)
                handled = false;
            return Action::Forward;
        }
        return tracking ? Action::Navigate : Action::Forward;
    }
    void set_handled(bool value) { handled = value; }

private:
    bool awaiting_begin = false;
    bool tracking = false;
    bool handled = false;
};

} // namespace Slic3r::GUI
