#pragma once
#include "Scenery.h"

namespace alpine {
// The concrete frames that hold steep cuttings beside the maple pass (norimen waku). They were made decades ago: their edges are worn, they
// give way to humps of the ground, earth has gathered above them, and every other crossing shows the rusty head of a rock bolt.
// SurfacePolicy.hlsli paints the age on them (CRIB). What it has to know travels with the vertices:
//   colour: x tone of the piece, 0 marks earth instead of concrete (or, with full y, a fern), above .5 a beam that lies along the road; y rust, 1 is bare steel; z height above the ground, 1 at the crown
//   second picture coordinates: metres along the road and metres up the slope, since rain runs straight down and not along a beam
struct Cribs {
    using P=Circuit::P;
    using Mesh=Circuit::Mesh;
    using S=Scenery;
    static constexpr float foot=8.3f,pitch=2.05f*.78f,stride=2.25f,half=.172f,crown=.25f;
    static constexpr int rows=5;
    struct Node { P at,up; float along,rise; };
    using Column=std::array<Node,rows+1>;
    // The shared rules for boards and boxes would drop whole uprights at 60 m, for they are short. Here every level keeps all beams:
    // fewer cuts, then no worn edges, then no crossings. Levels change at about 45, 90 and 180 m.
    static constexpr int most=4,chunk=12;
    Mesh m;
    std::array<std::vector<uint32_t>,most> levels;
    // One bit for every level that the next triangles belong to, and where the count of metres along the road starts for this mesh.
    unsigned into=1;
    float base=0;
    wi::ecs::Entity material{};

    static float luck(float a,float b=0) {const float q=sinf(a*12.9898f+b*78.233f)*4375.85f; return q-floorf(q);}
    // A slow wave through the place, from -1 to 1, so that pieces that meet agree about it.
    static float wave(P p,float turn) {return .5f*(sinf(p.x*2.3f+p.z*1.4f+turn)+sinf(p.y*3.1f-p.x*1.1f+p.z*1.9f+turn*2.7f));}
    static P ground(P p) {p.y=S::land(p.x,p.z); return p;}

