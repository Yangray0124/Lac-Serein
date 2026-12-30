#pragma once
#include "Scenery.h"
namespace alpine {
struct Districts : Scenery {
    static constexpr P cement{.41f,.394f,.35f}, iron{.066f,.084f,.091f},
        cream{.83f,.78f,.68f}, wood{.26f,.127f,.053f}, red{.64f,.034f,.013f};

    static void bench(const Frame &f,float u,float v,float level=0) {
        for(float x:{u-.69f,u+.69f}) {
            f.box(x,level-.1f,v,.105f,.55f,.4f,iron);
            f.box(x,level+.4f,v+.21f,.075f,.57f,.06f,iron);
        }
        for(int i=0;i<4;++i) f.box(u,level+.44f,v-.19f+.12f*i,1.91f,.054f,.106f,wood,Timber);
        for(int i=0;i<2;++i) f.box(u,level+.65f+i*.145f,v+.24f,1.91f,.12f,.06f,wood,Timber);
    }
    static void terrace(const Frame &f,bool cafe) {
        f.box(0,-1.45f,0,16,1.55f,7,cement,Concrete);
        f.box(0,.1f,0,15.9f,.052f,7,wood,Cladding);
        for(float y:{.61f,1.18f}) f.box(0,y,3.38f,16,.065f,.085f,iron);
        for(int j=-6;j<=6;j++) f.box(j*1.31f,.11f,3.38f,.08f,1.09f,.08f,iron);
        bench(f,5.5f,2.32f,.15f);
        if(!cafe) {
            bench(f,-5.5f,2.32f,.15f);
            for(float x:{-1.6f,1.6f}) f.box(x,.15f,.4f,.14f,2.08f,.15f,wood,Timber);
            f.box(0,.83f,.4f,3.45f,1.24f,.15f,cream);
            f.box(0,2.1f,.4f,3.86f,.15f,.7f,iron);
            for(int i=0;i<19;i++) {
                float h=.2f+.57f*fabsf(sinf(i*.49f));
                f.box((i-9)*.165f,1,.31f,.165f,h,.04f,{.043f,.193f,.21f});
            }
            return;
        }
        f.box(-4,.15f,-.3f,5,2.94f,4.9f,wood,Cladding);
        for(float x:{-6.5f,-1.5f}) for(float z:{-2.75f,2.15f}) f.box(x,.15f,z,.13f,2.94f,.13f,wood,Timber);
        f.box(-4,3.09f,-.3f,5.62f,.26f,5.44f,iron);
        f.box(-4,1.17f,2.18f,3.8f,1.32f,.07f,iron);
        f.box(-4,1.17f,-2.78f,3.98f,1.32f,.07f,iron);
        for(int k=-2;k<=2;k++) f.box(-4+.84f*k,1.17f,-2.83f,.096f,1.35f,.13f,cream);
        f.box(-4,2.51f,-2.99f,4.44f,.11f,.65f,red);
        f.box(-4,1.09f,2.36f,4.41f,.12f,.54f,cream);
        for(float x:{1.f,5.f}) {
            f.box(x,.15f,-.7f,.088f,2.56f,.088f,iron);
            f.box(x,.85f,-.7f,1.16f,.086f,1.18f,cream);
            for(int i=0;i<10;i++) {
                auto rim=[&](int j,float r,float y) {return f.pt(x+r*cosf(.628319f*j),y,-.7f+r*sinf(.628319f*j));};
                f.panel(rim(i,1.67f,2.27f),rim(i+1,1.67f,2.27f),rim(i,.07f,2.78f),rim(i+1,.07f,2.78f),i%2?cream:red);
            }
            for(float side:{-1.f,1.f}) {
                f.box(x,.15f,-.7f+side,.78f,.39f,.32f,wood,Timber);
                f.box(x,.54f,-.7f+side,.9f,.06f,.43f,cream);
            }
        }
    }
    static void forecourt(const Frame &f,bool visitor) {
        // Road-facing frontage, accessible through the two gaps in the parking bays.
        f.box(0,-2.65f,0,42,2.68f,19,{.17f,.162f,.148f});
        f.box(0,.03f,1.27f,41,.14f,1.54f,cement);
        for(float x:{-18.f,-15.f,-12.f,-9.f,-6.f,6.f,9.f,12.f,15.f,18.f})
            f.box(x,.032f,-2.12f,.087f,.01f,5.21f,cream);
        f.box(-4,.03f,5.21f,19,3.77f,6.76f,visitor?wood:cream,visitor?Cladding:Plain);
        f.box(11,.03f,5.5f,9,3.35f,6.18f,wood,Cladding);
        for(float x:{6.5f,15.5f}) for(float z:{2.41f,8.59f}) f.box(x,.03f,z,.15f,3.35f,.15f,wood,Timber);
        for(float x:{9.f,13.f}) {
            f.box(x,.09f,2.37f,3.39f,2.91f,.16f,iron);
            for(int j=0;j<9;j++) f.box(x,.19f+j*.302f,2.27f,3.18f,.275f,.08f,{.32f,.35f,.36f});
        }
        f.box(11,3.36f,5.5f,10.41f,.36f,7.22f,iron);
        for(int i=0;i<7;i++) {
            float u=-11.86f+i*2.62f;
            f.box(u,.23f,1.8f,2.37f,2.45f,.11f,{.041f,.123f,.155f});
            f.box(u,.23f,1.68f,.082f,2.47f,.14f,wood,Timber);
            f.box(u,2.13f,1.66f,2.38f,.085f,.12f,cream);
            f.box(u,2.76f,1.19f,2.62f,.15f,1.61f,visitor?iron:(i%2?red:cream));
        }
        for(float side:{-1.f,1.f}) {
            float v=5.21f+side*4.47f;
            f.panel(f.pt(-14.4f,5.64f,5.21f),f.pt(-14.4f,3.47f,v),
                    f.pt(6.4f,5.64f,5.21f),f.pt(6.4f,3.47f,v),iron,Slate);
            float u=-4+9.5f*side;
            f.panel(f.pt(u,3.77f,1.83f),f.pt(u,3.77f,8.59f),f.pt(u,5.6f,5.17f),f.pt(u,5.6f,5.25f),wood,Cladding);
        }
        f.box(-4,3.08f,1.59f,6.32f,.86f,.2f,visitor?P{.038f,.22f,.31f}:red);
        // White Swiss cross and an information or bakery sign.
        f.box(-4,3.22f,1.45f,.16f,.55f,.1f,cream);
        f.box(-4,3.405f,1.445f,.55f,.16f,.11f,cream);
        f.box(-19,.04f,-.12f,.11f,2.91f,.11f,iron);
        f.box(-19,2.18f,-.12f,.88f,.88f,.14f,{.018f,.116f,.54f});
        f.box(-19.13f,2.31f,-.21f,.095f,.58f,.05f,cream);
        f.box(-18.97f,2.51f,-.21f,.33f,.093f,.05f,cream);
        f.box(-18.97f,2.81f,-.21f,.33f,.093f,.05f,cream);
        f.box(-18.84f,2.52f,-.21f,.092f,.32f,.05f,cream);
        bench(f,3,.25f,.13f);
    }
    static void create(wi::scene::Scene &s,const Circuit &route) {
        Mesh m;
        Batches batches;
        auto mat=s.Entity_CreateMaterial("Road engineering");
        auto &finish=*s.materials.GetComponent(mat);
        finish.SetUseVertexColors(true);
        finish.SetDoubleSided(true);
        finish.SetRoughness(.83f);
        finish.userdata.x=0x5241494cu;
        auto at=[&](size_t i,float offset) {
            auto n=route.right[i];
            return Frame{m,route.at(i,offset,0),n.z,-n.x,&batches};
        };
        for(float d:{900.f,8970.f}) {
            auto f=at(std::lower_bound(route.arc.begin(),route.arc.end(),d)-route.arc.begin(),16.27f);
            forecourt(f,d==900);
        }
        float drain=40, rib=3840, lamp=3850, net=3660, rail=5310, joint=0, hole=0;
        for(size_t i=0;i<route.line.size();++i) {
            float d=route.arc[i];
            if(d>drain) {
                drain+=57;
                if(d>170 && d<9390) {
                    auto f=at(i,6.69f);
                    f.box(0,-.054f,0,.87f,.05f,.29f,iron);
                    for(int k=-4;k<=4;k++) f.box(.093f*k,-.004f,0,.03f,.014f,.28f,cement);
                }
            }
            auto strip=[&](float x,float y,float u,float v,P shade) {
                Circuit::quad(m,route.at(i,x,y),route.at(i,u,v),route.at(i+1,x,y),route.at(i+1,u,v),shade);
            };
            // Cast concrete at the size of the scan. Sheltered faces get fewer rain streaks, marked by a darker vertex colour.
            // low is the height of the first edge above the road, measured up the face.
            auto cast=[&](float x,float y,float u,float v,float low,bool sheltered=false) {
                const float high=low+hypotf(u-x,v-y), begin=d/formwork-floorf(d/formwork), end=begin+(route.arc[i+1]-d)/formwork;
                Circuit::quad(m,route.at(i,x,y),route.at(i+1,x,y),route.at(i,u,v),route.at(i+1,u,v),sheltered?P{.96f,.96f,.96f}:P{1,1,1});
                const size_t n=m.vertex_uvset_0.size();
                for(int k=0;k<4;k++) m.vertex_uvset_0[n-4+k]={k%2?end:begin,(k<2?low:high)/formwork};
                batches[4].insert(batches[4].end(),m.indices.end()-6,m.indices.end());
                m.indices.resize(m.indices.size()-6);
            };
            if((d>3660 && d<3840)||(d>4070 && d<4200)||(d>1540 && d<1710)) {
                cast(8.2f,-1,9.31f,3.42f,-1);
                // Coping, then gravel behind it.
                cast(9.31f,3.42f,9.2f,3.42f,3.5f);
                cast(9.2f,3.42f,9.2f,3.6f,3.5f);
                cast(9.2f,3.6f,9.75f,3.6f,3.6f);
                strip(9.75f,3.6f,9.75f,3.4f,{.27f,.26f,.23f});
                strip(9.75f,3.42f,10.4f,3.42f,{.20f,.19f,.165f});
                // Expansion joints every 8 m and two rows of drain holes.
                auto up=[&](float y) {return 8.2f+(y+1)*1.11f/4.42f-.012f;};
                if(d>=joint) {
                    joint=d+8.13f;
                    auto side=[&](float y,float along) {
                        auto p=route.at(i,up(y),y);
                        return P{p.x-route.right[i].z*along,p.y,p.z+route.right[i].x*along};
                    };
                    Circuit::quad(m,side(-1,-.013f),side(-1,.013f),side(3.42f,-.013f),side(3.42f,.013f),{.035f,.034f,.031f});
                }
                if(d>=hole) {
                    hole=d+2.71f;
                    auto f=at(i,0);
                    for(float y:{.42f,1.93f}) f.box(0,y,up(y)+.03f,.085f,.085f,.09f,{.028f,.027f,.025f});
                }
                for(int k=0;k<9;k++) strip(9.53f,3.45f+k*.27f,9.53f,3.48f+k*.27f,iron);
                if(d>net || (d<1710 && i%3==0)) {
                    if(d>net) net=d+4;
                    auto f=at(i,9.53f);
                    f.box(0,-1,0,.14f,6.91f,.15f,iron);
                }
            }
            // A mountainside avalanche gallery, closed through the middle.
            if(d>=3840 && d<4070) {
                if(route.arc[i-1]<3840 || route.arc[i+1]>=4070) {
                    auto f=at(i,0);
                    f.box(0,6.22f,0,.98f,1.66f,16.91f,cement,Concrete);
                    for(float side:{-1.f,1.f}) {
                        f.box(0,-.92f,side*7.8f,1.02f,7.3f,1.23f,cement,Concrete);
                        for(int j=0;j<7;++j) f.box(0,.35f+.31f*j,side*7.8f,1.065f,.145f,1.26f,j%2?cream:red);
                    }
                }
                bool enclosed=d>3895 && d<4015;
                cast(7.49f,-1,7.49f,6.85f,-1,true);
                strip(7.49f,6.85f,-7.96f,6.85f,{.22f,.23f,.22f});
                cast(-7.96f,6.85f,-7.96f,7.78f,6.85f);
                strip(-7.96f,7.78f,8.4f,7.78f,cement);
                strip(8.4f,7.78f,8.4f,-1,iron);
                if(enclosed) cast(-7.46f,-1,-7.46f,6.85f,-1,true);
                for(float side:{-1.f,1.f}) {
                    if(side<0 && !enclosed) continue;
                    strip(side*7.43f,.73f,side*7.43f,.89f,{.59f,.174f,.021f});
                    strip(side*7.4f,5.33f,side*5.86f,6.84f,{.31f,.317f,.31f});
                    strip(side*7.41f,1.15f,side*7.41f,1.19f,cream);
                }
                if(d>=rib) {
                    rib=d+6;
                    auto f=at(i,0);
                    for(float side:{-1.f,1.f}) {
                        f.box(0,-1,side*7.53f,.65f,7.84f,.8f,cement,Concrete);
                        f.box(0,.52f,side*7.09f,.69f,.85f,.1f,iron);
                        f.box(0,.86f,side*7.02f,.73f,.13f,.1f,cream);
                    }
                    f.box(0,6.26f,0,.67f,.61f,15.36f,cement,Concrete);
                }
                if(d>lamp) {
                    lamp=d+13;
                    auto f=at(i,0);
                    for(float side:{-1.f,1.f}) {
                        f.box(0,6.14f,side*3.81f,2.72f,.15f,.46f,iron);
                        f.box(0,6.08f,side*3.81f,2.46f,.07f,.35f,{1,.898f,.66f});
                    }
                    if(enclosed) s.Entity_CreateLight("Gallery",f.pt(0,5.7f,0),{1,.79f,.54f},32,12,wi::scene::LightComponent::POINT);
                }
            }
            if(d>5310 && d<5810) {
                Frame along{m,{},1,0,&batches};
                for(float y:{.61f,1.04f}) along.panel(route.at(i,9.67f,y),route.at(i+1,9.67f,y),route.at(i,9.67f,y+.105f),route.at(i+1,9.67f,y+.105f),wood,Timber);
                if(d>=rail) {
                    auto f=at(i,9.67f);
                    f.box(0,-1.5f,0,.13f,2.76f,.14f,wood,Timber);
                    rail=d+3.8f;
                }
            }
        }
        for(float d:{535.f,2170.f,4495.f,6920.f,8370.f}) {
            size_t i=std::lower_bound(route.arc.begin(),route.arc.end(),d)-route.arc.begin();
            auto f=at(i,9.6f);
            f.box(0,-.45f,0,5.3f,.54f,3.68f,cement,Concrete);
            f.box(0,2.64f,0,5.45f,.19f,3.75f,iron);
            for(float x:{-2.28f,0.f,2.28f}) f.box(x,.09f,1.34f,.12f,2.61f,.14f,wood,Timber);
            for(int j=0;j<28;j++) f.box((j-13.5f)*.162f,.32f,1.4f,.138f,2.04f,.032f,wood,Timber);
            bench(f,0,.61f,.09f);
            f.box(3,-.5f,-1,.09f,3.45f,.09f,iron);
            f.box(3,2.25f,-1,.11f,.71f,.67f,{.015f,.139f,.41f});
            f.box(3.07f,2.49f,-1,.04f,.22f,.47f,cream);
        }
        for(float d:{980.f,2405.f,6130.f,7735.f,9130.f}) {
            auto f=at(std::lower_bound(route.arc.begin(),route.arc.end(),d)-route.arc.begin(),-10.65f);
            f.x=-f.x; f.z=-f.z; f.base.y+=.13f;
            terrace(f,d==980 || d==7735);
        }
        furnish(s,m,mat,batches,2.3f);
        Sectors{}.split(s,m,180,false);
    }
};
}
