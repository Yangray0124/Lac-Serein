#pragma once
#include "Districts.h"
namespace alpine {
struct Lakeshore : Districts {
    using Scene=wi::scene::Scene;
    Entity launch{},cabin{};
    float time=0;
    std::vector<Entity> plants;
    static Entity drawable(Scene &s,Mesh &src,Entity mat) {
        auto mesh=s.Entity_CreateMesh("Excursion");
        auto &m=*s.meshes.GetComponent(mesh);
        m=std::move(src);
        m.SetDoubleSided(true);
        m.subsets.resize(1);
        m.subsets[0].materialID=mat;
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        m.CreateRenderData();
        auto obj=s.Entity_CreateObject("Excursion");
        s.objects.GetComponent(obj)->meshID=mesh;
        return obj;
    }
    static void flora(Mesh &m,const std::vector<float> &data,const Circuit &route) {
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
            Frame f{m,{data[i],data[i+1],data[i+2]},cosf(angle),sinf(angle)};
            if(kind==0 || kind==1) {
                for(int j=0;j<9;j++) {
                    float a=j*2.4f, x=cosf(a),z=sinf(a);
                    float h=r*(.81f+.23f*sinf(j*7.41f));
                    float reach=kind?.61f:.42f;
                    auto leaf=[&](float t,float w) {
                        float s=r*(.078f+reach*t*t);
                        return f.pt(x*s-z*w,h*t*(kind?1.36f-.91f*t:1.36f)-.1f,z*s+x*w);
                    };
                    float w=kind?.079f:.024f;
                    f.panel(leaf(0,w*.25f),leaf(0,-w*.25f),leaf(.67f,w),leaf(.67f,-w),{.088f,.163f,.028f});
                    f.panel(leaf(.67f,w),leaf(.67f,-w),leaf(1,.002f),leaf(1,-.002f),kind?P{.137f,.274f,.058f}:P{.352f,.345f,.094f});
                    if(!kind && j%3==1) {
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
                    f.panel(point(j,0),point(j+1,0),point(j,1),point(j+1,1),j%2?wood:P{.105f,.067f,.033f});
                    f.panel(point(j,1),point(j+1,1),point(j+2,1),point(j+3,1),{.35f,.225f,.123f});
                }
            } else {
                for(int j=0;j<3;j++) {
                    float x=j*.18f*r,w=r*(.043f+.023f*j);
                    P top=f.pt(x,.8f*w,0);
                    P shade{.21f+.04f*j,.186f+.04f*j,.156f+.04f*j};
                    for(int k=0;k<4;k++) {
                        auto side=[&](int l){return f.pt(x+w*cosf(l*1.5708f),-.033f,w*sinf(l*1.5708f));};
                        f.panel(side(k),side(k+1),top,f.pt(x+.024f,w*.91f,0),shade);
                    }
                }
            }
        }
    }
    static void viaduct(Mesh &m) {
        // Alignment is set by the two rock abutments west of the main lake.
        float dx=94.088f/288.f,dz=-272.197f/288.f;
        Frame f{m,{-2008.744f,145,-204.586f},dx,dz};
        for(int i=0;i<8;i++) {
            float u=i*36.f;
            f.box(u,-84,0,5.6f,83.6f,6.1f,cement);
            for(int j=0;j<14;j++) {
                auto edge=[&](int k,float side,float above) {
                    float a=3.141593f*k/14;
                    return f.pt(u+18-15.3f*cosf(a),above?-.32f:-18.4f+15.3f*sinf(a),side);
                };
                for(float z:{-2.96f,2.96f})
                    f.panel(edge(j,z,0),edge(j+1,z,0),edge(j,z,1),edge(j+1,z,1),{.38f,.319f,.254f});
                f.panel(edge(j,-2.96f,0),edge(j+1,-2.96f,0),edge(j,2.96f,0),edge(j+1,2.96f,0),iron);
            }
        }
        f.box(288,-32,0,5.6f,31.6f,6.1f,cement);
        f.box(144,-.64f,0,295,.73f,6.84f,cement);
        for(float side:{-1.f,1.f}) {
            f.box(144,.18f,side*.72f,295,.18f,.103f,iron);
            f.box(144,1.15f,side*3.2f,295,.095f,.076f,iron);
            for(int j=0;j<=96;++j) f.box(j*3.f,.08f,side*3.2f,.098f,1.16f,.084f,iron);
        }
        for(int j=0;j<420;++j) f.box(j*.69f,.09f,0,.21f,.105f,2.58f,wood);
        for(int j=0;j<3;j++) {
            float x=115+j*20;
            f.box(x,.36f,0,19.8f,.71f,2.42f,iron);
            f.box(x,1.07f,0,19.6f,2.97f,2.96f,red);
            f.box(x,4.04f,0,19.84f,.26f,3.02f,cream);
            for(float side:{-1.f,1.f}) {
                f.box(x,1.81f,1.488f*side,19.55f,.29f,.047f,cream);
                for(int k=-4;k<=4;k++) f.box(x+2.03f*k,2.23f,1.492f*side,1.67f,1.18f,.058f,iron);
            }
        }
    }
    static P cable(float t,float z) {
        float local=t*6-floorf(t*6);
        return {1550+600*t,31+306*t-18*local*(1-local),z};
    }
    void excursions(Scene &s,Mesh &m,Entity mat) {
        viaduct(m);
        for(int j=0;j<=6;++j) {
            auto p=cable(j/6.f,-300);
            Frame g{m,p,1,0};
            g.box(0,-126,0,1.7f,126,1.7f,iron);
            g.box(0,-.5f,0,1.92f,.5f,9,iron);
            if(j==0 || j==6) {
                g.box(0,-68,0,14,63,12,cement);
                g.box(0,-5,0,13,6,11,red);
                g.box(0,1,0,15,.79f,13,iron);
            }
        }
        for(int j=0;j<96;j++) for(float z:{-303.f,-297.f}) {
            auto p=cable(j/96.f,z),q=cable((j+1)/96.f,z);
            Circuit::quad(m,p,q,{p.x,p.y+.105f,z},{q.x,q.y+.105f,z},iron);
            Circuit::quad(m,p,q,{p.x,p.y,z+.085f},{q.x,q.y,z+.085f},iron);
        }
        Mesh car;
        Frame g{car,{},1,0};
        g.box(0,-1.61f,0,.146f,1.63f,.16f,iron);
        g.box(0,-1.72f,0,3.07f,.26f,2.54f,cream);
        g.box(0,-3.39f,0,2.83f,1.67f,2.37f,iron);
        for(int j=-1;j<=1;j++) g.box(1.38f*j,-3.39f,0,.115f,1.67f,2.42f,red);
        g.box(0,-4.26f,0,2.9f,.88f,2.43f,red);
        cabin=drawable(s,car,mat);
        Mesh boat;
        Frame b{boat,{},1,0};
        for(int j=0;j<16;j++) {
            auto hull=[&](int k,float r,float h) {
                float a=.3926991f*k;
                return b.pt(5.41f*r*cosf(a),h,1.93f*r*sinf(a)*(1-.27f*cosf(a)));
            };
            b.panel(hull(j,.75f,-.52f),hull(j+1,.75f,-.52f),hull(j,1,.97f),hull(j+1,1,.97f),cream);
            b.panel(hull(j,1,.97f),hull(j+1,1,.97f),hull(j,.01f,.99f),hull(j+1,.01f,.99f),wood);
        }
        b.box(-.65f,.95f,0,5.75f,1.36f,2.72f,cream);
        for(int j=-2;j<=2;j++) b.box(j*1.09f-.65f,1.32f,0,.978f,.87f,2.76f,iron);
        b.box(-.65f,2.31f,0,6.17f,.17f,2.99f,red);
        b.box(-1,2.47f,0,.097f,1.63f,.095f,iron);
        launch=drawable(s,boat,mat);
        Mesh wake;
        Frame w{wake,{},1,0};
        for(int j=0;j<220;j++) {
            float u=j*.15f, v=(j%2?1:-1)*(1.35f+.33f*u+.54f*sinf(j*17.f));
            float r=.28f+.24f*sinf(j*13.f);
            w.panel(w.pt(-u,.09f,v),w.pt(-u-.8f,.09f,v+r*.71f),
                    w.pt(-u-1.2f,.09f,v-r*.97f),w.pt(-u-1.52f,.09f,v),cream);
        }
        auto foam=s.Entity_CreateMaterial("Wake");
        auto &a=*s.materials.GetComponent(foam);
        a.SetBaseColor({.71f,.89f,.93f,.43f});
        a.SetDoubleSided(true); a.SetCastShadow(false);
        a.userBlendMode=wi::enums::BLENDMODE_ALPHA;
        auto child=drawable(s,wake,foam);
        s.Component_Attach(child,launch);
    }
    void create(Scene &s,const Circuit &route) {
        auto id=s.Entity_CreateMaterial("Shore and uplands");
        auto &mat=*s.materials.GetComponent(id);
        mat.SetUseVertexColors(true); mat.SetDoubleSided(true); mat.SetRoughness(.93f);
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
        auto paths=read("Serein/Paths.bin",12);
        for(size_t i=0;i<paths.size();i+=12) {
            auto p=[&](int j){return P{paths[i+j],paths[i+j+1],paths[i+j+2]};};
            Circuit::quad(m,p(0),p(3),p(6),p(9),{.34f,.273f,.201f});
        }
        excursions(s,m,id);
        m.subsets.resize(1); m.subsets[0].materialID=id;
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        Sectors{}.split(s,m,225,false);
        Mesh detail;
        flora(detail,read("Serein/Habitat.bin",6),route);
        detail.subsets.resize(1); detail.subsets[0].materialID=id;
        detail.subsets[0].indexCount=uint32_t(detail.indices.size());
        size_t start=s.objects.GetCount();
        Sectors{}.split(s,detail,144,false);
        for(size_t i=start;i<s.objects.GetCount();i++) {
            s.objects[i].draw_distance=190;
            s.objects[i].SetCastShadow(false);
            plants.push_back(s.objects.GetEntity(i));
        }
    }
    void update(Scene &s,float dt) {
        time+=dt;
        auto &tr=*s.transforms.GetComponent(launch);
        float a=time*.021f;
        tr.ClearTransform();
        tr.RotateRollPitchYaw(P{0,atan2f(-171*sinf(a),348*cosf(a)),.008f*sinf(time)});
        tr.Translate(P{348*sinf(a),.043f*sinf(time*1.3f),171*cosf(a)-187});
        auto &g=*s.transforms.GetComponent(cabin);
        g.ClearTransform();
        g.Translate(cable(.5f-.47f*cosf(.018f*time+1.03f),-303));
    }
};
}
