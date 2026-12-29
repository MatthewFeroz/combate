#include "ExchangeFormat.h"
#include "body_depth.hpp"
#include <deque>
#include <future>
#include <iostream>
#include <sstream>
#include <thread>

namespace preview {
struct Camera {
    Vec across,vertical,eye,center;
    float scale;
    std::vector<Color> floor;
    int width,height;
    Camera(const Exchange& take,const std::vector<int>& ticks,float orbit,float tilt,int w,int h):width(w),height(h) {
        const Fight& middle=take.recorded.at(ticks.at(ticks.size()/2));
        Vec axis=unit(flat(middle.player[1].pos-middle.player[0].pos));
        across=yaw(orbit*pi/180)*axis;
        eye=turnAround(across,-tilt*pi/180)*cross(across,up);
        vertical=cross(eye,across);
        surface::Bounds box{{1000,1000,0},{-1000,-1000,0}};
        for(int tick:ticks) for(int slot:{0,1}) {
            auto pose=take.recorded.at(tick).displayPose(slot);
            for(Vec p:pose.at) box.include({dot(p,across),dot(p,vertical),0});
        }
        Vec c=(box.lo+box.hi)*.5f;
        center=across*c.x+vertical*c.y;
        scale=std::min(w/(box.hi.x-box.lo.x+.62f),h/(box.hi.y-box.lo.y+.52f));
        floor.resize(w*h);
        for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
            Vec p=center+(across*(x-w*.5f)+vertical*(h*.5f-y))/scale;
            p-=eye*(p.y/eye.y);
            auto line=[&](float pos){return sat(1.1f-std::abs(pos-std::round(pos*2)*.5f)*scale);};
            float fade=sat(1.35f-length(p)*.32f);
            float v=13+fade*(19+12*std::max(line(p.x),line(p.z)));
            floor[y*w+x]={Byte(v),Byte(v+6),Byte(v+13)};
        }
    }
    Vec project(Vec p) const {
        return {width*.5f+dot(p-center,across)*scale,height*.5f-dot(p-center,vertical)*scale,dot(p,eye)};
    }
};

struct Canvas {
    const Camera& cam;
    int w,h;
    std::vector<Color> pixels;
    std::vector<float> depth;
    explicit Canvas(const Camera& camera):cam(camera),w(cam.width),h(cam.height),pixels(cam.floor),depth(w*h,-1.e6f) {}
    void shadow(Vec foot) {
        Vec p=cam.project(flat(foot));
        float r=cam.scale*.24f;
        for(int y=std::max(0,int(p.y-r));y<=std::min(h-1,int(p.y+r));y++)
            for(int x=std::max(0,int(p.x-r));x<=std::min(w-1,int(p.x+r));x++) {
                float d=sq((x-p.x)/r)+sq((y-p.y)/(r*(.22f+.78f*cam.eye.y)));
                float f=.65f*sq(sat(1-d))*sat(1-foot.y*2);
                for(auto& c:pixels[y*w+x]) c=Byte(c*(1-f));
            }
    }
    void draw(const Mesh& mesh,const Skin& skin) {
        std::vector<Vec> projected,light;
        projected.reserve(skin.points.size());
        light.reserve(skin.points.size());
        Vec key=unit(cam.eye*.52f+up-cam.across*.68f);
        for(size_t i=0;i<skin.points.size();i++) {
            projected.push_back(cam.project(skin.points[i]));
            Vec n=skin.normals[i];
            if(dot(n,cam.eye)<0) n=-n;
            float diffuse=.50f+.77f*sat(dot(n,key));
            float rim=sq(1-sat(dot(n,cam.eye)));
            auto [r,g,b]=mesh.vertices[i].color;
            light.push_back(Vec{float(r),float(g),float(b)}*diffuse+Vec{33,44,54}*rim);
        }
        for(auto [i,j,k]:mesh.triangles) {
            Vec a=projected[i],b=projected[j],c=projected[k],u=b-a,v=c-a;
            float area=u.x*v.y-u.y*v.x;
            if(std::abs(area)<.0001f) continue;
            int x0=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
            int x1=std::min(w-1,int(std::max({a.x,b.x,c.x})));
            int y0=std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
            int y1=std::min(h-1,int(std::max({a.y,b.y,c.y})));
            for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) {
                float s=((x-a.x)*v.y-(y-a.y)*v.x)/area;
                float t=((y-a.y)*u.x-(x-a.x)*u.y)/area;
                if(s<0||t<0||s+t>1) continue;
                float z=a.z+s*u.z+t*v.z;
                int pixel=y*w+x;
                if(z<=depth[pixel]) continue;
                depth[pixel]=z;
                Vec color=light[i]*(1-s-t)+light[j]*s+light[k]*t;
                pixels[pixel]={Byte(std::min(color.x,255.f)),Byte(std::min(color.y,255.f)),Byte(std::min(color.z,255.f))};
            }
        }
    }
    void ring(Vec point,int radius,Color color) {
        Vec p=cam.project(point);
        for(int y=-radius;y<=radius;y++) for(int x=-radius;x<=radius;x++) {
            int d=x*x+y*y;
            if(d>radius*radius||d<(radius-2)*(radius-2)) continue;
            int a=int(p.x)+x,b=int(p.y)+y;
            if(a>=0&&b>=0&&a<w&&b<h) pixels[b*w+a]=color;
        }
    }
};

