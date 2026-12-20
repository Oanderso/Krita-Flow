// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdlib>

// Keep the last two retained pixels across input samples. Only a pair of
// perpendicular unit steps can be replaced by one diagonal step.
class FlowPixelPath
{
    int previousX = 0, previousY = 0;
    int lastX = 0, lastY = 0;
    int count = 0;

public:
    template<class Paint>
    void line(int x, int y, int endX, int endY, Paint paint)
    {
        if (x!=lastX || y!=lastY) count=0;
        const int dx=std::abs(endX-x), dy=std::abs(endY-y);
        const int sx=x<endX ? 1 : -1, sy=y<endY ? 1 : -1;
        int error=dx-dy;
        while (true) {
            if (!count || x!=lastX || y!=lastY) {
                const bool corner = count==2 &&
                    std::abs(previousX-x)==1 && std::abs(previousY-y)==1 &&
                    (previousX==lastX || previousY==lastY) && (lastX==x || lastY==y);
                paint(x,y,corner);
                if (!corner) {
                    previousX=lastX;
                    previousY=lastY;
                }
                lastX=x;
                lastY=y;
                count=count ? 2 : 1;
            }
            if (x==endX && y==endY) break;
            const int twice=2*error;
            if (twice > -dy) { error-=dy; x+=sx; }
            if (twice < dx) { error+=dx; y+=sy; }
        }
    }
};
