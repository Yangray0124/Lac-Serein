#pragma once
#include "Kit.h"

namespace alpine {
// What people have built on the maple pass: the street of a hot-spring village, red bridges over the gorge, the tea house at the top,
// mirrors and concrete grids at the bends, and the stream. Tools/momiji_sites.py decides where the buildings stand (Places.bin),
// Tools/momiji_signs.py draws everything that is written or printed (Signs.png).
struct Momiji {
    using P=Scenery::P;
    using Mesh=Scenery::Mesh;
    using Frame=Scenery::Frame;
    using Batches=Scenery::Batches;
    using Hole=Scenery::Hole;
    using Scene=wi::scene::Scene;
    enum Kind { Shop, Inn, Ryokan, Bath, Footbath, Shrine, Tea, Rest };
    // Column, row, width and height in cells of Signs.png, as in Tools/momiji_signs.py.
    struct Cell { float x,y,w,h; };
    static constexpr Cell LanternWhite{0,0,2,1},LanternRed{2,0,2,1},LanternMaple{4,0,2,1},Paper{6,0,1,1},Shoji{7,0,1,1},
        BoardOnsen{0,1,4,1},BoardRyokan{4,1,4,1},BoardSoba{0,2,3,1},BoardTea{3,2,3,1},BoardGift{6,2,2,1},
        UpInn{0,3,1,2},UpSpa{1,3,1,2},UpTea{2,3,1,2},UpSake{3,3,1,2},UpPass{4,3,1,2},UpBath{5,3,1,2},VendingRed{6,3,1,2},VendingWhite{7,3,1,2},
        NorenBath{0,5,2,1},NorenShop{2,5,2,1},NorenRed{4,5,2,1},Mirror{6,5,1,1},Umbrella{7,5,1,1},
        SignBend{0,6,1,1},SignPass{1,6,1,1},SignRoute{2,6,1,1},SignDeer{3,6,1,1},SignFoot{4,6,2,1},SignBus{6,6,1,1},SignSlow{7,6,1,1},
        Crest{0,7,1,1},Grey{1,7,1,1},Straw{2,7,1,1},Chart{3,7,2,1};
    static constexpr P dark{.056f,.037f,.027f},black{.022f,.021f,.021f},tile{.100f,.110f,.120f},lime{.74f,.70f,.60f},ochre{.60f,.45f,.27f},
        red{.43f,.034f,.014f},granite{.175f,.176f,.160f},white{.80f,.80f,.77f},grey{.36f,.37f,.37f};
    Entity signs{},stream{};
    Mesh prints;

