#pragma once
#include "Car.h"
#include "Lighting.h"
#include <random>

namespace alpine {
// What the tyres lift off the ground: dust from dry asphalt, spray from a wet one, grit from the shoulder, earth and blades from the meadow,
// crumbs of rubber while they slide, and on the maple pass the leaves that lie on the road.
struct Debris {
    using P=DirectX::XMFLOAT3;
    using Mesh=wi::scene::MeshComponent;
    using Mat=wi::scene::MaterialComponent;
    using Scene=wi::scene::Scene;

    // Single bits. Each has a shape of its own, flies, turns, bounces, comes to rest and shrinks away.
    enum Kind { Leaf, Blade, Lump, Kinds };
    static constexpr int corners[Kinds]={15,5,6};
    struct Bit { P at{},v{},axis{0,1,0},tone{}; float angle=0,turn=0,size=0,life=0,age=0,floor=0,luck=0; int close=0; bool down=false; };
    struct Swarm {
        Kind kind=Leaf;
        Entity mesh{},object{};
        std::vector<Bit> bits;
        std::vector<P> shape;
        std::vector<Mesh::Vertex_POS32W> at;
        std::vector<uint32_t> tone;
        size_t next=0;
        mutable int fresh=0;
        bool any=false;
        P low{},high{};
    } swarms[Kinds];

    // Puffs. Two behind the rear wheels, two behind the front wheels, and one behind each of the nearest rivals.
    static constexpr int others=3;
    Entity rear[2]{},front[2]{},wake[others]{};
    bool maple=false;
    std::minstd_rand dice{11};
    float chance() {return std::uniform_real_distribution<float>(0,1)(dice);}
    float any(float a,float b) {return a+(b-a)*chance();}

    void create(Scene &s,bool leaves,float share) {
        maple=leaves;
        const int many[Kinds]={leaves?int(420*share):0,int(150*share),int(190*share)};
        for(int k=0;k<Kinds;k++) grow(s,Kind(k),many[k]);
        for(auto &id:rear) id=puff(s,220);
        for(auto &id:front) id=puff(s,90);
        for(auto &id:wake) id=puff(s,140);
    }
    static Entity puff(Scene &s,uint32_t most) {
        const auto id=s.Entity_CreateEmitter("Ground dust");
        auto &e=*s.emitters.GetComponent(id);
        e.SetMaxParticleCount(most);
        e.SetVolumeEnabled(true);
        e.shaderType=wi::EmittedParticleSystem::SOFT_LIGHTING;
        e.life=.95f; e.random_life=.6f; e.random_factor=.8f; e.normal_factor=.8f;
        e.rotation=.5f;
        e.opacityCurveControlPeakStart=.06f; e.opacityCurveControlPeakEnd=.14f;
        e.drag=.955f;
        e.count=0;
        s.materials.GetComponent(id)->userdata.x=0x44555354u; // DUST, see Tools/bodywork.cmake
        auto &tex=s.materials.GetComponent(id)->textures[Mat::BASECOLORMAP];
        tex.name="Serein/Smoke.png";
        tex.resource=wi::resourcemanager::Load(tex.name);
        return id;
    }
    void grow(Scene &s,Kind kind,int many) {
        auto &w=swarms[kind];
        w.kind=kind;
        if(!many) return;
        const int n=corners[kind];
        std::vector<uint32_t> faces;
        if(kind==Leaf) {
            // The same seven fingers as the leaves in the air and those on the asphalt, around the middle.
            static constexpr float lobes[14][2]={{-145,.34f},{-128,.17f},{-98,.70f},{-76,.26f},{-50,.90f},{-26,.32f},{0,1},{26,.32f},{50,.90f},{76,.26f},{98,.70f},{128,.17f},{145,.34f},{180,.10f}};
            for(auto &[turn,r]:lobes) {const float q=turn*.01745329f; w.shape.push_back({r*sinf(q),-.26f*r*r,r*cosf(q)});}
            w.shape.push_back({0,0,0});
            for(uint32_t j=0;j<14;j++) for(uint32_t i:{14u,j,(j+1)%14}) faces.push_back(i);
        } else if(kind==Blade) {
            w.shape={{-.05f,0,-.5f},{.05f,0,-.5f},{-.045f,.10f,0},{.045f,.10f,0},{0,.02f,.55f}};
            faces={0,1,2,1,3,2,2,3,4};
        } else {
            w.shape={{1,0,.1f},{-.85f,.1f,0},{.1f,.75f,0},{0,-.7f,.1f},{0,.1f,.95f},{.1f,0,-.9f}};
            for(uint32_t a:{0u,1u}) for(uint32_t b:{2u,3u}) for(uint32_t c:{4u,5u}) for(uint32_t i:{a,b,c}) faces.push_back(i);
        }
        const auto skin=s.Entity_CreateMaterial("Ground bits");
        auto &mat=*s.materials.GetComponent(skin);
        mat.SetUseVertexColors(true); mat.SetDoubleSided(true);
        mat.SetRoughness(.85f); mat.SetReflectance(.02f);
        // LEAF. What is not zero in the third number keeps the light from shining through.
        mat.userdata={0x4c454146u,0,kind==Lump?1u:0u,0};
        w.bits.resize(many);
        w.at.resize(size_t(many)*n); w.tone.assign(size_t(many)*n,0xffffffffu);
        w.mesh=s.Entity_CreateMesh("Ground bits");
        auto &m=*s.meshes.GetComponent(w.mesh);
        m.vertex_positions.resize(w.at.size()); m.vertex_normals.assign(w.at.size(),{0,1,0}); m.vertex_uvset_0.assign(w.at.size(),{0,0});
        m.vertex_colors=w.tone;
        for(int k=0;k<many;k++) for(auto i:faces) m.indices.push_back(uint32_t(k*n)+i);
        m.subsets.resize(1);
        m.subsets[0].materialID=skin;
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        m.SetQuantizedPositionsDisabled(true);
        m.SetDoubleSided(true);
        m.CreateRenderData();
        m.CreateStreamoutRenderData();
        w.object=s.Entity_CreateObject("Ground bits");
        auto &o=*s.objects.GetComponent(w.object);
        o.meshID=w.mesh; o.SetCastShadow(false); o.SetRenderable(false); o.SetNotVisibleInReflections(true);
    }

