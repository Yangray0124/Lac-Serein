#pragma once
#include "Lakeshore.h"

namespace alpine {
// One excursion boat circles the lake and yachts lie at the piers. In every model +u points to the bow.
struct Boats {
    using P=Scenery::P;
    using Mesh=Scenery::Mesh;
    using Frame=Scenery::Frame;
    using Scene=wi::scene::Scene;
    static constexpr P white{.84f,.83f,.78f}, dark{.040f,.050f,.058f}, teak{.34f,.185f,.085f}, steel{.40f,.43f,.45f},
        canvas{.80f,.78f,.71f}, red{.60f,.030f,.014f}, navy{.022f,.075f,.19f}, bottom{.17f,.040f,.030f}, orange{.80f,.17f,.02f};
    // Height, roll and pitch follow the simulated waves with a little inertia.
    struct Float { float y=0,roll=0,pitch=0; };
    struct Berth { Entity id; P at,d; float yaw; Float ride; };
    Float ride;
    Entity launch{},paint{};
    std::vector<Berth> berths;
    // Points along the excursion route and their distance from its start.
    std::vector<P> track;
    std::vector<float> run;
    float travelled=0;
    static constexpr float speed=4.4f, bow=5.6f;

    static void rod(const Frame &f,P a,P b,float r,P color,Scenery::Surface finish=Scenery::Plain) {
        Scenery::rod(f,a,b,r,color,finish);
    }
    static constexpr auto Timber=Scenery::Timber, Canvas=Scenery::Canvas;
    struct Hull {
        float half,beam,rise;
        float sheer(float t) const {return rise*(1+.36f*t*t*t+.06f*(1-t)*(1-t));}
        float wide(float t) const {
            return beam*(t<.42f?.80f+.20f*sinf(t/.42f*1.5708f):powf(std::max(0.f,1-powf((t-.42f)/.58f,2.3f)),.9f));
        }
        // t runs from the transom to the stem, level from the keel to the rail.
        P at(float t,int level,float side) const {
            constexpr float out[]={0,.62f,.86f,.89f,.985f,1.02f};
            float low=1-powf(t,6),y[]={-.42f*low,-.25f*low,.05f,.15f,sheer(t)-.09f,sheer(t)};
            // The stem leans forward above the water.
            float rake=half*.11f*t*t*t*(y[level]+.3f);
            return {-half+2*half*t*.95f+rake,y[level],side*wide(t)*out[level]};
        }
        void build(const Frame &f,P topside,P trim,bool planked) const {
            constexpr int n=14;
            const P bands[]={bottom,bottom,white,topside,trim};
            auto p=[&](float t,int k,float side) {auto q=at(t,k,side); return f.pt(q.x,q.y,q.z);};
            for(int j=0;j<n;j++) {
                float a=float(j)/n,b=float(j+1)/n;
                for(float side:{-1.f,1.f}) for(int k=0;k<5;k++) f.panel(p(a,k,side),p(b,k,side),p(a,k+1,side),p(b,k+1,side),bands[k]);
                auto inner=[&](float t,float side) {auto q=at(t,5,side); return f.pt(q.x,q.y-.05f,q.z*.98f);};
                if(!planked) {f.panel(inner(a,-1),inner(b,-1),inner(a,1),inner(b,1),white);continue;}
                // Deck boards run from stern to bow.
                const auto p0=at(a,5,-.98f),p1=at(b,5,-.98f);
                Scenery::lay(f.m,*f.parts,Scenery::Cladding,inner(a,-1),inner(a,1),inner(b,-1),inner(b,1),p0.z,-p0.z,p1.z,-p1.z,p0.x,p0.x,p1.x,p1.x,{1,.86f,.66f});
            }
            for(int k=0;k<5;k++) f.panel(p(0,k,-1),p(0,k,1),p(0,k+1,-1),p(0,k+1,1),bands[k]);
        }
        void fender(const Frame &f,float t,float side) const {
            auto q=at(t,5,side);
            float v=q.z+side*.10f;
            rod(f,q,{q.x,q.y-.24f,v},.012f,white);
            f.box(q.x,q.y-.68f,v,.17f,.46f,.17f,navy);
        }
        // Posts with a rail that follows the edge of the deck.
        void rail(const Frame &f,float from,float to,int posts,float high,float side) const {
            P last{};
            for(int j=0;j<posts;j++) {
                auto q=at(from+(to-from)*j/(posts-1),5,side*.94f);
                P top{q.x,q.y+high,q.z};
                rod(f,q,top,.017f,steel);
                if(j) for(float y:{0.f,-high*.48f}) rod(f,{last.x,last.y+y,last.z},{top.x,top.y+y,top.z},.014f,steel);
                last=top;
            }
        }
    };
    static void excursion(const Frame &f) {
        Hull h{bow,1.92f,.95f};
        h.build(f,white,red,true);
        f.box(-.55f,.9f,0,5.6f,1.42f,2.54f,white);
        for(int j=-2;j<=2;j++) f.box(j*1.07f-.6f,1.38f,0,.93f,.74f,2.60f,dark);
        // Raked windscreen in front of the helm.
        for(float v:{-.62f,0.f,.62f}) f.panel(f.pt(2.95f,1.32f,v-.28f),f.pt(2.95f,1.32f,v+.28f),f.pt(2.42f,2.22f,v-.28f),f.pt(2.42f,2.22f,v+.28f),dark);
        f.panel(f.pt(2.98f,1.2f,-1.2f),f.pt(2.98f,1.2f,1.2f),f.pt(2.38f,2.31f,-1.2f),f.pt(2.38f,2.31f,1.2f),white);
        for(float v:{-1.2f,1.2f}) f.panel(f.pt(2.25f,.9f,v),f.pt(2.98f,.9f,v),f.pt(2.25f,2.31f,v),f.pt(2.98f,1.2f,v),white);
        f.box(2.6f,.9f,0,.74f,.32f,2.4f,white);
        f.box(-.35f,2.31f,0,6.35f,.09f,2.95f,white);
        f.box(-.35f,2.40f,0,6.15f,.10f,2.75f,red);
        f.box(-3.38f,.93f,0,.06f,1.3f,.72f,teak,Timber);
        // Benches, bollards and lifebuoys.
        for(float v:{-1.05f,1.05f}) f.box(-4.25f,1.18f,v,1.3f,.07f,.42f,teak,Timber);
        for(float v:{-1.05f,1.05f}) f.box(-4.25f,.93f,v,1.1f,.25f,.08f,dark);
        for(float u:{-5.2f,4.1f}) for(float v:{-.5f,.5f}) f.box(u,.93f,v*(u>0?.8f:1.6f),.12f,.22f,.12f,dark);
        for(float side:{-1.f,1.f}) {
            for(float u:{-3.12f,2.05f}) for(int k=0;k<8;k++) {
                auto ring=[&](int i) {return P{u+.24f*cosf(i*.7854f),1.72f+.24f*sinf(i*.7854f),side*1.31f};};
                rod(f,ring(k),ring(k+1),.045f,k%2?orange:white);
            }
            h.rail(f,.74f,.99f,6,.62f,side);
            h.rail(f,.0f,.17f,3,.66f,side);
            for(float t:{.24f,.44f,.62f}) h.fender(f,t,side);
        }
        // Raked mast with a radar dome.
        rod(f,{-1.7f,2.5f,0},{-2.05f,3.95f,0},.035f,white);
        f.box(-1.45f,2.72f,0,.62f,.05f,.40f,white);
        for(int k=0;k<8;k++) {
            auto rim=[&](int i,float y) {return f.pt(-1.42f+.25f*cosf(i*.7854f),y,.25f*sinf(i*.7854f));};
            f.panel(rim(k,2.77f),rim(k+1,2.77f),rim(k,2.95f),rim(k+1,2.95f),white);
            f.panel(rim(k,2.95f),rim(k+1,2.95f),f.pt(-1.42f,3.01f,0),f.pt(-1.42f,3.01f,0),white);
        }
        rod(f,{-1.42f,2.5f,0},{-1.42f,2.74f,0},.05f,white);
        // Port is +v and shows red.
        for(float v:{-.5f,.5f}) f.box(1.7f,2.5f,v,.2f,.16f,.2f,v>0?red:P{.02f,.22f,.09f});
        // Swiss flag at the stern.
        rod(f,{-5.3f,.95f,0},{-5.75f,2.55f,0},.022f,white);
        f.box(-6.02f,1.92f,0,.62f,.58f,.018f,red,Canvas);
        f.box(-6.02f,2.155f,0,.36f,.11f,.026f,white);
        f.box(-6.02f,2.03f,0,.11f,.36f,.026f,white);
    }
    static void yacht(const Frame &f,P color,bool sailing) {
        Hull h{2.9f,1.03f,.66f};
        h.build(f,color,teak,false);
        // Coachroof with windows, cockpit with benches, tiller and rudder.
        f.box(.45f,.62f,0,2.0f,.36f,1.12f,white);
        f.box(.45f,.76f,0,1.62f,.13f,1.15f,dark);
        f.panel(f.pt(1.45f,.98f,-.56f),f.pt(1.45f,.98f,.56f),f.pt(2.0f,.70f,-.34f),f.pt(2.0f,.70f,.34f),white);
        f.box(-.28f,.98f,0,.52f,.045f,.56f,teak,Timber);
        f.box(-1.55f,.645f,0,1.75f,.02f,.92f,dark);
        for(float v:{-.56f,.56f}) f.box(-1.55f,.64f,v,1.75f,.17f,.24f,teak,Timber);
        rod(f,{-2.72f,.92f,0},{-1.75f,1.02f,.08f},.025f,teak,Timber);
        f.box(-2.86f,-.4f,0,.26f,1.3f,.05f,color);
        // The mast stands forward of midships. Boom and mainsail reach aft from it.
        const float m=.62f;
        rod(f,{m,.98f,0},{m,8.2f,0},.042f,steel);
        rod(f,{m,1.72f,0},{-1.95f,1.66f,0},.036f,steel);
        rod(f,{m,4.9f,-.55f},{m,4.9f,.55f},.018f,steel);
        for(float side:{-1.f,1.f}) {
            rod(f,{m-.12f,.68f,side*.96f},{m,4.9f,side*.55f},.009f,steel);
            rod(f,{m,4.9f,side*.55f},{m,7.9f,0},.009f,steel);
            h.rail(f,.80f,.985f,4,.46f,side);
            for(float t:{.3f,.6f}) h.fender(f,t,side);
            // Stern lines to the pier.
            rod(f,{-2.7f,.72f,side*.62f},{-3.55f,.86f,side*1.15f},.016f,canvas);
        }
        rod(f,{m,7.95f,0},{2.88f,.98f,0},.010f,steel);
        rod(f,{m,8.15f,0},{-2.78f,.74f,0},.010f,steel);
        // The foresail stays rolled around its stay.
        rod(f,{m+.16f,7.4f,0},{2.76f,1.33f,0},.045f,canvas,Canvas);
        if(!sailing) {
            f.box(-.66f,1.70f,0,2.42f,.20f,.19f,color,Canvas);
            return;
        }
        constexpr int rows=9,columns=5;
        auto sail=[&](int row,int column) {
            float y=float(row)/rows,x=float(column)/columns,foot=2.46f*(1-y)+.22f*sinf(y*3.1416f);
            return f.pt(m-.06f-x*foot,1.78f+6.2f*y,.30f*sinf(x*2.6f)*(1-y*.7f));
        };
        for(int row=0;row<rows;row++) for(int column=0;column<columns;column++) {
            float tone=row%2?1.f:.94f;
            f.panel(sail(row,column),sail(row,column+1),sail(row+1,column),sail(row+1,column+1),{canvas.x*tone,canvas.y*tone,canvas.z*tone},Canvas);
        }
    }
    void create(Scene &s) {
        paint=s.Entity_CreateMaterial("Boat paint");
        auto &gloss=*s.materials.GetComponent(paint);
        Circuit::finish(gloss,.38f,true); gloss.SetReflectance(.03f);
        Mesh hull;
        Scenery::Batches fine;
        excursion(Frame{hull,{},1,0,&fine});
        launch=Scenery::solid(s,hull,paint,fine,"Excursion");
        std::ifstream in("Serein/Piers.bin",std::ios::binary);
        if(!in) throw std::runtime_error("Missing piers");
        struct {float x,z,y,c,s;} pier;
        while(in.read((char*)&pier,sizeof pier)) for(float side:{-1.f,1.f}) {
            Mesh m;
            Scenery::Batches fine;
            yacht(Frame{m,{},1,0,&fine},side<0?red:navy,side>0);
            Frame dock{m,{pier.x,0,pier.z},pier.c,pier.s};
            auto id=Scenery::solid(s,m,paint,fine,"Yacht");
            s.objects.GetComponent(id)->draw_distance=1500;
            berths.push_back({id,dock.pt(26.1f,0,side*2.55f),{pier.c,0,pier.s},atan2f(-pier.s,pier.c)});
        }
        constexpr int n=2048;
        track.resize(n+1); run.resize(n+1);
        for(int j=0;j<=n;j++) {
            float a=XM_2PI*j/n;
            track[j]={348*sinf(a),0,171*cosf(a)-187};
            run[j]=j?run[j-1]+hypotf(track[j].x-track[j-1].x,track[j].z-track[j-1].z):0;
        }
        for(auto &b:berths) {
            auto &tr=*s.transforms.GetComponent(b.id);
            tr.RotateRollPitchYaw(P{0,b.yaw,0});
            tr.Translate(b.at);
        }
        update(s,0,{});
    }
    P heading(float ahead=0) const {
        float s=fmodf(travelled+ahead+run.back(),run.back());
        auto k=std::clamp<size_t>(std::upper_bound(run.begin(),run.end(),s)-run.begin(),1,run.size()-1);
        float d=run[k]-run[k-1];
        return {(track[k].x-track[k-1].x)/d,0,(track[k].z-track[k-1].z)/d};
    }
    P place() const {
        auto k=std::clamp<size_t>(std::upper_bound(run.begin(),run.end(),travelled)-run.begin(),1,run.size()-1);
        float t=(travelled-run[k-1])/(run[k]-run[k-1]);
        return {track[k-1].x+(track[k].x-track[k-1].x)*t,0,track[k-1].z+(track[k].z-track[k-1].z)*t};
    }
    void update(Scene &s,float dt,P eye) {
        travelled=fmodf(travelled+speed*dt,run.back());
        auto p=place(),d=heading();
        auto pose=[&](Entity id,Float &w,P at,P d,float half,float beam,float trim) {
            auto water=[&](float u,float v) {return s.GetOceanPosAt(P{at.x+d.x*u-d.z*v,0,at.z+d.z*u+d.x*v}).y;};
            float fore=water(half*.7f,0),aft=water(-half*.7f,0),port=water(0,-beam),star=water(0,beam);
            float follow=1-expf(-dt*3.2f);
            w.y+=((fore+aft+port+star)/4-w.y)*follow;
            w.pitch+=(atan2f(fore-aft,half*1.4f)-w.pitch)*follow;
            w.roll+=(atan2f(port-star,beam*2)*.6f-w.roll)*follow;
            auto &tr=*s.transforms.GetComponent(id);
            tr.ClearTransform();
            // A yaw of zero points +u along world x, and turns it towards -z.
            tr.RotateRollPitchYaw(P{w.roll,atan2f(-d.z,d.x),w.pitch+trim});
            tr.Translate(P{at.x,w.y,at.z});
        };
        pose(launch,ride,p,d,bow,1.9f,.014f);
        for(auto &b:berths) if(hypotf(eye.x-b.at.x,eye.z-b.at.z)<500) pose(b.id,b.ride,b.at,b.d,2.9f,1,0);
        // The water shader draws the wake. It has no spare inputs, so the unused rain settings carry
        // the boat's place, course and turn. Rain would need another way.
        auto &air=s.weathers[0];
        air.rain_length=p.x; air.rain_speed=p.z;
        air.rain_scale=atan2f(d.z,d.x);
        auto before=heading(-8),after=heading(8);
        air.rain_splash_scale=asinf(std::clamp(before.x*after.z-before.z*after.x,-1.f,1.f))/16;
    }
};
}