    static float luck(float a,float b=0) {const float q=sinf(a*12.9898f+b*78.233f)*4375.85f; return q-floorf(q);}
    // A part of Signs.png. Corners as seen from the front: top left, top right, bottom left, bottom right. The normal is in frame coordinates.
    // s and t narrow the cell down to a part of its width and height.
    void print(const Frame &f,Cell c,P tl,P tr,P bl,P br,P n,XMFLOAT2 s={0,1},XMFLOAT2 t={0,1}) {
        Circuit::quad(prints,f.pt(tl.x,tl.y,tl.z),f.pt(tr.x,tr.y,tr.z),f.pt(bl.x,bl.y,bl.z),f.pt(br.x,br.y,br.z),{1,1,1});
        const size_t from=prints.vertex_positions.size()-4;
        const P way=Scenery::world(f,Scenery::unit(n));
        constexpr float edge=.008f;
        for(int k=0;k<4;k++) {
            Frame::direct(prints,from+k,way);
            const float u=k%2?s.y:s.x,v=k/2?t.y:t.x;
            prints.vertex_uvset_0[from+k]={(c.x+edge+(c.w-2*edge)*u)/8,(c.y+edge+(c.h-2*edge)*v)/8};
        }
    }
    // A flat picture that looks along v. Whoever looks at a front has +u on the left.
    void plate(const Frame &f,Cell c,float u,float y,float v,float way,float w,float h) {
        print(f,c,{u+way*w/2,y+h,v},{u-way*w/2,y+h,v},{u+way*w/2,y,v},{u-way*w/2,y,v},{0,0,way});
    }
    // A paper lantern that hangs from y. Its skin bulges between two rings.
    void lantern(const Frame &f,Cell c,float u,float y,float v,float r,float h) {
        constexpr int rows=6,sides=14;
        auto wide=[&](int i) {const float a=float(i)/rows*2-1; return r*(.62f+.38f*sqrtf(std::max(0.f,1-a*a*a*a)));};
        for(int i=0;i<rows;i++) for(int k=0;k<sides;k++) {
            auto at=[&](int row,int j) {const float a=6.2831853f*j/sides; return P{u+wide(row)*cosf(a),y-h*row/rows,v+wide(row)*sinf(a)};};
            const float a=6.2831853f*(k+.5f)/sides;
            print(f,c,at(i,k),at(i,k+1),at(i+1,k),at(i+1,k+1),{cosf(a),(wide(i+1)-wide(i))*rows/h,sinf(a)},{float(k)/sides,float(k+1)/sides},{float(i)/rows,float(i+1)/rows});
            for(int q=0;q<4;q++) {
                const float b=6.2831853f*(k+q%2)/sides;
                Frame::direct(prints,prints.vertex_positions.size()-4+q,Scenery::world(f,Scenery::unit({cosf(b),(wide(i+1)-wide(i))*rows/h*.6f,sinf(b)})));
            }
        }
        for(float e:{0.f,-h}) Scenery::lathe(f,u,v,{{r*.60f,y+e-.022f},{r*.64f,y+e-.015f},{r*.64f,y+e+.015f},{r*.60f,y+e+.022f},{0,y+e+.024f}},black,Scenery::Plain,14);
        Scenery::rod(f,{u,y,v},{u,y+.14f,v},.006f,black);
    }
    // A cloth of four strips in a doorway. Every strip hangs a little differently.
    void noren(const Frame &f,Cell c,float u,float y,float v,float way,float w,float h) {
        Scenery::rod(f,{u-w/2-.10f,y+.02f,v},{u+w/2+.10f,y+.02f,v},.016f,dark);
        for(int k=0;k<4;k++) {
            const float a=u+way*(w/2-w*k/4),b=u+way*(w/2-w*(k+1)/4)+way*.012f,s0=k*.25f,s1=k*.25f+.245f;
            for(int j=0;j<4;j++) {
                auto out=[&](float t,float e) {return v+way*(.05f*t*t*luck(f.base.x+k,u)+.018f*t*sinf(5*t+e*2.1f+k*2.f));};
                const float t0=j*.25f,t1=t0+.25f;
                print(f,c,{a,y-h*t0,out(t0,0)},{b,y-h*t0,out(t0,1)},{a,y-h*t1,out(t1,0)},{b,y-h*t1,out(t1,1)},{.10f*sinf(k*3.f+j),.05f,way},{s0,s1},{t0,t1});
            }
        }
    }
    // An upright strip of a lattice: front and two sides.
    static void slat(const Frame &f,float u,float y0,float y1,float v,float way,float w,float deep,P color=dark,Scenery::Surface finish=Scenery::Timber) {
        const float out=v+way*deep;
        Scenery::face(f,{u-w/2,y0,out},{u+w/2,y0,out},{u-w/2,y1,out},{u+w/2,y1,out},{0,0,way},{0,0,way},color,finish);
        for(float e:{-w/2,w/2}) Scenery::face(f,{u+e,y0,v},{u+e,y0,out},{u+e,y1,v},{u+e,y1,out},{e,0,0},{e,0,0},color,finish);
    }
    // Roof planes along u on both sides of the ridge. sag bends them, as on temples. reach is measured from the ridge at v0.
    static void roof(const Frame &f,float half,float reach,float eave,float rise,float sag,float v0,float wall,int planes=3) {
        constexpr int parts=3;
        for(int q=0;q<2;q++) {
            if(!(planes>>q&1)) continue;
            const float side=q?-1.f:1.f;
            auto at=[&](float t) {return XMFLOAT2{v0+side*reach*t,eave+rise*(1-t)-sag*4*t*(1-t)};};
            const int pieces=sag>0?parts:1;
            for(int k=0;k<pieces;k++) {
                const auto a=at(float(k)/pieces),b=at(float(k+1)/pieces);
                Scenery::courses(f,{-half,a.y,a.x},{half,a.y,a.x},{-half,b.y,b.x},{half,b.y,b.x},{.08f,.094f,.11f});
                const P n=Scenery::unit({0,reach/pieces,side*(a.y-b.y)});
                // Boards below the tiles.
                Scenery::face(f,{-half+.03f,a.y-.09f,a.x},{half-.03f,a.y-.09f,a.x},{-half+.03f,b.y-.09f,b.x},{half-.03f,b.y-.09f,b.x},{0,-n.y,-n.z},{0,-n.y,-n.z},dark,Scenery::Cladding);
                // Round tiles over the joints, from the ridge down to the eaves.
                const int rows=std::max(4,int(roundf(2*half/.33f)));
                for(int i=0;i<=rows;i++) {
                    const float u=-half+.05f+(2*half-.10f)*i/rows;
                    constexpr float r=.062f;
                    auto rim=[&](int j,XMFLOAT2 p) {const float c=3.14159265f*j/3; return P{u+r*cosf(c),p.y+n.y*(.022f+r*sinf(c)),p.x+n.z*(.022f+r*sinf(c))};};
                    for(int j=0;j<3;j++) {
                        auto out=[&](int j) {const float c=3.14159265f*j/3; return P{cosf(c),n.y*sinf(c),n.z*sinf(c)};};
                        Scenery::face(f,rim(j,a),rim(j,b),rim(j+1,a),rim(j+1,b),out(j),out(j+1),tile,Scenery::Plain);
                    }
                    if(k+1<pieces) continue;
                    // The last one ends in a round face.
                    const P mid{u,b.y+n.y*.035f,b.x+n.z*.035f+side*.012f};
                    for(int j=0;j<8;j+=2) {
                        auto disc=[&](int j) {const float c=.7853982f*j; return P{mid.x+.078f*cosf(c),mid.y+.078f*sinf(c),mid.z};};
                        Scenery::face(f,mid,disc(j),disc(j+2),disc(j+1),{0,0,side},{0,0,side},tile,Scenery::Plain);
                    }
                }
            }
            const auto low=at(1),in=at(.93f);
            f.box(0,low.y-.145f,low.x-side*.05f,2*half-.04f,.115f,.045f,dark,Scenery::Timber);
            // Rafters that show below the eaves.
            const float from=v0+side*(fabsf(wall-v0)-.05f),t=std::clamp((from-v0)*side/reach,0.f,.95f);
            const auto root=at(t);
            const int count=std::max(3,int(roundf(2*half/.46f)));
            for(int i=0;i<=count;i++) {
                const float u=-half+.12f+(2*half-.24f)*i/count;
                Scenery::beam(f,{u,root.y-.155f,root.x},{u,in.y-.155f,low.x-side*.10f},{.030f,0,0},{0,.045f,0},dark,Scenery::Timber);
            }
        }
    }
    // Stacked tiles along the top with an ornament at both ends.
    static void ridge(const Frame &f,float half,float y,float v,float size=1) {
        Scenery::sweep(f,-half,half,{{v-.17f*size,y-.05f},{v-.17f*size,y+.13f*size},{v-.12f*size,y+.17f*size},{v-.12f*size,y+.30f*size},{v-.085f*size,y+.37f*size},{v,y+.41f*size},{v+.085f*size,y+.37f*size},
            {v+.12f*size,y+.30f*size},{v+.12f*size,y+.17f*size},{v+.17f*size,y+.13f*size},{v+.17f*size,y-.05f}},tile,Scenery::Plain);
        for(float e:{-1.f,1.f}) {
            f.box(e*(half+.05f),y-.10f*size,v,.12f*size,.62f*size,.46f*size,tile);
            f.box(e*(half+.06f),y+.44f*size,v,.11f*size,.17f*size,.24f*size,tile);
            for(float s:{-1.f,1.f}) Scenery::rod(f,{e*(half+.06f),y+.44f*size,v+s*.17f*size},{e*(half+.10f),y+.66f*size,v+s*.25f*size},.035f*size,tile);
        }
    }
    // Boards along the edge of a gable end.
    static void barge(const Frame &f,float half,float reach,float eave,float rise,float sag,float v0) {
        constexpr int parts=6;
        auto at=[&](float t) {return XMFLOAT2{v0+reach*t,eave+rise*(1-fabsf(t))-sag*4*fabsf(t)*(1-fabsf(t))};};
        for(float e:{-1.f,1.f}) for(int q=-parts;q<parts;q++) {
            const auto a=at(float(q)/parts),b=at(float(q+1)/parts);
            Scenery::beam(f,{e*(half-.02f),a.y-.13f,a.x},{e*(half-.02f),b.y-.13f,b.x},{.026f,0,0},{0,.115f,0},dark,Scenery::Timber);
        }
    }
    // One bay of a front between two posts: 0 sliding glass doors, 1 lattice before glass, 2 paper screens, 3 a row of glass screens, 4 a wall.
    void bay(const Frame &f,int what,float u,float y,float v,float way,float w,float h) {
        const float in=v-way*.07f;
        if(what==4) {
            f.panel(f.pt(u-w/2,y,in),f.pt(u+w/2,y,in),f.pt(u-w/2,y+h,in),f.pt(u+w/2,y+h,in),lime,Scenery::Render);
            f.box(u,y,v-way*.03f,w,.62f,.05f,dark,Scenery::Timber);
            return;
        }
        // Frame of the sliding screens: rails above and below, one stile in the middle.
        for(float q:{0.f,h-.06f}) f.box(u,y+q,v-way*.035f,w,.06f,.07f,dark,Scenery::Timber);
        if(what==2) {
            plate(f,Shoji,u-w/4,y+.42f,in,way,w/2-.02f,h-.48f);
            plate(f,Shoji,u+w/4,y+.42f,in,way,w/2-.02f,h-.48f);
            f.box(u,y+.06f,v-way*.055f,w,.37f,.035f,dark,Scenery::Timber);
            slat(f,u,y,y+h,in,way,.055f,.045f);
            return;
        }
        Scenery::pane(f,u,y+.06f,in,way,w,h-.12f,2);
        for(float e:{-w/2+.025f,0.f,w/2-.025f}) slat(f,u+e,y,y+h,in,way,.05f,.035f);
        if(what==1) {
            const int n=std::max(4,int(w/.105f));
            for(int i=0;i<n;i++) slat(f,u-w/2+w*(i+.5f)/n,y+.05f,y+h-.05f,v-way*.005f,way,.034f,.032f);
            for(float q:{.34f,.66f}) f.box(u,y+h*q,v-way*.012f,w,.035f,.02f,dark,Scenery::Timber);
        } else for(float q:{.25f,.5f,.75f}) f.box(u,y+h*q,v-way*.055f,w,.024f,.024f,dark,Scenery::Timber);
    }
    // A wooden house with its long side to the street. storeys from one to three, balconies on inns.
    struct House { float half,deep; int storeys; bool inn; float rise,sag; P wall; };
    void house(const Frame &f,const House &h,int id) {
        const float ground=2.95f,floor=2.70f,top=ground+floor*(h.storeys-1)+(h.storeys>1?.12f:.25f),over=1.15f;
        const int bays=std::max(3,int(roundf(2*h.half/1.84f)));
        const float w=2*h.half/bays,v=h.deep;
        const Frame g=Scenery::turned(f);
        f.box(0,-1.2f,0,2*h.half+.34f,1.48f,2*h.deep+.34f,{1,1,1},Scenery::Masonry);
        // Back and gable ends: boards below, lime above, posts and rails between.
        std::vector<Hole> rear;
        for(int i=1;i<bays;i+=2) for(int k=0;k<h.storeys;k++) rear.push_back({-h.half+w*(i+.5f),1.05f+(k?ground+floor*(k-1):0),1.15f,1.05f,.10f});
        Scenery::wall(f,-h.half,h.half,.26f,top,-v,-1,rear,h.wall,Scenery::Render);
        for(auto &q:rear) Scenery::window(f,q.u,q.y,-v,-1,q.w,q.h,2,dark,true,.09f);
        for(float e:{-1.f,1.f}) {
            std::vector<Hole> side;
            for(int k=0;k<h.storeys;k++) side.push_back({.6f*(k%2?-1:1),1.10f+(k?ground+floor*(k-1):0),1.30f,1.05f,.10f});
            Scenery::wall(g,-v,v,.26f,top,e*h.half,e,side,h.wall,Scenery::Render,top+h.rise*v/(v+over)-.12f);
            for(auto &q:side) Scenery::window(g,q.u,q.y,e*h.half,e,q.w,q.h,2,dark,true,.09f);
            // Charred boards keep the splash off the lime.
            for(auto [a,b]:Scenery::solidParts(-v,v,1.0f,1.2f,side,.1f)) {
                const int n=std::max(1,int((b-a)/.21f));
                for(int i=0;i<n;i++) g.box(a+(b-a)*(i+.5f)/n,.27f,e*(h.half+.018f),(b-a)/n-.012f,1.72f,.030f,black,Scenery::Paint);
            }
            for(int i=0;i<=4;i++) g.box(-v+2*v*i/4,.26f,e*(h.half+.035f),.13f,top-.26f+(i==2?h.rise*.72f:0),.09f,dark,Scenery::Timber);
            for(int k=0;k<h.storeys;k++) g.box(0,(k?ground+floor*(k-1)+.02f:1.99f),e*(h.half+.045f),2*v,.16f,.09f,dark,Scenery::Timber);
            g.box(0,top-.10f,e*(h.half+.05f),2*v+.2f,.22f,.12f,dark,Scenery::Timber);
        }
        // The front: posts, a lintel and what stands between them.
        const int door=h.inn?bays/2:1+int(luck(f.base.x)*(bays-2));
        for(int k=0;k<h.storeys;k++) {
            const float y=k?ground+floor*(k-1)+.14f:.28f,open=k?2.02f:2.05f,end=k+1<h.storeys?ground+floor*k:top;
            Scenery::wall(f,-h.half,h.half,y+open+.10f,end,v-.03f,1,{},h.wall,Scenery::Render);
            f.box(0,y+open,v-.01f,2*h.half,.16f,.15f,dark,Scenery::Timber);
            f.box(0,y-.10f,v-.01f,2*h.half,.12f,.15f,dark,Scenery::Timber);
            for(int i=0;i<=bays;i++) f.box(-h.half+w*i,y-.02f,v-.01f,.14f,end-y+.02f,.14f,dark,Scenery::Timber);
            for(int i=0;i<bays;i++) {
                const float u=-h.half+w*(i+.5f),q=luck(f.base.x*.37f+i,k*3.f+id);
                int what=k?(h.inn?(q<.55f?2:3):(q<.45f?1:q<.8f?2:4)):i==door?0:h.inn?(q<.5f?1:q<.8f?3:2):(q<.42f?1:q<.62f?2:q<.9f?0:4);
                bay(f,what,u,y,v,1,w-.14f,open);
            }
            if(!k || !h.inn) continue;
            // A balcony along the rooms: boards on joists, a rail with thin bars and posts up to the roof.
            const float out=.98f;
            for(int i=0;i<6;i++) f.box(0,y-.11f,v+.10f+out*(i+.5f)/6,2*h.half-.1f,.035f,out/6-.012f,dark,Scenery::Timber);
            for(int i=0;i<=bays;i++) Scenery::beam(f,{-h.half+w*i,y-.19f,v-.1f},{-h.half+w*i,y-.19f,v+out+.12f},{.045f,0,0},{0,.06f,0},dark,Scenery::Timber);
            f.box(0,y+.74f,v+out+.06f,2*h.half+.1f,.055f,.085f,dark,Scenery::Timber);
            for(float q:{.06f,.50f}) f.box(0,y+q,v+out+.06f,2*h.half,.045f,.045f,dark,Scenery::Timber);
            const int bars=int(2*h.half/.16f);
            for(int i=0;i<bars;i++) slat(f,-h.half+2*h.half*(i+.5f)/bars,y+.10f,y+.50f,v+out+.045f,1,.022f,.022f);
            for(int i=0;i<=bays;i+=2) f.box(-h.half+w*i,y-.1f,v+out+.06f,.10f,(k+1<h.storeys?floor-.5f:end-y+.02f),.10f,dark,Scenery::Timber);
        }
        // A skirt of tiles over the ground floor, and over every further floor of a tall inn.
        for(int k=1;k<h.storeys;k++) {
            const float y=ground+floor*(k-1)-.30f,out=h.inn?1.55f:1.15f;
            roof(f,h.half+.35f,out,y-.16f,.42f,0,v,v,1);
            f.box(0,y+.24f,v+.05f,2*h.half+.5f,.12f,.14f,tile);
            for(int i=0;i<=bays;i+=2) Scenery::beam(f,{-h.half+w*i,y-.75f,v+.04f},{-h.half+w*i,y-.30f,v+out*.72f},{.035f,0,0},{0,.045f,0},dark,Scenery::Timber);
        }
        const float reach=v+over+(h.inn?.25f:0);
        roof(f,h.half+.85f,reach,top-.28f,h.rise,h.sag,0,v);
        ridge(f,h.half+.85f,top-.28f+h.rise,0,h.inn?1.25f:1);
        barge(f,h.half+.85f,reach,top-.28f,h.rise,h.sag,0);
        for(float s:{-1.f,1.f}) {
            for(float e:{-.62f,0.f,.62f}) Scenery::beam(f,{s*(h.half-.1f),top-.42f+h.rise*(1-fabsf(e)),e*reach},{s*(h.half+.95f),top-.42f+h.rise*(1-fabsf(e)),e*reach},{0,0,.07f},{0,.085f,0},dark,Scenery::Timber);
            // Half pipes of copper and a chain of cups instead of a downpipe.
            const float u=s*(h.half+.55f),y=top-.36f;
            for(int i=0;i<12;i++) Scenery::lathe(f,u,reach-.02f,{{.020f,y-.22f*i-.17f},{.048f,y-.22f*i-.02f},{.044f,y-.22f*i-.02f},{.016f,y-.22f*i-.15f}},{.16f,.10f,.06f},Scenery::Plain,7);
        }
        Scenery::gutter(Scenery::turned(f),reach+.05f,top-.35f,-h.half-.8f,h.half+.8f,1);
        // Threshold of stone, lanterns below the eaves, cloth in the door.
        const float at=-h.half+w*(door+.5f);
        f.box(at,-.35f,v+.55f,w+.35f,.50f,.62f,{1,1,1},Scenery::Concrete);
        f.box(at,-.35f,v+1.0f,w+.75f,.36f,.42f,{1,1,1},Scenery::Concrete);
        const Cell cloth[]={NorenShop,NorenRed,NorenBath};
        noren(f,h.inn?NorenShop:cloth[id%3],at,2.18f,v+.13f,1,w-.1f,.78f);
        const Cell skin=h.inn?LanternMaple:id%3==1?LanternRed:LanternWhite;
        const int lanterns=h.inn?int(h.half/2):2;
        for(int i=0;i<lanterns;i++) {
            const float u=lanterns==2?at+(i?1:-1)*(w*.5f+.32f):-h.half+2*h.half*(i+.5f)/lanterns;
            lantern(f,skin,u,2.36f,v+.92f,h.inn?.19f:.22f,h.inn?.50f:.56f);
        }
        // An outdoor unit behind the house, a bench and pots in front.
        Scenery::setDown(f,"exterior_aircon_unit",h.half*.55f,-v-.55f,0,-1);
        if(id%2) Scenery::setDown(f,"painted_wooden_bench",at+(at>0?-1:1)*2.1f,v+.72f,0,1);
        for(int i=0;i<2+id%2;i++) {
            const float u=(i%2?-1:1)*(h.half-.55f-.7f*(i/2));
            if(fabsf(u-at)<w*.5f+.5f) continue;
            Scenery::lathe(f,u,v+.66f,{{.14f,-.18f},{.19f,.10f},{.22f,.24f},{.235f,.26f},{.205f,.26f},{.19f,.19f},{0,.18f}},i%2?P{.10f,.14f,.19f}:P{.26f,.13f,.075f},Scenery::Plain,14);
            Scenery::bush(f,u,.18f,v+.66f,.30f,.42f+.25f*luck(u,id),i%2?1:3,10,.05f);
        }
    }
    // A board that hangs on the wall above the street, slightly tilted, in a frame.
    void board(const Frame &f,Cell c,float u,float y,float v,float w,float h) {
        Scenery::beam(f,{u-w/2,y+h/2,v+.04f},{u+w/2,y+h/2,v+.04f},{0,-.012f,.05f},{0,h/2,.0f},dark,Scenery::Timber);
        print(f,c,{u+w/2-.05f,y+h-.04f,v+.105f},{u-w/2+.05f,y+h-.04f,v+.105f},{u+w/2-.05f,y+.04f,v+.105f},{u-w/2+.05f,y+.04f,v+.105f},{0,0,1});
        for(float e:{-1.f,1.f}) {f.box(u+e*(w/2+.02f),y-.04f,v+.06f,.07f,h+.08f,.13f,black); f.box(u,y+(e>0?h:0)-.035f,v+.06f,w+.1f,.07f,.13f,black);}
    }
    // A sign on edge that drivers can read from both sides.
    void banner(const Frame &f,Cell c,float u,float y,float v,float w,float h) {
        const Frame g=Scenery::turned(f);
        // In the turned frame +u is +v of f and +v is -u of f.
        for(float e:{-1.f,1.f}) plate(g,c,v,y,-u+e*.048f,e,w,h);
        f.box(u,y-.05f,v,.085f,.05f,w+.1f,black);
        f.box(u,y+h,v,.085f,.05f,w+.1f,black);
        for(float e:{-1.f,1.f}) f.box(u,y-.05f,v+e*(w/2+.025f),.085f,h+.1f,.05f,black);
        for(float q:{y+.25f,y+h-.25f}) Scenery::rod(f,{u,q,v-w/2},{u,q,v-w/2-.32f},.018f,black);
    }
    void shop(const Frame &f,int id) {
        const P walls[]={lime,ochre,{.66f,.63f,.56f}};
        const House h{5,4.4f-.15f,2,false,2.45f,.10f,walls[id%3]};
        house(f,h,id);
        const Cell boards[]={BoardGift,BoardSoba,BoardGift,BoardSoba};
        const Cell ups[]={UpTea,UpSake,UpInn,UpSpa};
        const int k=id%4;
        board(f,boards[k],0,3.42f,h.deep+.62f,k%2?3.3f:2.3f,k%2?1.05f:1.1f);
        for(float u:{-.9f,.9f}) Scenery::rod(f,{u,3.5f,h.deep},{u,3.5f,h.deep+.62f},.02f,black);
        banner(f,ups[(id/2)%4],(id%2?1:-1)*(h.half-.25f),3.15f,h.deep+.95f,.62f,1.5f);
        // Goods on steps before the window.
        const float side=luck(f.base.x)<.5f?-1.f:1.f;
        for(int i=0;i<2;i++) f.box(side*3.2f,.02f+.30f*i,h.deep+.95f-.30f*i,2.0f,.05f,.34f,{.24f,.118f,.058f},Scenery::Timber);
        for(float u:{-.95f,.95f}) f.box(side*3.2f+u,-.18f,h.deep+.80f,.05f,.52f,.56f,{.24f,.118f,.058f},Scenery::Timber);
        if(id%3==0) f.prop("wooden_crate_01",{side*3.2f-.5f,.07f,h.deep+.95f},0,1,.8f);
        if(id%3==1) f.prop("cardboard_box_01",{side*3.2f+.4f,.37f,h.deep+.65f},1,.4f,.8f);
        if(id%3==2) f.prop("plastic_crate_01",{side*3.2f+.1f,.07f,h.deep+.95f},0,1);
        if(id%4==1) Scenery::guest(f,side*-3.f,-.14f,h.deep+1.5f,.4f,1,false);
    }
    void ryokan(const Frame &f,int id,bool tall) {
        const House h{tall?15.f:10.5f,tall?5.45f:4.85f,tall?3:2,true,tall?3.5f:3.0f,.22f,tall?ochre:lime};
        house(f,h,id);
        // The porch has a gable of its own that faces the street.
        const float v=h.deep+1.95f,wide=tall?3.1f:2.5f;
        const Frame p{f.m,f.pt(-h.half+2*h.half/std::max(3,int(roundf(2*h.half/1.84f)))*(std::max(3,int(roundf(2*h.half/1.84f)))/2+.5f),0,v),f.x,f.z,f.parts};
        for(float e:{-1.f,1.f}) for(float z:{-.9f,1.25f}) {
            p.box(e*(wide-.65f),-.1f,z,.20f,3.28f,.20f,dark,Scenery::Timber);
            Scenery::lathe(p,e*(wide-.65f),z,{{.22f,-.4f},{.22f,-.06f},{.16f,.02f},{0,.03f}},granite,Scenery::Plain,10);
        }
        for(float z:{-.9f,1.25f}) Scenery::beam(p,{-wide+.3f,3.05f,z},{wide-.3f,3.05f,z},{0,0,.07f},{0,.12f,0},dark,Scenery::Timber);
        const Frame q=Scenery::turned(p);
        // In the turned frame the ridge runs along the depth of the porch.
        roof(q,1.95f,wide+.35f,3.02f,1.45f,.16f,0,wide-.65f);
        ridge(q,1.95f,4.47f,0,1.1f);
        barge(q,1.95f,wide+.35f,3.02f,1.45f,.16f,0);
        p.panel(p.pt(-wide+.4f,3.10f,1.28f),p.pt(wide-.4f,3.10f,1.28f),p.pt(-.05f,4.28f,1.28f),p.pt(.05f,4.28f,1.28f),lime,Scenery::Render);
        board(p,BoardRyokan,0,3.14f,1.36f,tall?3.3f:2.8f,tall?.82f:.70f);
        for(float e:{-1.f,1.f}) lantern(p,LanternMaple,e*(wide-.65f),2.72f,1.62f,.26f,.66f);
        p.box(0,-.35f,-.2f,2*wide-.5f,.47f,3.0f,{1,1,1},Scenery::Paving);
        banner(f,UpInn,h.half-.3f,3.3f,h.deep+1.7f,.80f,1.75f);
        banner(f,UpSpa,-h.half+.3f,3.3f,h.deep+1.7f,.80f,1.75f);
        for(float u:{-h.half*.72f,h.half*.72f}) stone(f,u,-.17f,h.deep+1.5f,1.0f);
    }
    void bath(const Frame &f,int id) {
        const House h{10,5.4f,1,false,4.1f,.34f,lime};
        house(f,h,id);
        const float v=h.deep+1.6f;
        const Frame p{f.m,f.pt(0,0,v),f.x,f.z,f.parts},q=Scenery::turned(p);
        for(float e:{-3.2f,3.2f}) for(float z:{-.6f,1.1f}) p.box(e,-.1f,z,.24f,3.9f,.24f,dark,Scenery::Timber);
        for(float z:{-.6f,1.1f}) Scenery::beam(p,{-3.7f,3.62f,z},{3.7f,3.62f,z},{0,0,.09f},{0,.15f,0},dark,Scenery::Timber);
        roof(q,2.1f,4.5f,3.55f,2.0f,.30f,0,3.2f);
        ridge(q,2.1f,5.55f,0,1.3f);
        barge(q,2.1f,4.5f,3.55f,2.0f,.30f,0);
        p.panel(p.pt(-3.7f,3.7f,1.14f),p.pt(3.7f,3.7f,1.14f),p.pt(-.05f,5.3f,1.14f),p.pt(.05f,5.3f,1.14f),lime,Scenery::Render);
        board(p,BoardOnsen,0,3.72f,1.24f,4.4f,1.1f);
        noren(p,NorenBath,0,2.75f,.2f,1,3.6f,1.35f);
        for(float e:{-1.f,1.f}) {lantern(p,LanternWhite,e*2.35f,3.05f,1.3f,.34f,.86f); stone(f,e*6.5f,-.17f,h.deep+1.6f,1.15f);}
        p.box(0,-.37f,.1f,7.4f,.50f,3.3f,{1,1,1},Scenery::Paving);
        banner(f,UpBath,-9.4f,2.2f,h.deep+1.3f,.85f,1.9f);
        // The chimney of the boiler is the landmark of the village.
        Scenery::lathe(f,6.8f,-3.2f,{{.62f,0},{.60f,1.2f},{.46f,8},{.40f,15.2f},{.47f,15.3f},{.47f,15.6f},{.40f,15.65f},{.33f,15.6f},{.33f,14.9f}},{.40f,.385f,.36f},Scenery::Plain,18);
        for(float y:{4.f,8.f,12.f}) Scenery::lathe(f,6.8f,-3.2f,{{.52f-.012f*y+.09f,y},{.52f-.012f*y+.11f,y+.03f},{.52f-.012f*y+.11f,y+.09f},{.52f-.012f*y+.09f,y+.12f}},black,Scenery::Plain,18);
        plate(f,UpBath,6.8f,9.2f,-3.2f+.52f,1,.72f,2.6f);
    }
    // Open roof on posts over a basin of warm water where people put their feet.
    void footbath(const Frame &f,int id) {
        for(float u:{-5.2f,0.f,5.2f}) for(float v:{-2.5f,2.5f}) {
            f.box(u,-.1f,v,.20f,3.05f,.20f,dark,Scenery::Timber);
            Scenery::lathe(f,u,v,{{.24f,-.4f},{.24f,-.05f},{.17f,.03f},{0,.04f}},granite,Scenery::Plain,10);
            for(float e:{-1.f,1.f}) if(fabsf(u+e)<5.3f) Scenery::beam(f,{u,2.30f,v},{u+e*.75f,2.90f,v},{0,0,.045f},{0,.05f,0},dark,Scenery::Timber);
        }
        for(float v:{-2.5f,2.5f}) Scenery::beam(f,{-5.7f,3.0f,v},{5.7f,3.0f,v},{0,0,.08f},{0,.11f,0},dark,Scenery::Timber);
        for(float u:{-5.2f,0.f,5.2f}) Scenery::beam(f,{u,3.0f,-2.9f},{u,3.0f,2.9f},{.07f,0,0},{0,.10f,0},dark,Scenery::Timber);
        roof(f,6.3f,3.6f,2.95f,1.9f,.16f,0,2.5f);
        ridge(f,6.3f,4.85f,0);
        barge(f,6.3f,3.6f,2.95f,1.9f,.16f,0);
        f.box(0,-.6f,0,11.6f,.58f,6.4f,{1,1,1},Scenery::Paving);
        // Basin: a rim of squared stones, water below its edge, benches of wood on top.
        for(float e:{-1.f,1.f}) {
            for(int i=0;i<9;i++) f.box(-3.95f+.985f*i,-.05f,e*1.05f,.965f,.47f,.34f,{1,1,1},Scenery::Masonry);
            f.box(e*4.42f,-.05f,0,.34f,.47f,2.44f,{1,1,1},Scenery::Masonry);
            f.box(0,.42f,e*1.28f,8.9f,.055f,.46f,{.24f,.118f,.058f},Scenery::Timber);
        }
        pools.push_back({f.pt(0,.30f,0),{f.x,0,f.z},4.3f,.95f});
        for(int i=0;i<4;i++) Scenery::guest(f,-3.3f+2.1f*i+.3f*luck(id,i),.47f,(i%2?-1:1)*1.33f,0,i%2?1.f:-1.f);
        Scenery::rod(f,{4.42f,.5f,-.4f},{4.42f,1.05f,-.4f},.06f,dark,Scenery::Timber);
        Scenery::rod(f,{4.42f,1.0f,-.4f},{3.75f,.88f,-.4f},.045f,{.20f,.22f,.10f});
        board(f,SignFoot,0,2.28f,2.62f,2.2f,.62f);
        for(float u:{-2.6f,2.6f}) lantern(f,LanternWhite,u,2.72f,2.75f,.20f,.52f);
    }
    // A lantern cut from granite: base, shaft, light chamber with paper windows, roof and bud.
    void stone(const Frame &f,float u,float y,float v,float k) {
        using S=Scenery;
        S::lathe(f,u,v,{{.40f*k,y-.4f},{.40f*k,y+.10f*k},{.34f*k,y+.17f*k},{.20f*k,y+.24f*k},{.135f*k,y+.30f*k},{.125f*k,y+.62f*k},{.155f*k,y+.66f*k},{.125f*k,y+.70f*k},{.135f*k,y+1.02f*k},{.20f*k,y+1.08f*k},{.34f*k,y+1.17f*k},{.34f*k,y+1.25f*k},{0,y+1.26f*k}},granite,S::Plain,6);
        for(int i=0;i<4;i++) {
            const float a=1.5707963f*i+.7853982f,c=cosf(a)*.23f*k,s=sinf(a)*.23f*k;
            f.box(u+c,y+1.25f*k,v+s,.085f*k,.36f*k,.085f*k,granite);
        }
        for(float e:{-1.f,1.f}) {
            plate(f,Paper,u,y+1.27f*k,v+e*.165f*k,e,.27f*k,.32f*k);
            print(f,Paper,{u+e*.165f*k,y+1.59f*k,v+e*.135f*k},{u+e*.165f*k,y+1.59f*k,v-e*.135f*k},{u+e*.165f*k,y+1.27f*k,v+e*.135f*k},{u+e*.165f*k,y+1.27f*k,v-e*.135f*k},{e,0,0});
        }
        S::lathe(f,u,v,{{.20f*k,y+1.60f*k},{.47f*k,y+1.64f*k},{.50f*k,y+1.71f*k},{.30f*k,y+1.80f*k},{.14f*k,y+1.93f*k},{.07f*k,y+1.97f*k},{.085f*k,y+2.03f*k},{.075f*k,y+2.11f*k},{0,y+2.20f*k}},granite,S::Plain,6);
    }
    // Gate of a shrine, high enough to walk through. The top beam curves up at its ends.
    void torii(const Frame &f,float u,float v,float h,float w) {
        for(float e:{-1.f,1.f}) {
            const float a=e*w*.5f,lean=e*.055f*h;
            for(int k=0;k<4;k++) Scenery::rod(f,{u+a+lean*(1-k*.25f),h*.25f*k-.2f*(k==0),v},{u+a+lean*(1-(k+1)*.25f),h*.25f*(k+1),v},.040f*h-.002f*h*k,red);
            Scenery::lathe(f,u+a+lean,v,{{.066f*h,-.4f},{.066f*h,.09f*h},{.055f*h,.10f*h},{0,.101f*h}},black,Scenery::Plain,16);
        }
        Scenery::beam(f,{u-w*.68f,h*.76f,v},{u+w*.68f,h*.76f,v},{0,0,.030f*h},{0,.038f*h,0},red,Scenery::Plain);
        for(int k=-4;k<4;k++) {
            auto y=[&](int i) {const float t=i/4.f; return h*(.985f+.05f*t*t);};
            const float a=u+w*.82f*k/4,b=u+w*.82f*(k+1)/4;
            Scenery::beam(f,{a,y(k),v},{b,y(k+1),v},{0,0,.038f*h},{0,.040f*h,0},red,Scenery::Plain,k==-4 || k==3);
            Scenery::beam(f,{a,y(k)+.060f*h,v},{b,y(k+1)+.060f*h,v},{0,0,.055f*h},{0,.020f*h,0},black,Scenery::Plain,k==-4 || k==3);
        }
        f.box(u,h*.80f,v,.13f*h,.15f*h,.05f*h,black);
        plate(f,Crest,u,h*.81f,v+.027f*h,1,.10f*h,.13f*h);
        // A rope of straw with paper strips.
        for(int k=0;k<12;k++) {
            auto at=[&](int i) {const float t=i/6.f-1; return P{u+w*.47f*t,h*.71f-.05f*h*(1-t*t),v};};
            const P a=at(k),b=at(k+1);
            Scenery::rod(f,a,b,.016f*h*(1.2f-.5f*fabsf(k/6.f-1)),{.42f,.32f,.15f});
            if(k%3==1) print(f,Paper,{a.x-.05f,a.y-.05f,v+.01f},{a.x+.05f,a.y-.05f,v+.01f},{a.x-.01f,a.y-.42f,v+.03f},{a.x+.09f,a.y-.42f,v+.03f},{0,0,1});
        }
    }
    void shrine(const Frame &f,int id) {
        torii(f,0,5.3f,4.4f,3.9f);
        // Path of flat stones to the small hall on its terrace.
        for(int i=0;i<7;i++) for(float e:{-.62f,0.f,.62f}) f.box(e,-.5f,4.9f-i*.86f,.60f,.45f,.84f,{1,1,1},Scenery::Paving);
        f.box(0,-1,-3.4f,8.4f,1.62f,5.2f,{1,1,1},Scenery::Masonry);
        f.box(0,.60f,-3.4f,8.6f,.10f,5.4f,{1,1,1},Scenery::Concrete);
        for(int i=0;i<4;i++) f.box(0,-.4f,-.62f+.32f*(3-i)-.32f,2.4f,.55f+.155f*i,.34f,{1,1,1},Scenery::Concrete);
        const Frame p{f.m,f.pt(0,.70f,-3.6f),f.x,f.z,f.parts};
        for(float u:{-2.3f,-.8f,.8f,2.3f}) for(float v:{-1.6f,1.6f}) p.box(u,0,v,.19f,2.95f,.19f,red,Scenery::Paint);
        for(float v:{-1.6f,1.6f}) {Scenery::beam(p,{-2.7f,2.72f,v},{2.7f,2.72f,v},{0,0,.08f},{0,.12f,0},red,Scenery::Paint); p.box(0,.02f,v,4.8f,.14f,.15f,red,Scenery::Paint);}
        for(float e:{-1.f,1.f}) {
            const Frame g=Scenery::turned(p);
            g.panel(g.pt(-1.6f,.1f,e*2.28f),g.pt(1.6f,.1f,e*2.28f),g.pt(-1.6f,2.7f,e*2.28f),g.pt(1.6f,2.7f,e*2.28f),lime,Scenery::Render);
            Scenery::beam(g,{-2.0f,2.72f,e*2.3f},{2.0f,2.72f,e*2.3f},{0,0,.08f},{0,.12f,0},red,Scenery::Paint);
            bay(p,1,e*1.55f,.16f,1.6f,1,1.3f,2.3f);
        }
        p.panel(p.pt(-2.3f,.1f,-1.6f),p.pt(2.3f,.1f,-1.6f),p.pt(-2.3f,2.7f,-1.6f),p.pt(2.3f,2.7f,-1.6f),lime,Scenery::Render);
        bay(p,2,0,.16f,1.45f,1,1.4f,2.3f);
        roof(p,3.5f,3.3f,2.75f,2.5f,.42f,0,1.6f);
        ridge(p,3.5f,5.25f,0,1.25f);
        barge(p,3.5f,3.3f,2.75f,2.5f,.42f,0);
        // Offering box and a thick rope below the eaves.
        p.box(0,.02f,2.35f,1.3f,.62f,.55f,{.24f,.118f,.058f},Scenery::Timber);
        for(int i=0;i<9;i++) p.box(-.52f+.13f*i,.64f,2.35f,.045f,.035f,.50f,dark,Scenery::Timber);
        for(int k=0;k<10;k++) {auto at=[&](int i) {const float t=i/5.f-1; return P{2.1f*t,2.52f-.24f*(1-t*t),1.78f};}; Scenery::rod(p,at(k),at(k+1),.085f*(1.25f-.6f*fabsf((k+.5f)/5-1)),{.42f,.32f,.15f});}
        for(float e:{-1.f,1.f}) {stone(f,e*2.6f,-.17f,3.1f,1.1f); stone(f,e*2.6f,-.17f,.9f,1.1f); lantern(p,LanternMaple,e*2.3f,2.35f,2.35f,.20f,.52f);}
        banner(f,UpPass,-4.6f,.9f,4.4f,.70f,1.5f);
        f.box(-4.6f,-.5f,4.0f,.12f,3.0f,.12f,dark,Scenery::Timber);
        if(id) Scenery::guest(f,1.1f,-.05f,2.2f,0,-1,false);
    }
    // Big parasol of oiled paper over a bench with a red cloth.
    void parasol(const Frame &f,float u,float v,float turn) {
        const float y=2.45f,r=1.45f;
        Scenery::rod(f,{u,-.2f,v},{u,y+.34f,v},.026f,dark);
        Scenery::lathe(f,u,v,{{.19f,-.3f},{.19f,-.02f},{.11f,.05f},{.04f,.07f}},granite,Scenery::Plain,10);
        constexpr int sides=16;
        for(int k=0;k<sides;k++) for(int j=0;j<2;j++) {
            auto at=[&](int i,float t) {const float a=6.2831853f*i/sides+turn; return P{u+r*t*cosf(a),y+.34f-.40f*t-.14f*t*t,v+r*t*sinf(a)};};
            const float t0=j?.5f:.03f,t1=j?1.f:.5f,a=6.2831853f*(k+.5f)/sides+turn;
            print(f,Umbrella,at(k,t0),at(k+1,t0),at(k,t1),at(k+1,t1),{.45f*cosf(a),1,.45f*sinf(a)},{float(k%8)/8,float(k%8+1)/8},{t0,t1});
            if(!j) Scenery::rod(f,at(k,.05f),{at(k,.97f).x,at(k,.97f).y-.02f,at(k,.97f).z},.007f,dark);
        }
        const float c=cosf(turn),s=sinf(turn);
        const Frame b{f.m,f.pt(u+c*.2f,-.15f,v+.95f),f.x*c-f.z*s,f.z*c+f.x*s,f.parts};
        for(float e:{-.72f,.72f}) for(float z:{-.27f,.27f}) b.box(e,0,z,.07f,.42f,.07f,dark,Scenery::Timber);
        b.box(0,.40f,0,1.8f,.045f,.78f,dark,Scenery::Timber);
        b.box(0,.445f,0,1.5f,.014f,.80f,{.33f,.020f,.013f},Scenery::Canvas);
        for(float e:{-1.f,1.f}) b.panel(b.pt(-.75f,.25f,e*.404f),b.pt(.75f,.25f,e*.404f),b.pt(-.75f,.452f,e*.402f),b.pt(.75f,.452f,e*.402f),{.33f,.020f,.013f},Scenery::Canvas);
        Scenery::guest(b,-.35f,.46f,.10f,0,1);
        if(luck(u,v)>.4f) Scenery::guest(b,.38f,.46f,.10f,0,1);
    }
    void tea(const Frame &f,int id) {
        const House h{9,4.45f,1,false,3.5f,.20f,ochre};
        house(f,h,id);
        board(f,BoardTea,0,2.62f,h.deep+.95f,3.6f,1.0f);
        for(float u:{-1.5f,1.5f}) Scenery::rod(f,{u,3.5f,h.deep+.9f},{u,2.7f,h.deep+1.02f},.02f,black);
        banner(f,UpTea,8.6f,1.9f,h.deep+1.45f,.7f,1.45f);
        banner(f,UpPass,-8.6f,1.9f,h.deep+1.45f,.7f,1.45f);
        for(float u:{-7.f,-3.6f,3.6f,7.f}) parasol(f,u,h.deep+2.6f,.25f*sinf(u));
        for(float u:{-9.8f,9.8f}) stone(f,u,-.17f,h.deep+1.2f,1.2f);
    }
    // Drinks machines below a small roof, a bench, a map for walkers and the stop of the bus.
    void rest(const Frame &f,int id) {
        f.box(0,-.6f,.1f,9.8f,.60f,4.6f,{1,1,1},Scenery::Concrete);
        for(float u:{-4.3f,1.1f}) for(float v:{-1.3f,1.2f}) f.box(u,-.05f,v,.13f,2.60f,.13f,dark,Scenery::Timber);
        for(float v:{-1.3f,1.2f}) Scenery::beam(f,{-4.7f,2.50f,v},{1.5f,2.50f,v},{0,0,.06f},{0,.08f,0},dark,Scenery::Timber);
        const Frame r{f.m,f.pt(-1.6f,0,0),f.x,f.z,f.parts};
        roof(r,3.25f,2.0f,2.48f,.85f,0,0,1.25f);
        ridge(r,3.25f,3.33f,0,.8f);
        for(int i=0;i<3;i++) {
            // Cabinet with a raised frame round the lit window, feet and a wire guard for the cans.
            const float u=-3.5f+1.25f*i;
            const P coat=(i+id)%2?P{.70f,.71f,.71f}:P{.40f,.020f,.016f};
            f.box(u,.10f,-.62f,1.08f,1.83f,.74f,coat);
            plate(f,(i+id)%2?VendingWhite:VendingRed,u,.12f,-.240f,1,1.04f,1.79f);
            for(float e:{-.50f,.50f}) f.box(u+e,.12f,-.235f,.035f,1.79f,.03f,coat);
            f.box(u,1.90f,-.235f,1.04f,.035f,.05f,coat);
            for(float e:{-.42f,.42f}) f.box(u+e,0,-.62f,.10f,.11f,.55f,black);
        }
        // A bin with two round openings.
        f.box(.25f,0,-.62f,.46f,.95f,.50f,{.10f,.22f,.36f});
        for(float e:{-.10f,.10f}) Scenery::rod(f,{.25f+e,.72f,-.40f},{.25f+e,.72f,-.355f},.062f,black);
        Scenery::setDown(f,"painted_wooden_bench",-1.6f,.95f,0,1);
        // The map stands on two posts below a strip of roof.
        for(float e:{-.95f,.95f}) f.box(3.0f+e,-.4f,-.4f,.11f,2.45f,.11f,dark,Scenery::Timber);
        f.box(3.0f,.78f,-.4f,1.78f,.94f,.06f,dark,Scenery::Timber);
        plate(f,Chart,3.0f,.81f,-.335f,1,1.72f,.88f);
        f.box(3.0f,2.02f,-.36f,2.3f,.06f,.42f,dark,Scenery::Timber);
        pole(f,4.55f,1.5f,SignBus,2.05f,.56f);
    }
    // A road sign on a white tube. The back shows the folded sheet and its clamps.
    void pole(const Frame &f,float u,float v,Cell c,float y,float size) {
        Scenery::rod(f,{u,-.5f,v},{u,y+size+.05f,v},.030f,white);
        Scenery::lathe(f,u,v,{{.030f,y+size+.05f},{.032f,y+size+.06f},{0,y+size+.075f}},white,Scenery::Plain,9);
        plate(f,c,u,y,v+.046f,1,size,size);
        plate(f,Grey,u,y,v+.034f,-1,size,size);
        for(float q:{y+size*.2f,y+size*.75f}) f.box(u,q,v+.015f,.10f,.04f,.075f,grey);
    }
    // Tapered concrete pole with cross-arms, insulators and sometimes a transformer. Returns where its wires are fixed.
    static std::vector<P> mast(const Frame &f,bool drum) {
        for(int k=0;k<4;k++) Scenery::rod(f,{0,-.6f+2.5f*k,0},{0,-.6f+2.5f*(k+1),0},.155f-.017f*k,{.40f,.39f,.365f});
        for(int k=0;k<9;k++) Scenery::rod(f,{0,2.2f+.75f*k,k%2?-.14f:.14f},{0,2.2f+.75f*k,k%2?-.33f:.33f},.011f,Scenery::zinc);
        std::vector<P> ends;
        for(float y:{8.7f,8.05f}) {
            f.box(0,y,.0f,.085f,.085f,y>8.5f?1.75f:1.35f,Scenery::zinc);
            for(float v:y>8.5f?std::vector<float>{-.78f,0.f,.78f}:std::vector<float>{-.58f,.58f}) {
                Scenery::lathe(f,0,v,{{.018f,y+.08f},{.05f,y+.12f},{.032f,y+.15f},{.05f,y+.19f},{.028f,y+.23f},{0,y+.25f}},{.62f,.62f,.58f},Scenery::Plain,8);
                ends.push_back(f.pt(0,y+.25f,v));
            }
        }
        for(float y:{6.9f,6.5f}) ends.push_back(f.pt(0,y,.17f));
        if(drum) {
            Scenery::lathe(f,0,.52f,{{0,6.98f},{.27f,7.0f},{.285f,7.06f},{.285f,7.72f},{.25f,7.79f},{0,7.82f}},{.33f,.34f,.345f},Scenery::Plain,16);
            f.box(0,7.1f,.24f,.08f,.55f,.10f,Scenery::zinc);
            for(float e:{-.12f,.12f}) Scenery::rod(f,{e,7.8f,.52f},{e,8.05f,.52f},.028f,{.30f,.16f,.09f});
        }
        return ends;
    }
    static void wire(const Frame &w,P a,P b,float sag,float r) {
        constexpr int parts=8;
        auto at=[&](int k) {const float t=float(k)/parts; return P{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t-sag*4*t*(1-t),a.z+(b.z-a.z)*t};};
        for(int k=0;k<parts;k++) Scenery::rod(w,at(k),at(k+1),r,black);
    }
    struct Pool { P at,way; float half,deep; };
    std::vector<Pool> pools;