    void toss(Kind kind,P at,P v,P tone,float size,float life,float floor,int close) {
        auto &w=swarms[kind];
        if(w.bits.empty()) return;
        auto &b=w.bits[w.next++%w.bits.size()];
        b.at=at; b.v=v; b.tone=tone; b.size=size; b.life=life; b.age=0; b.floor=floor; b.close=close; b.down=false; b.luck=chance();
        b.axis={any(-1,1),any(-.6f,.6f),any(-1,1)};
        const float l=std::max(.01f,sqrtf(b.axis.x*b.axis.x+b.axis.y*b.axis.y+b.axis.z*b.axis.z));
        b.axis={b.axis.x/l,b.axis.y/l,b.axis.z/l};
        b.angle=any(0,6.28f); b.turn=any(5,19)*(chance()<.5f?-1.f:1.f);
    }
    // What the four wheels throw in one step.
    void kick(const Track &track,const Machine &c,float wet,float share,float dt) {
        const float v=hypotf(c.speed,c.slide);
        if(v<2.5f || c.held || c.gap>.12f || c.wet>.05f) return;
        const auto [vx,vz]=c.velocity(0,0);
        const float dx=vx/v,dz=vz/v;
        auto times=[&](float rate) {float n=rate*share*dt; int k=int(n); return k+(chance()<n-k?1:0);};
        auto fling=[&](float along,float up,float side) {
            return P{vx*along+dz*side,up,vz*along-dx*side};
        };
        for(int k=0;k<4;k++) {
            const auto [px,pz]=c.point(k%2?.76f:-.76f,(k<2?1.68f:-1.68f)-.25f);
            const auto spot=track.locate(px,pz,c.at.i);
            const float out=fabsf(spot.side),y=track.under(px,pz,c.y,c.wild,c.at.i);
            const bool slabs=track.paved(spot);
            const P from{float(px),y+.05f,float(pz)};
            const float push=k<2?.45f:1.f,spin=k<2?0:ramp(.10f,.25f,fabsf(c.slipRear))*ramp(2,8,v),fast=ramp(4,26,v);
            const bool meadow=!slabs && (c.wild || out>Track::verge);
            if(meadow) {
                for(int n=times((34*fast+46*spin)*push*(wet>0?.7f:1));n>0;n--) {
                    const bool red=maple && chance()<.5f;
                    const P green=red?P{.34f,.27f,.075f}:chance()<.5f?P{.13f,.20f,.045f}:P{.24f,.25f,.085f};
                    toss(Blade,from,fling(any(.10f,.55f),any(.8f,2.2f+.05f*v),any(-1.6f,1.6f)),green,any(.05f,.12f),any(1.2f,2.6f),y,spot.i);
                }
                for(int n=times((20*fast+40*spin)*push*(wet>0?1.6f:1));n>0;n--)
                    toss(Lump,from,fling(any(.05f,.50f),any(1.0f,2.4f+.06f*v),any(-1.5f,1.5f)),wet>0?P{.045f,.030f,.018f}:P{.115f,.078f,.044f},any(.006f,.024f)*any(.7f,1.3f),any(1.0f,2.4f),y,spot.i);
            } else if(slabs || out>Track::asphalt-.15f || (c.rumble>.4f && out>Track::asphalt-1.1f)) {
                // Gravel and old leaves collect on the shoulder.
                for(int n=times(30*fast*push);n>0;n--)
                    toss(Lump,from,fling(any(.10f,.60f),any(.6f,1.6f+.045f*v),any(-1.8f,1.8f)),P{.22f,.205f,.18f},any(.004f,.012f),any(.8f,1.8f),y,spot.i);
            } else {
                const float off=ramp(1.0f,3.6f,fabsf(spot.side-track.value(track.ideal,c.at.s)));
                for(int n=times((1.2f+7*off)*fast*push*(1-wet));n>0;n--)
                    toss(Lump,from,fling(any(.15f,.65f),any(.4f,1.0f+.03f*v),any(-1,1)),P{.14f,.135f,.13f},any(.003f,.007f),any(.6f,1.4f),y,spot.i);
                for(int n=times(36*spin);n>0;n--)
                    toss(Lump,from,fling(any(.05f,.45f),any(.5f,2.1f),any(-1.4f,1.4f)),P{.016f,.016f,.017f},any(.004f,.010f),any(.8f,2.f),y,spot.i);
            }
        }
        if(!maple) return;
        // Leaves. The air behind the car pulls them along and up. On the line of the cars hardly any are left.
        const float off=c.wild?1.f:ramp(1.2f,4.0f,fabsf(c.at.side-track.value(track.ideal,c.at.s)));
        for(int n=times((40+80*off)*ramp(5,34,v)*(1-.55f*wet));n>0;n--) {
            static constexpr P tones[]={{.34f,.022f,.010f},{.42f,.085f,.012f},{.46f,.21f,.025f},{.28f,.016f,.012f},{.40f,.13f,.016f}};
            const auto [px,pz]=c.point(any(-1.25f,1.25f),any(-2.3f,-.9f));
            const auto spot=track.locate(px,pz,c.at.i);
            const float y=track.under(px,pz,c.y,c.wild,c.at.i);
            toss(Leaf,{float(px),y+any(.03f,.16f),float(pz)},fling(any(.35f,.82f),any(.9f,2.0f+.038f*v),any(-2.2f,2.2f)),tones[int(chance()*4.99f)],any(.032f,.050f),any(3.5f,7.f),y,spot.i);
        }
    }
    void fly(const Track &track,Swarm &w,P eye,float dt) {
        const int n=corners[w.kind];
        P &low=w.low,&high=w.high;
        low={9e9f,9e9f,9e9f}; high={-9e9f,-9e9f,-9e9f};
        bool changed=false;
        for(size_t i=0;i<w.bits.size();i++) {
            auto &b=w.bits[i];
            auto *to=&w.at[i*n];
            if(b.life<=0) continue;
            b.age+=dt;
            if(b.age>=b.life) {
                b.life=0;
                for(int k=0;k<n;k++) to[k].FromFULL({0,-60,0},0);
                changed=true;
                continue;
            }
            if(!b.down) {
                // Leaves and blades sail, stones fly as thrown.
                const float drag=w.kind==Leaf?2.0f:w.kind==Blade?2.6f:.35f,fall=w.kind==Leaf?2.1f:w.kind==Blade?4.8f:9.8f;
                const float keep=expf(-drag*dt);
                b.v={b.v.x*keep,b.v.y*keep-fall*dt,b.v.z*keep};
                if(w.kind==Leaf) {
                    b.v.x+=dt*7*sinf(b.age*(5+4*b.luck)+40*b.luck); b.v.z+=dt*7*cosf(b.age*(4+5*b.luck)+17*b.luck);
                }
                b.at={b.at.x+b.v.x*dt,b.at.y+b.v.y*dt,b.at.z+b.v.z*dt};
                b.angle+=b.turn*dt*(w.kind==Leaf?.6f:1.f);
                if(b.v.y<0 && b.at.y<b.floor+.5f) {
                    const auto spot=track.locate(b.at.x,b.at.z,b.close);
                    b.close=spot.i;
                    b.floor=track.height(b.at.x,b.at.z,spot);
                }
                const float rest=w.kind==Lump?b.size*.6f:.012f;
                if(b.at.y<b.floor+rest) {
                    b.at.y=b.floor+rest;
                    if(w.kind==Lump && b.v.y<-1.1f) {b.v={b.v.x*.55f,-.34f*b.v.y,b.v.z*.55f}; b.turn*=-.7f;}
                    else {
                        // Leaves slide a little in the wind of the car before they lie still.
                        b.down=true; b.v={}; b.turn=0;
                        if(w.kind!=Lump) {b.axis={0,1,0};}
                    }
                }
            }
            // No bit right in front of the lens. At the end it sinks away.
            const float d=sqrtf((b.at.x-eye.x)*(b.at.x-eye.x)+(b.at.y-eye.y)*(b.at.y-eye.y)+(b.at.z-eye.z)*(b.at.z-eye.z));
            const float size=b.size*ramp(.5f,1.6f,d)*(1-ramp(b.life-.35f,b.life,b.age));
            const XMMATRIX turn=XMMatrixRotationAxis(XMLoadFloat3(&b.axis),b.angle);
            const XMVECTOR at=XMLoadFloat3(&b.at);
            for(int k=0;k<n;k++) {
                P p;
                XMStoreFloat3(&p,at+size*XMVector3TransformNormal(XMLoadFloat3(&w.shape[k]),turn));
                to[k].FromFULL(p,0);
                const float shade=w.kind==Leaf?(k==n-1?.62f:.86f+.25f*b.luck):.8f+.4f*((k*7+int(i)*3)%5)/5.f;
                w.tone[i*n+k]=wi::Color::fromFloat3({b.tone.x*shade,b.tone.y*shade,b.tone.z*shade}).rgba;
            }
            low={std::min(low.x,b.at.x-.2f),std::min(low.y,b.at.y-.2f),std::min(low.z,b.at.z-.2f)};
            high={std::max(high.x,b.at.x+.2f),std::max(high.y,b.at.y+.2f),std::max(high.z,b.at.z+.2f)};
            changed=true;
        }
        w.any=low.x<high.x;
        if(changed) w.fresh=3;
    }
    // Dust or spray in a box below a wheel, or across a whole car. wide is half its width.
    void blow(Scene &s,Entity id,const Machine &c,float across,float along,float wide,float dust,float spray,float earth,float dt,float much=1) {
        auto &e=*s.emitters.GetComponent(id);
        const float most=std::max({dust,spray,earth});
        e.count=most;
        if(most<=0) return;
        const float v=hypotf(c.speed,c.slide);
        const auto [vx,vz]=c.velocity(0,0);
        const bool water=spray>=std::max(dust,earth),soil=!water && earth>dust;
        // Water is thrown higher and hangs as a mist. Dust stays at the ground.
        const float carry=water?.52f:soil?.42f:.56f;
        e.velocity={vx*carry,water?1.5f+.034f*v:soil?.7f:.40f+.008f*v,vz*carry};
        e.gravity={0,water?-.5f:soil?.15f:.22f,0};
        e.size=water?.58f:soil?.34f:.50f; e.scaleX=e.scaleY=water?4.2f:soil?4.6f:3.8f;
        // Drawn out along the way of the car, so that single puffs become a trail. The engine multiplies with the square of the speed.
        e.size*=much;
        e.motionBlurAmount=soil?0:1.6f/std::max(100.f,v*v*carry*carry);
        e.life=(water?.95f:soil?1.4f:.85f)*(.6f+.4f*much);
        e.normal_factor=water?1.5f:.8f;
        const auto [px,pz]=c.point(across,along);
        auto &tr=*s.transforms.GetComponent(id);
        tr.ClearTransform();
        tr.Scale(P{wide,.05f,.16f+v*std::min(dt,.05f)*.5f});
        tr.RotateRollPitchYaw(P{0,atan2f(vx,vz),0});
        tr.Translate(P{float(px)-vx*dt*.5f,c.y+(water?.16f:.10f),float(pz)-vz*dt*.5f});
        const float thin=.35f+.65f*much;
        s.materials.GetComponent(id)->SetBaseColor(water?XMFLOAT4{.90f,.93f,.96f,.27f*thin}:soil?XMFLOAT4{.40f,.32f,.21f,.24f*thin}:XMFLOAT4{.66f,.60f,.52f,.165f*thin});
    }
    // wet is the water on the road from 0 to 1.
    void update(Scene &s,const Track &track,const std::vector<Machine*> &cars,P eye,float wet,float dt) {
        auto away=[&](const Machine &m) {return hypotf(float(m.x)-eye.x,float(m.z)-eye.z);};
        std::vector<std::pair<float,int>> near_;
        for(size_t k=0;k<cars.size();k++) {
            const float d=away(*cars[k]);
            if(d<95) kick(track,*cars[k],wet,k==0?1.f:.55f*(1-ramp(40,95,d)),dt);
            if(k && d<230) near_.push_back({d,int(k)});
        }
        std::sort(near_.begin(),near_.end());
        // How much a car lifts from the road, and from the land beside it.
        struct Lift { float dust,spray,earth; };
        auto lift=[&](const Machine &c) {
            const float v=hypotf(c.speed,c.slide);
            const bool down=c.gap<.1f && !c.held && c.wet<.05f;
            const float off=ramp(.8f,3.6f,fabsf(c.at.side-track.value(track.ideal,c.at.s)));
            const float side=ramp(Track::asphalt-1.4f,Track::asphalt-.5f,fabsf(c.at.side));
            Lift o{};
            if(!down) return o;
            o.dust=(1-std::min(1.f,wet*1.6f))*ramp(6,40,v)*(.50f+.45f*off+.60f*std::max(side,std::min(1.f,c.rumble)))*(1-c.grass);
            o.spray=std::min(1.f,wet*1.6f)*ramp(6,44,v)*(1-.7f*c.grass);
            o.earth=(1-.8f*wet)*c.grass*ramp(5,24,v);
            return o;
        };
        const auto mine=lift(*cars[0]);
        // Behind the tyres. Born at the place where they touch the road, the puffs would shine in the narrow gap below the rubber.
        for(int k=0;k<2;k++) {
            blow(s,rear[k],*cars[0],k?.78f:-.78f,-2.08f,.20f,165*mine.dust,180*mine.spray,0,dt);
            blow(s,front[k],*cars[0],k?.80f:-.80f,1.35f,.13f,45*mine.dust,65*mine.spray,48*mine.earth,dt);
        }
        for(int k=0;k<others;k++) {
            auto &e=*s.emitters.GetComponent(wake[k]);
            if(k>=int(near_.size())) {e.count=0; continue;}
            const auto &c=*cars[near_[k].second];
            const auto l=lift(c);
            blow(s,wake[k],c,0,-2.08f,.95f,60*l.dust,110*l.spray,55*l.earth,dt,.5f);
        }
        for(auto &w:swarms) {
            if(w.bits.empty()) continue;
            fly(track,w,eye,dt);
            auto &o=*s.objects.GetComponent(w.object);
            o.SetRenderable(w.any);
            if(w.any) s.meshes.GetComponent(w.mesh)->aabb=wi::primitive::AABB(w.low,w.high);
        }
    }
    void clear(Scene &s) {
        for(auto &w:swarms) {
            if(w.bits.empty()) continue;
            for(auto &b:w.bits) b.life=0;
            for(auto &p:w.at) p.FromFULL({0,-60,0},0);
            w.any=false; w.fresh=3;
            s.objects.GetComponent(w.object)->SetRenderable(false);
        }
        quiet(s);
    }
    void quiet(Scene &s) {
        for(auto *list:{&rear,&front}) for(auto id:*list) s.emitters.GetComponent(id)->count=0;
        for(auto id:wake) s.emitters.GetComponent(id)->count=0;
    }
    void upload(const Scene &s,wi::graphics::CommandList &cmd) const {
        for(auto &w:swarms) if(w.fresh>0 && !w.bits.empty()) {w.fresh--; Lighting::send(*s.meshes.GetComponent(w.mesh),w.at,&w.tone,cmd);}
    }
};
}
