#include "../../src/slic3r/Utils/MacTrackpadSequence.hpp"
#include <cassert>

int main()
{
    using Sequence = Slic3r::GUI::MacTrackpadSequence;
    using Action = Sequence::Action;
    Sequence prepare, preview;
    const auto none = NSEventPhaseNone;
    assert(prepare.route(true, NSEventPhaseMayBegin, none) == Action::Forward);
    assert(prepare.route(true, NSEventPhaseBegan, none) == Action::Navigate);
    assert(preview.route(true, NSEventPhaseBegan, none) == Action::Forward);
    assert(prepare.route(true, NSEventPhaseChanged, none) == Action::Navigate);
    prepare.set_handled(true);
    assert(prepare.route(true, NSEventPhaseEnded, none) == Action::Forward);
    assert(prepare.route(true, none, NSEventPhaseBegan) == Action::Ignore);
    assert(prepare.route(false, none, none) == Action::Forward);
    assert(prepare.route(true, none, none) == Action::Forward);
    assert(prepare.route(true, NSEventPhaseBegan, none) == Action::Forward);
    assert(prepare.route(true, none, NSEventPhaseChanged) == Action::Forward);
    prepare.route(true, NSEventPhaseMayBegin, none);
    prepare.route(true, NSEventPhaseCancelled, none);
    assert(prepare.route(true, NSEventPhaseBegan, none) == Action::Forward);
    prepare.route(true, NSEventPhaseMayBegin, none);
    prepare.route(true, NSEventPhaseBegan, none);
    prepare.set_handled(false);
    prepare.route(true, NSEventPhaseEnded, none);
    assert(prepare.route(true, none, NSEventPhaseChanged) == Action::Forward);
}
