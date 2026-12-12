@block lighting
vec3 film(vec3 color) {
    color=max(color,vec3(0.0));
    return sqrt(clamp((color*(2.51*color+0.03))/(color*(2.43*color+0.59)+0.14),0.0,1.0));
}
float noise(vec2 point) {
    vec3 value=fract(point.xyx*vec3(.1031,.1030,.0973));
    value+=dot(value,value.yzx+33.33);
    return fract((value.x+value.y)*value.z);
}
vec2 bufferUV(vec2 ndc) {
    #if !SOKOL_GLSL
        ndc.y=-ndc.y;
    #endif
    return ndc*.5+.5;
}
@end

@vs vs_actor
layout(binding=0) uniform skeleton {
    vec4 camera[5];
    vec4 transforms[230];
    vec4 tension;
    vec4 articulation;
    vec4 occluders[9];
};
in vec3 position;
in vec3 normal;
in vec4 color;
in vec4 joints;
in vec4 weight;
in vec2 tex;
in vec4 flex;
in vec4 correction;
out vec2 coordinates;
out vec3 world;
out vec3 surface;
out vec4 pigment;
out vec3 rest;
out vec3 eye;
out vec4 mode;
out vec3 from_center;
vec3 rotateBy(vec4 spin,vec3 value) {
    return value+2.*cross(spin.xyz,spin.w*value+cross(spin.xyz,value));
}
void main() {
    vec4 spin=vec4(0.),dual=vec4(0.);
    for(int slot=0;slot<4;slot++) {
        int bone=int(joints[slot]*255.+.5)*2;
        vec4 local=transforms[bone];
        float alignment=dot(spin,local);
        float share=weight[slot]*(slot==0?1.:smoothstep(-.105,.105,alignment)*2.-1.);
        spin+=local*share;
        dual+=transforms[bone+1]*share;
    }
    float scale=inversesqrt(dot(spin,spin));
    spin*=scale;dual*=scale;
    vec3 offset=2.*(spin.w*dual.xyz-dual.w*spin.xyz+cross(spin.xyz,dual.xyz));
    float load=position.x>0.?tension.x:tension.y;
    float ribs=smoothstep(1.03,1.31,position.y)*(1.-smoothstep(1.4,1.54,position.y))*(1.-smoothstep(.13,.24,abs(position.x)));
    vec2 drivers=position.x>0.?articulation.xy:articulation.zw;
    float amount=correction.w>.7?drivers.y:correction.w>.23?drivers.x:load;
    vec3 corrected=position+correction.xyz*(amount*.0254);
    world=rotateBy(spin,corrected+normal*(flex.w*.0254*load+.009*ribs*tension.w))+offset;
    surface=rotateBy(spin,normal+flex.xyz*amount);
    rest=position;
    coordinates=tex;
    pigment=color;
    pigment.w*=255.0;
    eye=camera[0].xyz;
    mode=vec4(camera[0].w,camera[3].w,camera[4].w,tension.z);
    if(mode.x==0. && pigment.w<4.5) {
        float shade=0.;
        vec3 direction=normalize(surface);
        for(int index=0;index<9;index++) {
            vec3 toward=occluders[index].xyz-world;
            float radius=occluders[index].w;
            float inverseLength=inversesqrt(max(dot(toward,toward),radius*radius));
            float ratio=radius*inverseLength;
            float facing=clamp(dot(direction,toward)*inverseLength+.25*ratio,0.,1.);
            shade+=facing*ratio*ratio*smoothstep(.14,.48,ratio);
        }
        pigment.rgb*=1./(1.+.74*shade);
    }
    from_center=vec3(dot(world-camera[4].xyz,camera[1].xyz),world.y,dot(world-camera[4].xyz,camera[3].xyz));
    vec3 point=world;
    if(mode.x==1.0) point.y=-point.y;
    vec3 relative=point-eye;
    float depth=dot(relative,camera[3].xyz);
    gl_Position=vec4(dot(relative,camera[1].xyz)*camera[1].w,dot(relative,camera[2].xyz)*camera[2].w,depth-.08,depth);
    if(mode.x==2.0) gl_Position=vec4((world.xz+vec2(.53,.72)*world.y)/6.5,.5-world.y*.1,1.);
}
@end

