#include "Presentation.hpp"

namespace fl {
void Canvas::quad(Point first,Point second,Point third,Point fourth,Color color,Color endColor,Point start,Point end) {
    auto ndc=[&](Point point){ return Point{point.x*2/width-1,1-point.y*2/height}; };
    Stroke upperLeft{ndc(first),start,color},upperRight{ndc(second),{end.x,start.y},color};
    Stroke lowerRight{ndc(third),end,endColor},lowerLeft{ndc(fourth),{start.x,end.y},endColor};
    vertices.insert(vertices.end(),{upperLeft,upperRight,lowerLeft,lowerLeft,upperRight,lowerRight});
}
void Canvas::rect(float left,float top,float wide,float high,Color color,float shear) {
    quad({left+shear,top},{left+wide+shear,top},{left+wide,top+high},{left,top+high},color,color);
}
void Canvas::picture(float left,float top,float wide,float high,Point start,Point end) {
    pictures.push_back({vertices.size(),{left/width,top/height},{wide/width,high/height},start,end});
}
void Canvas::line(Point start,Point end,float stroke,Color color) {
    float dx=end.x-start.x,dy=end.y-start.y;
    float scale=.5f*stroke/std::max(.001f,std::sqrt(dx*dx+dy*dy));
    dx*=scale;dy*=scale;
    quad({start.x+dy,start.y-dx},{end.x+dy,end.y-dx},{end.x-dy,end.y+dx},{start.x-dy,start.y+dx},color,color);
}
void Canvas::circle(Point center,float radius,float thickness,Color color,int count) {
    Point last={center.x+radius,center.y};
    for (int index=1;index<=count;index++) {
        float angle=2*pi*index/count;
        Point next={center.x+radius*std::cos(angle),center.y+radius*std::sin(angle)};
        line(last,next,thickness,color); last=next;
    }
}
float Canvas::measure(std::string_view text,float size,Font font,float tracking) const {
    float total=0;
    for (unsigned char code:text) if (code>=32&&code<=126) total+=glyphs[font][code-32].advance*size/60+tracking;
    return total-tracking;
}
void Canvas::label(std::string_view text,float left,float baseline,float size,Color color,Font font,float anchor,float tracking) {
    float scale=size/60;
    if (anchor!=0) left-=measure(text,size,font,tracking)*anchor;
    for (unsigned char code:text) {
        if (code<32||code>126) continue;
        auto glyph=glyphs[font][code-32];
        float top=baseline+scale*glyph.top,begin=left+scale*glyph.left;
        float end=begin+glyph.width*scale,bottom=top+glyph.height*scale;
        if(code!=32) quad({begin,top},{end,top},{end,bottom},{begin,bottom},color,color,
            {glyph.x/2048,glyph.y/1024},{(glyph.x+glyph.width)/2048,(glyph.y+glyph.height)/1024});
        left+=glyph.advance*scale+tracking;
    }
}
Point Camera::project(Vec target,const Canvas &ui) const {
    Vec delta=target-eye;
    float depth=std::max(.01f,dot(delta,ray));
    return {(.5f+.5f*dot(delta,axis)*zoomX/depth)*ui.width,(.5f-.5f*dot(delta,vertical)*zoomY/depth)*ui.height};
}
void Presentation::frameStudio(const StudioReplay &studio) {
    const auto *detail=studio.closeUp?studio.audit.focus(studio.position):nullptr;
    Vec offset=lens.eye-lens.center;
    float depth=length(offset);
    if(detail) lens.center=detail->point;
    lens.center.y=std::max(.04f,lens.center.y+studio.lift);
    float scale=.73f*studio.zoom*(detail?2.35f:1.f);
    lens.zoomX*=scale;
    lens.zoomY*=scale;
    float vertical=57/(ui.height*lens.zoomY);
    float lowest=std::atan(vertical)+std::asin(std::clamp((.09f-lens.center.y)/(depth*std::hypot(1.f,vertical)),-1.f,1.f));
    float pitch=std::clamp(std::atan2(offset.y,length(flat(offset)))+studio.tilt,lowest,1.52f);
    lens.axis=yaw(studio.angle)*lens.axis;
    lens.ray=-cross(lens.axis,up)*std::cos(pitch)-up*std::sin(pitch);
    lens.vertical=unit(cross(lens.axis,lens.ray));
    lens.eye=lens.center-lens.ray*depth;
    lens.eye-=lens.axis*(depth*StudioReplay::sidebar/(ui.width*lens.zoomX));
    lens.eye-=lens.vertical*(depth*vertical);
}
void Presentation::frameSelect() {
    lens.zoomX*=1.35f;lens.zoomY*=1.35f;
    lens.eye+=up*.24f;lens.center+=up*.24f;
}
void Presentation::prepare(const Fight &fight,float time,float dt,float shake,float aspect,const LabView &lab) {
    ui.vertices.clear();ui.pictures.clear();
    clay=lab.clay;
    ui.width=std::max(1280.f,720*aspect);ui.height=ui.width/aspect;
    float easeIn=distance==0?1.f:1-std::exp(-dt*9.0f);
    Vec target=(fight.player[0].pos+fight.player[1].pos)*.5f;
    target.y=fight.winner==-1?.87f:.69f;
    if(fight.pin.owner>=0) target.y=.51f;
    if(lab.meter) target.y-=.144f;
    focus=mix(focus,target,easeIn);
    float spacing=fight.separation();
    float ideal=std::max(3.46f+.23f*spacing,(spacing+1.98f)*.93f);
    ideal+=.28f*(1-ramp(.54f,1.04f,spacing));
    if(lab.meter) ideal*=1.18f;
    if(distance==0) contactFocus=0;
    contactFocus=mix(contactFocus,fight.freeze&&fight.last.result!=Quiet?.36f:0.f,easeIn);
    distance=mix(distance,ideal,easeIn);
    lens.center=focus;lens.axis=fight.axis;
    Vec backward=cross(fight.axis,up);
    float groundView=ramp(.56f,.86f,.87f-focus.y+.56f);
    float height=.47f+.085f*std::max(0.f,spacing-2)+.85f*groundView;
    lens.eye=focus+backward*distance+up*height;
    lens.ray=unit(focus-lens.eye+(up*(.026f*std::sin(time*115))+lens.axis*(.041f*std::cos(time*163)))*shake);
    lens.vertical=unit(cross(lens.axis,lens.ray));
    lens.zoomY=2.78f*720/ui.height;lens.zoomX=lens.zoomY/aspect;
    if(lab.focus) {
        bool pair=lab.focus==1;
        const Fighter &subject=fight.player[lab.focus==3?1:0];
        Vec aim=subject.pose.at[Chest]+up*.086f+subject.forward*.105f;
        if(pair) {
            aim=(fight.player[0].pose.at[Chest]+fight.player[1].pose.at[Chest])*.5f+up*.082f;
            if(fight.last.result!=Quiet) aim=mix(aim,fight.last.point,contactFocus);
        }
        aim.y+=lab.offset;
        float range=lab.range*(pair?std::max(2.24f,(spacing+.73f)*.91f):1.64f);
        Vec orbit=yaw(lab.azimuth)*backward;
        lens.axis=unit(cross(up,orbit));
        lens.center=aim;
        lens.eye=aim+(orbit*std::cos(lab.elevation)+up*std::sin(lab.elevation))*range;
        lens.eye.y=std::max(.09f,lens.eye.y);
        lens.ray=unit(aim-lens.eye,-orbit);
        lens.vertical=unit(cross(lens.axis,lens.ray));
    }
}
}
