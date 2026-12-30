#pragma once
#include "Circuit.h"
#include "Crags.h"

namespace alpine {
struct Scenery {
    using P=Circuit::P;
    using Mesh=Circuit::Mesh;
    enum Surface { Plain, Boards, Render, Slate, Glass, Cladding, Timber, Concrete, Masonry, Metal, Gravel, Asphalt, Glow, Paving, Path, Paint, Canvas, Leaf };
    // Width of the scanned wall in metres.
    static constexpr float formwork=2.71f;
    // Lamps stay dark by day. Mood.h raises their intensity at night.
    static inline std::vector<Entity> lamps;
    static inline std::vector<Entity> shaded;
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
            panel(pt(a,y,c),pt(b,y,c),pt(a,t,c),pt(b,t,c),color,finish);
            panel(pt(b,y,d),pt(a,y,d),pt(b,t,d),pt(a,t,d),color,finish);
            panel(pt(a,y,d),pt(a,y,c),pt(a,t,d),pt(a,t,c),color,finish);
            panel(pt(b,y,c),pt(b,y,d),pt(b,t,c),pt(b,t,d),color,finish);
            panel(pt(a,t,c),pt(b,t,c),pt(a,t,d),pt(b,t,d),color,finish);
            panel(pt(a,y,d),pt(b,y,d),pt(a,y,c),pt(b,y,c),color,finish);
        }
    };
    // The same place turned a quarter: +u of the result is +v of f.
    static Frame turned(const Frame &f,float u=0,float v=0) {return {f.m,f.pt(u,0,v),-f.z,f.x,f.parts};}
    // A square bar between two points of the frame.
    static void rod(const Frame &f,P a,P b,float r,P color,Surface finish=Plain) {
        XMVECTOR from=XMLoadFloat3(&a),to=XMLoadFloat3(&b),d=XMVector3Normalize(to-from);
        XMVECTOR s=XMVector3Normalize(XMVector3Cross(d,fabsf(XMVectorGetY(d))>.9f?XMVectorSet(1,0,0,0):XMVectorSet(0,1,0,0)));
        XMVECTOR t=XMVector3Cross(d,s);
        auto edge=[&](int k,XMVECTOR end) {
            P p;
            XMStoreFloat3(&p,end+s*(k%4<2?r:-r)+t*((k+1)%4<2?r:-r));
            return f.pt(p.x,p.y,p.z);
        };
        for(int k=0;k<4;k++) f.panel(edge(k,from),edge(k,to),edge(k+1,from),edge(k+1,to),color,finish);
    }
    static constexpr P zinc{.21f,.225f,.23f}, sawn{.24f,.118f,.058f}, tarred{.07f,.04f,.03f};
    // Two roof planes with a boarded underside, barge boards, ridge cap and gutters. The ridge follows v.
    static void gable(const Frame &f,float wide,float eave,float ridge,float deep,P color,Surface cover) {
        for(float side:{-1.f,1.f}) {
            auto at=[&](float u,float y,float v) {return f.pt(side*u,y,v);};
            f.panel(at(0,ridge,-deep),at(wide,eave,-deep),at(0,ridge,deep),at(wide,eave,deep),color,cover);
            f.panel(at(0,ridge-.17f,-deep),at(0,ridge-.17f,deep),at(wide,eave-.17f,-deep),at(wide,eave-.17f,deep),sawn,Cladding);
            f.box(side*wide,eave-.24f,0,.05f,.25f,2*deep,sawn,Timber);
            for(float end:{-deep,deep}) {
                f.panel(at(0,ridge+.03f,end*1.004f),at(wide+.02f,eave+.03f,end*1.004f),at(0,ridge-.25f,end*1.004f),at(wide+.02f,eave-.25f,end*1.004f),sawn,Timber);
                f.panel(at(0,ridge-.25f,end*1.004f),at(wide,eave-.25f,end*1.004f),at(0,ridge-.25f,end*.985f),at(wide,eave-.25f,end*.985f),sawn,Timber);
            }
            // Half-round gutter as two folded faces, and a bent ridge sheet.
            f.panel(at(wide+.03f,eave-.06f,-deep),at(wide+.03f,eave-.06f,deep),at(wide+.09f,eave-.17f,-deep),at(wide+.09f,eave-.17f,deep),zinc);
            f.panel(at(wide+.09f,eave-.17f,-deep),at(wide+.09f,eave-.17f,deep),at(wide+.17f,eave-.05f,-deep),at(wide+.17f,eave-.05f,deep),zinc);
            float fall=(ridge-eave)/wide;
            f.panel(at(0,ridge+.05f,-deep-.02f),at(0,ridge+.05f,deep+.02f),at(.2f,ridge+.05f-.2f*fall,-deep-.02f),at(.2f,ridge+.05f-.2f*fall,deep+.02f),cover==Metal?color:zinc,cover==Metal?Metal:Plain);
        }
    }
    // One roof plane from its high edge at v0 down to v1, on rafters.
    static void lean(const Frame &f,float u0,float u1,float v0,float y0,float v1,float y1,P color,Surface cover) {
        auto plane=[&](float drop,P tint,Surface finish,bool across) {
            P a=f.pt(u0,y0-drop,v0),b=f.pt(u0,y1-drop,v1),c=f.pt(u1,y0-drop,v0),d=f.pt(u1,y1-drop,v1);
            across?f.panel(a,c,b,d,tint,finish):f.panel(a,b,c,d,tint,finish);
        };
        plane(0,color,cover,false);
        plane(.12f,sawn,Cladding,true);
        for(float u:{u0,u1}) f.panel(f.pt(u,y0+.03f,v0),f.pt(u,y1+.03f,v1),f.pt(u,y0-.2f,v0),f.pt(u,y1-.2f,v1),sawn,Timber);
        f.panel(f.pt(u0,y0+.03f,v0),f.pt(u1,y0+.03f,v0),f.pt(u0,y0-.2f,v0),f.pt(u1,y0-.2f,v0),sawn,Timber);
        f.panel(f.pt(u0,y1+.0f,v1),f.pt(u1,y1+.0f,v1),f.pt(u0,y1-.2f,v1),f.pt(u1,y1-.2f,v1),sawn,Timber);
        const int count=std::max(2,int((u1-u0)/.85f)+1);
        for(int j=0;j<count;j++) {
            float u=u0+.12f+(u1-u0-.24f)*j/(count-1);
            float in=v0+(v1-v0)*.03f,out=v0+(v1-v0)*.97f,ya=y0+(y1-y0)*.03f-.2f,yb=y0+(y1-y0)*.97f-.2f;
            rod(f,{u,ya,in},{u,yb,out},.055f,sawn,Timber);
        }
        float way=v1>v0?1.f:-1.f;
        f.panel(f.pt(u0,y1-.05f,v1+.02f*way),f.pt(u1,y1-.05f,v1+.02f*way),f.pt(u0,y1-.16f,v1+.08f*way),f.pt(u1,y1-.16f,v1+.08f*way),zinc);
        f.panel(f.pt(u0,y1-.16f,v1+.08f*way),f.pt(u1,y1-.16f,v1+.08f*way),f.pt(u0,y1-.04f,v1+.16f*way),f.pt(u1,y1-.04f,v1+.16f*way),zinc);
    }
    // A framed window in a wall that faces out along v (way = 1 or -1), centred on u with its sill at y.
    static void window(const Frame &f,float u,float y,float v,float way,float w,float h,int panes=2,P frame={.80f,.77f,.68f},bool wood=false) {
        const Surface trim=wood?Timber:Paint;
        f.box(u,y,v+way*.02f,w,h,.05f,{.06f,.1f,.12f},Glass);
        for(float side:{-1.f,1.f}) f.box(u+side*w/2,y-.05f,v+way*.05f,.09f,h+.1f,.13f,frame,trim);
        for(float t:{0.f,1.f}) f.box(u,y-.045f+t*h,v+way*.05f,w+.09f,.09f,.13f,frame,trim);
        for(int j=1;j<panes;j++) f.box(u-w/2+w*j/panes,y,v+way*.05f,.05f,h,.07f,frame,trim);
        f.box(u,y-.1f,v+way*.12f,w+.26f,.05f,.24f,zinc);
    }
    // A boarded door with frame, cross bracing and iron straps.
    static void door(const Frame &f,float u,float y,float v,float way,float w,float h,bool braced=true) {
        const int planks=std::max(3,int(roundf(w/.17f)));
        for(int j=0;j<planks;j++) f.box(u-w/2+w*(j+.5f)/planks,y,v+way*.046f,w/planks-.008f,h,.07f,tarred,Timber);
        for(float side:{-1.f,1.f}) f.box(u+side*(w/2+.06f),y,v+way*.05f,.14f,h+.12f,.17f,sawn,Timber);
        f.box(u,y+h,v+way*.05f,w+.26f,.15f,.19f,sawn,Timber);
        if(braced) {
            for(float t:{.12f,.82f}) f.box(u,y+h*t,v+way*.10f,w*.96f,.13f,.05f,sawn,Timber);
            rod(f,{u-w*.44f,y+h*.17f,v+way*.09f},{u+w*.44f,y+h*.84f,v+way*.09f},.045f,sawn,Timber);
        }
        for(float t:{.2f,.78f}) f.box(u-w*.3f,y+h*t,v+way*.12f,w*.36f,.045f,.03f,{.05f,.052f,.055f});
        f.box(u+w*.4f,y+h*.47f,v+way*.12f,.035f,.16f,.06f,{.05f,.052f,.055f});
    }
    // Raised capitals made of strokes on a grid four wide and six high.
    static void letters(const Frame &f,const char *text,float u,float y,float v,float high,P color,float way=1) {
        static const std::map<char,std::vector<std::array<int,4>>> strokes={
            {'A',{{0,0,2,6},{2,6,4,0},{1,2,3,2}}},{'B',{{0,0,0,6},{0,6,3,6},{3,6,4,5},{4,5,3,3},{0,3,3,3},{3,3,4,1},{4,1,3,0},{3,0,0,0}}},
            {'C',{{4,5,3,6},{3,6,1,6},{1,6,0,4},{0,4,0,2},{0,2,1,0},{1,0,3,0},{3,0,4,1}}},{'E',{{4,6,0,6},{0,6,0,0},{0,0,4,0},{0,3,3,3}}},
            {'F',{{4,6,0,6},{0,6,0,0},{0,3,3,3}}},{'H',{{0,0,0,6},{4,0,4,6},{0,3,4,3}}},{'I',{{2,0,2,6}}},{'L',{{0,6,0,0},{0,0,4,0}}},
            {'N',{{0,0,0,6},{0,6,4,0},{4,0,4,6}}},{'O',{{1,0,3,0},{3,0,4,2},{4,2,4,4},{4,4,3,6},{3,6,1,6},{1,6,0,4},{0,4,0,2},{0,2,1,0}}},
            {'P',{{0,0,0,6},{0,6,3,6},{3,6,4,5},{4,5,4,4},{4,4,3,3},{3,3,0,3}}},{'R',{{0,0,0,6},{0,6,3,6},{3,6,4,5},{4,5,3,3},{3,3,0,3},{2,3,4,0}}},
            {'S',{{4,5,3,6},{3,6,1,6},{1,6,0,5},{0,5,1,3},{1,3,3,3},{3,3,4,1},{4,1,3,0},{3,0,1,0},{1,0,0,1}}}};
        // Readers of a face that looks out along +v see +u on their left.
        const float cell=high/6,pitch=5.7f*cell,width=pitch*strlen(text)-1.7f*cell;
        for(size_t i=0;text[i];i++) {
            auto glyph=strokes.find(text[i]);
            if(glyph==strokes.end()) continue;
            for(auto &s:glyph->second) {
                auto at=[&](int x,int row) {return P{u-way*(-width/2+pitch*i+x*cell),y+row*cell,v};};
                rod(f,at(s[0],s[1]),at(s[2],s[3]),cell*.36f,color);
            }
        }
    }
    // A dome of leafy sprays from the shrub atlas, rooted at the given point. The last kind is a flowering geranium.
    static void bush(const Frame &f,float u,float y,float v,float wide,float tall,int kind,int sprays,float low=.12f) {
        const float base=fabsf(sinf((f.base.x+u)*12.99f+(f.base.z+v)*37.72f)*4375.85f);
        auto random=[&,k=base-floorf(base)]() mutable {k=k*97.13f+.317f; k-=floorf(k); return k;};
        for(int i=0;i<sprays;i++) {
            const float t=(i+.5f)/sprays,a=2.39996f*i+6.28f*base+.5f*random(),e=low+(1.45f-low)*powf(t,.82f);
            const float ce=cosf(e),se=sinf(e),ca=cosf(a),sa=sinf(a);
            const float length=(.82f+.34f*random())/sqrtf(ce*ce/(wide*wide)+se*se/(tall*tall)),half=length*(.44f+.14f*random()),roll=1.5f*(random()-.5f);
            const P out{ce*ca,se,ce*sa},flat{-sa,0,ca},up{-se*ca,ce,-se*sa};
            const P side{flat.x*cosf(roll)+up.x*sinf(roll),up.y*sinf(roll),flat.z*cosf(roll)+up.z*sinf(roll)};
            const float shade=.80f+.20f*random();
            auto at=[&](float t,float edge) {
                const float reach=length*(t-.04f);
                return f.pt(u+out.x*reach+side.x*half*edge,y+out.y*reach+side.y*half*edge-.10f*length*t*t,v+out.z*reach+side.z*half*edge);
            };
            for(int s=0;s<2;s++) {
                const float a0=s*.5f,a1=a0+.5f;
                Circuit::quad(f.m,at(a0,-1),at(a0,1),at(a1,-1),at(a1,1),{1,1,1});
                const size_t from=f.m.vertex_positions.size()-4;
                for(int k=0;k<4;k++) {
                    const float t=k<2?a0:a1,edge=k%2?1.f:-1.f;
                    // Outward normals light the dome as one body.
                    const P n{out.x*.75f+side.x*edge*.35f,.55f+.5f*se,out.z*.75f+side.z*edge*.35f};
                    const float l=sqrtf(n.x*n.x+n.y*n.y+n.z*n.z);
                    f.m.vertex_normals[from+k]={(f.x*n.x-f.z*n.z)/l,n.y/l,(f.z*n.x+f.x*n.z)/l};
                    f.m.vertex_uvset_0[from+k]={(kind+.5f+edge*.486f)/6,.985f-.97f*t};
                    const float tone=shade*(.45f+.55f*t)*(.68f+.32f*std::clamp((f.m.vertex_positions[from+k].y-f.base.y-y)/tall,0.f,1.f));
                    f.m.vertex_colors[from+k]=wi::Color::fromFloat3({tone,tone,tone}).rgba;
                }
                auto &indices=f.parts->at(slot(Leaf));
                indices.insert(indices.end(),f.m.indices.end()-6,f.m.indices.end());
                f.m.indices.resize(f.m.indices.size()-6);
            }
        }
    }
    // A planted window box with its long side along u.
    static void flowers(const Frame &f,float u,float y,float v,float wide,float way) {
        f.box(u,y,v,wide,.2f,.24f,sawn,Timber);
        f.box(u,y+.17f,v,wide-.05f,.012f,.2f,{.045f,.032f,.022f});
        const int n=std::max(2,int(roundf(wide/.27f)));
        for(int k=0;k<n;k++) bush(f,u-wide/2+wide*(k+.5f)/n,y+.17f,v+way*.03f,.25f,.30f,5,6,-.25f);
    }
    // A single object that keeps one material per finish.
    static Entity solid(wi::scene::Scene &s,Mesh &m,Entity mat,Batches &parts,const char *name) {
        furnish(s,m,mat,parts);
        m.CreateRenderData();
        auto mesh=s.Entity_CreateMesh(name);
        *s.meshes.GetComponent(mesh)=std::move(m);
        auto obj=s.Entity_CreateObject(name);
        s.objects.GetComponent(obj)->meshID=mesh;
        return obj;
    }
    static void chimney(const Frame &f,float u,float v,float y,float h) {
        f.box(u,y,v,.69f,h,.7f,{.86f,.80f,.68f},Render);
        f.box(u,y+h,v,.84f,.1f,.85f,{1,1,1},Concrete);
        for(float side:{-.3f,.3f}) f.box(u+side,y+h+.1f,v,.1f,.24f,.7f,{.86f,.80f,.68f},Render);
        f.box(u,y+h+.34f,v,.9f,.06f,.92f,{.6f,.65f,.7f},Metal);
    }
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
            for(int j=-1;j<=1;j++) for(int floor=0;floor<2;floor++) {
                float u=j*w*.61f,y=.84f+floor*2.75f;
                if(!j && !floor) {door(f,0,0,v,side,1.21f,2.15f);continue;}
                f.box(u,y,v,1.35f,1.48f,.15f,plaster,Paint);
                f.box(u,y+.1f,v+side*.09f,1.16f,1.25f,.06f,{.05f,.105f,.13f},Glass);
                f.box(u,y+.1f,v+side*.13f,.06f,1.25f,.04f,plaster,Paint);
                f.box(u,y+.91f,v+side*.13f,1.17f,.052f,.04f,plaster,Paint);
                f.box(u,y-.08f,v+side*.14f,1.5f,.095f,.36f,trim,Timber);
                for(int k:{-1,1}) {
                    f.box(u+.91f*k,y,v+side*.02f,.42f,1.46f,.1f,shutter,Paint);
                    for(int slat=0;slat<9;slat++) f.box(u+.91f*k,y+.13f+slat*.142f,v+side*.08f,.32f,.052f,.045f,shutter,Paint);
                }
            }
            // Recessed side lights, projecting sills and timber framing.
            for(float z:{-2.15f,0.f,2.15f}) for(float y:{.93f,3.64f}) {
                f.box(side*w,y,z,.17f,1.42f,1.23f,trim,Timber);
                f.box(side*(w+.1f),y+.09f,z,.06f,1.22f,1.04f,{.075f,.15f,.18f},Glass);
                f.box(side*(w+.15f),y+.09f,z,.06f,1.22f,.055f,plaster,Paint);
                f.box(side*(w+.09f),y-.06f,z,.36f,.12f,1.42f,wood,Timber);
            }
            for(float z:{-3.72f,3.72f}) f.box(side*w,0,z,.24f,eaves,.24f,trim,Timber);
            f.box(0,eaves+.27f,v,1.04f,.92f,.14f,trim,Timber);
            f.box(0,eaves+.36f,v+side*.08f,.86f,.75f,.06f,{.08f,.16f,.2f},Glass);
            for(int j=-1;j<=1;j++) {
                float u=j*w*.59f;
                flowers(f,u,3.62f,side*5.11f,1.56f,side);
            }
            f.box(0,2.78f,side*4.37f,w*1.86f,.18f,1.25f,trim,Timber);
            f.box(0,3.8f,side*4.94f,w*1.86f,.1f,.13f,wood,Timber);
            for(int i=-13;i<=13;i++) f.box(w*i*.07f,2.95f,side*4.94f,.14f,.86f,.085f,wood,Timber);
            for(int i=-1;i<=1;i++) rod(f,{w*i*.88f,2.2f,side*3.85f},{w*i*.88f,2.8f,side*4.85f},.07f,wood,Timber);
        }
        for(float side:{-1.f,1.f}) {
            f.box(side*(w+.13f),-.2f,3.41f,.105f,eaves-.15f,.105f,{.15f,.17f,.16f});
            f.box(side*(w+.53f),eaves-.46f,3.41f,.9f,.12f,.105f,zinc);
            f.box(0,-.68f,side*4.2f,1.95f,.81f,.85f,{1,1,1},Concrete);
            f.box(0,-.68f,side*4.95f,2.08f,.62f,.66f,{1,1,1},Concrete);
        }
        gable(f,w+.94f,eaves-.28f,eaves+2.45f,4.82f,roof,Slate);
        f.box(0,-1.3f,0,w*2+.12f,1.72f,7.72f,{1,1,1},Masonry);
        chimney(f,-2.4f,1.3f,eaves,2.64f);
    }
    // Three-storey lakeside inn with a continuous balcony and striped awning.
    static void inn(const Frame &f,int id) {
        P cream{.87f,.76f,.57f}, beam{.13f,.061f,.023f}, glass{.075f,.143f,.18f};
        P fabric=id%2?P{.42f,.041f,.021f}:P{.03f,.22f,.15f};
        f.box(0,-1.3f,0,11,10.2f,7.8f,cream,Render);
        for(float side:{-1.f,1.f}) {
            float z=3.9f*side;
            f.panel(f.pt(-5.5f,8.9f,z),f.pt(5.5f,8.9f,z),f.pt(-.01f,11.3f,z),f.pt(.01f,11.3f,z),beam,Boards);
            for(int floor=0;floor<3;floor++) {
                float y=3.f*floor;
                for(int i=-2;i<=2;i++) {
                    float x=i*2.14f;
                    f.box(x,y+.15f,z,1.62f,2.24f,.19f,beam,Timber);
                    f.box(x,y+.26f,z+.11f*side,1.43f,2,.06f,glass,Glass);
                    f.box(x,y+.26f,z+.16f*side,.07f,2,.045f,cream,Paint);
                    if(floor && i%2==0) flowers(f,x,y+.98f,5.2f*side,1.5f,side);
                }
                for(float v:{-2.5f,0.f,2.5f}) {
                    f.box(5.5f*side,y+.65f,v,.17f,1.7f,1.54f,beam,Timber);
                    f.box(5.59f*side,y+.76f,v,.08f,1.48f,1.32f,glass,Glass);
                }
                if(!floor) continue;
                f.box(0,y-.16f,side*4.48f,11,.18f,1.29f,beam,Timber);
                f.box(0,y+.96f,side*5.08f,11,.1f,.12f,beam,Timber);
                for(int i=-18;i<=18;i++) f.box(.30f*i,y,side*5.08f,.11f,1,.088f,beam,Timber);
                for(int i=-2;i<=2;i++) rod(f,{i*2.6f,y-.85f,side*3.9f},{i*2.6f,y-.12f,side*5},.075f,beam,Timber);
            }
            for(int i=0;i<22;i++) {
                float x=-5.5f+.5f*i;
                f.panel(f.pt(x,2.82f,z),f.pt(x+.5f,2.82f,z),f.pt(x,2.25f,6*side),
                        f.pt(x+.5f,2.25f,6*side),i%2?cream:fabric,Canvas);
            }
        }
        gable(f,6.3f,8.64f,11.4f,4.95f,{.25f,.1f,.05f},Slate);
        f.box(0,-1.8f,0,11.14f,2.02f,7.94f,{1,1,1},Masonry);
        chimney(f,2.6f,1.85f,9,2.6f);
    }
    static void create(wi::scene::Scene &scene,const Circuit &route) {
        auto mat=scene.Entity_CreateMaterial("Lakeside");
        Circuit::finish(*scene.materials.GetComponent(mat),.82f);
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
                f.box(-6.3f+j*1.47f,-.63f,-7.32f,.108f,1.59f,.11f,sawn,Timber);
                bush(f,-5.5f+j*.69f,-.45f,6.1f,.62f+.1f*sinf(j*2.1f),1.12f+.26f*sinf(j*1.28f),j%3==1?1:3,13);
            }
            for(float y:{.35f,.73f}) f.box(-2.6f,y,-7.32f,7.55f,.11f,.081f,sawn,Timber);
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
                    if(chapel) {
                        door(f,0,0,v,side,1.7f,2.62f,false);
                        for(float u:{-3.f,3.f}) window(f,u,1.35f,v,side,.82f,1.9f,2);
                        continue;
                    }
                    // Two leaves with a hayloft hatch above, and corner posts.
                    for(float leaf:{-.735f,.735f}) door(f,leaf,0,v,side,1.18f,2.62f);
                    door(f,0,e+.22f,v,side,.95f,1.02f);
                    for(float u:{-3.f,3.f}) window(f,u,1.24f,v,side,.86f,1.05f,2,sawn,true);
                    f.box(0,e-.07f,v+side*.04f,9.1f,.2f,.13f,timber,Timber);
                    for(float u:{-4.46f,4.46f}) f.box(u,.3f,v,.2f,e-.3f,.2f,timber,Timber);
                    for(int j=-3;j<=3;++j) f.box(4.5f*side,.3f,float(j),.12f,e-.3f,.1f,timber,Timber);
                }
                gable(f,5.2f,e-.29f,e+2.13f,4.15f,roof,Slate);
                f.box(0,-1.75f,0,9.14f,2.1f,6.94f,{1,1,1},Masonry);
                if(!chapel && id%2) chimney(f,2.1f,1,e+.4f,2.1f);
                if(chapel) {
                    f.box(3.9f,-1,0,3.45f,13,3.45f,cream,Render);
                    f.box(3.9f,-1.6f,0,3.6f,2.3f,3.6f,{1,1,1},Masonry);
                    f.box(3.9f,11.8f,0,3.8f,.32f,3.8f,sawn,Timber);
                    for(float y:{4.4f,8.4f}) f.box(3.9f,y,0,3.6f,.16f,3.6f,{1,1,1},Concrete);
                    for(int j=0;j<4;++j) {
                        auto tip=[&](int k,float r,float y) {
                            float a=.785398f+1.570796f*k;
                            return f.pt(3.9f+cosf(a)*r,y,sinf(a)*r);
                        };
                        // Rows of slate that narrow towards the tip, with a flared foot.
                        constexpr float reach[]={2.98f,2.42f,1.63f,.83f,.05f},level[]={12.02f,12.95f,15,17.05f,19};
                        for(int k=0;k<4;k++) {
                            float l0=-reach[k]*.7071f,l1=-reach[k+1]*.7071f;
                            lay(m,batches,Slate,tip(j,reach[k],level[k]),tip(j+1,reach[k],level[k]),tip(j,reach[k+1],level[k+1]),tip(j+1,reach[k+1],level[k+1]),
                                l0,-l0,l1,-l1,-level[k],-level[k],-level[k+1],-level[k+1],{.72f,.78f,.89f});
                        }
                    }
                    rod(f,{3.9f,18.9f,0},{3.9f,20.5f,0},.035f,{.5f,.36f,.08f});
                    rod(f,{3.9f,20,-.36f},{3.9f,20,.36f},.035f,{.5f,.36f,.08f});
                    // Belfry shutters and a clock on every side.
                    for(int k=0;k<4;k++) {
                        const float c[]={1,0,-1,0},n[]={0,1,0,-1};
                        const Frame g{m,f.pt(3.9f,0,0),f.x*c[k]-f.z*n[k],f.z*c[k]+f.x*n[k],&batches};
                        for(float edge:{-.62f,.62f}) g.box(edge,9.25f,1.74f,.13f,1.9f,.14f,sawn,Timber);
                        for(int slat=0;slat<9;slat++) g.box(0,9.3f+slat*.2f,1.73f,1.15f,.13f,.1f,sawn,Timber);
                        for(int j=0;j<16;j++) {
                            auto rim=[&](int n,float r){return g.pt(r*cosf(n*.392699f),7.45f+r*sinf(n*.392699f),1.76f);};
                            g.panel(g.pt(0,7.45f,1.76f),rim(j,.66f),g.pt(0,7.45f,1.76f),rim(j+1,.66f),{.80f,.78f,.70f});
                            g.panel(rim(j,.66f),rim(j+1,.66f),rim(j,.74f),rim(j+1,.74f),{.5f,.36f,.08f});
                        }
                        rod(g,{0,7.45f,1.79f},{-.24f,7.72f,1.79f},.03f,{.02f,.02f,.02f});
                        rod(g,{0,7.45f,1.79f},{.08f,7.98f,1.79f},.022f,{.02f,.02f,.02f});
                    }
                }
            }
            // Open-sided wood stores with a pitched lean-to and stacked timber.
            if(id%3==0 && id%11!=2 && id!=0 && id!=45) {
                for(float u:{4.7f,7.35f}) for(float z:{-2.5f,2.5f})
                    f.box(u,-1,z,.19f,u<6?4.15f:3.39f,.19f,timber,Timber);
                lean(turned(f),-2.93f,2.93f,-4.49f,3.29f,-7.8f,2.36f,{.62f,.66f,.70f},Metal);
                // Split logs, stacked with their pale ends outwards.
                for(int k=0;k<6;k++) for(int j=0;j<17;j++) {
                    float r=.085f+.02f*sinf(k*5.1f+j*3.3f),z=-2.05f+j*.215f+.1f*(k%2),y=.1f+k*.175f;
                    auto rim=[&](int n,float u) {return f.pt(u,y+r*sinf(n*1.0472f),z+r*cosf(n*1.0472f));};
                    for(int n=0;n<6;n++) f.panel(rim(n,4.75f),rim(n,6.4f),rim(n+1,4.75f),rim(n+1,6.4f),{.09f,.06f,.04f},Timber);
                    for(int n=0;n<6;n+=3) f.panel(rim(n,6.4f),rim(n+1,6.4f),rim(n+3,6.4f),rim(n+2,6.4f),(j+k)%3?P{.44f,.28f,.15f}:P{.35f,.21f,.11f},Timber);
                }
            }
            if(id%4==2) continue;
            // Low timber fences, leaving the entrance open.
            for(float side:{-1.f,1.f}) {
                for(int j=0;j<=3;j++) f.box(side*(1.8f+j*1.65f),-1,6.3f,.13f,2.02f,.13f,timber,Timber);
                for(float y:{.45f,.85f}) f.box(side*4.275f,y,6.3f,5,.12f,.08f,timber,Timber);
            }
        }
        const P black_{.03f,.034f,.038f};
        auto docks=read("Serein/Piers.bin",5);
        for(size_t i=0;i<docks.size();i+=5) {
            Frame f{m,{docks[i],0,docks[i+1]},docks[i+3],docks[i+4],&batches};
            // Loose planks on two bearers.
            for(int j=0;j<96;j++) f.box(-1.4f+j*.219f,.79f,0,.195f,.06f,2.45f,timber,Timber);
            for(int j=0;j<55;j++) f.box(21,.8f,-5.94f+j*.22f,3,.06f,.195f,timber,Timber);
            for(float side:{-1.f,1.f}) {
                f.box(9,.58f,side*.95f,21,.21f,.14f,timber,Timber);
                f.box(21+side*1.2f,.58f,0,.14f,.21f,12,timber,Timber);
                for(float v:{-4.3f,4.3f}) f.box(21+side*1.28f,.86f,v,.1f,.16f,.34f,black_);
            }
            for(int j=0;j<7;j++) for(float side:{-1.f,1.f})
                f.box(3.f*j,-5,side*1.32f,.2f,6.27f,.2f,timber,Timber);
            for(float side:{-1.f,1.f}) {
                for(float lateral:{-5.6f,5.6f}) f.box(21+side*1.62f,-5,lateral,.23f,6.31f,.23f,timber,Timber);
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
                    if(side>0 && (fabsf(route.arc[i]-900)<23 || fabsf(route.arc[i]-8970)<23 || fabsf(route.arc[i]-1920)<36)) continue;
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
        furnish(scene,m,mat,batches,1.35f);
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
        const char *names[]={"weathered_planks","white_plaster_02","roof_slates_03","Window","concrete_wall_008","stone_wall_05","corrugated_iron_02","gravel_stones","","Lamps","concrete_pavement_02","gravel_ground_01","Paint","Canvas","Planting"};
        for(size_t i=0;i<batches.size();i++) {
            if(batches[i].empty()) continue;
            auto &subset=m.subsets.emplace_back();
            subset.indexOffset=uint32_t(m.indices.size());
            subset.indexCount=uint32_t(batches[i].size());
            m.indices.insert(m.indices.end(),batches[i].begin(),batches[i].end());
            subset.materialID=scene.Entity_CreateMaterial(names[i]);
            auto &surface=*scene.materials.GetComponent(subset.materialID);
            surface.SetUseVertexColors(true);
            surface.SetDoubleSided(true);
            if(i==9) {
                // Lamps that burn day and night, such as headlights.
                surface.SetEmissiveColor({1,.86f,.62f,9});
                continue;
            }
            shaded.push_back(subset.materialID);
            if(i==14) {
                auto &leaves=surface.textures[Mat::BASECOLORMAP];
                leaves.name="Vegetation/Shrubs.png";
                leaves.resource=wi::resourcemanager::Load(leaves.name);
                if(!leaves.resource.IsValid()) throw std::runtime_error("Missing shrub atlas");
                surface.SetAlphaRef(.62f);
                surface.SetRoughness(.8f);
                surface.SetReflectance(.02f);
                surface.SetSubsurfaceScatteringColor({.46f,.69f,.23f});
                surface.SetSubsurfaceScatteringAmount(.05f);
                surface.userdata.x=0x4e454544u; // NEED, keeps the outward normals of both faces
                surface.userdata.y=1;
                continue;
            }
            if(i==3) {surface.SetRoughness(.24f);surface.userdata.x=0x474c4153u;continue;}
            std::string prefix=*names[i]?std::string(names[i])+"_":"";
            Circuit::map(surface,Mat::BASECOLORMAP,prefix+(i==8?"diff.jpg":"Diffuse.jpg"));
            // Painted wood shows the grain of the planks below.
            if(i==12) prefix="weathered_planks_";
            Circuit::map(surface,Mat::NORMALMAP,prefix+"nor_gl.jpg");
            Circuit::map(surface,Mat::SURFACEMAP,prefix+"arm.jpg");
            surface.SetNormalMapStrength(.74f);
            surface.SetRoughness(.94f);
            surface.SetOcclusionEnabled_Primary(true);
            if(i==12 || i==13) surface.SetBaseColor({2,2,2,1});
            if(i==12) {surface.SetRoughness(.72f); surface.SetNormalMapStrength(.6f);}
            if(i==0) surface.SetBaseColor({stain,stain*.92f,stain*.80f,1});
            // The scans are dark. These bring them to dry limestone, painted sheet and ballast. Sheet takes its paint from the vertex colour.
            if(i==1) surface.SetBaseColor({2.05f,2.3f,2.8f,1});
            if(i==5) {
                surface.SetBaseColor({4.5f,5.1f,6.1f,1});
                surface.SetNormalMapStrength(1.1f);
                surface.SetReflectance(.02f);
                surface.userdata.x=0x4d41534fu; // MASO
            }
            if(i==6) {surface.SetBaseColor({3.2f,3.2f,3.2f,1}); surface.SetRoughness(.62f);}
            if(i==7) surface.SetBaseColor({2.5f,2.35f,2.15f,1});
            if(i==10) surface.SetBaseColor({1.35f,1.38f,1.38f,1});
            if(i==11) surface.SetBaseColor({1.02f,1.10f,1.36f,1});
            if(i==8) {surface.SetNormalMapStrength(.43f); surface.userdata.x=0x41535048u; surface.userdata.y=1;}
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
