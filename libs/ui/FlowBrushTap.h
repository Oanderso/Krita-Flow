// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Count releases, never Qt's additional double-click notification.
struct FlowBrushTap {
    int brush = -1;
    int count = 0;
    long long last = 0;
    void reset() { count=0; brush=-1; }
    bool tap(int id, long long now, int interval) {
        if (id<0) { reset(); return false; }
        if (brush!=id || now-last>interval || now<last) count=0;
        brush=id;
        last=now;
        if (++count<3) return false;
        reset();
        return true;
    }
};
