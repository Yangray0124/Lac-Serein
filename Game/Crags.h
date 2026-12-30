#pragma once
#include "Sectors.h"
#include "Circuit.h"

namespace alpine {
struct Crags {
    using Scene=wi::scene::Scene;
    using P=Circuit::P;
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
        simplify(m,.28f,.012f,false);
        simplify(m,.065f,.035f,false);
        simplify(m,.018f,.1f,false);
        m.CreateRenderData();
        return id;
    }
    static void create(Scene &s,const Circuit &route) {
        auto cliff=load(s,"rock_face_01"), rock=load(s,"boulder_01");
        auto place=[&](P p,float angle,float scale,int type,float pitch) {
            if(type!=0) for(float d:{900.f,8970.f,535.f,2170.f,4495.f,6920.f,8370.f,980.f,2405.f,6130.f,7735.f,9130.f}) {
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
            tr.RotateRollPitchYaw(P{pitch,angle,type==0?.48f*sinf(.123f*p.x+p.z):0.f});
            if(type!=0) p.y-=scale*.32f;
            tr.Translate(p);
            auto &obj=*s.objects.GetComponent(id);
            obj.meshID=type==0?cliff:rock;
            obj.draw_distance=type==0?3600.f:std::clamp(420.f*scale,165.f,870.f);
            obj.lod_bias=type==0?-.7f:-.25f;
            float shade=(type==0?1.28f:.84f)+.09f*sinf(angle*15);
            obj.color={shade,shade*.98f,shade*.94f,1};
        };
        std::ifstream in("Serein/Crags.bin",std::ios::binary|std::ios::ate);
        in.exceptions(std::ios::badbit|std::ios::failbit);
        auto bytes=std::streamoff(in.tellg());
        if(bytes<=0 || bytes%28 || bytes>56000) throw std::runtime_error("Bad crag list");
        in.seekg(0);
        for(int i=0;i<bytes/28;i++) {
            float a[7];
            in.read((char*)a,sizeof(a));
            place({a[0],a[1],a[2]},a[3],a[4],int(a[5]),a[6]);
        }
        std::ifstream verge("Serein/Stones.bin",std::ios::binary|std::ios::ate);
        verge.exceptions(std::ios::badbit|std::ios::failbit);
        bytes=std::streamoff(verge.tellg());
        if(bytes<=0 || bytes%16 || bytes>160000) throw std::runtime_error("Bad stone list");
        verge.seekg(0);
        for(int i=0;i<bytes/16;i++) {
            float a[4]; verge.read((char*)a,16);
            place({a[0],a[1],a[2]},2.4f*i,a[3],1,0);
        }
    }
};
}
