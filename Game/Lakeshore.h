#pragma once
#include "Districts.h"
namespace alpine {
struct Lakeshore : Districts {
    using Scene=wi::scene::Scene;
    std::vector<Entity> plants;
    static void flora(Mesh &m,Batches &parts,const std::vector<float> &data,const Circuit &route) {
        for(size_t i=0;i<data.size();i+=6) {
            bool cleared=false;
            for(float d:{900.f,8970.f}) {
                auto j=std::lower_bound(route.arc.begin(),route.arc.end(),d)-route.arc.begin();
                P q=route.at(j,16.27f,0);
                if(hypotf(q.x-data[i],q.z-data[i+2])<25) cleared=true;
            }
            if(cleared) continue;
            int kind=int(data[i+3]);
            float angle=data[i+4],r=data[i+5];
            Frame f{m,{data[i],data[i+1],data[i+2]},cosf(angle),sinf(angle),&parts};
            if(kind==0) {
                for(int j=0;j<9;j++) {
                    float a=j*2.4f, x=cosf(a),z=sinf(a);
                    float h=r*(.81f+.23f*sinf(j*7.41f));
                    auto leaf=[&](float t,float w) {
                        float s=r*(.078f+.42f*t*t);
                        return f.pt(x*s-z*w,h*t*1.36f-.1f,z*s+x*w);
                    };
                    float w=.024f;
                    f.panel(leaf(0,w*.25f),leaf(0,-w*.25f),leaf(.67f,w),leaf(.67f,-w),{.088f,.163f,.028f});
                    f.panel(leaf(.67f,w),leaf(.67f,-w),leaf(1,.002f),leaf(1,-.002f),{.352f,.345f,.094f});
                    if(j%3==1) {
                        auto p=leaf(.82f,0);
                        Frame g{m,p,x,z};
                        g.box(0,0,0,.043f,.19f,.04f,{.176f,.073f,.021f});
                    }
                }
            } else if(kind==2 || kind==4) {
                bool stump=kind==2 && i%5==0;
                for(int j=0;j<7;j++) {
                    auto point=[&](int k,float t) {
                        float x=r*.149f*cosf(.897598f*k),y=r*.149f*sinf(.897598f*k);
                        return stump?f.pt(x,t*.97f-.17f,y):f.pt((t-.5f)*r*2.7f,y+.083f,x);
                    };
                    f.panel(point(j,0),point(j+1,0),point(j,1),point(j+1,1),{.09f,.06f,.03f},Timber);
                    f.panel(point(j,1),point(j+1,1),point(j+2,1),point(j+3,1),{.35f,.225f,.123f},Timber);
                }
            } else {
                // Rounded stones, half sunk into the ground.
                for(int j=0;j<3;j++) {
                    const float x=j*.18f*r,w=r*(.043f+.023f*j),shade=.80f+.12f*sinf(i*.7f+j*2.f);
                    auto skin=[&](int k,int ring) {
                        const float a=(k%7)*.8976f,bump=1+.17f*sinf(3*a+i+j)+.09f*sinf(5*a+2.f*j);
                        const float out=ring==0?1.f:ring==1?.86f:.42f,up=ring==0?-.35f:ring==1?.45f:.84f;
                        return f.pt(x+w*out*bump*cosf(a),w*up*(1+.12f*sinf(a+i)),w*out*bump*.86f*sinf(a));
                    };
                    for(int k=0;k<7;k++) {
                        for(int ring=0;ring<2;ring++) f.panel(skin(k,ring),skin(k+1,ring),skin(k,ring+1),skin(k+1,ring+1),{shade,shade,shade},Concrete);
                        f.panel(skin(k,2),skin(k+1,2),f.pt(x,w*.93f,0),f.pt(x,w*.93f,0),{shade,shade,shade},Concrete);
                    }
                }
            }
        }
    }
    void create(Scene &s,const Circuit &route) {
        auto id=s.Entity_CreateMaterial("Shore and uplands");
        auto &mat=*s.materials.GetComponent(id);
        Circuit::finish(mat,.93f);
        mat.userdata.x=0x5241494cu;
        auto read=[](const char *path,unsigned stride){
            std::ifstream in(path,std::ios::binary|std::ios::ate);
            in.exceptions(std::ios::failbit|std::ios::badbit);
            auto bytes=std::streamoff(in.tellg());
            if(bytes<=0 || bytes>2000000 || bytes%(stride*4)) throw std::runtime_error(path);
            std::vector<float> data(bytes/4);
            in.seekg(0); in.read((char*)data.data(),bytes);
            return data;
        };
        Mesh m;
        Batches batches;
        const Frame ground{m,{},1,0,&batches};
        auto paths=read("Serein/Paths.bin",12);
        for(size_t i=0;i<paths.size();i+=12) {
            auto p=[&](int j){return P{paths[i+j],paths[i+j+1],paths[i+j+2]};};
            ground.panel(p(0),p(3),p(6),p(9),{1,1,1},Path);
        }
        furnish(s,m,id,batches);
        Sectors{}.split(s,m,225,false);
        Mesh detail;
        Batches bits;
        flora(detail,bits,read("Serein/Habitat.bin",6),route);
        furnish(s,detail,id,bits);
        size_t start=s.objects.GetCount();
        Sectors{}.split(s,detail,144,false);
        for(size_t i=start;i<s.objects.GetCount();i++) {
            s.objects[i].draw_distance=190;
            s.objects[i].SetCastShadow(false);
            plants.push_back(s.objects.GetEntity(i));
        }
    }
};
}
