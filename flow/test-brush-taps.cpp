// SPDX-License-Identifier: GPL-2.0-or-later
#include "../libs/ui/FlowBrushTap.h"
#include <cassert>
int main() {
    using Press = FlowBrushPress;
    assert(Press::resolve(false,false,false)==Press::Waiting);
    assert(Press::resolve(false,false,true)==Press::Marked);
    assert(Press::resolve(false,true,true)==Press::Scrolling);
    assert(Press::resolve(false,true,false)==Press::Scrolling);
    assert(Press::resolve(true,false,true)==Press::Waiting);
    assert(Press::resolve(true,true,false)==Press::Moving);
    FlowBrushTap taps;
    assert(!taps.tap(5,0,400));
    assert(!taps.tap(5,151,400));
    assert(taps.tap(5,272,400));
    assert(!taps.tap(5,380,400));
    assert(!taps.tap(5,450,400));
    assert(!taps.tap(6,485,400));
    assert(!taps.tap(6,560,400));
    assert(!taps.tap(6,961,400));
    assert(!taps.tap(6,1000,400));
    taps.reset();
    assert(!taps.tap(6,1050,400));
    assert(!taps.tap(-1,1100,400));
    assert(!taps.tap(6,1150,400));
    assert(!taps.tap(6,1200,400));
    assert(taps.tap(6,1600,400));
}
