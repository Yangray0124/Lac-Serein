#pragma once
#include "Scenery.h"
#include "Transit.h"

namespace alpine {
// A metre-gauge line on two masonry viaducts between three tunnels, and the red train that runs on it.
struct Railway : Scenery {
    using Scene=wi::scene::Scene;
    static constexpr P red{.56f,.020f,.012f}, white{.80f,.79f,.74f}, dark{.030f,.033f,.037f}, grey{.30f,.32f,.33f}, mast{.135f,.145f,.145f}, steel{.23f,.235f,.24f},
        rust{.13f,.075f,.045f}, pale{.95f,.95f,.93f};
    static constexpr float half=2.15f, trough=.55f, ring=1.0f, stem=1.5f;
    static constexpr float pitch=18.1f, bogie=6.1f, speed=15, pause=14;
    static constexpr int count=5;
    const Transit *line=nullptr;
    std::vector<Entity> cars;
    std::array<Entity,2> beams{};
    float time=52;

    // Places an object whose +u points along d, with an optional climb.
    static void place(Scene &s,Entity id,P at,float yaw,float pitch,float roll=0) {
        auto &tr=*s.transforms.GetComponent(id);
        tr.ClearTransform();
        tr.RotateRollPitchYaw(P{roll,yaw,pitch});
        tr.Translate(at);
    }
    // Walls, piers and arches of one viaduct. All masonry is laid out in metres, so its courses run through.
    void viaduct(Mesh &m,Scenery::Batches &parts,const std::vector<Transit::Pier> &piers,float from,float to) const {
        auto q=[&](float s,float v,float y) {return line->beside(s,v,y);};
        const P stone{.92f,.92f,.92f},trim{1,1,1};
        // One vertical strip of side wall between two profiles below the deck.
        auto wall=[&](float a,float b,float ya,float yb) {
            for(float v:{-half,half}) lay(m,parts,Scenery::Masonry,q(a,v,ya),q(b,v,yb),q(a,v,-trough),q(b,v,-trough),a,b,a,b,ya,yb,-trough,-trough,stone);
        };
        for(size_t k=0;k<piers.size();k++) {
            const float s=piers[k].s;
            const float deep=line->at(s).y-piers[k].foot;
            // Solid abutments between the headwall and the first arch.
            if(k==0) for(float a=from;a<s-.01f;a+=1.25f) wall(a,std::min(a+1.25f,s),-deep-6,-deep-6);
            if(k+1==piers.size()) for(float a=s;a<to-.01f;a+=1.25f) wall(a,std::min(a+1.25f,to),-deep-6,-deep-6);
            float spring=1e9f;
            for(int side:{-1,1}) if(k+side<piers.size()) spring=std::min(spring,(fabsf(piers[k+side].s-s)/2-stem)+trough+ring);
            // Spandrel above the pier, then the tapered pier in lifts with a plain course between them.
            wall(s-stem,s,-spring,-spring);
            wall(s,s+stem,-spring,-spring);
            const P d=line->way(s),c=line->at(s);
            Frame f{m,c,d.x,d.z,&parts};
            auto wide=[&](float y,float base) {return base+.021f*(y-spring);};
            auto course=[&](float y) {f.box(0,-y-.2f,0,2*wide(y,stem)+.32f,.4f,2*wide(y,half)+.32f,trim,Scenery::Masonry);};
            if(spring<deep) course(spring);
            for(float top=spring;top<deep;top+=9.5f) {
                const float low=std::min(deep,top+9.5f);
                auto corner=[&](int j,float y) {return f.pt((j==0||j==3?-1:1)*wide(y,stem),-y,(j<2?-1:1)*wide(y,half));};
                for(int j=0;j<4;j++) {
                    const float base=j%2?half:stem,a=wide(top,base),b=wide(low,base);
                    lay(m,parts,Scenery::Masonry,corner(j,low),corner((j+1)%4,low),corner(j,top),corner((j+1)%4,top),-b,b,-a,a,-low,-low,-top,-top,stone);
                }
                if(low<deep) course(low);
            }
            if(k+1==piers.size()) break;
            // Semicircular arch with a ring of cut stones.
            const float e=piers[k+1].s,mid=(s+e)/2,r=(e-s)/2-stem;
            constexpr int n=18;
            for(int j=0;j<n;j++) {
                const float a=XM_PI*j/n,b=XM_PI*(j+1)/n;
                auto x=[&](float t,float radius) {return mid-radius*cosf(t);};
                auto y=[&](float t,float radius) {return -trough-ring-r+radius*sinf(t);};
                wall(x(a,r),x(b,r),y(a,r),y(b,r));
                lay(m,parts,Scenery::Masonry,q(x(a,r),-half,y(a,r)),q(x(a,r),half,y(a,r)),q(x(b,r),-half,y(b,r)),q(x(b,r),half,y(b,r)),
                    -half,half,-half,half,a*r,a*r,b*r,b*r,{.80f,.80f,.80f});
                for(float v:{-half,half}) {
                    const float out=v*1.035f;
                    const P tone=j%2?P{1,1,1}:P{.86f,.86f,.86f};
                    const float gap=.004f;
                    lay(m,parts,Scenery::Concrete,q(x(a+gap,r),out,y(a+gap,r)),q(x(b-gap,r),out,y(b-gap,r)),q(x(a+gap,r+.82f),out,y(a+gap,r+.82f)),q(x(b-gap,r+.82f),out,y(b-gap,r+.82f)),
                        a*r+j*.7f,b*r+j*.7f,a*r+j*.7f,b*r+j*.7f,3.1f,3.1f,3.9f,3.9f,tone);
                    lay(m,parts,Scenery::Concrete,q(x(a,r+.82f),v,y(a,r+.82f)),q(x(b,r+.82f),v,y(b,r+.82f)),q(x(a,r+.82f),out,y(a,r+.82f)),q(x(b,r+.82f),out,y(b,r+.82f)),
                        a*r,b*r,a*r,b*r,3.1f,3.1f,3.2f,3.2f,tone);
                }
            }
        }
        // Coping that overhangs the walls, carried on small corbels.
        for(float a=from;a<to-.01f;a+=2) {
            const float b=std::min(a+2,to);
            for(float side:{-1.f,1.f}) {
                const float x[]={half-.02f,half+.34f,half+.34f,half-.34f,half-.34f},y[]={-.62f,-.62f,-.22f,-.22f,-.62f};
                float run=0;
                for(int j=0;j<4;j++) {
                    const float next=run+hypotf(x[j+1]-x[j],y[j+1]-y[j]);
                    lay(m,parts,Scenery::Concrete,q(a,side*x[j],y[j]),q(b,side*x[j],y[j]),q(a,side*x[j+1],y[j+1]),q(b,side*x[j+1],y[j+1]),a,b,a,b,2.9f+run,2.9f+run,2.9f+next,2.9f+next,pale);
                    run=next;
                }
                const P d=line->way(a+.5f);
                for(float s:{a+.5f,a+1.5f}) if(s<to) Frame{m,line->beside(s,0,0),d.x,d.z,&parts}.box(0,-.86f,side*(half+.12f),.3f,.25f,.26f,trim,Scenery::Masonry);
            }
        }
    }
    // Opening with a ring of cut stones in a masonry front, retaining walls beside it and the lining behind.
    void portal(Mesh &m,Scenery::Batches &parts,const Transit::Gate &g) const {
        const P d=line->way(g.s),c=line->at(g.s);
        const Frame f{m,c,d.x*g.way,d.z*g.way,&parts};
        const P stone{.92f,.92f,.92f},trim{1,1,1};
        constexpr float w=Transit::bore,spring=Transit::spring,face=-.35f,wide=7.35f,top=9.2f,low=-15;
        constexpr int n=16;
        auto arch=[&](int j,float r) {float a=XM_PI*j/n;return DirectX::XMFLOAT2{-r*cosf(a),spring+r*sinf(a)};};
        auto front=[&](float v0,float y0,float v1,float y1,float v2,float y2,float v3,float y3) {
            lay(m,parts,Scenery::Masonry,f.pt(face,y0,v0),f.pt(face,y1,v1),f.pt(face,y2,v2),f.pt(face,y3,v3),v0,v1,v2,v3,y0,y1,y2,y3,stone);
        };
        for(int j=0;j<n;j++) {
            const auto a=arch(j,w),b=arch(j+1,w);
            front(a.x,a.y,b.x,b.y,a.x,top,b.x,top);
            // The ring stands proud of the wall. Its middle stone is larger.
            const bool key=j==n/2 || j==n/2-1;
            const float r=w+(key?1.05f:.78f),u=face-(key?.2f:.12f);
            const auto p=arch(j,r),q=arch(j+1,r);
            const P tone=key?trim:j%2?P{.99f,.99f,.99f}:P{.84f,.84f,.84f};
            lay(m,parts,Scenery::Concrete,f.pt(u,a.y,a.x),f.pt(u,b.y,b.x),f.pt(u,p.y,p.x),f.pt(u,q.y,q.x),j*.6f,j*.6f+.54f,j*.6f,j*.6f+.54f,3.1f,3.1f,3.9f,3.9f,tone);
            for(auto [e0,e1]:{std::pair{p,q},std::pair{a,b}})
                lay(m,parts,Scenery::Concrete,f.pt(u,e0.y,e0.x),f.pt(u,e1.y,e1.x),f.pt(face+.6f,e0.y,e0.x),f.pt(face+.6f,e1.y,e1.x),0,.6f,0,.6f,3.1f,3.1f,3.6f,3.6f,tone);
        }
        for(float side:{-1.f,1.f}) {
            front(side*w,low,side*wide,low,side*w,top,side*wide,top);
            for(int j=0;j<6;j++) f.box(face-.06f,-.7f+j*.62f,side*(w+(j%2?.32f:.42f)),.14f,.6f,j%2?.64f:.84f,j%2?trim:P{.84f,.84f,.84f},Scenery::Concrete);
            // Pilasters and the outer end of the front.
            f.box(face+.05f,low,side*(wide-.5f),.7f,top-low+.2f,1.05f,trim,Scenery::Masonry);
            f.box(.6f,low,side*(wide-.4f),1.9f,top-low-.04f,.8f,stone,Scenery::Masonry);
            // The fill above the tunnel is held by a wall on either side. The hill swallows it where the ground is higher.
            for(int j=0;j<6;j++) {
                const float a=1.4f+j*2.2f;
                f.box(a+1.1f,low,side*Transit::retain,2.2f,top-low-.1f-.12f*j,1.25f,stone,Scenery::Masonry);
                f.box(a+1.1f,top-.1f-.12f*j,side*Transit::retain,2.2f,.22f,1.5f,pale,Scenery::Concrete);
            }
            // Short wing walls in front, stepping down.
            for(int j=0;j<4;j++) {
                const float tall=4.6f-1.15f*j;
                f.box(-1.05f-j*1.4f,-4,side*3.75f,1.4f,4+tall,.7f,stone,Scenery::Masonry);
                f.box(-1.05f-j*1.4f,tall,side*3.75f,1.44f,.2f,.95f,pale,Scenery::Concrete);
            }
        }
        f.box(.55f,top,0,2.4f,.42f,2*wide+.7f,pale,Scenery::Concrete);
        f.box(.55f,top-.28f,0,2.15f,.28f,2*wide+.3f,trim,Scenery::Masonry);
        f.box(face-.05f,7.05f,0,.14f,.78f,2.5f,pale,Scenery::Concrete);
    }
    // Lining between two distances. It gets darker away from the nearest opening.
    void lining(Mesh &m,Scenery::Batches &parts,float from,float to) const {
        constexpr int n=12;
        auto shade=[&](float s) {return .9f*expf(-std::max(0.f,line->depth(s))/7.5f);};
        for(float a=from;a<to-.01f;) {
            const float depth=line->depth(a+.5f),b=std::min(a+(depth<24?2.f:6.f),to);
            const auto finish=depth<9?Scenery::Masonry:Scenery::Concrete;
            float run=0;
            for(int j=-1;j<=n;j++) {
                auto edge=[&](int k) {
                    if(k<0) return DirectX::XMFLOAT2{-Transit::bore,-.6f};
                    if(k>n) return DirectX::XMFLOAT2{Transit::bore,-.6f};
                    float t=XM_PI*k/n;
                    return DirectX::XMFLOAT2{-Transit::bore*cosf(t),Transit::spring+Transit::bore*sinf(t)};
                };
                const auto p=edge(j),q=edge(j+1);
                const float next=run+hypotf(q.x-p.x,q.y-p.y);
                const float x=shade(a),y=shade(b);
                Scenery::lay(m,parts,finish,line->beside(a,p.x,p.y),line->beside(b,p.x,p.y),line->beside(a,q.x,q.y),line->beside(b,q.x,q.y),a,b,a,b,run,run,next,next);
                const size_t size=m.vertex_colors.size();
                for(int k=0;k<4;k++) {float v=k%2?y:x;m.vertex_colors[size-4+k]=wi::Color::fromFloat3({v,v,v}).rgba;}
                run=next;
            }
            a=b;
        }
    }
    // Ballast, sleepers and rails.
    void track(Mesh &m,Scenery::Batches &parts) const {
        auto tone=[&](float s) {float v=expf(-std::max(0.f,line->depth(s))/7.5f);return P{v,v,v};};
        const float from=line->gates[0].s-60,to=line->gates[3].s+60;
        for(float a=from;a<to;a+=2) {
            const float b=a+2;
            const P t=tone(a+1);
            const float x[]={-2.75f,-1.8f,-1.28f,1.28f,1.8f,2.75f},y[]={-.52f,-.50f,-.16f,-.16f,-.50f,-.52f};
            float run=0;
            for(int j=0;j<5;j++) {
                const float next=run+hypotf(x[j+1]-x[j],y[j+1]-y[j]);
                const float narrow=line->depth(a+1)<-1?.68f:1;
                const float l=fabsf(x[j])>2?x[j]*narrow:x[j],r=fabsf(x[j+1])>2?x[j+1]*narrow:x[j+1];
                Scenery::lay(m,parts,Scenery::Gravel,line->beside(a,l,y[j]),line->beside(b,l,y[j]),line->beside(a,r,y[j+1]),line->beside(b,r,y[j+1]),a,b,a,b,run,run,next,next,t);
                run=next;
            }
            for(float side:{-1.f,1.f}) {
                const float c=side*.535f;
                const P head{steel.x*t.x+.002f,steel.y*t.x+.002f,steel.z*t.x+.002f},web{rust.x*t.x,rust.y*t.x,rust.z*t.x};
                Circuit::coat(m,line->beside(a,c-.036f,0),line->beside(b,c-.036f,0),line->beside(a,c+.036f,0),line->beside(b,c+.036f,0),head);
                for(float e:{-1.f,1.f}) Circuit::coat(m,line->beside(a,c+e*.036f,-.02f),line->beside(b,c+e*.036f,-.02f),line->beside(a,c+e*.05f,-.16f),line->beside(b,c+e*.05f,-.16f),web);
            }
        }
        for(float s=line->gates[0].s-26;s<line->gates[3].s+26;s+=.66f) {
            if(line->depth(s)>26) continue;
            const P d=line->way(s),c=line->at(s);
            Frame{m,c,d.x,d.z,&parts}.box(0,-.27f,0,.24f,.15f,2.0f,Scenery::sawn,Scenery::Timber);
        }
    }
    // Railings, masts and contact wire. Thin parts live in their own object with a short draw distance.
    void fittings(Mesh &m) const {
        const float ends[2][2]={{line->gates[0].s,line->gates[1].s},{line->gates[2].s,line->gates[3].s}};
        for(auto &range:ends) {
            const float from=range[0],to=range[1];
            for(float side:{-1.f,1.f}) {
                const float v=side*(half+.2f);
                const int n=int((to-from-1)/2.2f);
                for(int j=0;j<=n;j++) {
                    const float a=from+.5f+(to-from-1)*j/n,b=from+.5f+(to-from-1)*std::min(j+1,n)/n;
                    const P d=line->way(a);
                    Frame{m,line->beside(a,v,-.24f),d.x,d.z}.box(0,0,0,.055f,1.22f,.055f,dark);
                    if(j<n) for(float y:{.12f,.52f,.94f}) for(float t:{0.f,.045f})
                        Circuit::coat(m,line->beside(a,v-.02f+t,y),line->beside(b,v-.02f+t,y),line->beside(a,v+.02f-t*.4f,y+.045f),line->beside(b,v+.02f-t*.4f,y+.045f),dark);
                }
            }
            // Masts stand on the outside of the curve, bolted to the parapet.
            const int spans=std::max(1,int(roundf((to-from-8)/34)));
            const float gap=(to-from-8)/spans,out=-(half+.52f);
            auto contact=[&](float s) {return line->beside(s,.16f*sinf((s-from)/gap*XM_PI),5.02f);};
            for(int j=0;j<=spans;j++) {
                const float s=from+4+gap*j;
                const P d=line->way(s),c=line->at(s);
                const Frame f{m,c,d.x,d.z};
                // Rolled H section with a cap, on two brackets.
                for(float flange:{-.085f,.085f}) f.box(flange,-1.5f,out,.018f,8.3f,.17f,mast);
                f.box(0,-1.5f,out,.16f,8.3f,.014f,mast);
                for(float y:{-1.25f,-.5f}) f.box(0,y,out+.2f,.34f,.14f,.34f,mast);
                Scenery::rod(f,{0,6.55f,out},{0,6.35f,.1f},.03f,mast);
                Scenery::rod(f,{0,5.35f,out},{0,6.32f,-.4f},.026f,mast);
                Scenery::rod(f,{0,5.35f,out},{0,5.30f,.1f},.02f,mast);
                Scenery::rod(f,{0,5.3f,.1f},{0,5.04f,.3f},.016f,mast);
                for(float y:{5.35f,6.55f}) Scenery::rod(f,{0,y,out+.14f},{0,y-.01f,out+.44f},.075f,{.22f,.07f,.035f});
                if(j==spans) break;
                constexpr int n=12;
                auto carrier=[&](float t) {return line->beside(s+gap*t,.05f,6.33f-3.3f*t*(1-t));};
                for(int k=0;k<n;k++) {
                    const float a=float(k)/n,b=float(k+1)/n;
                    const Frame world{m,{},1,0};
                    Scenery::rod(world,contact(s+gap*a),contact(s+gap*b),.014f,dark);
                    Scenery::rod(world,carrier(a),carrier(b),.014f,dark);
                    if(k%2) Scenery::rod(world,carrier(a),contact(s+gap*a),.007f,dark);
                }
            }
        }
    }