    uint32_t vertex(P at,P normal,P along,P tone,XMFLOAT2 uv,XMFLOAT2 slope) {
        m.vertex_positions.push_back(at);
        m.vertex_normals.push_back(normal);
        m.vertex_tangents.push_back({along.x,along.y,along.z,-1});
        m.vertex_colors.push_back(wi::Color::fromFloat3(tone).rgba);
        m.vertex_uvset_0.push_back(uv);
        // The engine stores them as 16 bit shares of the range within a mesh, so large numbers would be coarse.
        m.vertex_uvset_1.push_back({slope.x-base,slope.y});
        return uint32_t(m.vertex_positions.size()-1);
    }
    // The front of a triangle looks along its normals.
    void face(uint32_t a,uint32_t b,uint32_t c) {
        const P &p=m.vertex_positions[a],&q=m.vertex_positions[b],&r=m.vertex_positions[c];
        if(S::dot(S::cross(S::sum(r,p,-1),S::sum(q,p,-1)),m.vertex_normals[a])<0) std::swap(b,c);
        for(int k=0;k<most;k++) if(into>>k&1) levels[k].insert(levels[k].end(),{a,b,c});
    }
    void strip(uint32_t a,uint32_t b,uint32_t c,uint32_t d) {face(a,b,c); face(c,b,d);}
    // One beam between two crossings. bolt: water runs down it from the head of a rock bolt at its upper end.
    void beam(const Node &a,const Node &b,int id,bool bolt=false) {
        constexpr int cuts=4,corners=6;
        // The section from the earth over the crown, as shares of half the width and of the height. The normals turn on the worn edges only.
        static constexpr float outline[corners][4]={{-1.12f,-.95f,-1,.08f},{-1,.84f,-1,.08f},{-.87f,1,0,1},{.87f,1,0,1},{1,.84f,1,.08f},{1.12f,-.95f,1,.08f}};
        static constexpr float round[corners]={0,.45f,.49f,.79f,.83f,1.28f};
        // Beams along the road have their tone in the upper half.
        const bool level=fabsf(b.along-a.along)>.5f;
        const float tone=(level?.54f:.06f)+.40f*luck(id*.37f,3),start=luck(id*.71f,9);
        const P span=S::sum(b.at,a.at,-1),d=S::unit(span);
        const float whole=sqrtf(S::dot(span,span));
        const uint32_t first=uint32_t(m.vertex_positions.size());
        for(int c=0;c<=cuts;c++) {
            const float t=float(c)/cuts;
            P mid=S::sum(a.at,S::sum(b.at,a.at,-1),t);
            // It was poured on the ground, so it gives way to humps and hollows a little.
            mid.y+=.5f*(S::land(mid.x,mid.z)-mid.y);
            const P up0=S::unit(S::sum(a.up,S::sum(b.up,a.up,-1),t)),side=S::unit(S::cross(d,up0)),up=S::unit(S::cross(side,d));
            const float w=half*(1+.035f*wave(mid,1)),h=crown*(1+.05f*wave(mid,4))-.010f,lean=.009f*wave(mid,7);
            const float along=a.along+(b.along-a.along)*t,rise=a.rise+(b.rise-a.rise)*t;
            for(int k=0;k<corners;k++) {
                const auto &o=outline[k];
                const float x=o[0]*w+lean,y=o[1]*h+(o[1]>.5f?.006f*wave(mid,k*1.7f):0);
                const P at=S::sum(S::sum(mid,side,x),up,y),normal=S::unit(S::sum(S::sum({0,0,0},side,o[2]),up,o[3]));
                const float rust=bolt && k>0 && k<corners-1?.55f*t*t:0;
                vertex(at,normal,d,{tone,rust,std::clamp(o[1],0.f,1.f)},{start+t*whole/2.4f,start*7+round[k]/2.4f},
                    {along+(level?0:x),rise+(level?1.2f*(at.y-mid.y):0)});
            }
        }
        auto skin=[&](unsigned which,int step,std::initializer_list<uint32_t> line) {
            into=which;
            for(int c=0;c<cuts;c+=step) for(auto k=line.begin();k+1!=line.end();k++) {
                const uint32_t q=first+c*corners,n=step*corners;
                strip(q+k[0],q+k[1],q+n+k[0],q+n+k[1]);
            }
        };
        skin(1,1,{0,1,2,3,4,5});
        skin(2,2,{0,1,2,3,4,5});
        skin(12,cuts,{0,2,3,5});
    }
    // The block where beams cross stands a finger's breadth proud of them. bolt: with the head of a rock bolt.
    void knot(const Node &n,P along,int id,bool bolt) {
        const P up=n.up,u=S::unit(S::sum(along,up,-S::dot(along,up))),v=S::unit(S::cross(u,up));
        const float tone=.06f+.40f*luck(id*.53f,5),wide=half+.014f,top=crown*1.05f+.006f,s0=luck(id*.3f),s1=luck(id*.9f);
        auto put=[&](float x,float z,float y,P normal,float tall) {
            return vertex(S::sum(S::sum(S::sum(n.at,u,x),v,z),up,y),normal,u,{tone,bolt && tall>.9f?.30f:0.f,tall},{s0+x/2.4f,s1+(z+(tall<.9f?y:0))/2.4f},{n.along+x,n.rise+z});
        };
        const float edge=wide-.022f;
        uint32_t roof[4],wall[4][4];
        into=3;
        for(int k=0;k<4;k++) roof[k]=put(k==0 || k==3?-edge:edge,k<2?-edge:edge,top,up,1);
        for(int k=0;k<4;k++) {
            // The side between corner k and the next one.
            static constexpr float sign[4][2]={{-1,-1},{1,-1},{1,1},{-1,1}};
            const auto &p=sign[k],&q=sign[(k+1)%4];
            const P out=S::unit(S::sum(S::sum(S::sum({0,0,0},u,(p[0]+q[0])*.5f),v,(p[1]+q[1])*.5f),up,.08f));
            for(int e=0;e<2;e++) {
                const auto &c=e?q:p;
                // Corners are worn round, so no side reaches them.
                const float x=c[0]*wide-(q[0]-p[0])*.011f*(e?1:-1),z=c[1]*wide-(q[1]-p[1])*.011f*(e?1:-1);
                wall[k][e]=put(x*1.06f,z*1.06f,-.24f,out,0);
                wall[k][2+e]=put(x,z,top-.034f,out,.84f);
            }
            strip(wall[k][0],wall[k][1],wall[k][2],wall[k][3]);
            strip(wall[k][2],wall[k][3],roof[k],roof[(k+1)%4]);
        }
        for(int k=0;k<4;k++) {
            const int q=(k+1)%4;
            face(wall[k][3],wall[q][2],roof[q]);
            strip(wall[k][1],wall[q][0],wall[k][3],wall[q][2]);
        }
        into=4;
        for(int k=0;k<4;k++) {
            const int q=(k+1)%4;
            strip(wall[k][0],wall[k][1],roof[k],roof[q]);
            face(wall[k][1],wall[q][0],roof[q]);
        }
        into=7;
        strip(roof[0],roof[1],roof[3],roof[2]);
        if(!bolt) return;
        // Plate, nut and the stub of the bolt. All of it rusts.
        const float turned=(luck(id*.77f,2)-.5f)*.5f;
        auto drum=[&](int count,float r0,float r1,float y0,float y1,float turn) {
            auto at=[&](int k,float r,float y) {
                const float q=turn+(k+.5f)*XM_2PI/count;
                return S::sum(S::sum(S::sum(n.at,u,cosf(q)*r),v,sinf(q)*r),up,y);
            };
            const P steel{.8f,1,1};
            for(int k=0;k<count;k++) {
                const float q=turn+(k+1)*XM_2PI/count;
                const P out=S::unit(S::sum(S::sum({0,0,0},u,cosf(q)),v,sinf(q)));
                const uint32_t f=vertex(at(k,r0,y0),out,u,steel,{k*.1f,0},{n.along,n.rise});
                vertex(at(k+1,r0,y0),out,u,steel,{k*.1f+.05f,0},{n.along,n.rise});
                vertex(at(k,r1,y1),out,u,steel,{k*.1f,.04f},{n.along,n.rise});
                vertex(at(k+1,r1,y1),out,u,steel,{k*.1f+.05f,.04f},{n.along,n.rise});
                strip(f,f+1,f+2,f+3);
            }
            const uint32_t top=vertex(S::sum(n.at,up,y1),up,u,steel,{.5f,.5f},{n.along,n.rise});
            for(int k=0;k<count;k++) vertex(at(k,r1,y1),up,u,steel,{.5f+.04f*cosf(float(k)),.5f+.04f*sinf(float(k))},{n.along,n.rise});
            for(int k=0;k<count;k++) face(top,top+1+(k+1)%count,top+1+k);
        };
        into=3;
        drum(4,.118f,.114f,top-.02f,top+.016f,turned);
        drum(6,.042f,.038f,top+.010f,top+.052f,turned*3);
        into=1;
        drum(6,.018f,.016f,top+.045f,top+.088f,0);
    }
    // Earth and leaves in a cell: a heap that stopped at the beam below, or the bare bed of the whole cell. a and b are the lower crossings.
    void bed(const Node &a,const Node &b,const Node &c,const Node &d,int id,bool bare) {
        const float full=luck(id*.61f,4);
        if(!bare && full<.45f) return;
        constexpr int cuts=5;
        const int steps=bare?5:3;
        const P foot_=S::sum(b.at,a.at,-1);
        const float wide=sqrtf(S::dot(foot_,foot_));
        const uint32_t first=uint32_t(m.vertex_positions.size());
        for(int k=0;k<=cuts;k++) {
            const float t=.05f+.90f*k/cuts,level=(.35f+.65f*full)*(.75f+.35f*sinf(t*XM_PI))*(.82f+.30f*luck(id*.3f+k,8));
            const P low=S::sum(a.at,S::sum(b.at,a.at,-1),t),high=S::sum(c.at,S::sum(d.at,c.at,-1),t),span=S::sum(high,low,-1);
            const P up=S::unit(S::sum(a.up,S::sum(b.up,a.up,-1),t)),climb=S::unit(span),along=S::unit(S::sum(b.at,a.at,-1));
            const float whole=sqrtf(S::dot(span,span)),reach=.25f+.60f*level;
            for(int j=0;j<steps;j++) {
                // Against the beam, over the heap, and where it runs out: into the slope, or up to the next beam.
                const float way=j==0?.10f:j==1?.10f+reach*.45f:j==2?.12f+reach:.12f+reach+(whole-.22f-reach)*(j-2)*.5f;
                const float hump=j==0?.19f*level:j==1?.115f*level:bare?.045f:-.05f;
                const P at=S::sum(ground(S::sum(low,climb,way)),up,hump+(bare?.030f+.022f*wave(S::sum(low,climb,way),3):0));
                const P normal=S::unit(S::sum(S::sum(up,climb,j<2?.25f:0.f),along,.10f*wave(at,5)));
                vertex(at,normal,along,{0,0,j==0?.55f:1.f},{t*wide/2.4f,way/2.4f},{a.along+(b.along-a.along)*t,a.rise+way});
            }
        }
        auto sheet=[&](unsigned which,std::initializer_list<uint32_t> across,uint32_t step) {
            into=which;
            for(auto k=across.begin();k+1!=across.end();k++) for(uint32_t j=0;j+step<uint32_t(steps);j+=step)
                strip(first+k[0]*steps+j,first+k[0]*steps+j+step,first+k[1]*steps+j,first+k[1]*steps+j+step);
        };
        sheet(3,{0,1,2,3,4,5},1);
        sheet(4,{0,2,5},1);
        sheet(8,{0,5},2);
    }
    // A small fern with a shape of its own: a picture on a card would close to a solid patch at some distance.
    void fern(P root,P up,float size,int id,XMFLOAT2 spot) {
        constexpr int pairs=9;
        const int fronds=6+int(luck(id*.47f,22)*3);
        const float turned=XM_2PI*luck(id*.11f,24);
        for(int f=0;f<fronds;f++) {
            const float q=turned+f*XM_2PI/fronds+.5f*(luck(id+f*.7f,26)-.5f),long_=size*(.72f+.45f*luck(id+f*.3f,28)),lift=1.f+.35f*luck(id+f*.9f,30);
            const P out{cosf(q),0,sinf(q)},side{-out.z,0,out.x};
            // It rises, arches over and hangs. Ferns on a slope grow away from it.
            auto stem=[&](float t) {return S::sum(S::sum(S::sum(root,out,long_*t*(1-.12f*t)),{0,1,0},long_*(lift*t-.82f*t*t)+.02f),up,.34f*long_*t);};
            auto width=[&](float t) {return .235f*long_*powf(std::max(sinf(XM_PI*std::min(1.f,.10f+.90f*t)),0.f),.75f);};
            const float light=.25f+.75f*luck(id+f*.5f,32);
            auto put=[&](P p,P n,float shade) {return vertex(p,n,out,{0,1,std::clamp(shade,0.f,1.f)},{.5f,.5f},spot);};
            auto facing=[&](float t) {
                const P along=S::unit(S::sum(stem(t+.04f),stem(t-.04f),-1));
                P n=S::unit(S::cross(along,side));
                return n.y<0?P{-n.x,-n.y,-n.z}:n;
            };
            into=3;
            for(int k=0;k<pairs;k++) {
                const float t=.20f+.78f*k/(pairs-1.f),half_=.056f*long_*(1.12f-.42f*t);
                const P n=facing(t),low=stem(t-.040f),high=stem(t+.040f),ahead=S::unit(S::sum(high,low,-1));
                for(float e:{-1.f,1.f}) {
                    const P tip=S::sum(S::sum(S::sum(stem(t),side,e*std::max(width(t),.01f)),ahead,half_*1.6f),n,-.14f*width(t));
                    const P lean=S::unit(S::sum(n,side,e*.25f));
                    const uint32_t a=put(S::sum(stem(t),ahead,-half_),lean,light*.45f);
                    put(S::sum(stem(t),ahead,half_),lean,light*.45f); put(tip,lean,light);
                    face(a,a+1,a+2);
                }
            }
            // From far away one narrow blade covers as much as the leaflets do.
            into=4;
            uint32_t before=0;
            for(int k=0;k<4;k++) {
                const float t=.10f+.88f*k/3.f;
                const P n=facing(t);
                const uint32_t a=put(S::sum(stem(t),side,-.55f*width(t)),n,light*.7f);
                put(S::sum(stem(t),side,.55f*width(t)),n,light*.7f);
                if(k) strip(before,before+1,a,a+1);
                before=a;
            }
        }
    }
    // What grows in a cell. Ferns take over where no grass is left.
    void plant(const Node &a,const Node &b,const Node &c,const Node &d,int id,bool bare) {
        const int count=bare?int(luck(id*.43f,6)*4.2f):luck(id*.43f,6)<.20f?1:0;
        for(int k=0;k<count;k++) {
            const float t=.14f+.72f*luck(id*.27f+k,12),way=.18f+.66f*luck(id*.19f+k,14);
            const P low=S::sum(a.at,S::sum(b.at,a.at,-1),t),high=S::sum(c.at,S::sum(d.at,c.at,-1),t);
            fern(ground(S::sum(low,S::sum(high,low,-1),way)),S::unit(S::sum(a.up,d.up,1)),.38f+.36f*luck(id*.83f+k,16),id*4+k,
                {a.along+(b.along-a.along)*t,a.rise+(c.rise-a.rise)*way});
        }
    }
    // Turns what was built since the last call into an object of its own.
    void finish(wi::scene::Scene &s) {
        if(levels[0].empty()) return;
        for(auto &list:levels) {
            auto &part=m.subsets.emplace_back();
            part.materialID=material;
            part.indexOffset=uint32_t(m.indices.size());
            part.indexCount=uint32_t(list.size());
            m.indices.insert(m.indices.end(),list.begin(),list.end());
            list.clear();
        }
        m.subsets_per_lod=1;
        m.SetQuantizedPositionsDisabled(true); m.SetDoubleSided(true);
        // Race::obstacles and Quality::trim know buildings by this name.
        const auto id=s.Entity_CreateMesh("Village sector");
        auto &made=*s.meshes.GetComponent(id);
        made=std::move(m);
        if(!Quality::waits()) made.CreateRenderData();
        auto &o=*s.objects.GetComponent(s.Entity_CreateObject("Village sector"));
        o.meshID=id;
        // Seen along the road such a mesh is as large as its section, some 10 m.
        o.lod_bias=-1.6f;
        o.SetNotVisibleInReflections(true);
        m=Mesh{};
    }
    void build(wi::scene::Scene &s,const std::vector<Column> &run,int seed) {
        auto &bars=S::bars.emplace_back();
        for(auto &column:run) for(auto &n:column) {
            bars.low={std::min(bars.low.x,n.at.x),0,std::min(bars.low.z,n.at.z)};
            bars.high={std::max(bars.high.x,n.at.x),0,std::max(bars.high.z,n.at.z)};
        }
        for(size_t c=0;c<run.size();c++) for(int k=0;k<=rows;k++) {
            if(k==0 && c%chunk==0) {finish(s); base=64*floorf(run[c][0].along/64);}
            if(k<rows) bars.list.push_back({run[c][k].at,run[c][k+1].at});
            if(c+1<run.size()) bars.list.push_back({run[c][k].at,run[c+1][k].at});
            const int id=seed+int(c)*16+k;
            const auto &n=run[c][k];
            const P along=S::unit(S::sum(run[std::min(c+1,run.size()-1)][k].at,run[c?c-1:0][k].at,-1));
            auto bolted=[&](int row) {return (c+row)%2==0 && row>0 && row<rows;};
            knot(n,along,id,bolted(k));
            if(k<rows) beam(n,run[c][k+1],id,bolted(k+1));
            if(c+1<run.size()) {
                beam(n,run[c+1][k],id+7000);
                if(k<rows) {
                    const Node &b=run[c+1][k],&l=run[c][k+1],&r=run[c+1][k+1];
                    // Shaded stretches have lost their grass, sunny ones keep most of it.
                    const bool bare=luck(id*.91f,20)<.46f+.34f*sinf(n.along/19.f+k*.5f);
                    bed(n,b,l,r,id,bare);
                    plant(n,b,l,r,id,bare);
                    if(bare) {
                        const P mid=S::sum(n.at,r.at),away=S::sum(l.at,n.at,-1);
                        const float flat=std::max(hypotf(away.x,away.z),1e-3f);
                        S::floors.push_back({{mid.x*.5f,mid.y*.5f,mid.z*.5f},{away.x/flat,0,away.z/flat},hypotf(b.at.x-n.at.x,b.at.z-n.at.z)*.5f-.12f,flat*.5f-.10f});
                    }
                }
            }
        }
        finish(s);
    }
    void create(wi::scene::Scene &s,const Circuit &route) {
        using Mat=wi::scene::MaterialComponent;
        material=s.Entity_CreateMaterial("Slope frames");
        auto &mat=*s.materials.GetComponent(material);
        Circuit::map(mat,Mat::BASECOLORMAP,"white_plaster_02_Diffuse.jpg");
        Circuit::map(mat,Mat::NORMALMAP,"white_plaster_02_nor_gl.jpg");
        Circuit::map(mat,Mat::SURFACEMAP,"white_plaster_02_arm.jpg");
        mat.SetUseVertexColors(true); mat.SetDoubleSided(true); mat.SetOcclusionEnabled_Primary(true);
        mat.SetRoughness(.97f); mat.SetReflectance(.025f); mat.SetNormalMapStrength(1.6f);
        mat.userdata.x=0x43524942u; // CRIB
        Scenery::shaded.push_back(material);
        const size_t count=route.line.size();
        int seed=0;
        for(float e:{-1.f,1.f}) {
            std::vector<Column> run;
            auto close=[&] {
                // The slope at every crossing, from its neighbours.
                for(size_t c=0;c<run.size();c++) for(int k=0;k<=rows;k++) {
                    const P way=S::sum(run[std::min(c+1,run.size()-1)][k].at,run[c?c-1:0][k].at,-1),climb=S::sum(run[c][std::min(k+1,rows)].at,run[c][std::max(k-1,0)].at,-1);
                    P up=S::unit(S::cross(way,climb));
                    if(up.y<0) up={-up.x,-up.y,-up.z};
                    run[c][k].up=up;
                }
                if(run.size()>1) build(s,run,seed);
                seed+=int(run.size())*16+5;
                run.clear();
            };
            float next=650;
            for(size_t i=0;i<count;i++) {
                if(route.arc[i]<next) continue;
                next=route.arc[i]+stride;
                Column here;
                for(int k=0;k<=rows;k++) {
                    here[k].at=ground(route.at(i,e*(foot+pitch*k),0));
                    here[k].along=route.arc[i];
                    const P &a=here[k].at,&b=here[std::max(k-1,0)].at;
                    here[k].rise=k?here[k-1].rise+sqrtf((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z)):0;
                }
                bool steep=!route.above(i) && !route.above((i+12)%count) && !route.above((i+count-12)%count);
                // Only where the whole strip climbs, and not too far over the road.
                steep=steep && here[2].at.y-here[0].at.y>1.9f && here[rows].at.y-here[2].at.y>2.0f && here[0].at.y-route.line[i].y>-.5f;
                if(steep) run.push_back(here);
                else close();
            }
            close();
        }
    }
};
}
