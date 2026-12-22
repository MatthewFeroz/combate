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
    vec4 muscle;
    vec4 face_anchor;
    vec4 reaction;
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
out vec3 bind_normal;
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
    float passMode=camera[0].w;
    if(passMode>1.5) {
        world=rotateBy(spin,position)+offset;
        surface=normal;rest=position;bind_normal=normal;coordinates=tex;pigment=color;eye=camera[0].xyz;
        mode=vec4(passMode,camera[3].w,camera[4].w,tension.z);from_center=vec3(0.);
        gl_Position=vec4((world.xz+vec2(.53,.72)*world.y)/6.5,.5-world.y*.1,1.);
        return;
    }
    float load=position.x>0.?tension.x:tension.y;
    float ribs=smoothstep(1.03,1.31,position.y)*(1.-smoothstep(1.4,1.54,position.y))*(1.-smoothstep(.13,.24,abs(position.x)));
    vec2 drivers=position.x>0.?articulation.xy:articulation.zw;
    float amount=correction.w>.7?drivers.y:correction.w>.23?drivers.x:load;
    vec3 corrected=position+correction.xyz*(amount*.0254);
    vec2 effort=position.x>0.?muscle.xz:muscle.yw;
    vec3 reliefNormal=normal+flex.xyz*mix(amount,effort.x,smoothstep(.01,.22,flex.w));
    if(color.w<.5/255.&&position.y>face_anchor.y-.045&&face_anchor.w>0.) {
        vec3 local=(position-face_anchor.xyz)/face_anchor.w;
        float front=smoothstep(.042,.082,local.z);
        float eye=1.-smoothstep(.012,.027,abs(abs(local.x)-.033));
        float lid=local.x>0.?reaction.x:reaction.y;
        float pinch=(.088-local.y)*(1.-smoothstep(.006,.017,abs(local.y-.088)));
        float brow=1.-smoothstep(.002,.016,abs(local.y-.108));
        float jaw=(1.-smoothstep(.012,.035,local.y))*(1.-smoothstep(.023,.06,abs(local.x)));
        float cheek=1.-smoothstep(.006,.026,abs(local.y-.061));
        float wince=reaction.z+sign(local.x)*reaction.w*.25;
        vec3 shift=vec3(.0027*jaw*reaction.w,eye*(.73*lid*pinch+(.0025*cheek-.003*brow)*wince)-.005*jaw*reaction.z,.002*eye*cheek*wince-.0018*jaw*reaction.z);
        corrected+=shift*(front*face_anchor.w);
        reliefNormal.y+=front*eye*(.14*(brow-cheek)*wince+.11*lid);
    }
    if(abs(color.w*255.-1.)<.5) {
        float along=(position.y-.72*face_anchor.w)/.21;
        float quad=effort.y*max(0.,1.-along*along)*smoothstep(.0,.68,normal.z);
        reliefNormal.y+=quad*along*.24;
        reliefNormal.x+=quad*sign(position.x)*.075;
    }
    if(camera[3].w==0.&&abs(color.w*255.-3.)<.5) {
        float fringe=smoothstep(.073,.113,position.z)*(1.-smoothstep(1.73,1.8,position.y));
        corrected.y-=.016*fringe;
        corrected.z+=.003*fringe;
    }
    world=rotateBy(spin,corrected+normal*(flex.w*.0254*effort.x+.009*ribs*tension.w))+offset;
    surface=rotateBy(spin,reliefNormal);
    rest=position;
    bind_normal=normal;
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
layout(binding=3) uniform contact_marks {
    vec4 expression;
    vec4 stains[12];
    vec4 smears[12];
    vec4 directions[12];
};
layout(binding=0) uniform texture2D albedo;
layout(binding=1) uniform texture2D relief;
layout(binding=2) uniform texture2D key_shadow;
layout(binding=0) uniform sampler cloth_sampler;
in vec2 coordinates;
in vec3 world;
in vec3 surface;
in vec4 pigment;
in vec3 rest;
in vec3 bind_normal;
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
    vec3 bindDx=dFdx(rest),bindDy=dFdy(rest);
    float footprint=max(length(bindDx),length(bindDy));
    float fibre=1.-smoothstep(.00065,.0026,footprint);
    float grain=mix(.5,noise(floor(rest.xy*530.)+rest.z*93.),fibre);
    vec2 diffuseUV=coordinates;
    if(kind==0.&&mode.y<.5) {
        float longitude=atan(rest.x,rest.z-.020343);
        float height=rest.y-1.576352;
        float center=abs(longitude)-.30;
        float lid=1.-smoothstep(.085,.176,abs(center));
        float close=rest.x>0.?expression.x:expression.y;
        float eyeLine=.086-.002*center;
        height+=close*lid*(1.-smoothstep(.004,.019,abs(height-eyeLine)))*smoothstep(-.0007,.0007,height-eyeLine)*.010;
        height+=expression.z*lid*.003*(1.-smoothstep(.002,.013,abs(height-.107)));
        height+=expression.z*.003*(1.-smoothstep(.12,.32,abs(longitude)))*(1.-smoothstep(.001,.014,abs(height-.02)));
        vec2 portrait=vec2(.5+longitude*.3125,(.192-height)/.24);
        diffuseUV=vec2(.5,2./3.)+clamp(portrait,.008,.992)*vec2(.5,1./3.);
    }
    vec3 texel=texture(sampler2D(albedo,cloth_sampler),diffuseUV).rgb;
    if(kind==0.&&mode.y<.5) texel=mix(vec3(176.,126.,101.)/255.,texel,smoothstep(.004,.030,rest.z)*smoothstep(1.53,1.56,rest.y));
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
    float cloth=fabric+knit;
    float sheen=0.,crease=0.;
    if(cloth>.5&&mode.x<.5) {
        float restArea=length(cross(bindDx,bindDy));
        float compression=1.-smoothstep(.69,.99,length(cross(dx,dy))/max(restArea,1.e-10));
        float resolved=1.-smoothstep(.004,.016,footprint);
        float bias=rest.x+rest.z*.55;
        float phase=rest.y*(149.+knit*45.)+bias*29.+1.6*sin(bias*35.+rest.y*14.);
        float ridge=sin(phase)+.28*sin(2.*phase);
        float yarn=sin((rest.y+.43*bias)*1820.)*fibre;
        normal=normalize(normal+bitangent*(.16*ridge*compression*resolved+.033*yarn));
        sheen=(.006+.012*knit)*(1.-abs(dot(view,tangent)))*(.84+.16*yarn);
        crease=.11*compression*resolved*max(0.,cos(phase));
    }
    vec3 geometric=normalize(cross(dx,dy)+vec3(1e-12));
    if(dot(geometric,view)<0.) geometric=-geometric;
    float backfold=knit*(1.-smoothstep(-.13,.16,dot(normal,view)));
    normal=normalize(mix(normal,geometric,backfold));
    if(kind==4.) {
        float seam=coordinates.x*2.;
        float thread=.87+.13*grain+.025*fibre*cos(rest.y*1750.);
        color=(mode.y<.5?vec3(.015,.019,.024):vec3(.438,.412,.368))*thread;
        float stitch=(seam-.25)*24.;
        color*=.72+.28*smoothstep(.02,.15,seam)-.26*exp(-stitch*stitch);
    }
    if(fabric>.5) {
        color=mix(color,vec3(dot(color,vec3(.25,.65,.10))),.53)*(.63+.11*grain);
        if(mode.y>.5) color*=mix(vec3(.37,.33,.31),vec3(.055,.065,.074),smoothstep(.84,.97,rest.y));
        else color*=vec3(.91,.86,.77);
    }
    color*=1.-crease;
    vec2 shadeUV=bufferUV((world.xz+vec2(.53,.72)*world.y)/6.5);
    float visibility=1.;
    if(mode.x<.5) {
        const vec2 taps[5]=vec2[5](
            vec2(0.,0.),
            vec2(-0.00037607, 0.00034449),
            vec2( 0.00006309,-0.00071848),
            vec2( 0.00053751, 0.00070091),
            vec2(-0.00100733,-0.00016025)
        );
        for(int sample_id=0;sample_id<5;sample_id++) {
            float blocker=textureLod(sampler2D(key_shadow,cloth_sampler),shadeUV+taps[sample_id],0.).g*3.;
            visibility-=.168*smoothstep(.021,.067,blocker-world.y);
        }
    }
    float ambient=.24+.19*normal.y;
    float fresnel=pow(1.-max(0.,dot(normal,view)),3.0);
    vec3 key=normalize(vec3(-.53,1.,-.72));
    vec3 left=normalize(vec3(-.85,.39,-.68)),right=normalize(vec3(.94,.54,-.64));
    float spec=.009+sheen+skin*(.041+.061*mode.w)+leather*.041+hair*.008;
    float power=22.+skin*50.+leather*54.;
    float gain=max(0.,(dot(normal,key)+.15*skin)/(1.+.15*skin));
    vec3 irradiance=vec3(.029,.034,.042)+vec3(.24,.29,.36)*ambient;
    vec3 bounce=normalize(vec3(.33,.66,.62));
    irradiance+=vec3(.68,.66,.61)*max(0.,dot(normal,bounce));
    irradiance+=vec3(1.37,1.31,1.23)*gain*visibility;
    irradiance+=cyan*max(dot(normal,left),0.)*.71+orange*max(dot(normal,right),0.)*.93;
    irradiance+=skin*vec3(.26,.066,.035)*smoothstep(-.4,.6,dot(normal,key))*(1.-gain);
    float stain=0.,wet=0.;
    if(mode.x<.5&&stains[0].w>0.) {
        for(int index=0;index<12;index++) {
            if(stains[index].w<=0.) break;
            vec3 offset=rest-stains[index].xyz;
            vec3 trail=smears[index].xyz;
            float along=clamp(dot(offset,trail)/max(.000001,dot(trail,trail)),0.,1.);
            offset-=along*trail;
            float age=smears[index].w;
            float wick=cloth*min(1.,sqrt(age*.58));
            float width=1.-.70*smoothstep(0.,.68,along)+.21*smoothstep(.85,1.,along);
            float radius=stains[index].w*(width+.36*wick)*(.88+.24*grain);
            vec3 outward=directions[index].xyz;
            float depth=dot(offset,outward);
            offset-=outward*depth;
            vec3 warp=vec3(.28,1.,.11);
            warp-=outward*dot(outward,warp);
            offset-=warp*(dot(offset,warp)*.19*wick);
            float facing=smoothstep(-.28,.24,dot(bind_normal,outward));
            float cover=facing*(1.-smoothstep(.014,.031+cloth*.012,abs(depth)));
            cover*=1.-smoothstep(.39-.26*wick,1.,dot(offset,offset)/(radius*radius));
            stain=max(stain,cover);
            float absorbed=wick*smoothstep(.09,.68,dot(offset,offset)/(radius*radius));
            wet=max(wet,cover*(1.-absorbed)*directions[index].w/(1.+age*(.18+cloth*2.5)));
        }
        vec3 pigmentWet=mix(vec3(.074,.006,.008),vec3(.214,.004,.007),wet);
        color=mix(color,pigmentWet*mix(vec3(1.),.19+color*1.3,cloth),stain*.96);
        spec+=wet*(.076-.067*cloth);
    }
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
    float face=skin*step(.5,mod(mode.y,2.))*(1.-smoothstep(.101,.126,abs(rest.x)))*smoothstep(1.609,1.655,rest.y);
    result=vec4(film(shading),mode.x==0.?1.-face*(1.-.94*stain):1.);
}
@end
@program actor vs_actor fs_actor

