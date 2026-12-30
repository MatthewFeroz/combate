#pragma once
#include "Contact.hpp"
#include "Motion.hpp"
#include "Deform.hpp"
#include "SurfaceCheck.h"
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>

namespace preview {
using namespace fl;
using Byte=unsigned char;
using Color=std::array<Byte,3>;
using FaceIndex=std::array<int,3>;
static_assert(sizeof(Vec)==12&&sizeof(FaceIndex)==12);

template<class T> std::vector<T> read(std::istream& stream,int count) {
    if(count<1||count>2000000) throw std::runtime_error("Bad model counts");
    std::vector<T> items(count);
    if(!stream.read(reinterpret_cast<char*>(items.data()),sizeof(T)*count)) throw std::runtime_error("Incomplete model");
    return items;
}

struct Jacket {
    struct Node {int vertex,side;float free;};
    struct Edge {int a,b;float rest,share;};
    std::vector<Node> nodes;
    std::vector<Edge> edges;
    std::vector<std::pair<int,int>> seams;
    void bind(const std::vector<Vec>& rest,const std::vector<FaceIndex>& faces,const std::vector<Byte>& material,int offset) {
        std::map<std::array<int,3>,int> weld;
        std::set<std::pair<int,int>> seen;
        std::map<int,int> index;
        for(size_t i=0;i<faces.size();i++) if(material[i]==1) {
            int triangle[3];
            for(int j=0;j<3;j++) {
                int v=faces[i][j]+offset;
                Vec p=rest[v];
                auto key=[](float q){return int(std::round(q*100000));};
                auto [it,added]=weld.emplace(std::array{key(p.x),key(p.y),key(p.z)},int(nodes.size()));
                if(added) {
                    float x=std::abs(p.x);
                    float free=x>.31f?1-.92f*ramp(.40f,.46f,x):ramp(.11f,.21f,x)*ramp(1.f,1.14f,p.y);
                    nodes.push_back({v,int(p.x<0),free});
                }
                index[v]=triangle[j]=it->second;
            }
            for(int j=0;j<3;j++) {
                auto [a,b]=std::minmax(triangle[j],triangle[(j+1)%3]);
                float total=nodes[a].free+nodes[b].free;
                if(a==b||total<=0||!seen.emplace(a,b).second) continue;
                edges.push_back({a,b,length(rest[nodes[a].vertex]-rest[nodes[b].vertex]),nodes[a].free/total});
            }
        }
        seams.assign(index.begin(),index.end());
    }
    void solve(std::vector<Vec>& points,const Pose& pose,const Pose& other,const Rig& rival) const {
        if(nodes.empty()) return;
        struct Pad {
            Vec a,b;
            float radius,end;
            void project(Vec& p,float weight) const {
                float t=sat(dot(p-a,b-a)/std::max(1.e-9f,length2(b-a)));
                Vec delta=p-mix(a,b,t);
                float size=length(delta),limit=mix(radius,end,t);
                if(size<limit&&size>1.e-6f) p+=delta*((limit/size-1)*weight);
            }
        };
        std::vector<Pad> arms[2],hands;
        for(int side:{0,1}) {
            int s=side*sideStride;
            Vec a=pose.at[Shoulder+s],b=pose.at[Elbow+s],c=pose.at[Wrist+s],d=mix(a,b,.52f),e=mix(b,c,.39f);
            arms[side]={{a,d,.0675f,.0848f},{d,b,.0848f,.0692f},{b,e,.0692f,.0675f},{e,c,.0675f,.0334f}};
            auto fingers=handShape(rival,other,side);
            Vec palm=other.at[Wrist+s];
            hands.push_back({other.at[Elbow+s],palm,.048f,.038f});
            hands.push_back({palm,fingers[8].to,.035f,.031f});
            for(auto link:fingers) hands.push_back({link.from,link.to,link.radius+.0022f,link.radius+.0022f});
        }
        std::vector<Vec> sample;
        sample.reserve(nodes.size());
        for(auto n:nodes) sample.push_back(points[n.vertex]-up*(.0065f*n.free));
        for(int pass=0;pass<6;pass++) {
            for(auto edge:edges) {
                Vec delta=sample[edge.b]-sample[edge.a];
                float span=length2(delta),rest=sq(edge.rest);
                if(span<1.e-13f||(span<1.10f*rest&&span>.81f*rest)) continue;
                bool stretch=span>rest;
                Vec move=delta*((1-edge.rest*(stretch?1.048f:.90f)/std::sqrt(span))*(stretch?.89f:.48f));
                sample[edge.a]+=move*edge.share;
                sample[edge.b]-=move*(1-edge.share);
            }
            for(size_t i=0;i<nodes.size();i++) {
                auto n=nodes[i];
                if(!n.free) continue;
                Vec& p=sample[i];
                if(pass==1||pass==4) for(auto pad:hands) pad.project(p,n.free*.8f);
                Vec anchor=points[n.vertex];
                p=anchor+limit(p-anchor,n.free*.06f);
                if(pass%2) for(auto pad:arms[n.side]) pad.project(p,sat(n.free*2));
            }
        }
        for(auto [v,i]:seams) points[v]=sample[i];
    }
};

struct Mesh {
    struct Influence {int slot;float weight;};
    struct Vertex {Vec rest,expression;Color color;int zone,first,last;};
    std::vector<Vertex> vertices;
    std::vector<Influence> weights;
    std::vector<FaceIndex> triangles;
    surface::Tree groups[ZoneCount];
    std::vector<int> subtreeEnd[ZoneCount];
    Jacket jacket;
    std::vector<Vec> gear;
    std::vector<Byte> gearCounts;
    std::vector<unsigned short> gearBones;
    std::vector<float> gearWeights;
    void load(const char* path) {
        std::ifstream in(path,std::ios::binary);
        if(read<unsigned>(in,2)[0]!=0x32555043) throw std::runtime_error("Unsupported model");
        std::vector<Vec> rest;
        for(int part=0;part<3;part++) {
            auto counts=read<int>(in,3);
            int n=counts[0],base=int(rest.size());
            auto positions=read<Vec>(in,n);
            auto colors=read<Color>(in,n);
            auto expression=read<Vec>(in,n);
            auto zones=read<Byte>(in,n);
            auto sizes=read<Byte>(in,n);
            auto slots=read<Byte>(in,counts[2]);
            auto shares=read<float>(in,counts[2]);
            auto faces=read<FaceIndex>(in,counts[1]);
            auto material=read<Byte>(in,counts[1]);
            int k=0;
            for(int i=0;i<n;i++) {
                int start=int(weights.size());
                if(!sizes[i]||zones[i]>=ZoneCount||k+sizes[i]>counts[2]) throw std::runtime_error("Invalid skin binding");
                for(int j=0;j<sizes[i];j++,k++) {
                    if(slots[k]>=skinCount||!(shares[k]>0&&shares[k]<=1.00001f)) throw std::runtime_error("Invalid skin weight");
                    weights.push_back({slots[k],shares[k]});
                }
                vertices.push_back({positions[i],expression[i],colors[i],zones[i],start,int(weights.size())});
                rest.push_back(positions[i]);
            }
            for(auto face:faces) {
                for(int& id:face) {
                    if(id<0||id>=n) throw std::runtime_error("Invalid triangle");
                    id+=base;
                }
                triangles.push_back(face);
                auto [a,b,c]=face;
                int zone=vertices[b].zone==vertices[c].zone?vertices[b].zone:vertices[a].zone;
                groups[zone].faces.push_back({a,b,c,part==2});
            }
            if(part==2) {
                jacket.bind(rest,faces,material,base);
                gear=read<Vec>(in,n);
                gearCounts=read<Byte>(in,n);
                int count=0;
                for(auto k:gearCounts) count+=k;
                gearBones=read<unsigned short>(in,count);
                gearWeights=read<float>(in,count);
            }
        }
        if(in.peek()!=EOF) throw std::runtime_error("Trailing model data");
        for(int zone=0;zone<ZoneCount;zone++) {
            auto& tree=groups[zone];
            tree.build(rest);
            subtreeEnd[zone].resize(tree.nodes.size());
            for(int i=int(tree.nodes.size())-1;i>=0;i--) {
                int right=tree.nodes[i].right;
                subtreeEnd[zone][i]=right<0?i+1:subtreeEnd[zone][right];
            }
        }
    }
};

inline Vec expression(const Fight& fight,int slot) {
    const auto& p=fight.player[slot];
    float age=p.vitality<=0?fight.finishAge:p.reactionAge;
    float flinch=(p.vitality<=0?1.f:sat(p.recoil+p.reaction.release))*ramp(0,2,age)*(1-ramp(4,17,age));
    float blink=1-ramp(0,4,std::abs(float(fight.frame%(211+p.id*28)-(p.id?74:153))));
    float shut=p.vitality<=0?ramp(0,3,age):std::max(blink,flinch);
    float fatigue=sat(1-p.balance*.01f+.4f*p.body.felt());
    float breath=.5f+.5f*std::sin(p.breathPhase);
    float strike=p.move==Idle?0:ramp(0,p.start(p.move),p.stateAge)*ramp(0,10,p.remaining());
    float jaw=(.025f+(.025f+.16f*fatigue)*breath)*(1-strike)+.23f*flinch;
    return {std::max(shut,ramp(20,100,p.body.trauma[LeftEye])),std::max(shut,ramp(20,100,p.body.trauma[RightEye])),jaw};
}

struct Matrix {
    struct Row {Vec vector;float w;};
    Row rows[4];
    Vec place(Vec p) const {
        return rows[0].vector*p.x+rows[1].vector*p.y+rows[2].vector*p.z+rows[3].vector;
    }
};
static_assert(sizeof(Matrix)==64);

inline Pose fittedPose(const Fight& fight,int slot) {
    Pose pose=fight.displayPose(slot);
    const Fighter& fighter=fight.player[slot];
    const Rig& rig=fight.rigs[fighter.id];
    pose.at[Root]=(pose.at[Hip]+pose.at[RHip])*.5f+pose.rotation[Root]*(rig.bind[Root]-(rig.bind[Hip]+rig.bind[RHip])*.5f);
    seatSpine(rig,pose,{});
    for(int side:{0,sideStride}) {
        int a=Shoulder+side,b=Elbow+side,c=Wrist+side;
        Vec start=shoulderSocket(pose,rig,side,pose.at[a]-pose.at[Chest]);
        Vec target=pose.at[c]-start;
        Vec pole=align(pose.at[c]-pose.at[a],target)*(pose.at[b]-pose.at[a]);
        Vec upper=rig.bind[b]-rig.bind[a],lower=rig.bind[c]-rig.bind[b];
        float reach=length(upper)+length(lower)-.00005f;
        if(fighter.move==Lead&&fighter.leadSide()==side) target=unit(target)*jabReach(length(target),reach);
        pose.at[a]=start;
        pose.at[c]=start+target;
        pose.at[b]=jointIK(start,pose.at[c],pole,length(upper),length(lower));
        Vec first=pose.at[b]-start,second=pose.at[c]-pose.at[b];
        pose.rotation[a]=jointFrame(first,second)*jointFrame(upper,lower).inverse();
        pose.rotation[b]=jointFrame(second,-first)*jointFrame(lower,-upper).inverse();
    }
    return pose;
}

struct Skin {
    std::vector<Vec> points,normals;
    float sole[2];
    void compareGear(const Mesh& mesh,const Fighter& fighter,std::ostream& out,int tick,int slot) const {
        auto header=read<int>(std::cin,2);
        if(header[0]!=fighter.id+1||header[1]!=342) throw std::runtime_error("Unexpected garment skeleton");
        auto matrices=read<Matrix>(std::cin,header[1]);
        double total=0;
        float worst=0;
        size_t vertex=0,k=0;
        for(size_t i=0;i<mesh.gear.size();i++) {
            Vec point{};
            for(int j=0;j<mesh.gearCounts[i];j++,k++)
                point+=matrices.at(mesh.gearBones[k]).place(mesh.gear[i])*mesh.gearWeights[k];
            Vec ref=fighter.pos+Vec{point.y,point.z,-point.x}*.01f;
            float distance=length(points[points.size()-mesh.gear.size()+i]-ref)*1000;
            if(!std::isfinite(distance)) throw std::runtime_error("Invalid reference transform");
            total+=distance;
            if(distance>worst) {worst=distance;vertex=i;}
        }
        out<<tick<<','<<slot+1<<','<<mesh.gear.size()<<','<<total/mesh.gear.size()<<','<<worst<<','<<vertex<<'\n';
    }
    void fit(const Mesh& mesh,const Fight& fight,int slot,const Pose (&poses)[2],surface::Sheet (&sheets)[ZoneCount],std::ofstream& calibration,int tick) {
        const auto& pose=poses[slot];
        int id=fight.player[slot].id;
        const Rig& rig=fight.rigs[id];
        auto palette=deform(rig,pose);
        Basis toe[]={pitch(-pose.forefoot[0]),pitch(-pose.forefoot[1])};
        Vec curves=expression(fight,slot);
        points.resize(mesh.vertices.size());
        sole[0]=sole[1]=10;
        for(size_t i=0;i<points.size();i++) {
            const auto& v=mesh.vertices[i];
            Vec p=v.rest,world{};
            if(v.zone==LeftSole||v.zone==RightSole) {
                int side=v.zone==RightSole;
                p=bendToes(p,rig.skeleton[side?24:8],toe[side]);
            }
            p.y+=dot(v.expression,curves);
            for(int j=v.first;j<v.last;j++) {
                auto w=mesh.weights[j];
                world+=palette[w.slot].place(p)*w.weight;
            }
            points[i]=world;
            if(v.zone==LeftSole||v.zone==RightSole) {
                int side=v.zone==RightSole;
                sole[side]=std::min(sole[side],world.y);
            }
        }
        for(int side:{0,1}) {
            int ankle=Ankle+side*sideStride;
            float flex=pose.forefoot[side];
            float clearance=std::max(0.f,pose.at[ankle].y-soleHeight(pose.rotation[ankle],rig,side,flex));
            if(clearance>=.08f) continue;
            float delta=(clearance+.0003f+forefootCompression(id,flex)-sole[side])*(1-ramp(0,.08f,clearance));
            for(size_t i=0;i<points.size();i++) {
                const auto& v=mesh.vertices[i];
                float share=0;
                for(int j=v.first;j<v.last;j++) if(mesh.weights[j].slot==(side?20:4)) share+=mesh.weights[j].weight;
                points[i].y+=delta*share;
            }
            sole[side]=10;
            for(size_t i=0;i<points.size();i++) if(mesh.vertices[i].zone==(side?RightSole:LeftSole))
                sole[side]=std::min(sole[side],points[i].y);
        }
        if(calibration.is_open()) compareGear(mesh,fight.player[slot],calibration,tick,slot);
        mesh.jacket.solve(points,pose,poses[1-slot],fight.rigs[fight.player[1-slot].id]);
        normals.assign(points.size(),{});
        for(auto [a,b,c]:mesh.triangles) {
            Vec normal=cross(points[b]-points[a],points[c]-points[a]);
            normals[a]+=normal;normals[b]+=normal;normals[c]+=normal;
        }
        for(auto& n:normals) n=unit(n);
        for(int z=0;z<ZoneCount;z++) if(!mesh.groups[z].nodes.empty()) sheets[z].fit(mesh.groups[z],points);
    }
};
}
