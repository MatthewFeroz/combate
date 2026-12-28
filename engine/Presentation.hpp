#pragma once
#include "Game.hpp"
#include <string_view>

namespace fl {
using Color=uint32_t;
constexpr Color rgb(uint32_t hex,int alpha=255) { return (hex>>16)|((hex&0xff00))|((hex&255)<<16)|(uint32_t(alpha)<<24); }
inline Color opacity(Color color,float alpha) { return (color&0xffffff)|(uint32_t(sat(alpha)*255)<<24); }
struct Point { float x,y; };
struct Stroke { Point point,tex; Color fill; };
struct Picture { size_t after; Point corner,size,start,end; };
struct Glyph {float x,y,width,height,left,top,advance;};
enum Font { Normal, Light, Bold };
struct Canvas {
    Glyph glyphs[3][95];
    std::vector<Stroke> vertices;
    std::vector<Picture> pictures;
    float width=1280,height=720;
    void quad(Point first,Point second,Point third,Point fourth,Color color,Color endColor,Point start={-1,0},Point end={-1,0});
    void rect(float left,float top,float wide,float high,Color color,float shear=0);
    void picture(float left,float top,float wide,float high,Point start,Point end);
    void line(Point start,Point end,float stroke,Color color);
    void circle(Point center,float radius,float thickness,Color color,int count=24);
    float measure(std::string_view text,float size,Font font=Normal,float tracking=0) const;
    void label(std::string_view text,float left,float baseline,float size,Color color,Font font=Normal,float anchor=0,float tracking=0);
};
struct Camera {
    Vec eye,axis,vertical,ray,center;
    float zoomX=1,zoomY=1;
    Point project(Vec target,const Canvas &ui) const;
};
struct Presentation {
    Canvas ui;
    Camera lens;
    float distance=0,contactFocus=0;
    Vec focus{};
    bool clay=false;
    void prepare(const Fight &fight,float time,float dt,float shake,float aspect,const LabView &lab={});
    void frameStudio(const StudioReplay &studio);
    void frameSelect();
};
}
