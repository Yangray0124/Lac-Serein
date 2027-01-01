// Wind for all plants. Tools/wind.cmake puts this file in front of the engine's own wind function.
// Gusts are eddies carried along by the mean wind (Taylor's frozen turbulence), so a gust visibly crosses the valley.
// Stems and boughs answer as damped springs: they lag behind slow gusts and swing at their own pitch in fast ones.
#ifndef RT_WIND
#define RT_WIND
// Wavelengths of 150, 78, 41, 23 and 12 m: radians per metre, cosine and sine of the angle to the mean wind, share of its speed.
static const float4 RT_GUST[5]={{0.04189,0.9838,0.1790,0.20},{0.08055,0.9394,-0.3429,0.19},{0.15325,0.8678,0.4969,0.17},{0.27318,0.7776,-0.6288,0.13},{0.52360,0.6216,0.7833,0.09}};
static const float RT_PHASE[5]={0,1.9,4.1,2.6,5.2};

float2 rtWindWay() {
    float2 wind=GetWeather().wind.direction.xz;
    return wind/max(length(wind),1e-4);
}
// Change of wind speed as a share of its mean, as felt by a spring with this pitch (radians per second) and damping.
float rtGust(float2 at,float time,float pitch,float damping) {
    float2 wind=rtWindWay();
    float sum=0;
    for(uint i=0;i<5;i++) {
        float4 g=RT_GUST[i];
        float2 way=float2(wind.x*g.y-wind.y*g.z,wind.x*g.z+wind.y*g.y);
        float omega=g.x*GetWeather().wind.speed*g.y;
        float r=omega/pitch, a=1-r*r, b=2*damping*r, s, c;
        sincos(g.x*dot(way,at)-omega*time+RT_PHASE[i],s,c);
        sum+=g.w*(s*a+c*b)/(a*a+b*b);
    }
    return sum;
}
// The same gusts without inertia, for grass and for the light bands on it.
float rtBreeze(float2 at,float time) {
    float2 wind=rtWindWay();
    float sum=0;
    for(uint i=1;i<5;i++) {
        float4 g=RT_GUST[i];
        sum+=g.w*sin(g.x*(dot(float2(wind.x*g.y-wind.y*g.z,wind.x*g.z+wind.y*g.y),at)-GetWeather().wind.speed*g.y*time)+RT_PHASE[i]);
    }
    return sum;
}
float3 rtStem(float2 root,float above,float height,float seed,float time,out float gust) {
    float2 wind=rtWindWay(), across=float2(-wind.y,wind.x);
    float speed=GetWeather().wind.speed;
    // Measured sway of conifers: f = 0.0948 + 3.4317 d/h^2 (Moore and Maguire 2004), with 1.7 cm of trunk per metre of height.
    float pitch=6.2832*(.0948+5.83/height);
    gust=rtGust(root,time,pitch,.12);
    // Drag grows with the square of the speed. For small changes that is twice the change.
    float push=.0065*speed*speed*height/18;
    float lean=push*max(0,1+2*gust);
    // Eddies smaller than those in the list keep the stem ringing at its own pitch, in a narrow ellipse.
    float ring=push*(.24+.16*sin(.23*time+19*seed));
    float up=saturate(above/height), bend=up*up*(1.5-.5*up);
    float2 move=bend*(wind*(lean+ring*sin(pitch*time+40*seed))+across*.55*ring*sin(1.06*pitch*time+71*seed));
    // The stem keeps its length, so the top sinks as it leans.
    return float3(move.x,-.6*dot(move,move)/max(above,1),move.y);
}
// How far a blade or stone has risen, from 0 to 1. Each comes and goes at a distance that depends on its rank,
// so no ring shows on the ground. share() in Game/Meadow.h must agree with this.
float rtPresence(uint pack,float rank,float d) {
    float4 r=float4(pack&255,(pack>>8)&255,(pack>>16)&255,pack>>24)*1.5;
    float last=r.w-(r.w-r.z)*sqrt(saturate(rank));
    float shown=saturate((last-d)/(.16*last));
    if(r.y>0) {
        float first=r.y-(r.y-r.x)*sqrt(saturate(1-rank));
        shown=min(shown,saturate((d-first)/(.16*first)));
    }
    return shown*shown*(3-2*shown);
}
// Distances for trees count height only beyond 55 m. reach() in Game/Vegetation.h does the same.
float rtReach(float3 at) {
    float3 way=at-GetCamera().position;
    return length(float3(way.xz,max(0,abs(way.y)-55)));
}
// Opacity of one tree on its flat views. swap is the vertex alpha: the distance in metres / 255 at which the modelled
// tree is complete, or 1 on the merged far crowns. Bits for opacity travel in the instance pointer, as in the engine.
uint rtTreeFade(uint poi,ShaderGeometry mesh,ShaderMaterial material,uint index,float4 pos,float swap,out bool gone) {
    gone=false;
    [branch] if(material.userdata.x!=0x54524545u || mesh.vb_uvs<0 || mesh.vb_tan<0) return poi;
    float2 code=lerp(mesh.uv_range_min,mesh.uv_range_max,bindless_buffers_float4[descriptor_index(mesh.vb_uvs)][index].zw);
    float2 plane=bindless_buffers_float4[descriptor_index(mesh.vb_tan)][index].xz;
    float2 root=pos.xz-normalize(plane)*(code.x-.5)*32;
    // Measured at the foot, so all corners of a card agree.
    float d=rtReach(float3(root.x,pos.y-pos.w*code.y*64,root.y)), shown=1;
    if(d>1000) return poi;
    // Far away every tree changes to the merged crowns at a distance of its own.
    float far=650+170*frac(dot(root,float2(.0371,.0593)));
    if(swap>.995) shown=(d-.94*far)/(.06*far);
    else {
        shown=(1.06*far-d)/(.06*far);
        // The object is slightly see-through while its grove has modelled trees.
        float close=swap*255;
        if((poi>>28)>0) shown=min(shown,(d-.92*close)/(.08*close));
    }
    // A little past the end the whole card can be dropped without tearing it.
    gone=shown<-.5;
    return (poi & 0x0fffffffu) | (uint((1-saturate(shown))*15) << 28);
}
// Grass bends with the gust that passes over it.
float3 rtBow(float3 pos,float weight,float time) {
    float speed=GetWeather().wind.speed, gust=rtBreeze(pos.xz,time);
    float2 wind=rtWindWay(), across=float2(-wind.y,wind.x);
    float bow=clamp(.17*speed*(1+1.5*gust),0,1.9);
    float shiver=sin(time*(5.5+speed*.35)+dot(pos.xz,float2(2.3,1.7)))*.05*speed*(1+gust);
    float2 move=weight*(wind*(bow+.6*shiver)+across*shiver);
    return float3(move.x,-.17*weight*bow*bow,move.y);
}
float3 rtPlantWind(ShaderGeometry mesh,ShaderMaterial material,uint index,float4x4 place,float3 pos,float weight,float time) {
    uint kind=material.userdata.y;
    float speed=GetWeather().wind.speed;
    float2 wind=rtWindWay(), across=float2(-wind.y,wind.x);
    [branch] if(kind==0) {
        // Grass and low shrubs have next to no inertia. They lie down and rise with the passing gust.
        if(weight<=0 || distance(pos,GetCamera().position)>130) return 0;
        return rtBow(pos,weight,time);
    }
    [branch] if(kind==6) {
        // People shift their weight. Those who cheer bob up and down. The weight grows with the height, so feet and seats rest.
        if(weight<=0 || distance(pos,GetCamera().position)>90) return 0;
        float3 stand=mul(place,float4(0,0,0,1)).xyz;
        float self=frac(dot(stand.xz,float2(.737,.371))), t=time*(.75+.5*self)+50*self;
        float3 side=normalize(mul(place,float4(1,0,0,0)).xyz), front=normalize(mul(place,float4(0,0,1,0)).xyz);
        float3 move=weight*(side*(.040*sin(.61*t)+.018*sin(1.73*t+1))+front*(.030*sin(.47*t+2)));
        if(material.userdata.z==1) {
            float hop=abs(sin(3.6*t+6*self));
            move.y+=weight*.075*hop*saturate(.4+sin(.37*t+3));
        }
        return move;
    }
    if(mesh.vb_uvs<0) return 0;
    float2 code=lerp(mesh.uv_range_min,mesh.uv_range_max,bindless_buffers_float4[descriptor_index(mesh.vb_uvs)][index].zw);
    [branch] if(kind==7) {
        // Leaves that fall from the trees. They live in a box around the camera (place) and come back in on the far side when they leave it.
        // code holds two random numbers, pos is a corner of the leaf around its own middle. See Momiji.h.
        float3 centre=place._m03_m13_m23, local=pos-centre, box=float3(46,17,46), eye=GetCamera().position;
        float3 luck=frac(code.xyx*float3(1,1,57.31)+code.yxy*float3(0,0,31.7)), more=frac(luck.zxy*float3(7.13,11.9,5.7)+.37);
        float3 at=luck*box;
        at.y-=time*(.55+.55*more.x);
        at.xz+=wind*speed*(.28+.22*more.y)*time+.42*float2(sin(time*(1.1+more.z)+40*luck.x),cos(time*(.9+more.x)+40*luck.z));
        float3 rel=(frac((at-eye)/box)-.5)*box;
        float d=length(rel);
        // None on the lens, and none that appears out of nothing.
        float size=smoothstep(1.1,3.2,d)*(1-smoothstep(.40,.49,max(max(abs(rel.x)/box.x,abs(rel.z)/box.z),abs(rel.y)/box.y)));
        float a=time*(1.6+3.1*more.y)+40*luck.y, b=time*(.7+1.2*more.z)+40*luck.z;
        float3 q=float3(local.x,local.y*cos(a)-local.z*sin(a),local.y*sin(a)+local.z*cos(a));
        q=float3(q.x*cos(b)+q.z*sin(b),q.y,-q.x*sin(b)+q.z*cos(b));
        return eye+rel+q*size-pos;
    }
    [branch] if(kind>=4) {
        // code holds the rank and the height within the tile.
        float d=distance(pos,GetCamera().position), shown=rtPresence(material.userdata.z,code.x,d);
        float3 move=-float3(0,length(mul(place,float4(0,code.y,0,0)).xyz)+.12,0)*(1-shown);
        // Bend the tile over domes and hollows. plant() in Game/Meadow.h packs the curvatures.
        float2 off=pos.xz-place._m03_m23;
        float pack=place._m21*16384;
        move.y+=place._m01*off.x*off.x+(floor(pack)+.5)/16384*off.y*off.y+(frac(pack)/7.9-.0625)*off.x*off.y;
        [branch] if(kind==4) {
            float2 edge=lerp(mesh.uv_range_min,mesh.uv_range_max,bindless_buffers_float4[descriptor_index(mesh.vb_uvs)][index].xy);
            // Never thinner than about a pixel: nine tenths of one, so fewer blades cover the same ground farther out.
            float pixel=2/(GetCamera().projection._22*max(1,(float)GetCamera().internal_resolution.y));
            float wide=clamp(.45*pixel*d/asfloat(material.userdata.w),1,6)*saturate(shown*4);
            move+=mul(place,float4(edge.x,0,edge.y,0)).xyz*(wide-1);
            // Blades move less than a pixel out there. The light bands in SurfacePolicy.hlsli carry on.
            if(weight>0 && d<80) move+=rtBow(pos,weight*shown*saturate((80-d)/25),time);
        }
        return move;
    }
    float height=code.y*64;
    [branch] if(kind==2) {
        // Flat views share one mesh per grove. The code holds the way back to the trunk.
        if(weight<=0 || height<1 || distance(pos,GetCamera().position)>650) return 0;
        float2 plane=bindless_buffers_float4[descriptor_index(mesh.vb_tan)][index].xz;
        float2 root=pos.xz-normalize(plane)*(code.x-.5)*32;
        float gust;
        return rtStem(root,height,height,frac(dot(root,float2(.137,.371))),time,gust);
    }
    float3 root=mul(place,float4(0,0,0,1)).xyz;
    height*=length(mul(place,float4(0,1,0,0)).xyz);
    float seed=frac(dot(root.xz,float2(.137,.371)));
    float gust;
    float3 move=rtStem(root.xz,pos.y-root.y,height,seed,time,gust);
    [branch] if(weight>0) {
        float soft=floor(code.x), beat=frac(code.x);
        // Every bough is a shorter, faster spring on the moving stem.
        float pitch=6.2832*lerp(2.0,.85,saturate(height/24))*(.75+.5*beat);
        float force=max(0,1+2*gust);
        float swing=(.030+.007*soft)*speed*clamp(height/15,.5,1.4)*weight;
        float ring=.35+.35*force, turn=pitch*time+40*beat+17*seed;
        float2 flat=wind*(.55*force+.45*ring*sin(turn))+across*.40*ring*sin(.83*turn+2);
        move+=swing*float3(flat.x,.85*ring*sin(.93*turn+1)-.18*force,flat.y);
        [branch] if(kind==1) {
            // Loose leaves flutter fast, birch most of all.
            float3 phase=time*(8+4*beat+speed*.4)+dot(pos,float3(4.3,3.1,3.7))+float3(0,2.1,4.2);
            move+=sin(phase)*weight*(.0035+.0050*soft)*speed*(.5+.5*force);
        }
    }
    return move;
}
#endif
