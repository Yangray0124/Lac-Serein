#pragma once
#include "Car.h"
#include "Lighting.h"
#include "Mixer.h"
#include "Debris.h"
#include <random>

namespace alpine {
// What cars leave behind: rubber on the road, flames from the exhaust, tyre smoke, dust and sparks.
struct Effects {
    using P=DirectX::XMFLOAT3;
    using Mesh=wi::scene::MeshComponent;
    using Mat=wi::scene::MaterialComponent;
    using Scene=wi::scene::Scene;
    static constexpr int most=6;

    // Rubber on the road. Every piece is a quad of its own in a ring of meshes, so the oldest marks make room for new ones.
    static constexpr int pieces=256,chunks=28;
    static constexpr float stride=.5f,lift=.022f;
    struct Chunk {
        Entity mesh{},object{};
        std::vector<Mesh::Vertex_POS32W> at;
        std::vector<uint32_t> tone;
        P low{},high{};
        // Frames still to be sent, so that both buffers of the engine hold the same shape.
        mutable int fresh=0;
        bool used=false;
    } ring[chunks];
    int chunk=0,piece=-1;
    struct Track_ { bool on=false; int chunk=0,piece=0; P left{},right{}; float power=0,run=0; double x=0,z=0; } wheels[most][4];

    // Flames. All sprites exist from the start, and those not in use have no size.
    static constexpr int sprites=6,frames=8;
    Entity flameMesh{},flameObject{},light{};
    std::vector<Mesh::Vertex_POS32W> flameAt;
    mutable int flameFresh=0;
    struct Burn {
        float power=0,hold=0,loaded=0,wait=.1f,shift=0;
        int gear=1,queue=0;
        int frame[sprites]{};
        float spin[sprites]{},stretch=1;
    } burns[most];

    // Tyre smoke or dust behind each rear wheel of the player, and sparks from metal on stone.
    Entity smoke[2]{},sparks{};
    float glow=0,scratch=0;
    Debris debris;
    std::minstd_rand dice{7};
    float chance() {return std::uniform_real_distribution<float>(0,1)(dice);}

    static P add(P a,P b,float k=1) {return {a.x+b.x*k,a.y+b.y*k,a.z+b.z*k};}

    // How hard a wheel rubs over the road, from 0 to 1. Wheels: front left, front right, rear left, rear right.
    static float grind(const Machine &c,int wheel) {
        const float v=hypotf(c.speed,c.slide);
        if(c.gap>.05f || c.held) return 0;
        if(wheel<2) {
            // A front wheel leaves a mark when it slides sideways or almost locks.
            const float lock=.45f*ramp(.75f,1,c.brake)*ramp(12,30,v)*(1-ramp(60,80,v));
            return std::max(lock,.7f*ramp(.10f,.22f,fabsf(c.slipFront))*ramp(4,10,v)*(1-c.drift));
        }
        const float slide=ramp(.085f,.21f,fabsf(c.slipRear))*ramp(3,9,v),start=.62f*ramp(.6f,.95f,c.throttle)*(1-ramp(6,13,v))*ramp(.2f,1.5f,v)*(c.speed>0);
        // The wheels on the outside carry more.
        const float load=1+std::clamp(c.ay*.022f,-.35f,.35f)*(wheel==2?1.f:-1.f);
        return std::clamp(std::max({slide,start,c.hand*ramp(6,12,v)*.6f*(1-c.throttle)})*load,0.f,1.f);
    }

