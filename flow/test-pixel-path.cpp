// SPDX-License-Identifier: GPL-2.0-or-later
#include "../plugins/paintops/defaultpaintops/brush/FlowPixelPath.h"
#include <cassert>
#include <utility>
#include <vector>

int main()
{
    using Pixels = std::vector<std::pair<int,int>>;
    for (int sx : {-1,1}) for (int sy : {-1,1}) {
        FlowPixelPath path;
        Pixels points;
        auto dab = [&](int x,int y,bool remove) {
            if (remove) points.pop_back();
            points.emplace_back(x,y);
        };
        path.line(0,0,0,0,dab);
        path.line(0,0,sx,0,dab);
        path.line(sx,0,sx,sy,dab);
        path.line(sx,sy,sx,sy,dab);
        path.line(sx,sy,2*sx,sy,dab);
        path.line(2*sx,sy,2*sx,2*sy,dab);
        assert((points==Pixels{{0,0},{sx,sy},{2*sx,2*sy}}));
        path.line(2*sx,2*sy,8*sx,2*sy,dab);
        path.line(8*sx,2*sy,8*sx,5*sy,dab);
        assert(points.size()==11);
        assert((points[8]==std::make_pair(8*sx,3*sy)));
        path.line(8*sx,5*sy,8*sx,4*sy,dab);
        assert(points.size()==12);
        path.line(0,0,50*sx,19*sy,dab);
        assert(points.size()==63);
    }
}
