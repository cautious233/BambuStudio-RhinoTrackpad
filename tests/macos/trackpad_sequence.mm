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

    const auto start = Sequence::Clock::now();
    const auto later = start + std::chrono::seconds(2);
    for (Phase first : {Phase::Began, Phase::Changed}) {
        Sequence canvas;
        canvas.note_pinch(start);
        canvas.route(true, Phase::Cancelled, false, false, start);
        canvas.route(true, Phase::Ended, false, false, start);
        assert(canvas.route(true, first, false, false, start) == Action::Navigate);
        assert(canvas.route(true, Phase::Changed, false, false, later) == Action::Navigate);
        canvas.set_handled(true);
        canvas.route(true, Phase::Ended, false);
        assert(canvas.route(true, Phase::None, true) == Action::Ignore);
        assert(canvas.route(true, Phase::Began, false, false, later) == Action::Forward);
    }

    // Contact independently identifies a later gesture even with no opening events.
    assert(prepare.route(true, Phase::None, false, true, later) == Action::Navigate);
    assert(prepare.route(true, Phase::None, false, false, later) == Action::Forward);
    prepare.note_pinch(start);
    assert(prepare.route(true, Phase::Began, false, false, later) == Action::Forward);
    assert(prepare.route(true, Phase::Changed, false, true, later) == Action::Navigate);
    prepare.route(true, Phase::Ended, false);
    prepare.note_pinch(later);
    assert(prepare.route(false, Phase::None, false, false, later) == Action::Forward);
    assert(prepare.route(true, Phase::Began, false, false, later) == Action::Forward);
    prepare.note_pinch(later);
    assert(preview.route(true, Phase::Changed, false, false, later) == Action::Forward);
}