@fs fs_actor
@include_block lighting
layout(binding=0) uniform texture2D albedo;
layout(binding=1) uniform texture2D relief;
layout(binding=2) uniform texture2D key_shadow;
layout(binding=0) uniform sampler cloth_sampler;
in vec2 coordinates;
in vec3 world;
in vec3 surface;
in vec4 pigment;
in vec3 rest;
in vec3 eye;
in vec4 mode;
in vec3 from_center;
out vec4 result;
float gloss(vec3 normal,vec3 view,vec3 light,float power) {
    return pow(max(0.,dot(normal,normalize(view+light))),power);
}
void main() {
    if(mode.x==2.0) { result=vec4(1.,world.y/3.,0.,1.); return; }
    if(world.y<-.012) discard;
    vec3 normal=normalize(surface);
    vec3 view=normalize(eye-world);
    vec3 color=pigment.rgb*pigment.rgb;
    float kind=floor(pigment.w+.5);
    vec3 cyan=vec3(.44,.69,.81), orange=vec3(1.,.53,.23);
    if(kind>4.5) {
        if(from_center.z<-.90) discard;
        float fade=smoothstep(-.9,.3,from_center.z);
        float shine=pow(1.-abs(dot(normal,view)),3.);
        vec3 metal=color*(vec3(.12,.14,.17)+max(0.,normal.y)*vec3(.28,.31,.34))+shine*.031;
        if(kind>5.5) metal=color*2.1+.03;
        metal=mix(vec3(.017,.024,.03),metal,.90*fade);
        result=vec4(film(metal),1.); return;
    }
    float grain=noise(floor(rest.xy*530.)+rest.z*93.);
    vec3 texel=texture(sampler2D(albedo,cloth_sampler),coordinates).rgb;
    vec3 detail=texture(sampler2D(relief,cloth_sampler),coordinates).rgb;
    if(kind==3.&&detail.b<.35) discard;
    vec3 dx=dFdx(world),dy=dFdy(world);
    vec2 tx=dFdx(coordinates),ty=dFdy(coordinates);
    float signUV=sign(tx.x*ty.y-tx.y*ty.x);
    vec3 tangent=normalize(dx*ty.y-dy*tx.y+vec3(1e-10))*signUV;
    vec3 bitangent=normalize(dy*tx.x-dx*ty.x+vec3(1e-10))*signUV;
    normal=normalize(normal+(tangent*(detail.r-.5)-bitangent*(detail.g-.5))*1.95);
    color=texel*texel;
    float skin=1.-step(.5,kind);
    float fabric=1.-step(.45,abs(kind-1.));
    float leather=1.-step(.45,abs(kind-2.));
    float hair=1.-step(.45,abs(kind-3.));
    float knit=1.-step(.45,abs(kind-4.));
    vec3 geometric=normalize(cross(dx,dy)+vec3(1e-12));
    if(dot(geometric,view)<0.) geometric=-geometric;
    float backfold=knit*(1.-smoothstep(-.13,.16,dot(normal,view)));
    normal=normalize(mix(normal,geometric,backfold));
    if(kind==4.) {
        float seam=coordinates.x*2.;
        float thread=.87+.13*grain+.025*cos(rest.y*1750.);
        color=(mode.y>.5?vec3(.026,.035,.046):vec3(.438,.412,.368))*thread;
        float stitch=(seam-.25)*24.;
        color*=.72+.28*smoothstep(.02,.15,seam)-.26*exp(-stitch*stitch);
    }
    if(fabric>.5) {
        color=mix(color,vec3(dot(color,vec3(.25,.65,.10))),.53)*(.63+.11*grain);
        if(mode.y>.5) color*=mix(vec3(.37,.33,.31),vec3(.055,.065,.074),smoothstep(.84,.97,rest.y));
        else color*=vec3(.91,.86,.77);
    }
    vec2 shadeUV=bufferUV((world.xz+vec2(.53,.72)*world.y)/6.5);
    float visibility=1.;
    for(int sample_id=0;sample_id<5;sample_id++) {
        float angle=float(sample_id)*2.4;
        vec2 tap=vec2(cos(angle),sin(angle))*.00051*sqrt(float(sample_id));
        float blocker=textureLod(sampler2D(key_shadow,cloth_sampler),shadeUV+tap,0.).g*3.;
        visibility-=.168*smoothstep(.021,.067,blocker-world.y);
    }
    float ambient=.24+.19*normal.y;
    float fresnel=pow(1.-max(0.,dot(normal,view)),3.0);
    vec3 key=normalize(vec3(-.53,1.,-.72));
    vec3 left=normalize(vec3(-.85,.39,-.68)),right=normalize(vec3(.94,.54,-.64));
    float spec=.009+skin*(.041+.061*mode.w)+leather*.041+hair*.008;
    float power=22.+skin*50.+leather*54.;
    float gain=max(0.,(dot(normal,key)+.15*skin)/(1.+.15*skin));
    vec3 irradiance=vec3(.029,.034,.042)+vec3(.24,.29,.36)*ambient;
    vec3 bounce=normalize(vec3(.33,.66,.62));
    irradiance+=vec3(.68,.66,.61)*max(0.,dot(normal,bounce));
    irradiance+=vec3(1.37,1.31,1.23)*gain*visibility;
    irradiance+=cyan*max(dot(normal,left),0.)*.71+orange*max(dot(normal,right),0.)*.93;
    irradiance+=skin*vec3(.26,.066,.035)*smoothstep(-.4,.6,dot(normal,key))*(1.-gain);
    vec3 shading=irradiance*color;
    shading+=spec*(vec3(1.5,1.32,1.18)*gloss(normal,view,key,power)*visibility+1.14*gloss(normal,view,bounce,power*.75)+2.6*cyan*gloss(normal,view,left,power)+orange*3.1*gloss(normal,view,right,power));
    float rim=(.24+.33*skin+.27*hair-.115*knit)*(1.-.85*backfold);
    shading+=fresnel*rim*(cyan*max(dot(normal,left),0.)+orange*max(dot(normal,right),0.)+.12);
    shading*=1.-.42*backfold;
    shading*=.47+.53*smoothstep(.0,.245,world.y);
    shading*=(.87+.13*visibility)*pigment.rgb;
    shading*=1.+skin*(grain-.5)*.105;
    shading*=.96+.071*grain;
    shading+=mode.z*.032;
    if(mode.y>1.5) {
        vec3 clay=vec3(.39,.395,.40)-hair*.19;
        float diffuse=max(0.,dot(normal,normalize(vec3(-.64,.96,.37))));
        float fill=max(0.,dot(normal,normalize(vec3(.56,.72,-.59))));
        shading=clay*(.16+.085*normal.y+diffuse*.76+fill*.5+fresnel*.19)*(.7+.3*visibility)*pigment.rgb;
        shading+=vec3(.04)*gloss(normal,view,key,16.);
    }
    float face=skin*(1.-smoothstep(.101,.126,abs(rest.x)))*smoothstep(1.503,1.549,rest.y-.106*mod(mode.y,2.));
    result=vec4(film(shading),mode.x==0.?1.-face:1.);
}
@end
@program actor vs_actor fs_actor