    void create(Scene &s) {
        debris.create(s,!Map::alps(),Quality::built==Quality::Low?.4f:Quality::built==Quality::Medium?.7f:1.f);
        const auto skin=s.Entity_CreateMaterial("Tyre marks");
        auto &mat=*s.materials.GetComponent(skin);
        Circuit::map(mat,Mat::BASECOLORMAP,"Skid.dds");
        mat.userBlendMode=wi::enums::BLENDMODE_ALPHA;
        mat.SetUseVertexColors(true);
        mat.SetBaseColor({.011f,.0105f,.011f,1});
        mat.SetRoughness(.66f); mat.SetReflectance(.03f);
        mat.SetDoubleSided(true);
        for(auto &c:ring) {
            c.mesh=s.Entity_CreateMesh("Tyre marks");
            auto &m=*s.meshes.GetComponent(c.mesh);
            m.vertex_positions.resize(pieces*4); m.vertex_normals.assign(pieces*4,{0,1,0});
            m.vertex_colors.assign(pieces*4,0x00ffffffu);
            c.at.resize(pieces*4); c.tone.assign(pieces*4,0x00ffffffu);
            for(int k=0;k<pieces;k++) {
                const float v=(k*7%4)*.25f;
                for(int j=0;j<4;j++) m.vertex_uvset_0.push_back({float(j%2),v+(j/2)*.25f});
                const uint32_t a=uint32_t(k)*4;
                m.indices.insert(m.indices.end(),{a,a+2,a+1,a+1,a+2,a+3});
            }
            finish(s,m,skin);
            c.object=s.Entity_CreateObject("Tyre marks");
            auto &o=*s.objects.GetComponent(c.object);
            o.meshID=c.mesh; o.SetCastShadow(false); o.SetRenderable(false);
            o.draw_distance=900;
        }

        const auto fire=s.Entity_CreateMaterial("Exhaust flame");
        auto &hot=*s.materials.GetComponent(fire);
        hot.shaderType=Mat::SHADERTYPE_UNLIT;
        hot.userBlendMode=wi::enums::BLENDMODE_ADDITIVE;
        Circuit::map(hot,Mat::BASECOLORMAP,"Flame.png");
        hot.SetBaseColor({8,7.4f,6.8f,1});
        hot.SetDoubleSided(true);
        flameMesh=s.Entity_CreateMesh("Exhaust flame");
        auto &m=*s.meshes.GetComponent(flameMesh);
        const int all=most*sprites*frames;
        m.vertex_positions.resize(all*4); m.vertex_normals.assign(all*4,{0,1,0});
        flameAt.resize(all*4);
        for(int k=0;k<all;k++) {
            const int f=k%frames;
            for(int j=0;j<4;j++) m.vertex_uvset_0.push_back({(f%4+(j%2?.992f:.008f))*.25f,(f/4+(j/2?.992f:.008f))*.5f});
            const uint32_t a=uint32_t(k)*4;
            m.indices.insert(m.indices.end(),{a,a+1,a+2,a+1,a+3,a+2});
        }
        finish(s,m,fire);
        flameObject=s.Entity_CreateObject("Exhaust flame");
        auto &o=*s.objects.GetComponent(flameObject);
        o.meshID=flameMesh; o.SetCastShadow(false); o.SetRenderable(false);
        light=s.Entity_CreateLight("Exhaust flame",{0,-50,0},{1,.52f,.18f},0,9);
        s.lights.GetComponent(light)->SetCastShadow(false);

        for(auto &id:smoke) {
            id=s.Entity_CreateEmitter("Tyre smoke");
            auto &e=*s.emitters.GetComponent(id);
            e.SetMaxParticleCount(420);
            e.SetVolumeEnabled(true);
            e.shaderType=wi::EmittedParticleSystem::SOFT_LIGHTING;
            e.life=1.5f; e.random_life=.6f; e.random_factor=.7f; e.normal_factor=1.1f;
            e.rotation=.35f;
            e.opacityCurveControlPeakStart=.05f; e.opacityCurveControlPeakEnd=.12f;
            e.drag=.965f; e.gravity={0,.55f,0};
            e.count=0;
            picture(*s.materials.GetComponent(id),"Serein/Smoke.png");
        }
        sparks=s.Entity_CreateEmitter("Sparks");
        auto &e=*s.emitters.GetComponent(sparks);
        e.SetMaxParticleCount(500);
        e.SetVolumeEnabled(true);
        e.size=0.0055f; e.random_factor=1; e.life=.42f; e.random_life=1; e.normal_factor=5.5f;
        e.motionBlurAmount=.012f; e.drag=.985f; e.gravity={0,-9.8f,0};
        e.opacityCurveControlPeakStart=0; e.opacityCurveControlPeakEnd=.6f;
        e.count=0;
        auto &spark=*s.materials.GetComponent(sparks);
        picture(spark,"Serein/Mist.png");
        spark.userBlendMode=wi::enums::BLENDMODE_ADDITIVE;
        spark.SetBaseColor({1,.42f,.10f,1});
        spark.SetEmissiveColor({1,1,1,5});
    }
    static void picture(Mat &m,const char *name) {
        auto &tex=m.textures[Mat::BASECOLORMAP];
        tex.name=name;
        tex.resource=wi::resourcemanager::Load(tex.name);
    }
    static void finish(Scene &s,Mesh &m,Entity skin) {
        m.subsets.resize(1);
        m.subsets[0].materialID=skin;
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        m.SetQuantizedPositionsDisabled(true);
        m.SetDoubleSided(true);
        m.CreateRenderData();
        m.CreateStreamoutRenderData();
    }

