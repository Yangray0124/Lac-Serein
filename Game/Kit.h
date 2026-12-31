#pragma once
#include "Scenery.h"

namespace alpine {
// Modelled people and props with four levels each, packed by Tools/models.py. Every copy shares its mesh.
struct Kit {
    using Scene=wi::scene::Scene;
    using P=Circuit::P;
    struct Model { Entity mesh=0; P low{},high{}; };
    static inline std::map<std::string,Model> models;
    // The people of every pose. A model of theirs is called who-pose.
    static inline std::map<std::string,std::vector<std::string>> cast;

    static Entity skin(Scene &s,const std::string &name) {
        using Mat=wi::scene::MaterialComponent;
        static std::map<std::string,Entity> made;
        auto &id=made[name];
        if(id) return id;
        id=s.Entity_CreateMaterial(name);
        auto &mat=*s.materials.GetComponent(id);
        const bool person=name.find('~')==name.npos,lively=name.back()=='!';
        Scenery::shaded.push_back(id);
        const std::string file="Kit/"+(lively?name.substr(0,name.size()-1):name);
        Circuit::map(mat,Mat::BASECOLORMAP,file+"_c.dds");
        Circuit::map(mat,Mat::NORMALMAP,file+"_n.dds");
        mat.SetDoubleSided(true);
        if(person) {
            mat.SetAlphaRef(.5f);
            mat.SetRoughness(.88f);
            mat.SetReflectance(.028f);
            mat.SetNormalMapStrength(.8f);
            mat.SetUseWind(true);
            mat.userdata={0x50454f50u,6,lively?1u:0u,0}; // PEOP. Wind.hlsli moves them, SurfacePolicy.hlsli dyes shirt and cap.
        } else {
            Circuit::map(mat,Mat::SURFACEMAP,file+"_s.dds");
            mat.SetOcclusionEnabled_Primary(true);
            mat.SetRoughness(1);
            mat.SetMetalness(1);
        }
        return id;
    }
    static void load(Scene &s) {
        if(!models.empty()) return;
        std::ifstream in("Serein/Kit.bin",std::ios::binary);
        in.exceptions(std::ios::badbit|std::ios::failbit);
        char magic[4];
        uint32_t count;
        in.read(magic,4).read((char*)&count,4);
        if(memcmp(magic,"KIT1",4) || count>400) throw std::runtime_error("Serein/Kit.bin is invalid");
        auto text=[&] {char t[40]; in.read(t,40); t[39]=0; return std::string(t);};
        for(uint32_t k=0;k<count;k++) {
            const auto name=text();
            uint32_t n,parts;
            in.read((char*)&n,4).read((char*)&parts,4);
            if(!n || n>200000 || !parts || parts>8) throw std::runtime_error("Bad model "+name);
            std::vector<Entity> skins;
            for(uint32_t i=0;i<parts;i++) skins.push_back(skin(s,text()));
            std::vector<uint32_t> sizes(4*parts);
            in.read((char*)sizes.data(),4*sizes.size());
            const Entity id=s.Entity_CreateMesh(name);
            auto &m=*s.meshes.GetComponent(id);
            m.SetDoubleSided(true);
            m.vertex_positions.resize(n); m.vertex_normals.resize(n); m.vertex_uvset_0.resize(n);
            in.read((char*)m.vertex_positions.data(),12*n).read((char*)m.vertex_normals.data(),12*n).read((char*)m.vertex_uvset_0.data(),8*n);
            uint32_t total=0;
            for(size_t i=0;i<sizes.size();i++) {
                auto &part=m.subsets.emplace_back();
                part.materialID=skins[i%parts];
                part.indexOffset=total;
                part.indexCount=sizes[i];
                total+=sizes[i];
            }
            m.subsets_per_lod=parts;
            m.indices.resize(total);
            in.read((char*)m.indices.data(),4*total);
            if(*std::max_element(m.indices.begin(),m.indices.end())>=n) throw std::runtime_error("Bad index in "+name);
            Model model{id,{1e9f,1e9f,1e9f},{-1e9f,-1e9f,-1e9f}};
            for(auto &p:m.vertex_positions) {
                model.low={std::min(model.low.x,p.x),std::min(model.low.y,p.y),std::min(model.low.z,p.z)};
                model.high={std::max(model.high.x,p.x),std::max(model.high.y,p.y),std::max(model.high.z,p.z)};
            }
            if(const auto cut=name.find('-');cut!=name.npos) {
                // Heads and hands move, feet and seats stay.
                for(auto &p:m.vertex_positions) m.vertex_windweights.push_back(uint8_t(255*std::clamp(p.y/2.2f,0.f,1.f)));
                cast[name.substr(cut+1)].push_back(name.substr(0,cut));
            }
            m.CreateRenderData();
            models[name]=model;
        }
    }
    // The front of a model looks along yaw, which turns from +z to +x. Levels halve with every doubling of the distance.
    static Entity put(Scene &s,const std::string &name,P at,float yaw,float scale=1,P tone={1,1,1},float reach=320,const char *label="Prop") {
        const auto it=models.find(name);
        if(it==models.end()) throw std::runtime_error("No model "+name);
        const auto id=s.Entity_CreateObject(label);
        auto &tr=*s.transforms.GetComponent(id);
        tr.Scale(P{scale,scale,scale});
        tr.RotateRollPitchYaw(P{0,yaw,0});
        tr.Translate(at);
        auto &o=*s.objects.GetComponent(id);
        o.meshID=it->second.mesh;
        o.draw_distance=reach;
        o.lod_bias=-2.2f;
        o.cascadeMask=1;
        o.SetNotVisibleInReflections(true);
        o.color={tone.x,tone.y,tone.z,1};
        return id;
    }
    // Everything that builders have asked for in Scenery::spots.
    static void place(Scene &s) {
        for(auto &q:Scenery::spots) put(s,q.model,q.at,q.yaw,q.scale,q.tone,q.reach);
        Scenery::spots.clear();
    }
};
}
