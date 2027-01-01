#pragma once
#include "WickedEngine.h"
#include "Quality.h"
#include <array>
#include <climits>
#include <fstream>
#include <random>
#include <vector>

namespace alpine {
// Grass and scree drawn as square tiles full of blades or stones. A sheared matrix lays every tile on the
// slope below it, so a few thousand objects cover the ground to the edge of sight. Tools/meadow.py bakes height and cover.
struct Meadow {
    using Point=DirectX::XMFLOAT3;
    using Mesh=wi::scene::MeshComponent;
    using Scene=wi::scene::Scene;
    using ID=wi::ecs::Entity;
    static constexpr int variants=7, plain=4;  // The later ones carry more and more flowers.
    // Every blade has a rank from 0 to 1 and with it its own distances to rise and to sink, so no ring shows on the
    // ground. Game/Wind.hlsli moves the blades. Tiles that need only part of them draw one of these shares.
    static constexpr std::array<float,8> shares{1,.80f,.62f,.47f,.34f,.22f,.13f,.06f};
    static constexpr float unit=1.5f;          // Metres per step in the packed distances.
    struct Slot {
        int x=INT_MIN,z=INT_MIN;
        ID object{};
        bool planted=false;
        int kind=0;
        float tall=0;
        int part=-1;
        DirectX::XMFLOAT4X4 lay{};
    };
    struct Level {
        int cells;              // Tile width in ground samples.
        float inFrom,inTo;      // Blades rise one by one between these distances. Zero means from the start.
        float outFrom,outTo;    // And they sink one by one between these.
        int tufts,blades,segments;
        float width,root;       // Half width of a blade in metres, brightness at its foot.
        float small=0,big=0;    // Stone radii. Zero for grass.
        int reach=0;
        ID material{};
        std::array<std::array<ID,shares.size()>,variants> mesh{};
        std::vector<Slot> slots;
    };
    // Each level takes over from the one before across the same distances. Blades also widen with distance to stay
    // about a pixel wide, so two levels look alike where they mix. Distances are multiples of unit.
    std::vector<Level> levels{
        {1, 0,0, 7.5f,18, 54,9,2,.0080f,.34f},
        {2, 7.5f,18, 18,54, 150,9,2,.0095f,.38f},
        {4, 18,54, 54,150, 170,8,1,.020f,.50f},
        {8, 54,150, 150,330, 200,4,1,.060f,.58f},
        {2, 0,0, 30,99, 30,0,0,0,0, .05f,.24f},
        {4, 0,0, 90,249, 11,0,0,0,0, .22f,.80f}};
    uint32_t across=0;
    float step=0,low=0;
    std::vector<uint16_t> heights;
    std::vector<uint8_t> cover;    // Two samples per height sample in each direction.
    std::vector<ID> spare;
    std::vector<ID> materials;  // Everything that takes mountain and cloud shadows.
    // What the camera sees. Tiles behind it stay away, because the engine uploads every object each frame.
    struct View {Point eye; float yaw,pitch,aspect;};
    View last{{0,-10000,0},0,0,1};
    size_t drawn=0;