@vs vs_plane
out vec2 screen;
void main() {
    screen=vec2(gl_VertexIndex==1?3.:-1.,gl_VertexIndex==2?3.:-1.);
    gl_Position=vec4(screen,.999,1.);
}
@end
@fs fs_plane
@include_block lighting
layout(binding=1) uniform scenery {
    vec4 view[5];
    vec4 grounding[10];
};
layout(binding=0) uniform texture2D skyline;
layout(binding=1) uniform texture2D concrete;
layout(binding=2) uniform texture2D wet;
layout(binding=3) uniform texture2D reflected;
layout(binding=4) uniform texture2D shadow_map;
layout(binding=0) uniform sampler tile;
layout(binding=1) uniform sampler smooth_tex;
in vec2 screen;
out vec4 result;
float occlusion(vec2 point) {
    float contact=0.;
    for(int spot=0;spot<10;spot++) {
        if(grounding[spot].z<=0.) continue;
        vec2 delta=point-grounding[spot].xy;
        contact+=exp(-dot(delta,delta)*grounding[spot].w)*grounding[spot].z;
    }
    return 1.-min(.88,contact*.69);
}
vec3 city(vec3 ray,float roughness) {
    float longitude=atan(ray.x,-ray.z)*.342+.543;
    longitude=1.-abs(fract(longitude*.5)*2.-1.);
    float altitude=clamp(.995-(ray.y+.02)*2.1,.012,.998);
    vec2 coord=vec2(longitude,altitude);
    vec3 rgb=textureLod(sampler2D(skyline,smooth_tex),coord,roughness).rgb;
    rgb=rgb*rgb;
    rgb=rgb/(1.14-rgb);
    rgb=mix(rgb,vec3(dot(rgb,vec3(.22,.68,.1))),.79);
    return rgb*vec3(.105,.144,.154)+vec3(.018,.026,.029)*altitude;
}
float line(float distance,float width,float edge){return 1.-smoothstep(width,width+edge,abs(distance));}
void main(){
    vec3 ray=normalize(view[3].xyz+screen.x*view[1].xyz/view[1].w+screen.y*view[2].xyz/view[2].w);
    vec3 eye=view[0].xyz;
    float time=view[0].w;
    vec3 light=vec3(.0);
    vec2 point=eye.xz-ray.xz*(eye.y/min(-.001,ray.y));
    float radius=length(point);
    float dx=max(.001,length(fwidth(point))*.46);
    if(view[3].w>.5) {
        float shade=.047+.027*clamp(.45+screen.y,0.,1.);
        if(ray.y<-.001) {
            vec2 grid=abs(fract(point*2.+.5)-.5)*.5;
            float lines=1.-smoothstep(.001,.001+dx,min(grid.x,grid.y));
            float shadow=texture(sampler2D(shadow_map,smooth_tex),bufferUV(point/6.5)).r;
            float ground=(.095+.019*lines)*(1.-.46*shadow);
            ground*=occlusion(point);
            shade=mix(shade,ground,1.-smoothstep(3.,9.,radius));
        }
        result=vec4(film(vec3(.87,.94,1.)*shade*(1.-.16*dot(screen,screen))),1.);
        return;
    }
    vec2 uv=point*.227;
    vec3 grain=texture(sampler2D(concrete,tile),uv).rgb;
    float wear=texture(sampler2D(wet,tile),uv).r;
    if(ray.y>-.01||max(abs(point.x),abs(point.y))>7.96) {
        if(ray.y>-.017) {
            light=city(ray,1.85);
            light+=vec3(.009,.018,.020)*exp(-abs(ray.y+.014)*7.);
        } else {
            float ripple=.011*sin(screen.y*723.+sin(screen.x*21.+time*.73))+.013*(noise(floor(screen*vec2(69.,591.)))-.5);
            light=city(normalize(vec3(ray.x+ripple,abs(ray.y+.025)*.8+ripple,ray.z)),3.6)*.29+vec3(.007,.012,.014);
        }
    } else {
        vec2 bumps=grain.rg-.5;
        float moisture=smoothstep(.31,.75,1.-wear+.21*sin(point.y*2.1+sin(point.x))+.12);
        vec2 grid=abs(fract(point/2.+.5)-.5)*2.;
        float seam=line(min(grid.x,grid.y),.004,dx);
        float paint=line(max(abs(point.x),abs(point.y))-5.07,.052,dx)*smoothstep(.33,.63,grain.b);
        vec3 base=mix(vec3(.037,.044,.048),vec3(.39,.29,.13),paint);
        base*=.06+grain.b*1.33;
        base*=1.-seam*.79;
        vec3 normal=normalize(vec3(bumps.x*.47,1.,bumps.y*.47));
        vec3 reflectedRay=reflect(ray,normal);
        vec3 env=city(reflectedRay,3.4)*.61;
        float fresnel=pow(1.-max(0.,dot(-ray,normal)),3.);
        vec3 blue=vec3(.49,.64,.68),red=vec3(.96,.55,.24);
        vec3 halfLight=normalize(normalize(vec3(-.45,.77,-.57))-ray);
        vec3 lamps=vec3(.38,.49,.52)*pow(max(0.,dot(halfLight,normal)),26.);
        for(int side=0;side<2;side++) {
            float signum=side==0?-1.:1.;
            vec3 delta=vec3(signum*3.6-point.x,1.5,-4.7-point.y);
            float lobe=max(0.,dot(normalize(delta),reflectedRay));
            lamps+=(side==0?blue:red)*(.14*pow(lobe,8.)+.84*pow(lobe,95.));
        }
        vec2 reflectUV=bufferUV(screen)+bumps*vec2(.064,.17);
        vec4 mirror=texture(sampler2D(reflected,smooth_tex),reflectUV);
        mirror+=texture(sampler2D(reflected,smooth_tex),reflectUV+vec2(.003,-.012));
        mirror+=texture(sampler2D(reflected,smooth_tex),reflectUV+vec2(-.003,.012));
        mirror/=3.;
        vec2 shadeUV=bufferUV(point/6.5);
        float shadow=0.;
        for(int sample_id=0;sample_id<9;sample_id++) {
            vec2 offset=vec2(sample_id%3-1,sample_id/3-1)*.0022;
            shadow+=texture(sampler2D(shadow_map,smooth_tex),shadeUV+offset).r/9.;
        }
        float ao=occlusion(point);
        float shine=(.18+.82*moisture)*(1.-paint*.45);
        light=base*(.64+.33*normal.y)*(1.-.59*shadow);
        light+=shine*((env+lamps)*(.21+fresnel)*(1.-mirror.a)+mirror.rgb*mirror.rgb*.48);
        light+=.009*(blue*max(0.,-point.x)+red*max(0.,point.x))*smoothstep(2.,7.,radius);
        light*=ao;
    }
    float vignette=1.-.34*dot(screen,screen);
    result=vec4(film(light*max(.25,vignette))+(noise(screen*1900.)-.5)*.012,1.);
}
@end
@program plane vs_plane fs_plane