    void create(Scene &s,const Circuit &route) {
        Mesh m;
        Batches parts;
        const Frame world{m,{0,0,0},1,0,&parts};
        // Faces the traffic when u points upstream: +v is the right of the road.
        auto beside=[&](float metres,float side,float lift=0) {
            const size_t i=size_t(std::lower_bound(route.arc.begin(),route.arc.end(),metres)-route.arc.begin())%route.line.size();
            const P n=route.right[i];
            return Frame{m,route.at(i,side,lift),n.z,-n.x,&parts};
        };
        auto lamp=[&](P p,float range) {
            const auto id=s.Entity_CreateLight("Evening lamp",p,{1,.60f,.30f},0,range,wi::scene::LightComponent::POINT);
            s.lights.GetComponent(id)->SetCastShadow(false);
            Scenery::lamps.push_back(id);
        };
        std::ifstream in(Map::own("Places.bin"),std::ios::binary|std::ios::ate);
        in.exceptions(std::ios::badbit|std::ios::failbit);
        const auto bytes=std::streamoff(in.tellg());
        if(bytes<=0 || bytes%32 || bytes>32*200) throw std::runtime_error("Bad list of buildings");
        in.seekg(0);
        for(int id=0;id<bytes/32;id++) {
            float a[8];
            in.read((char*)a,32);
            const Frame f{m,{a[1],a[2],a[3]},a[4],a[5],&parts};
            switch(int(a[0])) {
            case Shop: shop(f,id); lamp(f.pt(0,2.4f,a[7]+1.2f),13); break;
            case Inn: ryokan(f,id,false); for(float u:{-6.f,4.f}) lamp(f.pt(u,2.7f,a[7]+2.2f),15); break;
            case Ryokan: ryokan(f,id,true); for(float u:{-9.f,0.f,9.f}) lamp(f.pt(u,2.8f,a[7]+2.4f),17); break;
            case Bath: bath(f,id); steam(s,f.pt(6.8f,15.8f,-3.2f),{.25f,.1f,.25f},.55f,7,1.5f,.30f); for(float u:{-5.f,5.f}) lamp(f.pt(u,3.0f,a[7]+2.6f),17); break;
            case Footbath: footbath(f,id); steam(s,f.pt(0,.45f,0),{3.6f,.05f,.7f},.45f,6,.32f,.16f); lamp(f.pt(0,2.6f,0),13); break;
            case Shrine: shrine(f,id); lamp(f.pt(0,2.6f,1.5f),15); break;
            case Tea: tea(f,id); for(float u:{-5.5f,5.5f}) lamp(f.pt(u,2.6f,a[7]+2.2f),17); break;
            case Rest: rest(f,id); lamp(f.pt(-2,2.2f,.6f),11); break;
            default: throw std::runtime_error("Unknown kind of building");
            }
        }
        pavement(m,parts,route);
        for(size_t k=0;k<route.bridges.size();k++) bridge(world,route,route.bridges[k][0],route.bridges[k][1],int(k));
        // Stone lanterns along the street and where the bridges begin.
        for(float d=60;d<625;d+=25) {
            if(fabsf(d-262)<20) continue;
            for(float e:{-1.f,1.f}) {const auto f=beside(d+(e>0?12:0),e*8.1f,-.06f); stone(f,0,0,0,1);}
        }
        for(auto &b:route.bridges) for(float d:{b[0]-7,b[1]+7}) for(float e:{-1.f,1.f}) {
            const auto f=beside(d,e*8.0f,-.17f);
            stone(f,0,0,0,1.15f);
            if(e>0) lamp(f.pt(0,1.9f,-.9f),13);
        }
        // Poles and wires on the side of the mountain.
        std::vector<P> last;
        int count=0;
        for(float d=48;d<640;d+=33) {
            const auto f=beside(d,-9.4f,-.17f);
            auto next=mast(f,count++%3==1);
            if(!last.empty()) for(size_t k=0;k<next.size();k++) wire(world,last[k],next[k],.34f+.05f*(k%3),k<5?.011f:.019f);
            last=next;
        }
        bends(route,m,parts);
        frames(world,route);
        auto flat=s.Entity_CreateMaterial("Maple pass");
        Circuit::finish(*s.materials.GetComponent(flat),.80f);
        Scenery::shaded.push_back(flat);
        Scenery::furnish(s,m,flat,parts,1.25f);
        Sectors{}.split(s,m,280,false);
        signs=s.Entity_CreateMaterial("Signs");
        auto &mat=*s.materials.GetComponent(signs);
        Circuit::map(mat,wi::scene::MaterialComponent::BASECOLORMAP,"Signs.png");
        mat.SetUseVertexColors(true); mat.SetDoubleSided(true);
        mat.SetRoughness(.72f); mat.SetReflectance(.03f); mat.SetMetalness(1);
        mat.userdata.x=0x5052494eu; // PRIN, alpha shines at night
        Scenery::shaded.push_back(signs);
        prints.SetQuantizedPositionsDisabled(true); prints.SetDoubleSided(true);
        prints.subsets.resize(1);
        prints.subsets[0].materialID=signs;
        prints.subsets[0].indexCount=uint32_t(prints.indices.size());
        Sectors{}.split(s,prints,280,false);
        water(s);
        fall(s);
    }
    // Slabs along both sides of the street up to the houses, and the car park at the pass.
    void pavement(Mesh &m,Batches &parts,const Circuit &route) {
        const size_t count=route.line.size();
        const Frame world{m,{0,0,0},1,0,&parts};
        constexpr float from=Map::street[0],to=Map::street[1],edge=12.75f;
        for(size_t i=0;i<count;i++) {
            const float d=route.arc[i];
            if(d>from && d<to) for(float e:{-1.f,1.f}) {
                constexpr float cuts[]={5.87f,6.12f,9.4f,edge};
                // A raised kerb, then slabs that fall slightly towards the gutter.
                world.panel(route.at(i,e*cuts[0],-.06f),route.at(i+1,e*cuts[0],-.06f),route.at(i,e*(cuts[0]+.02f),.05f),route.at(i+1,e*(cuts[0]+.02f),.05f),{1,1,1},Scenery::Concrete);
                world.panel(route.at(i,e*(cuts[0]+.02f),.05f),route.at(i+1,e*(cuts[0]+.02f),.05f),route.at(i,e*cuts[1],.055f),route.at(i+1,e*cuts[1],.055f),{1,1,1},Scenery::Concrete);
                for(int k=1;k<3;k++) world.panel(route.at(i,e*cuts[k],.045f+.01f*k),route.at(i+1,e*cuts[k],.045f+.01f*k),route.at(i,e*cuts[k+1],.055f+.01f*k),route.at(i+1,e*cuts[k+1],.055f+.01f*k),{1,1,1},Scenery::Paving);
                world.panel(route.at(i,e*edge,.075f),route.at(i+1,e*edge,.075f),route.at(i,e*edge,-.3f),route.at(i+1,e*edge,-.3f),{1,1,1},Scenery::Concrete);
            }
            if(d>3066 && d<3162) {
                constexpr float cuts[]={5.86f,9.3f,12.7f,16.1f,19.4f};
                for(int k=0;k<4;k++) world.panel(route.at(i,cuts[k],-.045f-.008f*k),route.at(i+1,cuts[k],-.045f-.008f*k),route.at(i,cuts[k+1],-.053f-.008f*k),route.at(i+1,cuts[k+1],-.053f-.008f*k),{1,1,1},Scenery::Asphalt);
                world.panel(route.at(i,19.4f,-.077f),route.at(i+1,19.4f,-.077f),route.at(i,19.42f,-.35f),route.at(i+1,19.42f,-.35f),{1,1,1},Scenery::Concrete);
            }
        }
        // A row of kerb stones closes the pavement where the street begins and ends.
        for(float o:{-1.f,1.f}) {
            const auto after=std::upper_bound(route.arc.begin(),route.arc.end(),o<0?from:to)-route.arc.begin();
            const size_t i=size_t(o<0?after:std::lower_bound(route.arc.begin(),route.arc.end(),to)-route.arc.begin());
            const P t=route.right[i];
            auto by=[&](float side,float y,float w) {const P p=route.at(i,side,y); return P{p.x-t.z*w*o,p.y,p.z+t.x*w*o};};
            for(float e:{-1.f,1.f}) for(float u=5.87f;u<edge-.1f;u+=.86f) {
                const float a=e*(u+.006f),b=e*std::min(u+.854f,edge);
                const float line[][2]={{.082f,-.02f},{.085f,.20f},{.065f,.235f},{-.45f,.245f}};
                world.panel(by(a,.05f,-.02f),by(b,.05f,-.02f),by(a,line[0][0],line[0][1]),by(b,line[0][0],line[0][1]),{1,1,1},Scenery::Concrete);
                for(int k=0;k<3;k++) world.panel(by(a,line[k][0],line[k][1]),by(b,line[k][0],line[k][1]),by(a,line[k+1][0],line[k+1][1]),by(b,line[k+1][0],line[k+1][1]),{1,1,1},Scenery::Concrete);
            }
        }
        // Parking bays at the outer edge.
        for(float d=3072;d<3158;d+=2.7f) {
            const size_t i=std::lower_bound(route.arc.begin(),route.arc.end(),d)-route.arc.begin();
            if(d>3108 && d<3140) continue;
            const P a=route.at(i,14.2f,-.045f),b=route.at(i,19.2f,-.06f),t=route.right[i];
            auto by=[&](P p,float w) {return P{p.x-t.z*w,p.y,p.z+t.x*w};};
            Circuit::coat(m,by(a,-.06f),by(a,.06f),by(b,-.06f),by(b,.06f),white);
        }
    }
    // Red steel over the gorge. Kind 2 is a tied arch above the road, 3 a truss below it, the others arches below it.
    void bridge(const Frame &w,const Circuit &route,float from,float to,int kind) {
        const float length=to-from;
        auto at=[&](float d,float side,float y) {
            const size_t i=std::upper_bound(route.arc.begin(),route.arc.end(),d)-route.arc.begin()-1;
            const float t=(d-route.arc[i])/(route.arc[i+1]-route.arc[i]);
            const P a=route.at(i,side,y),b=route.at(i+1,side,y);
            return P{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
        };
        auto across=[&](float d) {const P a=at(d,0,0),b=at(d,1,0); return P{b.x-a.x,0,b.z-a.z};};
        auto times=[](P p,float k) {return P{p.x*k,p.y*k,p.z*k};};
        // A box girder between two places.
        auto bar=[&](P a,P b,P side,float wide,float high,P tone=red) {
            const P n=Scenery::unit(side),d=Scenery::unit(Scenery::sum(b,a,-1)),up=Scenery::unit(Scenery::cross(d,n));
            Scenery::beam(w,a,b,times(n,wide/2),times(up,high/2),tone,Scenery::Plain);
        };
        const int steps=std::max(6,int(roundf(length/3.4f)));
        auto dist=[&](float k) {return from+length*k/steps;};
        // Girders below both edges of the deck, and cross-beams between them.
        for(float e:{-1.f,1.f}) for(int k=0;k<steps;k++) bar(at(dist(k),e*5.15f,-1.35f),at(dist(k+1.f),e*5.15f,-1.35f),across(dist(k)),.34f,1.05f);
        for(int k=0;k<=steps;k++) bar(at(dist(k),-5.1f,-1.72f),at(dist(k),5.1f,-1.72f),Scenery::unit(Scenery::sum(at(dist(k)+.1f,0,0),at(dist(k)-.1f,0,0),-1)),.22f,.50f);
        // Parapet: square posts, round rails, and a brass bud on every fourth post as on old wooden bridges.
        const int posts=int(roundf(length/2.1f));
        for(float e:{-1.f,1.f}) for(int k=0;k<=posts;k++) {
            const float d=from+length*k/posts,side=e*5.52f;
            const P p=at(d,side,0),n=across(d);
            const Frame f{w.m,p,n.z,-n.x,w.parts};
            const bool great=k%4==0 || k==posts;
            f.box(0,-.05f,0,great?.20f:.12f,great?1.22f:1.02f,great?.20f:.12f,red);
            if(great) Scenery::lathe(f,0,0,{{.115f,1.17f},{.115f,1.21f},{.075f,1.24f},{.070f,1.28f},{.105f,1.33f},{.118f,1.39f},{.098f,1.46f},{.045f,1.52f},{0,1.57f}},{.17f,.125f,.045f},Scenery::Plain,14);
            if(k==posts) continue;
            const float q=from+length*(k+1)/posts;
            Scenery::rod(w,at(d,side,1.00f),at(q,side,1.00f),.058f,red);
            for(float y:{.34f,.68f}) Scenery::rod(w,at(d,side,y),at(q,side,y),.034f,red);
        }
        // Abutments of cut stone.
        for(float d:{from+1.4f,to-1.4f}) {
            const P n=across(d);
            const Frame f{w.m,at(d,0,0),n.z,-n.x,w.parts};
            f.box(0,-7.5f,0,2.9f,6.0f,12.6f,{1,1,1},Scenery::Masonry);
        }
        if(kind==2) {
            // Ribs rise beside the road. Hangers carry the deck, and bars between the ribs start where lorries fit below them.
            const int n=std::max(10,int(roundf(length/5.2f)));
            auto rise=[&](float t) {return 12.2f*4*t*(1-t)-.9f;};
            for(float e:{-1.f,1.f}) for(int k=0;k<n;k++) {
                const float a=float(k)/n,b=float(k+1)/n,da=from+length*a,db=from+length*b;
                const float la=e*(6.25f-.9f*4*a*(1-a)),lb=e*(6.25f-.9f*4*b*(1-b));
                bar(at(da,la,rise(a)),at(db,lb,rise(b)),across(da),.42f,.78f);
                if(k) {
                    Scenery::rod(w,at(da,la,rise(a)),at(da,e*5.95f,-.95f),.045f,red);
                    bar(at(da,e*6.05f,-1.15f),at(da,e*4.9f,-1.25f),across(da),.20f,.30f);
                }
                if(k && e>0 && rise(a)>6.3f) {
                    bar(at(da,-la*e,rise(a)),at(da,la*e,rise(a)),Scenery::unit(Scenery::sum(at(da+.1f,0,0),at(da-.1f,0,0),-1)),.26f,.30f);
                    if(rise(b)>6.3f) for(float s:{-1.f,1.f}) bar(at(da,s*la,rise(a)),at(db,-s*lb,rise(b)),{0,1,0},.16f,.16f);
                }
            }
        } else if(kind==3) {
            const int n=std::max(8,int(roundf(length/6.8f)));
            auto deep=[&](float k) {const float t=k/n; return -2.2f-3.9f*std::min(1.f,std::min(t,1-t)*6);};
            for(float e:{-1.f,1.f}) for(int k=0;k<n;k++) {
                const float a=from+length*k/n,b=from+length*(k+1)/n,c=(a+b)/2;
                bar(at(a,e*3.9f,-2.05f),at(b,e*3.9f,-2.05f),across(a),.34f,.36f);
                if(k+1<n) bar(at(c,e*3.9f,deep(k+.5f)),at(b+(b-a)/2,e*3.9f,deep(k+1.5f)),across(c),.34f,.38f);
                bar(at(a,e*3.9f,-2.1f),at(c,e*3.9f,deep(k+.5f)),across(a),.22f,.28f);
                bar(at(c,e*3.9f,deep(k+.5f)),at(b,e*3.9f,-2.1f),across(c),.22f,.28f);
                if(e>0) {
                    const P along=Scenery::unit(Scenery::sum(at(c+.1f,0,0),at(c-.1f,0,0),-1));
                    bar(at(c,-3.9f,deep(k+.5f)),at(c,3.9f,deep(k+.5f)),along,.20f,.24f);
                    for(float s:{-1.f,1.f}) bar(at(c,s*3.9f,deep(k+.5f)),at(c,-s*3.9f,-2.1f),along,.13f,.16f);
                }
            }
            for(float t:{.33f,.67f}) {
                const float d=from+length*t;
                const P n=across(d);
                const Frame f{w.m,at(d,0,0),n.z,-n.x,w.parts};
                f.box(0,-6.8f,0,1.9f,.75f,9.6f,{1,1,1},Scenery::Concrete);
                f.box(0,-24,0,1.35f,17.3f,7.2f,{1,1,1},Scenery::Concrete);
            }
        } else {
            const int n=std::max(10,int(roundf(length/4.2f)));
            auto low=[&](float t) {return -2.35f-6.2f*(2*t-1)*(2*t-1);};
            for(float e:{-1.f,1.f}) for(int k=0;k<n;k++) {
                const float a=float(k)/n,b=float(k+1)/n,da=from+2.6f+(length-5.2f)*a,db=from+2.6f+(length-5.2f)*b;
                bar(at(da,e*3.7f,low(a)),at(db,e*3.7f,low(b)),across(da),.46f,.72f);
                if(k && low(a)<-2.9f) Scenery::rod(w,at(da,e*3.7f,low(a)),at(da,e*4.9f,-1.8f),.11f,red);
                if(k && e>0) {
                    const P along=Scenery::unit(Scenery::sum(at(da+.1f,0,0),at(da-.1f,0,0),-1));
                    bar(at(da,-3.7f,low(a)),at(da,3.7f,low(a)),along,.18f,.26f);
                    bar(at(da,-3.7f,low(a)),at(db,3.7f,low(b)),{0,1,0},.12f,.14f);
                }
            }
        }
    }
    // Round mirrors outside the tight bends, and the yellow signs before them.
    void bends(const Circuit &route,Mesh &m,Batches &parts) {
        const size_t count=route.line.size();
        const float step=route.arc.back()/count;
        // Radius from the change of direction over twelve metres on both sides.
        const int reach=std::max(1,int(12/step));
        std::vector<float> bend(count);
        for(size_t i=0;i<count;i++) {
            const auto a=route.right[(i+count-reach)%count],b=route.right[(i+reach)%count];
            bend[i]=asinf(std::clamp(a.z*b.x-a.x*b.z,-1.f,1.f))/(2*reach*step);
        }
        for(size_t i=0;i<count;i++) {
            if(fabsf(bend[i])<1/38.f) continue;
            size_t end=i;
            while(end<count && fabsf(bend[end])>=1/38.f) end++;
            const size_t mid=(i+end)/2;
            const float outer=bend[mid]>0?-1.f:1.f;
            const P n=route.right[mid];
            const Frame f{m,route.at(mid,outer*7.25f,-.17f),n.z,-n.x,&parts};
            // +v is the right of the road. The mirrors look back across it, one up and one down the road.
            Scenery::rod(f,{0,-.5f,0},{0,3.05f,0},.050f,{.62f,.22f,.018f});
            Scenery::lathe(f,0,0,{{.20f,-.5f},{.20f,.05f},{.14f,.09f},{.05f,.10f}},{.36f,.36f,.34f},Scenery::Plain,12);
            for(float e:{-1.f,1.f}) {
                const float turn=.62f*e,c=cosf(turn),s_=sinf(turn);
                // Looks towards the road (-outer along v) and aside.
                const Frame g{m,f.pt(e*.42f,2.62f,-outer*.16f),0,0,&parts};
                const float vx=-outer;
                const P look=Scenery::world(f,{s_,-.06f,vx*c});
                Frame q=g;
                q.x=look.z; q.z=-look.x;
                const float l=hypotf(q.x,q.z); q.x/=l; q.z/=l;
                // +v of this frame is the direction of the mirror.
                constexpr float r=.40f;
                for(int k=0;k<4;k++) for(int j=0;j<16;j++) {
                    auto at=[&](int ring,int i_) {const float t=ring/4.f,a=6.2831853f*i_/16; return P{r*t*cosf(a),r*t*sinf(a),.02f+.085f*(1-t*t)};};
                    auto way=[&](int ring,int i_) {const float t=ring/4.f,a=6.2831853f*i_/16; return P{.62f*t*cosf(a),.62f*t*sinf(a),1};};
                    print(q,Mirror,at(k,j),at(k,j+1),at(k+1,j),at(k+1,j+1),{0,0,1});
                    const size_t base=prints.vertex_positions.size()-4;
                    for(int z=0;z<4;z++) {Frame::direct(prints,base+z,Scenery::world(q,Scenery::unit(way(k+z/2,j+z%2)))); prints.vertex_colors[base+z]=wi::Color::fromFloat3({.5f,.5f,1}).rgba;}
                }
                for(int j=0;j<16;j++) {
                    auto rim=[&](int i_,float w_,float z) {const float a=6.2831853f*i_/16; return P{w_*cosf(a),w_*sinf(a),z};};
                    auto out=[&](int i_) {const float a=6.2831853f*i_/16; return P{cosf(a),sinf(a),0};};
                    const P tone{.62f,.22f,.018f};
                    Scenery::face(q,rim(j,r+.03f,-.03f),rim(j+1,r+.03f,-.03f),rim(j,r+.03f,.05f),rim(j+1,r+.03f,.05f),out(j),out(j),tone,Scenery::Plain);
                    Scenery::face(q,rim(j,r-.01f,.05f),rim(j+1,r-.01f,.05f),rim(j,r+.03f,.05f),rim(j+1,r+.03f,.05f),{0,0,1},{0,0,1},tone,Scenery::Plain);
                    Scenery::face(q,{0,0,-.045f},rim(j,r+.03f,-.03f),{0,0,-.045f},rim(j+1,r+.03f,-.03f),{0,0,-1},{0,0,-1},{.34f,.35f,.35f},Scenery::Plain);
                    // A hood over the upper half keeps snow and dew off.
                    if(j<8) Scenery::face(q,rim(j,r+.045f,-.02f),rim(j+1,r+.045f,-.02f),rim(j,r+.055f,.20f-.10f*fabsf(j-3.5f)/3.5f),rim(j+1,r+.055f,.20f-.10f*fabsf(j-2.5f)/3.5f),out(j),out(j+1),tone,Scenery::Plain);
                }
                Scenery::rod(f,{0,2.62f,0},{e*.42f,2.62f,-outer*.13f},.022f,{.62f,.22f,.018f});
            }
            for(float dir:{-1.f,1.f}) {
                // For both directions: on the left, as traffic keeps left in this country.
                const float d=dir<0?route.arc[i]-38:route.arc[end%count]+38;
                if(d<5 || d>route.arc.back()-5) continue;
                const size_t k=std::lower_bound(route.arc.begin(),route.arc.end(),d)-route.arc.begin();
                if(route.above(k%count)) continue;
                const P t=route.right[k%count];
                // A frame whose +v looks at the oncoming driver.
                const Frame g{m,route.at(k,dir<0?-7.1f:7.1f,-.17f),dir<0?t.x:-t.x,dir<0?t.z:-t.z,&parts};
                pole(Frame{m,g.base,-g.x,-g.z,&parts},0,0,luck(d)<.22f?SignDeer:SignBend,1.75f,.72f);
            }
            i=end;
        }
        const auto sign=[&](float d,float side,Cell c,float size) {
            const size_t k=std::lower_bound(route.arc.begin(),route.arc.end(),d)-route.arc.begin();
            const P t=route.right[k];
            pole(Frame{m,route.at(k,side,-.17f),-t.x,-t.z,&parts},0,0,c,2.0f,size);
        };
        sign(32,-7.4f,SignRoute,.85f);
        sign(645,-7.4f,SignSlow,.80f);
        sign(3052,-7.4f,SignPass,1.15f);
    }
    // A grid of concrete beams holds steep cuttings beside the road. The grid follows the ground.
    void frames(const Frame &w,const Circuit &route) {
        const size_t count=route.line.size();
        constexpr float near_=8.3f,pitch=2.05f;
        constexpr int rows=5;
        auto foot=[&](size_t i,float side) {P p=route.at(i,side,0); p.y=Scenery::land(p.x,p.z); return p;};
        for(float e:{-1.f,1.f}) {
            bool before=false;
            std::array<P,rows+1> last{};
            float next=650;
            for(size_t i=0;i<count;i++) {
                if(route.arc[i]<next) continue;
                next=route.arc[i]+2.25f;
                std::array<P,rows+1> here;
                bool steep=!route.above(i) && !route.above((i+12)%count) && !route.above((i+count-12)%count);
                for(int k=0;k<=rows;k++) here[k]=foot(i,e*(near_+pitch*.78f*k));
                // Only where the whole strip climbs, and not too far over the road.
                steep=steep && here[2].y-here[0].y>1.9f && here[rows].y-here[2].y>2.0f && here[0].y-route.line[i].y>-.5f;
                const P t=route.right[i];
                const P n=Scenery::unit({-e*t.x*(here[rows].y-here[0].y)/(pitch*.78f*rows),1,-e*t.z*(here[rows].y-here[0].y)/(pitch*.78f*rows)});
                auto lift=[&](P p) {return Scenery::sum(p,n,.10f);};
                if(steep && before) for(int k=0;k<=rows;k++) {
                    const P a=lift(last[k]),b=lift(here[k]);
                    if(hypotf(a.x-b.x,a.z-b.z)>4.5f) continue;
                    const P d=Scenery::unit(Scenery::sum(b,a,-1)),side=Scenery::unit(Scenery::cross(d,n));
                    Scenery::beam(w,a,b,{side.x*.17f,side.y*.17f,side.z*.17f},{n.x*.19f,n.y*.19f,n.z*.19f},{1,1,1},Scenery::Concrete,false);
                }
                if(steep) for(int k=0;k<rows;k++) {
                    const P a=lift(here[k]),b=lift(here[k+1]);
                    const P d=Scenery::unit(Scenery::sum(b,a,-1)),side=Scenery::unit(Scenery::cross(d,n)),up=Scenery::unit(Scenery::cross(side,d));
                    Scenery::beam(w,a,b,{side.x*.17f,side.y*.17f,side.z*.17f},{up.x*.19f,up.y*.19f,up.z*.19f},{1,1,1},Scenery::Concrete,k==rows-1);
                }
                before=steep; last=here;
            }
        }
    }
    // Steam over the warm water and smoke from the boiler.
    static void steam(Scene &s,P at,P span,float size,float count,float rise,float alpha) {
        const auto id=s.Entity_CreateEmitter("Steam",at);
        auto &e=*s.emitters.GetComponent(id);
        e.SetMaxParticleCount(160);
        e.SetVolumeEnabled(true);
        e.shaderType=wi::EmittedParticleSystem::SOFT_LIGHTING;
        e.size=size; e.count=count; e.life=5.5f; e.random_life=.5f; e.random_factor=.5f; e.normal_factor=.12f;
        e.rotation=.25f; e.scaleX=e.scaleY=4.5f;
        e.opacityCurveControlPeakStart=.12f; e.opacityCurveControlPeakEnd=.35f;
        e.velocity={.35f,rise,.15f}; e.drag=.992f; e.gravity={.10f,.06f,.03f};
        s.transforms.GetComponent(id)->Scale(span);
        auto &mat=*s.materials.GetComponent(id);
        mat.SetBaseColor({.86f,.88f,.90f,alpha});
        auto &tex=mat.textures[wi::scene::MaterialComponent::BASECOLORMAP];
        tex.name="Serein/Smoke.png";
        tex.resource=wi::resourcemanager::Load(tex.name);
        if(!tex.resource.IsValid()) throw std::runtime_error("Missing smoke sprite");
    }
    // Leaves in the air. Wind.hlsli lets them fall and turn inside a box that follows the camera.
    Entity leaves{};
    void fall(Scene &s) {
        auto id=s.Entity_CreateMaterial("Falling leaves");
        auto &mat=*s.materials.GetComponent(id);
        mat.SetUseVertexColors(true); mat.SetDoubleSided(true); mat.SetUseWind(true);
        mat.SetRoughness(.75f); mat.SetReflectance(.025f);
        mat.userdata={0x4c454146u,7,0,0}; // LEAF
        Scenery::shaded.push_back(id);
        const Entity mesh=s.Entity_CreateMesh("Falling leaves");
        auto &m=*s.meshes.GetComponent(mesh);
        m.SetQuantizedPositionsDisabled(true); m.SetDoubleSided(true);
        constexpr std::array<XMFLOAT2,14> lobes={{{-145,.34f},{-128,.17f},{-98,.70f},{-76,.26f},{-50,.90f},{-26,.32f},{0,1},{26,.32f},{50,.90f},{76,.26f},{98,.70f},{128,.17f},{145,.34f},{180,.10f}}};
        static constexpr P tones[]={{.34f,.022f,.010f},{.42f,.085f,.012f},{.46f,.21f,.025f},{.28f,.016f,.012f},{.40f,.13f,.016f}};
        for(int k=0;k<820;k++) {
            const float size=.030f+.018f*luck(k,3),a=luck(k,5),b=luck(k,9);
            const P tone=tones[int(luck(k,13)*4.99f)];
            const uint32_t first=uint32_t(m.vertex_positions.size());
            for(size_t j=0;j<=lobes.size();j++) {
                const bool mid=j==lobes.size();
                const float q=mid?0:lobes[j].x*.01745329f,r=mid?0:lobes[j].y*size;
                // The fingers hang a little.
                m.vertex_positions.push_back({r*sinf(q),-9*r*r*(1+.6f*luck(k,j)),r*cosf(q)});
                m.vertex_normals.push_back({0,1,0});
                m.vertex_uvset_0.push_back({.5f+.5f*r/size*sinf(q),.5f+.5f*r/size*cosf(q)});
                m.vertex_uvset_1.push_back({a,b});
                const float shade=mid?.62f:.80f+.35f*(r/size);
                m.vertex_colors.push_back(wi::Color::fromFloat3({tone.x*shade,tone.y*shade,tone.z*shade}).rgba);
            }
            const uint32_t n=uint32_t(lobes.size());
            for(uint32_t j=0;j<n;j++) for(uint32_t i:{first+n,first+j,first+(j+1)%n}) m.indices.push_back(i);
        }
        // Two empty triangles span the box, or the engine would take the mesh for a single leaf and hide it.
        for(float e:{-1.f,1.f}) {
            const uint32_t at=uint32_t(m.vertex_positions.size());
            m.vertex_positions.push_back({24*e,10*e,24*e}); m.vertex_normals.push_back({0,1,0}); m.vertex_uvset_0.push_back({0,0}); m.vertex_uvset_1.push_back({0,0}); m.vertex_colors.push_back(0);
            for(int j=0;j<3;j++) m.indices.push_back(at);
        }
        m.vertex_windweights.assign(m.vertex_positions.size(),255);
        m.subsets.resize(1);
        m.subsets[0].materialID=id;
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        m.CreateRenderData();
        leaves=s.Entity_CreateObject("Falling leaves");
        auto &o=*s.objects.GetComponent(leaves);
        o.meshID=mesh;
        o.SetCastShadow(false);
        o.SetNotVisibleInReflections(true);
    }
    // None of them falls inside the garage.
    void tick(Scene &s,const XMFLOAT3 &eye,bool indoors) {
        if(!leaves) return;
        s.objects.GetComponent(leaves)->SetRenderable(!indoors);
        auto &tr=*s.transforms.GetComponent(leaves);
        tr.ClearTransform();
        tr.Translate(eye);
    }
    // The stream: rows from bank to bank, see brook() in Tools/momiji.py. Colour holds the direction of the current and how steeply it falls, the
    // first picture coordinates hold the depth and the white water behind boulders, the second the metres down the stream and from its middle, so that
    // ripples follow every bend. Game/Brook.hlsli draws it over the bed.
    void water(Scene &s) {
        constexpr int across=15;
        struct Row { P at; float dx,dz,fall,wide,deep[across],foam[across],slip[across]; };
        static_assert(sizeof(Row)==208);
        std::ifstream in(Map::own("Stream.bin"),std::ios::binary|std::ios::ate);
        in.exceptions(std::ios::badbit|std::ios::failbit);
        const auto bytes=std::streamoff(in.tellg());
        if(bytes<=0 || bytes%sizeof(Row) || bytes>std::streamoff(sizeof(Row)*20000)) throw std::runtime_error("Bad stream");
        std::vector<Row> rows(size_t(bytes)/sizeof(Row));
        in.seekg(0);
        in.read((char*)rows.data(),bytes);
        stream=s.Entity_CreateMaterial("Mountain stream");
        auto &mat=*s.materials.GetComponent(stream);
        mat.SetUseVertexColors(true); mat.SetDoubleSided(true); mat.SetCastShadow(false);
        mat.userBlendMode=wi::enums::BLENDMODE_ALPHA;
        mat.SetRoughness(1); mat.SetReflectance(.02f);
        mat.userdata.x=0x5354524du; // STRM
        // Under a name of its own: cars stand on everything that is called a village.
        auto put=[&](Mesh &m) {
            if(m.indices.empty()) return;
            m.SetQuantizedPositionsDisabled(true); m.SetDoubleSided(true);
            m.subsets.resize(1);
            m.subsets[0].materialID=stream;
            m.subsets[0].indexCount=uint32_t(m.indices.size());
            const Entity id=s.Entity_CreateMesh("Stream");
            auto &mesh=*s.meshes.GetComponent(id);
            mesh=std::move(m);
            mesh.CreateRenderData();
            auto &o=*s.objects.GetComponent(s.Entity_CreateObject("Stream"));
            o.meshID=id;
            o.SetCastShadow(false);
            m={};
        };
        Mesh m;
        // In pieces, so that only those in sight are drawn.
        constexpr size_t part=90;
        std::vector<float> run(rows.size());
        for(size_t i=1;i<rows.size();i++) run[i]=run[i-1]+hypotf(rows[i].at.x-rows[i-1].at.x,rows[i].at.z-rows[i-1].at.z);
        for(size_t first=0;first+1<rows.size();first+=part) {
            const size_t last=std::min(first+part,rows.size()-1);
            for(size_t i=first;i<=last;i++) {
                const auto &r=rows[i];
                const float steep=1/sqrtf(1+r.fall*r.fall);
                for(int k=0;k<across;k++) {
                    const float side=r.wide*(2.f*k/(across-1)-1);
                    m.vertex_positions.push_back({r.at.x+r.dz*side+r.dx*r.slip[k],r.at.y,r.at.z-r.dx*side+r.dz*r.slip[k]});
                    m.vertex_normals.push_back({r.dx*r.fall*steep,steep,r.dz*r.fall*steep});
                    m.vertex_uvset_0.push_back({r.deep[k],r.foam[k]});
                    m.vertex_uvset_1.push_back({run[i]+r.slip[k],side});
                    m.vertex_colors.push_back(wi::Color::fromFloat3({.5f+.5f*r.dx,.5f+.5f*r.dz,std::clamp(r.fall*4.5f,0.f,1.f)}).rgba);
                }
            }
            for(size_t i=first;i<last;i++) for(int k=0;k+1<across;k++) {
                // Where the land stands above the water on all sides there is nothing to draw.
                const auto &a=rows[i],&b=rows[i+1];
                if(std::max({a.deep[k],a.deep[k+1],b.deep[k],b.deep[k+1]})<-.02f) continue;
                const uint32_t v=uint32_t((i-first)*across+k);
                for(uint32_t q:{v,v+across,v+1,v+1,v+across,v+across+1}) m.indices.push_back(q);
            }
            put(m);
        }
        for(auto &b:pools) {
            auto at=[&](float u,float v) {return P{b.at.x+b.way.x*u-b.way.z*v,b.at.y,b.at.z+b.way.z*u+b.way.x*v};};
            Circuit::quad(m,at(-b.half,-b.deep),at(b.half,-b.deep),at(-b.half,b.deep),at(b.half,b.deep),{.5f,.5f,0});
            for(int q=0;q<4;q++) m.vertex_uvset_1.push_back({q&1?2*b.half:0,q&2?2*b.deep:0});
            for(int q=0;q<4;q++) {m.vertex_normals[m.vertex_normals.size()-4+q]={0,1,0}; m.vertex_uvset_0[m.vertex_uvset_0.size()-4+q]={-9,0};}
        }
        put(m);
    }
};
}
