#pragma once
#include "Mood.h"
#include "Scenery.h"
#include <algorithm>

namespace alpine {
// Everything that shines after dark: floodlights along the circuit, lamps at houses, stations and stands, and the glow around them.
// The engine takes 256 lights at a time, so only lamps near the camera are real. Game/SurfacePolicy.hlsli adds the light of all
// others from the map that Tools/daylight.py has baked, over the same distance.
struct Lighting {
    using P=DirectX::XMFLOAT3;
    using Mesh=wi::scene::MeshComponent;
    using Mat=wi::scene::MaterialComponent;
    using Scene=wi::scene::Scene;
    // Distance at which a lamp begins to hand over to the map, and at which it is gone. The same numbers are in the shader.
    static constexpr float near_=260,far_=340;
    struct Lamp {
        Entity id{};
        // Candela, and the brightness of the glow.
        float power=0,glow=0;
        // Belongs to the circuit, not to the houses. Only masts cast shadows.
        bool flood=false,mast=false;
        P beam{0,0,0};
        // What is left of it by day.
        float day=0;
    };
    static inline std::vector<Lamp> lamps;
    // Lamp glasses and printed boards with their strength at night.
    static inline std::vector<std::pair<Entity,float>> panes;

    // One row of Serein/Lamps.bin from Tools/lamps.py.
    struct Row { P foot,head,aim; float s,side,kind,power; };
    enum Kind { Mast, Bridge, Wall };
    float range=0,outer=0,inner=0;
    static std::vector<Row> read(float (&cone)[3]) {
        std::ifstream in(Map::own("Lamps.bin"),std::ios::binary);
        char magic[4]{}; uint32_t count=0;
        in.read(magic,4); in.read((char*)&count,4); in.read((char*)cone,12);
        if(!in || std::string(magic,4)!="LMP1" || !count || count>2000) throw std::runtime_error("Invalid "+Map::own("Lamps.bin"));
        std::vector<Row> rows(count);
        static_assert(sizeof(Row)==52);
        in.read((char*)rows.data(),count*sizeof(Row));
        if(!in) throw std::runtime_error(Map::own("Lamps.bin")+" is too short");
        return rows;
    }

    // Turns a spot light so that it shines from its place to the target, with its upper side up.
    static void point(Scene &s,Entity id,P from,P to) {
        using namespace DirectX;
        const XMVECTOR way=XMVector3Normalize(XMLoadFloat3(&to)-XMLoadFloat3(&from));
        XMVECTOR side=XMVector3Cross(XMVectorSet(0,1,0,0),way);
        side=XMVectorGetX(XMVector3LengthSq(side))<1e-4f?XMVectorSet(1,0,0,0):XMVector3Normalize(side);
        // The lamps of the engine shine along their -y axis, and +z is the top of the picture.
        const XMMATRIX turn(side,-way,XMVector3Cross(way,side),XMVectorSet(0,0,0,1));
        auto &tr=*s.transforms.GetComponent(id);
        XMStoreFloat4(&tr.rotation_local,XMQuaternionRotationMatrix(turn));
        tr.translation_local=from;
        tr.SetDirty();
    }
    static Entity spot(Scene &s,const char *name,P from,P to,P tone,float range,float outer,float inner) {
        const auto id=s.Entity_CreateLight(name,from,tone,0,range,wi::scene::LightComponent::SPOT,XMConvertToRadians(outer),XMConvertToRadians(inner));
        s.lights.GetComponent(id)->SetCastShadow(false);
        point(s,id,from,to);
        return id;
    }
    static constexpr P white{1,.95f,.88f};
    // A lamp of the circuit that belongs to a building.
    static void add(Scene &s,P from,P to,float power,float range,float outer,float inner,float glow) {
        const P beam{to.x-from.x,to.y-from.y,to.z-from.z};
        lamps.push_back({spot(s,"Floodlight",from,to,white,range,outer,inner),power,glow,true,false,beam});
    }

    // The glow around lamps: quads that face the camera and grow with the distance, so that no lamp gets lost between two pixels.
    static constexpr int most=900;
    Entity mesh{},object{};
    std::vector<Mesh::Vertex_POS32W> at;
    std::vector<uint32_t> tone;
    int count=0;
    mutable int fresh=0;
    struct Shine { P at,tone; float size,power; };
    // Lamps on cars and others that move, for one frame.
    std::vector<Shine> moving;

