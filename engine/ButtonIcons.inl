constexpr Color iconFace=rgb(0x14171d),iconEdge=rgb(0xd9d5cb);
Point rounded(float left,float top,float wide,float high,float radius,int step,int steps) {
    float angle=2*pi*step/steps;
    float x=std::cos(angle),y=std::sin(angle);
    return {left+wide*.5f+(std::abs(x)<1e-4f?0:std::copysign(wide*.5f-radius,x))+x*radius,
        top+high*.5f+(std::abs(y)<1e-4f?0:std::copysign(high*.5f-radius,y))+y*radius};
}
void softLine(Canvas &ui,Point start,Point end,float stroke,Color color) {
    float dx=end.x-start.x,dy=end.y-start.y,scale=1/std::max(.001f,std::hypot(dx,dy));
    float inner=std::max(0.f,stroke*.5f-.4f),outer=stroke*.5f+.4f;
    Point near={dy*scale*inner,-dx*scale*inner},far={dy*scale*outer,-dx*scale*outer};
    auto at=[](Point base,Point shift,float sign){return Point{base.x+shift.x*sign,base.y+shift.y*sign};};
    Color clear=color&0xffffff;
    ui.quad(at(start,far,1),at(end,far,1),at(end,near,1),at(start,near,1),clear,color);
    if(inner>0) ui.quad(at(start,near,1),at(end,near,1),at(end,near,-1),at(start,near,-1),color,color);
    ui.quad(at(start,near,-1),at(end,near,-1),at(end,far,-1),at(start,far,-1),color,clear);
}
void softBox(Canvas &ui,float left,float top,float wide,float high,float radius,Color fill,Color edge,float stroke=1.4f) {
    radius=std::min({radius,wide*.5f,high*.5f});
    constexpr int steps=40;
    Point middle={left+wide*.5f,top+high*.5f},last=rounded(left,top,wide,high,radius,0,steps);
    for(int step=1;step<=steps;step++) {
        Point next=rounded(left,top,wide,high,radius,step,steps);
        if(fill>>24) ui.quad(middle,last,next,next,fill,fill);
        if(edge>>24) softLine(ui,last,next,stroke,edge);
        last=next;
    }
}
void softDisc(Canvas &ui,Point center,float radius,Color fill,Color edge,float stroke=1.4f) {
    softBox(ui,center.x-radius,center.y-radius,radius*2,radius*2,radius,fill,edge,stroke);
}
void crossPad(Canvas &ui,Point center,float reach,Color fill,Color edge,std::string_view lit={},Color light=0) {
    float arm=reach*.36f;
    const Point rim[]={{-arm,-reach},{arm,-reach},{arm,-arm},{reach,-arm},{reach,arm},{arm,arm},{arm,reach},{-arm,reach},{-arm,arm},{-reach,arm},{-reach,-arm},{-arm,-arm}};
    ui.rect(center.x-arm,center.y-reach,2*arm,2*reach,fill);
    ui.rect(center.x-reach,center.y-arm,reach-arm,2*arm,fill);
    ui.rect(center.x+arm,center.y-arm,reach-arm,2*arm,fill);
    constexpr std::string_view ways[]={"UP","RIGHT","DOWN","LEFT"};
    for(int way=0;way<4;way++) if(lit.find(ways[way])!=lit.npos) {
        int side=way>1?1:-1;
        if(way%2) ui.rect(center.x+(way==1?arm:-reach),center.y-arm,reach-arm,2*arm,light);
        else ui.rect(center.x-arm,center.y+(side>0?arm:-reach),2*arm,reach-arm,light);
    }
    for(int index=0;index<12;index++) {
        Point from=rim[index],to=rim[(index+1)%12];
        softLine(ui,{center.x+from.x,center.y+from.y},{center.x+to.x,center.y+to.y},1.3f,edge);
    }
}
bool shapeIcon(Canvas &ui,std::string_view name,Point center,float size,Color tint) {
    float stroke=std::max(1.3f,size*.22f);
    auto poly=[&](std::initializer_list<Point> points) {
        const Point *list=points.begin();
        for(size_t index=0;index<points.size();index++) {
            Point from=list[index],to=list[(index+1)%points.size()];
            softLine(ui,{center.x+from.x*size,center.y+from.y*size},{center.x+to.x*size,center.y+to.y*size},stroke,tint);
        }
    };
    if(name=="SQUARE") poly({{-.8f,-.8f},{.8f,-.8f},{.8f,.8f},{-.8f,.8f}});
    else if(name=="TRIANGLE") poly({{0,-1.05f},{.95f,.62f},{-.95f,.62f}});
    else if(name=="CIRCLE") softDisc(ui,center,size*.9f,0,tint,stroke);
    else if(name=="CROSS") {poly({{-.8f,-.8f},{.8f,.8f}});poly({{.8f,-.8f},{-.8f,.8f}});}
    else return false;
    return true;
}
Color faceTint(std::string_view name) {
    constexpr Color green=rgb(0x7fd06b),coral=rgb(0xf0705f),blue=rgb(0x6db3f2),yellow=rgb(0xf3cb4e),rose=rgb(0xef8fc0);
    return name=="A"||name=="TRIANGLE"?green:name=="B"||name=="CIRCLE"?coral:name=="X"||name=="CROSS"?blue:name=="Y"?yellow:name=="SQUARE"?rose:bone;
}
float iconWidth(std::string_view name,float high) {
    bool shoulder=name.size()==2&&(name[0]=='L'||name[0]=='R')&&(name[1]=='1'||name[1]=='2'||name[1]=='B'||name[1]=='T');
    return shoulder?high*1.3f:high;
}
void padIcon(Canvas &ui,std::string_view name,Point center,float high,float alpha=1) {
    Color face=opacity(iconFace,alpha),edge=opacity(iconEdge,alpha),mark=opacity(faceTint(name),alpha);
    float wide=iconWidth(name,high),radius=high*.5f;
    if(name=="UP"||name=="DOWN"||name=="LEFT"||name=="RIGHT"||name=="D-PAD") {
        crossPad(ui,center,radius*.92f,face,edge,name,opacity(bone,alpha));return;
    }
    if(wide>high) {
        bool trigger=name[1]=='2'||name[1]=='T';
        softBox(ui,center.x-wide*.5f,center.y-radius*.86f,wide,high*.86f,high*(trigger?.4f:.2f),face,edge);
    } else softDisc(ui,center,radius-.7f,face,edge);
    if(shapeIcon(ui,name,center,high*.23f,mark)) return;
    float size=high*(name.size()>1?.5f:.66f);
    ui.label(name,center.x,center.y+size*.355f,size,mark,Bold,.5f);
}
std::string plain(std::string name) {
    std::erase(name,'@');
    return name;
}
float buttonLabel(Canvas &ui,std::string_view keys,float left,float middle,float high,Color tint,bool draw) {
    float pen=left;
    while(!keys.empty()) {
        size_t cut=keys.find(" / @");
        auto key=keys.substr(0,cut);
        if(key[0]=='@') {
            float wide=iconWidth(key.substr(1),high);
            if(draw) padIcon(ui,key.substr(1),{pen+wide*.5f,middle},high,(tint>>24)/255.f);
            pen+=wide;
        } else {
            float size=high*.53f,wide=std::max(high,ui.measure(key,size,Bold,1)+high*.6f);
            if(draw) {
                softBox(ui,pen,middle-high*.5f,wide,high,high*.2f,opacity(iconFace,(tint>>24)/300.f),fade(tint,.6f),1.2f);
                ui.label(key,pen+wide*.5f,middle+size*.36f,size,tint,Bold,.5f,1);
            }
            pen+=wide;
        }
        if(cut==keys.npos) break;
        keys.remove_prefix(cut+3);
        pen+=high*.25f;
    }
    return pen-left;
}