    void vertex(Chunk &c,int k,P p,float power) {
        c.at[k].FromFULL(p,0);
        c.tone[k]=0x00ffffffu|uint32_t(std::clamp(power,0.f,1.f)*255)<<24;
        c.low={std::min(c.low.x,p.x),std::min(c.low.y,p.y),std::min(c.low.z,p.z)};
        c.high={std::max(c.high.x,p.x),std::max(c.high.y,p.y),std::max(c.high.z,p.z)};
        c.fresh=3;
    }
    // A new piece that starts at the end of the last one.
    void begin(Track_ &w) {
        if(++piece>=pieces || !ring[chunk].used) {
            if(piece>=pieces) chunk=(chunk+1)%chunks;
            piece=0;
            auto &c=ring[chunk];
            c.used=true;
            c.low={9e9f,9e9f,9e9f}; c.high={-9e9f,-9e9f,-9e9f};
            for(auto &t:c.tone) t=0x00ffffffu;
            for(auto &a:c.at) a.FromFULL(w.left,0);
            // Tracks that still end in this chunk lose their piece.
            for(auto &car:wheels) for(auto &o:car) if(o.chunk==chunk) o.on=false;
        }
        w.chunk=chunk; w.piece=piece; w.run=0; w.on=true;
        auto &c=ring[chunk];
        vertex(c,piece*4,w.left,w.power); vertex(c,piece*4+1,w.right,w.power);
        vertex(c,piece*4+2,w.left,w.power); vertex(c,piece*4+3,w.right,w.power);
    }
    void mark(const Track &track,const Machine &c,int car) {
        static constexpr float wide[2]={.135f,.185f};
        for(int k=0;k<4;k++) {
            auto &w=wheels[car][k];
            const float across=(k%2?.72f:-.72f),along=k<2?1.68f:-1.68f;
            const auto [px,pz]=c.point(across,along);
            const float moved=float(std::hypot(px-w.x,pz-w.z));
            w.x=px; w.z=pz;
            const auto spot=track.locate(px,pz,c.at.i);
            float power=c.wild || fabsf(spot.side)>Track::asphalt+.05f?0:grind(c,k);
            power=power<.05f?0:.92f*power;
            // A cut to another place is no movement.
            if(moved>4) w.on=false;
            if(!w.on && power<=0) continue;
            const float turn=k<2?c.angle:0,s=sinf(c.yaw+turn),o=cosf(c.yaw+turn),half=wide[k/2];
            auto edge=[&](float side) {
                const double x=px+o*side,z=pz-s*side;
                return P{float(x),track.height(x,z,track.locate(x,z,spot.i))+lift,float(z)};
            };
            const P left=edge(-half),right=edge(half);
            if(!w.on) {
                // Marks fade in over the first piece.
                w.on=true; w.left=left; w.right=right; w.power=0;
                begin(w);
                continue;
            }
            auto &c_=ring[w.chunk];
            w.run+=moved;
            // The strength follows within half a metre, so it never jumps.
            const float now=w.power+(power-w.power)*std::min(1.f,w.run/stride);
            vertex(c_,w.piece*4+2,left,now); vertex(c_,w.piece*4+3,right,now);
            if(w.run<stride) continue;
            w.left=left; w.right=right; w.power=now;
            if(power<=0 && now<.02f) {w.on=false; continue;}
            begin(w);
        }
    }
    // Rubber that earlier races have left where everybody brakes and starts.
    void old(const Track &track) {
        std::minstd_rand own(3);
        auto any=[&](float a,float b) {return a+(b-a)*std::uniform_real_distribution<float>(0,1)(own);};
        auto stripe=[&](float from,float run,float shift,float bend,float dark,bool line) {
            for(float side:{-.72f,.72f}) {
                Track_ w;
                const float half=.17f,strong=dark*any(.7f,1.1f);
                for(float t=0;t<run;t+=1.5f) {
                    const float at=from+t,mid=(line?track.value(track.ideal,at):0)+shift+bend*t/run+side;
                    // Marks of a start are black at once and fade out. Those of braking begin softly.
                    w.power=strong*(line?ramp(0,6,t)*(1-ramp(run-5,run,t)):1-ramp(run*.25f,run,t));
                    const P l=track.place(at,mid-half,lift*.8f),r=track.place(at,mid+half,lift*.8f);
                    if(!w.on) {w.on=true; w.left=l; w.right=r; begin(w); continue;}
                    auto &c=ring[w.chunk];
                    vertex(c,w.piece*4+2,l,w.power); vertex(c,w.piece*4+3,r,w.power);
                    w.left=l; w.right=r;
                    if(t+1.5f<run) begin(w);
                }
            }
        };
        // Wheelspin from every place on the grid, see Raceway::grid(). The rear wheels stand five metres behind the line.
        for(int k=0;k<12;k++) for(int n=0;n<2;n++)
            stripe(track.start-7-8.f*k-1.7f+any(-.5f,.5f),any(13,27),(k%2?2.6f:-2.6f)+any(-.12f,.12f),any(-.25f,.25f),any(.30f,.55f),false);
        for(float s=0;s<track.length();s+=26) {
            const float slow=track.value(track.pace,s)-track.value(track.pace,s+60);
            if(slow<7) continue;
            const int lines=slow>16?2:1;
            for(int n=0;n<lines;n++) {
                const float from=s+any(-14,14),run=any(14,46),shift=any(-.9f,.9f),dark=any(.16f,.42f),bend=any(-.35f,.35f);
                stripe(from,run,shift,bend,dark,true);
            }
        }
    }
    void clear(Scene &s,const Track &track) {
        for(auto &c:ring) {
            c.used=false; c.fresh=0;
            s.objects.GetComponent(c.object)->SetRenderable(false);
        }
        for(auto &car:wheels) for(auto &w:car) w=Track_{};
        for(auto &b:burns) b=Burn{};
        chunk=0; piece=-1; glow=scratch=0;
        old(track);
        show(s);
        quiet(s);
        debris.clear(s);
    }
    void show(Scene &s) {
        for(auto &q:ring) if(q.fresh) {
            s.meshes.GetComponent(q.mesh)->aabb=wi::primitive::AABB(q.low,q.high);
            s.objects.GetComponent(q.object)->SetRenderable(q.used);
        }
    }
    void quiet(Scene &s) {
        for(auto id:{smoke[0],smoke[1],sparks}) s.emitters.GetComponent(id)->count=0;
        s.objects.GetComponent(flameObject)->SetRenderable(false);
        s.lights.GetComponent(light)->intensity=0;
        debris.quiet(s);
    }

