#pragma once
#include "SurfaceCheck.h"
#include <limits>

namespace fl::surface {
inline void garmentHeight(const Sheet& sheet,int index,Vec sample,float sign,float& best) {
    const auto& bounds=sheet.boxes[index];
    if(sample.x<bounds.lo.x||sample.x>bounds.hi.x||sample.z<bounds.lo.z||sample.z>bounds.hi.z) return;
    if((sign>0?bounds.hi.y:-bounds.lo.y)<=best) return;
    auto& node=sheet.tree->nodes[index];
    if(node.left>=0) {
        garmentHeight(sheet,node.left,sample,sign,best);
        garmentHeight(sheet,node.right,sample,sign,best);
        return;
    }
    const auto& p=*sheet.points;
    for(int i=node.start;i<node.start+node.count;i++) {
        const auto& face=sheet.tree->faces[i];
        if(!face.cloth) continue;
        Vec a=p[face.a],ab=p[face.b]-a,ac=p[face.c]-a,offset=sample-a;
        float area=cross(ab,ac).y;
        if(std::abs(area)<1.e-10f) continue;
        float u=cross(offset,ac).y/area,v=cross(ab,offset).y/area;
        if(u<0||v<0||u+v>1) continue;
        best=std::max(best,sign*(a.y+u*ab.y+v*ac.y));
    }
}

inline PinGap verticalGap(const Sheet& bottom,const Sheet& top,Vec center) {
    PinGap result;
    if(bottom.boxes.empty()||top.boxes.empty()) return result;
    constexpr int width=20;
    constexpr float pitch=.01f;
    std::array<float,width*width> gaps;
    for(int i=0;i<width;i++) for(int j=0;j<width;j++) {
        Vec point=center+Vec{i+.5f-width*.5f,0,j+.5f-width*.5f}*pitch;
        constexpr float missing=-std::numeric_limits<float>::infinity();
        float low=missing,invertedHigh=missing;
        garmentHeight(bottom,0,point,1,low);
        garmentHeight(top,0,point,-1,invertedHigh);
        if(low==missing||invertedHigh==missing) continue;
        float gap=1000*(-invertedHigh-low);
        gaps[result.samples++]=gap;
        if(gap<0) result.overlaps++;
    }
    if(result.samples) {
        std::sort(gaps.begin(),gaps.begin()+result.samples);
        result.minimum=gaps[0];
        result.median=.5f*(gaps[(result.samples-1)/2]+gaps[result.samples/2]);
    }
    return result;
}
}
