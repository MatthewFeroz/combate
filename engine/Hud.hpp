#pragma once
#include "Presentation.hpp"
#include <string>

namespace fl {
struct Widget {
    float left,top,width,height;
    Menu action;
    int ticksBack=1;
    bool contains(Point point) const {return point.x>=left&&point.x<=left+width&&point.y>=top&&point.y<=top+height;}
};
struct Hud {
    std::vector<Widget> widgets;
    const char *names[2]{};
    std::string version;
    Point mouse={-1,-1};
    Widget pick(Point point) const;
    void notification(Presentation& renderer,const Game& game,const char* message,bool review);
    void layout(Presentation &renderer,const Game &game);
};
}
