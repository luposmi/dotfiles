#include "bar_geometry.hpp"
#include "bounds.hpp"
#include "menu_order.hpp"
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
    // Nothing moves by itself while fingers scroll.
    assert(shiftBelowBar(0, 42, true) == 0);
    assert(shiftBelowBar(-500, 42, true) == 0);

    // A swipe has no direction at first, and up and down is not scrolling.
    assert(!hasSwipeDirection(0, 1) && !hasSwipeDirection(-4.9, 4.9));
    assert(hasSwipeDirection(0, -5) && hasSwipeDirection(5, 0));
    assert(!isSwipeSideways(0, -5) && !isSwipeSideways(3, 5) && !isSwipeSideways(5, 5));
    assert(isSwipeSideways(-5, 2));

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
    constexpr BarShape shape = {1200, 42, 23, 1};
    assert(barCoverage(shape, 0, 600) == 1);
    assert(barCoverage(shape, 41, 0) == 1);
    assert(barCoverage(shape, 42, 600) == 0);
    assert(barCoverage(shape, 42, 0) == 1);
    assert(barCoverage(shape, 42, 1199) == 1);
    assert(barCoverage(shape, 64, 22) == 0);
    assert(barCoverage(shape, 65, 0) == 0);

    // The divider: the strip's last pixel, and around the corners from the first row to where they end.
    assert(barLine(shape, 41, 600) == 1);
    assert(barLine(shape, 40, 600) == 0);
    assert(barLine(shape, 42, 600) == 0);
    assert(barLine({1200, 42, 23, 2}, 40, 600) == 1);
    assert(barLine(shape, 41, 0) == 0);
    for (int y = 0; y < 23; ++y) {
        double line = 0;
        for (int x = 42; x < 65; ++x)
            line += barLine(shape, x, y);
        assert(line > 0.9);
        assert(line == [&] { double other = 0; for (int x = 42; x < 65; ++x) other += barLine(shape, x, 1199 - y); return other; }());
    }

    // Whether windows hide the wallpaper, as in the shell's tests/window-cover.qml.
    constexpr BarBox area = {40, 0, 1920, 1200};
    const auto box = [](double x, double y, double w, double h) { return BarBox{x, y, x + w, y + h}; };
    assert(!coversArea({}, area));
    assert(coversArea({box(42, 2, 1876, 1196)}, area));
    assert(coversArea({box(0, 0, 1920, 1200)}, area));
    assert(coversArea({box(41, 1, 938, 1198), box(981, 1, 938, 1198)}, area));
    assert(coversArea({box(41, 1, 938, 598), box(981, 1, 938, 598), box(41, 601, 938, 598), box(981, 601, 938, 598)}, area));
    assert(!coversArea({box(41, 1, 938, 598), box(981, 1, 938, 598), box(41, 601, 938, 598)}, area));
    assert(!coversArea({box(44, 8, 930, 1184), box(986, 8, 930, 1184)}, area));
    assert(!coversArea({box(42, 2, 926, 1196)}, area));
    assert(!coversArea({box(42, 2, 926, 1196), box(1920, 2, 926, 1196)}, area));
    assert(coversArea({box(42, 2, 1876, 1196), box(300, 300, 400, 400)}, area));

    // A window colors the bar once it is beside it, and not at all from the place it has among others with gaps.
    assert(barFill(0) == 1);
    assert(barFill(-1) == 1);
    assert(barFill(5) == 0.5);
    assert(barFill(8) == 0);
    assert(barFill(900) == 0);

    // A square window is one span, and its border goes around it.
    using Spans = std::vector<BarSpan>;
    assert((backdropSpans({10, 20, 50, 80}, false) == Spans{{10, 20, 50, 80}}));
    assert((backdropSpans({10, 20, 50, 80, 2}, false) == Spans{{10, 20, 50, 80}}));
    assert((backdropSpans({10, 20, 50, 80, 2}, true) == Spans{{8, 18, 52, 82}}));
    // A rounded one is narrower at its ends, by as much on all sides, and its border hides all of what lies between.
    const BarBackdrop rounded = {0, 0, 200, 300, 2, 23};
    const auto inner = backdropSpans(rounded, false), outer = backdropSpans(rounded, true);
    assert(inner.front().top == 0 && inner.back().bottom == 300 && outer.front().top == -2 && outer.back().bottom == 302);
    assert(inner.front().left > 10 && inner.front().left <= 23);
    for (const auto& spans : {inner, outer})
        for (std::size_t i = 0; i < spans.size(); ++i) {
            const auto& span = spans[i], other = spans[spans.size() - 1 - i];
            assert(span.left == other.left && span.right == other.right && span.left + span.right == 200);
            assert(i == 0 || span.top == spans[i - 1].bottom);
        }
    const auto at = [](const std::vector<BarSpan>& spans, int y) { return *std::ranges::find_if(spans, [&](const BarSpan& span) { return span.top <= y && y < span.bottom; }); };
    for (int y = 0; y < 300; ++y)
        assert(at(outer, y).left <= at(inner, y).left - 2);
    assert(at(inner, 150).left == 0 && at(inner, 150).right == 200);

    // Menus are in the order the shell sends, which has the last opened or raised one at the end.
    using Menus = std::vector<std::string>;
    assert((nextMenuOrder({}, {"a", "b", "c"}) == Menus{"a", "b", "c"}));
    assert((nextMenuOrder({"a", "b", "c"}, {"b", "c", "a"}) == Menus{"b", "c", "a"}));
    assert((nextMenuOrder({"a", "b"}, {"a", "b", "a"}) == Menus{"b", "a"}));
    // One that closes stays where it was, and never comes above one that is open.
    assert((nextMenuOrder({"a", "b", "c"}, {"a", "b"}) == Menus{"a", "b", "c"}));
    assert((nextMenuOrder({"a", "b", "c"}, {"a", "c"}) == Menus{"a", "b", "c"}));
    assert((nextMenuOrder({"a", "b", "c"}, {"b", "c"}) == Menus{"a", "b", "c"}));
    assert((nextMenuOrder({"a", "b", "c"}, {"c", "a"}) == Menus{"b", "c", "a"}));
    assert((nextMenuOrder({"a", "b", "c", "d"}, {"d"}) == Menus{"a", "b", "c", "d"}));
    assert((nextMenuOrder({"a", "b", "c"}, {"c", "b"}) == Menus{"a", "c", "b"}));
    assert((nextMenuOrder({"a", "b"}, {}) == Menus{"a", "b"}));
    // One that opens meanwhile is above it.
    assert((nextMenuOrder({"a"}, {"b"}) == Menus{"a", "b"}));
    assert((nextMenuOrder({"a", "b"}, {"a", "c"}) == Menus{"a", "b", "c"}));
    assert((nextMenuOrder({"a", "b"}, {"c", "a"}) == Menus{"c", "a", "b"}));
    assert((nextMenuOrder({}, {}) == Menus{}));
}
