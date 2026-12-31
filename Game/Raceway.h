#pragma once
#include "Flags.h"
#include "Drive.h"
#include "Car.h"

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
    const Circuit *road=nullptr;
    std::vector<Entity> lamps;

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
            const P tone=i%2?P{.52f,.035f,.022f}:P{.70f,.69f,.64f};
            constexpr float x[]={5.53f,5.72f,6.12f,6.33f,6.34f},y[]={.024f,.036f,.036f,.020f,-.05f};
            for(int k=0;k<4;k++) {
                auto up=[&](int j,float h) {return j<4?.020f+(y[j]-.020f)*h:y[j];};
                Circuit::coat(m,road->at(i,side*x[k],up(k,a)),road->at(i,side*x[k+1],up(k+1,a)),road->at(i+1,side*x[k],up(k,b)),road->at(i+1,side*x[k+1],up(k+1,b)),tone);
            }
        }
    }
    void grid(const Track &track) {
        auto patch=[&](float s0,float s1,float v0,float v1,P tone,float lift=.021f) {
            auto p=[&](float s,float v) {const auto q=track.place(s,v,lift); return P{q.x,q.y,q.z};};
            Circuit::coat(m,p(s0,v0),p(s0,v1),p(s1,v0),p(s1,v1),tone);
        };
        // Chequered band across the road, three rows of half-metre squares.
        for(int j=0;j<3;j++) for(int k=0;k<21;k++)
            patch(track.start+.5f*j,track.start+.5f*(j+1),-5.25f+.5f*k,-4.75f+.5f*k,(j+k)%2?P{.80f,.79f,.73f}:P{.030f,.030f,.031f},.022f);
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
            f.box(0,-.45f,0,3.96f,.66f,.60f,pale,Scenery::Concrete);
            f.box(0,.18f,0,3.96f,.72f,.26f,pale,Scenery::Concrete);
            if(k%3!=2) board(f,0,.14f,-.19f,2.9f,.70f,-1,sponsor(k*5/3+k/9),false);
            if(!fence) continue;
            f.box(-1.98f,.88f,.02f,.09f,2.5f,.09f,steel);
            Scenery::rod(f,{-1.98f,3.36f,.02f},{-1.98f,3.75f,-.42f},.04f,steel);
            for(int j=0;j<8;j++) Scenery::rod(f,{-1.98f,1.12f+.3f*j,.02f},{1.98f,1.12f+.3f*j,.02f},.008f,steel);
            for(int j=1;j<8;j++) Scenery::rod(f,{-1.98f+.495f*j,.9f,.02f},{-1.98f+.495f*j,3.24f,.02f},.005f,steel);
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
            // Benches between the aisles, in the colours of the blocks.
            for(int block=0;block<4;block++) {
                const float u=-half+6.25f+12.5f*block;
                const P tone=(block+number)%2?P{.07f,.22f,.46f}:P{.62f,.61f,.57f};
                f.box(u,y+.36f,v+.60f,11.1f,.05f,.34f,tone);
                f.box(u,y+.36f,v+.79f,11.1f,.34f,.04f,tone);
                for(int k=0;k<5;k++) f.box(u-5.2f+2.6f*k,y,v+.62f,.05f,.37f,.26f,steel);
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
        for(int k=0;k<12;k++) board(f,-half+2.1f+4.17f*k,roof(11)-.55f,10.96f,4.08f,1.0f,-1,k%4==1?sponsor(6):k%4==3?sponsor(7):sponsor(number+k/2),false);
    }
    // A figure of rounded sections. Seated people face -v; standing ones do as well.
    static void person(Mesh &m,Batches &parts,const Frame &f,float u,float y,float v,uint32_t seed,bool seated,bool cheer) {
        auto random=[&] {seed=seed*1664525u+1013904223u; return float(seed>>8)/16777216.f;};
        static constexpr P shirts[]={{.62f,.05f,.04f},{.04f,.12f,.38f},{.72f,.70f,.66f},{.05f,.06f,.07f},{.75f,.45f,.05f},{.05f,.28f,.17f},{.33f,.36f,.40f},{.56f,.20f,.05f},{.20f,.40f,.58f},{.70f,.66f,.50f}};
        static constexpr P skins[]={{.56f,.33f,.22f},{.62f,.40f,.28f},{.36f,.19f,.11f},{.20f,.10f,.06f},{.50f,.29f,.17f}};
        static constexpr P hairs[]={{.03f,.02f,.015f},{.12f,.06f,.03f},{.32f,.20f,.08f},{.25f,.25f,.26f},{.60f,.05f,.04f},{.65f,.64f,.60f}};
        const P shirt=shirts[int(random()*10)%10],skin=skins[int(random()*5)%5],hair=hairs[int(random()*6)%6];
        const P cloth=random()<.6f?P{.04f,.055f,.09f}:P{.20f,.17f,.13f};
        const float size=.92f+.16f*random(),lean=.10f*(random()-.5f),turn=.5f*(random()-.5f);
        auto ring=[&](P c,float rx,float rz,int k,int n) {
            const float a=6.2831853f*k/n;
            return P{c.x+rx*cosf(a),c.y,c.z+rz*sinf(a)};
        };
        auto tube=[&](std::initializer_list<std::array<float,4>> rows,P at,float shift,P tone,int n) {
            const std::array<float,4> *last=nullptr;
            for(auto &row:rows) {
                if(last) for(int k=0;k<n;k++) {
                    auto p=[&](const std::array<float,4> &r,int j) {return ring({at.x+shift*r[0],at.y+r[0]*size,at.z+r[3]},r[1]*size,r[2]*size,j,n);};
                    const P a=p(*last,k),b=p(*last,k+1),c=p(row,k),d=p(row,k+1);
                    Scenery::lay(m,parts,Scenery::Canvas,f.pt(a.x,a.y,a.z),f.pt(b.x,b.y,b.z),f.pt(c.x,c.y,c.z),f.pt(d.x,d.y,d.z),0,.1f,0,.1f,(*last)[0],(*last)[0],row[0],row[0],tone);
                    // Round shading instead of flat facets.
                    for(int j=0;j<4;j++) {
                        const float t=6.2831853f*(k+j%2)/n;
                        P normal{f.x*cosf(t)-f.z*sinf(t),.18f,f.z*cosf(t)+f.x*sinf(t)};
                        const float l=sqrtf(normal.x*normal.x+normal.y*normal.y+normal.z*normal.z);
                        m.vertex_normals[m.vertex_normals.size()-4+j]={normal.x/l,normal.y/l,normal.z/l};
                    }
                }
                last=&row;
            }
        };
        const float hip=y+(seated?.44f:.84f*size);
        const P at{u,hip,v};
        tube({{0,.165f,.115f,0},{.20f,.150f,.105f,0},{.42f,.200f,.120f,0},{.53f,.165f,.095f,0},{.58f,.055f,.055f,0}},at,lean,shirt,6);
        const P neck{u+lean*.6f+.02f*turn,hip+.58f*size,v};
        tube({{0,.050f,.052f,0},{.06f,.075f,.085f,-.01f},{.14f,.080f,.095f,-.01f},{.17f,.082f,.100f,0}},neck,0,skin,6);
        tube({{.15f,.086f,.104f,.01f},{.215f,.070f,.085f,.01f},{.24f,.010f,.012f,.01f}},neck,0,hair,6);
        for(float side:{-1.f,1.f}) {
            if(seated) {
                Scenery::rod(f,{u+side*.09f,hip+.05f,v},{u+side*.11f,hip+.07f,v-.40f},.068f,cloth,Scenery::Canvas);
                Scenery::rod(f,{u+side*.11f,hip+.08f,v-.40f},{u+side*.11f,y,v-.44f},.052f,cloth,Scenery::Canvas);
            } else Scenery::rod(f,{u+side*.09f,hip+.05f,v},{u+side*(.11f+.05f*random()),y,v+.05f*(random()-.5f)},.070f,cloth,Scenery::Canvas);
            const P shoulder{u+side*.19f*size+lean*.5f,hip+.50f*size,v};
            const P elbow=cheer?P{shoulder.x+side*.10f,shoulder.y+.24f,v-.10f}:P{shoulder.x+side*.05f,shoulder.y-.27f,v-.06f};
            const P hand=cheer?P{elbow.x-side*.02f,elbow.y+.27f,v-.12f}:P{elbow.x-side*.10f,elbow.y-.06f,v-.30f};
            Scenery::rod(f,shoulder,elbow,.045f,shirt,Scenery::Canvas);
            Scenery::rod(f,elbow,hand,.034f,skin,Scenery::Canvas);
        }
    }
    void crowd(Scene &s,int number) {
        Mesh people;
        Batches cloth;
        const Frame f=at(stands[number]),g{people,f.base,f.x,f.z,&cloth};
        uint32_t seed=77u+number*991u;
        auto random=[&] {seed=seed*1664525u+1013904223u; return float(seed>>8)/16777216.f;};
        for(int r=0;r<13;r++) for(int block=0;block<4;block++) {
            // Fuller in the middle rows, with gaps where groups have left.
            const float full=.80f-.04f*std::abs(r-6)-.10f*(block==0 || block==3);
            for(int k=0;k<21;k++) {
                if(random()>full) continue;
                const float u=-25+6.25f+12.5f*block-5.2f+.52f*k+.08f*(random()-.5f);
                const bool up=random()<.13f;
                person(people,cloth,g,u,1.1f+.42f*r,12.2f+.84f*r+(up?.28f:.58f),uint32_t(random()*1e9f),!up,random()<(up?.55f:.10f));
            }
        }
        finish(s,people,cloth,"Raceway crowd");
    }
    static void finish(Scene &s,Mesh &people,Batches &cloth,const char *name) {
        static Entity mat=0;
        if(!mat) {
            mat=s.Entity_CreateMaterial("Clothes");
            Circuit::finish(*s.materials.GetComponent(mat),.9f);
        }
        const auto id=Scenery::solid(s,people,mat,cloth,name);
        auto &o=*s.objects.GetComponent(id);
        o.draw_distance=900;
        o.SetCastShadow(false);
    }
    static void tyres(const Frame &f,float u,float y,float v,int count) {
        for(int k=0;k<count;k++) for(int j=0;j<12;j++) {
            const float low=y+.37f*k,high=low+.35f;
            auto rim=[&](int i,float r,float h) {const float a=i*.5235988f; return f.pt(u+r*cosf(a),h,v+r*sinf(a));};
            const P rubber{.022f,.022f,.023f},ring{.55f,.38f,.03f};
            f.panel(rim(j,.36f,low),rim(j+1,.36f,low),rim(j,.36f,high),rim(j+1,.36f,high),rubber);
            f.panel(rim(j,.36f,high),rim(j+1,.36f,high),rim(j,.27f,high),rim(j+1,.27f,high),rubber);
            f.panel(rim(j,.27f,high+.002f),rim(j+1,.27f,high+.002f),rim(j,.245f,high),rim(j+1,.245f,high),ring);
            f.panel(rim(j,.245f,high),rim(j+1,.245f,high),f.pt(u,high-.12f,v),f.pt(u,high-.12f,v),{.07f,.07f,.075f});
        }
    }
    // One canopy per team with tool chests, tyres and two mechanics.
    void tent(Scene &s,int team,Mesh &people,Batches &cloth) {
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
        f.box(-3.1f,.02f,1.7f,1.5f,.98f,.62f,look.accent);
        for(int k=0;k<4;k++) f.box(-3.1f,.14f+.22f*k,1.38f,1.36f,.17f,.03f,{.05f,.05f,.055f});
        f.box(2.9f,.02f,1.6f,1.7f,.84f,.7f,dark);
        f.box(2.9f,.86f,1.6f,1.8f,.05f,.8f,steel);
        f.box(2.6f,.92f,1.75f,.62f,.40f,.05f,{.02f,.05f,.07f});
        for(int k=0;k<3;k++) tyres(f,-1.3f+.85f*k,.02f,1.5f,2+k%2);
        const Frame g{people,f.base,f.x,f.z,&cloth};
        person(people,cloth,g,-1.9f,.02f,-1.1f,uint32_t(901+team*37),false,false);
        person(people,cloth,g,1.5f+.3f*(team%3),.02f,-1.7f,uint32_t(77+team*91),false,false);
    }
    void control() {
        Frame f=at(tower,15.4f);
        f.box(0,-1.2f,0,10,1.5f,6.4f,pale,Scenery::Concrete);
        for(int floor=0;floor<3;floor++) {
            const float y=.3f+3.1f*floor;
            f.box(0,y,0,9.6f,3.1f,6,{1,1,1},floor?Scenery::Cladding:Scenery::Render);
            f.box(0,y+2.94f,0,10.4f,.22f,6.9f,pale,Scenery::Concrete);
            for(int k=0;k<4;k++) Scenery::window(f,-3.5f+2.33f*k,y+.85f,-3.02f,-1,1.9f,1.55f,2,steel);
            for(float side:{-1.f,1.f}) {
                const Frame g=Scenery::turned(f,0,0);
                for(float v:{-1.5f,1.5f}) Scenery::window(g,v,y+.85f,side*-4.82f,-side,1.7f,1.55f,2,steel);
            }
        }
        // Lookout with a railing on the roof.
        const float top=9.75f;
        for(int k=0;k<=8;k++) for(float v:{-3.3f,3.3f}) f.box(-5+1.25f*k,top,v,.05f,1.05f,.05f,steel);
        for(float v:{-3.3f,3.3f}) for(float y:{.4f,.72f,1.05f}) Scenery::rod(f,{-5,top+y,v},{5,top+y,v},.022f,steel);
        for(float u:{-5.f,5.f}) for(float y:{.4f,.72f,1.05f}) Scenery::rod(f,{u,top+y,-3.3f},{u,top+y,3.3f},.022f,steel);
        f.box(2.6f,top,1,2.8f,2.1f,2.6f,{.40f,.43f,.46f},Scenery::Metal);
        Scenery::rod(f,{-3.4f,top,1.8f},{-3.4f,top+5.5f,1.8f},.05f,steel);
        for(int k=0;k<4;k++) Scenery::rod(f,{-3.9f,top+2.6f+.7f*k,1.8f},{-2.9f,top+2.6f+.7f*k,1.8f},.02f,steel);
        board(f,0,6.28f+2.9f-.1f,-3.52f,8,1.0f,-1,{3,1474,1021,1598},false);
        Scenery::door(f,-3.9f,.3f,3.0f,1,1.1f,2.2f,false);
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
        constexpr float r=.62f,wide=8.2f;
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
                const float v=out*(edge(s)<8?std::max(edge(s)+1.15f,7.6f):8.2f);
                if(edge(s)>6.6f && edge(s)<9) continue;
                f.box(-.05f,-.6f,v,.09f,2.6f,.09f,steel);
                f.box(0,.95f,v,.05f,1.40f,1.06f,dark);
                const float x=j*256.f+2;
                print(f.pt(.034f,.98f,v-.5f),f.pt(.034f,.98f,v+.5f),f.pt(.034f,2.32f,v-.5f),f.pt(.034f,2.32f,v+.5f),{x,1602,x+252,1940});
            }
            // Water-filled blocks where a car would leave the road and no wall or rail stands.
            int n=0;
            for(float s=c.apex-30;s<c.to+34;s+=1.62f,n++) {
                if(out<0 || edge(s)<9 || edge(s-6)<9 || edge(s+6)<9) continue;
                Frame f=at(track.lap(s),out*8.55f);
                const P tone=n%2?red:white;
                f.box(0,-.25f,0,1.56f,.62f,.62f,tone);
                f.box(0,.36f,0,1.56f,.52f,.40f,tone);
                f.box(.79f,.12f,0,.10f,.10f,.30f,dark);
                f.box(.79f,.55f,0,.10f,.10f,.22f,dark);
            }
            // One brand for every bend, on its outside.
            for(float sign:signs) {
                const float s=sign+15.6f;
                if(s<c.from-10 || s>c.to+20) continue;
                const bool rail=edge(s)<6.6f;
                if(!rail && edge(s)<9) continue;
                const P spot=track.place(s,out*(rail?7.75f:9.5f));
                if(track.ground && fabsf(track.ground(spot.x,spot.z)-road->line[track.index(s)].y)>.9f) continue;
                Frame f=at(track.lap(s),0);
                board(f,0,rail?.92f:1.05f,out*(rail?7.75f:9.5f),4,1,-out,sponsor(int(k)),true);
            }
        }
    }
    void create(Scene &s,const Circuit &route,const Track &track) {
        road=&route;
        kerbs(track);
        grid(track);
        gantry(s,track);
        for(int k=0;k<3;k++) {stand(stands[k],k); crowd(s,k);}
        control();
        barrier(196,506,8.62f,true);
        Mesh people;
        Batches cloth;
        for(int k=0;k<6;k++) tent(s,k,people,cloth);
        finish(s,people,cloth,"Raceway crew");
        flags(track);
        arch(track.split[0],1); arch(track.split[1],2);
        corners(track);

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
        auto &part=m.subsets.emplace_back();
        part.indexOffset=uint32_t(m.indices.size());
        part.indexCount=uint32_t(printed.size());
        part.materialID=sheetMat;
        m.indices.insert(m.indices.end(),printed.begin(),printed.end());
        Sectors{}.split(s,m,280,false);
        m=Mesh{};
        printed.clear();
    }
};
}
