#pragma once
#include "SurfaceCheck.h"

namespace fl::surface {
struct FabricPanel {
    struct Chart {
        int a,b,c;
        float inverseWidth,skew,inverseHeight,area;
    };
    std::vector<Chart> charts;

    void bind(const Tree& group,const std::vector<Vec>& rest) {
        for(const auto& t:group.faces) {
            if(!t.cloth) continue;
            Vec x=rest[t.b]-rest[t.a],y=rest[t.c]-rest[t.a];
            float width=length(x),twiceArea=length(cross(x,y));
            if(twiceArea<=.00025f*std::max({width,length(y),length(y-x)})) continue;
            charts.push_back({t.a,t.b,t.c,1/width,dot(x,y)/width,width/twiceArea,.5f*twiceArea});
        }
    }

    void measure(int region,const std::vector<Vec>& points,std::vector<FabricCheck>& reports) const {
        if(charts.empty()) return;
        auto& result=reports.emplace_back();
        result.region=region;
        result.triangles=int(charts.size());
        for(const auto& t:charts) {
            Vec a=points[t.a],b=points[t.b],c=points[t.c];
            Vec u=(b-a)*t.inverseWidth,v=(c-a-u*t.skew)*t.inverseHeight;
            float aa=length2(u),bb=length2(v),ab=dot(u,v);
            float major=std::sqrt(.5f*(aa+bb+std::sqrt(sq(aa-bb)+4*sq(ab))));
            float minor=major>0?length(cross(u,v))/major:0;
            result.area+=t.area;
            result.extension+=t.area*std::max(0.f,major-1);
            result.contraction+=t.area*std::max(0.f,1-minor);
            if(major>1.2f) result.extended+=t.area;
            if(minor<.7f) result.compressed+=t.area;
            if(major>result.peak) {
                result.peak=major;
                result.point=(a+b+c)/3;
            }
        }
    }
};
}