void render(int argc,char** argv) {
    if(argc<9||(argc-9)%2) throw std::runtime_error("Expected rigs, meshes, capture version, width, selection and camera pairs");
    Rig rigs[2];
    Mesh models[2];
    for(int id:{0,1}) {
        std::ifstream file(argv[1+id],std::ios::binary);
        rigs[id]=read<Rig>(file,1).front();
        models[id].load(argv[3+id]);
    }
    Exchange take;
    int words=std::stoi(argv[5]);
    if(words<1||words>ExchangeFormat::maxBytes/4) throw std::runtime_error("Capture too large");
    std::vector<uint32_t> raw(words);
    if(!std::cin.read(reinterpret_cast<char*>(raw.data()),sizeof(uint32_t)*size_t(words))) throw std::runtime_error("Incomplete capture");
    if(!ExchangeFormat::read(take,raw,rigs,std::stoi(argv[6]))) throw std::runtime_error("Cannot decode exchange");
    std::ofstream calibration;
    if(std::cin.peek()!=EOF) {
        calibration.open("gear-errors.csv");
        calibration<<"tick,slot,vertices,mean_mm,max_mm,worst_vertex\n";
    }
    for(int i=1;i<=take.length();i++) if(take.recorded[i].serial!=take.recorded[i-1].serial)
        std::cout<<i<<' '<<take.recorded[i].freeze<<' ';
    std::cout<<'\n';
    int w=std::stoi(argv[7]),h=w*9/16;
    if(w<320||w>1920) throw std::runtime_error("Unsupported frame size");
    bool clean=std::getenv("COMBATE_PREVIEW_CLEAN");
    std::istringstream selected(argv[8]);
    std::vector<int> ticks;
    for(int tick;selected>>tick;) ticks.push_back(tick);
    std::vector<Camera> cameras;
    for(int i=9;i<argc;i+=2) cameras.emplace_back(take,ticks,std::stof(argv[i]),std::stof(argv[i+1]),w,h);
    std::ofstream issues("crossings.csv"),frames("frames.csv"),depths("depths.csv");
    depths<<"tick,p1,p2,depth_mm,x_m,y_m,z_m\n";
    issues<<"tick,from,to,material,span_mm,x_m,y_m,z_m,fold\n";
    frames<<"tick,frame,freeze,slot,side,sole_mm,blink,jaw,serial\n";
    struct Page {
        std::ostringstream frames,depths,issues;
        std::vector<Canvas> views;
    };
    auto draw=[&](int tick) {
        Page page;
        auto& [frames,depths,issues,views]=page;
        Skin skins[2];
        surface::Sheet sheets[2][ZoneCount];
        Shell bodies[2];
        auto& fight=take.recorded.at(tick);
        Pose poses[]={fittedPose(fight,0),fittedPose(fight,1)};
        for(int slot:{0,1}) {
            skins[slot].fit(models[fight.player[slot].id],fight,slot,poses,sheets[slot],calibration,tick);
            Vec face=expression(fight,slot);
            for(int side:{0,1}) frames<<tick<<','<<fight.frame<<','<<fight.freeze<<','<<slot+1<<','<<"LR"[side]<<','
                <<skins[slot].sole[side]*1000<<','<<(side?face.y:face.x)<<','<<face.z<<','<<fight.serial<<'\n';
        }
        for(int slot:{0,1}) {
            bodies[slot].pose(models[fight.player[slot].id],skins[slot],sheets[slot]);
        }
        for(auto [parts,worst]:overlap(bodies)) depths<<tick<<','<<zoneNames[parts.first]<<','<<zoneNames[parts.second]<<','
            <<worst.first<<','<<worst.second.x<<','<<worst.second.y<<','<<worst.second.z<<'\n';
        std::vector<FindingMark> marks;
        surface::examine(sheets,marks);
        for(auto& m:marks) {
            issues<<tick;
            for(int part:{m.first,m.second}) issues<<",P"<<part/ZoneCount+1<<' '<<zoneNames[part%ZoneCount];
            issues<<','<<(m.gear?(m.skin?"skin+kit":"kit"):"skin")<<','<<m.measure<<','<<m.point.x<<','<<m.point.y<<','<<m.point.z<<','<<m.clothFold()<<'\n';
        }
        for(const auto& camera:cameras) {
            Canvas& canvas=views.emplace_back(camera);
            for(auto& pose:poses) for(int side:{0,sideStride}) canvas.shadow(pose.at[Ankle+side]);
            for(int slot:{0,1}) canvas.draw(models[fight.player[slot].id],skins[slot]);
            if(!clean) for(auto& m:marks) if(m.first/ZoneCount!=m.second/ZoneCount)
                for(auto trace:m.traces) canvas.ring(trace.a,2,{255,87,43});
            if(!clean) for(auto hit:{fight.last,fight.trade}) if(hit.result>Miss&&tick&&fight.serial!=take.recorded[tick-1].serial)
                canvas.ring(hit.point,std::max(7,w/60),{37,238,247});
        }
        return page;
    };
    const char* limit=std::getenv("COMBATE_NATIVE_JOBS");
    size_t jobs=std::max(1u,limit?unsigned(std::stoul(limit)):std::thread::hardware_concurrency()/2);
    auto policy=jobs==1||calibration.is_open()?std::launch::deferred:std::launch::async;
    std::deque<std::future<Page>> pending;
    for(size_t next=0;next<ticks.size()||!pending.empty();) {
        while(next<ticks.size()&&pending.size()<jobs) pending.push_back(std::async(policy,draw,ticks[next++]));
        Page page=pending.front().get();
        pending.pop_front();
        frames<<page.frames.str();
        depths<<page.depths.str();
        issues<<page.issues.str();
        for(auto& canvas:page.views) std::cout.write(reinterpret_cast<const char*>(canvas.pixels.data()),w*h*3);
    }
    if(!frames.flush()||!issues.flush()||!depths.flush()||!std::cout.flush()) throw std::runtime_error("Cannot write render output");
}
}
int main(int argc,char** argv) {
    try {preview::render(argc,argv);}
    catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
}
