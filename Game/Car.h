#pragma once
#include "Circuit.h"
#include "Drive.h"
#include <memory>
#include <thread>

namespace alpine {
// The racing car from Tools/car.py: moving groups with shared meshes, placed once for every driver.
struct Garage {
    using P=DirectX::XMFLOAT3;
    using Mat=wi::scene::MaterialComponent;
    using Scene=wi::scene::Scene;
    enum Group { Body, Helm, WheelFL, WheelFR, WheelRL, WheelRR, HubFL, HubFR, Groups };
    enum Finish { Paint, Accent, Decal, Carbon, Metal, Matt, Rubber, Glow, Lamp, Finishes };
    struct Livery { const char *name; P paint,accent; };
    static constexpr Livery liveries[]={
        {"COBALT",{.006f,.060f,.40f},{1,.60f,.03f}}, {"ROSSO",{.46f,.008f,.007f},{.80f,.76f,.66f}},
        {"ALPINE",{.70f,.70f,.67f},{.60f,.012f,.01f}}, {"FOREST",{.008f,.085f,.032f},{.75f,.46f,.10f}},
        {"SUNSET",{.80f,.17f,.008f},{.010f,.035f,.12f}}, {"GRAPHITE",{.022f,.024f,.028f},{.02f,.55f,.42f}}};
    static constexpr int teams=int(std::size(liveries));
    struct Part { Entity mesh; int group,tint; float extent; };
    struct Car { std::vector<Entity> objects; };
    std::vector<Part> parts;
    std::vector<Car> cars;
    std::vector<Entity> materials;
    size_t triangles=0,file=0;

    static P pivot(int group) {
        constexpr float side=.72f,axle=1.68f,level=.36f;
        switch(group) {
        case Helm: return {0,.54f,.215f};
        case WheelFL: case HubFL: return {-side,level,axle};
        case WheelFR: case HubFR: return {side,level,axle};
        case WheelRL: return {-side,level,-axle};
        case WheelRR: return {side,level,-axle};
        default: return {0,0,0};
        }
    }
    struct Pile { std::vector<P> at,normal; std::vector<DirectX::XMFLOAT2> uv; std::vector<uint32_t> color,index; };

