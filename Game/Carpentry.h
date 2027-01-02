#pragma once
#include "Circuit.h"

namespace alpine {
// What buildings are made of: surfaces, frames, boxes with eased edges, round bars, walls with openings, roofs, windows and doors.
struct Carpentry {
    using P=Circuit::P;
    using Mesh=Circuit::Mesh;
    enum Surface { Plain, Boards, Render, Slate, Glass, Cladding, Timber, Concrete, Masonry, Metal, Gravel, Asphalt, Glow, Paving, Path, Paint, Canvas, Leaf };
    // Width of the scanned wall in metres.
    static constexpr float formwork=2.71f;
    // Modelled things that belong to a building. Kit::place() sets them down once all builders are done.
    struct Spot { const char *model; P at; float yaw,scale=1; P tone{1,1,1}; float reach=260; };
    static inline std::vector<Spot> spots;
    using Batches=std::array<std::vector<uint32_t>,15>;
    // Boards, Cladding and Timber are cuts of the same planks. Other finishes have a scan each.
    static int slot(Surface finish) {
        switch(finish) {
        case Boards: case Cladding: case Timber: return 0;
        case Render: return 1; case Slate: return 2; case Glass: return 3; case Concrete: return 4;
        case Masonry: return 5; case Metal: return 6; case Gravel: return 7; case Asphalt: return 8; case Glow: return 9;
        case Paving: return 10; case Path: return 11; case Paint: return 12; case Canvas: return 13; case Leaf: return 14;
        default: throw std::runtime_error("Surface without a material");
        }
    }
    // Width of one repeat in metres.
    static float tile(Surface finish) {
        switch(finish) {
        case Boards: return 2; case Cladding: return 1.35f; case Render: return 2.4f; case Slate: return 3; case Concrete: return formwork;
        case Masonry: return 2.055f; case Metal: return 2.7f; case Gravel: return 2; case Asphalt: return 3.2f; case Paving: return 1.8f; case Path: return 3; case Canvas: return .45f;
        default: return 1;
        }
    }
    // A quad whose texture coordinates are given in metres, so long walls run on without a seam. a to b follows u.
    static void lay(Mesh &m,Batches &parts,Surface finish,P a,P b,P c,P d,float u0,float u1,float u2,float u3,float v0,float v1,float v2,float v3,P tint={1,1,1}) {
        Circuit::quad(m,a,b,c,d,tint);
        const float size=tile(finish),u=floorf(std::min({u0,u1,u2,u3})/size),v=floorf(std::min({v0,v1,v2,v3})/size);
        auto uv=m.vertex_uvset_0.end()-4;
        uv[0]={u0/size-u,v0/size-v}; uv[1]={u1/size-u,v1/size-v}; uv[2]={u2/size-u,v2/size-v}; uv[3]={u3/size-u,v3/size-v};
        if(finish==Plain) return;
        auto &indices=parts[slot(finish)];
        indices.insert(indices.end(),m.indices.end()-6,m.indices.end());
        m.indices.resize(m.indices.size()-6);
    }
    struct Frame {
        Mesh &m;
        P base;
        float x,z;
        Batches *parts=nullptr;
        P pt(float u,float y,float v) const {
            return {base.x+x*u-z*v,base.y+y,base.z+z*u+x*v};
        }
        // Heading of a model that faces the direction u, v.
        float yaw(float u,float v) const {return atan2f(x*u-z*v,z*u+x*v);}
        // A modelled thing at this place, facing u, v.
        void prop(const char *model,P at,float u,float v,float scale=1,P tone={1,1,1}) const {spots.push_back({model,pt(at.x,at.y,at.z),yaw(u,v),scale,tone});}
        // Gives a vertex another normal but keeps the side it is on, because panel() turns some faces to lay out the grain.
        static void direct(Mesh &m,size_t i,P n) {
            const P &old=m.vertex_normals[i];
            if(old.x*n.x+old.y*n.y+old.z*n.z<0) n={-n.x,-n.y,-n.z};
            m.vertex_normals[i]=n;
        }
        void panel(P a,P b,P c,P d,P color,Surface finish=Plain) const {
            if(finish==Plain || !parts) {
                Circuit::coat(m,a,b,c,d,color);
                return;
            }
            auto length=[](P p,P q) {return sqrtf((p.x-q.x)*(p.x-q.x)+(p.y-q.y)*(p.y-q.y)+(p.z-q.z)*(p.z-q.z));};
            if(finish==Timber || finish==Paint) {
                // One piece of sawn wood: the grain follows the long side and no joint crosses it.
                // The scan is 2 m wide with nine boards.
                bool turn=length(a,b)>length(a,c);
                if(turn) std::swap(b,c);
                float seed=fabsf(sinf(a.x*12.99f+a.y*78.23f+a.z*37.72f)*4375.85f), luck=seed-floorf(seed);
                float wide=.098f*std::min(1.f,length(a,b)/.2f), from=.066f+.1113f*floorf(luck*8.99f)+(.098f-wide)*fmodf(luck*37,1.f), start=fmodf(luck*91,1.f);
                // Dark colours stand for wood treated with tar oil.
                float shade=(color.x<.1f?.42f:.80f)+.20f*fmodf(luck*53,1.f);
                if(finish==Timber) color={shade,.88f*shade,.72f*shade};
                Circuit::quad(m,a,b,c,d,color,1,start,start+length(a,c)/2);
                for(size_t n=m.vertex_uvset_0.size(),k=0;k<4;k++) m.vertex_uvset_0[n-4+k].x=from+(k%2?wide:0);
                auto &indices=parts->at(slot(finish));
                indices.insert(indices.end(),m.indices.end()-6,m.indices.end());
                m.indices.resize(m.indices.size()-6);
                return;
            }
            if(finish==Masonry || finish==Gravel || finish==Asphalt || finish==Paving || finish==Path) {
                // Project in world metres. Courses stay level and meet at every joint.
                auto level=[&](P p,P q) {return fabsf(p.y-q.y)/std::max(length(p,q),1e-4f);};
                if(level(a,b)>level(a,c)) std::swap(b,c);
                float dx=b.x-a.x,dz=b.z-a.z,l=std::max(hypotf(dx,dz),1e-4f);
                dx/=l; dz/=l;
                bool wall=level(a,c)>.35f;
                auto u=[&](P p) {return p.x*dx+p.z*dz;};
                auto v=[&](P p) {return wall?p.y:p.z*dx-p.x*dz;};
                lay(m,*parts,finish,a,b,c,d,u(a),u(b),u(c),u(d),v(a),v(b),v(c),v(d),color);
                return;
            }
            bool boards=finish==Boards || finish==Cladding;
            float u=length(a,b)/tile(finish),v=length(a,c)/tile(finish);
            if(boards) color={1,.88f,.72f};
            if(finish==Concrete) color={1,1,1};
            // One stable random number per pane decides which rooms are lit. Lamp heads pass white.
            if(finish==Glass && color.y<.9f) {
                float seed=sinf(a.x*12.99f+a.y*78.23f+a.z*37.72f)*4375.85f;
                color.x=seed-floorf(seed);
            }
            if(finish==Slate) color=color.x>.16f?P{1,.46f,.29f}:P{.72f,.78f,.89f};
            if(finish==Slate || finish==Metal) {
                // Run slates along the ridge with the lap facing downhill, and metal ribs down the slope.
                Circuit::quad(m,a,c,b,d,color,v,0,u);
            } else {
                Circuit::quad(m,a,b,c,d,color,u,v,0);
                if(length(c,d)<length(a,b)*.25f) {
                    auto n=m.vertex_uvset_0.size();
                    m.vertex_uvset_0[n-2].x=u*.498f;
                    m.vertex_uvset_0[n-1].x=u*.502f;
                }
            }
            auto &indices=parts->at(slot(finish));
            indices.insert(indices.end(),m.indices.end()-6,m.indices.end());
            m.indices.resize(m.indices.size()-6);
        }
        void box(float u,float y,float v,float w,float h,float depth,P color,Surface finish=Plain) const {
            // Parts of a building often end in one plane, where the two surfaces would flicker. Every finish gets its own few
            // millimetres: posts stand out from masonry, masonry from boards.
            static int turn=0;
            const bool level=h<std::max(w,depth);
            const float proud=(finish==Concrete || finish==Paving?2.5f:finish==Masonry?5.f:finish==Paint || finish==Plain?7.5f:finish==Timber?(level?12.5f:10.f):0.f)+.8f*(turn++%3);
            auto grow=[&](float size) {return std::min(proud*.001f,size*.02f);};
            float a=u-w/2-grow(w),b=u+w/2+grow(w),c=v-depth/2-grow(depth),d=v+depth/2+grow(depth),t=y+h+grow(h);
            y-=grow(h);
            // Nothing real ends in a perfect edge. A small round catches the light along every corner.
            const float thin=std::min({w,h,depth}),widest=finish==Render?.030f:finish==Concrete?.016f:finish==Timber?.010f:finish==Plain || finish==Paint?.007f:0;
            if(const float r=std::min(widest,.17f*thin); r>.0028f) {rounded({a,y,c},{b,t,d},r,color,finish); return;}
            panel(pt(a,y,c),pt(b,y,c),pt(a,t,c),pt(b,t,c),color,finish);
            panel(pt(b,y,d),pt(a,y,d),pt(b,t,d),pt(a,t,d),color,finish);
            panel(pt(a,y,d),pt(a,y,c),pt(a,t,d),pt(a,t,c),color,finish);
            panel(pt(b,y,c),pt(b,y,d),pt(b,t,c),pt(b,t,d),color,finish);
            panel(pt(a,t,c),pt(b,t,c),pt(a,t,d),pt(b,t,d),color,finish);
            panel(pt(a,y,d),pt(b,y,d),pt(a,y,c),pt(b,y,c),color,finish);
        }
        // A box from low to high whose edges and corners are cut by r and shaded as if they were round.
        void rounded(P low,P high,float r,P color,Surface finish) const {
            const float at[3][2]={{low.x,high.x},{low.y,high.y},{low.z,high.z}};
            // The corner sx, sy, sz (0 or 1) on the face across axis k.
            auto corner=[&](int k,const int *s) {
                float q[3];
                for(int i=0;i<3;i++) q[i]=at[i][s[i]]+(i==k?0:s[i]?-r:r);
                return pt(q[0],q[1],q[2]);
            };
            auto outward=[&](int k,int s) {
                const float d=s?1.f:-1.f;
                return k==0?P{x*d,0,z*d}:k==1?P{0,d,0}:P{-z*d,0,x*d};
            };
            // Vertices that lie on a face take over its direction.
            auto bend=[&](std::initializer_list<std::pair<P,P>> known) {
                for(size_t i=m.vertex_positions.size()-4;i<m.vertex_positions.size();i++) for(auto &[p,n]:known) {
                    const P &q=m.vertex_positions[i];
                    if(fabsf(q.x-p.x)+fabsf(q.y-p.y)+fabsf(q.z-p.z)<1e-4f) {direct(m,i,n); break;}
                }
            };
            for(int k=0;k<3;k++) {
                const int i=(k+1)%3,j=(k+2)%3;
                for(int s=0;s<2;s++) {
                    int c[4][3];
                    for(int n=0;n<4;n++) {c[n][k]=s; c[n][i]=n&1; c[n][j]=n>>1;}
                    const bool turn=s==1;
                    // Walls keep their texture upright: the first two corners lie at the foot.
                    if(k==1) turn?panel(corner(k,c[0]),corner(k,c[2]),corner(k,c[1]),corner(k,c[3]),color,finish):panel(corner(k,c[2]),corner(k,c[0]),corner(k,c[3]),corner(k,c[1]),color,finish);
                    else if(k==0) turn?panel(corner(k,c[0]),corner(k,c[2]),corner(k,c[1]),corner(k,c[3]),color,finish):panel(corner(k,c[2]),corner(k,c[0]),corner(k,c[3]),corner(k,c[1]),color,finish);
                    else turn?panel(corner(k,c[1]),corner(k,c[0]),corner(k,c[3]),corner(k,c[2]),color,finish):panel(corner(k,c[0]),corner(k,c[1]),corner(k,c[2]),corner(k,c[3]),color,finish);
                }
                // The four edges along axis k lie between the faces across i and j.
                for(int n=0;n<4;n++) {
                    int c0[3],c1[3];
                    c0[k]=0; c1[k]=1; c0[i]=c1[i]=n&1; c0[j]=c1[j]=n>>1;
                    const P a=corner(i,c0),b=corner(i,c1),c=corner(j,c0),d=corner(j,c1),p=outward(i,n&1),q=outward(j,n>>1);
                    ((n&1)==(n>>1))?panel(a,b,c,d,color,finish):panel(c,d,a,b,color,finish);
                    bend({{a,p},{b,p},{c,q},{d,q}});
                }
            }
            for(int n=0;n<8;n++) {
                const int c[3]={n&1,(n>>1)&1,n>>2};
                const P a=corner(0,c),b=corner(1,c),d=corner(2,c);
                panel(a,b,d,d,color,finish);
                bend({{a,outward(0,c[0])},{b,outward(1,c[1])},{d,outward(2,c[2])}});
            }
        }
    };
    // The same place turned a quarter: +u of the result is +v of f.
    static Frame turned(const Frame &f,float u=0,float v=0) {return {f.m,f.pt(u,0,v),-f.z,f.x,f.parts};}
    // A bar between two points of the frame: sawn wood has four sides, everything else is round.
    static void rod(const Frame &f,P a,P b,float r,P color,Surface finish=Plain) {
        XMVECTOR from=XMLoadFloat3(&a),to=XMLoadFloat3(&b),d=XMVector3Normalize(to-from);
        XMVECTOR s=XMVector3Normalize(XMVector3Cross(d,fabsf(XMVectorGetY(d))>.9f?XMVectorSet(1,0,0,0):XMVectorSet(0,1,0,0)));
        XMVECTOR t=XMVector3Cross(d,s);
        if(finish!=Timber) {
            const int sides=r>.055f?12:r>.028f?9:r>.012f?6:4;
            auto rim=[&](int k,XMVECTOR end) {
                P p;
                const float q=6.2831853f*k/sides;
                XMStoreFloat3(&p,end+s*(r*cosf(q))+t*(r*sinf(q)));
                return f.pt(p.x,p.y,p.z);
            };
            for(int k=0;k<sides;k++) {
                f.panel(rim(k,from),rim(k,to),rim(k+1,from),rim(k+1,to),color,finish);
                for(size_t i=f.m.vertex_positions.size()-4;i<f.m.vertex_positions.size();i++) {
                    // Away from the axis, so the bar shades smoothly.
                    const P w=f.m.vertex_positions[i];
                    const float u=(w.x-f.base.x)*f.x+(w.z-f.base.z)*f.z,v=(w.z-f.base.z)*f.x-(w.x-f.base.x)*f.z;
                    const XMVECTOR q=XMVectorSet(u,w.y-f.base.y,v,0)-from,o=XMVector3Normalize(q-d*XMVector3Dot(q,d));
                    P n;
                    XMStoreFloat3(&n,o);
                    Frame::direct(f.m,i,{f.x*n.x-f.z*n.z,n.y,f.z*n.x+f.x*n.z});
                }
            }
            if(r>.03f) for(int e=0;e<2;e++) for(int k=0;k<sides;k+=2) {
                P c;
                XMStoreFloat3(&c,e?to:from);
                const XMVECTOR end=e?to:from;
                f.panel(f.pt(c.x,c.y,c.z),rim(e?k:k+2,end),rim(e?k+2:k,end),rim(k+1,end),color,finish);
            }
            return;
        }
        auto edge=[&](int k,XMVECTOR end) {
            P p;
            XMStoreFloat3(&p,end+s*(k%4<2?r:-r)+t*((k+1)%4<2?r:-r));
            return f.pt(p.x,p.y,p.z);
        };
        for(int k=0;k<4;k++) f.panel(edge(k,from),edge(k,to),edge(k+1,from),edge(k+1,to),color,finish);
    }
    // A turned body around the upright axis at u, v. Rows give radius and height. Edges sharper than about 50 degrees stay crisp.
    static void lathe(const Frame &f,float u,float v,std::initializer_list<XMFLOAT2> rows,P color,Surface finish=Plain,int sides=20) {
        const std::vector<XMFLOAT2> r(rows);
        auto slope=[&](size_t i) {const float a=r[i+1].y-r[i].y,b=r[i].x-r[i+1].x,l=std::max(hypotf(a,b),1e-6f); return XMFLOAT2{a/l,b/l};};
        for(size_t i=0;i+1<r.size();i++) {
            const auto own=slope(i);
            XMFLOAT2 n[2]={own,own};
            for(int e=0;e<2;e++) {
                if(e?i+2>=r.size():!i) continue;
                const auto next=slope(e?i+1:i-1);
                if(own.x*next.x+own.y*next.y<.64f) continue;
                const float x=own.x+next.x,y=own.y+next.y,l=hypotf(x,y);
                n[e]={x/l,y/l};
            }
            for(int k=0;k<sides;k++) {
                auto way=[&](int j) {const float a=6.2831853f*(j%sides)/sides; return XMFLOAT2{cosf(a),sinf(a)};};
                auto at=[&](int e,int j) {const auto w=way(j); return f.pt(u+r[i+e].x*w.x,r[i+e].y,v+r[i+e].x*w.y);};
                const bool tip=r[i+1].x<1e-4f;
                tip?f.panel(at(0,k+1),at(0,k),at(1,k),at(1,k),color,finish):f.panel(at(0,k+1),at(0,k),at(1,k+1),at(1,k),color,finish);
                for(size_t q=f.m.vertex_positions.size()-4;q<f.m.vertex_positions.size();q++) for(int e=0;e<2;e++) for(int j:{k,k+1}) {
                    const P p=at(e,j),&w=f.m.vertex_positions[q];
                    if(fabsf(p.x-w.x)+fabsf(p.y-w.y)+fabsf(p.z-w.z)>1e-4f) continue;
                    const auto d=way(j);
                    Frame::direct(f.m,q,{f.x*d.x*n[e].x-f.z*d.y*n[e].x,n[e].y,f.z*d.x*n[e].x+f.x*d.y*n[e].x});
                }
            }
        }
    }
    // A bar of constant section along u. The section runs around the outside and gives v and y. Both ends are closed as a fan.
    static void sweep(const Frame &f,float u0,float u1,std::initializer_list<XMFLOAT2> section,P color,Surface finish) {
        const std::vector<XMFLOAT2> q(section);
        XMFLOAT2 mid{};
        for(auto &p:q) {mid.x+=p.x/q.size(); mid.y+=p.y/q.size();}
        for(size_t i=0;i<q.size();i++) {
            const auto a=q[i],b=q[(i+1)%q.size()];
            f.panel(f.pt(u0,a.y,a.x),f.pt(u1,a.y,a.x),f.pt(u0,b.y,b.x),f.pt(u1,b.y,b.x),color,finish);
            for(float u:{u0,u1}) f.panel(f.pt(u,a.y,a.x),f.pt(u,b.y,b.x),f.pt(u,mid.y,mid.x),f.pt(u,mid.y,mid.x),color,finish);
        }
    }
    static constexpr P zinc{.21f,.225f,.23f}, sawn{.24f,.118f,.058f}, tarred{.07f,.04f,.03f};
    // Height of the ground, read from the grid that Tools/meadow.py bakes.
    static float land(float x,float z) {
        static std::ifstream in(Map::own("Meadow.bin"),std::ios::binary);
        static uint32_t cells=0;
        static float step=0,base=0;
        in.exceptions(std::ios::badbit|std::ios::failbit);
        if(!cells) {
            char magic[4];
            in.read(magic,4).read((char*)&cells,4).read((char*)&step,4).read((char*)&base,4);
            if(memcmp(magic,"MDW3",4) || !cells || cells>20000) throw std::runtime_error(Map::own("Meadow.bin")+" is invalid");
        }
        const float u=std::clamp(x/step+cells*.5f-.5f,0.f,cells-1.01f),v=std::clamp(z/step+cells*.5f-.5f,0.f,cells-1.01f);
        const size_t i=size_t(u),j=size_t(v);
        uint16_t row[2],next[2];
        in.seekg(16+std::streamoff(j*cells+i)*2).read((char*)row,4);
        in.seekg(16+std::streamoff((j+1)*cells+i)*2).read((char*)next,4);
        const float s=u-i,t=v-j;
        return base+((row[0]*(1-s)+row[1]*s)*(1-t)+(next[0]*(1-s)+next[1]*s)*t)/64;
    }
    // Places where no grass may grow because a builder has laid a floor: middle, direction of u, half length and half depth.
    struct Floor { P at,way; float half,deep; };
    static inline std::vector<Floor> floors;
    // Beams that lie on a slope, in groups that belong together. No tree may stand in one.
    struct Bars { P low{9e9f,0,9e9f},high{-9e9f,0,-9e9f}; std::vector<std::array<P,2>> list; };
    static inline std::vector<Bars> bars;
    static bool barred(float x,float z,float room) {
        for(auto &g:bars) if(x>g.low.x-room && x<g.high.x+room && z>g.low.z-room && z<g.high.z+room) for(auto &[a,b]:g.list) {
            const float dx=b.x-a.x,dz=b.z-a.z,t=std::clamp(((x-a.x)*dx+(z-a.z)*dz)/std::max(dx*dx+dz*dz,1e-6f),0.f,1.f);
            if(hypotf(x-a.x-dx*t,z-a.z-dz*t)<room) return true;
        }
        return false;
    }
    // A modelled thing on the ground beside a building. It is left out where the slope is too far off.
    static void setDown(const Frame &f,const char *model,float u,float v,float fu,float fv,float scale=1) {
        const P p=f.pt(u,0,v);
        const float y=land(p.x,p.z)-f.base.y;
        if(fabsf(y)<.75f) f.prop(model,{u,y+.01f,v},fu,fv,scale);
    }
    // Somebody who sits at u, v on a seat of height y, or stands there in the pose of the crew. The clothes follow from the place.
    static void guest(const Frame &f,float u,float y,float v,float fu,float fv,bool sits=true) {
        static constexpr const char *seated[]={"anna-rest","ben-rest","ruth-fold","urs-rest","mei-rest","otto-fold","lea-rest","raj-watch","zoe-rest","ken-rest","kofi-rest","tim-rest"};
        static constexpr const char *upright[]={"max-stand","max-hips"};
        static constexpr P shirts[]={{.85f,.83f,.78f},{.10f,.22f,.50f},{.55f,.08f,.06f},{.20f,.36f,.26f},{.70f,.50f,.20f},{.12f,.13f,.15f},{.42f,.56f,.68f},{.50f,.28f,.36f}};
        static int count=0;
        const int k=count++;
        f.prop(sits?seated[k*5%12]:upright[k%2],{u,y,v},fu,fv,1,shirts[k*3%8]);
    }
    // A bistro table with two chairs, sometimes with guests. The chairs stand along v.
    static void bistro(const Frame &f,float u,float y,float v,float turn,int guests) {
        const float s=sinf(turn),c=cosf(turn);
        f.prop("outdoor_table_chair_set_01",{u,y,v},s,c);
        for(int k=0;k<2;k++) if(guests>>k&1) {
            const float way=k?1.f:-1.f;
            guest(f,u+way*s*.50f,y+.385f,v+way*c*.50f,-way*s,-way*c);
        }
    }
    // A direction in the frame as a direction in the world.
    static P world(const Frame &f,P n) {return {f.x*n.x-f.z*n.z,n.y,f.z*n.x+f.x*n.z};}
    static P sum(P a,P b,float k=1) {return {a.x+b.x*k,a.y+b.y*k,a.z+b.z*k};}
    static float dot(P a,P b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
    static P cross(P a,P b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
    static P unit(P a) {const float l=std::max(sqrtf(dot(a,a)),1e-6f); return {a.x/l,a.y/l,a.z/l};}
    // One face in frame coordinates that looks along n0 at a and b and along n1 at c and d.
    static void face(const Frame &f,P a,P b,P c,P d,P n0,P n1,P color,Surface finish) {
        const P way=cross(sum(c,a,-1),sum(b,a,-1));
        if(dot(way,sum(n0,n1))<0) {std::swap(a,b); std::swap(c,d);}
        auto w=[&](P p) {return f.pt(p.x,p.y,p.z);};
        const P wa=w(a),wb=w(b);
        f.panel(wa,wb,w(c),w(d),color,finish);
        const P first=world(f,unit(n0)),second=world(f,unit(n1));
        for(size_t q=f.m.vertex_positions.size()-4;q<f.m.vertex_positions.size();q++) {
            const P &v=f.m.vertex_positions[q];
            auto near_=[&](P p) {return fabsf(p.x-v.x)+fabsf(p.y-v.y)+fabsf(p.z-v.z)<2e-4f;};
            Frame::direct(f.m,q,near_(wa) || near_(wb)?first:second);
        }
    }
    // A board or beam from a to b. side and up are half its width and height. The long edges are eased.
    static void beam(const Frame &f,P a,P b,P side,P up,P color,Surface finish,bool ends=true) {
        const float w=sqrtf(dot(side,side)),h=sqrtf(dot(up,up)),ease=std::min({.009f,.3f*w,.3f*h});
        const P s=unit(side),u=unit(up),n[4]={s,u,{-s.x,-s.y,-s.z},{-u.x,-u.y,-u.z}};
        const float size[4]={w,h,w,h};
        // Corner between face k and face k+1, on face k (e=0) or on face k+1 (e=1).
        auto rim=[&](P at,int k,int e) {
            const int q=(k+1)%4;
            return sum(sum(at,n[k],size[k]-(e?ease:0)),n[q],size[q]-(e?0:ease));
        };
        for(int k=0;k<4;k++) {
            const int before=(k+3)%4,after=(k+1)%4;
            face(f,rim(a,before,1),rim(b,before,1),rim(a,k,0),rim(b,k,0),n[k],n[k],color,finish);
            face(f,rim(a,k,0),rim(b,k,0),rim(a,k,1),rim(b,k,1),n[k],n[after],color,finish);
        }
        if(!ends) return;
        const P d=unit(sum(b,a,-1));
        for(int e=0;e<2;e++) {
            const P at=e?b:a,out=e?d:P{-d.x,-d.y,-d.z};
            face(f,rim(at,3,1),rim(at,0,0),rim(at,2,0),rim(at,1,1),out,out,color,finish);
            face(f,rim(at,0,0),rim(at,0,1),rim(at,1,1),rim(at,1,0),out,out,color,finish);
            face(f,rim(at,3,1),rim(at,3,0),rim(at,2,0),rim(at,2,1),out,out,color,finish);
        }
    }
    // An opening in a wall: middle, sill, width, height and the depth of its reveals.
    struct Hole { float u,y,w,h,depth=.15f; };
    // Splits u0 to u1 into the pieces that no hole touches between y0 and y1.
    static std::vector<std::pair<float,float>> solidParts(float u0,float u1,float y0,float y1,const std::vector<Hole> &holes,float margin=0) {
        std::vector<std::pair<float,float>> out{{u0,u1}};
        for(auto &h:holes) {
            if(h.y-margin>=y1-1e-4f || h.y+h.h+margin<=y0+1e-4f) continue;
            const float l=h.u-h.w/2-margin,r=h.u+h.w/2+margin;
            std::vector<std::pair<float,float>> next;
            for(auto [a,b]:out) {
                if(r<=a || l>=b) {next.push_back({a,b}); continue;}
                if(l>a+.004f) next.push_back({a,l});
                if(r<b-.004f) next.push_back({r,b});
            }
            out=std::move(next);
        }
        return out;
    }
    // A wall that looks along v (way 1 or -1) with real openings. Above y1 it runs up to a point at height peak.
    static void wall(const Frame &f,float u0,float u1,float y0,float y1,float v,float way,const std::vector<Hole> &holes,P color,Surface finish,float peak=0) {
        const bool boards=finish==Boards || finish==Cladding;
        const P tint=boards?P{1,.88f,.72f}:color;
        auto piece=[&](float a,float b,float c,float d,float low,float high) {
            if(way>0) {std::swap(a,b); std::swap(c,d);}
            const P p[4]={f.pt(a,low,v),f.pt(b,low,v),f.pt(c,high,v),f.pt(d,high,v)};
            if(finish==Masonry) {f.panel(p[0],p[1],p[2],p[3],color,finish); return;}
            lay(f.m,*f.parts,finish,p[0],p[1],p[2],p[3],a,b,c,d,-low,-low,-high,-high,tint);
        };
        std::vector<float> cuts{y0,y1};
        for(auto &h:holes) for(float y:{h.y,h.y+h.h}) if(y>y0 && y<y1) cuts.push_back(y);
        std::sort(cuts.begin(),cuts.end());
        for(size_t i=0;i+1<cuts.size();i++) if(cuts[i+1]-cuts[i]>.002f)
            for(auto [a,b]:solidParts(u0,u1,cuts[i],cuts[i+1],holes)) piece(a,b,a,b,cuts[i],cuts[i+1]);
        const float mid=(u0+u1)/2;
        if(peak>y1) {
            // The pointed part in level strips, so windows below the roof get their openings too.
            auto half=[&](float y) {return .01f+((u1-u0)/2-.01f)*(peak-y)/(peak-y1);};
            std::vector<float> levels{y1,peak};
            for(auto &h:holes) for(float y:{h.y,h.y+h.h}) if(y>y1 && y<peak) levels.push_back(y);
            std::sort(levels.begin(),levels.end());
            for(size_t i=0;i+1<levels.size();i++) {
                const float a=levels[i],b=levels[i+1],low=half(a),high=half(b);
                if(b-a<.002f) continue;
                const Hole *open=nullptr;
                for(auto &h:holes) if(h.y<b-.001f && h.y+h.h>a+.001f) open=&h;
                if(!open) {piece(mid-low,mid+low,mid-high,mid+high,a,b); continue;}
                const float l=open->u-open->w/2,r=open->u+open->w/2;
                piece(mid-low,l,std::min(mid-high,l),l,a,b);
                piece(r,mid+low,r,std::max(mid+high,r),a,b);
            }
        }
        for(auto &h:holes) {
            const float l=h.u-h.w/2,r=h.u+h.w/2,t=h.y+h.h,in=v-way*h.depth;
            const Surface lining=boards?Timber:finish;
            const P shade=boards?sawn:color;
            face(f,{l,h.y,v},{l,h.y,in},{l,t,v},{l,t,in},{1,0,0},{1,0,0},shade,lining);
            face(f,{r,h.y,v},{r,h.y,in},{r,t,v},{r,t,in},{-1,0,0},{-1,0,0},shade,lining);
            face(f,{l,t,v},{r,t,v},{l,t,in},{r,t,in},{0,-1,0},{0,-1,0},shade,lining);
            face(f,{l,h.y,v},{r,h.y,v},{l,h.y,in},{r,h.y,in},{0,1,0},{0,1,0},shade,lining);
        }
    }
    // Narrow strips over the joints of a boarded wall.
    static void battens(const Frame &f,float u0,float u1,float y0,float y1,float v,float way,const std::vector<Hole> &holes,Surface finish,float peak=0) {
        // The scan has nine boards. Its first joint lies at 0.0617 of its width.
        const float size=tile(finish),step=size/9,mid=(u0+u1)/2,half=(u1-u0)/2;
        for(int k=int(ceilf((u0-.0617f*size)/step));;k++) {
            const float u=.0617f*size+step*k;
            if(u>u1-.05f) break;
            if(u<u0+.05f) continue;
            const float top=peak>y1?y1+(peak-y1)*(1-fabsf(u-mid)/half):y1;
            std::vector<std::pair<float,float>> runs{{y0,top}};
            for(auto &h:holes) {
                if(fabsf(u-h.u)>h.w/2+.11f) continue;
                std::vector<std::pair<float,float>> next;
                for(auto [a,b]:runs) {
                    const float l=h.y-.10f,r=h.y+h.h+.10f;
                    if(r<=a || l>=b) {next.push_back({a,b}); continue;}
                    if(l>a+.05f) next.push_back({a,l});
                    if(r<b-.05f) next.push_back({r,b});
                }
                runs=std::move(next);
            }
            for(auto [a,b]:runs) {
                const float w=.024f,out=v+way*.022f;
                face(f,{u-w,a,out},{u+w,a,out},{u-w,b,out},{u+w,b,out},{0,0,way},{0,0,way},sawn,Timber);
                for(float s:{-w,w}) face(f,{u+s,a,v},{u+s,a,out},{u+s,b,v},{u+s,b,out},{s,0,0},{s,0,0},sawn,Timber);
            }
        }
    }
    // A wall of squared logs with eased edges. Every course is one piece between the openings.
    static void logs(const Frame &f,float u0,float u1,float y0,float y1,float v,float way,const std::vector<Hole> &holes,float peak=0) {
        const int rows=std::max(1,int(roundf((y1-y0)/.205f)));
        const float high=(y1-y0)/rows,mid=(u0+u1)/2,half=(u1-u0)/2;
        const int all=peak>y1?rows+int((peak-y1)/high):rows;
        for(int k=0;k<all;k++) {
            const float a=y0+high*k,b=a+high,cut=k<rows?half:half*(1-(b-y1)/(peak-y1));
            if(cut<.15f) break;
            for(auto [l,r]:solidParts(mid-cut,mid+cut,a,b,holes)) {
                const float in=v,out=v+way*.035f,e=.022f;
                face(f,{l,a,in},{r,a,in},{l,a+e,out},{r,a+e,out},{0,-1,way*.5f},{0,-.15f,way},sawn,Timber);
                face(f,{l,a+e,out},{r,a+e,out},{l,b-e,out},{r,b-e,out},{0,-.15f,way},{0,.15f,way},sawn,Timber);
                face(f,{l,b-e,out},{r,b-e,out},{l,b,in},{r,b,in},{0,.15f,way},{0,1,way*.5f},sawn,Timber);
                for(float q:{l,r}) face(f,{q,a,in},{q,a,out},{q,b,in},{q,b,out},{q>mid?1.f:-1.f,0,0},{q>mid?1.f:-1.f,0,0},sawn,Timber);
            }
        }
        if(!holes.empty()) for(auto &h:holes) {
            const float in=v-way*h.depth;
            for(float q:{h.u-h.w/2,h.u+h.w/2}) face(f,{q,h.y,v},{q,h.y,in},{q,h.y+h.h,v},{q,h.y+h.h,in},{h.u-q,0,0},{h.u-q,0,0},sawn,Timber);
            for(float q:{h.y,h.y+h.h}) face(f,{h.u-h.w/2,q,v},{h.u+h.w/2,q,v},{h.u-h.w/2,q,in},{h.u+h.w/2,q,in},{0,h.y+h.h/2-q,0},{0,h.y+h.h/2-q,0},sawn,Timber);
        }
    }
    // Glass of one window. The shader draws the room behind it and needs to know its size, a number of its own and
    // the panorama of Serein/Skyline.png that lies closest.
    static void pane(const Frame &f,float u,float y,float v,float way,float w,float h,int leaves=1) {
        const P here=f.pt(u,y,v);
        float seed=sinf(here.x*12.99f+here.y*78.23f+here.z*37.72f)*4375.85f;
        seed-=floorf(seed);
        // The shader takes a width of 15 for an office, see Raceway::glazing().
        const int wide=std::clamp(int(roundf(w/.2f)),1,14),high=std::clamp(int(roundf(h/.2f)),1,15);
        const P code{seed,(wide*16+high+.2f)/255.f,(station(here)+.2f)/255.f};
        for(int k=0;k<leaves;k++) {
            // Seen from outside, from left to right. No two leaves lie in exactly one plane.
            const float a=w*k/leaves,b=w*(k+1)/leaves,tilt=.0035f*sinf(seed*50+k*2.4f),lean=.003f*cosf(seed*70+k*1.7f);
            auto at=[&](float x,float up) {return f.pt(u-way*(x-w/2),y+up,v+way*((x-a<.001f?-tilt:tilt)*(b-a)+(up>0?lean:-lean)*h));};
            Circuit::quad(f.m,at(a,0),at(b,0),at(a,h),at(b,h),code);
            auto uv=f.m.vertex_uvset_0.end()-4;
            uv[0]={a,h}; uv[1]={b,h}; uv[2]={a,0}; uv[3]={b,0};
            auto &indices=f.parts->at(slot(Glass));
            indices.insert(indices.end(),f.m.indices.end()-6,f.m.indices.end());
            f.m.indices.resize(f.m.indices.size()-6);
        }
    }
    // Places of the panoramas in Serein/Skyline.png.
    static inline std::vector<P> views;
    static float station(P p) {
        float best=1e30f;
        int found=0;
        for(size_t k=0;k<views.size();k++) {
            const float d=(views[k].x-p.x)*(views[k].x-p.x)+(views[k].z-p.z)*(views[k].z-p.z);
            if(d<best) {best=d; found=int(k);}
        }
        return float(found*2);
    }
    // A half-round gutter on straps, from v0 to v1 along the eaves at u.
    static void gutter(const Frame &f,float u,float y,float v0,float v1,float side) {
        constexpr int n=6;
        constexpr float r=.066f;
        auto rim=[&](int k,float r) {const float a=3.14159265f*k/n; return XMFLOAT2{u-side*r*cosf(a),y-r*sinf(a)};};
        for(int k=0;k<n;k++) {
            const auto a=rim(k,r),b=rim(k+1,r);
            const P na{a.x-u,a.y-y,0},nb{b.x-u,b.y-y,0};
            face(f,{a.x,a.y,v0},{a.x,a.y,v1},{b.x,b.y,v0},{b.x,b.y,v1},na,nb,zinc,Plain);
            for(float v:{v0,v1}) f.panel(f.pt(a.x,a.y,v),f.pt(b.x,b.y,v),f.pt(u,y,v),f.pt(u,y,v),zinc);
        }
        rod(f,{u+side*r,y,v0},{u+side*r,y,v1},.009f,zinc);
        const int count=std::max(2,int(fabsf(v1-v0)/.9f));
        for(int k=0;k<count;k++) {
            const float v=v0+(v1-v0)*(k+.5f)/count;
            f.box(u-side*.01f,y+.004f,v,2*r+.05f,.007f,.028f,zinc);
        }
    }
    // A downpipe with two bends from the gutter to the wall and clips on the way down.
    static void downpipe(const Frame &f,float u,float v,float in,float top,float bottom) {
        const P a{u,top,v},b{u,top-.14f,v},c{u+in,top-.14f-fabsf(in)*.6f,v},d{u+in,bottom+.12f,v},e{u+in*.75f,bottom,v};
        rod(f,a,b,.042f,zinc); rod(f,b,c,.042f,zinc); rod(f,c,d,.042f,zinc); rod(f,d,e,.042f,zinc);
        for(float y=bottom+.5f;y<c.y-.2f;y+=1.7f) f.box(u+in,y,v,.10f,.035f,.10f,zinc);
    }
    // One plane of a roof, from its upper edge a, b down to c, d (frame coordinates), laid in overlapping courses.
    static void courses(const Frame &f,P a,P b,P c,P d,P color) {
        const bool clay=color.x>.16f;
        const P down=sum(c,a,-1),along=sum(b,a,-1);
        P n=unit(cross(down,along));
        if(n.y<0) n={-n.x,-n.y,-n.z};
        // Three rows of slate or two of clay tiles make one course. The scan has a strip of lead at its top.
        const float size=clay?4.5f:3.f,row=.0346f*(clay?2:3),length=sqrtf(dot(down,down)),wide=sqrtf(dot(along,along));
        const int count=std::max(2,int(roundf(length/(row*size))));
        const P tint=clay?P{1,.46f,.29f}:P{.72f,.78f,.89f};
        auto luck=[&](int k) {const float q=sinf(k*12.9898f+a.x*3.1f+a.z*7.7f+f.base.x)*4375.85f; return q-floorf(q);};
        for(int k=0;k<count;k++) {
            const float t0=float(k)/count,t1=float(k+1)/count,rise=.024f+.006f*luck(k),u0=luck(k+90),v0=.0675f+row*int(luck(k+40)*(clay?12.9f:8.9f));
            const P p[4]={sum(sum(a,down,t0),n,.003f),sum(sum(b,down,t0),n,.003f),sum(sum(a,down,t1),n,rise),sum(sum(b,down,t1),n,rise)};
            auto put=[&](P q0,P q1,P q2,P q3,float vt,float vb,P nn) {
                bool turn=dot(cross(sum(q2,q0,-1),sum(q1,q0,-1)),nn)<0;
                float ul=u0,ur=u0+wide/size;
                if(turn) {std::swap(q0,q1); std::swap(q2,q3); std::swap(ul,ur);}
                Circuit::quad(f.m,f.pt(q0.x,q0.y,q0.z),f.pt(q1.x,q1.y,q1.z),f.pt(q2.x,q2.y,q2.z),f.pt(q3.x,q3.y,q3.z),tint);
                auto uv=f.m.vertex_uvset_0.end()-4;
                uv[0]={ul,vt}; uv[1]={ur,vt}; uv[2]={ul,vb}; uv[3]={ur,vb};
                auto &indices=f.parts->at(slot(Slate));
                indices.insert(indices.end(),f.m.indices.end()-6,f.m.indices.end());
                f.m.indices.resize(f.m.indices.size()-6);
            };
            put(p[0],p[1],p[2],p[3],v0,v0+row,n);
            put(p[2],p[3],sum(p[2],n,-rise),sum(p[3],n,-rise),v0+row-.006f,v0+row,unit(down));
        }
    }
    // Two roof planes on rafters and purlins, with barge boards, ridge tiles, snow guards and gutters. The ridge follows v.
    static void gable(const Frame &f,float wide,float eave,float ridge,float deep,P color,Surface cover) {
        const float fall=ridge-eave,length=hypotf(wide,fall),c=wide/length,s=fall/length;
        for(float side:{-1.f,1.f}) {
            // Along the slope from the ridge (0) to the eaves (1), lifted off the plane.
            auto at=[&](float t,float lift,float v) {return P{side*(wide*t+lift*s),ridge-fall*t+lift*c,v};};
            const P n{side*s,c,0},slope{side*c,-s,0};
            auto w=[&](P p) {return f.pt(p.x,p.y,p.z);};
            const float edge=1+.045f/length,out=deep+.035f;
            if(cover==Slate) courses(f,at(0,0,-out),at(0,0,out),at(edge,0,-out),at(edge,0,out),color);
            else {
                f.panel(w(at(0,.012f,-out)),w(at(edge,.012f,-out)),w(at(0,.012f,out)),w(at(edge,.012f,out)),color,cover);
                face(f,at(edge,.012f,-out),at(edge,.012f,out),at(edge,-.012f,-out),at(edge,-.012f,out),slope,slope,color,Plain);
            }
            // Boarded underside, rafters below it and purlins that carry them through the end walls.
            face(f,at(0,-.05f,-deep),at(0,-.05f,deep),at(1,-.05f,-deep),at(1,-.05f,deep),{-n.x,-n.y,0},{-n.x,-n.y,0},sawn,Cladding);
            const int count=std::max(3,int(roundf(2*deep/.78f)));
            for(int k=0;k<=count;k++) {
                const float v=(-deep+.12f)+(2*deep-.24f)*k/count;
                beam(f,at(.52f,-.108f,v),at(.985f,-.108f,v),{0,0,.045f},{n.x*.064f,n.y*.064f,0},sawn,Timber);
            }
            for(float t:{.045f,.50f}) {
                const P p=at(t,-.26f,0);
                beam(f,{p.x,p.y,-deep+.07f},{p.x,p.y,deep-.07f},{.075f,0,0},{0,.095f,0},sawn,Timber);
            }
            // Fascia, then two barge boards on every end, the upper one farther out.
            beam(f,at(1,-.075f,-deep),at(1,-.075f,deep),{slope.x*.014f,slope.y*.014f,0},{n.x*.095f,n.y*.095f,0},sawn,Timber);
            for(float end:{-1.f,1.f}) {
                // The boards of both slopes cross at the ridge, one a little in front of the other.
                const float near_=.003f*side;
                beam(f,at(-.004f,-.125f,end*(deep-.012f+near_)),at(1.004f,-.125f,end*(deep-.012f+near_)),{0,0,.016f},{n.x*.125f,n.y*.125f,0},sawn,Timber);
                beam(f,at(-.004f,-.052f,end*(deep+.019f+near_)),at(1.006f,-.052f,end*(deep+.019f+near_)),{0,0,.013f},{n.x*.052f,n.y*.052f,0},tarred,Timber);
            }
            gutter(f,side*(wide+.095f),eave-.085f,-deep,deep,side);
            if(cover==Slate) {
                // Snow guard: two pipes on brackets above the eaves.
                const float t=1-.55f/length;
                for(float lift:{.075f,.145f}) rod(f,at(t,lift,-deep+.15f),at(t,lift,deep-.15f),.011f,zinc);
                const int brackets=std::max(2,int(2*deep/1.1f));
                for(int k=0;k<brackets;k++) {
                    const float v=-deep+.3f+(2*deep-.6f)*k/(brackets-1);
                    beam(f,at(t,0,v),at(t,.165f,v),{0,0,.010f},{slope.x*.016f,slope.y*.016f,0},zinc,Plain);
                }
            }
            if(cover!=Slate || color.x<=.16f) face(f,{0,ridge+.050f,-out},{0,ridge+.050f,out},at(.24f/length,.034f,-out),at(.24f/length,.034f,out),{side*.2f,1,0},n,cover==Metal?color:zinc,cover==Metal?Metal:Plain);
        }
        if(cover==Slate && color.x>.16f) {
            // Half-round ridge tiles, each a little over the next.
            const int count=std::max(2,int(roundf(2*deep/.36f)));
            for(int k=0;k<count;k++) {
                const float a=-deep-.05f+(2*deep+.1f)*k/count,b=-deep-.05f+(2*deep+.1f)*(k+1)/count+.025f;
                constexpr int n=6;
                auto rim=[&](int i,float r,float v) {const float q=-.25f+(3.6416f)*i/n; return P{r*cosf(q),ridge-.012f+r*sinf(q),v};};
                const float shade=.86f+.24f*fabsf(sinf(k*2.7f+f.base.x));
                const P clay{.30f*shade,.105f*shade,.060f*shade};
                for(int i=0;i<n;i++) {
                    auto turn=[&](int i) {const float q=-.25f+(3.6416f)*i/n; return P{cosf(q),sinf(q),0};};
                    face(f,rim(i,.112f,a),rim(i,.098f,b),rim(i+1,.112f,a),rim(i+1,.098f,b),turn(i),turn(i+1),clay,Plain);
                    face(f,rim(i,.112f,a),rim(i+1,.112f,a),rim(i,.094f,a),rim(i+1,.094f,a),{0,0,-1},{0,0,-1},clay,Plain);
                }
            }
        } else rod(f,{0,ridge+.052f,-deep-.03f},{0,ridge+.052f,deep+.03f},.024f,cover==Metal?color:zinc);
    }
    // One roof plane from its high edge at v0 down to v1, on rafters.
    static void lean(const Frame &f,float u0,float u1,float v0,float y0,float v1,float y1,P color,Surface cover) {
        const float way=v1>v0?1.f:-1.f,length=hypotf(v1-v0,y1-y0);
        const P n=unit({0,fabsf(v1-v0),way*(y0-y1)}),slope=unit({0,y1-y0,v1-v0});
        auto at=[&](float u,float t,float lift) {return P{u,y0+(y1-y0)*t+n.y*lift,v0+(v1-v0)*t+n.z*lift};};
        auto w=[&](P p) {return f.pt(p.x,p.y,p.z);};
        const float edge=1+.05f/length;
        if(cover==Slate) courses(f,at(u0-.03f,0,0),at(u1+.03f,0,0),at(u0-.03f,edge,0),at(u1+.03f,edge,0),color);
        else {
            f.panel(w(at(u0-.03f,0,.012f)),w(at(u0-.03f,edge,.012f)),w(at(u1+.03f,0,.012f)),w(at(u1+.03f,edge,.012f)),color,cover);
            face(f,at(u0-.03f,edge,.012f),at(u1+.03f,edge,.012f),at(u0-.03f,edge,-.012f),at(u1+.03f,edge,-.012f),slope,slope,color,Plain);
        }
        face(f,at(u0,0,-.045f),at(u1,0,-.045f),at(u0,1,-.045f),at(u1,1,-.045f),{0,-n.y,-n.z},{0,-n.y,-n.z},sawn,Cladding);
        for(float u:{u0,u1}) {
            const float o=u>(u0+u1)/2?1.f:-1.f;
            beam(f,at(u-o*.012f,-.004f,-.100f),at(u-o*.012f,1.004f,-.100f),{.015f,0,0},{0,n.y*.10f,n.z*.10f},sawn,Timber);
            beam(f,at(u+o*.015f,-.004f,-.042f),at(u+o*.015f,1.006f,-.042f),{.012f,0,0},{0,n.y*.045f,n.z*.045f},tarred,Timber);
        }
        for(float t:{0.f,1.f}) beam(f,at(u0,t,-.088f),at(u1,t,-.088f),{0,slope.y*.013f,slope.z*.013f},{0,n.y*.085f,n.z*.085f},sawn,Timber);
        const int count=std::max(2,int((u1-u0)/.72f)+1);
        for(int j=0;j<count;j++) {
            const float u=u0+.12f+(u1-u0-.24f)*j/(count-1);
            beam(f,at(u,.02f,-.107f),at(u,.98f,-.107f),{.042f,0,0},{0,n.y*.068f,n.z*.068f},sawn,Timber);
        }
        const Frame g=turned(f);
        // In the turned frame +u is +v of f and +v is -u of f.
        gutter(g,v1+way*.09f,y1-.075f,-u1,-u0,way);
    }
    // A framed window in a wall that faces out along v (way = 1 or -1), centred on u with its sill at y.
    // inset sets glass and sashes back into a real opening of the wall.
    static void window(const Frame &f,float u,float y,float v,float way,float w,float h,int panes=2,P frame={.80f,.77f,.68f},bool wood=false,float inset=0) {
        const Surface trim=wood?Timber:Paint;
        const float glass=v+way*(.018f-inset),sash=v+way*(.030f-inset);
        pane(f,u,y,glass,way,w,h,panes);
        for(int j=0;j<panes;j++) {
            const float l=u-w/2+w*j/panes,r=l+w/panes;
            for(float x:{l+.030f,r-.030f}) f.box(x,y,sash,.056f,h,.050f,frame,trim);
            for(float q:{y,y+h-.056f}) f.box((l+r)/2,q,sash,w/panes-.10f,.056f,.048f,frame,trim);
            // A thin bar across the upper third of tall leaves.
            if(h>1.1f && w/panes<.95f) f.box((l+r)/2,y+h*.68f,sash,w/panes-.10f,.026f,.034f,frame,trim);
        }
        // Casing around the opening, a sill of folded sheet with a drip edge.
        for(float side:{-1.f,1.f}) f.box(u+side*(w/2+.045f),y-.05f,v+way*.030f,.10f,h+.10f,.085f,frame,trim);
        f.box(u,y+h-.004f,v+way*.034f,w+.24f,.105f,.10f,frame,trim);
        const float from=glass-way*.01f,to=v+way*.17f;
        beam(f,{u-w/2-.09f,y-.022f,(from+to)/2},{u+w/2+.09f,y-.022f,(from+to)/2},{0,-.012f,way*fabsf(to-from)/2},{0,.010f,0},zinc,Plain);
        f.box(u,y-.062f,to-way*.006f,w+.18f,.034f,.008f,zinc);
    }
    // A boarded door with frame, cross bracing and iron straps.
    // leaf marks one half of a double door: -1 the left one, 1 the right one. gap is the distance from its edge to the middle.
    static void door(const Frame &f,float u,float y,float v,float way,float w,float h,bool braced=true,int leaf=0,float gap=0) {
        const int planks=std::max(3,int(roundf(w/.17f)));
        for(int j=0;j<planks;j++) f.box(u-w/2+w*(j+.5f)/planks,y,v+way*(.044f+.003f*(j*5%3)),w/planks-.009f,h,.06f,tarred,Timber);
        for(float side:{-1.f,1.f}) if(!leaf || side==leaf) f.box(u+side*(w/2+.06f),y,v+way*.05f,.14f,h+.12f,.17f,sawn,Timber);
        if(!leaf) f.box(u,y+h,v+way*.05f,w+.26f,.15f,.19f,sawn,Timber);
        if(leaf>0) {
            // Both halves share the lintel and the post between them.
            const float mid=u-w/2-gap;
            f.box(mid,y,v+way*.05f,std::max(2*gap,.06f),h,.15f,sawn,Timber);
            f.box(mid,y+h,v+way*.05f,2*(w+gap)+.26f,.15f,.19f,sawn,Timber);
        }
        constexpr P iron{.05f,.052f,.055f};
        if(braced) {
            for(float t:{.12f,.82f}) f.box(u,y+h*t,v+way*.095f,w*.96f,.13f,.05f,sawn,Timber);
            rod(f,{u-w*.44f,y+h*.17f,v+way*.085f},{u+w*.44f,y+h*.84f,v+way*.085f},.045f,sawn,Timber);
        }
        for(float t:{.2f,.78f}) {
            f.box(u-w*.25f,y+h*t,v+way*(braced?.125f:.082f),w*.46f,.040f,.010f,iron);
            for(int k=0;k<4;k++) rod(f,{u-w*.44f+w*.125f*k,y+h*t+.02f,v+way*(braced?.12f:.08f)},{u-w*.44f+w*.125f*k,y+h*t+.02f,v+way*(braced?.137f:.095f)},.010f,iron);
            rod(f,{u-w*.49f,y+h*t-.05f,v+way*.10f},{u-w*.49f,y+h*t+.09f,v+way*.10f},.014f,iron);
        }
        // Handle on its plate.
        const float x=u+w*.40f,q=y+std::min(1.02f,h*.47f);
        f.box(x,q-.10f,v+way*.080f,.042f,.23f,.008f,iron);
        rod(f,{x,q+.03f,v+way*.08f},{x,q+.03f,v+way*.135f},.010f,iron);
        rod(f,{x+.01f,q+.03f,v+way*.135f},{x-.11f,q+.025f,v+way*.135f},.010f,iron);
    }
};
}