    void ignite(Burn &b,float power) {
        b.power=std::max(b.power,power); b.hold=.040f;
        b.stretch=.75f+.5f*chance();
        for(int k=0;k<sprites;k++) {b.frame[k]=int(chance()*frames)%frames; b.spin[k]=6.2831853f*chance();}
    }
    // Unburnt fuel lights up in the hot pipe: when the gearbox cuts in, when the throttle closes and while the wheels spin.
    float fire(Burn &b,const Machine &c,float dt) {
        const float before=b.power;
        const bool now=c.shift>0 && b.shift<=0;
        if(now && c.gear>b.gear && c.throttle>.6f && chance()<.85f) ignite(b,.45f+.40f*chance());
        if(now && c.gear<b.gear && c.speed>12 && chance()<.8f) {b.queue=1+int(chance()*2.2f); b.wait=.02f;}
        b.shift=c.shift; b.gear=c.gear;
        if(c.throttle>.8f) b.loaded=std::min(1.f,b.loaded+dt*2);
        if(c.throttle<.25f && b.loaded>.6f && c.rpm>Machine::limit*.62f) {b.queue=1+int(chance()*2.9f); b.wait=.05f; b.loaded=0;}
        if(c.throttle<.25f) b.loaded=0;
        b.wait-=dt;
        if(b.wait<0) {
            if(b.queue>0) {b.queue--; ignite(b,.40f+.60f*chance()); b.wait=.05f+.11f*chance();}
            else if(c.drift>.5f && c.throttle>.5f && fabsf(c.slipRear)>.2f) {ignite(b,.45f+.55f*chance()); b.wait=.07f+.26f*chance()*chance();}
            else b.wait=.03f;
        }
        const float lit=b.power>before?b.power:0;
        b.hold-=dt;
        if(b.hold<0) b.power*=expf(-dt/.045f);
        if(b.power<.05f) b.power=0;
        return lit;
    }
    // Sprites in a row behind the pipe, turned to the camera.
    void flame(const Machine &c,int car,P eye,P &low,P &high) {
        auto &b=burns[car];
        if(b.power<=0) return;
        const auto pose=Garage::pose(c);
        const P pipe=Garage::fix(pose,{0,.543f,-2.13f}),end=Garage::fix(pose,{0,.60f,-3.13f});
        const XMVECTOR a=XMLoadFloat3(&end)-XMLoadFloat3(&pipe),from=XMLoadFloat3(&pipe);
        for(int k=0;k<sprites;k++) {
            const float t=float(k)/(sprites-1),reach=(.06f+.78f*b.power*b.stretch*t);
            const float size=(.105f+.17f*b.power*sinf(3.1f*std::min(1.f,.22f+t*.74f)))*(k==0?.8f:1);
            const XMVECTOR at=from+a*reach,view=XMVector3Normalize(XMLoadFloat3(&eye)-at);
            // From the side a flame is long, from behind it is round.
            XMVECTOR along=a-view*XMVector3Dot(a,view);
            const float side=XMVectorGetX(XMVector3Length(along));
            const XMVECTOR any=XMVector3Normalize(XMVector3Cross(view,XMVectorSet(sinf(b.spin[k]),cosf(b.spin[k]),.3f*sinf(b.spin[k]*2),0)));
            along=XMVector3Normalize(XMVectorLerp(any,side>.01f?along/side:any,ramp(.35f,.8f,side)));
            const XMVECTOR over=XMVector3Cross(view,along);
            const int q=((car*sprites+k)*frames+b.frame[k])*4;
            for(int j=0;j<4;j++) {
                P p;
                XMStoreFloat3(&p,at+over*(size*(j%2?1.f:-1.f))+along*(size*(1+.55f*side)*(j/2?1.f:-1.f)));
                flameAt[q+j].FromFULL(p,0);
                low={std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};
                high={std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z)};
            }
        }
    }

