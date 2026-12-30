#pragma once
#include "Circuit.h"
#include "Crags.h"

namespace alpine {
struct Scenery {
    using P=Circuit::P;
    using Mesh=Circuit::Mesh;
    enum Surface { Plain, Boards, Render, Slate, Glass, Cladding, Timber, Concrete };
    // Width of the scanned wall in metres.
    static constexpr float formwork=2.71f;
    // Lamps stay dark by day. Mood.h raises their intensity at night.
    static inline std::vector<Entity> lamps;
    static inline std::vector<Entity> shaded;
    using Batches=std::array<std::vector<uint32_t>,5>;
    struct Frame {
        Mesh &m;
        P base;
        float x,z;
        Batches *parts=nullptr;
        P pt(float u,float y,float v) const {
            return {base.x+x*u-z*v,base.y+y,base.z+z*u+x*v};
        }
        void panel(P a,P b,P c,P d,P color,Surface finish=Plain) const {
            if(finish==Plain || !parts) {
                Circuit::quad(m,a,b,c,d,color);
                return;
            }
            auto length=[](P p,P q) {return sqrtf((p.x-q.x)*(p.x-q.x)+(p.y-q.y)*(p.y-q.y)+(p.z-q.z)*(p.z-q.z));};
            if(finish==Timber) {
                // One piece of sawn wood: the grain follows the long side and no joint crosses it.
                // The scan is 2 m wide with nine boards.
                bool turn=length(a,b)>length(a,c);
                if(turn) std::swap(b,c);
                float seed=fabsf(sinf(a.x*12.99f+a.y*78.23f+a.z*37.72f)*4375.85f), luck=seed-floorf(seed);
                float wide=.098f*std::min(1.f,length(a,b)/.2f), from=.066f+.1113f*floorf(luck*8.99f)+(.098f-wide)*fmodf(luck*37,1.f), start=fmodf(luck*91,1.f);
                float shade=.80f+.20f*fmodf(luck*53,1.f);
                Circuit::quad(m,a,b,c,d,{shade,.88f*shade,.72f*shade},1,start,start+length(a,c)/2);
                for(size_t n=m.vertex_uvset_0.size(),k=0;k<4;k++) m.vertex_uvset_0[n-4+k].x=from+(k%2?wide:0);
                auto &indices=parts->at(0);
                indices.insert(indices.end(),m.indices.end()-6,m.indices.end());
                m.indices.resize(m.indices.size()-6);
                return;
            }
            bool boards=finish==Boards || finish==Cladding;
            float tile=finish==Boards?2.f:finish==Cladding?1.35f:finish==Slate?3.f:finish==Concrete?formwork:1.f;
            float u=length(a,b)/tile,v=length(a,c)/tile;
            if(boards) color={1,.88f,.72f};
            if(finish==Concrete) color={1,1,1};
            // One stable random number per pane decides which rooms are lit. Lamp heads pass white.
            if(finish==Glass && color.y<.9f) {
                float seed=sinf(a.x*12.99f+a.y*78.23f+a.z*37.72f)*4375.85f;
                color.x=seed-floorf(seed);
            }
            if(finish==Slate) color=color.x>.16f?P{1,.46f,.29f}:P{.72f,.78f,.89f};
            if(finish==Slate) {
                // Run the rows along the ridge, with the lap facing downhill.
                Circuit::quad(m,a,c,b,d,color,v,0,u);
            } else {
                Circuit::quad(m,a,b,c,d,color,u,v,0);
                if(length(c,d)<length(a,b)*.25f) {
                    auto n=m.vertex_uvset_0.size();
                    m.vertex_uvset_0[n-2].x=u*.498f;
                    m.vertex_uvset_0[n-1].x=u*.502f;
                }
            }
            auto &indices=parts->at(boards?0:finish==Concrete?4:finish-1);
            indices.insert(indices.end(),m.indices.end()-6,m.indices.end());
            m.indices.resize(m.indices.size()-6);
        }
        void box(float u,float y,float v,float w,float h,float depth,P color,Surface finish=Plain) const {
            float a=u-w/2,b=u+w/2,c=v-depth/2,d=v+depth/2,t=y+h;
            panel(pt(a,y,c),pt(b,y,c),pt(a,t,c),pt(b,t,c),color,finish);
            panel(pt(b,y,d),pt(a,y,d),pt(b,t,d),pt(a,t,d),color,finish);
            panel(pt(a,y,d),pt(a,y,c),pt(a,t,d),pt(a,t,c),color,finish);
            panel(pt(b,y,c),pt(b,y,d),pt(b,t,c),pt(b,t,d),color,finish);
            panel(pt(a,t,c),pt(b,t,c),pt(a,t,d),pt(b,t,d),color,finish);
            panel(pt(a,y,d),pt(b,y,d),pt(a,y,c),pt(b,y,c),color,finish);
        }
    };
    static void chalet(const Frame &f,int id) {
        P wood{.19f,.073f,.028f},trim{.069f,.031f,.016f},plaster{.72f,.64f,.49f};
        P shutter=id%3==0?P{.12f,.24f,.14f}:id%3==1?P{.36f,.075f,.038f}:P{.21f,.106f,.052f};
        P roof=id%3==0?P{.24f,.066f,.038f}:P{.08f,.094f,.11f};
        float w=4.8f+.43f*(id%4), eaves=5.65f+.24f*(id%3);
        f.box(0,-.8f,0,w*2,3.65f,7.6f,plaster,Render);
        f.box(0,2.85f,0,w*2,eaves-2.85f,7.6f,wood,Boards);
        for(float side:{-1.f,1.f}) {
            float v=side*3.8f;
            f.panel(f.pt(-w,eaves,v),f.pt(w,eaves,v),f.pt(-.02f,eaves+2.35f,v),f.pt(.02f,eaves+2.35f,v),wood,Boards);
            float edge=side*(w+.94f);
            f.panel(f.pt(0,eaves+2.45f,-4.82f),f.pt(edge,eaves-.28f,-4.82f),
                    f.pt(0,eaves+2.45f,4.82f),f.pt(edge,eaves-.28f,4.82f),roof,Slate);
            f.box(edge,eaves-.48f,0,.17f,.21f,9.66f,trim);
            for(float end:{-4.8f,4.8f})
                f.panel(f.pt(0,eaves+2.45f,end),f.pt(edge,eaves-.28f,end),
                        f.pt(0,eaves+2.23f,end),f.pt(edge,eaves-.5f,end),trim);
            for(int j=-1;j<=1;j++) for(int floor=0;floor<2;floor++) {
                float u=j*w*.61f,y=.84f+floor*2.75f;
                if(!j && !floor) {f.box(0,0,v,1.21f,2.25f,.2f,wood);continue;}
                f.box(u,y,v,1.35f,1.48f,.15f,plaster);
                f.box(u,y+.1f,v+side*.09f,1.16f,1.25f,.06f,{.05f,.105f,.13f},Glass);
                f.box(u,y+.1f,v+side*.13f,.06f,1.25f,.04f,plaster);
                f.box(u,y+.91f,v+side*.13f,1.17f,.052f,.04f,plaster);
                f.box(u,y-.08f,v+side*.14f,1.5f,.095f,.36f,trim);
                for(int k:{-1,1}) f.box(u+.91f*k,y,v,.42f,1.46f,.16f,shutter);
            }
            // Recessed side lights, projecting sills and timber framing.
            for(float z:{-2.15f,0.f,2.15f}) for(float y:{.93f,3.64f}) {
                f.box(side*w,y,z,.17f,1.42f,1.23f,trim);
                f.box(side*(w+.1f),y+.09f,z,.06f,1.22f,1.04f,{.075f,.15f,.18f},Glass);
                f.box(side*(w+.15f),y+.09f,z,.06f,1.22f,.055f,plaster);
                f.box(side*(w+.09f),y-.06f,z,.36f,.12f,1.42f,wood);
            }
            for(float z:{-3.72f,3.72f}) f.box(side*w,0,z,.24f,eaves,.24f,trim);
            f.box(0,eaves+.27f,v,1.04f,.92f,.14f,trim);
            f.box(0,eaves+.36f,v+side*.08f,.86f,.75f,.06f,{.08f,.16f,.2f},Glass);
            for(int j=-1;j<=1;j++) {
                float u=j*w*.59f;
                f.box(u,3.54f,side*5.05f,1.56f,.22f,.29f,wood);
                for(int k=-4;k<=4;k++) {
                    float y=3.7f+.061f*cosf(8.f*k+id+j);
                    f.box(u+k*.166f,y,side*5.1f,.19f,.17f,.28f,{.09f,.22f,.042f});
                    f.box(u+k*.166f,y+.095f,side*5.24f,.106f,.11f,.11f,
                          (k+id)%3?P{.79f,.044f,.041f}:P{1,.69f,.46f});
                }
            }
            f.box(0,2.78f,side*4.37f,w*1.86f,.18f,1.25f,trim);
            f.box(0,3.8f,side*4.94f,w*1.86f,.1f,.13f,wood);
            for(int i=-13;i<=13;i++) f.box(w*i*.07f,2.95f,side*4.94f,.14f,.86f,.085f,wood);
        }
        for(float side:{-1.f,1.f}) {
            f.box(side*(w+.95f),eaves-.39f,0,.194f,.15f,9.78f,{.148f,.155f,.14f});
            f.box(side*(w+.13f),-.2f,3.41f,.105f,eaves-.15f,.105f,{.15f,.17f,.16f});
            f.box(side*(w+.53f),eaves-.46f,3.41f,.9f,.12f,.105f,trim);
            f.box(0,-.68f,side*4.2f,1.95f,.81f,.85f,{.28f,.26f,.22f});
            f.box(0,-.68f,side*4.95f,2.08f,.62f,.66f,{.36f,.32f,.27f});
        }
        f.box(-2.4f,eaves,1.3f,.69f,2.64f,.7f,plaster);
        f.box(-2.4f,eaves+2.63f,1.3f,.84f,.15f,.85f,trim);
    }
    // Three-storey lakeside inn with a continuous balcony and striped awning.
    static void inn(const Frame &f,int id) {
        P cream{.87f,.76f,.57f}, beam{.13f,.061f,.023f}, glass{.075f,.143f,.18f};
        P fabric=id%2?P{.42f,.041f,.021f}:P{.03f,.22f,.15f};
        f.box(0,-1.3f,0,11,10.2f,7.8f,cream,Render);
        for(float side:{-1.f,1.f}) {
            float z=3.9f*side;
            f.panel(f.pt(-5.5f,8.9f,z),f.pt(5.5f,8.9f,z),f.pt(-.01f,11.3f,z),f.pt(.01f,11.3f,z),beam,Boards);
            f.panel(f.pt(0,11.4f,-4.95f),f.pt(side*6.3f,8.64f,-4.95f),
                    f.pt(0,11.4f,4.95f),f.pt(side*6.3f,8.64f,4.95f),{.25f,.1f,.05f},Slate);
            f.box(side*6.3f,8.42f,0,.17f,.24f,9.92f,beam);
            for(int floor=0;floor<3;floor++) {
                float y=3.f*floor;
                for(int i=-2;i<=2;i++) {
                    float x=i*2.14f;
                    f.box(x,y+.15f,z,1.62f,2.24f,.19f,beam);
                    f.box(x,y+.26f,z+.11f*side,1.43f,2,.06f,glass,Glass);
                    f.box(x,y+.26f,z+.16f*side,.07f,2,.045f,cream);
                }
                for(float v:{-2.5f,0.f,2.5f}) {
                    f.box(5.5f*side,y+.65f,v,.17f,1.7f,1.54f,beam);
                    f.box(5.59f*side,y+.76f,v,.08f,1.48f,1.32f,glass,Glass);
                }
                if(!floor) continue;
                f.box(0,y-.16f,side*4.48f,11,.18f,1.29f,beam);
                f.box(0,y+.96f,side*5.08f,11,.1f,.12f,beam);
                for(int i=-18;i<=18;i++) f.box(.30f*i,y,side*5.08f,.11f,1,.088f,beam);
            }
            for(int i=0;i<22;i++) {
                float x=-5.5f+.5f*i;
                f.panel(f.pt(x,2.82f,z),f.pt(x+.5f,2.82f,z),f.pt(x,2.25f,6*side),
                        f.pt(x+.5f,2.25f,6*side),i%2?cream:fabric);
            }
        }
        f.box(2.6f,9,1.85f,.72f,2.6f,.8f,cream,Render);
    }
    static void create(wi::scene::Scene &scene,const Circuit &route) {
        auto mat=scene.Entity_CreateMaterial("Lakeside");
        auto &finish=*scene.materials.GetComponent(mat);
        finish.SetUseVertexColors(true);
        finish.SetDoubleSided(true);
        finish.SetRoughness(.82f);
        shaded.push_back(mat);
        Mesh m;
        auto read=[](const char *path,size_t stride) {
            std::ifstream in(path,std::ios::binary|std::ios::ate);
            in.exceptions(std::ios::badbit|std::ios::failbit);
            auto bytes=std::streamoff(in.tellg());
            if(bytes<=0 || bytes>1000000 || bytes%(stride*sizeof(float))) throw std::runtime_error(path);
            std::vector<float> data(bytes/sizeof(float));
            in.seekg(0);
            in.read(reinterpret_cast<char*>(data.data()),bytes);
            return data;
        };
        Batches batches;
        auto houses=read("Serein/Houses.bin",5);
        for(size_t i=0;i<houses.size();i+=5)
            chalet({m,{houses[i],houses[i+2],houses[i+1]},houses[i+3],houses[i+4],&batches},int(i/5));
        auto lamp=[&](P p,float range) {
            auto id=scene.Entity_CreateLight("Evening lamp",p,{1,.66f,.36f},0,range,wi::scene::LightComponent::POINT);
            scene.lights.GetComponent(id)->SetCastShadow(false);
            lamps.push_back(id);
        };
        for(size_t i=0;i<houses.size();i+=5) {
            Frame f{m,{houses[i],houses[i+2],houses[i+1]},houses[i+3],houses[i+4],&batches};
            lamp(f.pt(0,2.5f,5.2f),17);
            for(int j=0;j<6;j++) {
                f.box(-6.3f+j*1.47f,-.63f,-7.32f,.108f,1.59f,.11f,{.21f,.092f,.031f});
                f.box(-5.5f+j*.69f,-.32f,6.1f,.76f,.88f+.26f*sinf(j*1.28f),.86f,{.063f,.167f,.036f});
            }
            for(float y:{.35f,.73f}) f.box(-2.6f,y,-7.32f,7.55f,.11f,.081f,{.21f,.092f,.031f});
        }
        P timber{.24f,.118f,.058f},cream{.78f,.75f,.62f},slate{.073f,.09f,.107f};
        auto village=read("Serein/Village.bin",5);
        for(size_t i=0;i<village.size();i+=5) {
            Frame f{m,{village[i],village[i+2],village[i+1]},village[i+3],village[i+4],&batches};
            int id=int(i/5);
            if(id%2==0) lamp(f.pt(0,2.7f,5.4f),17);
            if(id%11==2) inn(f,id);
            else if(id%3==1) chalet(f,id);
            else {
                bool chapel=id==0 || id==45;
                float e=chapel?5.8f:3.45f+.31f*(id%4);
                P roof=id%5?slate:P{.32f,.105f,.054f};
                f.box(0,-1.15f,0,9,e+1.15f,6.8f,chapel?cream:timber,chapel?Render:Boards);
                for(float side:{-1.f,1.f}) {
                    float v=3.4f*side;
                    f.panel(f.pt(-4.5f,e,v),f.pt(4.5f,e,v),f.pt(-.01f,e+2.05f,v),f.pt(.01f,e+2.05f,v),chapel?cream:timber,chapel?Render:Boards);
                    f.panel(f.pt(0,e+2.13f,-4.15f),f.pt(side*5.2f,e-.29f,-4.15f),
                            f.pt(0,e+2.13f,4.15f),f.pt(side*5.2f,e-.29f,4.15f),roof,Slate);
                    f.box(side*5.2f,e-.54f,0,.17f,.26f,8.3f,roof);
                    f.box(0,0,v,2.35f,2.82f,.13f,{.081f,.039f,.021f});
                    for(float u:{-3.f,3.f}) {
                        f.box(u,1.15f,v,1.04f,1.26f,.16f,cream);
                        f.box(u,1.24f,v*1.026f,.86f,1.05f,.08f,slate,Glass);
                    }
                    if(!chapel) for(int j=-3;j<=3;++j)
                        f.box(4.5f*side,0,float(j),.12f,e,.084f,{.11f,.054f,.019f});
                }
                if(chapel) {
                    f.box(3.9f,-1,0,3.45f,13,3.45f,cream,Render);
                    f.box(3.9f,11.8f,0,3.8f,.32f,3.8f,slate);
                    for(int j=0;j<4;++j) {
                        auto tip=[&](int k,float r,float y) {
                            float a=.785398f+1.570796f*k;
                            return f.pt(3.9f+cosf(a)*r,y,sinf(a)*r);
                        };
                        f.panel(tip(j,2.88f,12),tip(j+1,2.88f,12),tip(j,.06f,19),tip(j+1,.06f,19),slate);
                    }
                    for(float side:{-1.f,1.f}) {
                        f.box(3.9f,9.1f,1.73f*side,1.3f,2,.07f,slate);
                        f.box(3.9f+1.73f*side,9.1f,0,.07f,2,1.3f,slate);
                    }
                }
            }
            // Open-sided wood stores with a pitched lean-to and stacked timber.
            if(id%3==0 && id%11!=2 && id!=0 && id!=45) {
                for(float u:{4.7f,7.35f}) for(float z:{-2.5f,2.5f})
                    f.box(u,-1,z,.19f,u<6?4.15f:3.39f,.19f,timber);
                f.panel(f.pt(4.49f,3.25f,-2.93f),f.pt(7.8f,2.32f,-2.93f),
                        f.pt(4.49f,3.25f,2.93f),f.pt(7.8f,2.32f,2.93f),slate,Slate);
                for(int k=0;k<7;k++)
                    f.box(5.5f,.14f*k,-.35f,1.45f,.125f,3.6f+.28f*sinf(k*5.f),timber,Boards);
            }
            if(id%4==2) continue;
            // Low timber fences, leaving the entrance open.
            for(float side:{-1.f,1.f}) {
                for(int j=0;j<=3;j++) f.box(side*(1.8f+j*1.65f),-1,6.3f,.13f,2.02f,.13f,timber);
                for(float y:{.45f,.85f}) f.box(side*4.275f,y,6.3f,5,.12f,.08f,timber);
            }
        }
        auto docks=read("Serein/Piers.bin",5);
        for(size_t i=0;i<docks.size();i+=5) {
            Frame f{m,{docks[i],0,docks[i+1]},docks[i+3],docks[i+4]};
            f.box(9,.64f,0,21,.21f,2.45f,timber);
            f.box(21,.64f,0,3,.21f,12,timber);
            for(int j=0;j<7;j++) for(float side:{-1.f,1.f})
                f.box(3.f*j,-5,side*1.08f,.2f,6.27f,.2f,slate);
            for(float side:{-1.f,1.f}) {
                for(float lateral:{-5.6f,5.6f}) f.box(21+side*1.22f,-5,lateral,.23f,6.31f,.23f,timber);
            }
        }
        Crags::create(scene,route);
        P white{.86f,.86f,.79f},black{.018f,.024f,.028f},red{.84f,.033f,.012f};
        float nextPost=16,nextSign=40,nextLamp=15;
        for(size_t i=0;i<route.line.size();i++) {
            auto n=route.right[i];
            // Frame::pt rotates +u into +v. Aim +u upstream so +v is road right.
            auto frame=[&](float offset){return Frame{m,route.at(i,offset,0),n.z,-n.x,&batches};};
            if(route.arc[i]>=nextPost) {
                nextPost+=40;
                for(float side:{-1.f,1.f}) {
                    if(side>0 && (fabsf(route.arc[i]-900)<23 || fabsf(route.arc[i]-8970)<23)) continue;
                    auto f=frame(7.35f*side);
                    if(i<92 || i>=route.line.size()-92 || (route.arc[i]>3835 && route.arc[i]<4075)) continue;
                    f.box(0,-.65f,0,.105f,1.56f,.15f,white);
                    f.box(0,.64f,0,.12f,.22f,.16f,black);
                    f.box(0,.71f,0,.131f,.06f,.114f,side>0?white:red);
                }
            }
            if(i>=24 && i+24<route.line.size() && route.arc[i]>nextSign) {
                auto a=route.right[i-24],b=route.right[i+24];
                float turn=a.z*b.x-a.x*b.z;
                if(fabsf(turn)>.27f) {
                    nextSign=route.arc[i]+31;
                    float sign=turn>0?1.f:-1.f;
                    auto f=frame(-8.5f*sign);
                    f.box(0,-.8f,0,.084f,2.2f,.084f,black);
                    f.box(0,1.35f,0,.075f,.82f,1.16f,white);
                    for(float dir:{-1.f,1.f}) for(float y:{-.36f,.36f}) {
                        float u=dir*.046f;
                        f.panel(f.pt(u,1.76f,-.09f*sign),f.pt(u,1.76f,.34f*sign),
                                f.pt(u,1.76f+y,-.48f*sign),f.pt(u,1.76f+y,-.05f*sign),red);
                    }
                }
            }
            if(route.arc[i]>=nextLamp) {
                nextLamp+=30;
                if(i>=90 && i<route.line.size()-90) continue;
                auto f=frame(6.55f);
                f.box(0,0,0,.15f,6.25f,.15f,black);
                f.box(0,6.1f,-.8f,.14f,.15f,1.75f,black);
                f.box(0,6.f,-1.56f,.39f,.16f,.9f,{1,1,1},Glass);
                lamp(f.pt(0,5.6f,-1.56f),24);
            }
        }
        furnish(scene,m,mat,batches);
        Sectors{}.split(scene,m,280,false);
    }
    // Plain faces keep the given material. Every other finish gets its own scanned surface.
    static void furnish(wi::scene::Scene &scene,Mesh &m,Entity mat,const Batches &batches,float stain=1) {
        m.SetQuantizedPositionsDisabled(true);
        m.SetDoubleSided(true);
        m.subsets.resize(1);
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        m.subsets[0].materialID=mat;
        using Mat=wi::scene::MaterialComponent;
        const char *names[]={"weathered_planks","white_plaster_02","roof_slates_03","Window","concrete_wall_008"};
        for(int i=0;i<5;i++) {
            if(batches[i].empty()) continue;
            auto &subset=m.subsets.emplace_back();
            subset.indexOffset=uint32_t(m.indices.size());
            subset.indexCount=uint32_t(batches[i].size());
            m.indices.insert(m.indices.end(),batches[i].begin(),batches[i].end());
            subset.materialID=scene.Entity_CreateMaterial(names[i]);
            auto &surface=*scene.materials.GetComponent(subset.materialID);
            surface.SetUseVertexColors(true);
            surface.SetDoubleSided(true);
            shaded.push_back(subset.materialID);
            if(i==3) {surface.SetRoughness(.24f);surface.userdata.x=0x474c4153u;continue;}
            std::string prefix=std::string(names[i])+"_";
            Circuit::map(surface,Mat::BASECOLORMAP,prefix+"Diffuse.jpg");
            Circuit::map(surface,Mat::NORMALMAP,prefix+"nor_gl.jpg");
            Circuit::map(surface,Mat::SURFACEMAP,prefix+"arm.jpg");
            surface.SetNormalMapStrength(.74f);
            surface.SetRoughness(.94f);
            surface.SetOcclusionEnabled_Primary(true);
            if(i==0) surface.SetBaseColor({stain,stain*.92f,stain*.80f,1});
            if(i==4) {
                // The scan is olive. This brings it to the grey of old cement. SurfacePolicy.hlsli adds rain streaks.
                surface.SetBaseColor({1.18f,1.30f,1.80f,1});
                surface.SetNormalMapStrength(1.25f);
                surface.userdata.x=0x434f4e43u; // CONC
            }
        }
    }
};
}