    void create(Scene &s) {
        float cone[3];
        for(auto &r:read(cone)) {
            const P beam{r.aim.x-r.head.x,r.aim.y-r.head.y,r.aim.z-r.head.z};
            lamps.push_back({spot(s,"Floodlight",r.head,r.aim,white,cone[0],cone[1],cone[2]),r.power,r.kind==Bridge?.7f:1.f,true,r.kind!=Bridge,beam});
        }
        range=cone[0]; outer=cone[1]; inner=cone[2];
        for(auto id:Scenery::lamps) lamps.push_back({id,46,.30f,false,false,{0,0,0}});
        for(auto id:Scenery::constant) lamps.push_back({id,95,.05f,true,false,{0,0,0},32});
        const auto skin=s.Entity_CreateMaterial("Lamp glow");
        auto &mat=*s.materials.GetComponent(skin);
        mat.shaderType=Mat::SHADERTYPE_UNLIT;
        mat.userBlendMode=wi::enums::BLENDMODE_ADDITIVE;
        Circuit::map(mat,Mat::BASECOLORMAP,"Halo.png");
        mat.SetUseVertexColors(true);
        mat.SetBaseColor({bright,bright,bright,1});
        mat.SetDoubleSided(true);
        mesh=s.Entity_CreateMesh("Lamp glow");
        auto &m=*s.meshes.GetComponent(mesh);
        m.vertex_positions.resize(most*4,{0,-60,0}); m.vertex_normals.assign(most*4,{0,1,0}); m.vertex_colors.assign(most*4,0);
        at.resize(most*4); tone.assign(most*4,0);
        for(uint32_t k=0;k<most;k++) {
            for(int j=0;j<4;j++) m.vertex_uvset_0.push_back({float(j%2),float(j/2)});
            m.indices.insert(m.indices.end(),{k*4,k*4+1,k*4+2,k*4+1,k*4+3,k*4+2});
        }
        m.subsets.resize(1);
        m.subsets[0].materialID=skin;
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        m.SetQuantizedPositionsDisabled(true);
        m.SetDoubleSided(true);
        m.CreateRenderData();
        m.CreateStreamoutRenderData();
        object=s.Entity_CreateObject("Lamp glow");
        auto &o=*s.objects.GetComponent(object);
        o.meshID=mesh; o.SetCastShadow(false); o.SetRenderable(false);
    }

    // Brightest value of a glow. Brightness goes into colour and opacity in equal parts, which keeps faint ones smooth.
    static constexpr float bright=22;
    void card(P p,P colour,float size,float power,P eye,P &low,P &high) {
        using namespace DirectX;
        if(count>=most || power<=.0004f) return;
        const XMVECTOR here=XMLoadFloat3(&p),view=XMVector3Normalize(XMLoadFloat3(&eye)-here);
        const XMVECTOR side=XMVector3Normalize(XMVector3Cross(XMVectorSet(0,1,0,0),view)),up=XMVector3Cross(view,side);
        const float share=sqrtf(std::min(power,1.f));
        const auto byte=[](float v) {return uint32_t(std::clamp(v,0.f,1.f)*255+.5f);};
        const uint32_t rgba=byte(colour.x*share)|byte(colour.y*share)<<8|byte(colour.z*share)<<16|byte(share)<<24;
        for(int j=0;j<4;j++) {
            P q;
            XMStoreFloat3(&q,here+view*.35f+side*(j%2?size:-size)+up*(j/2?-size:size));
            at[count*4+j].FromFULL(q,0);
            tone[count*4+j]=rgba;
            low={std::min(low.x,q.x),std::min(low.y,q.y),std::min(low.z,q.z)};
            high={std::max(high.x,q.x),std::max(high.y,q.y),std::max(high.z,q.z)};
        }
        count++;
    }
    static float ease(float a,float b,float v) {const float t=std::clamp((v-a)/(b-a),0.f,1.f); return t*t*(3-2*t);}

