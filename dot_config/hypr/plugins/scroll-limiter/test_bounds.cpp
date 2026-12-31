#include "bounds.hpp"
#include <cassert>

int main() {
    // Two half-width columns may fill the viewport, but must never scroll past it.
    assert(boundedOffset(2, 1000, 1000, 500) == 0);
    assert(boundedOffset(2, 1000, 1000, -500) == 0);
    // A lone full-width column stays fixed under horizontal gesture movement.
    assert(boundedOffset(1, 1000, 1000, 500) == 0);
    assert(boundedOffset(1, 1000, 1000, -500) == 0);
    assert(boundedOffset(1, 1000, 1000, 0) == 0);
    // A longer strip can scroll normally up to its final viewport.
    assert(boundedOffset(3, 1500, 1000, 250) == 250);
    assert(boundedOffset(3, 1500, 1000, 900) == 500);
    assert(boundedOffset(3, 1500, 1000, -100) == 0);
    // Recomputing the bound after shrinking or removing a column closes the gap.
    assert(boundedOffset(3, 1250, 1000, 500) == 250);
    assert(boundedOffset(2, 1000, 1000, 500) == 0);
    // Insufficient content keeps the compositor's centered position.
    assert(boundedOffset(2, 800, 1000, -100) == -100);
    assert(boundedOffset(1, 500, 1000, -250) == -250);
    assert(boundedOffset(0, 0, 1000, 0) == 0);
    assert(boundedOffset(2, 1000, 0, 0) == 0);

    // The column before one beside the bar leaves the bar completely; one still in view stays in place.
    assert(shiftBelowBar(0, 42) == 42);
    assert(shiftBelowBar(-500, 42) == 42);
    assert(shiftBelowBar(84, 42) == 0);
    assert(shiftBelowBar(900, 42) == 0);
    assert(shiftBelowBar(0, 0) == 0);
    // In between it only ever moves the way the fingers do, and at most three quarters faster.
    for (double visible = -10; visible < 140; visible += 1) {
        const double step = 1 + shiftBelowBar(visible, 42) - shiftBelowBar(visible + 1, 42);
        assert(step >= 1 && step <= 1.76);
    }

    assert(!cutsColumn(0, 900, false));
    assert(!cutsColumn(-900, -42, false));
    assert(cutsColumn(-300, 600, false));
    assert(!cutsColumn(-895, 5, false));
    assert(cutsColumn(-895, 5, true));
    assert(!cutsColumn(-900, 0, true));
}