@fs fs_privacy
@include_block lighting
layout(binding=2) uniform redaction {
    vec4 heads[2];
};
layout(binding=0) uniform texture2D frame_image;
layout(binding=0) uniform sampler frame_sampler;
in vec2 screen;
out vec4 result;
void main() {
    vec2 uv=bufferUV(screen);
    vec4 frame=textureLod(sampler2D(frame_image,frame_sampler),uv,0.);
    vec3 image=frame.rgb;
    float dist0=length((screen-heads[0].xy)/heads[0].zw);
    float dist1=length((screen-heads[1].xy)/heads[1].zw);
    float mask=(1.-frame.a)*(1.-smoothstep(.74,1.11,min(dist0,dist1)));
    if(mask>.0) {
        vec2 radius=(dist0<dist1?heads[0].zw:heads[1].zw)*.263;
        vec3 sum=vec3(0.);
        vec2 offset=vec2(.17,0.);
        float total=0.;
        for(int index=0;index<32;index++) {
            offset=mat2(-.73737,.67549,-.67549,-.73737)*offset;
            float weight=1.-float(index)*.023;
            sum+=textureLod(sampler2D(frame_image,frame_sampler),uv+offset*radius*sqrt(float(index)+1.),0.).rgb*weight;
            total+=weight;
        }
        image=mix(image,sum/total,mask);
    }
    result=vec4(image,1.);
}
@end
@program privacy vs_plane fs_privacy

@vs vs_ink
in vec2 coord;
in vec2 texcoord;
in vec4 fill;
out vec2 uv;
out vec4 tint;
void main(){
    gl_Position=vec4(coord,0.,1.);
    uv=texcoord;
    tint=fill;
}
@end
@fs fs_ink
layout(binding=0) uniform texture2D letters;
layout(binding=0) uniform sampler type_sampler;
in vec2 uv;
in vec4 tint;
out vec4 result;
void main(){
    float dist=texture(sampler2D(letters,type_sampler),uv).r;
    float edge=clamp(.61*fwidth(dist),.016,.38);
    float alpha=uv.x<-.5?1.:smoothstep(.5-edge,.5+edge,dist);
    result=vec4(tint.rgb,tint.a*alpha);
}
@end
@program ink vs_ink fs_ink