    // One vehicle, 17.4 m over the ends. The cab is at +u.
    static void car(const Frame &f,bool cab) {
        constexpr float nose=8.7f;
        // Outline from the skirt to the crown: half width and height above the rail.
        static constexpr float wide[]={1.20f,1.33f,1.34f,1.34f,1.32f,1.22f,.92f,.45f},level[]={.46f,.62f,1.62f,2.62f,2.95f,3.28f,3.55f,3.68f};
        auto lean=[&](float y) {return std::max(0.f,y-1.55f)*.46f;};
        // t grows from 0 at the bulkhead behind the cab to 1 at the windscreen.
        auto skin=[&](float t,int k,float side) {
            const float y=level[k];
            return f.pt(cab?nose-1.75f+t*(1.75f-lean(y)):nose-1.75f+t*1.75f,y,side*wide[k]*(cab?1-.20f*t*t:1));
        };
        auto body=[&](float a,float b,int k,P tone,Scenery::Surface finish=Scenery::Plain) {
            for(float side:{-1.f,1.f}) f.panel(f.pt(a,level[k],side*wide[k]),f.pt(b,level[k],side*wide[k]),f.pt(a,level[k+1],side*wide[k+1]),f.pt(b,level[k+1],side*wide[k+1]),tone,finish);
        };
        const float back=-nose,fore=nose-1.75f;
        for(int k:{0,1,3}) body(back,fore,k,k==0?dark:red);
        for(int k:{4,5,6}) body(back,fore,k,k==4?red:grey);
        f.panel(f.pt(back,level[7],-wide[7]),f.pt(fore,level[7],-wide[7]),f.pt(back,level[7],wide[7]),f.pt(fore,level[7],wide[7]),grey);
        // Window band: panes between narrow pillars, doors near both ends.
        const float doors[]={-6.05f,cab?4.35f:6.05f};
        float u=back;
        auto pane=[&](float a,float b) {
            body(a,b,2,{.98f,1,1},Scenery::Glass);
            for(float side:{-1.f,1.f}) for(float y:{1.62f,2.34f}) f.box((a+b)/2,y,side*1.345f,b-a,.035f,.03f,dark);
        };
        for(int j=0;j<=2;j++) {
            const float end=j<2?doors[j]-.72f:fore;
            const int n=std::max(1,int(roundf((end-u)/1.75f)));
            const float w=(end-u)/n;
            for(int i=0;i<n;i++) {
                const bool blank=w<.7f;
                if(blank) {body(u+i*w,u+(i+1)*w,2,red);continue;}
                body(u+i*w,u+i*w+.11f,2,red);
                pane(u+i*w+.11f,u+(i+1)*w-.11f);
                body(u+(i+1)*w-.11f,u+(i+1)*w,2,red);
            }
            if(j==2) break;
            // Double-leaf door, recessed a little, with a yellow button and a step.
            const float d=doors[j];
            body(d-.72f,d+.72f,2,red);
            for(float side:{-1.f,1.f}) {
                f.box(d,.66f,side*1.335f,1.36f,2.02f,.03f,{.70f,.69f,.65f});
                for(float leaf:{-.34f,.34f}) f.box(d+leaf,1.42f,side*1.35f,.44f,1.08f,.03f,{.98f,1,1},Scenery::Glass);
                f.box(d,.66f,side*1.352f,.03f,2.02f,.03f,dark);
                f.box(d+.8f,1.5f,side*1.35f,.08f,.12f,.03f,{.75f,.5f,.03f});
                f.box(d,.42f,side*1.32f,1.3f,.06f,.3f,grey);
            }
            u=d+.72f;
        }
        for(float side:{-1.f,1.f}) {
            f.box((back+fore)/2,1.40f,side*1.342f,fore-back,.10f,.02f,white);
            f.box((back+fore)/2,3.05f,side*1.315f,fore-back,.03f,.05f,dark);
        }
        // Ends.
        auto wallEnd=[&](float u) {
            for(int k=0;k<7;k++) f.panel(f.pt(u,level[k],-wide[k]),f.pt(u,level[k],wide[k]),f.pt(u,level[k+1],-wide[k+1]),f.pt(u,level[k+1],wide[k+1]),dark);
            // Folded bellows, half of them on each car.
            for(int fold=0;fold<4;fold++) {
                const float x=u+(u>0?1.f:-1.f)*(.045f+.09f*fold),in=fold%2?.05f:0;
                f.box(x,.66f+in,0,.07f,2.72f-2*in,2.34f-2*in,{.05f,.052f,.056f});
            }
        };
        wallEnd(back);
        if(cab) {
            constexpr int n=5;
            for(float side:{-1.f,1.f}) for(int j=0;j<n;j++) for(int k=0;k<7;k++) {
                const float a=float(j)/n,b=float(j+1)/n;
                const bool glass=k==2 && j>0 && j<4;
                f.panel(skin(a,k,side),skin(b,k,side),skin(a,k+1,side),skin(b,k+1,side),glass?P{.03f,.2f,.2f}:k==0?dark:k>4?grey:red,glass?Scenery::Glass:Scenery::Plain);
            }
            for(int k=0;k<7;k++) {
                const bool screen=k==2 || k==3;
                f.panel(skin(1,k,-1),skin(1,k,1),skin(1,k+1,-1),skin(1,k+1,1),k==0?dark:screen?P{.02f,.03f,.035f}:red);
            }
            for(float side:{-1.f,1.f}) f.panel(skin(.0f,7,side),skin(1,7,side),f.pt(fore,level[7],0),f.pt(nose-lean(level[7]),level[7],0),grey);
            // Broad white band with the cross, three lamps and two red tail lamps, wipers, coupler and plough.
            f.box(nose+.005f,1.16f,0,.03f,.16f,2.04f,white);
            f.box(nose+.02f,.86f,0,.03f,.12f,.36f,white); f.box(nose+.02f,.74f,0,.03f,.36f,.12f,white);
            for(float side:{-1.f,1.f}) {
                f.box(nose+.02f,1.36f,side*.78f,.05f,.17f,.25f,{1,1,1},Scenery::Glow);
                f.box(nose+.02f,.98f,side*.80f,.05f,.10f,.14f,{.5f,.01f,.01f});
                Scenery::rod(f,{nose-.02f,1.62f,side*.18f},{nose-.44f,2.5f,side*.52f},.014f,dark);
                f.box(nose-.35f,.5f,side*.78f,.8f,.3f,.35f,dark);
                f.box(nose-.9f,2.05f,side*1.42f,.1f,.42f,.12f,dark);
            }
            f.box(nose-.72f,3.13f,0,.1f,.17f,.3f,{1,1,1},Scenery::Glow);
            f.box(nose-.62f,2.92f,0,.06f,.16f,1.1f,{.03f,.03f,.03f});
            f.box(nose+.18f,.60f,0,.5f,.22f,.32f,dark);
            f.panel(f.pt(nose+.22f,.16f,0),f.pt(nose-.12f,.16f,1.1f),f.pt(nose+.08f,.5f,0),f.pt(nose-.12f,.5f,1.1f),dark);
            f.panel(f.pt(nose+.22f,.16f,0),f.pt(nose-.12f,.16f,-1.1f),f.pt(nose+.08f,.5f,0),f.pt(nose-.12f,.5f,-1.1f),dark);
            // Single-arm pantograph and roof gear.
            const float p=-1.4f;
            f.box(p,3.72f,0,1.7f,.08f,1.3f,dark);
            for(float x:{-.7f,.7f}) for(float v:{-.5f,.5f}) f.box(p+x,3.64f,v,.13f,.26f,.13f,{.24f,.08f,.04f});
            Scenery::rod(f,{p-.6f,3.85f,0},{p+.75f,4.42f,0},.045f,dark);
            for(float v:{-.1f,.1f}) Scenery::rod(f,{p+.75f,4.42f,0},{p-.35f,4.94f,v*3},.028f,dark);
            for(float x:{-.14f,.14f}) Scenery::rod(f,{p-.35f+x,4.97f,-.75f},{p-.35f+x,4.97f,.75f},.022f,dark);
            for(float v:{-1.f,1.f}) for(float x:{-.14f,.14f}) Scenery::rod(f,{p-.35f+x,4.97f,v*.75f},{p-.35f+x,4.8f,v*.98f},.02f,dark);
            f.box(p+3.4f,3.66f,0,2.4f,.30f,1.35f,{.36f,.375f,.38f});
            f.box(p-3.2f,3.66f,0,2.0f,.26f,1.3f,{.36f,.375f,.38f});
        } else {
            for(int k:{0,1,2,3,4,5,6}) for(float side:{-1.f,1.f}) f.panel(skin(0,k,side),skin(1,k,side),skin(0,k+1,side),skin(1,k+1,side),k==0?dark:k>4?grey:red);
            f.panel(skin(0,7,-1),skin(1,7,-1),skin(0,7,1),skin(1,7,1),grey);
            wallEnd(nose);
            f.box(0,3.66f,0,3.6f,.24f,1.4f,{.36f,.375f,.38f});
            for(int j=-3;j<=3;j++) f.box(j*.48f,3.9f,0,.3f,.02f,1.1f,dark);
        }
        // Equipment boxes and bogies.
        for(float x:{-2.6f,-.4f,2.1f}) for(float side:{-1.f,1.f}) f.box(x,.3f,side*.82f,1.7f,.5f,.7f,{.055f,.058f,.06f});
        for(float b:{-bogie,bogie}) {
            for(float side:{-1.f,1.f}) {
                f.box(b,.40f,side*.80f,2.9f,.2f,.13f,dark);
                f.box(b,.34f,side*.82f,.62f,.42f,.2f,{.07f,.07f,.072f});
                for(float axle:{-1.f,1.f}) {
                    f.box(b+axle,.27f,side*.84f,.3f,.27f,.16f,{.07f,.07f,.072f});
                    for(int j=0;j<14;j++) {
                        auto rim=[&](int k,float r,float v) {return f.pt(b+axle+r*cosf(k*.448799f),.39f+r*sinf(k*.448799f),side*v);};
                        f.panel(rim(j,.39f,.50f),rim(j+1,.39f,.50f),rim(j,.39f,.60f),rim(j+1,.39f,.60f),grey);
                        f.panel(rim(j,.39f,.60f),rim(j+1,.39f,.60f),f.pt(b+axle,.39f,side*.61f),f.pt(b+axle,.39f,side*.61f),{.10f,.09f,.085f});
                    }
                }
            }
        }
    }

