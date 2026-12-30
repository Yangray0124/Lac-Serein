#pragma once
#include "WickedEngine.h"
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
    struct Slot {
        int x=INT_MIN,z=INT_MIN;
        ID object{};
        bool planted=false;
        int kind=0;
        float tall=0,shown=0;
        DirectX::XMFLOAT4X4 lay{};
    };
    struct Level {
        int cells;              // Tile width in ground samples.
        float nearFrom,nearTo;  // Blades rise between these distances. Zero means from the start.
        float farFrom,farTo;    // Blades sink between these distances.
        int tufts,blades,segments;
        float width,root;       // Half width of a blade in metres, brightness at its foot.
        float small=0,big=0;    // Stone radii. Zero for grass.
        int reach=0;
        std::array<ID,variants> mesh{};
        std::vector<Slot> slots;
    };
    // Fine blades close by, on top of coarser ones that carry on where they end.
    std::vector<Level> levels{
        {1, 0, 0, 14,30, 54,9,2,.0080f,.34f},
        {2, 4,14, 44,64, 40,6,2,.0190f,.46f},
        {4, 38,56, 115,165, 50,4,1,.092f,.58f},
        {2, 0, 0, 55,85, 30,0,0,0,0, .05f,.24f},
        {4, 0, 0, 170,230, 11,0,0,0,0, .22f,.80f}};
    uint32_t across=0;
    float step=0,low=0;
    std::vector<uint16_t> heights;
    std::vector<uint8_t> cover;    // Two samples per height sample in each direction.
    std::vector<ID> spare;
    ID material{},stone{};
    Point last{0,-10000,0};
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
    void grow(Mesh &m,const Level &level,uint32_t seed,int flowers) const {
        std::mt19937 rng(seed);
        auto random=[&] {return float(rng()>>8)/16777216.f;};
        const float size=level.cells*step;
        const int side=int(ceilf(sqrtf(float(level.tufts))));
        auto vertex=[&](Point p,Point n,Point color,float shade,float sway) {
            float l=sqrtf(n.x*n.x+n.y*n.y+n.z*n.z);
            m.vertex_positions.push_back(p);
            m.vertex_normals.push_back({n.x/l,n.y/l,n.z/l});
            m.vertex_colors.push_back(wi::Color::fromFloat3({color.x*shade,color.y*shade,color.z*shade}).rgba);
            m.vertex_windweights.push_back(uint8_t(std::min(255.f,255*sway)));
        };
        // Both windings, because the engine turns the normal of a back face down and loses the sun on it.
        auto face=[&](uint32_t p,uint32_t q,uint32_t r) {m.indices.insert(m.indices.end(),{p,q,r,r,q,p});};
        // One curved strip. Returns its tip.
        auto blade=[&](Point base,float a,float length,float lean,float wide,Point color,float root) {
            float dx=cosf(a),dz=sinf(a),spin=a+1.5708f+.9f*(random()-.5f),cx=cosf(spin),cz=sinf(spin);
            auto k=uint32_t(m.vertex_positions.size());
            auto at=[&](float t,float edge) {
                return Point{base.x+dx*lean*t*t+cx*wide*edge,base.y+length*t*(1-.16f*t)-(t?0.f:.05f),base.z+dz*lean*t*t+cz*wide*edge};
            };
            // Normals mostly point up, so grass takes the same light as the ground around it.
            auto add=[&](float t,float edge,float shade) {
                vertex(at(t,edge),{.30f*dx+.30f*edge*cx,.90f,.30f*dz+.30f*edge*cz},color,shade,t*t*length*.34f);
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
                blade({base.x+cosf(a)*root,0,base.z+sinf(a)*root},a,length,length*(.18f+.62f*random()),level.width*(.75f+.5f*random()),leaf,level.root);
            }
            if(level.segments<2 || random()>.30f) continue;
            // Seed heads stand above the leaves.
            float a=6.283f*random(), length=height*(1.35f+.55f*random());
            Point straw{.42f,.37f,.19f}, tip=blade(base,a,length,length*(.10f+.25f*random()),level.width*.45f,straw,.35f);
            auto k=uint32_t(m.vertex_positions.size());
            float w=level.width*1.15f, sway=length*.34f, cx=-sinf(a)*w, cz=cosf(a)*w;
            Point up{0,1,0};
            vertex({tip.x,tip.y-.03f,tip.z},up,straw,.8f,sway); vertex({tip.x-cx,tip.y+.012f,tip.z-cz},up,straw,.95f,sway);
            vertex({tip.x+cx,tip.y+.012f,tip.z+cz},up,straw,.95f,sway); vertex({tip.x,tip.y+.075f,tip.z},up,straw,1.1f,sway);
            face(k,k+1,k+2); face(k+2,k+1,k+3);
        }
        for(int i=0;i<flowers;i++) {
            static constexpr Point petals[]={{.92f,.90f,.84f},{.95f,.66f,.03f},{.95f,.66f,.03f},{.46f,.29f,.80f}};
            Point base{(random()-.5f)*size,0,(random()-.5f)*size}, color=petals[int(random()*4)&3];
            float a=6.283f*random(), length=.26f+.20f*random();
            Point top=blade(base,a,length,length*.2f*random(),level.width*.4f,{.226f,.415f,.09f},.35f);
            float r=level.cells==1?.017f:level.cells==2?.026f:.055f, tx=.7f*(random()-.5f), tz=.7f*(random()-.5f), sway=length*.34f;
            auto k=uint32_t(m.vertex_positions.size());
            const int corners=level.cells==1?7:4;
            for(int j=0;j<corners;j++) {
                float b=a+6.283f*j/corners, x=cosf(b)*r, z=sinf(b)*r;
                vertex({top.x+x,top.y+tx*x+tz*z,top.z+z},{-tx,1,-tz},color,j%2?.82f:1,sway);
            }
            for(int j=2;j<corners;j++) face(k,k+j-1,k+j);
        }
    }
    // Angular stones, a few large ones among many small ones.
    void strew(Mesh &m,const Level &level,uint32_t seed) const {
        std::mt19937 rng(seed);
        auto random=[&] {return float(rng()>>8)/16777216.f;};
        const float size=level.cells*step, g=1.618034f;
        static constexpr int faces[20][3]={{0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},
            {3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}};
        const Point corners[12]={{-1,g,0},{1,g,0},{-1,-g,0},{1,-g,0},{0,-1,g},{0,1,g},{0,-1,-g},{0,1,-g},{g,0,-1},{g,0,1},{-g,0,-1},{-g,0,1}};
        for(int i=0;i<level.tufts;i++) {
            float r=level.small+(level.big-level.small)*powf(random(),3.2f), a=6.283f*random(), c=cosf(a), s=sinf(a);
            float x=(random()-.5f)*size, z=(random()-.5f)*size, flat=.50f+.35f*random(), deep=.62f+.38f*random(), lean=.7f*(random()-.5f);
            float tone=.70f+.30f*random(), u=9*random(), v=9*random();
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
                    m.indices.push_back(uint32_t(m.vertex_positions.size()));
                    m.vertex_positions.push_back({x+o.x,o.y,z+o.z});
                    m.vertex_normals.push_back(n);
                    m.vertex_uvset_0.push_back({u+(o.x+.6f*o.y)/1.3f,v+(o.z+.6f*o.y)/1.3f});
                    float shade=tone*(.55f+.45f*std::clamp(o.y/(r*flat*.8f),0.f,1.f));
                    m.vertex_colors.push_back(wi::Color::fromFloat3({shade,shade,shade}).rgba);
                }
            }
        }
    }
    // A built rectangle: centre, direction across the road, half length along the road and half depth.
    struct Plot {Point at,right; float along,deep;};
    void create(Scene &s,const std::vector<Plot> &built) {
        std::ifstream in("Serein/Meadow.bin",std::ios::binary);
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
        material=s.Entity_CreateMaterial("Meadow grass");
        auto &mat=*s.materials.GetComponent(material);
        mat.SetBaseColor({.62f,.62f,.62f,1});
        mat.SetUseVertexColors(true);
        mat.SetUseWind(true);
        mat.SetCastShadow(false);
        mat.SetRoughness(.82f);
        mat.SetReflectance(.018f);
        mat.SetSubsurfaceScatteringColor({.46f,.69f,.23f});
        mat.SetSubsurfaceScatteringAmount(.13f);
        mat.userdata.x=0x47524153u; // GRAS, tinted like the ground in SurfacePolicy.hlsli
        stone=s.Entity_CreateMaterial("Loose stone");
        auto &rock=*s.materials.GetComponent(stone);
        auto &tex=rock.textures[wi::scene::MaterialComponent::BASECOLORMAP];
        tex.name="Surfaces/rock_face_03-ColorHeight.png";
        tex.resource=wi::resourcemanager::Load(tex.name);
        if(!tex.resource.IsValid()) throw std::runtime_error("Missing stone texture");
        rock.SetUseVertexColors(true);
        rock.SetRoughness(.93f);
        rock.SetReflectance(.02f);
        rock.userdata.x=0x5255424cu; // RUBL, limestone grade in SurfacePolicy.hlsli
        // Performance mode renders fewer pixels, so fewer and wider blades give the same picture.
        if(wi::arguments::HasArgument("upscale")) for(size_t k=0;k<3;k++) {
            const float fewer=k==0?.82f:k==1?.66f:.60f;
            levels[k].tufts=int(levels[k].tufts*fewer);
            levels[k].width/=fewer;
        }
        for(size_t k=0;k<levels.size();k++) {
            auto &level=levels[k];
            level.reach=int(ceilf(level.farTo/(level.cells*step)))+1;
            level.slots.resize(size_t(2*level.reach+1)*(2*level.reach+1));
            for(int i=0;i<variants;i++) {
                level.mesh[i]=s.Entity_CreateMesh("Grass tile");
                auto &m=*s.meshes.GetComponent(level.mesh[i]);
                if(level.big>0) strew(m,level,uint32_t(9100+k*50+i));
                else grow(m,level,uint32_t(9100+k*50+i),i<plain?0:(3+4*(i-plain))*level.cells*(level.cells==4?3:level.cells));
                m.SetQuantizedPositionsDisabled(true);
                m.subsets.resize(1);
                m.subsets[0].materialID=level.big>0?stone:material;
                m.subsets[0].indexCount=uint32_t(m.indices.size());
                m.CreateRenderData();
            }
        }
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
        float sink=0;
        for(int j=0;j<n;j++) for(int i=0;i<n;i++)
            sink=std::max(sink,mean+gx*step*(i-centre)+gz*step*(j-centre)-ground(left+i,back+j));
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
        slot.lay={ax,gx*ax+gz*az,az,0, 0,1,0,0, bx,gx*bx+gz*bz,bz,0,
                  x,mean+gx*step*(mx-centre)+gz*step*(mz-centre)-.7f*sink,z,1};
        slot.planted=true;
    }
    void stream(Scene &s,Point eye) {
        if(fabsf(eye.x-last.x)+fabsf(eye.y-last.y)+fabsf(eye.z-last.z)<.2f) return;
        last=eye;
        for(auto &level:levels) {
            const float size=level.cells*step;
            const int span=2*level.reach+1, cx=int(floorf(eye.x/size)), cz=int(floorf(eye.z/size));
            auto wrap=[&](int v) {return (v%span+span)%span;};
            for(int z=cz-level.reach;z<=cz+level.reach;z++) for(int x=cx-level.reach;x<=cx+level.reach;x++) {
                // A tile keeps its slot until it leaves the square around the camera.
                auto &slot=level.slots[size_t(wrap(z))*span+wrap(x)];
                bool fresh=slot.x!=x || slot.z!=z;
                if(fresh) {slot.x=x; slot.z=z; plant(slot,level);}
                float shown=0;
                if(slot.planted) {
                    float dx=slot.lay._41-eye.x,dy=slot.lay._42-eye.y,dz=slot.lay._43-eye.z;
                    float d=sqrtf(dx*dx+dy*dy+dz*dz);
                    shown=1-ease(level.farFrom,level.farTo,d);
                    if(level.nearTo>0) shown*=ease(level.nearFrom,level.nearTo,d);
                }
                if(shown<.03f) {
                    if(!slot.object) continue;
                    s.objects.GetComponent(slot.object)->SetRenderable(false);
                    spare.push_back(slot.object);
                    slot.object={}; slot.shown=0; drawn--;
                    continue;
                }
                if(!fresh && slot.object && fabsf(shown-slot.shown)<.02f && (shown<1 || slot.shown==1)) continue;
                if(!slot.object) {
                    if(spare.empty()) {
                        slot.object=s.Entity_CreateObject("Grass tile");
                        auto &made=*s.objects.GetComponent(slot.object);
                        made.SetNotVisibleInReflections(true);
                        made.cascadeMask=1;
                    } else {slot.object=spare.back(); spare.pop_back();}
                    drawn++; fresh=true;
                }
                if(fresh) {
                    auto &object=*s.objects.GetComponent(slot.object);
                    object.meshID=level.mesh[slot.kind];
                    object.draw_distance=level.farTo+20;
                    object.SetRenderable(true);
                }
                slot.shown=shown;
                auto lay=slot.lay;
                lay._22=slot.tall*shown;
                // Shear has no place in translation, rotation and scale, so write the matrix itself.
                auto &transform=*s.transforms.GetComponent(slot.object);
                transform.world=lay;
                transform.SetDirty(false);
            }
        }
    }
    void hide(Scene &s) {
        for(auto &level:levels) for(auto &slot:level.slots) {
            if(slot.object) {s.objects.GetComponent(slot.object)->SetRenderable(false); spare.push_back(slot.object);}
            slot=Slot{};
        }
        drawn=0;
        last={0,-10000,0};
    }
};
}
