#pragma once
#include "preview_mesh.hpp"

namespace preview {
struct Shell {
    const Mesh* mesh=nullptr;
    const Skin* skin=nullptr;
    const surface::Sheet* sheets=nullptr;
    std::vector<std::vector<bool>> outer;
    std::vector<int> probes;

    static bool strikes(const surface::Bounds& box,Vec from,Vec inverse) {
        float near=0,far=1.e6f;
        for(int axis=0;axis<3;axis++) {
            float a=(surface::component(box.lo,axis)-surface::component(from,axis))*surface::component(inverse,axis);
            float b=(surface::component(box.hi,axis)-surface::component(from,axis))*surface::component(inverse,axis);
            near=std::max(near,std::min(a,b));far=std::min(far,std::max(a,b));
        }
        return near<=far;
    }
    int layers(Vec from,Vec ray) const {
        int count=0;
        Vec inverse{1/ray.x,1/ray.y,1/ray.z};
        for(int zone=0;zone<ZoneCount;zone++) {
            const auto& sheet=sheets[zone];
            if(sheet.boxes.empty()) continue;
            int stack[64],top=0;
            stack[top++]=0;
            while(top) {
                int index=stack[--top];
                if(!strikes(sheet.boxes[index],from,inverse)) continue;
                const auto& node=sheet.tree->nodes[index];
                if(node.left>=0) {stack[top++]=node.left;stack[top++]=node.right;continue;}
                for(int i=node.start;i<node.start+node.count;i++) {
                    const auto& t=sheet.tree->faces[i];
                    Vec a=skin->points[t.a],u=skin->points[t.b]-a,v=skin->points[t.c]-a,p=cross(ray,v);
                    float area=dot(u,p);
                    if(std::abs(area)<1.e-12f) continue;
                    Vec s=from-a,q=cross(s,u);
                    float x=dot(s,p)/area,y=dot(ray,q)/area;
                    if(x>=0&&y>=0&&x+y<=1&&dot(v,q)/area>0) count+=dot(ray,cross(u,v))>0?1:-1;
                }
            }
        }
        return count;
    }
    bool contains(Vec p) const {
        int votes=0;
        for(Vec ray:{Vec{.31f,.86f,.41f},Vec{-.74f,.12f,.66f},Vec{.43f,-.29f,-.85f},Vec{-.21f,.55f,-.81f},Vec{.92f,.17f,.35f}}) votes+=layers(p,ray)>0;
        return votes>=3;
    }
    static Vec nearest(Vec p,Vec a,Vec b,Vec c) {
        Vec u=b-a,v=c-a,n=cross(u,v),w=p-a;
        float size=dot(n,n);
        if(size>1.e-16f) {
            float y=dot(cross(u,w),n)/size,x=dot(cross(w,v),n)/size;
            if(x>=0&&y>=0&&x+y<=1) return a+u*x+v*y;
        }
        Vec best=a;
        for(auto [from,to]:{std::pair{a,b},{b,c},{c,a}}) {
            Vec point=mix(from,to,sat(dot(p-from,to-from)/std::max(1.e-12f,length2(to-from))));
            if(length2(point-p)<length2(best-p)) best=point;
        }
        return best;
    }
    std::pair<float,int> depth(Vec p) const {
        float best=1.e6f;
        int found=0;
        for(int zone=0;zone<ZoneCount;zone++) {
            const auto& sheet=sheets[zone];
            if(sheet.boxes.empty()) continue;
            auto away=[&](int index) {
                const auto& box=sheet.boxes[index];
                Vec q{std::clamp(p.x,box.lo.x,box.hi.x),std::clamp(p.y,box.lo.y,box.hi.y),std::clamp(p.z,box.lo.z,box.hi.z)};
                return length2(q-p);
            };
            int stack[64],top=0;
            stack[top++]=0;
            while(top) {
                int index=stack[--top];
                if(away(index)>=best) continue;
                const auto& node=sheet.tree->nodes[index];
                if(node.left>=0) {
                    bool swap=away(node.left)<away(node.right);
                    stack[top++]=swap?node.right:node.left;stack[top++]=swap?node.left:node.right;
                    continue;
                }
                for(int i=node.start;i<node.start+node.count;i++) if(outer[zone][i]) {
                    const auto& t=sheet.tree->faces[i];
                    float gap=length2(nearest(p,skin->points[t.a],skin->points[t.b],skin->points[t.c])-p);
                    if(gap<best) {best=gap;found=zone;}
                }
            }
        }
        return {std::sqrt(best)*1000,found};
    }
    void label(const Mesh& model,const Skin& rest,const surface::Sheet (&at)[ZoneCount]) {
        mesh=&model;skin=&rest;sheets=at;
        outer.resize(ZoneCount);
        std::vector<bool> shown(model.vertices.size());
        for(int zone=0;zone<ZoneCount;zone++) {
            const auto& faces=model.groups[zone].faces;
            outer[zone].resize(faces.size());
            for(size_t i=0;i<faces.size();i++) {
                const auto& t=faces[i];
                Vec normal=unit(cross(rest.points[t.b]-rest.points[t.a],rest.points[t.c]-rest.points[t.a]));
                if(contains(t.center(rest.points)+normal*.002f)) continue;
                outer[zone][i]=true;
                shown[t.a]=shown[t.b]=shown[t.c]=true;
            }
        }
        for(size_t i=0;i<shown.size();i++) if(shown[i]) probes.push_back(int(i));
    }
    void pose(const Skin& now,const surface::Sheet (&at)[ZoneCount]) {skin=&now;sheets=at;}
};

using Depths=std::map<std::pair<int,int>,std::pair<float,Vec>>;
inline Depths overlap(const Shell (&bodies)[2]) {
    Depths out;
    for(int slot:{0,1}) {
        const Shell &mine=bodies[slot],&other=bodies[1-slot];
        for(int i:mine.probes) {
            Vec p=mine.skin->points[i];
            bool near=false;
            for(int zone=0;zone<ZoneCount&&!near;zone++) if(!other.sheets[zone].boxes.empty()) {
                const auto& box=other.sheets[zone].boxes[0];
                near=p.x>=box.lo.x&&p.x<=box.hi.x&&p.y>=box.lo.y&&p.y<=box.hi.y&&p.z>=box.lo.z&&p.z<=box.hi.z;
            }
            if(!near||!other.contains(p)) continue;
            auto [deep,zone]=other.depth(p);
            int own=mine.mesh->vertices[i].zone;
            auto& worst=out[slot?std::pair{zone,own}:std::pair{own,zone}];
            if(deep>worst.first) worst={deep,p};
        }
    }
    return out;
}
}
