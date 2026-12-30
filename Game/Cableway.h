#pragma once
#include "Railway.h"
#include "Districts.h"
#include <functional>

namespace alpine {
// An aerial tramway from the roadside terrace to the eastern summit. Two cabins balance each other on one hauling rope.
struct Cableway {
    using P=Scenery::P;
    using Mesh=Scenery::Mesh;
    using Frame=Scenery::Frame;
    using Scene=wi::scene::Scene;
    static constexpr P red{.60f,.024f,.012f}, white{.82f,.81f,.76f}, dark{.035f,.039f,.044f}, steel{.17f,.183f,.187f}, wood=Scenery::sawn, pale{.95f,.95f,.93f},
        sheet{.36f,.39f,.42f}, blue{.024f,.13f,.30f};
    // Distance of each rope pair from the centre line, and how far the cabins pull into the stations.
    static constexpr float lane=3.4f, dock=3.6f, speed=7.5f, pause=16;
    const Transit *line=nullptr;
    std::array<Entity,2> cabins{},carriages{};
    float time=30;

    Frame at(Mesh &m,Scenery::Batches *parts,float s,float level) const {
        const P d=line->along(),a=line->posts[0].at;
        return {m,{a.x+d.x*s,level,a.z+d.z*s},d.x,d.z,parts};
    }
    static void wheel(const Frame &f,float u,float y,float v,float r,float thick,P color) {
        for(int j=0;j<20;j++) {
            auto rim=[&](int k,float q,float w) {return f.pt(u+q*cosf(k*.314159f),y+q*sinf(k*.314159f),v+w);};
            f.panel(rim(j,r,-thick),rim(j+1,r,-thick),rim(j,r,thick),rim(j+1,r,thick),dark);
            for(float side:{-thick,thick}) f.panel(rim(j,r,side),rim(j+1,r,side),rim(j,r*.84f,side),rim(j+1,r*.84f,side),color);
        }
        for(int j=0;j<5;j++) {
            const float a=j*1.256637f;
            Scenery::rod(f,{u,y,v},{u+r*.86f*cosf(a),y+r*.86f*sinf(a),v},.05f,color);
        }
        f.box(u,y-.16f,v,.32f,.32f,.5f,dark);
    }
    static void railing(const Frame &f,P a,P b) {
        const float l=hypotf(b.x-a.x,b.z-a.z);
        const int n=std::max(1,int(roundf(l/1.5f)));
        for(int j=0;j<=n;j++) {
            const float t=float(j)/n;
            f.box(a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t,.06f,1.08f,.06f,dark);
        }
        for(float y:{.28f,.54f,.8f}) Scenery::rod(f,{a.x,a.y+y,a.z},{b.x,b.y+y,b.z},.012f,steel);
        Scenery::rod(f,{a.x,a.y+1.09f,a.z},{b.x,b.y+1.09f,b.z},.035f,wood,Scenery::Timber);
    }
    // Shared hall: open towards the rope at u = 0, closed at u = -deep. Rope sheaves and platforms inside.
    static void hall(const Frame &f,float deep,float wide) {
        const float rise=.13f,front=9.3f;
        auto roof=[&](float u) {return front+rise*u;};
        for(float side:{-1.f,1.f}) {
            const float v=side*wide;
            f.box(-deep/2,-.1f,v,deep,1.35f,.36f,{1,1,1},Scenery::Masonry);
            f.panel(f.pt(-deep,1.2f,v),f.pt(0,1.2f,v),f.pt(-deep,roof(-deep),v),f.pt(0,roof(0),v),wood,Scenery::Cladding);
            f.panel(f.pt(-deep,1.2f,v-side*.2f),f.pt(0,1.2f,v-side*.2f),f.pt(-deep,roof(-deep),v-side*.2f),f.pt(0,roof(0),v-side*.2f),wood,Scenery::Cladding);
            const int n=int(deep/3.1f);
            for(int j=0;j<=n;j++) f.box(-deep+deep*j/n,-.1f,v+side*.07f,.24f,roof(-deep+deep*j/n)+.05f,.3f,wood,Scenery::Timber);
            for(int j=0;j+1<n;j++) Scenery::window(f,-deep+deep*(j+.5f)/n,2.1f,v+side*.02f,side,deep/n-.7f,2.3f,3,wood,true);
            // Concrete frame of the opening.
            f.box(-.35f,-.1f,v,.8f,9.3f,.75f,pale,Scenery::Concrete);
        }
        f.box(-.35f,8.05f,0,.7f,1.15f,2*wide,pale,Scenery::Concrete);
        f.box(-.35f,-.1f,0,.6f,8.2f,.55f,pale,Scenery::Concrete);
        // Roof sheet with timber soffit, as one plane that rises towards the rope.
        const Frame turn=Scenery::turned(f);
        Scenery::lean(turn,-wide-1.1f,wide+1.1f,-1.7f,roof(1.7f)+.42f,deep+1.2f,roof(-deep-1.2f)+.42f,sheet,Scenery::Metal);
        // Platforms between and beside the two berths, back wall and drive.
        f.box(-5.2f,-.05f,0,8.6f,.35f,3.3f,pale,Scenery::Concrete);
        f.box(-5.2f,.28f,0,8.6f,.04f,3.3f,{1,1,1},Scenery::Paving);
        for(float side:{-1.f,1.f}) {
            for(auto [y,h,finish]:{std::tuple{-.05f,.35f,Scenery::Concrete},std::tuple{.28f,.04f,Scenery::Paving}})
                f.box(-5.2f,y,side*(lane+1.62f+(wide-lane-1.62f)/2),8.6f,h,wide-lane-1.62f,{1,1,1},finish);
            f.box(-1.2f,.32f,side*1.62f,.5f,.02f,.1f,{.75f,.5f,.03f});
            for(float edge:{-1.f,1.f}) f.box(-5.2f,.325f,side*lane+edge*1.68f,8.6f,.012f,.12f,{.72f,.52f,.05f});
            wheel(f,-8.6f,5.3f,side*lane,.95f,.09f,{.68f,.44f,.03f});
            f.box(-9.6f,.3f,side*lane,.5f,6.2f,.5f,steel);
            f.box(-9.9f,5.7f,side*lane,2.6f,.35f,.9f,steel);
        }
        f.box(-10.4f,-.1f,0,.2f,roof(-10.4f),2*wide-.4f,{.96f,.96f,.96f},Scenery::Concrete);
        Scenery::door({f.m,f.pt(-10.28f,.32f,0),-f.z,f.x,f.parts},0,0,0,-1,1.6f,2.2f,false);
    }
    void valley(Mesh &m,Scenery::Batches &parts,const Circuit &road,const std::function<void(P,float)> &lamp) const {
        const Frame f=at(m,&parts,0,line->posts[0].ground+.14f);
        f.box(-11,-8,0,29,7.9f,18,pale,Scenery::Concrete);
        f.box(-11,-.1f,0,29.04f,.1f,18.04f,{1,1,1},Scenery::Paving);
        hall(f,20,6.9f);
        // Entrance towards the road and the parking bays. In g the outside is -v.
        const Frame g{m,f.pt(-20,0,0),f.z,-f.x,&parts};
        const float eave=9.3f-.13f*20;
        g.box(0,-.1f,-.02f,13.8f,1.35f,.36f,{1,1,1},Scenery::Masonry);
        g.box(0,1.2f,0,13.8f,eave-1.05f,.22f,wood,Scenery::Cladding);
        for(float u:{-1.7f,0.f,1.7f}) {
            g.box(u,.02f,-.2f,1.55f,2.5f,.08f,{.05f,.09f,.11f},Scenery::Glass);
            for(float side:{-1.f,1.f}) g.box(u+side*.8f,.02f,-.24f,.12f,2.6f,.16f,wood,Scenery::Timber);
            g.box(u+.05f,1,-.3f,.03f,.4f,.05f,Scenery::zinc);
        }
        g.box(0,2.52f,-.24f,5.3f,.16f,.2f,wood,Scenery::Timber);
        for(float u:{-5.f,5.f}) Scenery::window(g,u,1.45f,-.12f,-1,2.3f,1.5f,3,wood,true);
        Scenery::lean(g,-6.6f,6.6f,-.1f,3.42f,-2.7f,3.02f,sheet,Scenery::Metal);
        for(float u:{-6.2f,-2.9f,2.9f,6.2f}) {
            g.box(u,-.05f,-2.4f,.17f,2.95f,.17f,wood,Scenery::Timber);
            Scenery::rod(g,{u,2.3f,-2.4f},{u,2.95f,-1.6f},.05f,wood,Scenery::Timber);
        }
        g.box(0,4.05f,-.2f,9.4f,1.25f,.12f,blue);
        Scenery::letters(g,"SEILBAHN",.5f,4.32f,-.3f,.72f,white,-1);
        // A small cabin as an emblem.
        g.box(-4.05f,4.28f,-.28f,.62f,.42f,.05f,white);
        Scenery::rod(g,{-4.05f,4.7f,-.28f},{-4.05f,4.98f,-.28f},.025f,white);
        Scenery::rod(g,{-4.45f,4.9f,-.28f},{-3.65f,5.08f,-.28f},.02f,white);
        for(float u:{-4.9f,4.9f}) Scenery::rod(g,{u*1.32f,.1f,-.28f},{u*1.32f,eave,-.28f},.05f,Scenery::zinc);
        for(float u:{-4.6f,4.6f}) Districts::bench(g,u,-.75f,.02f);
        // Bank behind the station, held by a wall with a fence on top.
        // Its top follows the ground down to the parking bays and turns the corner at the cabin cutting.
        const float bend=-22.7f,low=.55f,high=3.12f;
        auto wall=[&](P a,P b,float l,float r) {
            const float len=hypotf(b.x-a.x,b.z-a.z),x=-(b.z-a.z)/len,z=(b.x-a.x)/len;
            auto p=[&](P q,float y,float w) {return f.pt(q.x+x*w,y,q.z+z*w);};
            for(float w:{-.275f,.275f}) f.panel(p(a,-1.2f,w),p(b,-1.2f,w),p(a,l,w),p(b,r,w),{1,1,1},Scenery::Masonry);
            for(auto [q,y]:{std::pair{a,l},std::pair{b,r}}) f.panel(p(q,-1.2f,-.275f),p(q,-1.2f,.275f),p(q,y,-.275f),p(q,y,.275f),{1,1,1},Scenery::Masonry);
            for(float w:{-.4f,.4f}) f.panel(p(a,l,w),p(b,r,w),p(a,l+.16f,w),p(b,r+.16f,w),pale,Scenery::Concrete);
            for(float y:{0.f,.16f}) f.panel(p(a,l+y,-.4f),p(b,r+y,-.4f),p(a,l+y,.4f),p(b,r+y,.4f),pale,Scenery::Concrete);
            for(auto [q,y]:{std::pair{a,l},std::pair{b,r}}) f.panel(p(q,y,-.4f),p(q,y,.4f),p(q,y+.16f,-.4f),p(q,y+.16f,.4f),pale,Scenery::Concrete);
        };
        wall({-27,0,-9.75f},{bend,0,-9.75f},low,high);
        wall({bend,0,-9.75f},{4.6f,0,-9.75f},high,high);
        wall({4.6f,0,-10.02f},{4.6f,0,-6.1f},high,.9f);
        railing(f,{-26,.16f+low+(high-low)/4.3f,-9.75f},{bend,high+.16f,-9.75f});
        railing(f,{bend,high+.16f,-9.75f},{4.6f,high+.16f,-9.75f});
        railing(f,{-9.5f,0,8.85f},{3.3f,0,8.85f});
        railing(f,{3.3f,0,8.85f},{3.3f,0,5.3f});
        lamp(g.pt(0,2.8f,-1.8f),20);
        lamp(f.pt(-4.5f,6.4f,0),24);
        // Flags beside the entrance.
        for(float v:{-7.9f,7.9f}) {
            Scenery::rod(f,{-23.4f,0,v},{-23.4f,8.2f,v},.045f,white);
            for(int j=0;j<6;j++) {
                const float a=j*.27f,b=a+.27f;
                auto wave=[&](float t) {return .11f*sinf(t*4.2f+v);};
                for(int k=0;k<3;k++) {
                    const bool cross=(k==1 && j>0 && j<5) || (j==2 || j==3);
                    f.panel(f.pt(-23.35f+a,6.5f+k*.54f,v+wave(a)),f.pt(-23.35f+b,6.5f+k*.54f,v+wave(b)),f.pt(-23.35f+a,7.04f+k*.54f,v+wave(a)),f.pt(-23.35f+b,7.04f+k*.54f,v+wave(b)),
                        v<0 && cross?white:v<0?red:k==1?white:blue,Scenery::Canvas);
                }
            }
        }
        // Asphalt between the road and the station, with parking bays along the back.
        const auto &edge=line->yard;
        auto depth=[&](float d) {
            size_t k=1;
            while(k+1<edge.size() && d>edge[k].x) k++;
            return edge[k-1].y+(edge[k].y-edge[k-1].y)*std::clamp((d-edge[k-1].x)/(edge[k].x-edge[k-1].x),0.f,1.f);
        };
        float bay=1905;
        const Frame world{m,{},1,0,&parts};
        for(size_t i=0;i<road.line.size();i++) {
            const float d=road.arc[i],e=road.arc[i+1];
            if(e<edge.front().x || d>edge.back().x) continue;
            const float a=std::max(depth(d),7.f),b=std::max(depth(e),7.f);
            // Starts flush on the paved shoulder.
            constexpr float kerb=6.58f;
            const int n=5;
            for(int k=0;k<n;k++) {
                const float l=float(k)/n,r=float(k+1)/n;
                world.panel(road.at(i,kerb+(a-kerb)*l,-.023f),road.at(i,kerb+(a-kerb)*r,-.023f),road.at(i+1,kerb+(b-kerb)*l,-.023f),road.at(i+1,kerb+(b-kerb)*r,-.023f),{.62f,.62f,.61f},Scenery::Asphalt);
            }
            // Kerb.
            // It sinks to the ground at both ends, next to the road.
            auto rise=[&](float s) {return .09f*std::clamp((std::min(s-edge.front().x,edge.back().x-s)-.5f)/2.5f,0.f,1.f)-.03f*(1-std::clamp((std::min(s-edge.front().x,edge.back().x-s)-.5f)/2.5f,0.f,1.f));};
            const float p=rise(d),q=rise(e);
            for(auto [x0,l0,r0,x1,l1,r1]:{std::array{0.f,-.3f,-.3f,0.f,p,q},std::array{0.f,p,q,.18f,p,q},std::array{.18f,p,q,.18f,-.6f,-.6f}})
                world.panel(road.at(i,a+x0,l0),road.at(i+1,b+x0,r0),road.at(i,a+x1,l1),road.at(i+1,b+x1,r1),pale,Scenery::Concrete);
            if(d>=bay && d<1916) {
                bay+=2.7f;
                const auto n0=road.right[i];
                const Frame mark{m,road.at(i,0,-.018f),n0.z,-n0.x,&parts};
                mark.box(0,0,a-2.7f,.1f,.008f,5.1f,white);
            }
        }
    }
    void summit(Mesh &m,Scenery::Batches &parts,const std::function<void(P,float)> &lamp) const {
        const auto &post=line->posts.back();
        // The hall opens downhill, so its frame looks back along the rope.
        const Frame up=at(m,&parts,post.s,post.ground+.1f);
        const Frame f{m,up.base,-up.x,-up.z,&parts};
        f.box(-13,-26,0,31,25.9f,19,{.92f,.92f,.92f},Scenery::Masonry);
        f.box(-13,-.1f,0,31.3f,.12f,19.3f,{1,1,1},Scenery::Paving);
        hall(f,13,6.6f);
        const Frame g{m,f.pt(-13,0,0),f.z,-f.x,&parts};
        const float eave=9.3f-.13f*13;
        g.box(0,-.1f,-.02f,13.2f,1.35f,.36f,{1,1,1},Scenery::Masonry);
        g.box(0,1.2f,0,13.2f,eave-1.05f,.22f,wood,Scenery::Cladding);
        // Restaurant front towards the terrace: tall panes in a timber frame.
        for(int j=0;j<6;j++) {
            const float u=-5.25f+j*2.1f;
            if(j==2) {
                g.box(u,.02f,-.2f,1.7f,2.4f,.08f,{.05f,.09f,.11f},Scenery::Glass);
                g.box(u,2.42f,-.22f,1.95f,.15f,.18f,wood,Scenery::Timber);
            } else Scenery::window(g,u,.75f,-.1f,-1,1.75f,1.75f,2,wood,true);
            Scenery::window(g,u,4.15f,-.1f,-1,1.5f,1.5f,2,wood,true);
        }
        Scenery::lean(g,-6.6f,6.6f,-.1f,3.4f,-2.5f,3.0f,sheet,Scenery::Metal);
        for(float u:{-6.2f,-2.1f,2.1f,6.2f}) g.box(u,-.05f,-2.2f,.17f,2.95f,.17f,wood,Scenery::Timber);
        // Terrace with railings, tables, a telescope and the summit flag.
        for(int j=0;j<62;j++) f.box(-16.1f-j*.2f,.02f,0,.18f,.05f,18.6f,wood,Scenery::Timber);
        railing(f,{-28.3f,.05f,-9.3f},{-28.3f,.05f,9.3f});
        for(float side:{-1.f,1.f}) {
            railing(f,{-28.3f,.05f,side*9.3f},{-13.3f,.05f,side*9.3f});
            railing(f,{2.2f,.02f,side*9.3f},{-13.3f,.02f,side*9.3f});
            railing(f,{2.2f,.02f,side*9.3f},{2.2f,.02f,side*6.9f});
        }
        for(int j=0;j<3;j++) for(float side:{-1.f,1.f}) {
            const float u=-19.f-j*3.1f,v=side*(3.6f+.6f*(j%2));
            f.box(u,.8f,v,1.3f,.05f,.8f,wood,Scenery::Timber);
            f.box(u,.07f,v,.1f,.73f,.5f,dark);
            for(float w:{-1.f,1.f}) {
                f.box(u,.47f,v+w*.8f,1.3f,.05f,.3f,wood,Scenery::Timber);
                for(float x:{-.5f,.5f}) f.box(u+x,.07f,v+w*.8f,.06f,.4f,.26f,dark);
            }
        }
        Scenery::rod(f,{-27.4f,.05f,0},{-27.4f,1.25f,0},.05f,steel);
        Scenery::rod(f,{-27.7f,1.4f,0},{-27.0f,1.28f,0},.09f,blue);
        Scenery::rod(f,{-26.6f,.05f,8.6f},{-26.6f,9.2f,8.6f},.05f,white);
        for(int j=0;j<5;j++) f.panel(f.pt(-26.55f+j*.4f,7.2f,8.6f+.13f*sinf(j*1.3f)),f.pt(-26.15f+j*.4f,7.2f,8.6f+.13f*sinf(j*1.3f+1.3f)),f.pt(-26.55f+j*.4f,9.1f,8.6f+.13f*sinf(j*1.3f)),f.pt(-26.15f+j*.4f,9.1f,8.6f+.13f*sinf(j*1.3f+1.3f)),red,Scenery::Canvas);
        for(float way:{-.02f,.02f}) {
            f.box(-25.6f,7.95f,8.65f+way*4,1.1f,.36f,.02f,white);
            f.box(-25.6f,7.6f,8.65f+way*4,.36f,1.06f,.02f,white);
        }
        lamp(g.pt(0,2.8f,-1.7f),20);
        lamp(f.pt(-4.5f,6.4f,0),24);
    }
    // Lattice mast on four footings, with an arm that carries the rope saddles.
    void tower(Mesh &m,Scenery::Batches &parts,const Transit::Post &p) const {
        const P d=line->along();
        const Frame f{m,{p.at.x,p.ground,p.at.z},d.x,d.z,&parts};
        const float tall=p.at.y-p.ground,foot=3.1f,crown=.82f;
        auto half=[&](float y) {return foot+(crown-foot)*std::clamp(y/tall,0.f,1.f);};
        auto leg=[&](int j,float y) {const float r=half(y);return P{(j==0||j==3)?-r:r,y,j<2?-r:r};};
        for(int j=0;j<4;j++) {
            const P a=leg(j,0);
            f.box(a.x,-6,a.z,1.5f,6.5f,1.5f,pale,Scenery::Concrete);
            Scenery::rod(f,{a.x,-1.5f,a.z},leg(j,tall-.35f),.15f,steel);
        }
        // Panels get shorter towards the top.
        float y=0;
        while(y<tall-1.2f) {
            float next=y+std::max(1.5f,half(y)*1.55f);
            if(tall-next<1.6f) next=tall-.4f;
            for(int j=0;j<4;j++) {
                const int k=(j+1)%4;
                Scenery::rod(f,leg(j,next),leg(k,next),.06f,steel);
                Scenery::rod(f,leg(j,y),leg(k,next),.05f,steel);
                Scenery::rod(f,leg(k,y),leg(j,next),.05f,steel);
            }
            y=next;
        }
        for(float u:{-.8f,.8f}) {
            f.box(u,tall-.95f,0,.22f,.36f,2*lane+1.7f,steel);
            for(float side:{-1.f,1.f}) Scenery::rod(f,{u,tall-2.6f,side*.95f},{u,tall-.8f,side*(lane-.2f)},.07f,steel);
        }
        for(float side:{-1.f,1.f}) {
            // Saddles bend the rope over the arm.
            for(float w:{-.22f,.22f}) for(int j=-4;j<4;j++) {
                auto shoe=[&](int k) {const float u=k*.55f;return P{u,line->rope(p.s+u)-p.ground-.12f,side*lane+w};};
                Scenery::rod(f,shoe(j),shoe(j+1),.075f,dark);
            }
            f.box(0,tall-.58f,side*lane,1.9f,.4f,.7f,steel);
            // Service walkway.
            f.box(0,tall-.62f,side*(lane+1.15f),2.4f,.05f,.7f,dark);
            for(float u:{-1.15f,0.f,1.15f}) f.box(u,tall-.6f,side*(lane+1.48f),.05f,1.05f,.05f,steel);
            for(float h:{-.1f,.42f}) f.box(0,tall+h,side*(lane+1.48f),2.4f,.04f,.04f,steel);
            wheel(f,0,tall-1.3f,side*lane,.42f,.05f,{.68f,.44f,.03f});
        }
        // Ladder on the uphill face.
        for(float v:{-.22f,.22f}) Scenery::rod(f,{half(0)+.1f,.3f,v},{half(tall)+.1f,tall-.4f,v},.025f,steel);
        for(float h=.6f;h<tall-.5f;h+=.42f) f.box(half(h)+.1f,h,0,.03f,.03f,.44f,steel);
        Scenery::rod(f,{0,tall-.4f,0},{0,tall+2.6f,0},.05f,steel);
    }
    void ropes(Mesh &m) const {
        const float size=line->posts.back().s;
        const P d=line->along(),a=line->posts[0].at;
        const Frame world{m,{},1,0};
        auto at=[&](float s,float v,float drop) {return P{a.x+d.x*s-d.z*v,line->rope(s)-drop,a.z+d.z*s+d.x*v};};
        for(float s=-8.6f;s<size+8.6f;) {
            // Short pieces near the stations and towers, where the slope changes.
            float gap=9;
            for(auto &p:line->posts) gap=std::min(gap,std::max(1.1f,fabsf(p.s-s)*.5f));
            const float e=std::min(s+gap,size+8.6f);
            for(float side:{-1.f,1.f}) {
                for(float w:{-.22f,.22f}) Scenery::rod(world,at(s,side*lane+w,0),at(e,side*lane+w,0),.032f,dark);
                Scenery::rod(world,at(s,side*lane,.42f),at(e,side*lane,.42f),.018f,dark);
            }
            s=e;
        }
    }
    // Hanger and cabin for about forty people. The origin is the rope.
    static void cabin(const Frame &f) {
        constexpr float floor=-5.85f,roof=-3.25f,l=2.55f,w=1.22f;
        for(float side:{-1.f,1.f}) Scenery::rod(f,{0,-.2f,side*.16f},{0,-2.7f,side*.16f},.06f,steel);
        for(float side:{-1.f,1.f}) for(float u:{-1.f,1.f}) Scenery::rod(f,{0,-2.55f,side*.16f},{u*1.6f,roof+.1f,side*.75f},.05f,steel);
        for(float y:{-.9f,-1.6f,-2.3f}) f.box(0,y,0,.08f,.06f,.34f,steel);
        // Body with rounded corners: outline walked round once.
        constexpr float c=.34f;
        const float x[]={-l+c,l-c,l,l,l-c,-l+c,-l,-l},z[]={-w,-w,-w+c,w-c,w,w,w-c,-w+c};
        for(int j=0;j<8;j++) {
            const int k=(j+1)%8;
            auto face=[&](float y0,float y1,float grow0,float grow1,P tone,Scenery::Surface finish=Scenery::Plain) {
                f.panel(f.pt(x[j]*grow0,y0,z[j]*grow0),f.pt(x[k]*grow0,y0,z[k]*grow0),f.pt(x[j]*grow1,y1,z[j]*grow1),f.pt(x[k]*grow1,y1,z[k]*grow1),tone,finish);
            };
            face(floor-.18f,floor,.86f,1,dark);
            face(floor,floor+.92f,1,1.015f,red);
            face(floor+.92f,floor+2.18f,1.015f,.99f,{.98f,1,1},Scenery::Glass);
            face(floor+2.18f,roof,.99f,.95f,red);
            face(roof,roof+.16f,.95f,.72f,white);
            f.panel(f.pt(0,roof+.17f,0),f.pt(x[j]*.72f,roof+.16f,z[j]*.72f),f.pt(0,roof+.17f,0),f.pt(x[k]*.72f,roof+.16f,z[k]*.72f),white);
            f.panel(f.pt(0,floor-.18f,0),f.pt(x[j]*.86f,floor-.18f,z[j]*.86f),f.pt(0,floor-.18f,0),f.pt(x[k]*.86f,floor-.18f,z[k]*.86f),dark);
            // Corner posts between the panes.
            Scenery::rod(f,{x[j]*1.012f,floor+.9f,z[j]*1.012f},{x[j]*.99f,floor+2.2f,z[j]*.99f},.035f,red);
        }
        for(float side:{-1.f,1.f}) {
            const float v=side*(w+.02f);
            f.box(0,floor+.48f,v,3.9f,.16f,.02f,white);
            for(float u:{-.62f,0.f,.62f}) f.box(u,floor+.04f,v,.045f,2.3f,.05f,dark);
            for(float u:{-1.45f,1.45f}) f.box(u,floor+.92f,v,.05f,1.26f,.04f,red);
            f.box(0,floor+2.24f,side*w,1.9f,.12f,.1f,dark);
            f.box(1.6f,floor+.16f,v+side*.01f,.42f,.13f,.02f,white); f.box(1.6f,floor+.02f,v+side*.01f,.13f,.42f,.02f,white);
            for(float u:{-1.f,1.f}) f.box(side*(l+.03f),floor+.1f,u*.65f,.1f,.22f,.3f,dark);
            for(float v2:{-.4f,.4f}) f.box(side*(l+.012f),floor+.92f,v2,.04f,1.26f,.05f,red);
        }
        f.box(-1.3f,roof+.16f,.0f,1.1f,.22f,.8f,{.36f,.375f,.38f});
        // Hand rail on the roof for rescue work.
        for(float side:{-1.f,1.f}) Scenery::rod(f,{-1.6f,roof+.55f,side*.7f},{1.6f,roof+.55f,side*.7f},.018f,steel);
        for(float u:{-1.6f,1.6f}) for(float side:{-1.f,1.f}) Scenery::rod(f,{u,roof+.12f,side*.7f},{u,roof+.55f,side*.7f},.018f,steel);
    }
    static void carriage(const Frame &f) {
        for(float side:{-1.f,1.f}) {
            f.box(0,-.05f,side*.36f,3.7f,.34f,.07f,{.68f,.44f,.03f});
            for(int j=0;j<8;j++) wheel(f,-1.6f+j*.457f,.16f,side*.22f,.16f,.05f,steel);
        }
        for(float u:{-1.7f,0.f,1.7f}) f.box(u,-.12f,0,.16f,.14f,.8f,steel);
        f.box(0,-.42f,0,.5f,.4f,.34f,dark);
        f.box(0,-.48f,0,2.2f,.1f,.12f,dark);
    }
    void create(Scene &s,const Transit &route,const Circuit &road) {
        line=&route;
        auto mat=s.Entity_CreateMaterial("Cable car");
        auto &plain=*s.materials.GetComponent(mat);
        Circuit::finish(plain,.55f);
        Scenery::shaded.push_back(mat);
        auto lamp=[&](P p,float range) {
            auto id=s.Entity_CreateLight("Station lamp",p,{1,.72f,.42f},0,range,wi::scene::LightComponent::POINT);
            s.lights.GetComponent(id)->SetCastShadow(false);
            Scenery::lamps.push_back(id);
        };
        Mesh m;
        Scenery::Batches parts;
        valley(m,parts,road,lamp);
        summit(m,parts,lamp);
        for(size_t i=1;i+1<route.posts.size();i++) tower(m,parts,route.posts[i]);
        ropes(m);
        Scenery::furnish(s,m,mat,parts,1.6f);
        Sectors{}.split(s,m,260,false);

        auto paint=s.Entity_CreateMaterial("Cabin paint");
        auto &gloss=*s.materials.GetComponent(paint);
        Circuit::finish(gloss,.33f,true); gloss.SetReflectance(.035f);
        Scenery::shaded.push_back(paint);
        for(int k=0;k<2;k++) {
            Mesh shell,truck;
            Scenery::Batches fine,none;
            cabin({shell,{},1,0,&fine});
            carriage({truck,{},1,0,&none});
            cabins[k]=Scenery::solid(s,shell,paint,fine,"Cabin");
            carriages[k]=Scenery::solid(s,truck,paint,none,"Carriage");
        }
        update(s,0);
    }
    // Place of the first cabin along the rope. The other one mirrors it. Speed builds up and dies away over the first metres.
    float travel(float clock) const {
        const float from=-dock,to=line->posts.back().s+dock,size=to-from,soft=22,run=(size+soft)/speed;
        const float t=fmodf(clock,2*(run+pause));
        auto trip=[&](float t) {
            const float q=soft*2/speed,b=run-t;
            if(t<q) return speed*t*t/(2*q);
            if(b<q) return size-speed*b*b/(2*q);
            return speed*(t-q/2);
        };
        if(t<run) return from+trip(t);
        if(t<run+pause) return to;
        if(t<2*run+pause) return to-trip(t-run-pause);
        return from;
    }
    P hang(float s,float side) const {
        const P d=line->along(),a=line->posts[0].at;
        // The long carriage rides over the bend at a tower.
        const float y=(line->rope(s-1.2f)+line->rope(s+1.2f)+line->rope(s))/3;
        return {a.x+d.x*s-d.z*side*lane,y,a.z+d.z*s+d.x*side*lane};
    }
    void update(Scene &s,float dt) {
        time+=dt;
        const P d=line->along();
        const float yaw=atan2f(-d.z,d.x),first=travel(time),total=line->posts.back().s;
        for(int k=0;k<2;k++) {
            const float place=k?total-first:first,side=k?1.f:-1.f;
            const P p=hang(place,side);
            const float slope=(line->rope(place+1.7f)-line->rope(place-1.7f))/3.4f;
            // Slow sway across the rope, still inside the stations.
            const float open=std::clamp(std::min(place-6,total-6-place)/30,0.f,1.f);
            Railway::place(s,cabins[k],p,yaw,.008f*open*sinf(time*1.05f+k),.013f*open*sinf(time*.83f+2*k));
            Railway::place(s,carriages[k],p,yaw,atanf(slope));
        }
    }
};
}
