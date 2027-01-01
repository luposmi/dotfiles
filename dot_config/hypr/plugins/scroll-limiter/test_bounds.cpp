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
    assert(shiftBelowBar(0, 42, false) == 42);
    assert(shiftBelowBar(-500, 42, false) == 42);
    assert(shiftBelowBar(1, 42, false) == 42); // Rounded widths
    assert(shiftBelowBar(10, 42, false) == 0);
    assert(shiftBelowBar(0, 0, false) == 0);
    // Nothing moves by itself during a swipe.
    assert(shiftBelowBar(0, 42, true) == 0);
    assert(shiftBelowBar(-500, 42, true) == 0);

    assert(!cutsColumn(0, 900, false));
    assert(!cutsColumn(-900, -42, false));
    assert(cutsColumn(-300, 600, false));
    assert(!cutsColumn(-895, 5, false));
    assert(cutsColumn(-895, 5, true));
    assert(!cutsColumn(-900, 0, true));

    // The bar: two workspaces share it, in one sharp row.
    using Rows = std::vector<BarRows>;
    assert((barRows(1200, 1, {{300, 1500, 2}, {-900, 300, 3}}) == Rows{{0, 300, 3}, {300, 1200, 2}}));
    // At rest, and beside another of the same color, it is all one.
    assert((barRows(1200, 1, {{0, 1200, 2}}) == Rows{{0, 1200, 2}}));
    assert((barRows(1200, 1, {{300, 1500, 2}, {-900, 300, 2}}) == Rows{{0, 1200, 2}}));
    // After a reversal they move apart, and the wallpaper shows between them.
    assert((barRows(1200, 1, {{600, 1800, 2}, {-900, 300, 3}}) == Rows{{0, 300, 3}, {300, 600, 1}, {600, 1200, 2}}));
    // Where two overlap, the last one counts. Without any, it is beside the wallpaper.
    assert((barRows(1200, 1, {{0, 1200, 2}, {800, 2000, 3}}) == Rows{{0, 800, 2}, {800, 1200, 3}}));
    assert((barRows(1200, 1, {}) == Rows{{0, 1200, 1}}));
    assert((barRows(1200, 1, {{1200, 2400, 2}, {0, 1200, 3}}) == Rows{{0, 1200, 3}}));

    // Its shape: the strip, and corners that end where the circle begins.
    assert(barCoverage(0, 600, 1200, 42, 23) == 1);
    assert(barCoverage(41, 0, 1200, 42, 23) == 1);
    assert(barCoverage(42, 600, 1200, 42, 23) == 0);
    assert(barCoverage(42, 0, 1200, 42, 23) == 1);
    assert(barCoverage(42, 1199, 1200, 42, 23) == 1);
    assert(barCoverage(64, 22, 1200, 42, 23) == 0);
    assert(barCoverage(65, 0, 1200, 42, 23) == 0);
}
