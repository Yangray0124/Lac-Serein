#pragma once
#include "Flags.h"
#include "Drive.h"
#include "Lighting.h"
#include "Car.h"
#include "Kit.h"

namespace alpine {
// Everything a race brings to the road: gantry, grid, kerbs, boards, barriers, stands with people and the service park.
// The places on the start straight are cleared of plants in Tools/transit.py (STANDS).
struct Raceway {
    using P=Scenery::P;
    using Mesh=Scenery::Mesh;
    using Frame=Scenery::Frame;
    using Batches=Scenery::Batches;
    using Scene=wi::scene::Scene;
    // A picture in Serein/Boards.png, drawn by Tools/race.py: left, top, right, bottom in pixels.
    struct Art { float x0,y0,x1,y1; };
    static constexpr float sheet=2048;
    static constexpr P steel{.17f,.183f,.187f},dark{.035f,.039f,.044f},red{.60f,.024f,.012f},white{.82f,.81f,.76f},pale{.95f,.95f,.93f};
    static constexpr float stands[3]={237,293,349};
    static constexpr float tower=392, tents=414, pitch=15;

    Mesh m;
    Batches parts;
    // Printed faces share one picture and are drawn last.
    std::vector<uint32_t> printed;
    // Paint on the road. It looks like the lines, without the dust that lies on painted steel and would smear the black squares.
    std::vector<uint32_t> marks;
    // Glasses of the floodlights.
    std::vector<uint32_t> bright;
    const Circuit *road=nullptr;
    std::vector<Entity> lamps;
    Scene *scene=nullptr;

