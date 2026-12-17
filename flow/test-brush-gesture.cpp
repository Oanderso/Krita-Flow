/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "../libs/ui/input/FlowBrushGesture.h"
#include "../libs/ui/FlowMode.h"
#include <cassert>
#include <cmath>

int main()
{
    FlowMode mode;
    for (int i=0; i<10; ++i) {
        assert(mode.showFlow() && mode.canvasOnly());
        mode.toggleControls();
        assert(!mode.showFlow() && mode.canvasOnly());
        mode.toggleControls();
        assert(mode.showFlow());
        mode.swapWorkspace();
        assert(!mode.showFlow() && !mode.canvasOnly());
        mode.toggleControls();
        assert(!mode.showFlow() && mode.canvasOnly());
        mode.toggleControls();
        assert(!mode.canvasOnly());
        mode.toggleControls();
        mode.swapWorkspace();
        assert(mode.showFlow());
        mode.toggleControls();
        mode.swapWorkspace();
        assert(!mode.canvasOnly());
        mode.swapWorkspace();
    }
    mode.setCanvasOnly(false);
    assert(!mode.showFlow() && !mode.canvasOnly());
    mode.setCanvasOnly(true);
    assert(mode.bare && !mode.showFlow() && mode.canvasOnly());
    mode.toggleControls();
    assert(!mode.canvasOnly());
    mode.setCanvasOnly(true);
    mode.swapWorkspace();
    assert(mode.showFlow() && !mode.bare);
    using Axis = FlowBrushGesture::Axis;
    FlowBrushGesture gesture;
    gesture.begin(20, .5, 1000);
    assert(gesture.update(5, -4) == Axis::None);
    assert(gesture.update(20, 20) == Axis::None);
    assert(gesture.update(8, -30) == Axis::Size);
    assert(gesture.update(-200, 1) == Axis::Size);
    assert(std::abs(gesture.size(-120) - 20 * std::exp2(.65)) < 1e-9);
    assert(std::abs(gesture.size(120) - 20 * std::exp2(-.65)) < 1e-9);
    assert(gesture.size(-10000) == 1000);
    assert(gesture.size(10000) == .01);
    gesture.begin(20, .5, 1000);
    assert(gesture.update(-15, 3) == Axis::Opacity);
    assert(gesture.update(1, 200) == Axis::Opacity);
    assert(gesture.opacity(300) == 1);
    assert(gesture.opacity(-300) == 0);
    assert(std::abs(gesture.opacity(60) - .63) < 1e-9);
    assert(std::abs(gesture.opacity(-60) - .37) < 1e-9);
}
