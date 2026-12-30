#pragma once
#include "WickedEngine.h"
#include "Circuit.h"
#include <fstream>
#include <map>
#include <random>
#include <vector>

namespace alpine {
struct Vegetation {
    using Point = DirectX::XMFLOAT3;
    using Mesh = wi::scene::MeshComponent;
    using Scene = wi::scene::Scene;
    using ID = wi::ecs::Entity;
    using Cell = std::pair<int,int>;
    struct Slot { Cell cell; ID object; bool active; std::vector<ID> instances; ID mirror{}; };
    ID barkMat{}, pineMat{}, firBark{}, firNeedles{};
    std::vector<ID> shaded;
    static constexpr float groveSize=72.f;
    ID prototypes[32]{};
    struct TileSet {
        std::vector<Slot> slots;
        ID material{};
    } branches;
    ID blades[32]{};
    std::map<Cell,std::vector<Point>> cache;
    std::vector<ID> grassPool;

    Point lastEye{0,-10000,0};
    struct Grove { std::vector<Point> points; ID object{}, coarse{}, mass{}; };
    std::map<Cell,Grove> forest;
    std::vector<ID> objects;
    std::ifstream grass;
    std::vector<uint32_t> offsets;
    std::vector<float> tops;
    std::streamoff dataStart{};
    std::mt19937 rng;
    float random() { return float(rng() >> 8) / 16777216.f; }
    static Cell cellOf(Point p,float span) {
        return {int(floorf(p.x/span)),int(floorf(p.z/span))};
    }
    static uint32_t vertex(Mesh &m,Point pos,Point normal,Point color,float shade,float wind) {
        uint32_t k=uint32_t(m.vertex_positions.size());
        m.vertex_positions.push_back(pos);
        m.vertex_normals.push_back(normal);
        m.vertex_colors.push_back(wi::Color::fromFloat3({color.x*shade,color.y*shade,color.z*shade}).rgba);
        m.vertex_windweights.push_back(uint8_t(255*wind));
        return k;
    }
    void tuft(Mesh &m,Point p) {
        float h=.14f+.34f*random(), phase=6.283f*random();
        float dry=std::clamp(.36f+.22f*sinf(p.x*.15f+p.z*.24f)+.35f*random(),0.f,1.f);
        Point leaf{.69f+.31f*dry,.96f-.18f*dry,.83f-.43f*dry};
        for(int i=0;i<12;i++) {
            float a=phase+i*2.4f, x=cosf(a), z=sinf(a);
            float length=h*(.65f+.65f*random()), bend=length*(.12f+.64f*random());
            float r=.105f*random(), width=.025f+.022f*random();
            Point normal{.48f*x,.877f,.48f*z};
            float band=float(i%4);
            auto blade=[&](float t,float side,float shade) {
                float b=r+bend*t*t, w=side*width;
                m.vertex_uvset_0.push_back({(band+.5f+.49f*side)*.25f,.988f-.976f*t});
                m.vertex_tangents.push_back({-z,0,x,1});
                return vertex(m,{p.x+b*x-w*z,p.y-.055f+length*t,p.z+b*z+w*x},
                              normal,leaf,shade,t*t*length*.27f);
            };
            auto k=blade(0,-1,.36f);
            blade(0,1,.36f);
            blade(.56f,-1,.88f);
            blade(.56f,1,.88f);
            blade(1,-1,1.12f);
            blade(1,1,1.12f);
            m.indices.insert(m.indices.end(),{k,k+1,k+2,k+2,k+1,k+3,k+2,k+3,k+4,k+4,k+3,k+5});
        }
    }
    static unsigned variant(Point p) {
        return (uint32_t((p.x+2600)*1031)^uint32_t((p.z+2600)*7919)) % 32;
    }
    static float treeHeight(unsigned shape) {
        if(shape%8==0) return 3.7f+.21f*shape;
        if(shape%8==1) return 21.f+.25f*shape;
        return 8.5f+float((shape*71+9)%101)*.105f;
    }
    void fir(Mesh &m,unsigned shape) {
        rng.seed(3547+shape);
        const bool silver=(shape%3)!=0;
        const float h=treeHeight(shape), width=h*(.138f+.055f*random());
        const float phase=random()*6.283f, hue=random();
        const float lean=.012f*h*cosf(phase);
        auto axis=[&](float t) { return Point{lean*t*t,h*t,.014f*h*t*t*sinf(phase)}; };
        auto wood=[&](Point p,Point n,float u,float v,float sway) {
            m.vertex_uvset_0.push_back({u,v});
            m.vertex_tangents.push_back({-n.z,0,n.x,1});
            vertex(m,p,n,{.94f,.87f,.76f},.94f,sway);
        };
        // Flared root, irregular trunk rings and taper. Bark repeats in metres.
        constexpr int sides=10;
        float trunkRadius=h*.014f;
        for(float t:{-.055f,.025f,.21f,.52f,.8f,1.f}) {
            auto k=uint32_t(m.vertex_positions.size());
            Point center=axis(t);
            for(int i=0;i<=sides;i++) {
                float a=phase+6.283185f*i/sides,x=cosf(a),z=sinf(a);
                float r=trunkRadius*(1-.96f*t)*(t<0?1.66f:1.f)*(1+.093f*sinf(5*a));
                wood({center.x+r*x,center.y,center.z+r*z},{x,0,z},float(i)/sides,-t*h/1.2f,.4f*t*t);
                if(k && i<sides) {
                    auto j=k+i,l=j-sides-1;
                    m.indices.insert(m.indices.end(),{l,j,l+1,l+1,j,j+1});
                }
            }
        }
        // Buttress roots taper into the ground around mature trunks.
        if(h>12) for(int j=0;j<5;j++) {
            float a=phase+1.256637f*j, x=cosf(a),z=sinf(a);
            auto k=uint32_t(m.vertex_positions.size());
            float r=trunkRadius;
            wood({r*x-.61f*r*z,-.08f,r*z+.61f*r*x},{x,.1f,z},0,0,0);
            wood({r*x+.61f*r*z,-.08f,r*z-.61f*r*x},{x,.1f,z},.2f,0,0);
            wood({.7f*r*x,3.6f*r,.7f*r*z},{x,.25f,z},.1f,1,0);
            wood({4.7f*r*x,-.21f,4.7f*r*z},{x,.57f,z},.22f,1,0);
            m.indices.insert(m.indices.end(),{k,k+2,k+3,k+3,k+2,k+1});
        }
        struct Bough { float t,a,length,drop; };
        std::vector<Bough> boughs;
        // Physical branch tubes carry tapered sub-sprays instead of a single flat fan.
        int branchCount=wi::arguments::HasArgument("upscale")?45:55;
        for(int i=0;i<branchCount;i++) {
            float f=float(i)/branchCount,t=.155f+.82f*f+random()*.011f;
            float a=phase+2.39996f*i+.35f*random(),x=cosf(a),z=sinf(a);
            float len=width*(1-.78f*f)*(.76f+.42f*random());
            float drop=.32f-.52f*f+.09f*random();
            boughs.push_back({t,a,len,drop});
            auto base=axis(t);
            uint32_t k=uint32_t(m.vertex_positions.size());
            for(float u:{0.f,.77f}) for(int j=0;j<=3;j++) {
                float b=j*2.0943951f, r=(1-u)*(.012f+.015f*len);
                Point n{-z*cosf(b),sinf(b),x*cosf(b)};
                Point p{base.x+x*u*len+n.x*r,base.y-drop*u*len+n.y*r,base.z+z*u*len+n.z*r};
                m.vertex_uvset_0.push_back({u*len,.1f*j});
                m.vertex_tangents.push_back({x,0,z,1});
                vertex(m,p,n,{.67f,.56f,.42f},.87f,.4f*t*t+.11f*u);
            }
            for(unsigned j=k;j<k+3;j++) m.indices.insert(m.indices.end(),{j,j+1,j+4,j+4,j+1,j+5});
        }
        m.subsets.resize(2);
        m.subsets[0].materialID=silver?firBark:barkMat;
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        m.subsets[1].indexOffset=m.subsets[0].indexCount;
        m.subsets[1].materialID=silver?firNeedles:pineMat;
        for(auto [t,a,len,drop]:boughs) {
            auto base=axis(t);
            for(int j=-2;j<=2;j++) {
                float start=j==0?.24f:abs(j)==1?.03f:.33f;
                float tilt=(j<0?-1.f:1.f)*(j==0?0.f:.59f+random()*.31f);
                float reach=len*(j==0?.89f:abs(j)==1?.76f:.57f);
                float bank=(j==0?1.12f:random()*1.48f-.74f);
                float dx=cosf(a+tilt),dz=sinf(a+tilt), shade=.6f+.25f*t+random()*.19f;
                uint32_t k=uint32_t(m.vertex_positions.size());
                for(float u:{0.f,.46f,1.f}) for(float side:{-1.f,1.f}) {
                    float w=reach*(silver?.55f:.57f)*side;
                    float rise=reach*u*(.4f*u-.36f-drop);
                    Point pos{base.x+cosf(a)*start*len+dx*u*reach-dz*w*cosf(bank),
                              base.y-drop*start*len+rise+w*sinf(bank),
                              base.z+sinf(a)*start*len+dz*u*reach+dx*w*cosf(bank)};
                    m.vertex_uvset_0.push_back({.5f+.494f*side,.99f-.98f*u});
                    m.vertex_tangents.push_back({-dz*cosf(bank),sinf(bank),dx*cosf(bank),1});
                    vertex(m,pos,{.8f*dx,.6f,.8f*dz},{.86f+.13f*hue,1,.91f},
                           shade*(.66f+.34f*u),.4f*t*t+.11f*start+.17f*u);
                }
                m.indices.insert(m.indices.end(),{k,k+1,k+2,k+2,k+1,k+3,k+2,k+3,k+4,k+4,k+3,k+5});
            }
        }
    }
    static void maps(Scene &s,ID id,const std::string &stem,bool cutout) {
        using Mat=wi::scene::MaterialComponent;
        auto &mat=*s.materials.GetComponent(id);
        for(auto slot:{Mat::BASECOLORMAP,Mat::NORMALMAP}) {
            auto &tex=mat.textures[slot];
            tex.name="Vegetation/"+stem+(slot==Mat::NORMALMAP?"Normal.png":".png");
            tex.resource=wi::resourcemanager::Load(tex.name);
            if(!tex.resource.IsValid() || !tex.resource.GetTexture().IsValid())
                throw std::runtime_error("Missing vegetation map: "+tex.name);
        }
        if(cutout) mat.SetAlphaRef(.72f);
        mat.SetNormalMapStrength(cutout?.44f:.85f);
        mat.SetDirty();
    }
    static ID material(Scene &s,bool tree) {
        ID id=s.Entity_CreateMaterial(tree?"Silver fir":"Meadow");
        auto &mat=*s.materials.GetComponent(id);
        mat.SetUseVertexColors(true);
        mat.SetUseWind(true);
        mat.SetDoubleSided(true);
        mat.SetCastShadow(tree);
        mat.SetRoughness(tree?.86f:.77f);
        mat.SetSubsurfaceScatteringColor({.46f,.69f,.23f});
        mat.SetSubsurfaceScatteringAmount(tree?.09f:.12f);
        return id;
    }
    static void upload(Mesh &m,ID mat,bool cards=false) {
        m.SetQuantizedPositionsDisabled(true);
        if(m.indices.empty() || m.indices.size()%3 ||
           *std::max_element(m.indices.begin(),m.indices.end())>=m.vertex_positions.size())
            throw std::runtime_error("Invalid vegetation indices");
        m.SetDoubleSided(!cards);
        m.SetDoubleSidedShadow(true);
        if(m.subsets.size()==2) {
            m.subsets[1].indexCount=uint32_t(m.indices.size())-m.subsets[1].indexOffset;
        } else {
            m.subsets.resize(1);
            m.subsets[0].materialID=mat;
            m.subsets[0].indexCount=uint32_t(m.indices.size());
        }
        if(m.vertex_positions.size()!=m.vertex_uvset_0.size() && !m.vertex_uvset_0.empty())
            throw std::runtime_error("Invalid foliage UV count");
        m.CreateRenderData();
    }
    ID object(Scene &s,ID id,bool tree) {
        ID e=s.Entity_CreateObject(tree?"Fir grove":"Grass patch");
        auto &obj=*s.objects.GetComponent(e);
        obj.meshID=id;
        obj.draw_distance=tree?1650.f:54.f;
        // Lake reflections use the light distant cards. Modelled trees and tufts stay out of them,
        // and out of the farthest shadow cascade, which starts behind the last modelled tree.
        obj.cascadeMask=1;
        if(tree) objects.push_back(e);
        return e;
    }
    std::vector<std::pair<Point,float>> sites;
    bool occupied(Point p) const {
        for(auto &[c,r]:sites) if(abs(p.x-c.x)<r && abs(p.z-c.z)<r) return true;
        return false;
    }
    std::vector<ID> meadowTiles;
    void biome(Scene &s,const char *name,int layer,float span,float range,ID mat) {
        std::ifstream in(std::string("Serein/")+name+".bin",std::ios::binary|std::ios::ate);
        in.exceptions(std::ios::failbit|std::ios::badbit);
        auto size=std::streamoff(in.tellg());
        if(size<=0 || size%sizeof(Point) || size>12000000) throw std::runtime_error(name);
        std::vector<Point> roots(size/sizeof(Point));
        in.seekg(0);
        in.read(reinterpret_cast<char*>(roots.data()),size);
        std::map<Cell,std::vector<Point>> cells;
        if(layer==2) {
            for(auto p:roots) forest[cellOf(p,span)].points.push_back(p);
            for(auto &[key,g]:forest) cells[key]=g.points;
        } else for(auto p:roots) if(!occupied(p)) cells[cellOf(p,span)].push_back(p);
        rng.seed(3425+layer);
        for(auto &[cell,points]:cells) {
            ID mesh=s.Entity_CreateMesh(name);
            auto &m=*s.meshes.GetComponent(mesh);
            for(auto p:points) {
                float patch=.5f+.25f*sinf(p.x*.18f)+.25f*cosf(p.z*.23f);
                float h=layer==0?.24f+.31f*random()+.13f*patch:
                        layer==1?.69f+random()*1.32f:layer==2?treeHeight(variant(p)):4.f+random()*6;
                float width=layer==0?.96f+.53f*random():layer==1?h*1.53f:layer==2?h*(.47f+.105f*patch):h*.91f;
                float angle=random()*6.283f;
                int band=layer==0?(patch>.68f?1+int(random()*3):0):
                         layer==1?6:layer==2?4+int(variant(p)%3!=0):7;
                float shade=.76f+random()*.23f;
                Point color{shade,shade*(.88f+.12f*patch),shade*(.72f+.27f*patch)};
                // Match shaded needles rather than applying the warm meadow tint.
                if(layer==2) color={shade*.70f,shade*.83f,shade*.80f};
                if(layer==3) {
                    // Hexagonal trunk under an asymmetric crown. Sample the fir atlas trunk.
                    uint32_t start=uint32_t(m.vertex_positions.size());
                    for(unsigned j=0;j<7;j++) {
                        float a=angle+j*1.047198f, x=cosf(a), z=sinf(a);
                        for(int t:{0,1}) {
                            float r=h*(t?.009f:.021f);
                            vertex(m,{p.x+r*x,p.y+(t?h*.6f:-.52f),p.z+r*z},{x,0,z},color,1,0);
                            m.vertex_tangents.push_back({-z,0,x,1});
                            m.vertex_uvset_0.push_back({.125f,.983f});
                        }
                        auto k=start+2*j;
                        if(j<6) m.indices.insert(m.indices.end(),{k,k+1,k+2,k+2,k+1,k+3});
                    }
                }
                int planes=layer==3?7:layer==0 || layer==2?2:3;
                for(int j=0;j<planes;j++) {
                    if(layer==2) band=(variant(p)%3!=0?4:0)+2*int(variant(p)%2)+j;
                    float a=angle+j*(layer==3?2.4f:3.141593f/planes);
                    float dx=cosf(a),dz=sinf(a);
                    uint32_t k=uint32_t(m.vertex_positions.size());
                    for(int t=0;t<=1;t++) for(float side:{-1.f,1.f}) {
                        float r=side*width*.5f*(layer==3?.66f:1.f);
                        float depth=layer==0?.07f:layer==1?.23f:.54f;
                        float y=p.y+t*h-depth;
                        float offset=0;
                        if(layer==3) {
                            offset=h*(j==0?0.f:.147f);
                            y=p.y+h*((j==0?.51f:.32f+.066f*sinf(a))+.58f*t+.048f*side);
                            offset+=h*(t-.5f)*.19f;
                        }
                        vertex(m,{p.x+r*dx-offset*dz,y,p.z+r*dz+offset*dx},{side*dx*.33f,.944f,side*dz*.33f},color,
                               t?1.f:.67f,t?(layer==0?.12f:layer==1?.23f:.52f):0);
                        m.vertex_tangents.push_back({-dz,0,dx,1});
                        m.vertex_uvset_0.push_back({(band%4+.5f+side*.496f)*.25f,(band/4+.996f-.992f*t)*.5f});
                    }
                    // Cull by winding so both views keep the upward canopy normal.
                    m.indices.insert(m.indices.end(),{k,k+1,k+2,k+2,k+1,k+3,k+2,k+1,k,k+3,k+1,k+2});
                }
            }
            upload(m,mat,true);
            ID e=object(s,mesh,layer>=2);
            s.objects.GetComponent(e)->draw_distance=range;
            if(layer==2) {
                forest.at(cell).object=e; forest.at(cell).coarse=mesh;
                // Far groves use fewer, broader and lower crowns that overlap into one mass.
                ID far_=s.Entity_CreateMesh("Canopy");
                auto &mass=*s.meshes.GetComponent(far_);
                for(size_t i=0;i<points.size();i+=points.size()>5?2:1) {
                    auto p=points[i];
                    float h=treeHeight(variant(p))*.40f+7.2f, width=h*.92f, angle=random()*3.14f, shade=.70f+.12f*random();
                    int view=(variant(p)%3!=0?4:0)+2*int(variant(p)%2);
                    for(int j=0;j<2;j++) {
                        float a=angle+j*1.570796f,dx=cosf(a),dz=sinf(a);
                        uint32_t k=uint32_t(mass.vertex_positions.size());
                        int tile=view+j;
                        for(int t=0;t<=1;t++) for(float side:{-1.f,1.f}) {
                            float r=side*width*.5f;
                            vertex(mass,{p.x+r*dx,p.y+t*h-1.6f,p.z+r*dz},{side*dx*.2f,.97f,side*dz*.2f},
                                   {shade*.70f,shade*.83f,shade*.80f},t?1.f:.80f,0);
                            mass.vertex_tangents.push_back({-dz,0,dx,1});
                            mass.vertex_uvset_0.push_back({(tile%4+.5f+side*.496f)*.25f,(tile/4+.996f-.992f*t)*.5f});
                        }
                        mass.indices.insert(mass.indices.end(),{k,k+1,k+2,k+2,k+1,k+3,k+2,k+1,k,k+3,k+1,k+2});
                    }
                }
                upload(mass,mat,true);
                forest.at(cell).mass=far_;
            }
            if(layer<2) {
                meadowTiles.push_back(e);
                s.objects.GetComponent(e)->SetNotVisibleInReflections(true);
            }
        }
    }
    void create(Scene &s,const Circuit &road) {
        for(float d:{900.f,8970.f}) {
            size_t i=std::lower_bound(road.arc.begin(),road.arc.end(),d)-road.arc.begin();
            sites.push_back({road.at(i,16.27f,0),25.f});
        }
        for(float d:{535.f,2170.f,4495.f,6920.f,8370.f,980.f,2405.f,6130.f,7735.f,9130.f}) {
            size_t i=std::lower_bound(road.arc.begin(),road.arc.end(),d)-road.arc.begin();
            bool stop=d==535 || d==2170 || d==4495 || d==6920 || d==8370;
            sites.push_back({road.at(i,stop?9.6f:-10.65f,0),stop?4.1f:9.f});
        }
        for(size_t i=0;i<road.line.size();i+=4) if(road.arc[i]>3835 && road.arc[i]<4075)
            sites.push_back({road.at(i,0,0),10.f});
        static_assert(sizeof(Point)==12);
        grass.exceptions(std::ios::badbit|std::ios::failbit);
        grass.open("Serein/Grass.bin",std::ios::binary);
        char tag[4];
        grass.read(tag,4);
        offsets.resize(320*320+1);
        grass.read(reinterpret_cast<char*>(offsets.data()),offsets.size()*4);
        tops.resize(offsets.size()-1);
        grass.read(reinterpret_cast<char*>(tops.data()),tops.size()*4);
        dataStart=grass.tellg();
        grass.seekg(0,std::ios::end);
        if(memcmp(tag,"GRS3",4) || offsets.front()!=0 || !std::is_sorted(offsets.begin(),offsets.end())
           || grass.tellg()!=dataStart+std::streamoff(sizeof(Point)*offsets.back()))
            throw std::runtime_error("Invalid meadow index");
        std::ifstream input("Serein/Fir.bin",std::ios::binary|std::ios::ate);
        input.exceptions(std::ios::badbit|std::ios::failbit);
        auto size=std::streamoff(input.tellg());
        if(size<=0 || size%sizeof(Point) || size>46000*sizeof(Point)) throw std::runtime_error("Invalid forest");
        input.seekg(0);
        for(std::streamoff i=0;i<size;i+=sizeof(Point)) {
            Point p;
            input.read(reinterpret_cast<char*>(&p),sizeof p);
            if(!occupied(p)) forest[cellOf(p,groveSize)].points.push_back(p);
        }
        ID atlas=material(s,false);
        auto &fol=*s.materials.GetComponent(atlas);
        auto &tex=fol.textures[wi::scene::MaterialComponent::BASECOLORMAP];
        tex.name="Vegetation/Biome.png";
        tex.resource=wi::resourcemanager::Load(tex.name);
        if(!tex.resource.IsValid()) throw std::runtime_error("Missing plant atlas");
        fol.SetAlphaRef(.61f);
        fol.SetDoubleSided(false);
        // Don't let the meadow's transmission light up entire trees.
        ID canopy=material(s,true);
        shaded={atlas,canopy};
        auto &crowns=*s.materials.GetComponent(canopy);
        auto &treeAtlas=crowns.textures[wi::scene::MaterialComponent::BASECOLORMAP];
        treeAtlas.name="Vegetation/Conifers.png";
        treeAtlas.resource=wi::resourcemanager::Load(treeAtlas.name);
        if(!treeAtlas.resource.IsValid()) throw std::runtime_error("Missing conifer views");
        crowns.SetCastShadow(false);
        crowns.SetDoubleSided(false);
        crowns.SetAlphaRef(.61f);
        crowns.SetReflectance(.008f);
        crowns.userdata.x=0x54524545;
        biome(s,"Forest",2,groveSize,4200,canopy);
        biome(s,"Orchard",3,175,1500,atlas);
        biome(s,"Brush",1,110,375,atlas);
        biome(s,"Verge",0,72,142,atlas);
        branches.material=material(s,true);
        ID grassMat=material(s,false);
        barkMat=material(s,true);
        pineMat=material(s,true);
        firBark=material(s,true);
        firNeedles=material(s,true);
        maps(s,firNeedles,"Fir",true);
        using Mat=wi::scene::MaterialComponent;
        auto &bark=*s.materials.GetComponent(firBark);
        Circuit::map(bark,Mat::BASECOLORMAP,"fir_tree_01_bark_diff.jpg");
        Circuit::map(bark,Mat::NORMALMAP,"fir_tree_01_bark_nor_gl.jpg");
        Circuit::map(bark,Mat::SURFACEMAP,"fir_tree_01_bark_arm.jpg");
        bark.SetOcclusionEnabled_Primary(true);
        auto &needles=*s.materials.GetComponent(firNeedles);
        needles.SetAlphaRef(.82f);
        auto &arm=needles.textures[Mat::SURFACEMAP];
        arm.name="Vegetation/FirARM.png";
        arm.resource=wi::resourcemanager::Load(arm.name);
        if(!arm.resource.IsValid()) throw std::runtime_error("Missing fir ARM");
        needles.SetOcclusionEnabled_Primary(true);
        maps(s,barkMat,"Bark",false);
        maps(s,pineMat,"Pine",true);
        s.materials.GetComponent(pineMat)->SetAlphaRef(.86f);
        maps(s,grassMat,"Grass",true);
        // The scanned blades are dry. Tint them to match the pasture beneath.
        s.materials.GetComponent(grassMat)->SetBaseColor({1.25f,1.62f,.78f,1});
        for(unsigned i=0;i<32;i++) {
            blades[i]=s.Entity_CreateMesh("Local tuft");
            auto &blade=*s.meshes.GetComponent(blades[i]);
            rng.seed(7283+i);
            tuft(blade,{0,0,0});
            upload(blade,grassMat);
            prototypes[i]=s.Entity_CreateMesh("Local fir");
            auto &m=*s.meshes.GetComponent(prototypes[i]);
            fir(m,i);
            upload(m,branches.material);
        }
    }
    // Immutable local meshes keep all grass indices inside a single tuft.
    void streamGrass(Scene &s,Point eye) {
        auto distance=[&](Point p) {
            float x=p.x-eye.x,y=p.y-eye.y,z=p.z-eye.z;
            return x*x+y*y+z*z;
        };
        if(distance(lastEye)<2.25f) return;
        lastEye=eye;
        auto [cx,cz]=cellOf(eye,16);
        for(auto it=cache.begin();it!=cache.end();) {
            auto [x,z]=it->first;
            if(abs(cx-x)>3 || abs(cz-z)>3) it=cache.erase(it);
            else ++it;
        }
        std::vector<Point> candidates;
        for(int z=cz-3;z<=cz+3;z++) for(int x=cx-3;x<=cx+3;x++) {
            if(x< -160 || x>=160 || z< -160 || z>=160) continue;
            int key=(z+160)*320+x+160;
            auto count=offsets[key+1]-offsets[key];
            if(!count || eye.y>tops[key]+48) continue;
            if(count>4096) throw std::runtime_error("Invalid grass count");
            auto [entry,fresh]=cache.try_emplace(Cell{x,z});
            auto &points=entry->second;
            if(fresh) {
                points.resize(count);
                grass.seekg(dataStart+std::streamoff(sizeof(Point)*offsets[key]));
                grass.read(reinterpret_cast<char*>(points.data()),sizeof(Point)*count);
                for(auto p:points)
                    if(!std::isfinite(p.x+p.y+p.z) || cellOf(p,16)!=Cell{x,z})
                        throw std::runtime_error("Grass cell mismatch");
                points.erase(std::remove_if(points.begin(),points.end(),[&](Point p){return occupied(p);}),points.end());
            }
            for(auto p:points) if(distance(p)<2304) candidates.push_back(p);
        }
        constexpr size_t cap=3072;
        if(candidates.size()>cap) {
            std::nth_element(candidates.begin(),candidates.begin()+cap,candidates.end(),
                [&](Point a,Point b){return distance(a)<distance(b);});
            candidates.resize(cap);
        }
        // Fade the outer ring even when dense roadside grass exhausts the pool.
        float edge=48.f;
        if(candidates.size()==cap) {
            float d=0;
            for(auto p:candidates) d=std::max(d,distance(p));
            edge=sqrtf(d);
        }
        auto grow=[&](ID id,Point p) {
            float t=std::clamp((edge-sqrtf(distance(p)))/std::min(13.f,edge*.36f),0.f,1.f);
            float scale=.015f+.985f*t*t*(3-2*t);
            auto &tr=*s.transforms.GetComponent(id);
            if(tr.translation_local.x==p.x && tr.translation_local.z==p.z &&
               tr.translation_local.y==p.y && tr.scale_local.y==scale) return;
            tr.ClearTransform();
            tr.Scale(Point{scale,scale,scale});
            tr.Translate(p);
        };
        // Keep surviving instances in their original slots to avoid false motion vectors.
        std::map<std::pair<float,float>,Point> pending;
        for(auto p:candidates) pending[{p.x,p.z}]=p;
        std::vector<size_t> vacant;
        for(size_t i=0;i<grassPool.size();++i) {
            auto id=grassPool[i];
            auto p=s.transforms.GetComponent(id)->translation_local;
            if(!pending.erase({p.x,p.z})) vacant.push_back(i);
            else {grow(id,p);s.objects.GetComponent(id)->SetRenderable(true);}
        }
        for(auto &[key,p]:pending) {
            ID mesh=blades[variant(p)];
            ID id;
            if(vacant.empty()) {
                id=object(s,mesh,false);
                grassPool.push_back(id);
            } else {
                id=grassPool[vacant.back()];
                vacant.pop_back();
            }
            grow(id,p);
            auto &obj=*s.objects.GetComponent(id);
            obj.meshID=mesh;
            obj.SetRenderable(true);
        }
        for(auto i:vacant) s.objects.GetComponent(grassPool[i])->SetRenderable(false);
    }
    enum class TreeView { Auto, Detailed, Distant };
    Point lastSurvey{0,-10000,0};
    void thin(Scene &s,Point eye) {
        if(hypotf(eye.x-lastSurvey.x,eye.z-lastSurvey.z)<12) return;
        lastSurvey=eye;
        for(auto &[cell,g]:forest) {
            if(!g.mass) continue;
            float d=hypotf((cell.first+.5f)*groveSize-eye.x,(cell.second+.5f)*groveSize-eye.z);
            auto &obj=*s.objects.GetComponent(g.object);
            // The gap between both limits stops groves from flickering at the border.
            if(d>780) obj.meshID=g.mass;
            else if(d<740) obj.meshID=g.coarse;
        }
    }
    void streamTrees(Scene &s,Point eye,TreeView view) {
        thin(s,eye);
        auto &set=branches;
        float span=groveSize;
        auto [cx,cz]=cellOf(eye,span);
        constexpr int radius=3;
        // Different entry and exit radii prevent toggling near a boundary.
        auto tileDistance=[&](Cell cell) {
            auto [x,z]=cell;
            float dx=(x+.5f)*span-eye.x,dz=(z+.5f)*span-eye.z;
            float dy=std::max(0.f,abs(eye.y-forest.at(cell).points.front().y)-55.f);
            return dx*dx+dz*dz+dy*dy;
        };
        // Wicked uses object opacity for dithered coverage in opaque passes.
        auto blend=[&](Slot &slot) {
            float t=std::clamp((174.f-sqrtf(tileDistance(slot.cell)))/43.f,0.f,1.f);
            t=t*t*(3-2*t);
            if(view!=TreeView::Auto) t=view==TreeView::Detailed ? 1.f : 0.f;
            auto &farTree=*s.objects.GetComponent(slot.object);
            farTree.color.w=1.f-t;
            farTree.SetRenderable(t<1.f);
            size_t count=forest.at(slot.cell).points.size();
            for(size_t i=0;i<count;++i) {
                auto &nearTree=*s.objects.GetComponent(slot.instances[i]);
                nearTree.color.w=t;
                nearTree.SetRenderable(t>0.f);
            }
        };
        Slot *freeSlot=nullptr;
        for(auto &slot:set.slots) {
            if(slot.active && tileDistance(slot.cell)>185.f*185.f) {
                {
                    s.objects.GetComponent(slot.object)->color.w=1.f;
                    s.objects.GetComponent(slot.object)->SetRenderable(true);
                    s.objects.GetComponent(slot.object)->SetNotVisibleInReflections(false);
                    s.objects.GetComponent(slot.mirror)->SetRenderable(false);
                    for(auto id:slot.instances) s.objects.GetComponent(id)->SetRenderable(false);
                }

                slot.active=false;
            }
            if(slot.active) blend(slot);
            else freeSlot=&slot;
        }
        float best=1e10f;
        Cell next{};

        for(int z=cz-radius;z<=cz+radius;z++) for(int x=cx-radius;x<=cx+radius;x++) {
            Cell c{x,z};
            if(forest.find(c)==forest.end()) continue;
            float d=tileDistance(c);
            if(d>175.f*175.f) continue;
            if(d>=best || std::any_of(set.slots.begin(),set.slots.end(),
                [&](const Slot &v){ return v.active && v.cell==c; })) continue;
            best=d;
            next=c;

        }
        if(best==1e10f) return;
        if(!freeSlot) {
            set.slots.push_back({next,{},false,{}});
            freeSlot=&set.slots.back();
        }
        auto &slot=*freeSlot;
        {
            const auto &g=forest.at(next);
            slot.object=g.object;
            s.objects.GetComponent(g.object)->SetRenderable(false);
            // The main view swaps this grove for modelled trees, so keep its cards for the lake.
            if(!slot.mirror) {
                slot.mirror=object(s,g.coarse,true);
                auto &copy=*s.objects.GetComponent(slot.mirror);
                copy.SetNotVisibleInMainCamera(true);
                copy.draw_distance=4200;
            }
            s.objects.GetComponent(slot.mirror)->meshID=g.coarse;
            s.objects.GetComponent(slot.mirror)->SetRenderable(true);
            s.objects.GetComponent(g.object)->SetNotVisibleInReflections(true);
            for(size_t i=0;i<g.points.size();++i) {
                Point p=g.points[i];
                ID mesh=prototypes[variant(p)];
                if(i==slot.instances.size()) {
                    slot.instances.push_back(object(s,mesh,true));
                    s.objects.GetComponent(slot.instances.back())->SetNotVisibleInReflections(true);
                }
                ID id=slot.instances[i];
                auto &transform=*s.transforms.GetComponent(id);
                transform.ClearTransform();
                transform.Translate(p);
                auto &instance=*s.objects.GetComponent(id);
                instance.meshID=mesh;
                instance.SetRenderable(true);
            }
            slot.cell=next;
            slot.active=true;
            blend(slot);
            return;
        }
    }
    void visible(Scene &s,bool enabled,bool grassEnabled) {
        for(auto id:meadowTiles) s.objects.GetComponent(id)->SetRenderable(grassEnabled);
        for(auto id:grassPool) s.objects.GetComponent(id)->SetRenderable(false);
        if(grassEnabled) lastEye={0,-10000,0};
        for(auto id:objects) s.objects.GetComponent(id)->SetRenderable(enabled);
        if(!enabled) return;
        for(auto &slot:branches.slots) {
            size_t count=slot.active ? forest.at(slot.cell).points.size() : 0;
            if(slot.active) s.objects.GetComponent(slot.object)->SetRenderable(false);
            if(slot.mirror) s.objects.GetComponent(slot.mirror)->SetRenderable(slot.active);
            for(size_t i=0;i<slot.instances.size();++i)
                s.objects.GetComponent(slot.instances[i])->SetRenderable(i<count);
        }
    }
};
}
