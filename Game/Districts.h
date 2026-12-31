#pragma once
#include "Scenery.h"
namespace alpine {
struct Districts : Scenery {
    static constexpr P cement{.41f,.394f,.35f}, iron{.066f,.084f,.091f},
        cream{.83f,.78f,.68f}, wood{.26f,.127f,.053f}, red{.64f,.034f,.013f};

    static void bench(const Frame &f,float u,float v,float level=0) {
        // Bent tubes carry the slats: a front leg that runs on as the seat rail and up behind the back.
        for(float x:{u-.72f,u,u+.72f}) {
            constexpr float r=.017f;
            const P p[]={{x,level-.05f,v-.21f},{x,level+.38f,v-.23f},{x,level+.42f,v-.19f},{x,level+.40f,v+.17f},{x,level+.46f,v+.215f},{x,level+.86f,v+.30f}};
            for(int k=0;k<5;k++) rod(f,p[k],p[k+1],r,iron);
            rod(f,{x,level-.05f,v+.25f},{x,level+.40f,v+.12f},r,iron);
            for(float q:{v-.21f,v+.25f}) f.box(x,level-.01f,q,.10f,.018f,.07f,iron);
        }
        for(int i=0;i<5;++i) f.box(u,level+.432f-.006f*i,v-.19f+.088f*i,1.86f,.032f,.072f,wood,Timber);
        for(int i=0;i<3;++i) {
            const float y=level+.55f+.115f*i,z=v+.205f+.085f*(y-level-.46f)/.40f;
            beam(f,{u-.93f,y,z},{u+.93f,y,z},{0,.046f,.010f},{0,-.003f,.015f},wood,Timber);
        }
    }
    // A striped awning on a wall at v, reaching out by its depth along way.
    static void awning(const Frame &f,float u0,float u1,float y,float v,float way,float depth,P a,P b) {
        const int n=std::max(2,int((u1-u0)/.36f));
        const float w=(u1-u0)/n,out=v+way*depth,low=y-.32f*depth;
        for(int i=0;i<n;i++) {
            float l=u0+i*w,r=l+w;
            P tone=i%2?a:b;
            // The cloth sags between the wall and the front tube. Its edge is cut in scallops.
            auto bow=[&](float t) {return P{0,y+(low-y)*t-.045f*depth*sinf(3.14159f*t),v+(out-v)*t};};
            for(int k=0;k<4;k++) {
                const P p=bow(k*.25f),q=bow(k*.25f+.25f);
                f.panel(f.pt(l,p.y,p.z),f.pt(r,p.y,p.z),f.pt(l,q.y,q.z),f.pt(r,q.y,q.z),tone,Canvas);
            }
            f.panel(f.pt(l,low,out),f.pt(r,low,out),f.pt(l+.02f,low-.15f,out+way*.01f),f.pt(r-.02f,low-.15f,out+way*.01f),tone,Canvas);
            f.panel(f.pt(l+.02f,low-.15f,out+way*.01f),f.pt(r-.02f,low-.15f,out+way*.01f),f.pt(l+w*.28f,low-.20f,out+way*.012f),f.pt(r-w*.28f,low-.20f,out+way*.012f),tone,Canvas);
        }
        f.box((u0+u1)/2,y-.03f,v+way*.05f,u1-u0,.1f,.1f,iron);
        rod(f,{u0,low,out-way*.02f},{u1,low,out-way*.02f},.022f,iron);
        for(float u:{u0+.12f,(u0+u1)/2,u1-.12f}) rod(f,{u,y-.55f,v},{u,low-.02f,out-way*.05f},.018f,iron);
    }
    static void terrace(const Frame &f,bool cafe) {
        f.box(0,-1.45f,0,16,1.55f,7,cement,Concrete);
        // Deck boards run along the lake side with a dark gap between them.
        f.box(0,.1f,0,15.9f,.022f,6.96f,{.02f,.017f,.014f});
        for(int j=0;j<46;j++) f.box(0,.1f,-3.42f+j*.152f,15.94f,.055f,.138f,wood,Timber);
        f.box(0,1.18f,3.38f,16,.06f,.11f,wood,Timber);
        for(int k=0;k<4;k++) rod(f,{-8,.33f+k*.21f,3.38f},{8,.33f+k*.21f,3.38f},.007f,iron);
        for(int j=-6;j<=6;j++) {
            f.box(j*1.31f,.11f,3.38f,.014f,1.08f,.055f,iron);
            f.box(j*1.31f,.155f,3.38f,.13f,.012f,.13f,iron);
        }
        bench(f,5.5f,2.32f,.15f);
        if(!cafe) {
            bench(f,-5.5f,2.32f,.15f);
            guest(f,-5.9f,.60f,2.29f,0,-1); guest(f,-5.2f,.60f,2.29f,-.3f,-1);
            f.prop("metal_trash_can",{3.7f,.155f,2.7f},0,-1);
            f.prop("planter_box_02",{-2.9f,.155f,.4f},0,-1); f.prop("planter_box_02",{2.9f,.155f,.4f},0,-1);
            // Panorama board under a small roof.
            for(float x:{-1.6f,1.6f}) f.box(x,.15f,.4f,.14f,2.28f,.15f,wood,Timber);
            f.box(0,.83f,.4f,3.05f,1.24f,.07f,cream,Paint);
            for(float y:{.77f,2.05f}) f.box(0,y,.4f,3.2f,.08f,.13f,wood,Timber);
            lean(f,-1.95f,1.95f,.82f,2.62f,-.12f,2.36f,{.62f,.66f,.70f},Metal);
            // Two ridges of the panorama, the far one paler, with snow on the high tops.
            for(int k=0;k<2;k++) {
                auto crest=[&](int i) {return k?.10f+.30f*fabsf(sinf(i*.31f+1.2f))+.10f*fabsf(sinf(i*1.13f)):.22f+.32f*fabsf(sinf(i*.23f+.4f))+.13f*fabsf(sinf(i*.91f+.6f));};
                const float v=.352f-.006f*k;
                for(int i=0;i<34;i++) {
                    const float a=-1.445f+i*.085f,b=a+.085f,l=crest(i),r=crest(i+1);
                    f.panel(f.pt(a,1.2f,v),f.pt(b,1.2f,v),f.pt(a,1.2f+l,v),f.pt(b,1.2f+r,v),k?P{.10f,.17f,.12f}:P{.30f,.34f,.38f});
                    if(!k) {
                        const float p=std::max(0.f,l-.44f)*.8f,q=std::max(0.f,r-.44f)*.8f;
                        f.panel(f.pt(a,1.2f+l-p,v-.003f),f.pt(b,1.2f+r-q,v-.003f),f.pt(a,1.2f+l,v-.003f),f.pt(b,1.2f+r,v-.003f),{.85f,.87f,.88f});
                    }
                }
            }
            f.box(0,.9f,.343f,2.89f,.3f,.02f,{.043f,.193f,.25f});
            letters(f,"LAC SEREIN",0,1.89f,.355f,.11f,{.05f,.09f,.11f},-1);
            return;
        }
        // Kiosk of vertical boards. The roof falls towards the road and shades the counter.
        constexpr float l=-6.5f,r=-1.5f,back=-2.75f,front=1.85f;
        const std::vector<Hole> hatch{{-4.35f,1.12f,3.42f,1.20f,.30f}},panes{{-5.1f,1.35f,1.1f,.8f,.10f},{-2.9f,1.35f,1.1f,.8f,.10f}};
        wall(f,l,r,.15f,3.25f,front,1,hatch,wood,Cladding);
        wall(f,l,r,.15f,2.7f,back,-1,panes,wood,Cladding);
        for(float u:{l,r}) f.panel(f.pt(u,.15f,back),f.pt(u,.15f,front),f.pt(u,2.7f,back),f.pt(u,3.25f,front),wood,Cladding);
        for(float u:{l,r}) for(float v:{back,front}) f.box(u,.15f,v,.17f,v>0?3.1f:2.55f,.17f,wood,Timber);
        f.box(-4,.12f,-.45f,5.14f,.26f,4.76f,cement,Concrete);
        lean(f,l-.55f,r+.55f,front+.95f,3.5f,back-.55f,2.78f,{.86f,.17f,.09f},Metal);
        // Serving hatch: sliding panes in a deep opening, goods behind them and a wooden counter.
        pane(f,-4.35f,1.16f,front-.24f,1,3.4f,1.12f,3);
        for(float u:{-6.03f,-4.92f,-3.78f,-2.67f}) f.box(u,1.12f,front-.21f,.05f,1.2f,.05f,iron);
        for(float y:{1.12f,2.27f}) f.box(-4.35f,y,front-.21f,3.42f,.05f,.06f,iron);
        for(float u:{-6.12f,-2.58f}) f.box(u,1.05f,front+.03f,.12f,1.36f,.10f,wood,Timber);
        for(float y:{1.02f,2.32f}) f.box(-4.35f,y,front+.03f,3.66f,.11f,.11f,wood,Timber);
        f.box(-4.35f,1.08f,front+.17f,3.8f,.05f,.62f,wood,Timber);
        for(float u:{-5.9f,-4.35f,-2.8f}) rod(f,{u,.72f,front+.03f},{u,1.07f,front+.42f},.03f,wood,Timber);
        // Jars, cups and a till on the counter.
        for(int j=0;j<5;j++) lathe(f,-5.95f+j*.17f,front+.02f,{{.045f,1.13f},{.052f,1.15f},{.052f,1.27f},{.036f,1.30f},{.040f,1.33f},{0,1.335f}},j%2?P{.50f,.20f,.05f}:P{.62f,.58f,.46f},Paint,12);
        for(int j=0;j<4;j++) lathe(f,-3.25f+j*.11f,front+.10f,{{.026f,1.13f},{.036f,1.21f},{.034f,1.21f},{.024f,1.14f}},cream,Paint,10);
        f.box(-4.6f,1.13f,front-.02f,.30f,.17f,.26f,iron);
        awning(f,-6.2f,-2.5f,2.66f,front+.06f,1,1.05f,cream,red);
        letters(f,"CAFE",-4.35f,2.78f,front+.1f,.3f,cream);
        // Menu board and side door.
        f.box(-1.95f,1.15f,front+.08f,.5f,.86f,.04f,{.018f,.024f,.021f});
        for(int j=0;j<6;j++) f.box(-1.93f+.02f*(j%2),1.82f-j*.11f,front+.105f,.34f-.05f*(j%3),.025f,.01f,cream);
        const Frame side=turned(f,r,-1.1f),rear=turned(f,l,-.5f);
        door(side,0,.15f,-.06f,-1,.92f,2.02f,false);
        window(rear,0,1.2f,.06f,1,1.3f,.9f,2,wood,true);
        for(float u:{-5.1f,-2.9f}) window(f,u,1.35f,back,-1,1.1f,.8f,2,wood,true,.08f);
        for(float v:{back,front}) battens(f,l,r,.42f,v>0?3.2f:2.65f,v,v>0?1.f:-1.f,v>0?hatch:panes,Cladding);
        rod(f,{l-.09f,.1f,back-.12f},{l-.09f,2.6f,back-.12f},.04f,zinc);
        f.prop("exterior_aircon_unit",{r+.24f,2.05f,.75f},1,0,.8f);
        f.prop("metal_trash_can",{-7.35f,.155f,2.5f},.3f,1);
        f.prop("plastic_crate_01",{-6.95f,.155f,-1.2f},-1,0); f.prop("wooden_crate_01",{-6.95f,.155f,-.5f},-1,.1f);
        for(int k=0;k<4;k++) bistro(f,.15f+2.25f*k,.155f,-1.f+.35f*(k%2),.22f*sinf(k*5.f+f.base.x),(k*7+int(fabsf(f.base.x)))%4);
        for(int k=0;k<2;k++) bistro(f,.9f+2.6f*k,.155f,1.25f,.3f*cosf(k*4.f+f.base.x),(k+2+int(fabsf(f.base.z)))%4);
        for(float u:{-1.05f,7.45f}) f.prop("planter_box_03",{u,.155f,-2.55f},0,-1);
        // Parasols with a round pole, eight ribs and cloth that hangs between them.
        for(float x:{1.3f,5.75f}) {
            const float z=-.75f;
            rod(f,{x,.15f,z},{x,2.84f,z},.024f,{.74f,.74f,.72f});
            lathe(f,x,z,{{.27f,.155f},{.27f,.20f},{.25f,.225f},{.06f,.235f},{.045f,.42f},{.024f,.43f}},{.36f,.36f,.35f},Plain,20);
            lathe(f,x,z,{{.030f,2.84f},{.042f,2.87f},{.030f,2.91f},{0,2.92f}},iron,Plain,10);
            for(int i=0;i<8;i++) {
                auto top=[&](float a,float t) {
                    // Between two ribs the cloth sinks a little and draws in at the edge.
                    const float loose=.5f-.5f*cosf(2*3.14159265f*a),r=1.72f*t*(1-.055f*loose*t),q=.7853982f*(i+a);
                    return f.pt(x+r*cosf(q),2.80f-.52f*powf(t,1.25f)-.055f*loose*t,z+r*sinf(q));
                };
                const P tone=i%2?cream:red;
                for(int a=0;a<3;a++) {
                    for(int k=0;k<3;k++) f.panel(top(a/3.f,k/3.f),top((a+1)/3.f,k/3.f),top(a/3.f,(k+1)/3.f),top((a+1)/3.f,(k+1)/3.f),tone,Canvas);
                    P l=top(a/3.f,1),r=top((a+1)/3.f,1),m0=l,m1=r;
                    m0.y-=.15f; m1.y-=.15f;
                    f.panel(l,r,m0,m1,tone,Canvas);
                }
                const float q=.7853982f*i;
                rod(f,{x,2.06f,z},{x+.95f*cosf(q),2.52f,z+.95f*sinf(q)},.007f,{.74f,.74f,.72f});
                rod(f,{x,2.78f,z},{x+1.70f*cosf(q),2.262f,z+1.70f*sinf(q)},.008f,{.74f,.74f,.72f});
            }
        }
    }
    // Asphalt from the road to the pavement. It starts flush with the shoulder at any gradient and is level at the building.
    static void apron(const Frame &f,const Circuit &route,float centre) {
        constexpr float reach=20.9f,start=6.58f,flat=16.2f;
        auto spot=[&](float d,float offset,float lift) {
            const size_t i=std::upper_bound(route.arc.begin(),route.arc.end(),d)-route.arc.begin()-1;
            const float t=(d-route.arc[i])/(route.arc[i+1]-route.arc[i]);
            const P a=route.at(i,offset,0),b=route.at(i+1,offset,0);
            float w=std::clamp((offset-7)/(flat-7),0.f,1.f);
            w=w*w*(3-2*w);
            const float slope=a.y+(b.y-a.y)*t-.022f;
            // The road bends, the pavement is straight. Its frame looks against the direction of travel.
            const P end=f.pt(centre-d,.03f,offset-16.27f),side{a.x+(b.x-a.x)*t,slope,a.z+(b.z-a.z)*t};
            return P{side.x+(end.x-side.x)*w,side.y+(end.y-side.y)*w+lift,side.z+(end.z-side.z)*w};
        };
        constexpr float rows[]={start,7.4f,8.6f,10,11.6f,13.2f,14.8f,flat,17.2f};
        for(int i=0;i<20;i++) for(int j=0;j<8;j++) {
            const float a=centre-reach+i*reach/10,b=a+reach/10;
            f.panel(spot(a,rows[j],0),spot(b,rows[j],0),spot(a,rows[j+1],0),spot(b,rows[j+1],0),{.62f,.62f,.61f},Asphalt);
        }
        for(float side:{-1.f,1.f}) {
            const float d=centre+side*reach;
            for(int j=0;j<8;j++) {
                // The kerb sinks into the surface where cars turn in from the road.
                auto lift=[&](float offset) {return .132f*std::clamp((offset-7.6f)/2.4f,0.f,1.f);};
                const float l=rows[j],r=rows[j+1];
                f.panel(spot(d,l,0),spot(d,r,0),spot(d,l,lift(l)),spot(d,r,lift(r)),cement,Concrete);
                f.panel(spot(d,l,lift(l)),spot(d,r,lift(r)),spot(d+side*.18f,l,lift(l)),spot(d+side*.18f,r,lift(r)),cement,Concrete);
                f.panel(spot(d+side*.18f,l,-2.4f),spot(d+side*.18f,r,-2.4f),spot(d+side*.18f,l,lift(l)),spot(d+side*.18f,r,lift(r)),cement,Concrete);
            }
            // White lines of the parking bays.
            for(float u:{6.f,9.f,12.f,15.f,18.f}) for(int j=0;j<4;j++) {
                const float a=11.6f+j*1.27f,b=a+1.27f,d=centre+side*u;
                f.panel(spot(d-.05f,a,.012f),spot(d+.05f,a,.012f),spot(d-.05f,b,.012f),spot(d+.05f,b,.012f),cream);
            }
        }
    }
    static void forecourt(const Frame &f,const Circuit &route,float centre,bool visitor) {
        // Road-facing frontage, accessible through the two gaps in the parking bays.
        apron(f,route,centre);
        f.box(0,-2.65f,5.2f,42.1f,2.66f,8.6f,cement,Concrete);
        for(int i=0;i<7;i++) for(int j=0;j<2;j++) {
            float u=-21+i*6.f,v=.9f+j*4.3f;
            f.panel(f.pt(u,.03f,v),f.pt(u+6,.03f,v),f.pt(u,.03f,v+4.3f),f.pt(u+6,.03f,v+4.3f),{.62f,.62f,.61f},Asphalt);
        }
        for(float u:{-20.98f,20.98f}) f.box(u,-.2f,5.2f,.18f,.36f,8.6f,cement,Concrete);
        f.box(0,-.2f,9.43f,42.1f,.36f,.2f,cement,Concrete);
        // Slab pavement behind a kerb.
        f.box(0,-.1f,1.26f,41.8f,.262f,1.52f,{1,1,1},Paving);
        for(int i=0;i<21;i++) f.box(-19.9f+i*1.99f,-.1f,.44f,1.98f,.27f,.17f,cement,Concrete);
        const Surface wall=visitor?Cladding:Render;
        const P paint=visitor?wood:P{.88f,.80f,.62f};
        std::vector<Hole> front,rear;
        for(int i=0;i<7;i++) front.push_back({-11.86f+i*2.62f,i==3?.16f:.62f,2.4f,i==3?2.34f:1.88f,.20f});
        for(float u:{-10.f,-4.f,2.f}) rear.push_back({u,1.35f,1.5f,1.15f,.14f});
        Carpentry::wall(f,-13.5f,5.5f,.03f,3.8f,1.83f,-1,front,paint,wall);
        Carpentry::wall(f,-13.5f,5.5f,.03f,3.8f,8.59f,1,rear,paint,wall);
        f.box(-4,-.3f,5.21f,19.14f,.44f,6.9f,cement,Concrete);
        // Low walls of stone below the shop windows and around the other sides.
        for(int i=0;i<7;i++) if(i!=3) f.box(-11.86f+i*2.62f,.03f,1.80f,2.44f,.56f,.10f,cement,Masonry);
        f.box(-4,.03f,8.60f,19.1f,.56f,.10f,cement,Masonry);
        const Frame ridge=turned(f,-4,5.21f);
        for(float side:{-1.f,1.f}) {
            const float u=-9.5f*side;
            const std::vector<Hole> ends{{-1.9f,1.15f,1.3f,1.25f,.14f},{1.9f,1.15f,1.3f,1.25f,.14f}};
            Carpentry::wall(ridge,-3.38f,3.38f,.03f,3.8f,u,-side,ends,paint,wall,5.5f);
            if(visitor) battens(ridge,-3.38f,3.38f,.60f,3.8f,u,-side,ends,wall,5.5f);
            ridge.box(0,.03f,u-side*.01f,6.9f,.56f,.10f,cement,Masonry);
            for(float v:{-1.9f,1.9f}) window(ridge,v,1.15f,u,-side,1.3f,1.25f,2,wood,true,.12f);
            ridge.box(0,3.7f,u-side*.04f,6.9f,.2f,.12f,wood,Timber);
            for(float v:{-3.38f,3.38f}) f.box(-4+9.5f*side,.03f,5.21f+v,.2f,3.73f,.2f,wood,Timber);
        }
        if(visitor) battens(f,-13.5f,5.5f,.60f,3.8f,8.59f,1,rear,wall);
        gable(ridge,4.47f,3.47f,5.64f,10.35f,visitor?P{.25f,.1f,.05f}:P{.08f,.09f,.1f},Slate);
        for(float u:{-10.f,-4.f,2.f}) window(f,u,1.35f,8.59f,1,1.5f,1.15f,2,wood,true,.12f);
        // Shop windows between timber posts, over a low wall, with one pair of doors in the middle.
        for(int i=0;i<7;i++) {
            const float u=-11.86f+i*2.62f;
            const bool entry=i==3;
            const float y=entry?.16f:.62f,h=entry?2.34f:1.88f,z=1.83f;
            pane(f,u,y,z+.165f,-1,2.4f,h,2);
            for(float e:{-1.16f,-.035f,.035f,1.16f}) f.box(u+e,y,z+.145f,entry?.085f:.062f,h,.055f,wood,Timber);
            for(float q:{y,y+h-.08f}) f.box(u,q,z+.145f,2.4f,entry?.12f:.08f,.052f,wood,Timber);
            if(entry) f.box(u,y+.98f,z+.145f,2.4f,.07f,.050f,wood,Timber);
            f.box(u,2.5f,1.76f,2.62f,.14f,.18f,wood,Timber);
            if(!entry) beam(f,{u-1.25f,.60f,1.80f},{u+1.25f,.60f,1.80f},{0,-.012f,-.19f},{0,.016f,0},zinc,Plain);
            for(float side:{-1.f,1.f}) if(i==0 || side>0) f.box(u+side*1.31f,.16f,1.74f,.2f,2.4f,.2f,wood,Timber);
            if(entry) for(float side:{-.13f,.13f}) {
                rod(f,{u+side,.86f,1.90f},{u+side,1.52f,1.90f},.015f,zinc);
                for(float q:{.90f,1.48f}) rod(f,{u+side,q,1.90f},{u+side,q,1.96f},.010f,zinc);
            }
        }
        // Life in front of a shop: crates, plants, a cart, somebody on the bench, and parked cars under their covers.
        f.prop("planter_box_03",{-13.1f,.162f,1.30f},0,-1); f.prop("planter_box_03",{4.75f,.162f,1.30f},0,-1);
        f.prop("metal_trash_can",{-5.55f,.162f,1.35f},0,-1);
        f.prop(visitor?"wooden_crate_01":"plastic_crate_01",{-9.3f,.162f,1.32f},.1f,-1);
        f.prop(visitor?"wine_barrel_01":"plastic_crate_01",{-8.6f,.162f,1.28f},-.1f,-1);
        if(!visitor) {f.prop("plastic_crate_01",{-9.27f,.42f,1.32f},0,-1); f.prop("cardboard_box_01",{-8.15f,.162f,1.3f},.3f,-1); f.prop("hand_truck",{-10.4f,.162f,1.40f},-.4f,-1);}
        for(float u:{-7.95f,-.05f}) f.prop("industrial_wall_lamp",{u,2.28f,1.66f},0,-1);
        f.prop("security_camera_01",{5.36f,3.02f,1.70f},.4f,-1);
        f.prop("exterior_aircon_unit",{-7.f,.46f,8.95f},0,1); f.prop("exterior_aircon_unit",{-5.6f,.46f,8.95f},0,1);
        f.prop("utility_box_02",{5.95f,.03f,7.6f},1,0);
        f.prop("covered_car",{visitor?16.5f:-16.5f,.045f,-3.2f},0,visitor?1.f:-1.f);
        guest(f,2.7f,.565f,.60f,.1f,-1); guest(f,3.35f,.565f,.60f,-.2f,-1);
        if(visitor) {
            lean(f,-13.4f,5.4f,1.8f,3.16f,.42f,2.78f,{.62f,.66f,.70f},Metal);
            for(int i=0;i<8;i++) rod(f,{-13.1f+i*2.6f,2.55f,1.72f},{-13.1f+i*2.6f,2.7f,.72f},.045f,wood,Timber);
        } else awning(f,-13.2f,5.2f,3.04f,1.76f,-1,1.35f,cream,red);
        // Board on the edge of the roof, clear of the eaves: lettering next to a white Swiss cross.
        const P board=visitor?P{.038f,.22f,.31f}:red;
        f.box(-4,3.56f,.60f,6.6f,.98f,.09f,board);
        for(float y:{3.52f,4.52f}) f.box(-4,y,.60f,6.72f,.07f,.15f,zinc);
        for(float u:{-7.33f,-.67f}) f.box(u,3.52f,.60f,.07f,1.07f,.15f,zinc);
        for(float u:{-6.6f,-4.f,-1.4f}) {
            f.box(u,3.36f,.70f,.08f,1.1f,.08f,iron);
            rod(f,{u,4.4f,.72f},{u,4.33f,2.05f},.03f,iron);
        }
        letters(f,visitor?"INFO":"SHOP",-4.7f,3.74f,.53f,.62f,cream,-1);
        f.box(-1.6f,3.74f,.54f,.21f,.62f,.05f,cream);
        f.box(-1.6f,3.945f,.54f,.62f,.21f,.055f,cream);
        for(float u:{-6.f,-2.f}) {
            rod(f,{u,4.62f,.6f},{u,4.80f,.12f},.02f,iron);
            f.box(u,4.72f,.06f,.42f,.08f,.13f,iron);
        }
        for(float u:{-13.3f,5.3f}) rod(f,{u,.1f,1.72f},{u,3.3f,1.72f},.045f,zinc);
        // Garage under its own lower roof. The door ribs lie flat.
        const std::vector<Hole> gates{{9.f,.05f,3.1f,2.5f,.16f},{13.f,.05f,3.1f,2.5f,.16f}};
        Carpentry::wall(f,6.5f,15.5f,.03f,3.08f,2.41f,-1,gates,wood,Cladding);
        Carpentry::wall(f,6.5f,15.5f,.03f,3.08f,8.59f,1,{},wood,Cladding);
        battens(f,6.5f,15.5f,.5f,3.08f,2.41f,-1,gates,Cladding); battens(f,6.5f,15.5f,.5f,3.08f,8.59f,1,{},Cladding);
        for(auto [a,b]:{std::pair{6.45f,7.42f},std::pair{10.58f,11.42f},std::pair{14.58f,15.55f}}) f.box((a+b)/2,-.3f,2.42f,b-a,.8f,.12f,cement,Masonry);
        f.box(11,-.3f,8.60f,9.14f,.8f,.12f,cement,Masonry);
        const Frame shed=turned(f,11,5.5f);
        for(float side:{-1.f,1.f}) {
            const float u=-4.5f*side;
            const std::vector<Hole> ends=side>0?std::vector<Hole>{{1.1f,1.25f,1.2f,1.f,.12f},{-1.5f,.05f,.95f,2.05f,.14f}}:std::vector<Hole>{};
            Carpentry::wall(shed,-3.09f,3.09f,.03f,3.08f,u,-side,ends,wood,Cladding,4.55f);
            battens(shed,-3.09f,3.09f,.5f,3.08f,u,-side,ends,Cladding,4.55f);
            for(auto [a,b]:side>0?std::vector<std::pair<float,float>>{{-3.12f,-2.07f},{-.93f,3.12f}}:std::vector<std::pair<float,float>>{{-3.12f,3.12f}}) shed.box((a+b)/2,-.3f,u-side*.01f,b-a,.8f,.10f,cement,Masonry);
            for(float v:{-3.09f,3.09f}) f.box(11+4.5f*side,.5f,5.5f+v,.19f,2.6f,.19f,wood,Timber);
        }
        window(shed,1.1f,1.25f,-4.5f,-1,1.2f,1,2,wood,true,.10f);
        door(shed,-1.5f,.05f,-4.40f,-1,.95f,2.05f,false);
        gable(shed,3.95f,2.76f,4.68f,5.15f,{.36f,.39f,.42f},Metal);
        for(float x:{9.f,13.f}) {
            constexpr float v=2.53f;
            f.box(x,.05f,v,3.1f,2.5f,.04f,iron);
            for(int j=0;j<14;j++) {
                float y=.07f+j*.178f;
                P light{.40f,.42f,.42f},dark{.27f,.29f,.30f};
                f.panel(f.pt(x-1.55f,y,v-.03f),f.pt(x+1.55f,y,v-.03f),f.pt(x-1.55f,y+.15f,v-.06f),f.pt(x+1.55f,y+.15f,v-.06f),light);
                f.panel(f.pt(x-1.55f,y+.15f,v-.06f),f.pt(x+1.55f,y+.15f,v-.06f),f.pt(x-1.55f,y+.178f,v-.03f),f.pt(x+1.55f,y+.178f,v-.03f),dark);
            }
            for(float side:{-1.f,1.f}) f.box(x+1.64f*side,.03f,2.36f,.19f,2.62f,.16f,wood,Timber);
            f.box(x,2.55f,2.36f,3.6f,.2f,.18f,wood,Timber);
            f.box(x,.95f,v-.09f,.22f,.035f,.05f,iron);
        }
        rod(f,{-19,.04f,-.05f},{-19,3.1f,-.05f},.036f,zinc);
        for(float y:{2.35f,2.88f}) f.box(-19,y,-.065f,.10f,.04f,.10f,zinc);
        f.box(-19,2.18f,-.12f,.88f,.88f,.06f,{.018f,.116f,.54f});
        for(float way:{-1.f,1.f}) letters(f,"P",-19,2.3f,-.12f+way*.04f,.62f,cream,way);
        bench(f,3,.55f,.13f);
        for(float u:{-17.f,7.2f}) {
            for(float e:{-.225f,.225f}) f.box(u,.1f,1.2f+e,1.3f,.5f,.055f,cement,Concrete);
            for(float e:{-.62f,.62f}) f.box(u+e,.1f,1.2f,.055f,.5f,.40f,cement,Concrete);
            f.box(u,.52f,1.2f,1.2f,.02f,.4f,{.045f,.032f,.022f});
            for(int k=0;k<4;k++) bush(f,u-.45f+k*.3f,.53f,1.2f,.30f,k%3?.42f:.55f,k%3?5:3,9);
        }
    }
    static void shelter(const Frame &f) {
        f.box(0,-.45f,0,5.3f,.53f,3.68f,cement,Concrete);
        f.box(0,.05f,0,5.28f,.04f,3.66f,{1,1,1},Paving);
        for(float x:{-2.28f,0.f,2.28f}) {
            f.box(x,.09f,1.34f,.13f,2.29f,.13f,wood,Timber);
            if(x) f.box(x,.09f,-.95f,.13f,2.62f,.13f,wood,Timber);
            rod(f,{x,2.33f,1.34f},{x,2.68f,-.95f},.06f,wood,Timber);
        }
        for(float side:{-1.f,1.f}) {
            rod(f,{side*2.28f,2.1f,-.95f},{side*1.75f,2.6f,-.95f},.04f,wood,Timber);
            // Half-height side wall with a pane above it.
            f.box(side*2.28f,.3f,.55f,.06f,.95f,1.45f,wood,Cladding);
            f.box(side*2.28f,1.32f,.55f,.014f,.88f,1.4f,{.98f,1,1},Glass);
            for(float y:{1.25f,2.2f}) f.box(side*2.28f,y,.55f,.1f,.08f,1.55f,wood,Timber);
            f.box(side*2.28f,.3f,-.18f,.1f,1.95f,.1f,wood,Timber);
        }
        for(float y:{2.31f,2.6f}) f.box(0,y,y<2.5f?1.34f:-.95f,4.95f,.14f,.13f,wood,Timber);
        f.box(0,.26f,1.41f,4.56f,2.02f,.05f,wood,Cladding);
        lean(f,-2.85f,2.85f,-1.75f,2.98f,1.85f,2.48f,{.62f,.66f,.70f},Metal);
        bench(f,0,.75f,.09f);
        if(int(fabsf(f.base.x))%5!=2) guest(f,-.35f,.525f,.72f,.15f,-1);
        if(int(fabsf(f.base.z))%3!=1) guest(f,.42f,.525f,.72f,-.3f,-1);
        f.prop("metal_trash_can",{-1.75f,.095f,.95f},.2f,-1,.86f);
        f.box(1.62f,1.12f,1.36f,.62f,.86f,.04f,cream);
        for(int j=0;j<7;j++) f.box(1.62f,1.86f-j*.1f,1.335f,.46f-.07f*(j%3),.022f,.01f,iron);
        rod(f,{3,-.5f,-1},{3,2.98f,-1},.034f,zinc);
        for(float y:{2.33f,2.86f}) f.box(3,y,-1,.095f,.035f,.095f,zinc);
        f.box(3,2.25f,-1,.05f,.71f,.67f,{.015f,.139f,.41f});
        f.box(3,2.49f,-1,.06f,.26f,.47f,cream);
        for(int k:{-1,1}) f.box(3,2.43f,-1+.13f*k,.062f,.07f,.09f,iron);
    }
    static void create(wi::scene::Scene &s,const Circuit &route) {
        Mesh m;
        Batches batches;
        auto mat=s.Entity_CreateMaterial("Road engineering");
        auto &plain=*s.materials.GetComponent(mat);
        Circuit::finish(plain,.83f);
        plain.userdata.x=0x5241494cu;
        auto at=[&](size_t i,float offset) {
            auto n=route.right[i];
            return Frame{m,route.at(i,offset,0),n.z,-n.x,&batches};
        };
        for(float d:{900.f,8970.f}) {
            auto f=at(std::lower_bound(route.arc.begin(),route.arc.end(),d)-route.arc.begin(),16.27f);
            forecourt(f,route,d,d==900);
        }
        float drain=40, rib=3840, lamp=3850, net=3660, rail=5310, joint=0, hole=0;
        for(size_t i=0;i<route.line.size();++i) {
            float d=route.arc[i];
            if(d>drain) {
                drain+=57;
                if(d>170 && d<9390 && fabsf(d-900)>23 && fabsf(d-8970)>23 && fabsf(d-1920)>36) {
                    auto f=at(i,6.69f);
                    f.box(0,-.054f,0,.87f,.05f,.29f,iron);
                    for(int k=-4;k<=4;k++) f.box(.093f*k,-.004f,0,.03f,.014f,.28f,cement);
                }
            }
            auto strip=[&](float x,float y,float u,float v,P shade) {
                Circuit::coat(m,route.at(i,x,y),route.at(i,u,v),route.at(i+1,x,y),route.at(i+1,u,v),shade);
            };
            const Frame world{m,{},1,0,&batches};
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
                cast(9.75f,3.6f,9.75f,3.4f,4.1f);
                world.panel(route.at(i,9.75f,3.42f),route.at(i+1,9.75f,3.42f),route.at(i,10.4f,3.42f),route.at(i+1,10.4f,3.42f),{.8f,.8f,.8f},Gravel);
                // Expansion joints every 8 m and two rows of drain holes.
                auto up=[&](float y) {return 8.2f+(y+1)*1.11f/4.42f-.012f;};
                if(d>=joint) {
                    joint=d+8.13f;
                    auto side=[&](float y,float along) {
                        auto p=route.at(i,up(y),y);
                        return P{p.x-route.right[i].z*along,p.y,p.z+route.right[i].x*along};
                    };
                    Circuit::coat(m,side(-1,-.013f),side(-1,.013f),side(3.42f,-.013f),side(3.42f,.013f),{.035f,.034f,.031f});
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
                cast(7.49f,6.85f,-7.96f,6.85f,2,true);
                cast(-7.96f,6.85f,-7.96f,7.78f,6.85f);
                cast(-7.96f,7.78f,8.4f,7.78f,2);
                cast(8.4f,7.78f,8.4f,-1,0);
                if(enclosed) cast(-7.46f,-1,-7.46f,6.85f,-1,true);
                for(float side:{-1.f,1.f}) {
                    if(side<0 && !enclosed) continue;
                    strip(side*7.43f,.73f,side*7.43f,.89f,{.59f,.174f,.021f});
                    cast(side*7.4f,5.33f,side*5.86f,6.84f,5.4f,true);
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
                    // They burn all day, and brighter in the dark, see Lighting.h.
                    if(enclosed) constant.push_back(s.Entity_CreateLight("Gallery",f.pt(0,5.7f,0),{1,.79f,.54f},32,12,wi::scene::LightComponent::POINT));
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
            shelter(f);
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
