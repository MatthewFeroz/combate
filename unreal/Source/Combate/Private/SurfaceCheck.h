#pragma once
#include "Inspection.hpp"
#include <algorithm>

namespace fl::surface {
struct Bounds {
    Vec lo,hi;
    void include(Vec p) {
        lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
        hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
    }
    bool overlaps(const Bounds& b) const {
        return lo.x<=b.hi.x&&hi.x>=b.lo.x&&lo.y<=b.hi.y&&hi.y>=b.lo.y&&lo.z<=b.hi.z&&hi.z>=b.lo.z;
    }
    int longest() const {
        Vec range=hi-lo;
        return range.x>range.y?(range.x>range.z?0:2):(range.y>range.z?1:2);
    }
};
inline float component(Vec v,int axis) {return axis==0?v.x:axis==1?v.y:v.z;}
struct Triangle {
    int a,b,c;
    bool cloth;
    Vec rest{};
    Vec center(const std::vector<Vec>& points) const {return (points[a]+points[b]+points[c])*(1.f/3);}
    Bounds bounds(const std::vector<Vec>& points) const {
        Bounds box{points[a],points[a]};
        box.include(points[b]);box.include(points[c]);
        return box;
    }
};

struct Tree {
    struct Node {
        int start,count,left=-1,right=-1;
    };
    std::vector<Triangle> faces;
    std::vector<Node> nodes;
    int split(const std::vector<Vec>& rest,int first,int count) {
        int index=int(nodes.size());
        nodes.push_back({first,count});
        if(count>8) {
            auto begin=faces.begin()+first;
            Bounds box=begin->bounds(rest);
            for(auto it=begin+1;it!=begin+count;it++) box.include(it->center(rest));
            int axis=box.longest(),half=count/2;
            std::nth_element(begin,begin+half,begin+count,[&](const Triangle& a,const Triangle& b) {
                return component(a.center(rest),axis)<component(b.center(rest),axis);
            });
            int a=split(rest,first,half),b=split(rest,first+half,count-half);
            nodes[index].left=a;
            nodes[index].right=b;
        }
        return index;
    }
    void build(const std::vector<Vec>& rest) {
        for(auto& face:faces) face.rest=face.center(rest);
        if(!faces.empty()) split(rest,0,int(faces.size()));
    }
};

struct Sheet {
    const Tree* tree=nullptr;
    const std::vector<Vec>* points=nullptr;
    std::vector<Bounds> boxes;
    void fit(const Tree& source,const std::vector<Vec>& vertices) {
        tree=&source;
        points=&vertices;
        boxes.resize(source.nodes.size());
        for(int i=int(source.nodes.size())-1;i>=0;i--) {
            auto &n=source.nodes[i];
            if(n.left>=0) {
                boxes[i]=boxes[n.left];
                boxes[i].include(boxes[n.right].lo);
                boxes[i].include(boxes[n.right].hi);
            } else {
                auto faces=source.faces.data()+n.start;
                Bounds box{vertices[faces->a],vertices[faces->a]};
                for(int j=0;j<n.count;j++) {
                    const auto& t=faces[j];
                    box.include(vertices[t.a]);box.include(vertices[t.b]);box.include(vertices[t.c]);
                }
                boxes[i]=box;
            }
        }
    }
};

struct Facet {
    Vec p[3],normal;
    Facet(const Triangle& t,const std::vector<Vec>& v):p{v[t.a],v[t.b],v[t.c]},normal(cross(p[1]-p[0],p[2]-p[0])) {}
    bool slice(const Facet& plane,Trace& line) const {
        float d[]={dot(p[0]-plane.p[0],plane.normal),dot(p[1]-plane.p[0],plane.normal),dot(p[2]-plane.p[0],plane.normal)};
        float lo=std::min({d[0],d[1],d[2]}),hi=std::max({d[0],d[1],d[2]});
        if(lo>0||hi<0||lo==hi) return false;
        if(lo==0||hi==0) {
            for(int i=0;i<3;i++) if(!d[i]&&!d[(i+1)%3]) {
                line={p[i],p[(i+1)%3]};
                return true;
            }
            return false;
        }
        int i=(d[0]<0)==(d[1]<0)?2:(d[0]<0)==(d[2]<0)?1:0;
        auto cut=[&](int j){return mix(p[i],p[j],d[i]/(d[i]-d[j]));};
        line={cut((i+1)%3),cut((i+2)%3)};
        return true;
    }
    bool crossing(const Facet& other,Trace& line) const {
        Trace first,second;
        if(!slice(other,first)||!other.slice(*this,second)) return false;
        Vec axis=cross(normal,other.normal);
        Bounds range{{},{std::abs(axis.x),std::abs(axis.y),std::abs(axis.z)}};
        int main=range.longest();
        auto at=[&](Vec p){return component(p,main);};
        if(at(first.a)>at(first.b)) std::swap(first.a,first.b);
        if(at(second.a)>at(second.b)) std::swap(second.a,second.b);
        line.a=at(first.a)>at(second.a)?first.a:second.a;
        line.b=at(first.b)<at(second.b)?first.b:second.b;
        return at(line.b)>at(line.a)+.000001f;
    }
};

struct Crossing {
    struct Cut {
        Trace trace;
        int group;
        int layer;
    };
    std::vector<Cut> cuts;
    bool neighboring=false;
    void add(Trace trace,bool firstCloth,bool secondCloth) {
        cuts.push_back({trace,int(cuts.size()),int(firstCloth)+int(secondCloth)});
    }
    void compare(const Sheet& a,int ai,const Sheet& b,int bi) {
        if(!a.boxes[ai].overlaps(b.boxes[bi])) return;
        const auto &na=a.tree->nodes[ai],&nb=b.tree->nodes[bi];
        if(na.left>=0&&(nb.left<0||na.count>=nb.count)) {
            compare(a,na.left,b,bi);compare(a,na.right,b,bi);return;
        }
        if(nb.left>=0) {
            compare(a,ai,b,nb.left);compare(a,ai,b,nb.right);return;
        }
        for(int i=na.start;i<na.start+na.count;i++) {
            auto &ta=a.tree->faces[i];
            auto box=ta.bounds(*a.points);
            if(!box.overlaps(b.boxes[bi])) continue;
            Facet first(ta,*a.points);
            for(int j=nb.start;j<nb.start+nb.count;j++) {
                auto &tb=b.tree->faces[j];
                if(!box.overlaps(tb.bounds(*b.points))) continue;
                if(a.points==b.points&&(ta.a==tb.a||ta.a==tb.b||ta.a==tb.c||ta.b==tb.a||ta.b==tb.b||ta.b==tb.c||
                    ta.c==tb.a||ta.c==tb.b||ta.c==tb.c)) continue;
                if(neighboring&&length2(ta.rest-tb.rest)<sq(.09f)) continue;
                Trace segment;
                if(!first.crossing(Facet(tb,*b.points),segment)) continue;
                add(segment,ta.cloth,tb.cloth);
            }
        }
    }
    int root(int i) {
        while(cuts[i].group!=i) {
            cuts[i].group=cuts[cuts[i].group].group;
            i=cuts[i].group;
        }
        return i;
    }
    void record(int a,int b,std::vector<FindingMark>& results) {
        if(cuts.empty()) return;
        struct Endpoint {Vec p;int index;};
        std::vector<Endpoint> ends;
        ends.reserve(2*cuts.size());
        Bounds extent{cuts.front().trace.a,cuts.front().trace.a};
        for(auto &cut:cuts) for(Vec p:{cut.trace.a,cut.trace.b}) {
            extent.include(p);
            ends.push_back({p,cut.group});
        }
        int axis=extent.longest();
        auto along=[&](Endpoint e){return component(e.p,axis);};
        std::sort(ends.begin(),ends.end(),[&](Endpoint x,Endpoint y){return along(x)<along(y);});
        constexpr float tolerance=.0001f;
        for(size_t i=0;i<ends.size();++i) {
            const auto &one=ends[i];
            for(size_t j=i+1;j<ends.size()&&along(ends[j])-along(one)<=tolerance;++j) {
                const auto &two=ends[j];
                if(cuts[one.index].layer!=cuts[two.index].layer||length2(one.p-two.p)>sq(tolerance)) continue;
                int x=root(one.index),y=root(two.index);
                if(x!=y) cuts[std::max(x,y)].group=std::min(x,y);
            }
        }
        for(int i=0;i<int(cuts.size());i++) cuts[i].group=root(i);
        std::sort(cuts.begin(),cuts.end(),[](const Cut& x,const Cut& y){return x.group<y.group;});
        int best[]={-1,-1,-1};
        for(size_t start=0,end;start<cuts.size();start=end) {
            const auto &cut=cuts[start];
            Bounds span{cut.trace.a,cut.trace.a};
            for(end=start;end<cuts.size()&&cuts[end].group==cut.group;++end) {
                span.include(cuts[end].trace.a);
                span.include(cuts[end].trace.b);
            }
            float width=length(span.hi-span.lo)*1000;
            if(width<2) continue;
            int& index=best[cut.layer];
            if(index<0) {
                index=int(results.size());
                results.emplace_back();
            } else {
                results[index].regions++;
                if(results[index].measure>=width) continue;
            }
            auto& mark=results[index];
            mark.traces.clear();
            mark.first=a;mark.second=b;
            mark.skin=cut.layer<2;mark.gear=cut.layer>0;
            bool sleeve=a%ZoneCount==Trunk&&(b%ZoneCount==LeftForearmZone||b%ZoneCount==RightForearmZone);
            mark.localFold=a/ZoneCount==b/ZoneCount&&(neighboring||(sleeve&&mark.gear)||!mark.skin);
            mark.lines=int(end-start);
            mark.measure=width;
            Vec center=(span.lo+span.hi)*.5f;
            float distance=1.e10f;
            int count=std::min(160,mark.lines);
            mark.traces.reserve(count);
            for(int k=0;k<count;k++) {
                Trace trace=cuts[start+k*mark.lines/count].trace;
                mark.traces.push_back(trace);
                Vec candidate=(trace.a+trace.b)*.5f;
                float gap=length2(candidate-center);
                if(gap<distance) {distance=gap;mark.point=candidate;}
            }
        }
    }
};
inline bool adjacent(int a,int b) {
    if(a==b) return true;
    auto limb=[](int i){return (i-LeftArm)%zoneStride;};
    if(a==Trunk) return b==Face||limb(b)==0||limb(b)==3;
    if(a==Face) return false;
    if((a<RightArm)!=(b<RightArm)) return false;
    return b==a+1&&limb(a)!=2;
}
inline void examine(const Sheet (&sheets)[2][ZoneCount],std::vector<FindingMark>& results) {
    for(int i=0;i<2*ZoneCount;i++) {
        auto& from=sheets[i/ZoneCount][i%ZoneCount];
        if(from.boxes.empty()) continue;
        for(int j=i+1;j<2*ZoneCount;j++) {
            auto& to=sheets[j/ZoneCount][j%ZoneCount];
            if(to.boxes.empty()||!from.boxes[0].overlaps(to.boxes[0])) continue;
            Crossing hit;
            hit.neighboring=i/ZoneCount==j/ZoneCount&&adjacent(i%ZoneCount,j%ZoneCount);
            hit.compare(from,0,to,0);
            hit.record(i,j,results);
        }
    }
}
}