    static uint32_t scramble(int x,int z) {
        uint32_t h=uint32_t(x)*0x8da6b343u^uint32_t(z)*0xd8163841u;
        h^=h>>13; h*=0x5bd1e995u;
        return h^h>>15;
    }
    static float ease(float a,float b,float v) {
        float t=std::clamp((v-a)/(b-a),0.f,1.f);
        return t*t*(3-2*t);
    }
    float ground(int x,int z) const {
        x=std::clamp(x,0,int(across)-1); z=std::clamp(z,0,int(across)-1);
        return low+heights[size_t(z)*across+x]/64.f;
    }
    void grow(Mesh &m,const Level &level,uint32_t seed,int flowers,float share) const {
        std::mt19937 rng(seed);
        auto random=[&] {return float(rng()>>8)/16777216.f;};
        const float size=level.cells*step;
        const int side=int(ceilf(sqrtf(float(level.tufts))));
        // The way from the middle of the blade, its rank and the height let Game/Wind.hlsli widen and sink it.
        struct Part {float rank; size_t vertices,indices;};
        std::vector<Part> parts;
        Mesh all;
        auto begin=[&](float rank) {parts.push_back({rank,all.vertex_positions.size(),all.indices.size()});};
        auto vertex=[&](Point p,Point n,Point color,float shade,float sway,float ox=0,float oz=0) {
            float l=sqrtf(n.x*n.x+n.y*n.y+n.z*n.z);
            all.vertex_positions.push_back(p);
            all.vertex_normals.push_back({n.x/l,n.y/l,n.z/l});
            all.vertex_colors.push_back(wi::Color::fromFloat3({color.x*shade,color.y*shade,color.z*shade}).rgba);
            all.vertex_windweights.push_back(uint8_t(std::min(255.f,255*sway)));
            all.vertex_uvset_0.push_back({ox,oz});
            all.vertex_uvset_1.push_back({parts.back().rank,p.y});
        };
        auto face=[&](uint32_t p,uint32_t q,uint32_t r) {all.indices.insert(all.indices.end(),{p,q,r});};
        // One curved strip. Returns its tip.
        auto blade=[&](Point base,float a,float length,float lean,float wide,Point color,float root) {
            float dx=cosf(a),dz=sinf(a),spin=a+1.5708f+.9f*(random()-.5f),cx=cosf(spin),cz=sinf(spin);
            auto k=uint32_t(all.vertex_positions.size());
            auto at=[&](float t,float edge) {
                return Point{base.x+dx*lean*t*t+cx*wide*edge,base.y+length*t*(1-.16f*t)-(t?0.f:.05f),base.z+dz*lean*t*t+cz*wide*edge};
            };
            // Normals mostly point up, so grass takes the same light as the ground around it.
            auto add=[&](float t,float edge,float shade) {
                vertex(at(t,edge),{.30f*dx+.30f*edge*cx,.90f,.30f*dz+.30f*edge*cz},color,shade,t*t*length*.34f,cx*wide*edge,cz*wide*edge);
            };
            add(0,-1,root); add(0,1,root);
            if(level.segments>1) {
                add(.52f,-.8f,.76f); add(.52f,.8f,.76f); add(1,0,1);
                face(k,k+1,k+2); face(k+2,k+1,k+3); face(k+2,k+3,k+4);
            } else {add(1,0,1); face(k,k+1,k+2);}
            return at(1,0);
        };
        for(int i=0;i<level.tufts;i++) {
            // One tuft in each square of a loose grid leaves no bare spots.
            int cell=i*side*side/level.tufts;
            Point base{((cell%side+random())/side-.5f)*size,0,((cell/side+random())/side-.5f)*size};
            float height=.17f+.21f*random()*random()+.10f*random(), turn=6.283f*random(), hue=random();
            for(int j=0;j<level.blades;j++) {
                float a=turn+2.4f*j+.6f*random(), length=height*(.62f+.55f*random()), root=.015f+.125f*random();
                float shade=.90f+.10f*random();
                Point leaf{(.255f+.095f*hue)*shade,.455f*shade,(.080f+.035f*random())*shade};
                if(random()<.07f) leaf={.43f,.38f,.18f};  // Last year's growth.
                begin((j+random())/level.blades);  // Every tuft keeps its first blades longest.
                blade({base.x+cosf(a)*root,0,base.z+sinf(a)*root},a,length,length*(.18f+.62f*random()),level.width*(.75f+.5f*random()),leaf,level.root);
            }
            if(level.segments<2 || random()>.30f) continue;
            // Seed heads stand above the leaves.
            float a=6.283f*random(), length=height*(1.35f+.55f*random());
            begin(random());
            Point straw{.42f,.37f,.19f}, tip=blade(base,a,length,length*(.10f+.25f*random()),level.width*.45f,straw,.35f);
            auto k=uint32_t(all.vertex_positions.size());
            float w=level.width*1.15f, sway=length*.34f, cx=-sinf(a)*w, cz=cosf(a)*w;
            Point up{0,1,0};
            vertex({tip.x,tip.y-.03f,tip.z},up,straw,.8f,sway); vertex({tip.x-cx,tip.y+.012f,tip.z-cz},up,straw,.95f,sway,-cx,-cz);
            vertex({tip.x+cx,tip.y+.012f,tip.z+cz},up,straw,.95f,sway,cx,cz); vertex({tip.x,tip.y+.075f,tip.z},up,straw,1.1f,sway);
            face(k,k+1,k+2); face(k+2,k+1,k+3);
        }
        for(int i=0;i<flowers;i++) {
            static constexpr Point petals[]={{.92f,.90f,.84f},{.95f,.66f,.03f},{.95f,.66f,.03f},{.46f,.29f,.80f}};
            Point base{(random()-.5f)*size,0,(random()-.5f)*size}, color=petals[int(random()*4)&3];
            float a=6.283f*random(), length=.26f+.20f*random();
            begin(.55f*random());
            Point top=blade(base,a,length,length*.2f*random(),level.width*.4f,{.226f,.415f,.09f},.35f);
            float r=level.cells<=2?.017f:level.cells==4?.028f:.060f, tx=.7f*(random()-.5f), tz=.7f*(random()-.5f), sway=length*.34f;
            auto k=uint32_t(all.vertex_positions.size());
            const int corners=level.cells<=2?7:4;
            for(int j=0;j<corners;j++) {
                float b=a+6.283f*j/corners, x=cosf(b)*r, z=sinf(b)*r;
                vertex({top.x+x,top.y+tx*x+tz*z,top.z+z},{-tx,1,-tz},color,j%2?.82f:1,sway,x,z);
            }
            for(int j=2;j<corners;j++) face(k,k+j-1,k+j);
        }
        collect(m,all,parts,share);
    }
    // Copies the parts whose rank lies below the share.
    template<class Parts> static void collect(Mesh &m,const Mesh &all,const Parts &parts,float share) {
        for(size_t i=0;i<parts.size();i++) {
            if(parts[i].rank>=share) continue;
            const size_t from=parts[i].vertices, to=i+1<parts.size()?parts[i+1].vertices:all.vertex_positions.size();
            const size_t first=parts[i].indices, last=i+1<parts.size()?parts[i+1].indices:all.indices.size();
            const auto shift=uint32_t(m.vertex_positions.size()-from);
            auto copy=[&](auto &out,const auto &in) {if(!in.empty()) out.insert(out.end(),in.begin()+from,in.begin()+to);};
            copy(m.vertex_positions,all.vertex_positions); copy(m.vertex_normals,all.vertex_normals); copy(m.vertex_colors,all.vertex_colors);
            copy(m.vertex_windweights,all.vertex_windweights); copy(m.vertex_uvset_0,all.vertex_uvset_0); copy(m.vertex_uvset_1,all.vertex_uvset_1);
            for(size_t k=first;k<last;k++) m.indices.push_back(all.indices[k]+shift);
        }
    }
    // Angular stones, a few large ones among many small ones.
    void strew(Mesh &m,const Level &level,uint32_t seed,float share) const {
        struct Part {float rank; size_t vertices,indices;};
        std::vector<Part> parts;
        Mesh all;
        std::mt19937 rng(seed);
        auto random=[&] {return float(rng()>>8)/16777216.f;};
        const float size=level.cells*step, g=1.618034f;
        static constexpr int faces[20][3]={{0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
            {3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}};
        const Point corners[12]={{-1,g,0},{1,g,0},{-1,-g,0},{1,-g,0},{0,-1,g},{0,1,g},{0,-1,-g},{0,1,-g},{g,0,-1},{g,0,1},{-g,0,-1},{-g,0,1}};
        for(int i=0;i<level.tufts;i++) {
            // Large stones have the lowest rank and stay in sight the longest.
            float size01=1-(i+random())/level.tufts, r=level.small+(level.big-level.small)*powf(size01,3.2f), a=6.283f*random(), c=cosf(a), s=sinf(a);
            float x=(random()-.5f)*size, z=(random()-.5f)*size, flat=.50f+.35f*random(), deep=.62f+.38f*random(), lean=.7f*(random()-.5f);
            float tone=.70f+.30f*random(), u=9*random(), v=9*random();
            parts.push_back({std::min(.999f,1-size01),all.vertex_positions.size(),all.indices.size()});
            Point shape[12];
            for(int k=0;k<12;k++) {
                float bump=r*.5257f*(.72f+.56f*random());
                Point p{corners[k].x*bump,corners[k].y*bump*flat,corners[k].z*bump*deep};
                p.y+=lean*p.x;
                shape[k]={c*p.x-s*p.z,p.y+r*flat*.42f,s*p.x+c*p.z};
            }
            for(auto &f:faces) {
                Point p=shape[f[0]],q=shape[f[1]],w=shape[f[2]];
                Point e{q.x-p.x,q.y-p.y,q.z-p.z},d{w.x-p.x,w.y-p.y,w.z-p.z};
                Point n{e.y*d.z-e.z*d.y,e.z*d.x-e.x*d.z,e.x*d.y-e.y*d.x};
                float l=std::max(1e-7f,sqrtf(n.x*n.x+n.y*n.y+n.z*n.z));
                Point mid{(p.x+q.x+w.x)/3,(p.y+q.y+w.y)/3-r*flat*.42f,(p.z+q.z+w.z)/3};
                bool turned=n.x*mid.x+n.y*mid.y+n.z*mid.z<0;
                if(turned) {l=-l; std::swap(q,w);}
                n={n.x/l,n.y/l,n.z/l};
                if(n.y<-.55f) continue;  // Lies on the ground.
                for(auto &o:{p,q,w}) {
                    all.indices.push_back(uint32_t(all.vertex_positions.size()));
                    all.vertex_positions.push_back({x+o.x,o.y,z+o.z});
                    all.vertex_normals.push_back(n);
                    all.vertex_uvset_1.push_back({parts.back().rank,o.y});
                    all.vertex_uvset_0.push_back({u+(o.x+.6f*o.y)/1.3f,v+(o.z+.6f*o.y)/1.3f});
                    float shade=tone*(.55f+.45f*std::clamp(o.y/(r*flat*.8f),0.f,1.f));
                    all.vertex_colors.push_back(wi::Color::fromFloat3({shade,shade,shade}).rgba);
                }
            }
        }
        collect(m,all,parts,share);
    }
    // A built rectangle: centre, direction across the road, half length along the road and half depth.
    struct Plot {Point at,right; float along,deep;};
    void create(Scene &s,const std::vector<Plot> &built) {
        std::ifstream in(Map::own("Meadow.bin"),std::ios::binary);
        in.exceptions(std::ios::badbit|std::ios::failbit|std::ios::eofbit);
        char tag[4];
        in.read(tag,4);
        in.read(reinterpret_cast<char*>(&across),4);
        in.read(reinterpret_cast<char*>(&step),4);
        in.read(reinterpret_cast<char*>(&low),4);
        if(memcmp(tag,"MDW3",4) || across<256 || across>8192 || !(step>.1f && step<10)) throw std::runtime_error("Invalid meadow");
        heights.resize(size_t(across)*across);
        cover.resize(heights.size()*4);
        in.read(reinterpret_cast<char*>(heights.data()),heights.size()*2);
        in.read(reinterpret_cast<char*>(cover.data()),cover.size());
        for(auto &[p,n,along,deep]:built) {
            float r=along+deep;
            auto cell=[&](float v) {return std::clamp(int(floorf(v*2/step))+int(across),0,int(across)*2-1);};
            for(int z=cell(p.z-r);z<=cell(p.z+r);z++) for(int x=cell(p.x-r);x<=cell(p.x+r);x++) {
                float dx=(x+.5f-across)*step/2-p.x, dz=(z+.5f-across)*step/2-p.z;
                if(fabsf(dx*n.x+dz*n.z)<deep && fabsf(dx*n.z-dz*n.x)<along) cover[size_t(z)*across*2+x]=0;
            }
        }
        // A smaller picture shows the same meadow with fewer and wider blades.
        const auto &q=Quality::made();
        for(size_t k=0;k<4;k++) {
            const float fewer=k==0?q.turfNear:q.turf;
            levels[k].tufts=int(levels[k].tufts*fewer);
            levels[k].width/=fewer;
        }
        // In low quality the second level starts at the camera and the third ends the meadow, for the ground has the colour of the
        // blades. Every tile is an object, so this matters more to the processor than to the graphics card.
        if(Quality::built==Quality::Low) {
            levels={levels[1],levels[2],levels[4],levels[5]};
            levels[0].inFrom=levels[0].inTo=0;
            levels[0].segments=1;
            levels[2].outFrom=15; levels[2].outTo=45;
            levels[3].outFrom=60; levels[3].outTo=150;
        }
        for(size_t k=0;k<levels.size();k++) {
            auto &level=levels[k];
            level.material=level.big>0?stones(s):turf(s);
            materials.push_back(level.material);
            auto &data=s.materials.GetComponent(level.material)->userdata;
            // For Game/Wind.hlsli: 4 blades, 5 stones, the four distances and half the width of a blade.
            data.y=level.big>0?5:4;
            auto pack=[](float d) {return uint32_t(std::min(255.f,roundf(d/unit)));};
            data.z=pack(level.inFrom)|pack(level.inTo)<<8|pack(level.outFrom)<<16|pack(level.outTo)<<24;
            memcpy(&data.w,&level.width,4);
            level.reach=int(ceilf(level.outTo/(level.cells*step)))+1;
            level.slots.resize(size_t(2*level.reach+1)*(2*level.reach+1));
            for(int i=0;i<variants;i++) for(size_t part=0;part<shares.size();part++) {
                level.mesh[i][part]=s.Entity_CreateMesh("Grass tile");
                auto &m=*s.meshes.GetComponent(level.mesh[i][part]);
                const auto seed=uint32_t(9100+k*50+i);
                static constexpr int bunches[]={0,1,4,0,12,0,0,0,40};
                if(level.big>0) strew(m,level,seed,shares[part]);
                else grow(m,level,seed,i<plain?0:(3+4*(i-plain))*bunches[level.cells],shares[part]);
                if(m.indices.empty()) {
                    // Too few stones for a share this small.
                    s.Entity_Remove(level.mesh[i][part]);
                    level.mesh[i][part]=level.mesh[i][part-1];
                    continue;
                }
                m.SetQuantizedPositionsDisabled(true);
                m.subsets.resize(1);
                m.subsets[0].materialID=level.material;
                m.subsets[0].indexCount=uint32_t(m.indices.size());
                m.CreateRenderData();
            }
        }
    }
    static ID turf(Scene &s) {
        ID id=s.Entity_CreateMaterial("Meadow grass");
        auto &mat=*s.materials.GetComponent(id);
        mat.SetBaseColor({.62f,.62f,.62f,1});
        mat.SetUseVertexColors(true);
        mat.SetUseWind(true);
        mat.SetCastShadow(false);
        mat.SetDoubleSided(true);  // The engine turns normals of back faces down. GRAS in SurfacePolicy.hlsli turns them up again.
        mat.SetRoughness(.82f);
        mat.SetReflectance(.018f);
        mat.SetSubsurfaceScatteringColor({.46f,.69f,.23f});
        mat.SetSubsurfaceScatteringAmount(.13f);
        mat.userdata.x=0x47524153u; // GRAS, tinted like the ground in SurfacePolicy.hlsli
        return id;
    }
    static ID stones(Scene &s) {
        ID id=s.Entity_CreateMaterial("Loose stone");
        auto &rock=*s.materials.GetComponent(id);
        auto &tex=rock.textures[wi::scene::MaterialComponent::BASECOLORMAP];
        tex.name="Surfaces/rock_face_03-ColorHeight.png";
        tex.resource=wi::resourcemanager::Load(tex.name);
        if(!tex.resource.IsValid()) throw std::runtime_error("Missing stone texture");
        rock.SetUseVertexColors(true);
        rock.SetUseWind(true);  // Only to sink the stones out of sight.
        rock.SetRoughness(.93f);
        rock.SetReflectance(.02f);
        rock.userdata.x=0x5255424cu; // RUBL, limestone grade in SurfacePolicy.hlsli
        return id;
    }
    // Fits one tile to the ground and shrinks it to the part that may carry grass.
    void plant(Slot &slot,const Level &level) const {
        const int n=level.cells, half=int(across)/2;
        const int left=slot.x*n+half, back=slot.z*n+half;
        slot.planted=false;
        if(left<1 || back<1 || left+n>=int(across) || back+n>=int(across)) return;
        float free=0,thick=0,mx=0,mz=0,xx=0,zz=0;
        for(int j=0;j<2*n;j++) for(int i=0;i<2*n;i++) {
            uint8_t raw=cover[size_t(2*back+j)*across*2+2*left+i];
            float c=(raw&127)/127.f;
            if((raw>127)!=(level.big>0) || c<.1f) continue;
            free++; thick+=c; mx+=i; mz+=j; xx+=i*i; zz+=j*j;
        }
        if(!free) return;
        mx/=free; mz/=free; thick/=free;
        float sx=sqrtf(12*std::max(0.f,xx/free-mx*mx)+1)/(2*n), sz=sqrtf(12*std::max(0.f,zz/free-mz*mz)+1)/(2*n);
        // A wide tile that the ground covers only in part would hang over a road or a wood.
        if(n>=8 && free<4*n*n*.72f*sx*sz) return;
        // Tile centre in height samples from here on.
        mx=mx*.5f-.25f; mz=mz*.5f-.25f;
        // Least squares plane through the samples, or central differences for a single one.
        float mean=0,gx=0,gz=0,spread=0,centre=(n-1)*.5f;
        if(n==1) {
            mean=ground(left,back);
            gx=(ground(left+1,back)-ground(left-1,back))/(2*step);
            gz=(ground(left,back+1)-ground(left,back-1))/(2*step);
        } else {
            for(int j=0;j<n;j++) for(int i=0;i<n;i++) {
                float h=ground(left+i,back+j);
                mean+=h; gx+=h*(i-centre); gz+=h*(j-centre); spread+=(i-centre)*(i-centre);
            }
            mean/=n*n; gx/=spread*step; gz/=spread*step;
        }
        // Domes and hollows: a flat tile would bury its blades in the middle or at the edges and leave rows of bare ground.
        // Three curvatures travel in the unused shear of the upright axis, and Game/Wind.hlsli bends the tile.
        float kx=0,kz=0,kt=0;
        const float vary=step*step*(n*n-1)/12.f;
        if(n>1) {
            float sq=0,cr=0;
            for(int j=0;j<n;j++) for(int i=0;i<n;i++) {
                float h=ground(left+i,back+j),dx=step*(i-centre),dz=step*(j-centre);
                kx+=h*(dx*dx-vary); kz+=h*(dz*dz-vary); kt+=h*dx*dz;
                sq+=(dx*dx-vary)*(dx*dx-vary); cr+=dx*dx*dz*dz;
            }
            kx=n>2?std::clamp(kx/sq,-.06f,.06f):0; kz=n>2?std::clamp(kz/sq,-.06f,.06f):0; kt=std::clamp(kt/cr,-.06f,.06f);
        }
        auto fit=[&](float dx,float dz) {return mean+gx*dx+gz*dz+kx*(dx*dx-vary)+kz*(dz*dz-vary)+kt*dx*dz;};
        float sink=0;
        for(int j=0;j<n;j++) for(int i=0;i<n;i++) sink=std::max(sink,fit(step*(i-centre),step*(j-centre))-ground(left+i,back+j));
        uint32_t luck=scramble(slot.x,slot.z);
        float x=(left+mx+.5f-half)*step, z=(back+mz+.5f-half)*step;
        float patch=.5f+.22f*sinf(x*.071f+z*.043f)+.16f*cosf(z*.113f-x*.052f)+.12f*sinf((x+z)*.31f);
        slot.tall=(.30f+.70f*thick)*(.72f+.56f*patch)*(.93f+.14f*float(luck>>8&255)/255);
        static constexpr float quarter[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
        auto [c,d]=quarter[luck&3];
        float ax=c*sx,az=d*sz,bx=-d*sx,bz=c*sz;
        if(level.big>0) slot.tall=.85f+.3f*float(luck>>8&255)/255;
        float bloom=.5f+.28f*sinf(x*.037f-z*.061f)+.22f*sinf(z*.149f+x*.083f)+.10f*(float(luck>>20&255)/255-.5f);
        slot.kind=level.big>0 ? int(luck>>16)%variants : bloom>.62f && thick>.45f ? plain+std::min(variants-plain-1,int((bloom-.62f)*8)) : int(luck>>16)%plain;
        // The tile may be off centre. Seen from its own middle the same surface has another slope.
        const float ox=step*(mx-centre),oz=step*(mz-centre),sx_=gx+2*kx*ox+kt*oz,sz_=gz+2*kz*oz+kt*ox;
        // The last bits of kz carry the twist.
        const float both=(floorf(kz*16384)+(kt+.0625f)*7.9f)/16384;
        slot.lay={ax,sx_*ax+sz_*az,az,0, kx,1,both,0, bx,sx_*bx+sz_*bz,bz,0, x,fit(ox,oz)-.7f*sink,z,1};
        slot.planted=true;
    }
    void stream(Scene &s,const View &view) {
        const Point eye=view.eye;
        if(fabsf(eye.x-last.eye.x)+fabsf(eye.y-last.eye.y)+fabsf(eye.z-last.eye.z)<.2f && fabsf(view.yaw-last.yaw)<.02f
           && fabsf(view.pitch-last.pitch)<.02f && view.aspect==last.aspect) return;
        last=view;
        // Half the angle the view covers on the ground, from the corners of a 57 degree picture, plus 9 degrees to spare.
        // Looking steeply up or down it covers every direction.
        float half=0;
        for(float side:{-1.f,1.f}) half=std::max(half,atan2f(.543f*view.aspect,cosf(view.pitch)-side*.543f*sinf(view.pitch))+.16f);
        const float ahead_x=sinf(view.yaw), ahead_z=cosf(view.yaw), open=cosf(half), shut=sinf(half);
        auto seen=[&](float dx,float dz,float around) {
            if(half>1.5f || dx*dx+dz*dz<900) return true;
            return fabsf(dx*ahead_z-dz*ahead_x)*open-(dx*ahead_x+dz*ahead_z)*shut<around;
        };
        for(auto &level:levels) {
            const float size=level.cells*step;
            const int span=2*level.reach+1, cx=int(floorf(eye.x/size)), cz=int(floorf(eye.z/size));
            auto wrap=[&](int v) {return (v%span+span)%span;};
            for(int z=cz-level.reach;z<=cz+level.reach;z++) for(int x=cx-level.reach;x<=cx+level.reach;x++) {
                // A tile keeps its slot until it leaves the square around the camera.
                auto &slot=level.slots[size_t(wrap(z))*span+wrap(x)];
                bool fresh=slot.x!=x || slot.z!=z;
                if(fresh) {slot.x=x; slot.z=z; plant(slot,level);}
                int part=-1;
                if(slot.planted) {
                    float dx=slot.lay._41-eye.x,dy=slot.lay._42-eye.y,dz=slot.lay._43-eye.z;
                    float d=sqrtf(dx*dx+dy*dy+dz*dz), around=.75f*size+.3f, needed=seen(dx,dz,around)?share(level,d-around,d+around):0;
                    if(needed>0) for(part=int(shares.size())-1;part>0 && shares[part]<needed;) part--;
                }
                if(part<0) {
                    if(!slot.object) continue;
                    s.objects.GetComponent(slot.object)->SetRenderable(false);
                    spare.push_back(slot.object);
                    slot.object={}; slot.part=-1; drawn--;
                    continue;
                }
                if(!fresh && slot.object && part==slot.part) continue;
                if(!slot.object) {
                    if(spare.empty()) {
                        slot.object=s.Entity_CreateObject("Grass tile");
                        auto &made=*s.objects.GetComponent(slot.object);
                        made.SetNotVisibleInReflections(true);
                        made.cascadeMask=1;
                        if(Quality::built==Quality::Low) made.SetCastShadow(false);
                    } else {slot.object=spare.back(); spare.pop_back();}
                    drawn++; fresh=true;
                }
                slot.part=part;
                auto &object=*s.objects.GetComponent(slot.object);
                object.meshID=level.mesh[slot.kind][part];
                if(!fresh) continue;
                object.draw_distance=level.outTo+20;
                object.SetRenderable(true);
                auto lay=slot.lay;
                lay._22=slot.tall;
                // Shear has no place in translation, rotation and scale, so write the matrix itself.
                auto &transform=*s.transforms.GetComponent(slot.object);
                transform.world=lay;
                transform.SetDirty(false);
            }
        }
    }
    // Largest share of blades that may stand between two distances. Mirrors rtPresence in Game/Wind.hlsli.
    static float share(const Level &level,float from,float to) {
        auto square=[](float v) {v=std::clamp(v,0.f,1.f); return v*v;};
        float part=square((level.outTo-from)/(level.outTo-level.outFrom));
        if(level.inTo>0) part=std::min(part,1-square((level.inTo-to)/(level.inTo-level.inFrom)));
        return part;
    }
    void hide(Scene &s) {
        for(auto &level:levels) for(auto &slot:level.slots) {
            if(slot.object) {s.objects.GetComponent(slot.object)->SetRenderable(false); spare.push_back(slot.object);}
            slot=Slot{};
        }
        drawn=0;
        last.eye.y=-10000;
    }
};
}
