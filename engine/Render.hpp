#pragma once
#include "Presentation.hpp"
#include "sokol_gfx.h"

namespace fl {
struct Model { sg_buffer verts,indices; int count; };
struct Surface { sg_view texture; sg_attachments attachments; int width,height; };
struct Renderer : Presentation {
    Rig rigs[2];
    Model body[2],deck;
    sg_view fabric[2][2];
    sg_pipeline actor,secondary,plane,overlay,privacy,spray;
    sg_bindings harbor{},ink{},droplets{};
    Surface mirror,shadow,scene{};
    int samples=1;
    sg_sampler linear,repeat;
    bool reflections=true;
    bool shadows=true;
    bool privacyBlur=true;
    uint64_t cachedRevision=~0ULL;
    int cachedFreeze=-1;
    bool cachedClay=false;
    int cachedIds[2]={-1,-1};
    bool shadowReady=false;
    Pose cachedPoses[2]{};
    float cachedGrounding[10][4]{};
    double lastDeformMs=0;
    double lastDrawMs=0;
    void setup(sg_environment environment);
    void draw(const Fight &fight,float time,const sg_pass &display,int width,int height);
};
}