    // eye is the camera and focus the place whose shadows matter, the car or again the camera.
    void update(Scene &s,const Mood &m,P eye,P focus) {
        const float strength[2]={m.night,m.flood};
        P low{9e9f,9e9f,9e9f},high{-9e9f,-9e9f,-9e9f};
        const int before=count;
        count=0;
        Lamp *best[2]{};
        float least[2]={55*55,55*55};
        for(auto &l:lamps) {
            auto &light=*s.lights.GetComponent(l.id);
            const float on=strength[l.flood];
            const auto &tr=*s.transforms.GetComponent(l.id);
            const P p=tr.GetPosition();
            const float x=eye.x-p.x,y=eye.y-p.y,z=eye.z-p.z,d=sqrtf(x*x+y*y+z*z);
            light.intensity=on>0 || l.day>0?std::max(l.day,l.power*on)*(1-ease(near_,far_,d)):0;
            if(l.mast && light.IsCastingShadow()) light.SetCastShadow(false);
            if(on<=0) continue;
            if(l.mast) {
                const float u=focus.x-p.x,v=focus.z-p.z,near2=u*u+v*v;
                if(near2<least[0]) {least[1]=least[0]; best[1]=best[0]; least[0]=near2; best[0]=&l;}
                else if(near2<least[1]) {least[1]=near2; best[1]=&l;}
            }
            // A floodlight dazzles from the front and hardly shows from behind.
            float face=1;
            const float length=sqrtf(l.beam.x*l.beam.x+l.beam.y*l.beam.y+l.beam.z*l.beam.z);
            if(length>0) face=.30f+.70f*ease(-.25f,.70f,(l.beam.x*x+l.beam.y*y+l.beam.z*z)/(length*std::max(d,.1f)));
            const float haze=expf(-m.fogDensity*std::max(0.f,d-m.fogStart)*.8f);
            card(p,{light.color.x,light.color.y,light.color.z},std::max(l.flood?1.7f:.9f,d*.0092f),l.glow*face*haze*(.25f+.75f*on)/(1+d*d/9e6f),eye,low,high);
        }
        for(auto *l:best) if(l) {
            auto &light=*s.lights.GetComponent(l->id);
            light.SetCastShadow(true);
            light.forced_shadow_resolution=768;
        }
        for(auto &q:moving) {
            const float x=eye.x-q.at.x,y=eye.y-q.at.y,z=eye.z-q.at.z,d=sqrtf(x*x+y*y+z*z);
            card(q.at,q.tone,std::max(q.size,d*.0075f),q.power*expf(-m.fogDensity*std::max(0.f,d-m.fogStart)*.8f),eye,low,high);
        }
        moving.clear();
        for(int k=count*4;k<before*4;k++) {at[k].FromFULL({0,-60,0},0); tone[k]=0;}
        if(count) s.meshes.GetComponent(mesh)->aabb=wi::primitive::AABB(low,high);
        if(count || before) fresh=3;
        s.objects.GetComponent(object)->SetRenderable(count>0);
        if(shown!=m.flood) {
            shown=m.flood;
            for(auto &[id,power]:panes) {
                auto &mat=*s.materials.GetComponent(id);
                auto e=mat.emissiveColor;
                e.w=power*std::max(m.flood,m.night*.35f);
                mat.SetEmissiveColor(e);
            }
        }
    }
    float shown=-1;

    // Fresh positions and colours for a mesh that changes every frame.
    static void send(const Mesh &m,const std::vector<Mesh::Vertex_POS32W> &at,const std::vector<uint32_t> *tone,wi::graphics::CommandList &cmd) {
        using State=wi::graphics::ResourceState;
        auto *device=wi::graphics::GetDevice();
        if(!cmd.IsValid()) cmd=device->BeginCommandList();
        device->UpdateBuffer(&m.streamoutBuffer,at.data(),cmd,m.so_pos.size,m.so_pos.offset);
        if(tone) device->UpdateBuffer(&m.generalBuffer,tone->data(),cmd,m.vb_col.size,m.vb_col.offset);
        const wi::graphics::GPUBarrier ready[]={wi::graphics::GPUBarrier::Buffer(&m.streamoutBuffer,State::COPY_DST,State::SHADER_RESOURCE),
            wi::graphics::GPUBarrier::Buffer(&m.generalBuffer,State::COPY_DST,State::SHADER_RESOURCE|State::INDEX_BUFFER)};
        device->Barrier(ready,tone?2:1,cmd);
    }
    void upload(const Scene &s) const {
        if(fresh<=0) return;
        fresh--;
        wi::graphics::CommandList cmd;
        send(*s.meshes.GetComponent(mesh),at,&tone,cmd);
    }
};
}
