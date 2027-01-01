#pragma once
#include "Carpentry.h"
#include "Crags.h"

namespace alpine {
struct Scenery : Carpentry {
    // Lamps at houses and stations. Lighting.h switches them on at night.
    static inline std::vector<Entity> lamps;
    // Lamps inside the rockfall gallery.
    static inline std::vector<Entity> constant;
    static inline std::vector<Entity> shaded;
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
    // Four walls with openings around the frame. Each list belongs to one side: +v, -v, +u, -u. The last two count along v.
    using Holes=std::array<std::vector<Hole>,4>;
    enum Skin { Plaster, Planked, Logged };
    static void shell(const Frame &f,float half,float deep,float low,float high,float peak,const Holes &holes,P color,Skin skin) {
        const Frame g=turned(f);
        for(int k=0;k<4;k++) {
            const bool end=k<2;
            const Frame &h=end?f:g;
            const float wide=end?half:deep,top=end?peak:0;
            // In the turned frame +u is +v of f, and +v is -u of f.
            const float way=k==0 || k==3?1.f:-1.f,v=way*(end?deep:half);
            if(skin==Logged) {logs(h,-wide,wide,low,high,v,way,holes[k],top); continue;}
            wall(h,-wide,wide,low,high,v,way,holes[k],color,skin==Planked?Boards:Render,top);
            if(skin==Planked) battens(h,-wide,wide,low,high,v,way,holes[k],Boards,top);
        }
        if(skin==Logged) {
            // The logs cross at the corners, one row of ends after the other.
            const int rows=std::max(1,int(roundf((high-low)/.205f)));
            const float step=(high-low)/rows;
            for(int k=0;k<rows;k++) for(float a:{-1.f,1.f}) for(float b:{-1.f,1.f}) {
                const float y=low+step*(k+.5f);
                if(k%2) beam(f,{a*(half-.05f),y,b*(deep-.055f)},{a*(half+.19f),y,b*(deep-.055f)},{0,0,.085f},{0,step*.47f,0},sawn,Timber);
                else beam(f,{a*(half-.055f),y,b*(deep-.05f)},{a*(half-.055f),y,b*(deep+.19f)},{.085f,0,0},{0,step*.47f,0},sawn,Timber);
            }
        } else if(skin==Planked) for(float a:{-1.f,1.f}) for(float b:{-1.f,1.f})
            for(int k=0;k<2;k++) f.box(a*(half+(k?-.055f:.012f)),low,b*(deep+(k?.012f:-.055f)),k?.15f:.035f,high-low,k?.035f:.15f,sawn,Timber);
    }
    // Hinged shutters with sloping louvres, folded back against the wall.
    static void shutters(const Frame &f,float u,float y,float v,float way,float w,float h,P color) {
        for(float side:{-1.f,1.f}) {
            const float mid=u+side*(w/2+.115f+.23f),z=v+way*.040f;
            for(float e:{-.19f,.19f}) f.box(mid+e,y,z,.065f,h,.036f,color,Paint);
            for(float q:{0.f,h*.5f-.035f,h-.075f}) f.box(mid,y+q,z,.315f,.075f,.034f,color,Paint);
            for(float part:{0.f,1.f}) {
                const float low=y+.085f+part*(h*.5f-.035f),high=low+h*.5f-.135f;
                const int n=std::max(2,int((high-low)/.058f));
                // Takes the place of the louvres at a distance, see pare() in Game/Sectors.h. From close by they hide it. Just in front of the battens.
                face(f,{mid-.158f,low,z-way*.0110f},{mid+.158f,low,z-way*.0110f},{mid-.158f,high,z-way*.0110f},{mid+.158f,high,z-way*.0110f},{0,.45f,way},{0,.45f,way},color,Paint);
                for(int k=0;k<n;k++) {
                    const float a=low+(high-low)*k/n,b=a+(high-low)/n*1.15f;
                    face(f,{mid-.158f,a,z+way*.014f},{mid+.158f,a,z+way*.014f},{mid-.158f,b,z-way*.010f},{mid+.158f,b,z-way*.010f},{0,.45f,way},{0,.45f,way},color,Paint);
                }
            }
            for(float q:{.16f,h-.20f}) f.box(u+side*(w/2+.105f),y+q,v+way*.055f,.09f,.035f,.02f,{.05f,.052f,.055f});
        }
    }
    static void chalet(const Frame &f,int id) {
        P wood{.19f,.073f,.028f},trim{.069f,.031f,.016f},plaster{.72f,.64f,.49f};
        P shutter=id%3==0?P{.12f,.24f,.14f}:id%3==1?P{.36f,.075f,.038f}:P{.21f,.106f,.052f};
        P roof=id%3==0?P{.24f,.066f,.038f}:P{.08f,.094f,.11f};
        const float w=4.8f+.43f*(id%4), eaves=5.65f+.24f*(id%3);
        const bool logged=id%2==0;
        Holes lower,upper;
        for(int k=0;k<2;k++) {
            for(int j=-1;j<=1;j++) {
                if(j) lower[k].push_back({j*w*.61f,.94f,1.16f,1.25f,.17f});
                upper[k].push_back({j*w*.61f,3.69f,1.16f,1.25f,.09f});
            }
            lower[k].push_back({0,0,1.21f,2.15f,.20f});
            upper[k].push_back({0,eaves+.36f,.86f,.75f,.09f});
            for(float z:{-2.15f,0.f,2.15f}) {
                lower[2+k].push_back({z,1.02f,1.04f,1.22f,.17f});
                upper[2+k].push_back({z,3.73f,1.04f,1.22f,.09f});
            }
        }
        shell(f,w,3.8f,-.8f,2.85f,0,lower,plaster,Plaster);
        shell(f,w,3.8f,2.85f,eaves,eaves+2.35f,upper,wood,logged?Logged:Planked);
        const Frame g=turned(f);
        const float stand=logged?.035f:0;
        // A beam lies on the plastered wall where the wood begins.
        for(float side:{-1.f,1.f}) {
            f.box(0,2.77f,side*3.8f,2*w+.13f,.17f,.13f,trim,Timber);
            g.box(0,2.77f,side*w,7.6f,.17f,.13f,trim,Timber);
        }
        for(float side:{-1.f,1.f}) {
            const float v=side*3.8f;
            for(int j=-1;j<=1;j++) for(int floor=0;floor<2;floor++) {
                const float u=j*w*.61f,y=.94f+floor*2.75f;
                if(!j && !floor) {door(f,0,0,v-side*.15f,side,1.21f,2.15f); continue;}
                window(f,u,y,v+side*(floor?stand:0),side,1.16f,1.25f,2,{.80f,.77f,.68f},false,floor?.08f+stand:.14f);
                shutters(f,u,y-.02f,v+side*(floor?stand:0),side,1.16f,1.29f,shutter);
            }
            for(float z:{-2.15f,0.f,2.15f}) for(float y:{1.02f,3.73f}) window(g,z,y,side*(w+(y>2?stand:0)),side,1.04f,1.22f,2,sawn,true,y>2?.08f+stand:.14f);
            window(f,0,eaves+.36f,v+side*stand,side,.86f,.75f,2,sawn,true,.08f+stand);
            for(int j=-1;j<=1;j++) flowers(f,j*w*.59f,3.62f,side*5.11f,1.56f,side);
            // Balcony: joists out of the wall, a floor of boards, turned balusters below a handrail.
            for(int i=-3;i<=3;i++) beam(f,{w*i*.30f,2.80f,side*3.7f},{w*i*.30f,2.80f,side*4.96f},{.055f,0,0},{0,.075f,0},sawn,Timber);
            for(int i=0;i<8;i++) f.box(0,2.885f,side*(3.93f+.15f*i),w*1.86f,.04f,.143f,trim,Timber);
            f.box(0,2.76f,side*5.01f,w*1.88f,.20f,.045f,wood,Timber);
            f.box(0,3.83f,side*4.94f,w*1.88f,.065f,.16f,wood,Timber);
            f.box(0,3.03f,side*4.94f,w*1.86f,.07f,.07f,wood,Timber);
            const int posts=int(w*1.8f/.17f);
            for(int i=0;i<=posts;i++) {
                // Flat boards with a waist, as they are sawn in the valley.
                const float u=-w*.91f+w*1.82f*i/posts;
                constexpr float y[]={3.08f,3.25f,3.42f,3.60f,3.84f},half[]={.060f,.060f,.032f,.060f,.060f};
                for(int k=0;k<4;k++) {
                    for(float e:{-1.f,1.f}) f.panel(f.pt(u-half[k],y[k],side*4.94f+e*.013f),f.pt(u+half[k],y[k],side*4.94f+e*.013f),f.pt(u-half[k+1],y[k+1],side*4.94f+e*.013f),f.pt(u+half[k+1],y[k+1],side*4.94f+e*.013f),sawn,Timber);
                    for(float e:{-1.f,1.f}) f.panel(f.pt(u+e*half[k],y[k],side*4.94f-.013f),f.pt(u+e*half[k],y[k],side*4.94f+.013f),f.pt(u+e*half[k+1],y[k+1],side*4.94f-.013f),f.pt(u+e*half[k+1],y[k+1],side*4.94f+.013f),sawn,Timber);
                }
            }
            for(int i=-1;i<=1;i++) {
                rod(f,{w*i*.90f,2.05f,side*3.85f},{w*i*.90f,2.74f,side*4.75f},.065f,wood,Timber);
                f.box(w*i*.925f,2.76f,side*4.94f,.11f,1.13f,.11f,wood,Timber);
            }
        }
        for(float side:{-1.f,1.f}) {
            downpipe(f,side*(w+1.03f),3.41f,-side*.93f,eaves-.40f,.05f);
            // Two worn steps in front of the doors.
            f.box(0,-.68f,side*4.28f,1.95f,.68f+.0f,.85f,{1,1,1},Concrete);
            f.box(0,-.68f,side*4.90f,2.12f,.52f,.62f,{1,1,1},Concrete);
        }
        gable(f,w+.94f,eaves-.28f,eaves+2.45f,4.82f,roof,Slate);
        f.box(0,-1.3f,0,w*2+.12f,1.62f,7.72f,{1,1,1},Masonry);
        chimney(f,-2.4f,1.3f,eaves,2.64f);
        // What stands around a house that people live in.
        setDown(f,"painted_wooden_bench",-w*.61f,4.18f,0,1);
        setDown(f,id%4<2?"planter_box_02":"planter_box_01",w*.61f,4.16f,0,1);
        if(id%3==0) setDown(f,"wine_barrel_01",w+.55f,-2.9f,1,0);
        if(id%3==1) setDown(f,"wooden_ladder",w+.62f,1.05f,1,0,1.25f);
        if(id%3==2) f.prop("garden_hose_wall_mounted_01",{w+.12f,.95f,1.08f},1,0);
        if(id%2) setDown(f,"watering_can_metal_01",w*.61f+.92f,4.30f,.6f,1,1.25f);
        f.prop("industrial_wall_lamp",{.98f,2.14f,3.86f},0,1);
        setDown(f,"metal_trash_can",-w-.62f,-2.9f,-1,.2f);
    }
    // Three-storey lakeside inn with a continuous balcony and striped awning.
    static void inn(const Frame &f,int id) {
        P cream{.87f,.76f,.57f}, beam_{.13f,.061f,.023f};
        P fabric=id%2?P{.42f,.041f,.021f}:P{.03f,.22f,.15f};
        Holes holes;
        for(int k=0;k<2;k++) for(int floor=0;floor<3;floor++) {
            for(int i=-2;i<=2;i++) holes[k].push_back({i*2.14f,3.f*floor+.26f,1.43f,2.f,.17f});
            for(float v:{-2.5f,0.f,2.5f}) holes[2+k].push_back({v,3.f*floor+.76f,1.32f,1.48f,.17f});
        }
        shell(f,5.5f,3.9f,-1.3f,8.9f,0,holes,cream,Plaster);
        const Frame g=turned(f);
        for(float side:{-1.f,1.f}) {
            const float z=3.9f*side;
            wall(f,-5.5f,5.5f,8.9f,8.901f,z,side,{},beam_,Boards,11.3f);
            battens(f,-5.5f,5.5f,8.9f,8.901f,z,side,{},Boards,11.3f);
            f.box(0,8.80f,z+side*.02f,11.1f,.20f,.12f,beam_,Timber);
            for(int floor=0;floor<3;floor++) {
                const float y=3.f*floor;
                for(int i=-2;i<=2;i++) {
                    const float x=i*2.14f;
                    window(f,x,y+.26f,z,side,1.43f,2.f,2,beam_,true,.14f);
                    if(floor && i%2==0) flowers(f,x,y+.98f,5.2f*side,1.5f,side);
                }
                for(float v:{-2.5f,0.f,2.5f}) {
                    window(g,v,y+.76f,5.5f*side,side,1.32f,1.48f,2,beam_,true,.14f);
                    shutters(g,v,y+.74f,5.5f*side,side,1.32f,1.52f,fabric);
                }
                // A plaster band between the storeys.
                if(floor) g.box(0,y-.10f,side*5.5f,7.86f,.16f,.09f,{.93f,.86f,.72f},Render);
                if(!floor) continue;
                for(int i=-5;i<=5;i++) beam(f,{1.06f*i,y-.13f,side*3.8f},{1.06f*i,y-.13f,side*5.06f},{.06f,0,0},{0,.075f,0},sawn,Timber);
                for(int i=0;i<8;i++) f.box(0,y-.05f,side*(3.98f+.155f*i),11,.045f,.148f,beam_,Timber);
                f.box(0,y+.96f,side*5.08f,11.06f,.07f,.16f,beam_,Timber);
                f.box(0,y+.09f,side*5.08f,11,.07f,.07f,beam_,Timber);
                for(int i=-22;i<=22;i++) f.box(.245f*i,y+.12f,side*5.08f,.085f,.86f,.030f,beam_,Timber);
                for(int i=-2;i<=2;i++) {
                    rod(f,{i*2.6f,y-.85f,side*3.9f},{i*2.6f,y-.20f,side*4.9f},.065f,beam_,Timber);
                    f.box(i*2.6f,y-.18f,side*5.08f,.11f,1.2f,.11f,beam_,Timber);
                }
            }
            // Awning on arms. Its cloth hangs in a slight bow with a loose edge in front.
            for(int i=0;i<22;i++) {
                const float x=-5.5f+.5f*i;
                const P tone=i%2?cream:fabric;
                auto bow=[&](float t) {return P{0,2.82f-.57f*t-.07f*sinf(3.14159f*t),z+side*2.1f*t};};
                for(int k=0;k<4;k++) {
                    const P a=bow(k*.25f),b=bow(k*.25f+.25f);
                    f.panel(f.pt(x,a.y,a.z),f.pt(x+.5f,a.y,a.z),f.pt(x,b.y,b.z),f.pt(x+.5f,b.y,b.z),tone,Canvas);
                }
                const P e=bow(1);
                f.panel(f.pt(x,e.y,e.z),f.pt(x+.5f,e.y,e.z),f.pt(x+.03f,e.y-.19f,e.z+side*.01f),f.pt(x+.47f,e.y-.19f,e.z+side*.01f),tone,Canvas);
            }
            rod(f,{-5.5f,2.25f,z+side*2.1f},{5.5f,2.25f,z+side*2.1f},.026f,{.80f,.80f,.78f});
            for(float u:{-5.2f,-1.73f,1.73f,5.2f}) rod(f,{u,2.72f,z+side*.08f},{u,2.22f,z+side*2.06f},.018f,{.80f,.80f,.78f});
            f.box(0,2.80f,z+side*.08f,11.05f,.12f,.14f,{.80f,.80f,.78f});
        }
        gable(f,6.3f,8.64f,11.4f,4.95f,{.25f,.1f,.05f},Slate);
        for(float side:{-1.f,1.f}) downpipe(f,side*6.39f,3.35f,-side*.79f,8.52f,.1f);
        f.box(0,-1.8f,0,11.14f,1.96f,7.94f,{1,1,1},Masonry);
        chimney(f,2.6f,1.85f,9,2.6f);
        // A deck on posts on every side where the ground leaves room for one, with tables below the awning.
        for(float side:{-1.f,1.f}) {
            float high=-9;
            for(int i=0;i<=8;i++) for(int j=0;j<=4;j++) {const P p=f.pt(-5.6f+1.4f*i,0,side*(3.95f+.8f*j)); high=std::max(high,land(p.x,p.z)-f.base.y);}
            if(high>.45f) continue;
            const float level=std::max(high+.05f,.10f);
            for(int i=0;i<22;i++) f.box(0,level-.035f,side*(4.03f+.147f*i),11.3f,.035f,.139f,sawn,Timber);
            for(int i=-4;i<=4;i++) beam(f,{1.36f*i,level-.13f,side*3.95f},{1.36f*i,level-.13f,side*7.17f},{.05f,0,0},{0,.09f,0},sawn,Timber);
            f.box(0,level-.25f,side*7.20f,11.36f,.25f,.045f,beam_,Timber);
            for(float e:{-5.66f,5.66f}) f.box(e,level-.25f,side*5.57f,.045f,.25f,3.2f,beam_,Timber);
            for(int i=-3;i<=3;i++) {
                const float u=1.85f*i;
                f.box(u,-1.6f,side*7.10f,.13f,level+1.6f-.04f,.13f,beam_,Timber);
                if(abs(i)<1) continue;
                // A low railing with the way out in the middle.
                f.box(u,level,side*7.10f,.09f,.92f,.09f,beam_,Timber);
            }
            for(float e:{-1.f,1.f}) for(float y:{.42f,.66f,.90f}) f.box(e*3.72f,level+y,side*7.10f,3.84f,.05f,y>.8f?.12f:.05f,beam_,Timber);
            for(int k=0;k<4;k++) bistro(f,-4.1f+2.75f*k,level,side*5.55f,.25f*sinf(k*7.f+id),(id*5+k*3+(side>0?1:0))%4);
            for(float u:{-5.1f,5.1f}) f.prop("planter_box_03",{u,level,side*4.35f},0,side,.8f);
            const P mid=f.pt(0,0,side*5.57f);
            floors.push_back({mid,{-f.z,0,f.x},5.75f,1.75f});
        }
    }
    static void create(wi::scene::Scene &scene,const Circuit &route) {
        for(int k=0;k<96;k++) views.push_back(route.line[size_t(k)*route.line.size()/96]);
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
        // The lake with its houses, barns and piers.
        auto lakeside=[&] {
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
                const bool chapel=id==0 || id==45;
                const float e=chapel?5.8f:3.45f+.31f*(id%4);
                const P roof=id%5?slate:P{.32f,.105f,.054f};
                Holes holes;
                for(int k=0;k<2;k++) {
                    for(float u:{-3.f,3.f}) holes[k].push_back(chapel?Hole{u,1.35f,.82f,1.9f,.26f}:Hole{u,1.24f,.86f,1.05f,.09f});
                    if(chapel) {
                        holes[k].push_back({0,0,1.7f,2.62f,.26f});
                        for(float z:{-1.9f,0.f,1.9f}) if(!k || z<-1.f || z>1.f) holes[2+k].push_back({z,1.6f,.78f,2.3f,.26f});
                    } else {
                        holes[k].push_back({0,0,2.65f,2.62f,.10f});
                        holes[k].push_back({0,e+.22f,.95f,1.02f,.10f});
                        holes[2+k].push_back({1.4f,1.3f,.8f,.8f,.09f});
                    }
                }
                if(chapel) holes[2].clear();
                const Skin skin=chapel?Plaster:id%3==2?Logged:Planked;
                shell(f,4.5f,3.4f,chapel?-1.15f:.28f,e,e+2.05f,holes,chapel?cream:timber,skin);
                const Frame g=turned(f);
                const float stand=skin==Logged?.035f:0;
                for(float side:{-1.f,1.f}) {
                    const float v=3.4f*side;
                    if(chapel) {
                        // Tall panes in deep plaster reveals and an oak door below a stone lintel.
                        for(float leaf:{-.425f,.425f}) door(f,leaf,0,v-side*.24f,side,.83f,2.62f,false,leaf>0?1:-1,.01f);
                        f.box(0,2.62f,v+side*.02f,2.16f,.26f,.14f,{1,1,1},Concrete);
                        for(float u:{-.96f,.96f}) f.box(u,0,v+side*.02f,.22f,2.62f,.12f,{1,1,1},Concrete);
                        for(float u:{-3.f,3.f}) window(f,u,1.35f,v,side,.82f,1.9f,2,{.72f,.70f,.64f},false,.24f);
                        f.box(0,-.5f,v+side*.62f,2.6f,.48f,1.1f,{1,1,1},Concrete);
                        if(side<0) continue;
                        // The side away from the tower.
                        for(float z:{-1.9f,1.9f}) window(g,z,1.6f,4.5f,1,.78f,2.3f,2,{.72f,.70f,.64f},false,.24f);
                        continue;
                    }
                    // Two leaves with a hayloft hatch above, and corner posts.
                    for(float leaf:{-.665f,.665f}) door(f,leaf,0,v-side*.085f,side,1.20f,2.62f,true,leaf>0?1:-1,.065f);
                    door(f,0,e+.22f,v-side*.08f,side,.95f,1.02f);
                    for(float u:{-3.f,3.f}) window(f,u,1.24f,v+side*stand,side,.86f,1.05f,2,sawn,true,.08f+stand);
                    window(g,1.4f,1.3f,side*(4.5f+stand),side,.8f,.8f,2,sawn,true,.08f+stand);
                    f.box(0,e-.07f,v+side*.04f,9.1f,.2f,.13f+2*stand,timber,Timber);
                    // Hay ladder and tools lean on the long side.
                    if(side>0 && id%3) setDown(f,"wooden_ladder",-5.15f,-.4f,-1,0,1.35f);
                    if(side>0 && id%2) setDown(f,"wine_barrel_01",-5.1f,-2.6f,-1,0);
                    if(side>0 && id%5<3) setDown(f,"wooden_crate_01",1.9f,3.95f,.2f,1);
                }
                gable(f,5.2f,e-.29f,e+2.13f,4.15f,roof,Slate);
                for(float side:{-1.f,1.f}) downpipe(f,side*5.29f,3.05f,-side*.70f,e-.41f,.05f);
                f.box(0,-1.75f,0,9.14f,2.05f,6.94f,{1,1,1},Masonry);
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
        };
        if(Map::alps()) lakeside();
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
                    if(Map::alps() && side>0 && (fabsf(route.arc[i]-900)<23 || fabsf(route.arc[i]-8970)<23 || fabsf(route.arc[i]-1920)<36)) continue;
                    auto f=frame((7.35f-Track::slim)*side);
                    if(Map::alps()?i<92 || i>=route.line.size()-92 || (route.arc[i]>3835 && route.arc[i]<4075):route.above(i) || route.above((i+2)%route.line.size())) continue;
                    // A hollow post with a rounded back and a slanted top, the band and the reflector set into it.
                    const float in=-side;
                    std::vector<XMFLOAT2> rim;
                    for(int k=0;k<7;k++) {const float a=3.14159265f*k/6; rim.push_back({.060f*cosf(a),-in*(.030f+.050f*sinf(a))});}
                    rim.push_back({-.060f,in*.045f}); rim.push_back({.060f,in*.045f});
                    auto band=[&](float low,float high,float grow,P tone,bool top) {
                        for(size_t k=0;k<rim.size();k++) {
                            const auto a=rim[k],b=rim[(k+1)%rim.size()];
                            const P na{a.x,0,a.y},nb{b.x,0,b.y};
                            const bool flat=k>=6;
                            const P side_=flat?unit({b.y-a.y,0,a.x-b.x}):P{},out=flat && dot(side_,na)<0?P{-side_.x,0,-side_.z}:side_;
                            // The top falls towards the back.
                            auto cap=[&](XMFLOAT2 p) {return high+(top?in*p.y*.35f:0);};
                            face(f,{a.x*grow,low,a.y*grow},{a.x*grow,cap(a),a.y*grow},{b.x*grow,low,b.y*grow},{b.x*grow,cap(b),b.y*grow},flat?out:na,flat?out:nb,tone,Plain);
                            if(top) f.panel(f.pt(a.x,cap(a),a.y),f.pt(b.x,cap(b),b.y),f.pt(0,high,0),f.pt(0,high,0),tone);
                        }
                    };
                    band(-.4f,.92f,1,white,true);
                    band(.62f,.85f,1.03f,black,false);
                    // Amber or white glass in a small frame, on the side that faces the traffic.
                    for(float e:{-1.f,1.f}) f.box(e*.062f,.665f,in*.008f,.012f,.13f,.052f,e>0==side>0?white:P{.80f,.36f,.03f});
                }
            }
            if(i>=24 && i+24<route.line.size() && route.arc[i]>nextSign) {
                auto a=route.right[i-24],b=route.right[i+24];
                float turn=a.z*b.x-a.x*b.z;
                if(fabsf(turn)>.27f) {
                    nextSign=route.arc[i]+31;
                    float sign=turn>0?1.f:-1.f;
                    auto f=frame((Track::slim-8.5f)*sign);
                    // A folded sheet on a galvanised tube in a concrete socket, held by two clamps.
                    rod(f,{0,-.6f,0},{0,2.24f,0},.038f,zinc);
                    lathe(f,0,0,{{.16f,-.5f},{.16f,.03f},{.13f,.06f},{.04f,.07f}},{.36f,.36f,.34f},Plain,14);
                    lathe(f,0,0,{{.040f,2.24f},{.040f,2.25f},{0,2.265f}},black,Plain,9);
                    f.box(.042f,1.35f,0,.012f,.82f,1.16f,white);
                    for(float y:{1.35f,2.155f}) f.box(.030f,y,0,.030f,.018f,1.16f,zinc);
                    for(float e:{-.572f,.572f}) f.box(.030f,1.35f,e,.030f,.82f,.018f,zinc);
                    for(float y:{1.52f,1.98f}) {f.box(0,y,0,.092f,.045f,.098f,zinc); for(float e:{-.065f,.065f}) rod(f,{-.03f,y+.022f,e},{.036f,y+.022f,e},.008f,zinc);}
                    // The other side warns those who come the other way.
                    f.box(-.046f,1.35f,0,.012f,.82f,1.16f,white);
                    for(float dir:{-1.f,1.f}) for(float y:{-.36f,.36f}) {
                        float u=dir*.0555f;
                        f.panel(f.pt(u,1.76f,-.09f*sign),f.pt(u,1.76f,.34f*sign),
                                f.pt(u,1.76f+y,-.48f*sign),f.pt(u,1.76f+y,-.05f*sign),red);
                    }
                }
            }
            if(route.arc[i]>=nextLamp) {
                nextLamp+=30;
                if(!Map::alps() || (i>=90 && i<route.line.size()-90)) continue;
                auto f=frame(6.55f);
                // A tapered mast with its door and a bowed arm.
                for(int k=0;k<3;k++) rod(f,{0,2.05f*k,0},{0,2.05f*(k+1),0},.085f-.012f*k,black);
                lathe(f,0,0,{{.17f,-.05f},{.17f,.03f},{.12f,.06f},{.10f,.30f},{.086f,.32f}},black,Plain,14);
                f.box(0,.72f,-.075f,.10f,.40f,.030f,black);
                rod(f,{0,6.12f,0},{0,6.24f,-.55f},.042f,black);
                rod(f,{0,6.24f,-.55f},{0,6.20f,-1.66f},.038f,black);
                // Raceway.h adds the lamp, which is in Serein/Lamps.bin.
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
            if(i==3) {
                // GLAS. The shader finds the panorama of the land in this slot. The one for sheen holds Relief.png, see Mood.h.
                surface.SetRoughness(.05f);
                surface.SetReflectance(.075f);
                surface.shaderType=Mat::SHADERTYPE_PBR_PARALLAXOCCLUSIONMAPPING;
                surface.userdata.x=0x474c4153u;
                Circuit::map(surface,Mat::SHEENROUGHNESSMAP,"Skyline.png");
                continue;
            }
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
            if(i==1) {surface.SetBaseColor({2.05f,2.3f,2.8f,1}); surface.userdata.x=0x504c4153u;} // PLAS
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
