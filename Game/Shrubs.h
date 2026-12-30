#pragma once
#include "WickedEngine.h"
#include <fstream>
#include <map>
#include <random>
#include <tuple>
#include <vector>

namespace alpine {
// Shrubs from Tools/shrubs.py. Every one is a dome of leafy sprays that starts at the ground.
struct Shrubs {
    using Point=DirectX::XMFLOAT3;
    using Mesh=wi::scene::MeshComponent;
    using ID=wi::ecs::Entity;
    struct Root {Point at; float kind,size,turn;};
    static constexpr float cell=96;
    std::vector<ID> tiles;
    ID material{};

    static void add(Mesh &m,const Root &r,std::mt19937 &rng) {
        auto random=[&] {return float(rng()>>8)/16777216.f;};
        // Height, radius, sprays, lowest elevation, width, sway and droop: dwarf pine, alpenrose, willow, berry, fern.
        static constexpr struct {float tall,wide; int sprays; float low,fan,sway,droop;} form[]={
            {1.25f,1.55f,17,.10f,1.05f,.05f,.07f},{.72f,.86f,13,.16f,1.12f,.06f,.07f},{2.30f,1.25f,18,.55f,.86f,.20f,.16f},
            {.46f,.78f,10,.18f,1.20f,.05f,.07f},{.86f,.92f,9,.66f,1.02f,.10f,.42f}};
        const int kind=std::clamp(int(r.kind),0,4);
        const auto &f=form[kind];
        static const float share=wi::arguments::HasArgument("upscale")?.72f:1.f;
        const int sprays=int(f.sprays*share+.5f);
        const float tall=f.tall*r.size*(.85f+.3f*random()), wide=f.wide*r.size*(.85f+.3f*random()), lobe=6.283f*random(), hue=random();
        for(int i=0;i<sprays;i++) {
            float t=(i+.5f)/sprays, a=r.turn+2.39996f*i+.5f*random(), e=f.low+(1.48f-f.low)*powf(t,.82f);
            float ce=cosf(e),se=sinf(e),ca=cosf(a),sa=sinf(a);
            // An uneven outline, so no two shrubs share a silhouette.
            float bulge=.80f+.22f*sinf(2*a+lobe)+.12f*sinf(3*a+1.7f*lobe)+.22f*random();
            float length=bulge/sqrtf(ce*ce/(wide*wide)+se*se/(tall*tall)), half=length*f.fan*(.42f+.12f*random())*(2-share), roll=1.5f*(random()-.5f);
            Point out{ce*ca,se,ce*sa}, flat{-sa,0,ca}, up{-se*ca,ce,-se*sa};
            Point side{flat.x*cosf(roll)+up.x*sinf(roll),up.y*sinf(roll),flat.z*cosf(roll)+up.z*sinf(roll)};
            float shade=.80f+.20f*random();
            Point leaf{shade*(.86f+.14f*hue),shade,shade*(.80f+.20f*random())};
            auto k=uint32_t(m.vertex_positions.size());
            for(int s=0;s<3;s++) {
                float v=s*.5f, reach=length*(v-.04f), droop=f.droop*length*v*v;
                for(float edge:{-1.f,1.f}) {
                    Point p{r.at.x+out.x*reach+side.x*half*edge,r.at.y+out.y*reach+side.y*half*edge-droop-.05f,r.at.z+out.z*reach+side.z*half*edge};
                    Point n{out.x*.75f+side.x*edge*.35f,.55f+.5f*se,out.z*.75f+side.z*edge*.35f};
                    float l=sqrtf(n.x*n.x+n.y*n.y+n.z*n.z);
                    // Sprays shade each other towards the middle and the ground.
                    float depth=(.42f+.58f*v)*(.62f+.38f*std::clamp((p.y-r.at.y)/(.7f*tall),0.f,1.f));
                    m.vertex_positions.push_back(p);
                    m.vertex_normals.push_back({n.x/l,n.y/l,n.z/l});
                    m.vertex_tangents.push_back({side.x,side.y,side.z,1});
                    m.vertex_uvset_0.push_back({(kind+.5f+edge*.486f)*.2f,.985f-.97f*v});
                    m.vertex_colors.push_back(wi::Color::fromFloat3({leaf.x*depth,leaf.y*depth,leaf.z*depth}).rgba);
                    m.vertex_windweights.push_back(uint8_t(255*f.sway*v*v));
                }
            }
            for(uint32_t s:{0u,2u}) for(auto o:{0u,1u,2u,2u,1u,3u,2u,1u,0u,3u,1u,2u}) m.indices.push_back(k+s+o);
        }
    }
    template<class Skip> void create(wi::scene::Scene &s,Skip skip) {
        std::ifstream in("Serein/Shrubs.bin",std::ios::binary|std::ios::ate);
        in.exceptions(std::ios::failbit|std::ios::badbit);
        auto size=std::streamoff(in.tellg());
        if(size<=0 || size%sizeof(Root) || size>4000000) throw std::runtime_error("Invalid shrubs");
        std::vector<Root> roots(size/sizeof(Root));
        in.seekg(0);
        in.read(reinterpret_cast<char*>(roots.data()),size);
        material=s.Entity_CreateMaterial("Shrubs");
        auto &mat=*s.materials.GetComponent(material);
        auto &tex=mat.textures[wi::scene::MaterialComponent::BASECOLORMAP];
        tex.name="Vegetation/Shrubs.png";
        tex.resource=wi::resourcemanager::Load(tex.name);
        if(!tex.resource.IsValid()) throw std::runtime_error("Missing shrub atlas");
        mat.SetAlphaRef(.62f);
        mat.SetUseVertexColors(true);
        mat.SetUseWind(true);
        mat.SetRoughness(.80f);
        mat.SetReflectance(.02f);
        mat.SetSubsurfaceScatteringColor({.46f,.69f,.23f});
        mat.SetSubsurfaceScatteringAmount(.05f);
        // Knee-high plants are a few pixels tall at 200 m. Only pine and willow are drawn farther out.
        std::map<std::tuple<int,int,bool>,std::vector<Root>> cells;
        for(auto &r:roots) if(!skip(r.at)) cells[{int(floorf(r.at.x/cell)),int(floorf(r.at.z/cell)),r.kind==0 || r.kind==2}].push_back(r);
        std::mt19937 rng(8841);
        for(auto &[key,group]:cells) {
            ID mesh=s.Entity_CreateMesh("Shrubs");
            auto &m=*s.meshes.GetComponent(mesh);
            for(auto &r:group) add(m,r,rng);
            m.SetQuantizedPositionsDisabled(true);
            m.subsets.resize(1);
            m.subsets[0].materialID=material;
            m.subsets[0].indexCount=uint32_t(m.indices.size());
            m.CreateRenderData();
            ID e=s.Entity_CreateObject("Shrubs");
            auto &object=*s.objects.GetComponent(e);
            object.meshID=mesh;
            object.draw_distance=std::get<2>(key)?460.f:210.f;
            object.cascadeMask=1;
            object.SetNotVisibleInReflections(true);
            tiles.push_back(e);
        }
    }
    void show(wi::scene::Scene &s,bool on) {for(auto e:tiles) s.objects.GetComponent(e)->SetRenderable(on);}
};
}
