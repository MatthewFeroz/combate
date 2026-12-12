#include "Render.hpp"
#include "Deform.hpp"
#include "sokol_log.h"
#include "shaders.h"
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <cstring>
#include <cstdlib>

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
struct Vertex {
    Vec pos,normal;
    Color color;
    uint32_t bones=0,weights=255;
    uint32_t uv=0;
    uint32_t flex=0,correction=0;
};
static_assert(sizeof(Vertex)==48);
static Model upload(const std::vector<Vertex> &points,const std::vector<uint32_t> &elements) {
    sg_buffer_desc verts{},indices{};
    verts.data={points.data(),points.size()*sizeof(Vertex)};
    indices.usage.index_buffer=true;
    indices.data={elements.data(),elements.size()*sizeof(uint32_t)};
    return {sg_make_buffer(verts),sg_make_buffer(indices),int(elements.size())};
}
static void read(FILE *file,void *object,size_t size) {
    if (!file||fread(object,1,size,file)!=size) { fprintf(stderr,"Incomplete game asset\n"); std::abort(); }
}
static Model athlete(const char *path,Rig &rig) {
    FILE *file=fopen(path,"rb");
    uint32_t counts[2];
    read(file,counts,sizeof counts); read(file,&rig,sizeof rig);
    std::vector<Vertex> points(counts[0]);
    std::vector<uint32_t> elements(counts[1]);
    read(file,points.data(),points.size()*sizeof(Vertex));read(file,elements.data(),elements.size()*sizeof(uint32_t));
    fclose(file);
    return upload(points,elements);
}
static Model makeDeck() {
    std::vector<Vertex> points;
    std::vector<uint32_t> elements;
    auto box=[&](Vec center,Vec size,Basis axes,Color color) {
        Vec normal[3]={axes.x,axes.y,axes.z};
        Vec offset[3]={axes.x*(size.x*.5f),axes.y*(size.y*.5f),axes.z*(size.z*.5f)};
        for (int face=0;face<3;face++) for (float side:{-1.f,1.f}) {
            Vec pivot=center+offset[face]*side,across=offset[(face+1)%3],along=offset[(face+2)%3];
            int index=int(points.size());
            for (Vec corner:{pivot-across-along,pivot+across-along,pivot+across+along,pivot-across+along}) points.push_back({corner,normal[face]*side,color});
            for (int local:{0,1,2,0,2,3}) elements.push_back(index+local);
        }
    };
    Color steel=rgb(0x405268,5),rubber=rgb(0x111927,5),chrome=rgb(0x8995a4,5);
    for (int wall=0;wall<4;wall++) {
        Basis axes=yaw(wall*pi*.5f);
        auto piece=[&](Vec center,Vec size,Color color){box(axes*center,size,axes,color);};
        piece({0,.10f,-6.5f},{13,.2f,.31f},rubber);
        piece({0,.205f,-6.5f},{13,.015f,.32f},steel);
        for (float height:{.41f,.65f,.90f}) piece({0,height,-6.5f},{13,.018f,.027f},steel);
        piece({0,1.12f,-6.5f},{13,.045f,.063f},chrome);
        for(int panel=-4;panel<=4;panel++) {
            float point=panel*1.5f;
            Color glow=point<0?rgb(0xc0cac7,6):rgb(0xd79242,6);
            piece({point,.58f,-6.5f},{.062f,1.16f,.08f},steel);
            piece({point,.265f,-6.5f},{.15f,.22f,.17f},rubber);
            piece({point,.366f,-6.5f},{.157f,.018f,.174f},chrome);
            if(panel%3==0) piece({point,.107f,-6.334f},{.2f,.056f,.028f},rgb(0xe7c171,5));
            if(std::abs(panel)==3) {
                piece({point,1.75f,-6.488f},{.127f,3.5f,.127f},rubber);
                piece({point,3.49f,-6.30f},{.41f,.115f,.50f},steel);
                piece({point,3.409f,-6.27f},{.33f,.05f,.41f},glow);
                for(float height:{.29f,.98f,2.69f}) piece({point,height,-6.49f},{.16f,.062f,.16f},steel);
            }
        }
    }
    return upload(points,elements);
}
static sg_view sampled(sg_image image) {
    sg_view_desc desc{}; desc.texture.image=image; return sg_make_view(desc);
}
static sg_view texture(const char *path,bool single=false) {
    int width,height,channels;
    int stride=single?1:4;
    unsigned char *bytes=stbi_load(path,&width,&height,&channels,stride);
    if (!bytes) { fprintf(stderr,"Cannot load %s\n",path); std::abort(); }
    sg_image_desc image{};
    image.width=width; image.height=height;
    image.pixel_format=single?SG_PIXELFORMAT_R8:SG_PIXELFORMAT_RGBA8;
    image.num_mipmaps=1;
    std::vector<uint8_t> data(bytes,bytes+width*height*stride);
    stbi_image_free(bytes);
    data.reserve(data.size()*2);
    while (width>1 && height>1) {
        size_t offset=data.size()-width*height*stride;
        int row=width*stride;
        for (int top=0;top<height/2;top++) for (int left=0;left<width/2;left++) for (int component=0;component<stride;component++) {
            size_t base=offset+2*top*row+2*left*stride+component;
            data.push_back((data[base]+data[base+stride]+data[base+row]+data[base+row+stride]+2)/4);
        }
        width/=2; height/=2; image.num_mipmaps++;
    }
    image.data={data.data(),data.size()};
    return sampled(sg_make_image(image));
}
static Surface target(int width,int height,int samples=1) {
    sg_image_desc image{};
    image.width=width; image.height=height; image.sample_count=samples;
    image.pixel_format=SG_PIXELFORMAT_RGBA8;image.usage.color_attachment=true;
    sg_image color=sg_make_image(image);
    image.pixel_format=SG_PIXELFORMAT_DEPTH;image.usage={};image.usage.depth_stencil_attachment=true;
    sg_view_desc output{},depth{};
    output.color_attachment.image=color;
    depth.depth_stencil_attachment.image=sg_make_image(image);
    Surface surface{};
    surface.attachments.colors[0]=sg_make_view(output);
    surface.attachments.depth_stencil=sg_make_view(depth);
    surface.width=width;surface.height=height;
    if(samples>1) {
        image.pixel_format=SG_PIXELFORMAT_RGBA8;image.sample_count=1;image.usage={};image.usage.resolve_attachment=true;
        sg_view_desc resolve{};resolve.resolve_attachment.image=sg_make_image(image);
        surface.attachments.resolves[0]=sg_make_view(resolve);
        surface.texture=sampled(resolve.resolve_attachment.image);
    } else surface.texture=sampled(color);
    return surface;
}
static void release(Surface &surface) {
    if(!surface.texture.id) return;
    sg_destroy_view(surface.texture);
    for(sg_view view:{surface.attachments.colors[0],surface.attachments.resolves[0],surface.attachments.depth_stencil}) {
        if(!view.id) continue;
        sg_image image=sg_query_view_image(view);
        sg_destroy_view(view);sg_destroy_image(image);
    }
    surface={};
}
constexpr size_t vertexBudget=98304;
void Renderer::setup(sg_environment environment) {
    sg_desc config{};
    config.environment=environment;config.logger.func=slog_func;
    sg_setup(config);
    samples=environment.defaults.sample_count;
    body[0]=athlete("assets/kai.mesh",rigs[0]); body[1]=athlete("assets/rook.mesh",rigs[1]);
    fabric[0][0]=texture("assets/kai.jpg");fabric[0][1]=texture("assets/kai_detail.jpg");
    fabric[1][0]=texture("assets/rook.jpg");fabric[1][1]=texture("assets/rook_detail.jpg");
    deck=makeDeck();
    FILE *type=fopen("assets/type.bin","rb"); read(type,ui.glyphs,sizeof ui.glyphs); fclose(type);
    ui.vertices.reserve(vertexBudget);
    sg_sampler_desc filtering{};
    filtering.mag_filter=filtering.min_filter=filtering.mipmap_filter=SG_FILTER_LINEAR;
    repeat=sg_make_sampler(filtering);
    filtering.wrap_u=filtering.wrap_v=SG_WRAP_CLAMP_TO_EDGE;
    linear=sg_make_sampler(filtering);
    sg_pipeline_desc setup{};
    setup.shader=sg_make_shader(actor_shader_desc(sg_query_backend()));
    setup.depth.compare=SG_COMPAREFUNC_LESS_EQUAL; setup.depth.write_enabled=true;
    setup.index_type=SG_INDEXTYPE_UINT32;
    setup.layout.attrs[0].format=setup.layout.attrs[1].format=SG_VERTEXFORMAT_FLOAT3;
    for(int index:{2,3,4}) setup.layout.attrs[index].format=SG_VERTEXFORMAT_UBYTE4N;
    setup.layout.attrs[5].format=SG_VERTEXFORMAT_USHORT2N;
    setup.layout.attrs[6].format=setup.layout.attrs[7].format=SG_VERTEXFORMAT_BYTE4N;
    setup.colors[0].pixel_format=SG_PIXELFORMAT_RGBA8;setup.depth.pixel_format=SG_PIXELFORMAT_DEPTH;
    actor=sg_make_pipeline(setup);
    setup.sample_count=1;setup.colors[0].pixel_format=SG_PIXELFORMAT_RGBA8;setup.depth.pixel_format=SG_PIXELFORMAT_DEPTH;
    secondary=sg_make_pipeline(setup);
    shadow=target(1536,1536);mirror=target(768,432);
    setup={};setup.shader=sg_make_shader(plane_shader_desc(sg_query_backend()));
    setup.colors[0].pixel_format=SG_PIXELFORMAT_RGBA8;setup.depth.pixel_format=SG_PIXELFORMAT_DEPTH;
    plane=sg_make_pipeline(setup);
    setup={};setup.shader=sg_make_shader(privacy_shader_desc(sg_query_backend()));
    privacy=sg_make_pipeline(setup);
    harbor.views[VIEW_skyline]=texture("assets/harbor.jpg");
    harbor.views[VIEW_concrete]=texture("assets/stone.jpg");
    harbor.views[VIEW_wet]=texture("assets/wear.jpg",true);
    harbor.views[VIEW_reflected]=mirror.texture; harbor.views[VIEW_shadow_map]=shadow.texture;
    harbor.samplers[SMP_tile]=repeat;harbor.samplers[SMP_smooth_tex]=linear;
    setup={};setup.shader=sg_make_shader(ink_shader_desc(sg_query_backend()));
    setup.layout.attrs[0].format=setup.layout.attrs[1].format=SG_VERTEXFORMAT_FLOAT2;
    setup.layout.attrs[2].format=SG_VERTEXFORMAT_UBYTE4N;
    auto &blend=setup.colors[0].blend;
    blend.enabled=true;blend.src_factor_rgb=SG_BLENDFACTOR_SRC_ALPHA;blend.dst_factor_rgb=SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    blend.src_factor_alpha=SG_BLENDFACTOR_ONE;blend.dst_factor_alpha=SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    overlay=sg_make_pipeline(setup);
    sg_buffer_desc stream{};stream.size=vertexBudget*sizeof(Stroke);stream.usage.write_transient=true;
    ink.vertex_buffers[0]=sg_make_buffer(stream);
    ink.views[VIEW_letters]=texture("assets/type.png",true); ink.samplers[SMP_type_sampler]=linear;
}
void Renderer::prepare(const Fight &fight,float time,float dt,float shake,float aspect,const LabView &lab) {
    ui.vertices.clear();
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
static void store(float *dest,Vec vector,float final) {
    dest[0]=vector.x; dest[1]=vector.y; dest[2]=vector.z; dest[3]=final;
}
static void dualQuaternion(float *spin,float *dual,Basis basis,Vec shift) {
    Vec vector;
    float scalar,trace=basis.x.x+basis.y.y+basis.z.z;
    if(trace>0) {
        scalar=.5f*std::sqrt(1+trace);
        vector=Vec{basis.y.z-basis.z.y,basis.z.x-basis.x.z,basis.x.y-basis.y.x}/(4*scalar);
    } else if(basis.x.x>basis.y.y && basis.x.x>basis.z.z) {
        float divisor=2*std::sqrt(1+basis.x.x-basis.y.y-basis.z.z);
        vector={divisor*.25f,(basis.x.y+basis.y.x)/divisor,(basis.x.z+basis.z.x)/divisor};
        scalar=(basis.y.z-basis.z.y)/divisor;
    } else if(basis.y.y>basis.z.z) {
        float divisor=2*std::sqrt(1+basis.y.y-basis.x.x-basis.z.z);
        vector={(basis.x.y+basis.y.x)/divisor,divisor*.25f,(basis.y.z+basis.z.y)/divisor};
        scalar=(basis.z.x-basis.x.z)/divisor;
    } else {
        float divisor=2*std::sqrt(1+basis.z.z-basis.x.x-basis.y.y);
        vector={(basis.x.z+basis.z.x)/divisor,(basis.y.z+basis.z.y)/divisor,divisor*.25f};
        scalar=(basis.x.y-basis.y.x)/divisor;
    }
    store(spin,vector,scalar);
    store(dual,(shift*scalar+cross(shift,vector))*.5f,-.5f*dot(shift,vector));
}
static void renderModel(Model model,const skeleton_t &matrix,const sg_view *fabric,sg_sampler filtering,sg_view shade) {
    sg_bindings scene{};
    scene.vertex_buffers[0]=model.verts;scene.index_buffer=model.indices;
    scene.views[VIEW_albedo]=fabric[0];scene.views[VIEW_relief]=fabric[1];scene.samplers[SMP_cloth_sampler]=filtering;
    scene.views[VIEW_key_shadow]=shade;
    sg_apply_bindings(scene);
    sg_apply_uniforms(UB_skeleton,SG_RANGE(matrix));
    sg_draw(0,model.count,1);
}
void Renderer::draw(const Fight &fight,float time,const sg_pass &display,int width,int height) {
    if(width!=scene.width||height!=scene.height) {
        release(scene);
        scene=target(width,height,samples);
    }
    scenery_t stage{};
    store(stage.view[0],lens.eye,time); store(stage.view[1],lens.axis,lens.zoomX);
    store(stage.view[2],lens.vertical,lens.zoomY); store(stage.view[3],lens.ray,clay?1:0);store(stage.view[4],lens.center,0);
    skeleton_t palette[2]{};
    for (int index:{0,1}) {
        const Fighter &fighter=fight.player[index];
        auto &pose=fighter.pose;
        auto &skin=palette[index];
        memcpy(skin.camera,stage.view,sizeof stage.view);
        skin.camera[3][3]=float(fighter.id)+(clay?2.f:0.f);
        skin.camera[4][3]=fight.freeze&&fight.last.attacker!=index?fight.freeze*.085f:0;
        skin.tension[2]=fighter.body.adrenaline;
        skin.tension[3]=pose.expansion;
        float scale=fighter.stats().height/1.8f;
        store(skin.occluders[0],pose.chin(),.103f*scale);
        store(skin.occluders[1],mix(pose.at[Chest],pose.at[Waist],.38f),.156f*scale);
        store(skin.occluders[2],pose.at[Root],.146f*scale);
        for (int side=0;side<2;side++) {
            int elbow=Elbow+side*sideStride;
            int knee=Knee+side*sideStride;
            store(skin.occluders[3+side*3],mix(pose.at[elbow-1],pose.at[elbow],.55f),.071f*scale);
            store(skin.occluders[4+side*3],mix(pose.at[elbow],pose.at[elbow+1],.56f),.065f*scale);
            store(skin.occluders[5+side*3],mix(pose.at[knee-1],pose.at[knee],.52f),.113f*scale);
            Vec upper=unit(pose.at[elbow]-pose.at[elbow-1]);
            Vec lower=unit(pose.at[elbow+1]-pose.at[elbow]);
            float tone=fighter.doll.active?.1f+.9f*ramp(1.04f,1.45f,fighter.doll.ground):1.f;
            skin.tension[side]=ramp(.0f,1.56f,1-dot(upper,lower))*tone;
            skin.articulation[side*2]=ramp(-.13f,.83f,dot(upper,pose.rotation[Chest].z));
            skin.articulation[side*2+1]=pose.grip[side];
            Vec ankle=pose.at[Ankle+side*sideStride];
            store(stage.grounding[2*index+side],{ankle.x,ankle.z,sat(1.25f-ankle.y*3)},19.f);
        }
        for(int spot=0;spot<3;spot++) {
            Vec point=pose.at[spot==0?Root:spot==1?Chest:Head];
            float strength=1-ramp(.14f,.52f,point.y);
            store(stage.grounding[4+index*3+spot],{point.x,point.z,strength},spot==2?34.f:12.f);
        }
        Palette joints=deform(rigs[fighter.id],pose);
        for (int bone=0;bone<skinCount;bone++) {
            dualQuaternion(skin.transforms[2*bone],skin.transforms[2*bone+1],joints[bone].rotation,joints[bone].translation);
        }
    }
    auto fighters=[&](int pass){
        sg_apply_pipeline(pass==0?actor:secondary);
        for(int index:{0,1}) {
            palette[index].camera[0][3]=float(pass);
            renderModel(body[fight.player[index].id],palette[index],fabric[fight.player[index].id],linear,pass==2?fabric[0][0]:shadow.texture);
        }
    };
    for (int index:{2,1}) {
        sg_pass pass{};pass.attachments=index==2?shadow.attachments:mirror.attachments;
        pass.action.colors[0].load_action=SG_LOADACTION_CLEAR;pass.action.colors[0].clear_value={0,0,0,0};
        sg_begin_pass(pass);
        if((reflections&&!clay)||index==2) fighters(index);
        sg_end_pass();
    }
    size_t count=std::min(vertexBudget,ui.vertices.size());
    if (count) {
        sg_write_buffer_desc buffer{};
        buffer.src.data={ui.vertices.data(),count*sizeof(Stroke)};buffer.dst.buffer=ink.vertex_buffers[0];
        sg_write_buffer_transient(buffer);
    }
    sg_pass offscreen{};offscreen.attachments=scene.attachments;
    sg_begin_pass(offscreen);
    sg_apply_pipeline(plane);sg_apply_bindings(harbor);sg_apply_uniforms(UB_scenery,SG_RANGE(stage));sg_draw(0,3,1);
    skeleton_t fixed{};memcpy(fixed.camera,stage.view,sizeof stage.view);fixed.camera[0][3]=0;
    fixed.transforms[0][3]=1;
    if(!clay) {sg_apply_pipeline(actor);renderModel(deck,fixed,fabric[0],linear,shadow.texture);}
    fighters(0);
    sg_end_pass();
    redaction_t masks{};
    for(int index:{0,1}) {
        auto &fighter=fight.player[index];
        Vec face=fighter.pose.at[Head]+fighter.pose.rotation[Head]*Vec{0,.073f,.065f};
        Point center=lens.project(face,ui);
        float radius=.143f*fighter.stats().height/1.8f/std::max(.3f,dot(face-lens.eye,lens.ray));
        store(masks.heads[index],{center.x*2/ui.width-1,1-center.y*2/ui.height,radius*lens.zoomX},radius*lens.zoomY*1.12f);
    }
    sg_begin_pass(display);
    sg_bindings screen{};screen.views[VIEW_frame_image]=scene.texture;screen.samplers[SMP_frame_sampler]=linear;
    sg_apply_pipeline(privacy);sg_apply_bindings(screen);sg_apply_uniforms(UB_redaction,SG_RANGE(masks));sg_draw(0,3,1);
    if(count) {sg_apply_pipeline(overlay);sg_apply_bindings(ink);sg_draw(0,int(count),1);}
    sg_end_pass();sg_commit();
}
}