    void create(Scene &s,const Transit &route) {
        line=&route;
        auto mat=s.Entity_CreateMaterial("Railway");
        auto &plain=*s.materials.GetComponent(mat);
        Circuit::finish(plain,.7f);
        Scenery::shaded.push_back(mat);
        Mesh m;
        Scenery::Batches parts;
        for(int k=0;k<2;k++) {
            std::vector<Transit::Pier> piers;
            for(auto &p:route.piers) if(p.bridge==k) piers.push_back(p);
            if(piers.size()<2) throw std::runtime_error("Viaduct without piers");
            viaduct(m,parts,piers,route.gates[2*k].s,route.gates[2*k+1].s);
        }
        for(auto &g:route.gates) portal(m,parts,g);
        lining(m,parts,route.gates[0].s-130,route.gates[0].s);
        lining(m,parts,route.gates[1].s,route.gates[2].s);
        lining(m,parts,route.gates[3].s,route.gates[3].s+130);
        track(m,parts);
        Scenery::furnish(s,m,mat,parts);
        Sectors{}.split(s,m,180,false);
        Mesh thin;
        fittings(thin);
        thin.subsets.resize(1); thin.subsets[0].materialID=mat;
        thin.subsets[0].indexCount=uint32_t(thin.indices.size());
        const size_t start=s.objects.GetCount();
        Sectors{}.split(s,thin,150,false);
        for(size_t i=start;i<s.objects.GetCount();i++) s.objects[i].draw_distance=520;

        auto paint=s.Entity_CreateMaterial("Rolling stock");
        auto &gloss=*s.materials.GetComponent(paint);
        Circuit::finish(gloss,.34f,true); gloss.SetReflectance(.035f);
        Scenery::shaded.push_back(paint);
        std::array<Entity,2> model{};
        for(int k=0;k<2;k++) {
            Mesh shell;
            Scenery::Batches fine;
            car({shell,{},1,0,&fine},k==0);
            model[k]=solid(s,shell,paint,fine,k==0?"Driving car":"Coach");
        }
        for(int j=0;j<count;j++) {
            const int k=j==0 || j==count-1?0:1;
            if(j<2) {cars.push_back(model[k]);continue;}
            auto obj=s.Entity_CreateObject("Train");
            s.objects.GetComponent(obj)->meshID=s.objects.GetComponent(model[k])->meshID;
            cars.push_back(obj);
        }
        for(auto &id:beams) {
            id=s.Entity_CreateLight("Headlight",{},{1,.86f,.62f},0,30,wi::scene::LightComponent::POINT);
            s.lights.GetComponent(id)->SetCastShadow(false);
            Scenery::lamps.push_back(id);
        }
        update(s,0);
    }
    // Middle of the train. It turns round out of sight, well inside the outer tunnels.
    float middle(float clock) const {
        const float reach=count*pitch/2+34,from=line->gates[0].s-reach,to=line->gates[3].s+reach,run=(to-from)/speed;
        const float t=fmodf(clock,2*(run+pause));
        if(t<run) return from+t*speed;
        if(t<run+pause) return to;
        if(t<2*run+pause) return to-(t-run-pause)*speed;
        return from;
    }
    void update(Scene &s,float dt) {
        time+=dt;
        const float centre=middle(time);
        for(int j=0;j<count;j++) {
            const float c=centre+(count-1)*pitch/2-j*pitch;
            const P a=line->at(c-bogie),b=line->at(c+bogie);
            const float turn=j==count-1?-1.f:1.f;
            const float dx=(b.x-a.x)*turn,dz=(b.z-a.z)*turn,dy=(b.y-a.y)*turn;
            place(s,cars[j],{(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2},atan2f(-dz,dx),atan2f(dy,hypotf(dx,dz)));
            // No sky light reaches the inside of a tunnel.
            const float dim=.02f+.98f*(1-std::clamp((line->depth(c)+3)/13,0.f,1.f));
            s.objects.GetComponent(cars[j])->color={dim,dim,dim,1};
        }
        for(int k=0;k<2;k++) {
            const float end=(k?-1.f:1.f)*((count*pitch)/2+2.2f);
            const P p=line->beside(centre+end,0,1.7f);
            auto &tr=*s.transforms.GetComponent(beams[k]);
            tr.ClearTransform();
            tr.Translate(p);
        }
    }
};
}