    // One step of the game. The first car is the player's. wet is the water on the road, sound takes the bangs of the exhausts.
    void update(Scene &s,const Track &track,const std::vector<Machine*> &cars,P eye,float wet,float dt,Mixer &sound) {
        if(cars.empty()) return;
        debris.update(s,track,cars,eye,wet,dt);
        const auto &c=*cars[0];
        for(size_t k=0;k<cars.size() && k<most;k++) mark(track,*cars[k],int(k));
        show(s);

        for(auto &p:flameAt) p.FromFULL({0,-60,0},0);
        P low{9e9f,9e9f,9e9f},high{-9e9f,-9e9f,-9e9f};
        for(size_t k=0;k<cars.size() && k<most;k++) {
            const auto &m=*cars[k];
            const float away=hypotf(float(m.x)-eye.x,float(m.z)-eye.z);
            const float lit=fire(burns[k],m,dt);
            if(lit>0 && away<90) {
                const float loud=.55f*lit/std::max(1.f,away/7);
                if(loud>sound.pop) sound.pop=loud;
            }
            if(away<260) flame(m,int(k),eye,low,high);
        }
        const bool any=low.x<high.x;
        if(any) {
            s.meshes.GetComponent(flameMesh)->aabb=wi::primitive::AABB(low,high);
            flameFresh=3;
        }
        s.objects.GetComponent(flameObject)->SetRenderable(any);
        auto &lamp=*s.lights.GetComponent(light);
        glow=burns[0].power;
        lamp.intensity=glow*11;
        auto &spot=*s.transforms.GetComponent(light);
        spot.ClearTransform();
        spot.Translate(Garage::fix(Garage::pose(c),{0,.78f,-2.55f}));

        const float v=hypotf(c.speed,c.slide),dust=c.grass*ramp(6,25,v)*(c.gap<.1f)*(1-.8f*wet);
        const auto [vx,vz]=c.velocity(0,0);
        for(int k=0;k<2;k++) {
            auto &e=*s.emitters.GetComponent(smoke[k]);
            const float rub=ramp(.12f,.8f,grind(c,2+k))*(1-c.grass)*(.35f+.65f*ramp(6,14,v));
            const bool earth=dust>rub;
            e.count=earth?dust*95:rub*(70+75*c.drift)+(c.hit>.3f?40.f:0.f);
            e.size=earth?.42f:.34f+.16f*c.drift; e.scaleX=e.scaleY=earth?4.f:5.2f;
            const float carry=earth?.35f:.22f;
            e.velocity={vx*carry,.55f+.35f*c.drift,vz*carry};
            // Behind the tyre, as the dust in Debris.h.
            const auto [px,pz]=c.point(k?.79f:-.79f,-2.04f);
            auto &tr=*s.transforms.GetComponent(smoke[k]);
            tr.ClearTransform();
            // Fills the way of one frame, so a fast car leaves no beads.
            tr.Scale(P{.16f,.07f,.16f+v*std::min(dt,.05f)*.5f});
            tr.RotateRollPitchYaw(P{0,atan2f(vx,vz),0});
            tr.Translate(P{float(px)-vx*dt*.5f,c.y+.12f,float(pz)-vz*dt*.5f});
            s.materials.GetComponent(smoke[k])->SetBaseColor(earth?XMFLOAT4{.36f,.29f,.19f,.30f}:XMFLOAT4{.80f,.81f,.84f,.20f+.16f*c.drift});
        }
        // Metal under the car touches the road where a fast car is pressed down, and its side scrapes along rails.
        const bool rail=c.hit>.12f && v>6;
        scratch=std::max(0.f,scratch-dt);
        if(v>58 && scratch<=0 && chance()<dt*(c.rumble>.5f && !c.wild?9.f:.55f*ramp(58,85,v))) scratch=.05f+.12f*chance();
        auto &e=*s.emitters.GetComponent(sparks);
        const bool floor=scratch>0 && c.gap<=0 && c.grass<.5f;
        e.count=rail?900*std::min(1.f,c.hit*1.6f):floor?420.f:0.f;
        const float carry=rail?.62f:.80f;
        e.velocity={vx*carry,rail?1.6f:1.1f,vz*carry};
        e.normal_factor=rail?6.5f:3.2f;
        const auto [px,pz]=c.point(rail?c.touchX:0,rail?c.touchZ:-1.5f);
        auto &tr=*s.transforms.GetComponent(sparks);
        tr.ClearTransform();
        tr.Scale(rail?P{.08f,.18f,.08f}:P{.22f,.02f,.22f});
        tr.Translate(P{float(px),c.y+(rail?.45f:.05f),float(pz)});
    }

    // Before the frame is drawn. The scene has already swapped the buffers of this frame and the last.
    void upload(const Scene &s) const {
        wi::graphics::CommandList cmd;
        for(auto &c:ring) if(c.fresh>0) {c.fresh--; Lighting::send(*s.meshes.GetComponent(c.mesh),c.at,&c.tone,cmd);}
        debris.upload(s,cmd);
        if(flameFresh>0) {flameFresh--; Lighting::send(*s.meshes.GetComponent(flameMesh),flameAt,nullptr,cmd);}
    }
};
}