    // Six levels of detail. Every level doubles the allowed error, which stays below a pixel at the size where it is used.
    static void reduce(SceneMesh &m,std::vector<Pile> &piles,const std::vector<Entity> &skins,float extent) {
        constexpr int levels=6;
        struct Slice { std::vector<uint32_t> index[levels]; };
        std::vector<Slice> slices(piles.size());
        std::vector<uint32_t> base(piles.size());
        for(size_t k=0;k<piles.size();k++) {
            auto &p=piles[k];
            std::vector<uint32_t> cut=p.index;
            for(int level=0;level<levels;level++) {
                const float error=std::max(extent*.00030f,.0004f)*float(1<<level);
                std::vector<uint32_t> out(cut.size());
                const unsigned options=meshopt_SimplifyErrorAbsolute|(level>1?meshopt_SimplifyPrune:0u);
                // The normals keep bevels and creases from smearing.
                constexpr float weights[3]={.012f,.012f,.012f};
                const size_t size=meshopt_simplifyWithAttributes(out.data(),cut.data(),cut.size(),&p.at[0].x,p.at.size(),sizeof(P),
                    &p.normal[0].x,sizeof(P),weights,3,nullptr,0,error,options,nullptr);
                out.resize(size);
                // Something of every finish must remain, because all levels need the same number of subsets.
                if(out.empty()) out.assign(cut.begin(),cut.begin()+3);
                meshopt_optimizeVertexCache(out.data(),out.data(),out.size(),p.at.size());
                slices[k].index[level]=out;
                cut=std::move(out);
            }
            // Vertices that even the finest level does not use can go.
            std::vector<uint32_t> remap(p.at.size());
            auto &fine=slices[k].index[0];
            const size_t used=meshopt_optimizeVertexFetchRemap(remap.data(),fine.data(),fine.size(),p.at.size());
            base[k]=uint32_t(m.vertex_positions.size());
            m.vertex_positions.resize(base[k]+used); m.vertex_normals.resize(base[k]+used);
            m.vertex_uvset_0.resize(base[k]+used); m.vertex_colors.resize(base[k]+used);
            for(size_t i=0;i<remap.size();i++) if(remap[i]!=~0u) {
                const size_t to=base[k]+remap[i];
                m.vertex_positions[to]=p.at[i]; m.vertex_normals[to]=p.normal[i];
                m.vertex_uvset_0[to]=p.uv[i]; m.vertex_colors[to]=p.color[i];
            }
            for(auto &list:slices[k].index) for(auto &i:list) i=remap[i];
        }
        m.subsets_per_lod=uint32_t(piles.size());
        for(int level=0;level<levels;level++) for(size_t k=0;k<piles.size();k++) {
            auto &part=m.subsets.emplace_back();
            part.materialID=skins[k];
            part.indexOffset=uint32_t(m.indices.size());
            part.indexCount=uint32_t(slices[k].index[level].size());
            for(auto i:slices[k].index[level]) m.indices.push_back(base[k]+i);
        }
    }
    void load(Scene &s) {
        const char *names[Finishes]={"paint","paint","paint","carbon","metal","matt","rubber","matt","matt"};
        for(int k=0;k<Finishes;k++) {
            auto id=s.Entity_CreateMaterial(std::string("Car ")+(k==Glow?"glow":k==Lamp?"lamp":k==Decal?"decal":k==Accent?"accent":names[k]));
            auto &mat=*s.materials.GetComponent(id);
            Circuit::map(mat,Mat::BASECOLORMAP,std::string("Car_")+names[k]+".png");
            Circuit::map(mat,Mat::NORMALMAP,std::string("Car_")+names[k]+"_n.png");
            Circuit::map(mat,Mat::SURFACEMAP,std::string("Car_")+names[k]+"_s.png");
            mat.SetUseVertexColors(true);
            mat.SetOcclusionEnabled_Primary(true);
            mat.SetRoughness(1); mat.SetMetalness(1);
            mat.SetNormalMapStrength(k==Carbon?.55f:k==Rubber?.8f:.4f);
            if(k==Paint || k==Accent || k==Decal || k==Carbon) {
                mat.shaderType=Mat::SHADERTYPE_PBR_CLEARCOAT;
                mat.SetClearcoatFactor(k==Carbon?.65f:1);
                mat.SetClearcoatRoughness(k==Carbon?.10f:.045f);
            }
            if(k==Glow) mat.SetEmissiveColor({.05f,.75f,.45f,1.6f});
            if(k==Lamp) mat.SetEmissiveColor({1,.012f,.004f,2.2f});
            materials.push_back(id);
        }
        std::ifstream in("Serein/Car.bin",std::ios::binary);
        in.exceptions(std::ios::failbit|std::ios::badbit);
        char magic[4]; uint32_t count=0;
        in.read(magic,4); in.read((char*)&count,4);
        if(std::string(magic,4)!="CAR1" || !count || count>Groups*Finishes) throw std::runtime_error("Invalid car model");
        // Team colours come from the object, so painted panels need meshes of their own. The rest of a group shares one.
        struct Lot { int group,tint; std::vector<Pile> piles; std::vector<Entity> skins; float extent=0; std::unique_ptr<SceneMesh> mesh; };
        std::map<std::pair<int,int>,Lot> lots;
        while(count--) {
            uint32_t head[4];
            in.read((char*)head,sizeof head);
            if(head[0]>=Groups || head[1]>=Finishes || !head[2] || head[2]>4000000 || !head[3] || head[3]%3 || head[3]>9000000) throw std::runtime_error("Invalid car part");
            Pile p;
            p.at.resize(head[2]); p.normal.resize(head[2]); p.uv.resize(head[2]); p.color.resize(head[2]); p.index.resize(head[3]);
            in.read((char*)p.at.data(),head[2]*12ull); in.read((char*)p.normal.data(),head[2]*12ull);
            in.read((char*)p.uv.data(),head[2]*8ull); in.read((char*)p.color.data(),head[2]*4ull);
            in.read((char*)p.index.data(),head[3]*4ull);
            file+=head[3]/3;
            const int group=int(head[0]),finish=int(head[1]),tint=finish==Paint?1:finish==Accent?2:finish==Lamp?3:0;
            auto &lot=lots[{group,tint}];
            lot.group=group; lot.tint=tint;
            const P c=pivot(group);
            P low{1e9f,1e9f,1e9f},high{-1e9f,-1e9f,-1e9f};
            for(auto &q:p.at) {
                q={q.x-c.x,q.y-c.y,q.z-c.z};
                low={std::min(low.x,q.x),std::min(low.y,q.y),std::min(low.z,q.z)};
                high={std::max(high.x,q.x),std::max(high.y,q.y),std::max(high.z,q.z)};
            }
            lot.extent=std::max({lot.extent,high.x-low.x,high.y-low.y,high.z-low.z});
            lot.piles.push_back(std::move(p));
            lot.skins.push_back(materials[finish]);
        }
        std::vector<std::thread> crew;
        std::atomic<bool> failed=false;
        for(auto &[key,lot]:lots) crew.emplace_back([&failed,&lot=lot] {
            try {lot.mesh=std::make_unique<SceneMesh>(); reduce(*lot.mesh,lot.piles,lot.skins,lot.extent);}
            catch(...) {failed=true;}
        });
        for(auto &t:crew) t.join();
        if(failed) throw std::runtime_error("The car model could not be simplified");
        for(auto &[key,lot]:lots) {
            const auto id=s.Entity_CreateMesh("Car part");
            auto &m=*s.meshes.GetComponent(id);
            m=std::move(*lot.mesh);
            m.SetQuantizedPositionsDisabled(true);
            m.SetDoubleSided(true);
            m.CreateRenderData();
            for(uint32_t k=0;k<m.subsets_per_lod;k++) triangles+=m.subsets[k].indexCount/3;
            parts.push_back({id,lot.group,lot.tint,lot.extent});
        }
    }
    int add(Scene &s,int team,bool ghost=false) {
        Car car;
        for(auto &p:parts) {
            auto id=s.Entity_CreateObject("Car");
            auto &o=*s.objects.GetComponent(id);
            o.meshID=p.mesh;
            o.lod_bias=-1;
            o.draw_distance=p.group==Body?1800.f:700.f;
            if(ghost) o.SetCastShadow(false);
            car.objects.push_back(id);
        }
        cars.push_back(car);
        dress(s,int(cars.size())-1,team,ghost?.45f:1);
        return int(cars.size())-1;
    }
    void dress(Scene &s,int index,int team,float solid=1) const {
        const auto &l=liveries[team%teams];
        for(size_t k=0;k<parts.size();k++) {
            const P c=parts[k].tint==1?l.paint:parts[k].tint==2?l.accent:P{1,1,1};
            s.objects.GetComponent(cars[index].objects[k])->color={c.x,c.y,c.z,solid};
        }
    }
    void show(Scene &s,int index,bool visible) const {
        for(auto id:cars[index].objects) s.objects.GetComponent(id)->SetRenderable(visible);
    }
    // Placement on the road plus the lean of the body on its springs.
    struct Pose { double x=0,z=0; float y=0,yaw=0,roadPitch=0,roadRoll=0,pitch=0,roll=0,angle=0,spin[4]{}; bool braking=false; };
    static Pose pose(const Machine &m) {
        Pose p{m.x,m.z,m.y,m.yaw,m.roadPitch,m.roadRoll,m.pitch,m.roll,m.angle};
        for(int k=0;k<4;k++) p.spin[k]=m.spin[k];
        p.braking=m.brake>.05f || m.held;
        return p;
    }
    // A point of the body in the world.
    static P fix(const Pose &p,P at) {
        const XMVECTOR road=XMQuaternionRotationRollPitchYaw(-p.roadPitch,p.yaw,-p.roadRoll),body=XMQuaternionMultiply(XMQuaternionRotationRollPitchYaw(-p.pitch,0,p.roll),road);
        P o;
        XMStoreFloat3(&o,XMVectorSet(float(p.x),p.y,float(p.z),0)+XMVector3Rotate(XMLoadFloat3(&at),body));
        return o;
    }
    void place(Scene &s,int index,const Pose &p) const {
        const XMVECTOR road=XMQuaternionRotationRollPitchYaw(-p.roadPitch,p.yaw,-p.roadRoll);
        const XMVECTOR body=XMQuaternionMultiply(XMQuaternionRotationRollPitchYaw(-p.pitch,0,p.roll),road);
        const XMVECTOR at=XMVectorSet(float(p.x),p.y,float(p.z),0);
        for(size_t k=0;k<parts.size();k++) {
            const int g=parts[k].group;
            const P c=pivot(g);
            const bool sprung=g==Body || g==Helm;
            const XMVECTOR frame=sprung?body:road;
            // The body leans around a point near the road.
            const XMVECTOR where=at+XMVector3Rotate(XMLoadFloat3(&c),frame);
            XMVECTOR own=XMQuaternionIdentity();
            if(g==Helm) own=XMQuaternionRotationRollPitchYaw(0,0,-p.angle*7);
            if(g==WheelFL || g==WheelFR || g==WheelRL || g==WheelRR) own=XMQuaternionRotationRollPitchYaw(p.spin[g-WheelFL],0,0);
            if(g==WheelFL || g==WheelFR || g==HubFL || g==HubFR) own=XMQuaternionMultiply(own,XMQuaternionRotationRollPitchYaw(0,p.angle,0));
            const auto id=cars[index].objects[k];
            auto &tr=*s.transforms.GetComponent(id);
            XMStoreFloat4(&tr.rotation_local,XMQuaternionMultiply(own,frame));
            XMStoreFloat3(&tr.translation_local,where);
            tr.SetDirty();
            if(parts[k].tint==3) {const float on=p.braking?1.f:.06f; s.objects.GetComponent(id)->emissiveColor={on,on,on,1};}
        }
    }
};
}
