// Tracks one view's physical scroll sequence. AppKit emits MayBegin on contact
// with a trackpad, but not for a Magic Mouse (NSEvent.phase documentation).
#pragma once

#import <AppKit/NSEvent.h>

namespace Slic3r::GUI {

class MacTrackpadSequence {
public:
    enum class Action { Forward, Navigate, Ignore };

    Action route(bool precise, NSEventPhase phase, NSEventPhase momentum)
    {
        if (!precise)
            return Action::Forward;
        if (momentum != NSEventPhaseNone)
            return handled ? Action::Ignore : Action::Forward;

        if (phase == NSEventPhaseMayBegin) {
            awaiting_begin = true;
            tracking = handled = false;
        } else if (phase == NSEventPhaseBegan) {
            tracking = awaiting_begin;
            awaiting_begin = handled = false;
        } else if (phase != NSEventPhaseChanged) {
            awaiting_begin = tracking = false;
            if (phase != NSEventPhaseEnded)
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