@vs vs_drop
in vec3 projected;
in vec3 detail;
out vec3 droplet;
void main() {
    gl_Position=vec4(projected.xy,projected.z-.08,projected.z);
    droplet=detail;
}
@end
@fs fs_drop
in vec3 droplet;
out vec4 result;
void main() {
    float dist=dot(droplet.xy,droplet.xy);
    if(dist>1.) discard;
    float glint=max(0.,1.-length(droplet.xy-vec2(.19,.32))*2.7);
    float wet=abs(droplet.z);
    vec3 tint=mix(vec3(.21,.026,.028),vec3(.44,.044,.041),wet)+max(0.,droplet.z)*vec3(.21,.022,.017);
    result=vec4(tint*(1.-.29*dist)+wet*glint*vec3(.22,.105,.09),.98-.47*smoothstep(.52,1.,dist));
}
@end
@program spray vs_drop fs_drop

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
    if(ray.y>-.01||max(abs(point.x),abs(point.y))>7.96) {
        if(ray.y>-.017) {
            light=city(ray,1.85);
            light+=vec3(.009,.018,.020)*exp(-abs(ray.y+.014)*7.);
        } else {
            float ripple=.011*sin(screen.y*723.+sin(screen.x*21.+time*.73))+.013*(noise(floor(screen*vec2(69.,591.)))-.5);
            light=city(normalize(vec3(ray.x+ripple,abs(ray.y+.025)*.8+ripple,ray.z)),3.6)*.29+vec3(.007,.012,.014);
        }
    } else {
        vec2 uv=point*.227;
        vec3 grain=texture(sampler2D(concrete,tile),uv).rgb;
        float wear=texture(sampler2D(wet,tile),uv).r;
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
        vec4 mirror=vec4(0.);
        if(view[4].w<.5) {
            vec2 reflectUV=bufferUV(screen)+bumps*vec2(.064,.17);
            mirror=texture(sampler2D(reflected,smooth_tex),reflectUV);
            mirror+=texture(sampler2D(reflected,smooth_tex),reflectUV+vec2(.003,-.012));
            mirror+=texture(sampler2D(reflected,smooth_tex),reflectUV+vec2(-.003,.012));
            mirror/=3.;
        }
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
