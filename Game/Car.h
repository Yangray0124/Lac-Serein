#pragma once
#include <future>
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
    enum Group { Body, Helm, WheelFL, WheelFR, WheelRL, WheelRR, HubFL, HubFR, Driver, Groups };
    enum Finish { Paint, Accent, Decal, Carbon, Metal, Matt, Rubber, Glow, Lamp, Disc, Head, Finishes };
    struct Livery { const char *name; P paint,accent; };
    static constexpr Livery liveries[]={
        {"COBALT",{.006f,.060f,.40f},{1,.60f,.03f}}, {"ROSSO",{.46f,.008f,.007f},{.80f,.76f,.66f}},
        {"ALPINE",{.70f,.70f,.67f},{.60f,.012f,.01f}}, {"FOREST",{.008f,.085f,.032f},{.75f,.46f,.10f}},
        {"SUNSET",{.80f,.17f,.008f},{.010f,.035f,.12f}}, {"GRAPHITE",{.022f,.024f,.028f},{.02f,.55f,.42f}}};
    static constexpr int teams=int(std::size(liveries));
    struct Part { Entity mesh; int group,tint; float extent; std::vector<uint8_t> light; };
    // ground is the soft shade on the road below the car.
    struct Car { std::vector<Entity> objects; Entity ground{}; bool shown=false; };
    std::vector<Part> parts;
    std::vector<Car> cars;
    std::vector<Entity> materials;
    Entity shade{};
    size_t triangles=0,file=0;

    static P pivot(int group) {
        constexpr float side=.72f,axle=1.68f,level=.36f;
        switch(group) {
        case Helm: return {0,.54f,.215f};
        case Driver: return {0,.55f,0};
        case WheelFL: case HubFL: return {-side,level,axle};
        case WheelFR: case HubFR: return {side,level,axle};
        case WheelRL: return {-side,level,-axle};
        case WheelRR: return {side,level,-axle};
        default: return {0,0,0};
        }
    }
    struct Pile { std::vector<P> at,normal; std::vector<DirectX::XMFLOAT2> uv; std::vector<uint32_t> color,index; std::vector<uint8_t> light; bool flat=false; };

    // Ten levels of detail. Every level doubles the allowed error, which stays below a pixel at the size where it is used.
    // The first two are for a camera within arm's reach. From the fifth on the edges between two finishes or pictures may move as well.
    // Without that the simplifier stops at a hundred thousand triangles, for a car that is as wide as a thumbnail.
    static void reduce(SceneMesh &m,std::vector<uint8_t> &light,std::vector<Pile> &piles,float extent) {
        constexpr int most=10;
        const int first=Quality::waits()?3:0,levels=most-first;
        struct Slice { std::vector<uint32_t> index[most]; };
        std::vector<Slice> slices(piles.size());
        std::vector<uint32_t> base(piles.size());
        each(piles.size(),[&](size_t k) {
            auto &p=piles[k];
            std::vector<uint32_t> cut=p.index;
            // The normals keep bevels and creases from smearing, and the light keeps the shade on flat faces.
            struct Look { P normal; float light; };
            std::vector<Look> looks(p.at.size());
            for(size_t i=0;i<looks.size();i++) looks[i]={p.normal[i],p.light[i]/255.f};
            for(int level=0;level<levels;level++) {
                const float error=std::max(extent*.00030f,.0004f)*.25f*float(1<<(level+first));
                std::vector<uint32_t> out(cut.size());
                const unsigned options=meshopt_SimplifyErrorAbsolute|(level+first>3?meshopt_SimplifyPrune|meshopt_SimplifyPermissive:0u);
                // Stripes and letters are thin and flat with a rounded edge. Without a stricter limit they wrinkle like cloth.
                const float bend=p.flat?.08f:.012f,weights[4]={bend,bend,bend,.016f};
                const size_t size=meshopt_simplifyWithAttributes(out.data(),cut.data(),cut.size(),&p.at[0].x,p.at.size(),sizeof(P),
                    &looks[0].normal.x,sizeof(Look),weights,4,nullptr,0,error,options,nullptr);
                out.resize(size);
                // Something of every finish must remain, because all levels need the same number of subsets.
                if(out.empty()) out.assign(cut.begin(),cut.begin()+3);
                meshopt_optimizeVertexCache(out.data(),out.data(),out.size(),p.at.size());
                slices[k].index[level]=out;
                cut=std::move(out);
            }
        });
        for(size_t k=0;k<piles.size();k++) {
            auto &p=piles[k];
            // Vertices that even the finest level does not use can go.
            std::vector<uint32_t> remap(p.at.size());
            auto &fine=slices[k].index[0];
            const size_t used=meshopt_optimizeVertexFetchRemap(remap.data(),fine.data(),fine.size(),p.at.size());
            base[k]=uint32_t(m.vertex_positions.size());
            m.vertex_positions.resize(base[k]+used); m.vertex_normals.resize(base[k]+used);
            m.vertex_uvset_0.resize(base[k]+used); m.vertex_colors.resize(base[k]+used); light.resize(base[k]+used);
            for(size_t i=0;i<remap.size();i++) if(remap[i]!=~0u) {
                const size_t to=base[k]+remap[i];
                m.vertex_positions[to]=p.at[i]; m.vertex_normals[to]=p.normal[i];
                m.vertex_uvset_0[to]=p.uv[i]; m.vertex_colors[to]=p.color[i]; light[to]=p.light[i];
            }
            for(auto &list:slices[k].index) for(auto &i:list) i=remap[i];
        }
        m.subsets_per_lod=uint32_t(piles.size());
        for(int level=0;level<levels;level++) for(size_t k=0;k<piles.size();k++) {
            auto &part=m.subsets.emplace_back();
            part.indexOffset=uint32_t(m.indices.size());
            part.indexCount=uint32_t(slices[k].index[level].size());
            for(auto i:slices[k].index[level]) m.indices.push_back(base[k]+i);
        }
    }
    // Team colours come from the object, so painted panels need meshes of their own. The rest of a group shares one.
    struct Lot { int group,tint; std::vector<Pile> piles; std::vector<int> finish; float extent=0; std::unique_ptr<SceneMesh> mesh; std::vector<uint8_t> light; };
    std::future<std::map<std::pair<int,int>,Lot>> ready;
    // Reads and simplifies the car beside the rest of the loading. load() waits for it.
    void prepare() {ready=std::async(std::launch::async,[this] {return model();});}
    std::map<std::pair<int,int>,Lot> model() {
        std::ifstream in("Serein/Car.bin",std::ios::binary);
        in.exceptions(std::ios::failbit|std::ios::badbit);
        char magic[4]; uint32_t count=0;
        in.read(magic,4); in.read((char*)&count,4);
        if(std::string(magic,4)!="CAR2" || !count || count>Groups*Finishes) throw std::runtime_error("Invalid car model");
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
            p.flat=head[1]==Decal;
            // Tools/car.py keeps the daylight in the opacity.
            p.light.resize(head[2]);
            for(size_t i=0;i<p.color.size();i++) {p.light[i]=uint8_t(p.color[i]>>24); p.color[i]|=0xff000000u;}
            file+=head[3]/3;
            const int group=int(head[0]),finish=int(head[1]),tint=finish==Paint?1:finish==Accent?2:finish==Lamp?3:finish==Head?4:0;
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
            lot.finish.push_back(finish);
        }
        std::vector<std::thread> crew;
        std::atomic<bool> failed=false;
        for(auto &[key,lot]:lots) crew.emplace_back([&failed,&lot=lot] {
            try {lot.mesh=std::make_unique<SceneMesh>(); reduce(*lot.mesh,lot.light,lot.piles,lot.extent);}
            catch(...) {failed=true;}
        });
        for(auto &t:crew) t.join();
        if(failed) throw std::runtime_error("The car model could not be simplified");
        return lots;
    }
    void load(Scene &s) {
        const char *names[Finishes]={"paint","paint","paint","carbon","metal","matt","rubber","matt","matt","matt","matt"};
        for(int k=0;k<Finishes;k++) {
            auto id=s.Entity_CreateMaterial(std::string("Car ")+(k==Glow?"glow":k==Lamp?"lamp":k==Disc?"disc":k==Head?"headlamp":k==Decal?"decal":k==Accent?"accent":names[k]));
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
                mat.SetClearcoatRoughness(k==Carbon?.10f:.035f);
            }
            // Game/Bodywork.hlsli draws the surfaces. It finds the land around the circuit and the print of the tyres in slots that these materials do not use.
            mat.userdata.x=0x43415200u|uint32_t(k);
            Circuit::map(mat,Mat::SHEENCOLORMAP,"Skyline.png");
            if(mat.shaderType==Mat::SHADERTYPE_PBR) mat.shaderType=Mat::SHADERTYPE_PBR_TERRAINBLENDED; // see SurfacePolicy.hlsli
            if(k==Rubber) Circuit::map(mat,Mat::SHEENROUGHNESSMAP,"Car_print.png");
            if(k==Disc) mat.SetEmissiveColor({1,.10f,.008f,1.7f});
            if(k==Head) mat.SetEmissiveColor({1,.97,.93f,26});
            if(k==Glow) mat.SetEmissiveColor({.05f,.75f,.45f,1.6f});
            if(k==Lamp) mat.SetEmissiveColor({1,.012f,.004f,2.2f});
            materials.push_back(id);
        }
        if(!ready.valid()) prepare();
        auto lots=ready.get();
        for(auto &[key,lot]:lots) {
            const auto id=s.Entity_CreateMesh("Car part");
            auto &m=*s.meshes.GetComponent(id);
            m=std::move(*lot.mesh);
            for(size_t k=0;k<m.subsets.size();k++) m.subsets[k].materialID=materials[lot.finish[k%m.subsets_per_lod]];
            m.SetQuantizedPositionsDisabled(true);
            m.SetDoubleSided(true);
            m.CreateRenderData();
            for(uint32_t k=0;k<m.subsets_per_lod;k++) triangles+=m.subsets[k].indexCount/3;
            parts.push_back({id,lot.group,lot.tint,lot.extent,std::move(lot.light)});
        }
        // Without direct sun nothing else ties the car to the road. Tools/car.py works out how much of the sky each spot below it still sees.
        const auto skin=s.Entity_CreateMaterial("Shade below cars");
        auto &mat=*s.materials.GetComponent(skin);
        mat.shaderType=Mat::SHADERTYPE_UNLIT;
        mat.userBlendMode=wi::enums::BLENDMODE_ALPHA;
        Circuit::map(mat,Mat::BASECOLORMAP,"Car_shade.dds");
        mat.SetBaseColor({0,0,0,1});
        mat.SetDoubleSided(true);
        mat.userdata.x=0x53484144;
        shade=s.Entity_CreateMesh("Shade below cars");
        auto &m=*s.meshes.GetComponent(shade);
        // A little larger than what the picture covers, since the road is seen through it at an angle. See the end of Bodywork.hlsli.
        constexpr float w=1.9f,l=3.6f;
        m.vertex_positions={{-w,0,l},{w,0,l},{-w,0,-l},{w,0,-l}};
        m.vertex_normals.assign(4,{0,1,0});
        m.vertex_uvset_0={{0,0},{1,0},{0,1},{1,1}};
        m.indices={0,1,2,2,1,3};
        auto &part=m.subsets.emplace_back();
        part.materialID=skin; part.indexCount=6;
        m.SetQuantizedPositionsDisabled(true);
        m.CreateRenderData();
    }
    int add(Scene &s,int team,bool ghost=false) {
        Car car;
        for(auto &p:parts) {
            auto id=s.Entity_CreateObject("Car");
            auto &o=*s.objects.GetComponent(id);
            o.meshID=p.mesh;
            // Errors stay below a third of a pixel. Beyond 170 m the shadow of a car is one dot of the last shadow map.
            o.lod_bias=2;
            o.cascadeMask=1;
            o.draw_distance=p.group==Body?1800.f:700.f;
            if(ghost) o.SetCastShadow(false);
            o.vertex_ao.assign(p.light.begin(),p.light.end());
            o.CreateRenderData();
            car.objects.push_back(id);
        }
        car.ground=s.Entity_CreateObject("Shade below cars");
        auto &o=*s.objects.GetComponent(car.ground);
        o.meshID=shade; o.draw_distance=350;
        o.SetCastShadow(false); o.SetNotVisibleInReflections(true);
        if(ghost) o.color.w=0;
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
    // Where on the circuit the reflections are taken from, in panoramas of Tools/skyline.py.
    void around(Scene &s,float place) const {
        for(auto id:materials) {
            auto &mat=*s.materials.GetComponent(id);
            memcpy(&mat.userdata.y,&place,4);
            mat.SetDirty();
        }
    }
    void show(Scene &s,int index,bool visible) {
        cars[index].shown=visible;
        for(size_t k=0;k<parts.size();k++) s.objects.GetComponent(cars[index].objects[k])->SetRenderable(visible && parts[k].tint!=4);
        auto &below=*s.objects.GetComponent(cars[index].ground);
        below.SetRenderable(visible && below.color.w>0);
    }
    // Placement on the road plus the lean of the body on its springs.
    struct Pose { double x=0,z=0; float y=0,yaw=0,roadPitch=0,roadRoll=0,pitch=0,roll=0,angle=0,spin[4]{}; bool braking=false,beams=false; float heat=0,nod=0,lean=0,rest=0,heave=0; };
    // Middle of a headlamp and of a tail lamp, on the right-hand side.
    static constexpr P headlamp{.206f,.402f,2.17f},tail{0,.255f,-2.15f},strip{.525f,.79f,-2.35f};

    static Pose pose(const Machine &m) {
        Pose p{m.x,m.z,m.y,m.yaw,m.roadPitch,m.roadRoll,m.pitch+m.tilt,m.roll,m.angle};
        p.heave=m.heave;
        for(int k=0;k<4;k++) p.spin[k]=m.spin[k];
        p.braking=m.brake>.05f || m.held;
        // Discs glow above six hundred degrees. The head of the driver follows the forces.
        p.heat=powf(std::clamp((m.heat-.30f)/.60f,0.f,1.f),1.6f);
        // The shade below the car fades in the air and in grass, which hides the ground anyway.
        p.rest=std::clamp(1-m.gap/.35f,0.f,1.f)*(1-.6f*m.grass);
        p.nod=std::clamp(m.ax*.0022f,-.07f,.03f); p.lean=std::clamp(m.ay*.0040f,-.11f,.11f);
        return p;
    }
    // A point of the body in the world.
    static P fix(const Pose &p,P at) {
        const XMVECTOR road=XMQuaternionRotationRollPitchYaw(-p.roadPitch,p.yaw,-p.roadRoll),body=XMQuaternionMultiply(XMQuaternionRotationRollPitchYaw(-p.pitch,0,p.roll),road);
        P o;
        XMStoreFloat3(&o,XMVectorSet(float(p.x),p.y+p.heave,float(p.z),0)+XMVector3Rotate(XMLoadFloat3(&at),body));
        return o;
    }
    void place(Scene &s,int index,const Pose &p) const {
        const XMVECTOR road=XMQuaternionRotationRollPitchYaw(-p.roadPitch,p.yaw,-p.roadRoll);
        const XMVECTOR body=XMQuaternionMultiply(XMQuaternionRotationRollPitchYaw(-p.pitch,0,p.roll),road);
        const XMVECTOR at=XMVectorSet(float(p.x),p.y,float(p.z),0);
        if(auto &below=*s.objects.GetComponent(cars[index].ground); below.IsRenderable()) {
            below.color.w=std::max(p.rest,.01f);
            auto &tr=*s.transforms.GetComponent(cars[index].ground);
            XMStoreFloat4(&tr.rotation_local,road);
            XMStoreFloat3(&tr.translation_local,at+XMVector3Rotate(XMVectorSet(0,.05f,0,0),road));
            tr.SetDirty();
        }
        for(size_t k=0;k<parts.size();k++) {
            const int g=parts[k].group;
            const P c=pivot(g);
            const bool sprung=g==Body || g==Helm || g==Driver;
            const XMVECTOR frame=sprung?body:road;
            // The body leans around a point near the road.
            // The weight of the car presses the tyres flat below. Eight millimetres make a foot of fifteen centimetres instead of a line.
            const XMVECTOR where=at+XMVectorSet(0,sprung?p.heave:-.008f,0,0)+XMVector3Rotate(XMLoadFloat3(&c),frame);
            XMVECTOR own=XMQuaternionIdentity();
            if(g==Helm) own=XMQuaternionRotationRollPitchYaw(0,0,-p.angle*7);
            if(g==Driver) own=XMQuaternionRotationRollPitchYaw(-p.nod,p.angle*.45f,p.lean);
            if(g==WheelFL || g==WheelFR || g==WheelRL || g==WheelRR) own=XMQuaternionRotationRollPitchYaw(p.spin[g-WheelFL],0,0);
            if(g==WheelFL || g==WheelFR || g==HubFL || g==HubFR) own=XMQuaternionMultiply(own,XMQuaternionRotationRollPitchYaw(0,p.angle,0));
            const auto id=cars[index].objects[k];
            auto &tr=*s.transforms.GetComponent(id);
            XMStoreFloat4(&tr.rotation_local,XMQuaternionMultiply(own,frame));
            XMStoreFloat3(&tr.translation_local,where);
            tr.SetDirty();
            if(g>=WheelFL && g<=WheelRR && parts[k].tint==0) s.objects.GetComponent(id)->emissiveColor={p.heat,p.heat,p.heat,1};
            // The tail lamps glow whenever the headlights burn.
            if(parts[k].tint==3) {const float on=p.braking?1.f:p.beams?.30f:.06f; s.objects.GetComponent(id)->emissiveColor={on,on,on,1};}
            // The lamp pods are only fitted for the dark.
            if(parts[k].tint==4) s.objects.GetComponent(id)->SetRenderable(cars[index].shown && p.beams);
        }
    }
};
}
