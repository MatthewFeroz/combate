#pragma once
#include "Game.hpp"
#include "Render.hpp"

namespace fl {
struct Widget {
    float left,top,width,height;
    Menu action;
    int site=-1;
    int ticksBack=1;
    bool contains(Point point) const {return point.x>=left&&point.x<=left+width&&point.y>=top&&point.y<=top+height;}
};
struct Hud {
    std::vector<Widget> widgets;
    Point mouse={-1,-1};
    Widget pick(Point point) const;
    void layout(Renderer &renderer,const Game &game);
};
}
