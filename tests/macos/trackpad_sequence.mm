#include "../../src/slic3r/Utils/MacTrackpadSequence.hpp"
#include <cassert>

int main()
{
    using Sequence = Slic3r::GUI::MacTrackpadSequence;
    using Action = Sequence::Action;
    Sequence prepare, preview;
    using Phase = Slic3r::GUI::MacScrollPhase;
    assert(prepare.route(true, Phase::MayBegin, false) == Action::Forward);
    assert(prepare.route(true, Phase::Began, false) == Action::Navigate);
    assert(preview.route(true, Phase::Began, false) == Action::Forward);
    assert(prepare.route(true, Phase::Changed, false) == Action::Navigate);
    prepare.set_handled(true);
    assert(prepare.route(true, Phase::Ended, false) == Action::Forward);
    assert(prepare.route(true, Phase::None, true) == Action::Ignore);
    assert(prepare.route(false, Phase::None, false) == Action::Forward);
    assert(prepare.route(true, Phase::None, false) == Action::Forward);
    assert(prepare.route(true, Phase::Began, false) == Action::Forward);
    assert(prepare.route(true, Phase::None, true) == Action::Forward);
    prepare.route(true, Phase::MayBegin, false);
    prepare.route(true, Phase::Cancelled, false);
    assert(prepare.route(true, Phase::Began, false) == Action::Forward);
    prepare.route(true, Phase::MayBegin, false);
    prepare.route(true, Phase::Began, false);
    prepare.set_handled(false);
    prepare.route(true, Phase::Ended, false);
    assert(prepare.route(true, Phase::None, true) == Action::Forward);
}
