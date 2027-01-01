#pragma once
#include "Sectors.h"
#include "Circuit.h"

namespace alpine {
struct Crags {
    using Scene=wi::scene::Scene;
    using P=Circuit::P;
    static inline Entity material{};
    static Entity load(Scene &s,const std::string &name) {
        using Mat=wi::scene::MaterialComponent;
        Entity id=s.Entity_CreateMesh(name);
        Entity mid=s.Entity_CreateMaterial(name);
        auto &mat=*s.materials.GetComponent(mid);
        Circuit::map(mat,Mat::BASECOLORMAP,name+"_diff_1k.jpg");
        Circuit::map(mat,Mat::NORMALMAP,name+"_nor_gl_1k.jpg");
        Circuit::map(mat,Mat::SURFACEMAP,name+"_arm_1k.jpg");
        mat.SetOcclusionEnabled_Primary(true);
        mat.SetRoughness(1);
        mat.SetReflectance(.012f);
        mat.SetDoubleSided(true);
        mat.userdata.x=0x524f434bu; // ROCK, limestone grade in SurfacePolicy.hlsli
        material=mid;
        auto &m=*s.meshes.GetComponent(id);
        m.SetDoubleSided(true);
        std::ifstream in("Serein/"+name+".mesh",std::ios::binary);
        in.exceptions(std::ios::badbit|std::ios::failbit);
        unsigned n,k;
        in.read((char*)&n,4).read((char*)&k,4);
        if(!n || n>100000 || !k || k>300000 || k%3) throw std::runtime_error("Invalid scan");
        m.vertex_positions.resize(n); m.vertex_normals.resize(n);
        m.vertex_uvset_0.resize(n); m.indices.resize(k);
        in.read((char*)m.vertex_positions.data(),12*n).read((char*)m.vertex_normals.data(),12*n);
        in.read((char*)m.vertex_uvset_0.data(),8*n).read((char*)m.indices.data(),4*k);
        if(*std::max_element(m.indices.begin(),m.indices.end())>=n) throw std::runtime_error("Bad scan index");
        m.subsets.resize(1);
        m.subsets[0].materialID=mid;
        m.subsets[0].indexCount=k;
        std::map<std::array<float,5>,uint32_t> seen;
        std::vector<uint32_t> cut;
        for(auto i:m.indices) {
            const auto &p=m.vertex_positions[i]; const auto &t=m.vertex_uvset_0[i];
            cut.push_back(seen.emplace(std::array{roundf(p.x*1e5f),roundf(p.y*1e5f),roundf(p.z*1e5f),roundf(t.x*1e5f),roundf(t.y*1e5f)},i).first->second);
        }
        m.subsets_per_lod=1;
        // Shares of the size of the boulder. The seams of its picture may move as well, or every level would keep 42,000 triangles.
        for(float error:{.002f,.004f,.008f,.016f,.032f}) {
            static constexpr float bend[]={.035f,.035f,.035f};
            std::vector<uint32_t> out(cut.size());
            out.resize(meshopt_simplifyWithAttributes(out.data(),cut.data(),cut.size(),&m.vertex_positions[0].x,n,sizeof(P),&m.vertex_normals[0].x,sizeof(P),bend,3,nullptr,0,error,meshopt_SimplifyPermissive,nullptr));
            if(out.empty() || out.size()>.8f*cut.size()) throw std::runtime_error("The boulder could not be simplified");
            auto level=m.subsets.front();
            level.indexOffset=uint32_t(m.indices.size()); level.indexCount=uint32_t(out.size());
            m.subsets.push_back(level);
            m.indices.insert(m.indices.end(),out.begin(),out.end());
        }
        m.CreateRenderData();
        return id;
    }
    static void create(Scene &s,const Circuit &route) {
        auto rock=load(s,"boulder_01");
        auto place=[&](P p,float angle,float scale,float pitch) {
            for(float d:{900.f,8970.f,535.f,2170.f,4495.f,6920.f,8370.f,980.f,2405.f,6130.f,7735.f,9130.f}) {
                size_t i=std::lower_bound(route.arc.begin(),route.arc.end(),d)-route.arc.begin();
                bool fore=d==900 || d==8970;
                bool stop=d==535 || d==2170 || d==4495 || d==6920 || d==8370;
                P q=route.at(i,fore?16.27f:stop?9.6f:-10.65f,0);
                if(hypotf(q.x-p.x,q.z-p.z)<(fore?26.f:stop?6.f:11.f)) return;
            }
            auto id=s.Entity_CreateObject("Outcrop");
            auto &tr=*s.transforms.GetComponent(id);
            float stretch=1+.21f*sinf(p.x+p.z);
            tr.Scale(P{scale*stretch,scale,scale});
            tr.RotateRollPitchYaw(P{pitch,angle,0});
            p.y-=scale*.32f;
            tr.Translate(p);
            auto &obj=*s.objects.GetComponent(id);
            obj.meshID=rock;
            obj.draw_distance=std::clamp(420.f*scale,165.f,870.f);
            obj.lod_bias=-1.95f;  // Every level starts where its error is half a pixel.
            obj.cascadeMask=scale<1.6f?1:0;
            obj.SetNotVisibleInReflections(true);
            float shade=.92f+.09f*sinf(angle*15);
            obj.color={shade,shade*.98f,shade*.94f,1};
        };
        std::ifstream in(Map::own("Crags.bin"),std::ios::binary|std::ios::ate);
        in.exceptions(std::ios::badbit|std::ios::failbit);
        auto bytes=std::streamoff(in.tellg());
        // Only the first circuit has scanned rocks in its land.
        if(bytes<(Map::alps()?1:0) || bytes%28 || bytes>56000) throw std::runtime_error("Bad crag list");
        in.seekg(0);
        for(int i=0;i<bytes/28;i++) {
            float a[7];
            in.read((char*)a,sizeof(a));
            place({a[0],a[1],a[2]},a[3],a[4],a[6]);
        }
        std::ifstream verge(Map::own("Stones.bin"),std::ios::binary|std::ios::ate);
        verge.exceptions(std::ios::badbit|std::ios::failbit);
        bytes=std::streamoff(verge.tellg());
        if(bytes<=0 || bytes%16 || bytes>160000) throw std::runtime_error("Bad stone list");
        verge.seekg(0);
        for(int i=0;i<bytes/16;i++) {
            float a[4]; verge.read((char*)a,16);
            place({a[0],a[1],a[2]},2.4f*i,a[3],0);
        }
    }
};
}