    static Art sponsor(int k) {k=(k%8+8)%8; return {float(k%2*1024+3),float(k/2*256+3),float(k%2*1024+1021),float(k/2*256+253)};}
    static P mix(P a,P b,float t) {return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};}
    Frame at(float s,float offset=0) {
        const size_t i=std::min(size_t(std::upper_bound(road->arc.begin(),road->arc.end(),s)-road->arc.begin()),road->line.size())-1;
        const float t=(s-road->arc[i])/(road->arc[i+1]-road->arc[i]);
        P n=mix(road->right[i],road->right[(i+1)%road->line.size()],t);
        const float l=hypotf(n.x,n.z);
        return {m,mix(road->at(i,offset,0),road->at(i+1,offset,0),t),n.z/l,-n.x/l,&parts};
    }
    // Corners as the reader sees them: lower left, lower right, upper left, upper right.
    void print(P a,P b,P c,P d,Art art) {
        Circuit::quad(m,a,b,c,d,{1,1,1});
        auto uv=m.vertex_uvset_0.end()-4;
        uv[0]={art.x0/sheet,art.y1/sheet}; uv[1]={art.x1/sheet,art.y1/sheet};
        uv[2]={art.x0/sheet,art.y0/sheet}; uv[3]={art.x1/sheet,art.y0/sheet};
        printed.insert(printed.end(),m.indices.end()-6,m.indices.end());
        m.indices.resize(m.indices.size()-6);
    }
    // A board on a thin backing. way 1 is read from the +v side of the frame, -1 from the other.
    void board(const Frame &f,float u,float y,float v,float wide,float high,float way,Art art,bool legs=true) {
        f.box(u,y,v,wide+.06f,high+.06f,.05f,dark);
        const float half=wide/2*way,front=v+way*.036f;
        print(f.pt(u+half,y+.03f,front),f.pt(u-half,y+.03f,front),f.pt(u+half,y+.03f+high,front),f.pt(u-half,y+.03f+high,front),art);
        if(legs) for(float side:{-.36f,.36f}) {
            f.box(u+side*wide,-.7f,v-way*.07f,.07f,y+high+.6f,.07f,steel);
            Scenery::rod(f,{u+side*wide,y+high*.6f,v-way*.09f},{u+side*wide,-.1f,v-way*.95f},.022f,steel);
        }
    }
    // A square lattice girder. side and up span its cross-section, both starting at the given line.
    static void truss(const Frame &f,P a,P b,P side,P up,int bays) {
        auto add=[](P p,P q,float k=1) {return P{p.x+q.x*k,p.y+q.y*k,p.z+q.z*k};};
        const P edge[4]={{0,0,0},side,add(side,up),up};
        for(auto &e:edge) Scenery::rod(f,add(a,e),add(b,e),.045f,steel);
        for(int k=0;k<=bays;k++) {
            const P here=mix(a,b,float(k)/bays);
            for(int j=0;j<4;j++) Scenery::rod(f,add(here,edge[j]),add(here,edge[(j+1)%4]),.02f,steel);
            if(k==bays) break;
            const P next=mix(a,b,float(k+1)/bays);
            for(int j=0;j<4;j++) Scenery::rod(f,add(here,edge[(j+k)%4]),add(next,edge[(j+k+1)%4]),.02f,steel);
        }
    }
    void kerbs(const Track &track) {
        const int n=track.count();
        for(int side:{-1,1}) for(int i=0;i<n;i++) {
            const int bit=side<0?1:2;
            if(!(track.kerbs[i]&bit)) continue;
            // The ends sink into the road over four metres.
            auto rise=[&](int k) {
                float h=1;
                for(int d=0;d<4;d++) if(!(track.kerbs[track.wrap(k+d)]&bit) || !(track.kerbs[track.wrap(k-1-d)]&bit)) h=std::min(h,d/3.f);
                return h;
            };
            const float a=rise(i),b=rise(i+1);
            const P clean=i%2?P{.52f,.035f,.022f}:P{.70f,.69f,.64f};
            const float in=Track::slim,x[]={5.53f-in,5.72f-in,6.12f-in,6.33f-in,6.34f-in};
            constexpr float y[]={.024f,.036f,.036f,.020f,-.05f};
            for(int k=0;k<4;k++) {
                auto up=[&](int j,float h) {return j<4?.020f+(y[j]-.020f)*h:y[j];};
                // Wheels that cut the corner blacken the paint, unevenly from block to block.
                const float off=std::max(0.f,fabsf(side*(x[k]+x[k+1])*.5f-road->ideal[i])-.95f)/.75f,luck=fabsf(sinf(i*12.99f+k*78.23f+side)*4375.85f);
                const float left=1-.72f*road->rubber[i]*expf(-off*off)*(.45f+.55f*(luck-floorf(luck)));
                const P tone{clean.x*left,clean.y*left,clean.z*left};
                Circuit::coat(m,road->at(i,side*x[k],up(k,a)),road->at(i,side*x[k+1],up(k+1,a)),road->at(i+1,side*x[k],up(k,b)),road->at(i+1,side*x[k+1],up(k+1,b)),tone);
            }
        }
    }
    void grid(const Track &track) {
        auto patch=[&](float s0,float s1,float v0,float v1,P tone,float lift=.021f) {
            auto p=[&](float s,float v) {const auto q=track.place(s,v,lift); return P{q.x,q.y,q.z};};
            Circuit::coat(m,p(s0,v0),p(s0,v1),p(s1,v0),p(s1,v1),tone);
            marks.insert(marks.end(),m.indices.end()-6,m.indices.end());
            m.indices.resize(m.indices.size()-6);
        };
        // Chequered band across the road, three rows of half-metre squares.
        const float in=Track::slim;
        for(int j=0;j<3;j++) for(int k=0;k<21-int(4*in);k++)
            patch(track.start+.5f*j,track.start+.5f*(j+1),in-5.25f+.5f*k,in-4.75f+.5f*k,(j+k)%2?P{.80f,.79f,.73f}:P{.030f,.030f,.031f},.022f);
        for(int k=0;k<12;k++) {
            const float nose=track.start-7-8.f*k+2.95f,v=k%2?2.6f:-2.6f;
            patch(nose,nose+.14f,v-1.45f,v+1.45f,white);
            for(float edge:{-1.45f,1.33f}) patch(nose-1.1f,nose,v+edge,v+edge+.12f,white);
        }
    }
    void gantry(Scene &s,const Track &track) {
        Frame f=at(track.start);
        // Two lattice towers behind the barriers carry a box girder.
        for(float v:{-8.75f,8.95f}) {
            f.box(0,-1.2f,v+.45f,2.0f,1.35f,1.7f,pale,Scenery::Concrete);
            truss(f,{-.45f,.1f,v},{-.45f,7.9f,v},{.9f,0,0},{0,0,.9f},8);
        }
        truss(f,{-.45f,6.5f,-8.75f},{-.45f,6.5f,9.85f},{.9f,0,0},{0,1.3f,0},18);
        // Four lamps below the girder for the line and the first places of the grid.
        for(float v:{-6.f,-3.6f,4.6f,7.f}) floodlight(f,-.3f,6.28f,v,v<0?1.f:-1.f,.6f,.4f,.2f);
        for(float v:{-4.8f,5.8f}) Lighting::add(s,f.pt(-.3f,6.1f,v),f.pt(3.f,0,v*.5f),520,30,78,50,.40f);
        // Chequered flags over both towers, at the line itself.
        for(float v:{-8.3f,9.4f}) {
            const P top=f.pt(0,0,v);
            pole({m,top,f.x,f.z,&parts},7.85f,3.3f,2.7f,1.8f,Flags::checks);
        }
        // Read by the drivers on the grid, and from behind by those who have crossed the line.
        auto banner=[&](float u,float way,Art art) {
            f.box(u,6.32f,.3f,.06f,1.66f,17.2f,dark);
            const float front=u+way*.045f,left=way>0?-8.2f:8.8f,right=way>0?8.8f:-8.2f;
            print(f.pt(front,6.40f,left),f.pt(front,6.40f,right),f.pt(front,7.90f,left),f.pt(front,7.90f,right),art);
        };
        banner(.62f,1,{0,1026,2047,1182}); banner(-.62f,-1,{0,1186,2047,1342});
        for(int k=0;k<5;k++) {
            const float v=-1.6f+.8f*k;
            f.box(.62f,5.35f,v,.24f,.95f,.62f,{.02f,.021f,.023f});
            for(float y:{5.60f,6.05f}) {
                f.box(.80f,y+.17f,v,.22f,.04f,.44f,dark);
                disc(f,{.745f,y,v},.165f,{.045f,.008f,.006f});
            }
            Mesh lit;
            Frame g{lit,f.base,f.x,f.z};
            for(float y:{5.60f,6.05f}) disc(g,{.752f,y,v},.165f,{1,1,1});
            lamps.push_back(lamp(s,lit));
        }
        Scenery::rod(f,{.62f,6.3f,-1.6f},{.62f,6.3f,1.6f},.05f,steel);
    }
    // Round face looking upstream.
    static void disc(const Frame &f,P c,float r,P tone) {
        for(int k=0;k<14;k+=2) {
            auto rim=[&](int j) {const float a=j*.448799f; return f.pt(c.x,c.y+r*sinf(a),c.z+r*cosf(a));};
            Circuit::coat(f.m,f.pt(c.x,c.y,c.z),rim(k),rim(k+2),rim(k+1),tone);
        }
    }
    Entity lamp(Scene &s,Mesh &lit) {
        static Entity glow=0;
        if(!glow) {
            glow=s.Entity_CreateMaterial("Start lamp");
            auto &mat=*s.materials.GetComponent(glow);
            mat.SetBaseColor({.6f,.02f,.01f,1});
            mat.SetEmissiveColor({1,.012f,.004f,3});
            mat.SetDoubleSided(true);
        }
        lit.SetQuantizedPositionsDisabled(true);
        lit.SetDoubleSided(true);
        lit.subsets.resize(1);
        lit.subsets[0].indexCount=uint32_t(lit.indices.size());
        lit.subsets[0].materialID=glow;
        lit.CreateRenderData();
        auto mesh=s.Entity_CreateMesh("Start lamp");
        *s.meshes.GetComponent(mesh)=std::move(lit);
        auto id=s.Entity_CreateObject("Start lamp");
        auto &o=*s.objects.GetComponent(id);
        o.meshID=mesh;
        o.SetRenderable(false);
        o.SetCastShadow(false);
        return id;
    }
    // Concrete blocks with a wire fence. Boards hang on the side towards the road.
    void barrier(float from,float to,float v,bool fence) {
        int k=0;
        for(float s=from+2;s<to-1.9f;s+=4,k++) {
            Frame f=at(s,v);
            Scenery::sweep(f,-1.975f,1.975f,{{-.30f,-.45f},{-.30f,.085f},{-.285f,.10f},{-.165f,.33f},{-.115f,.86f},{-.095f,.885f},{.095f,.885f},{.115f,.86f},{.165f,.33f},{.285f,.10f},{.30f,.085f},{.30f,-.45f}},pale,Scenery::Concrete);
            // Lifting eyes, a steel tie to the next block and the notch for the fork.
            for(float u:{-1.2f,1.2f}) {
                for(float e:{-.05f,.05f}) Scenery::rod(f,{u+e,.87f,0},{u+e*.6f,.95f,0},.008f,steel);
                Scenery::rod(f,{u-.03f,.95f,0},{u+.03f,.95f,0},.008f,steel);
            }
            f.box(1.98f,.40f,0,.030f,.34f,.20f,steel);
            if(k%3!=2) board(f,0,.31f,-.205f,2.34f,.565f,-1,sponsor(k*5/3+k/9),false);
            if(!fence) continue;
            Scenery::rod(f,{-1.98f,.86f,.02f},{-1.98f,3.36f,.02f},.040f,steel);
            f.box(-1.98f,.885f,.02f,.18f,.02f,.18f,steel);
            Scenery::rod(f,{-1.98f,3.36f,.02f},{-1.98f,3.75f,-.42f},.034f,steel);
            for(int j=0;j<8;j++) Scenery::rod(f,{-1.98f,1.12f+.3f*j,.02f},{1.98f,1.12f+.3f*j,.02f},.008f,steel);
            for(int j=1;j<8;j++) Scenery::rod(f,{-1.98f+.495f*j,.9f,.02f},{-1.98f+.495f*j,3.24f,.02f},.005f,steel);
        }
    }
    // A flat LED floodlight on a bracket. It leans so that its glass looks down and to the side given by way.
    void floodlight(const Frame &f,float u,float y,float v,float way,float wide=.72f,float deep=.46f,float lean=.42f) {
        const float c=cosf(lean),s=sinf(lean);
        // Along the depth of the housing and out of its back.
        auto p=[&](float a,float b,float h) {return f.pt(u+a*wide/2,y+(b*deep/2*s+h*c),v+way*(b*deep/2*c-h*s));};
        const P body{.10f,.105f,.11f};
        constexpr float top=.10f;
        f.panel(p(-1,-1,top),p(1,-1,top),p(-1,1,top),p(1,1,top),body);
        for(float e:{-1.f,1.f}) {
            f.panel(p(e,-1,0),p(e,1,0),p(e,-1,top),p(e,1,top),body);
            f.panel(p(-1,e,0),p(1,e,0),p(-1,e,top),p(1,e,top),body);
        }
        for(int k=0;k<5;k++) {
            const float a=-.8f+.4f*k;
            f.panel(p(a,-.8f,top),p(a,.8f,top),p(a,-.7f,top+.05f),p(a,.7f,top+.05f),steel);
        }
        Circuit::quad(m,p(-1,-1,0),p(1,-1,0),p(-1,1,0),p(1,1,0),{1,1,1});
        bright.insert(bright.end(),m.indices.end()-6,m.indices.end());
        m.indices.resize(m.indices.size()-6);
    }
    // Floodlights around the whole circuit. Tools/lamps.py has found their places.
    void masts() {
        float cone[3];
        for(auto &r:Lighting::read(cone)) {
            Frame f=at(r.s,r.side);
            if(r.kind==Lighting::Bridge) {floodlight(f,0,6.02f,-1.62f,-1,.42f,.86f,.12f); continue;}
            const float in=r.side>0?-1.f:1.f,foot=r.foot.y-f.base.y,top=r.head.y-f.base.y,reach=hypotf(r.head.x-r.foot.x,r.head.z-r.foot.z)*in;
            f.box(0,foot-.9f,0,.62f,1.12f,.62f,pale,Scenery::Concrete);
            f.box(0,foot+.2f,0,.36f,.05f,.36f,steel);
            const float tall=top-.35f-foot;
            for(int k=0;k<3;k++) Scenery::rod(f,{0,foot+.2f+(tall-.2f)*k/3,0},{0,foot+.2f+(tall-.2f)*(k+1)/3,0},.090f-.016f*k,steel);
            f.box(0,foot+1.05f,in*.085f,.13f,.42f,.05f,dark);
            // A bowed arm carries the cross-bar with two lamps.
            Scenery::rod(f,{0,foot+tall-.05f,0},{0,top+.10f,reach*.45f},.050f,steel);
            Scenery::rod(f,{0,top+.10f,reach*.45f},{0,top+.18f,reach},.045f,steel);
            f.box(0,top+.14f,reach,1.75f,.07f,.07f,steel);
            for(float u:{-.47f,.47f}) floodlight(f,u,top,reach+in*.04f,in);
        }
    }
    void stand(float s,int number) {
        Frame f=at(s);
        constexpr float half=25,first=12.2f,run=.84f,rise=.42f,base=1.1f;
        constexpr int rows=13;
        const float back=first+run*rows,top=base+rise*rows;
        const P sheet=number%2?P{.40f,.43f,.46f}:P{.10f,.20f,.36f};
        // Front wall, walkway and railing.
        f.box(0,-1,11.75f,2*half,2.1f,.3f,pale,Scenery::Concrete);
        f.box(0,base-.14f,12.05f,2*half,.14f,.3f,pale,Scenery::Concrete);
        for(int k=0;k<=25;k++) f.box(-half+2.f*k,base,11.72f,.05f,1.02f,.05f,steel);
        for(float y:{.35f,.68f,1.02f}) Scenery::rod(f,{-half,base+y,11.72f},{half,base+y,11.72f},y>1?.03f:.014f,steel);
        for(int k=0;k<10;k++) if(k%5!=4) board(f,-half+2.7f+5.05f*k,.02f,11.58f,3.8f,.95f,-1,sponsor(k+number*3),false);
        for(int r=0;r<rows;r++) {
            const float y=base+rise*r,v=first+run*r;
            // Tread and riser run the whole length, laid out in metres.
            const P a=f.pt(-half,y,v),b=f.pt(half,y,v),c=f.pt(-half,y,v+run),d=f.pt(half,y,v+run);
            Scenery::lay(m,parts,Scenery::Concrete,a,b,c,d,0,2*half,0,2*half,v,v,v+run,v+run,{.96f,.96f,.96f});
            if(r) Scenery::lay(m,parts,Scenery::Concrete,f.pt(-half,y-rise,v),f.pt(half,y-rise,v),a,b,0,2*half,0,2*half,y-rise,y-rise,y,y,{.96f,.96f,.96f});
            // Beams on brackets carry the seat shells between the aisles. crowd() sets those.
            for(int block=0;block<4;block++) {
                const float u=-half+6.25f+12.5f*block;
                for(float w:{.50f,.62f}) Scenery::rod(f,{u-5.45f,y+.385f,v+w},{u+5.45f,y+.385f,v+w},.022f,steel);
                for(int k=0;k<8;k++) {
                    const float q=u-5.2f+1.486f*k;
                    f.box(q,y+.32f,v+.60f,.05f,.05f,.34f,steel);
                    f.box(q,y+.14f,v+.80f,.05f,.23f,.05f,steel);
                }
            }
            for(float u:{-12.5f,0.f,12.5f}) f.box(u,y,v+.21f,1.1f,.21f,.42f,pale,Scenery::Concrete);
            for(float side:{-half,half}) f.panel(f.pt(side,-1,v),f.pt(side,-1,v+run),f.pt(side,y+.9f,v),f.pt(side,y+.9f+rise,v+run),sheet,Scenery::Metal);
        }
        // Back wall, columns and a roof that rises towards the road.
        f.panel(f.pt(-half,-1,back),f.pt(half,-1,back),f.pt(-half,top+1.2f,back),f.pt(half,top+1.2f,back),sheet,Scenery::Metal);
        auto roof=[&](float v) {return 11.1f-.105f*(v-11.2f);};
        for(int k=0;k<=6;k++) {
            const float u=-half+.3f+(2*half-.6f)*k/6;
            f.box(u,-1,back+.25f,.26f,roof(back)+.85f,.26f,steel);
            truss(f,{u-.16f,roof(back)-.75f,back+.2f},{u-.16f,roof(11.4f)-.55f,11.4f},{.32f,0,0},{0,.42f,0},9);
            Scenery::rod(f,{u,top+.9f,back+.1f},{u,roof(16.5f)-.7f,16.5f},.055f,steel);
        }
        for(float lift:{0.f,-.10f}) f.panel(f.pt(-half-.8f,roof(back+1)+lift,back+1),f.pt(half+.8f,roof(back+1)+lift,back+1),f.pt(-half-.8f,roof(11)+lift,11),f.pt(half+.8f,roof(11)+lift,11),{.44f,.46f,.48f},Scenery::Metal);
        // Lamps below the roof, for the seats and the front of the stand.
        for(int k=0;k<6;k++) floodlight(f,-half+4.2f+8.32f*k,roof(13.4f)-.62f,13.4f,1,1.1f,.30f,.55f);
        for(float u:{-16.6f,0.f,16.6f}) Lighting::add(*scene,f.pt(u,roof(13.4f)-.9f,13.4f),f.pt(u,base+rise*5,first+run*5),330,24,78,48,.32f);
        for(int k=0;k<12;k++) board(f,-half+2.1f+4.17f*k,roof(11)-.55f,10.96f,4.08f,1.0f,-1,k%4==1?sponsor(6):k%4==3?sponsor(7):sponsor(number+k/2),false);
    }
    // Shirts and caps of people who follow no team.
    static constexpr P casual[]={{.62f,.05f,.04f},{.05f,.13f,.42f},{.92f,.90f,.86f},{.06f,.065f,.075f},{.80f,.50f,.07f},{.06f,.32f,.20f},{.40f,.43f,.47f},{.60f,.24f,.07f},{.26f,.48f,.66f},{.80f,.76f,.60f},{.36f,.09f,.20f},{.30f,.33f,.20f}};
    // One moulded seat shell of the row, seen from the front: pan, back and rolled rim.
    static Entity bench(Scene &s,const std::string &name) {
        static std::map<std::string,Entity> made;
        auto &id=made[name];
        if(id) return id;
        static constexpr float v[]={-.215f,-.190f,-.165f,-.03f,.085f,.150f,.195f,.225f,.240f,.262f,.268f},y[]={-.055f,-.012f,.004f,-.008f,.000f,.030f,.110f,.240f,.330f,.334f,.310f};
        static constexpr float x[]={-.225f,-.214f,-.150f,.0f,.150f,.214f,.225f},lift[]={.004f,.026f,.004f,-.004f,.004f,.026f,.004f};
        constexpr int rows=11,cols=7;
        Mesh m;
        for(int k=0;k<21;k++) {
            auto at=[&](int i,int j) {
                // Below the back the raised edge points up, on the back it points forward.
                const float t=std::clamp((i-3)/3.f,0.f,1.f),narrow=1-.10f*std::max(0,i-6)/4;
                return P{-5.2f+.52f*k+x[j]*narrow,y[i]+lift[j]*(1-t),v[i]-lift[j]*t};
            };
            const uint32_t first=uint32_t(m.vertex_positions.size());
            for(int i=0;i<rows;i++) for(int j=0;j<cols;j++) {
                const P a=at(std::max(i-1,0),j),b=at(std::min(i+1,rows-1),j),c=at(i,std::max(j-1,0)),d=at(i,std::min(j+1,cols-1));
                P n;
                XMStoreFloat3(&n,XMVector3Normalize(XMVector3Cross(XMLoadFloat3(&b)-XMLoadFloat3(&a),XMLoadFloat3(&d)-XMLoadFloat3(&c))));
                m.vertex_positions.push_back(at(i,j));
                m.vertex_normals.push_back(n);
                m.vertex_uvset_0.push_back({(x[j]+.52f*k)/1.2f,(v[i]+y[i])/1.2f});
            }
            for(int i=0;i+1<rows;i++) for(int j=0;j+1<cols;j++) {
                const uint32_t q=first+i*cols+j;
                m.indices.insert(m.indices.end(),{q,q+1,q+cols,q+cols,q+1,q+cols+1});
            }
        }
        const auto mat=s.Entity_CreateMaterial("Seat shells");
        auto &look=*s.materials.GetComponent(mat);
        Circuit::map(look,wi::scene::MaterialComponent::BASECOLORMAP,"Paint_Diffuse.jpg");
        look.SetBaseColor({2,2,2,1});
        look.SetRoughness(.46f);
        look.SetReflectance(.035f);
        look.SetDoubleSided(true);
        Scenery::shaded.push_back(mat);
        m.SetDoubleSided(true);
        m.subsets.resize(1);
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        m.subsets[0].materialID=mat;
        thin(m);
        id=s.Entity_CreateMesh(name);
        auto &out=*s.meshes.GetComponent(id);
        out=std::move(m);
        out.CreateRenderData();
        return id;
    }
    void crowd(Scene &s,int number) {
        const Frame f=at(stands[number]);
        uint32_t seed=77u+number*991u;
        auto random=[&] {seed=seed*1664525u+1013904223u; return float(seed>>8)/16777216.f;};
        const Entity shells=bench(s,"Seat row");
        std::string last[3];
        for(int r=0;r<13;r++) for(int block=0;block<4;block++) {
            const float middle=-25+6.25f+12.5f*block;
            // The seats have the colours of the blocks.
            const auto row=s.Entity_CreateObject("Seats");
            auto &tr=*s.transforms.GetComponent(row);
            tr.RotateRollPitchYaw(P{0,f.yaw(0,1),0});
            tr.Translate(f.pt(middle,1.1f+.42f*r+.43f,12.2f+.84f*r+.55f));
            auto &o=*s.objects.GetComponent(row);
            o.meshID=shells;
            o.color=(block+number)%2?XMFLOAT4{.07f,.22f,.46f,1}:XMFLOAT4{.72f,.71f,.67f,1};
            o.cascadeMask=1;
            // Fuller in the middle rows, with gaps where groups have left.
            const float full=.80f-.04f*std::abs(r-6)-.10f*(block==0 || block==3);
            // Neighbours often came together and support one team.
            int team=int(random()*Garage::teams);
            for(int k=0;k<21;k++) {
                if(random()<.24f) team=int(random()*Garage::teams);
                if(random()>full) continue;
                const bool up=random()<.12f;
                const float q=random();
                const char *pose=up?(q<.6f?"jubilee":"salute"):q<.38f?"rest":q<.68f?"watch":q<.84f?"fold":q<.94f?"clap":"shout";
                auto &people=Kit::cast[pose];
                if(people.empty()) throw std::runtime_error("No people in Serein/Kit.bin");
                std::string who;
                for(int n=0;n<6;n++) {
                    who=people[size_t(random()*people.size())%people.size()];
                    if(who!=last[0] && who!=last[1] && who!=last[2]) break;
                }
                last[2]=last[1]; last[1]=last[0]; last[0]=who;
                P tone=random()<.42f?Garage::liveries[team].paint:casual[size_t(random()*12)%12];
                const float wash=.75f+.35f*random();
                tone={std::clamp(tone.x*wash,.03f,1.f),std::clamp(tone.y*wash,.03f,1.f),std::clamp(tone.z*wash,.03f,1.f)};
                const P place=f.pt(middle-5.2f+.52f*k+.05f*(random()-.5f),1.1f+.42f*r+(up?.012f:.435f),12.2f+.84f*r+(up?.24f:.53f));
                // Everyone looks up the road to the cars that come.
                const auto id=Kit::put(s,who+"-"+pose,place,f.yaw(.30f+.5f*(random()-.5f),-1),who=="tim"?1.f:.95f+.10f*random(),tone,430+450*random(),"Crowd");
                s.objects.GetComponent(id)->SetCastShadow(false);
            }
        }
    }
    // A stack of slicks on their rims.
    static void tyres(const Frame &f,float u,float y,float v,int count) {
        constexpr P rubber{.024f,.024f,.025f},alloy{.30f,.31f,.32f};
        for(int k=0;k<count;k++) {
            const float low=y+.372f*k,du=.018f*((k*7)%3-1),dv=.018f*((k*5)%3-1);
            Scenery::lathe(f,u+du,v+dv,{{.225f,low+.02f},{.262f,low+.004f},{.315f,low+.002f},{.343f,low+.018f},{.357f,low+.050f},{.360f,low+.10f},{.360f,low+.265f},{.357f,low+.315f},{.343f,low+.347f},{.315f,low+.363f},{.262f,low+.361f},{.232f,low+.345f}},rubber,Scenery::Plain,28);
            // Painted ring that names the compound.
            Scenery::lathe(f,u+du,v+dv,{{.312f,low+.3645f},{.288f,low+.3650f}},{.62f,.42f,.03f},Scenery::Plain,28);
            // Rim, dished centre and hub.
            Scenery::lathe(f,u+du,v+dv,{{.236f,low+.352f},{.228f,low+.358f},{.218f,low+.350f},{.205f,low+.255f},{.075f,low+.235f},{.062f,low+.275f},{.034f,low+.278f},{.030f,low+.24f},{0,low+.24f}},alloy,Scenery::Plain,20);
            for(int j=0;j<10;j++) {
                const float a=.6283185f*j;
                Scenery::rod(f,{u+du+.07f*cosf(a),low+.262f,v+dv+.07f*sinf(a)},{u+du+.212f*cosf(a+.12f),low+.325f,v+dv+.212f*sinf(a+.12f)},.013f,alloy);
            }
        }
    }
    // One canopy per team with its tools, tyres and three mechanics.
    void tent(Scene &s,int team) {
        const float where=tents+pitch*team;
        Frame f=at(where,12.4f);
        const auto &look=Garage::liveries[team];
        const P roof{std::min(1.f,look.paint.x*1.1f+.01f),std::min(1.f,look.paint.y*1.1f+.01f),std::min(1.f,look.paint.z*1.1f+.01f)};
        f.box(0,-.6f,0,8.6f,.62f,5.6f,{1,1,1},Scenery::Paving);
        for(float u:{-4.f,4.f}) for(float v:{-2.5f,2.5f}) {
            f.box(u,0,v,.10f,2.75f,.10f,pale);
            f.box(u,.02f,v,.46f,.12f,.46f,pale,Scenery::Concrete);
        }
        // Four sides sag a little between the ridge and the eaves, with a scalloped valance below.
        for(int side=0;side<4;side++) {
            const float c[]={1,0,-1,0},n[]={0,1,0,-1};
            const float wide=side%2?2.75f:4.25f,deep=side%2?4.25f:2.75f;
            auto q=[&](float across,float out,float y) {return f.pt(out*deep*n[side]+across*c[side],y,out*deep*c[side]-across*n[side]);};
            for(int k=0;k<4;k++) {
                const float a=1-k*.25f,b=1-(k+1)*.25f;
                auto y=[](float t) {return 2.72f+1.35f*(1-t)-.22f*sinf(3.14159f*t);};
                f.panel(q(-wide*a,a,y(a)),q(wide*a,a,y(a)),q(-wide*b,b,y(b)),q(wide*b,b,y(b)),roof,Scenery::Canvas);
            }
            for(int k=0;k<8;k++) {
                const float a=-wide+2*wide*k/8,b=-wide+2*wide*(k+1)/8;
                f.panel(q(a+.05f,1,2.40f),q(b-.05f,1,2.40f),q(a,1,2.73f),q(b,1,2.73f),k%2?look.accent:roof,Scenery::Canvas);
            }
        }
        board(f,0,.5f,2.45f,5.6f,1.4f,-1,sponsor(team),false);
        // The frame of the canopy: eaves, hips and a mast to the ridge.
        for(float v:{-2.62f,2.62f}) Scenery::rod(f,{-4.1f,2.66f,v},{4.1f,2.66f,v},.022f,pale);
        for(float u:{-4.1f,4.1f}) {
            Scenery::rod(f,{u,2.66f,-2.62f},{u,2.66f,2.62f},.022f,pale);
            for(float v:{-2.62f,2.62f}) Scenery::rod(f,{u,2.66f,v},{0,3.94f,0},.018f,pale);
        }
        // A bar of light below the ridge.
        Scenery::rod(f,{-2.f,3.05f,0},{2.f,3.05f,0},.03f,steel);
        for(float u:{-1.9f,1.9f}) Scenery::rod(f,{u,3.05f,0},{u*.9f,3.34f,0},.008f,steel);
        floodlight(f,0,2.92f,0,1,2.4f,.16f,0);
        Lighting::add(s,f.pt(0,2.7f,0),f.pt(0,0,0),62,12,80,60,.16f);
        // Workbench: steel legs, wooden top, drawers in the colour of the team.
        for(float u:{2.05f,3.75f}) for(float v:{1.32f,1.90f}) f.box(u,.02f,v,.06f,.82f,.06f,steel);
        f.box(2.9f,.84f,1.61f,1.86f,.05f,.74f,{1,1,1},Scenery::Timber);
        f.box(2.9f,.22f,1.61f,1.70f,.03f,.60f,steel);
        for(int k=0;k<3;k++) {
            f.box(3.42f,.86f-.20f*(k+1),1.60f,.60f,.17f,.58f,look.accent);
            Scenery::rod(f,{3.27f,.80f-.20f*k,1.29f},{3.57f,.80f-.20f*k,1.29f},.009f,pale);
        }
        f.prop("classic_laptop",{2.55f,.892f,1.62f},.15f,-1,.72f);
        f.prop("metal_tool_chest",{3.42f,.892f,1.66f},-.1f,-1,.62f);
        f.prop("tool_cart",{-3.05f,.02f,1.55f},.08f,-1);
        f.prop(team%2?"plastic_crate_01":"cardboard_box_01",{2.35f,.255f,1.6f},1,.2f);
        f.prop("metal_jerrycan",{-2.12f,.02f,1.95f},.2f,-1);
        if(team%3!=1) f.prop("metal_jerrycan",{-1.92f,.02f,1.72f},-.7f,-1);
        f.prop("korean_fire_extinguisher_01",{-3.72f,.02f,-2.2f},-.3f,-1,.9f);
        if(team%2) f.prop("hand_truck",{3.55f,.02f,-.65f},-1,.3f);
        else f.prop("steel_frame_shelves_01",{3.72f,.02f,-.1f},-1,0,.82f);
        f.prop("plastic_monobloc_chair_01",{-2.9f,.02f,-.55f+.2f*(team%3)},.9f,-.6f);
        if(team%3) f.prop("plastic_monobloc_chair_01",{-3.35f,.02f,.35f},1,.25f);
        f.prop("portable_generator",{-3.4f,.0f,3.45f},.1f,1);
        f.prop(team%2?"wooden_crate_01":"plastic_crate_01",{1.4f,.02f,2.05f},.1f,-1);
        // An air hose from the generator to the stacks.
        const P hose[]={{-3.1f,.05f,3.2f},{-2.4f,.04f,2.95f},{-1.75f,.05f,2.6f},{-1.70f,.05f,1.0f},{-1.2f,.045f,.55f},{-.45f,.045f,.62f},{.10f,.045f,.25f}};
        for(int k=0;k<6;k++) for(int j=0;j<5;j++) {
            auto bend=[&](float t) {
                const P &a=hose[std::max(k-1,0)],&b=hose[k],&c=hose[k+1],&d=hose[std::min(k+2,6)];
                auto one=[&](float a,float b,float c,float d) {return .5f*(2*b+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t*t*t);};
                return P{one(a.x,b.x,c.x,d.x),one(a.y,b.y,c.y,d.y),one(a.z,b.z,c.z,d.z)};
            };
            Scenery::rod(f,bend(j*.2f),bend(j*.2f+.2f),.012f,red);
        }
        for(int k=0;k<3;k++) tyres(f,-1.3f+.85f*k,.02f,1.5f,2+(k+team)%3);
        // Three of the crew. One works at the bench, the others watch the road or talk.
        auto crew=[&](int k,const char *pose,P at,float u,float v) {
            auto &people=Kit::cast[pose];
            const auto who=people.at(size_t(team+k)%people.size());
            P tone=look.paint;
            tone={std::clamp(tone.x,.03f,1.f),std::clamp(tone.y,.03f,1.f),std::clamp(tone.z,.03f,1.f)};
            Kit::put(s,who+"-"+pose,f.pt(at.x,at.y,at.z),f.yaw(u,v),1,tone,420);
        };
        crew(0,"work",{2.75f,.02f,.98f},-.1f,1);
        crew(1,team%2?"stand":"hips",{-1.9f+.3f*(team%3),.02f,-1.35f},.45f,-1);
        crew(0,team%2?"hips":"stand",{1.0f+.3f*(team%3),.02f,-1.75f},.6f,-.8f);
    }
    // Race control: rendered ground floor, steel cladding above it and a glazed room with a gallery on top.
    void control() {
        using S=Scenery;
        const Frame f=at(tower,15.4f),g=S::turned(f);
        constexpr float half=4.8f,deep=3.f;
        const P frame{.055f,.06f,.066f},sheet{.50f,.53f,.55f};
        f.box(0,-1.2f,0,10,1.5f,6.4f,pale,S::Concrete);
        for(int floor=0;floor<2;floor++) {
            const float y=.3f+3.1f*floor;
            std::vector<S::Hole> road_,back,ends[2];
            for(int k=0;k<4;k++) {
                if(!floor && !k) {road_.push_back({-3.3f,y,2.5f,2.45f,.18f}); continue;}
                road_.push_back({-3.5f+2.33f*k+(floor?0:.12f),y+.85f,1.9f,1.55f,.18f});
            }
            for(float u:{-2.4f,.2f,2.8f}) back.push_back({u,y+.95f,1.5f,1.2f,.18f});
            for(int e=0;e<2;e++) for(float v:{-1.5f,1.5f}) ends[e].push_back({v,y+.85f,1.7f,1.55f,.18f});
            const auto skin=floor?S::Metal:S::Render;
            const P tone=floor?sheet:P{.90f,.88f,.82f};
            if(floor) {
                // Ribbed sheet runs upright, so it is laid as strips between the openings.
                auto ribbed=[&](const Frame &h,float wide,float v,float way,const std::vector<S::Hole> &holes) {
                    std::vector<float> cuts{y,y+3.1f};
                    for(auto &q:holes) for(float c:{q.y,q.y+q.h}) cuts.push_back(c);
                    std::sort(cuts.begin(),cuts.end());
                    for(size_t i=0;i+1<cuts.size();i++) if(cuts[i+1]-cuts[i]>.01f) for(auto [a,b]:S::solidParts(-wide,wide,cuts[i],cuts[i+1],holes))
                        S::face(h,{a,cuts[i],v},{b,cuts[i],v},{a,cuts[i+1],v},{b,cuts[i+1],v},{0,0,way},{0,0,way},tone,S::Metal);
                    for(auto &q:holes) S::wall(h,0,0,0,0,v,way,{q},frame,S::Render);
                };
                ribbed(f,half,-deep,-1,road_); ribbed(f,half,deep,1,back);
                for(int e=0;e<2;e++) ribbed(g,deep,e?-half:half,e?-1.f:1.f,ends[e]);
            } else {
                S::wall(f,-half,half,y,y+3.1f,-deep,-1,road_,tone,skin); S::wall(f,-half,half,y,y+3.1f,deep,1,back,tone,skin);
                for(int e=0;e<2;e++) S::wall(g,-deep,deep,y,y+3.1f,e?-half:half,e?-1.f:1.f,ends[e],tone,skin);
            }
            for(auto &q:road_) if(floor || q.u>-3) S::window(f,q.u,q.y,-deep,-1,q.w,q.h,2,frame,false,.15f);
            for(auto &q:back) S::window(f,q.u,q.y,deep,1,q.w,q.h,2,frame,false,.15f);
            for(int e=0;e<2;e++) for(auto &q:ends[e]) S::window(g,q.u,q.y,e?-half:half,e?-1.f:1.f,q.w,q.h,2,frame,false,.15f);
            // Slab between the floors with a steel edge, and corner posts.
            f.box(0,y+2.94f,0,10.0f,.24f,6.4f,pale,S::Concrete);
            for(float a:{-1.f,1.f}) for(float b:{-1.f,1.f}) f.box(a*(half+.015f),y,b*(deep+.015f),.16f,2.95f,.16f,floor?frame:P{.80f,.78f,.72f},floor?S::Plain:S::Concrete);
        }
        // Roller door of the medical car.
        for(int j=0;j<20;j++) {
            const float y=.32f+j*.122f;
            S::face(f,{-4.55f,y,-2.84f},{-2.05f,y,-2.84f},{-4.55f,y+.060f,-2.865f},{-2.05f,y+.060f,-2.865f},{0,-.5f,-1},{0,0,-1},{.62f,.63f,.62f},S::Plain);
            S::face(f,{-4.55f,y+.060f,-2.865f},{-2.05f,y+.060f,-2.865f},{-4.55f,y+.122f,-2.84f},{-2.05f,y+.122f,-2.84f},{0,0,-1},{0,.5f,-1},{.62f,.63f,.62f},S::Plain);
        }
        f.box(-3.3f,.30f,-2.87f,2.5f,.10f,.05f,red);
        // The upper room: panes from desk height to the ceiling that lean out, so they do not mirror the lamps inside.
        const float y=6.5f;
        auto lean=[&](float t) {return .10f+.42f*t;};
        for(float side:{-1.f,1.f}) {
            for(int k=0;k<6;k++) {
                const float a=-half+1.6f*k,b=a+1.6f;
                auto p=[&](float u,float t) {const float w=u/half; return P{w*(half+lean(t)),y+.82f+1.98f*t,side*(deep+lean(t))};};
                const P q[4]={p(a,0),p(b,0),p(a,1),p(b,1)};
                glazing(f,q[side<0?0:1],q[side<0?1:0],q[side<0?2:3],q[side<0?3:2],1.6f,2.04f,k+(side>0?6:0));
                S::rod(f,p(a,0),p(a,1),.042f,frame);
                if(k==5) S::rod(f,p(b,0),p(b,1),.055f,frame);
            }
            for(int k=0;k<4;k++) {
                const float a=-deep+1.5f*k,b=a+1.5f;
                auto p=[&](float v,float t) {const float w=v/deep; return P{side*(half+lean(t)),y+.82f+1.98f*t,w*(deep+lean(t))};};
                const P q[4]={p(a,0),p(b,0),p(a,1),p(b,1)};
                glazing(f,q[side>0?0:1],q[side>0?1:0],q[side>0?2:3],q[side>0?3:2],1.5f,2.04f,k+(side>0?16:12));
                if(k) S::rod(f,p(a,0),p(a,1),.042f,frame);
            }
            f.box(0,y,side*(deep+.03f),2*half+.24f,.84f,.12f,sheet,S::Metal);
            g.box(0,y,side*(half+.03f),2*deep+.24f,.84f,.12f,sheet,S::Metal);
            S::rod(f,{-half-.1f,y+.83f,side*(deep+.1f)},{half+.1f,y+.83f,side*(deep+.1f)},.045f,frame);
            S::rod(f,{side*(half+.1f),y+.83f,-deep-.1f},{side*(half+.1f),y+.83f,deep+.1f},.045f,frame);
        }
        // Gallery of steel grating around the front, on brackets.
        for(int k=0;k<=6;k++) {
            const float u=-4.8f+1.6f*k;
            S::beam(f,{u,y-.10f,-3.0f},{u,y-.10f,-4.55f},{.04f,0,0},{0,.07f,0},steel,S::Plain);
            S::rod(f,{u,y-1.0f,-3.05f},{u,y-.15f,-4.3f},.030f,steel);
            S::rod(f,{u,y-.05f,-4.5f},{u,y+1.08f,-4.5f},.024f,steel);
        }
        for(int k=0;k<33;k++) f.box(-4.8f+.3f*k,y-.035f,-3.84f,.022f,.035f,1.36f,steel);
        for(int k=0;k<8;k++) f.box(0,y-.030f,-3.2f-.18f*k,9.7f,.028f,.010f,steel);
        for(float q:{.36f,.72f,1.08f}) {
            S::rod(f,{-4.8f,y+q,-4.5f},{4.8f,y+q,-4.5f},q>1?.024f:.012f,steel);
            for(float u:{-4.8f,4.8f}) S::rod(f,{u,y+q,-4.5f},{u,y+q,-3.2f},q>1?.024f:.012f,steel);
        }
        // Roof with a wide edge, its railing, and everything that stands on such roofs.
        const float top=9.52f;
        f.box(0,top-.22f,0,11.3f,.30f,7.7f,{.70f,.71f,.70f},S::Metal);
        f.box(0,top+.08f,0,10.9f,.05f,7.3f,{1,1,1},S::Gravel);
        for(float e:{-1.f,1.f}) {
            f.box(0,top-.22f,e*3.86f,11.4f,.42f,.06f,frame);
            f.box(e*5.66f,top-.22f,0,.06f,.42f,7.7f,frame);
            for(float q:{.45f,.78f,1.10f}) {
                S::rod(f,{-5.5f,top+q,e*3.7f},{5.5f,top+q,e*3.7f},q>1?.022f:.012f,steel);
                S::rod(f,{e*5.5f,top+q,-3.7f},{e*5.5f,top+q,3.7f},q>1?.022f:.012f,steel);
            }
            for(int k=0;k<=8;k++) S::rod(f,{-5.5f+1.375f*k,top+.1f,e*3.7f},{-5.5f+1.375f*k,top+1.10f,e*3.7f},.022f,steel);
            for(float v:{-1.2f,1.2f}) S::rod(f,{e*5.5f,top+.1f,v},{e*5.5f,top+1.10f,v},.022f,steel);
        }
        f.prop("exterior_aircon_unit",{2.2f,top+.46f,1.5f},0,-1,1.1f); f.prop("exterior_aircon_unit",{3.5f,top+.46f,1.5f},0,-1,1.1f);
        f.prop("utility_box_02",{-1.4f,top+.12f,2.3f},0,-1);
        for(float u:{-4.6f,4.6f}) f.prop("security_camera_01",{u,6.02f,-3.25f},u>0?.6f:-.6f,-1);
        f.prop("industrial_wall_lamp",{-1.72f,2.62f,-3.03f},0,-1);
        f.prop("metal_trash_can",{4.4f,.30f,-3.55f},0,-1);
        truss(f,{-3.6f,top+.1f,1.6f},{-3.6f,top+6.1f,1.6f},{.34f,0,0},{0,0,.34f},9);
        for(int k=0;k<4;k++) S::rod(f,{-4.1f,top+3.0f+.7f*k,1.77f},{-2.75f,top+3.0f+.7f*k,1.77f},.016f,steel);
        for(int k=0;k<3;k++) S::rod(f,{-3.6f+.17f*k,top+6.1f,1.77f},{-3.6f+.17f*k,top+7.2f+.4f*k,1.77f},.010f,white);
        // A dish that looks up over the lake.
        {
            const P c{.6f,top+1.15f,2.4f},axis=S::unit({.25f,.55f,-.8f}),s=S::unit(S::cross({0,1,0},axis)),t=S::cross(axis,s);
            auto dish=[&](int k,float r) {const float a=.3926991f*k; return S::sum(S::sum(S::sum(c,s,r*cosf(a)),t,r*sinf(a)),axis,.42f*r*r);};
            for(int k=0;k<16;k++) for(int q=0;q<3;q++) {
                const float r0=.2f*q+.001f,r1=.2f*(q+1);
                S::face(f,dish(k,r0),dish(k+1,r0),dish(k,r1),dish(k+1,r1),axis,axis,white,S::Plain);
            }
            S::rod(f,{c.x,top+.1f,c.z},{c.x,c.y,c.z},.04f,steel);
            for(int k=0;k<3;k++) S::rod(f,dish(k*5,.55f),S::sum(c,axis,.62f),.010f,steel);
            S::lathe(f,S::sum(c,axis,.62f).x,S::sum(c,axis,.62f).z,{{0,c.y+axis.y*.62f-.05f},{.045f,c.y+axis.y*.62f-.03f},{.045f,c.y+axis.y*.62f+.04f},{0,c.y+axis.y*.62f+.05f}},dark,S::Plain,10);
        }
        board(f,0,top+.18f,-3.95f,8,1.0f,-1,{3,1474,1021,1598},false);
        for(float u:{-3.5f,0.f,3.5f}) S::rod(f,{u,top+.7f,-3.92f},{u,top+.1f,-3.2f},.025f,steel);
        // Outside stair to the second floor, on the side away from the stands.
        const float x=-half-1.05f;
        for(int k=0;k<17;k++) f.box(x,.30f+.182f*(k+1)-.03f,2.7f-.27f*k,.95f,.035f,.26f,steel);
        for(float e:{-.50f,.50f}) {
            S::beam(f,{x+e,.36f,2.95f},{x+e,3.36f,-1.75f},{.018f,0,0},{0,.10f,.05f},steel,S::Plain);
            for(int k=0;k<6;k++) {
                const float t=k/5.f;
                S::rod(f,{x+e,.42f+3.f*t,2.85f-4.45f*t},{x+e,1.42f+3.f*t,2.85f-4.45f*t},.018f,steel);
            }
            S::rod(f,{x+e,1.42f,2.85f},{x+e,4.42f,-1.6f},.022f,steel);
            S::rod(f,{x+e,.92f,2.85f},{x+e,3.92f,-1.6f},.012f,steel);
        }
        f.box(x,3.36f,-2.3f,1.1f,.05f,1.2f,steel);
        for(float v:{-1.8f,-2.85f}) for(float e:{-.5f,.5f}) S::rod(f,{x+e,-.4f,v},{x+e,3.36f,v},.045f,steel);
        S::rod(f,{x-.5f,4.42f,-1.6f},{x-.5f,4.42f,-2.88f},.022f,steel); S::rod(f,{x-.5f,4.42f,-2.88f},{x+.5f,4.42f,-2.88f},.022f,steel);
        S::door(f,3.9f,.3f,deep,1,1.1f,2.2f,false);
    }
    // One leaning pane, drawn like Carpentry::pane(). The corners are given as seen from outside.
    void glazing(const Frame &f,P a,P b,P c,P d,float wide,float high,int k) {
        auto w=[&](P p) {return f.pt(p.x,p.y,p.z);};
        // Full green is kept for the panes of trains and cabins.
        const int code=15*16+std::clamp(int(roundf(high/.2f)),1,12);
        const float seed=.1f*(k/6)+.45f;
        Circuit::quad(m,w(a),w(b),w(c),w(d),{seed,(code+.2f)/255.f,(Scenery::station(w(a))+.2f)/255.f});
        auto uv=m.vertex_uvset_0.end()-4;
        // All panes of one front look into the same room.
        const float from=wide*(k<12?5-k%6:k%4);
        uv[0]={from,high}; uv[1]={from+wide,high}; uv[2]={from,0}; uv[3]={from+wide,0};
        auto &indices=parts[Scenery::slot(Scenery::Glass)];
        indices.insert(indices.end(),m.indices.end()-6,m.indices.end());
        m.indices.resize(m.indices.size()-6);
    }
    void flags(const Track &track) {
        // A line of poles between the rail and the lake. The cloth stands in the wind from the lake.
        for(int k=0;k<14;k++) {
            Frame f=at(track.start-150+22.f*k,-8.1f);
            f.box(0,-.8f,0,.5f,.86f,.5f,pale,Scenery::Concrete);
            const Art brand=sponsor(k/3+6);
            if(k%3==0) pole(f,0,7.9f,1.9f,1.9f,Flags::swiss);
            else if(k%3==1) pole(f,0,7.9f,2.4f,1.6f,Flags::checks);
            else pole(f,0,7.9f,3.3f,1.0f,{brand.x0,brand.y0,brand.x1,brand.y1});
        }
    }
    // A pole with halyard, clips and a ball on top. The cloth itself moves, see Game/Flags.h.
    static void pole(const Frame &f,float foot,float tall,float wide,float high,Flags::Art art) {
        const float top=foot+tall;
        Scenery::rod(f,{0,foot,0},{0,top,0},.042f,white);
        Scenery::rod(f,{0,top,0},{0,top+.09f,0},.075f,{.62f,.42f,.08f});
        for(float y:{.09f,.09f+high}) f.box(0,top-y-.02f,0,.13f,.04f,.13f,steel);
        f.box(.055f,foot+1.1f,0,.03f,.16f,.03f,steel);
        Flags::hoist(f.pt(0,top-.09f,0),f.pt(0,top-.09f-high,0),wide,art,.042f);
    }
    // Inflated arch with the number of the sector.
    void arch(float s,int number) {
        Frame f=at(s);
        constexpr int n=26;
        constexpr float r=.62f;
        const float wide=8.2f-Track::slim;
        auto centre=[&](int k) {
            // Upright legs with a flat bow on top.
            const float a=3.14159265f*k/n,c=cosf(a),q=sinf(a);
            return P{0,(q>0?powf(q,.55f):0)*7.3f-.3f,(c<0?-1.f:1.f)*powf(fabsf(c),.55f)*wide};
        };
        for(int k=0;k<n;k++) {
            const P a=centre(k),b=centre(k+1);
            auto rim=[&](int i,int j) {
                const P o=centre(std::max(i-1,0)),q=centre(std::min(i+1,n));
                const float l=std::max(hypotf(q.y-o.y,q.z-o.z),1e-3f),ty=(q.y-o.y)/l,tz=(q.z-o.z)/l,t=j*.6283185f;
                const P &c=i==k?a:b;
                return P{c.x+r*cosf(t),c.y+r*sinf(t)*tz,c.z-r*sinf(t)*ty};
            };
            const P tone=k%6<2?P{.72f,.71f,.67f}:P{.02f,.12f,.36f};
            for(int j=0;j<10;j++) {
                auto p=[&](int i,int q) {const P v=rim(i,q); return f.pt(v.x,v.y,v.z);};
                f.panel(p(k,j),p(k,j+1),p(k+1,j),p(k+1,j+1),tone,Scenery::Canvas);
                // Taut cloth is smooth across the seams.
                for(int e=0;e<4;e++) {
                    const P v=rim(e<2?k:k+1,j+e%2),c=e<2?a:b;
                    const P w=f.pt(v.x-c.x,0,v.z-c.z);
                    XMVECTOR normal=XMVector3Normalize(XMVectorSet(w.x-f.base.x,v.y-c.y,w.z-f.base.z,0));
                    XMStoreFloat3(&m.vertex_normals[m.vertex_normals.size()-4+e],normal);
                }
            }
        }
        const Art art=number==1?Art{3,1346,1021,1470}:Art{1027,1346,2045,1470};
        for(float way:{1.f,-1.f}) {
            const float left=way*-4.4f,right=way*4.4f,u=way*.70f;
            print(f.pt(u,6.42f,left),f.pt(u,6.42f,right),f.pt(u,7.52f,left),f.pt(u,7.52f,right),art);
        }
        for(float v:{-wide,wide}) f.box(0,-.8f,v,1.6f,.9f,1.6f,{.03f,.03f,.034f},Scenery::Canvas);
    }
    // Braking boards, soft blocks and advertising at the corners.
    void corners(const Track &track) {
        // Scenery.h sets an arrow sign every 31 m of a bend. The boards go halfway between two of them.
        std::vector<float> signs;
        for(size_t i=24;i+24<road->line.size();i++) {
            if(road->arc[i]<=(signs.empty()?40.f:signs.back()+31)) continue;
            const P a=road->right[i-24],b=road->right[i+24];
            if(fabsf(a.z*b.x-a.x*b.z)>.27f) signs.push_back(road->arc[i]);
        }
        for(size_t k=0;k<track.corners.size();k++) {
            const auto &c=track.corners[k];
            const auto &before=track.corners[(k+track.corners.size()-1)%track.corners.size()];
            const float out=-c.way;
            float fast=0;
            for(float d=0;d<220;d+=10) fast=std::max(fast,track.value(track.pace,c.from-d));
            const float drop=fast-track.value(track.pace,c.apex);
            auto edge=[&](float s) {const int i=track.index(s); return out>0?track.high[i]:-track.low[i];};
            if(drop>9) for(int j=0;j<3;j++) {
                const float s=c.from-(150-50*j)+14;
                if(track.lap(s-before.apex)>track.length()/2 || track.lap(s-before.to)>track.length()/2) continue;
                Frame f=at(track.lap(s),0);
                const float in=Track::slim,v=out*(edge(s)<8-in?std::max(edge(s)+1.15f,7.6f-in):8.2f-in);
                if(edge(s)>6.6f-in && edge(s)<9-in) continue;
                f.box(-.05f,-.6f,v,.09f,2.6f,.09f,steel);
                f.box(0,.95f,v,.05f,1.40f,1.06f,dark);
                const float x=j*256.f+2;
                print(f.pt(.034f,.98f,v-.5f),f.pt(.034f,.98f,v+.5f),f.pt(.034f,2.32f,v-.5f),f.pt(.034f,2.32f,v+.5f),{x,1602,x+252,1940});
            }
            // One brand for every bend, on the rail of its outside. Without a rail the way to the meadow stays free.
            for(float sign:signs) {
                const float s=sign+15.6f;
                if(s<c.from-10 || s>c.to+20) continue;
                const float in=Track::slim;
                if(edge(s-3)>6.6f-in || edge(s)>6.6f-in || edge(s+3)>6.6f-in) continue;
                const P spot=track.place(s,out*(7.75f-in));
                if(track.ground && fabsf(track.ground(spot.x,spot.z)-road->line[track.index(s)].y)>.9f) continue;
                Frame f=at(track.lap(s),0);
                board(f,0,.92f,out*(7.75f-in),4,1,-out,sponsor(int(k)),true);
            }
        }
    }
    void create(Scene &s,const Circuit &route,const Track &track) {
        road=&route;
        scene=&s;
        kerbs(track);
        grid(track);
        gantry(s,track);
        if(Map::alps()) {
            for(int k=0;k<3;k++) {stand(stands[k],k); crowd(s,k);}
            control();
            barrier(196,506,8.62f,true);
            for(int k=0;k<6;k++) tent(s,k);
            flags(track);
        }
        arch(track.split[0],1); arch(track.split[1],2);
        corners(track);
        masts();

        auto mat=s.Entity_CreateMaterial("Race equipment");
        Circuit::finish(*s.materials.GetComponent(mat),.72f);
        Scenery::shaded.push_back(mat);
        Scenery::furnish(s,m,mat,parts);
        auto sheetMat=s.Entity_CreateMaterial("Printed boards");
        auto &art=*s.materials.GetComponent(sheetMat);
        Circuit::map(art,wi::scene::MaterialComponent::BASECOLORMAP,"Boards.png");
        art.SetRoughness(.48f);
        art.SetReflectance(.035f);
        art.SetDoubleSided(true);
        Scenery::shaded.push_back(sheetMat);
        // Boards are lit from inside after dark.
        Circuit::map(art,wi::scene::MaterialComponent::EMISSIVEMAP,"Boards.png");
        art.SetEmissiveColor({1,1,1,0});
        Lighting::panes.push_back({sheetMat,.34f});
        auto glassMat=s.Entity_CreateMaterial("Floodlight glass");
        auto &glass=*s.materials.GetComponent(glassMat);
        Circuit::map(glass,wi::scene::MaterialComponent::BASECOLORMAP,"Led.png");
        Circuit::map(glass,wi::scene::MaterialComponent::EMISSIVEMAP,"Led.png");
        glass.SetRoughness(.2f);
        glass.SetDoubleSided(true);
        glass.SetEmissiveColor({1,.93f,.82f,0});
        Lighting::panes.push_back({glassMat,30.f});
        for(auto [id,list]:{std::pair{sheetMat,&printed},std::pair{glassMat,&bright},std::pair{route.shaded[1],&marks}}) {
            auto &part=m.subsets.emplace_back();
            part.indexOffset=uint32_t(m.indices.size());
            part.indexCount=uint32_t(list->size());
            part.materialID=id;
            m.indices.insert(m.indices.end(),list->begin(),list->end());
        }
        Sectors{}.split(s,m,280,false);
        m=Mesh{};
        printed.clear();
        bright.clear();
        marks.clear();
    }
};
}
