#pragma once
#include "WickedEngine.h"
#include "Quality.h"
#include "Circuit.h"
#include "Meadow.h"
#include "Shrubs.h"
#include <array>
#include <fstream>
#include <map>
#include <vector>

namespace alpine {
struct Vegetation {
    using Point = DirectX::XMFLOAT3;
    using Mesh = wi::scene::MeshComponent;
    using Scene = wi::scene::Scene;
    using ID = wi::ecs::Entity;
    using Cell = std::pair<int,int>;
    struct Slot { Cell cell; ID object; bool active; std::vector<ID> instances; ID mirror{}; };
    // Kinds of trees in the order of Tools/boughs.py.
    enum Kind : uint32_t { Spruce, Fir, Larch, Arolla, Pine, Birch, Maple, Beech, Kinds };
    // One modelled tree from Tools/trees.py. half is its crown radius as a share of the height.
    struct Model { uint32_t kind; float height,half,turn; ID mesh{}; };
    struct Tree { Point at; float turn,scale; unsigned model; Point tint; float swap; };  // swap: modelled within this many metres.
    std::vector<Model> models;
    std::array<std::vector<unsigned>,Kinds> family;
    uint32_t views=0,columns=0,rows=0;
    float bottom=0,top=1;
    ID bark{}, leaves{};
    std::vector<ID> shaded;
    // Broader groves are fewer meshes. The margins below allow for the trees in their corners.
    float groveSize=72.f;
    float corner() const {return .708f*(groveSize-72);}
    struct TileSet {
        std::vector<Slot> slots;
        } branches;
    Meadow meadow;
    Shrubs shrubs;
    struct Grove { std::vector<Tree> trees; ID object{}, coarse{}, mass{}, crowd{}; bool modelled=false; };
    std::map<Cell,Grove> forest;
    std::vector<ID> objects;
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
    static uint32_t scramble(uint32_t x,uint32_t z) {
        uint32_t h=x*0x8da6b343u^z*0xd8163841u;
        h^=h>>13; h*=0x5bd1e995u;
        return h^h>>15;
    }
    // Smooth random patches, so kinds of trees stand in groups.
    static float patch(Point p,float size,uint32_t salt) {
        float u=p.x/size+100,v=p.z/size+100,x=floorf(u),z=floorf(v);
        auto at=[&](int i,int j) {return float(scramble(uint32_t(x)+i+salt*977,uint32_t(z)+j+salt*131)>>8)/16777216.f;};
        u-=x; v-=z;
        u*=u*(3-2*u); v*=v*(3-2*v);
        return (at(0,0)*(1-u)+at(1,0)*u)*(1-v)+(at(0,1)*(1-u)+at(1,1)*u)*v;
    }
    // Which tree grows here, judged by height above the lake and by stand. room is the space for its crown.
    Tree plant(Point p,bool orchard,float room) const {
        using M=Meadow;
        const uint32_t h=scramble(uint32_t(int((p.x+2600)*16)),uint32_t(int((p.z+2600)*16)));
        auto part=[&](int k) {return float(scramble(h,uint32_t(k))>>8)/16777216.f;};
        const float y=p.y;
        auto stand=[&](float size,uint32_t salt,float from) {return M::ease(from,from+.16f,patch(p,size,salt));};
        std::array<float,Kinds> chance{};
        // The maple pass has other trees under the same numbers, see Tools/momiji_trees.py: cedar, cypress, golden larch, copper beech,
        // red pine, yellow birch, red and orange maple.
        if(!Map::alps()) {
            if(orchard) chance={0,0,0,0,.02f,.07f,.54f,.37f};
            else {
                // Planted cedars stand in blocks in the valleys. Above them the wood is mixed, with larch and birch towards the top.
                const float high=M::ease(170,420,y);
                chance[Spruce]=.05f+1.9f*stand(240,1,.56f)*(1-high);
                chance[Fir]=.06f+.9f*stand(170,2,.62f)*(1-.6f*high);
                chance[Larch]=.06f+1.2f*stand(260,3,.52f)*(.3f+.7f*high);
                chance[Arolla]=.16f+.7f*stand(190,4,.50f);
                chance[Pine]=.05f+.6f*stand(150,5,.62f);
                chance[Birch]=.14f+.8f*stand(160,6,.55f)*(.4f+.6f*high);
                chance[Maple]=(.34f+.8f*stand(130,7,.50f))*(1-.5f*high);
                chance[Beech]=.36f+.8f*stand(140,8,.46f);
            }
        } else if(orchard) chance={.06f,0,.10f,0,.05f,.30f,.32f,.24f};
        else {
            chance[Spruce]=.85f;
            chance[Fir]=1.0f*stand(260,1,.46f)*(1-M::ease(260,400,y));
            chance[Larch]=.07f+2.0f*stand(280,2,.48f)*(.25f+.75f*M::ease(80,330,y));
            chance[Arolla]=1.8f*stand(210,3,.44f)*M::ease(200,400,y);
            chance[Pine]=1.5f*stand(230,4,.60f)*(1-M::ease(240,400,y));
            chance[Birch]=.80f*stand(150,5,.66f)*(1-M::ease(110,230,y));
            chance[Maple]=.60f*stand(190,6,.66f)*(1-M::ease(90,200,y));
            chance[Beech]=1.0f*stand(230,7,.62f)*(1-M::ease(110,220,y));
        }
        float total=0;
        for(float c:chance) total+=c;
        float pick=part(1)*total;
        unsigned kind=0;
        while(kind+1<Kinds && (pick-=chance[kind])>0) kind++;
        const auto &group=family[kind];
        unsigned index=group[std::min(size_t(part(2)*group.size()),group.size()-1)];
        // Trees shrink towards the timber line.
        float scale=(.86f+.28f*part(3))*(1-.28f*M::ease(380,640,y))*(orchard && Map::alps()?.72f:1.f);
        const auto &m=models[index];
        if(m.half*m.height*scale>room) {
            // Too wide for this gap. A slim spruce fits next to a road or a roof.
            index=family[Spruce][std::min(size_t(part(4)*5),family[Spruce].size()-1)];
            scale=std::min(scale,std::max(room,1.4f)/(models[index].half*models[index].height));
        }
        float light=.84f+.16f*part(5), warm=part(6);
        // Tall trees keep their model longer. Luck spreads neighbours apart, so a wood never changes all at once.
        float swap=std::clamp(9.2f*models[index].height*scale,80.f,185.f)*(.86f+.28f*part(8))*Quality::made().swap;
        return {p,6.283185f*part(7),scale,index,{light*(.88f+.12f*warm),light,light*(1.f-.14f*warm)},swap};
    }
    void load(Scene &s) {
        std::ifstream in(Map::any("Trees.bin","Vegetation"),std::ios::binary);
        in.exceptions(std::ios::failbit|std::ios::badbit);
        char tag[4]; uint32_t n[4];
        in.read(tag,4); in.read(reinterpret_cast<char*>(n),16);
        in.read(reinterpret_cast<char*>(&bottom),4); in.read(reinterpret_cast<char*>(&top),4);
        if(memcmp(tag,"TRE2",4) || n[0]>256 || !n[0] || n[1]>4) throw std::runtime_error("Invalid tree models");
        views=n[1]; columns=n[2]; rows=n[3];
        const bool light=Quality::made().bough<1;
        for(uint32_t i=0;i<n[0];i++) {
            Model tree;
            uint32_t c[5];
            in.read(reinterpret_cast<char*>(&tree),16); in.read(reinterpret_cast<char*>(c),20);
            if(tree.kind>=Kinds || c[0]>40000 || c[1]>200000 || c[2]>200000 || c[3]>c[1] || c[4]>c[2]) throw std::runtime_error("Invalid tree model");
            tree.mesh=s.Entity_CreateMesh("Tree");
            auto &m=*s.meshes.GetComponent(tree.mesh);
            auto read=[&](auto &list) {list.resize(c[0]); in.read(reinterpret_cast<char*>(list.data()),std::streamsize(sizeof(list[0]))*c[0]);};
            read(m.vertex_positions); read(m.vertex_normals); read(m.vertex_tangents); read(m.vertex_uvset_0); read(m.vertex_uvset_1); read(m.vertex_colors);
            std::vector<uint32_t> sway(c[0]);
            read(sway);
            for(auto v:sway) m.vertex_windweights.push_back(uint8_t(v));
            std::vector<uint32_t> all(size_t(c[1])+c[2]);
            in.read(reinterpret_cast<char*>(all.data()),std::streamsize(all.size()*4));
            // Below high quality the last fifth of the boughs is left out.
            uint32_t wood=light?c[3]:c[1], leaf=light?c[4]:c[2];
            m.indices.assign(all.begin(),all.begin()+wood);
            m.indices.insert(m.indices.end(),all.begin()+c[1],all.begin()+c[1]+leaf);
            m.subsets.resize(2);
            m.subsets[0].materialID=bark; m.subsets[0].indexCount=wood;
            m.subsets[1].materialID=leaves; m.subsets[1].indexOffset=wood;
            upload(m,bark);
            family[tree.kind].push_back(uint32_t(models.size()));
            models.push_back(tree);
        }
        for(auto &group:family) if(group.empty()) throw std::runtime_error("Missing kind of tree");
    }
    static void map(Scene &s,ID id,wi::scene::MaterialComponent::TEXTURESLOT slot,const std::string &name) {
        auto &mat=*s.materials.GetComponent(id);
        auto &tex=mat.textures[slot];
        tex.name=Map::any(name,"Vegetation");
        tex.resource=wi::resourcemanager::Load(tex.name);
        if(!tex.resource.IsValid() || !tex.resource.GetTexture().IsValid()) throw std::runtime_error("Missing vegetation map: "+tex.name);
        mat.SetDirty();
    }
    static ID material(Scene &s,bool tree) {
        ID id=s.Entity_CreateMaterial(tree?"Tree":"Meadow");
        auto &mat=*s.materials.GetComponent(id);
        mat.SetUseVertexColors(true);
        mat.SetUseWind(true);
        mat.SetDoubleSided(true);
        mat.SetCastShadow(tree);
        mat.SetRoughness(tree?.86f:.77f);
        mat.SetSubsurfaceScatteringColor(Map::alps() || !tree?XMFLOAT3{.46f,.69f,.23f}:XMFLOAT3{.86f,.40f,.12f});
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
    ID object(Scene &s,ID id) {
        ID e=s.Entity_CreateObject("Grove");
        auto &obj=*s.objects.GetComponent(e);
        obj.meshID=id;
        obj.draw_distance=1650;
        // Lake reflections use the light distant cards. Modelled trees stay out of them,
        // and out of the farthest shadow cascade, which starts behind the last modelled tree.
        obj.cascadeMask=1;
        objects.push_back(e);
        return e;
    }
    std::vector<std::pair<Point,float>> sites;
    std::vector<Meadow::Plot> plots;
    bool occupied(Point p) const {
        for(auto &[c,r]:sites) if(abs(p.x-c.x)<r && abs(p.z-c.z)<r) return true;
        return false;
    }
    static std::vector<Point> points(const std::string &name) {
        std::ifstream in(Map::own(name+".bin"),std::ios::binary|std::ios::ate);
        in.exceptions(std::ios::failbit|std::ios::badbit);
        auto size=std::streamoff(in.tellg());
        static_assert(sizeof(Point)==12);
        if(size<=0 || size%sizeof(Point) || size>12000000) throw std::runtime_error("Invalid plants: "+name);
        std::vector<Point> list(size/sizeof(Point));
        in.seekg(0);
        in.read(reinterpret_cast<char*>(list.data()),size);
        return list;
    }
    // One baked view on an upright card, seen from both sides.
    void card(Mesh &m,const Tree &tree,uint32_t view,float wide,float tall,float turn,float sink,bool sways) const {
        const uint32_t tile=tree.model*views+view;
        const float a=models[tree.model].turn+turn+view*XM_PI/views, dx=cosf(a), dz=sinf(a);
        auto k=uint32_t(m.vertex_positions.size());
        for(int t=0;t<=1;t++) for(float side:{-1.f,1.f}) {
            vertex(m,{tree.at.x+side*wide*dx,tree.at.y+tall*(t?top:bottom)-sink,tree.at.z+side*wide*dz},{0,1,0},tree.tint,1,sways?float(t):0.f);
            // Vertex opacity carries the swap distance to rtTreeFade in Game/Wind.hlsli. Merged crowns keep 255.
            if(sways) m.vertex_colors.back()=(m.vertex_colors.back()&0xffffffu)|uint32_t(std::clamp(tree.swap,1.f,250.f))<<24;
            m.vertex_tangents.push_back({dx,0,dz,1});
            m.vertex_uvset_0.push_back({(tile%columns+.5f+.5f*side)/columns,float(tile/columns+1-t)/rows});
            // The way back to the trunk and the height, for Game/Wind.hlsli.
            m.vertex_uvset_1.push_back({.5f+side*wide/32,tall/64});
        }
        m.indices.insert(m.indices.end(),{k,k+1,k+2,k+2,k+1,k+3,k+2,k+1,k,k+3,k+1,k+2});
    }
    void groves(Scene &s,ID mat) {
        std::vector<Grove*> all;
        for(auto &[cell,g]:forest) {
            g.coarse=s.Entity_CreateMesh("Forest");
            g.object=object(s,g.coarse);
            s.objects.GetComponent(g.object)->draw_distance=4200;
            g.mass=s.Entity_CreateMesh("Canopy");
            all.push_back(&g);
        }
        // References stay valid from here on: no more meshes are added.
        each(all.size(),[&](size_t k) {
            auto &g=*all[k];
            auto &m=*s.meshes.GetComponent(g.coarse);
            for(auto &tree:g.trees) {
                const auto &model=models[tree.model];
                float tall=model.height*tree.scale;
                for(uint32_t v=0;v<views;v++) card(m,tree,v,model.half*tall,tall,-tree.turn,0,true);
            }
            // Far groves use fewer, broader and lower crowns that overlap into one mass.
            auto &mass=*s.meshes.GetComponent(g.mass);
            for(size_t i=0;i<g.trees.size();i+=g.trees.size()>5?2:1) {
                const auto &tree=g.trees[i];
                const auto &model=models[tree.model];
                float tall=model.height*tree.scale*.42f+7.2f, wide=std::max(model.half*1.35f,.34f)*tall;
                for(uint32_t v=0;v<2;v++) card(mass,tree,v,wide,tall,v?XM_PI/6-tree.turn:-tree.turn,1.2f,false);
            }
            for(ID id:{g.coarse,g.mass}) upload(*s.meshes.GetComponent(id),mat,true);
        });
    }
    void create(Scene &s,const Circuit &road) {
        groveSize=Quality::made().grove;
        if(Map::alps()) for(float d:{900.f,8970.f}) {
            size_t i=std::lower_bound(road.arc.begin(),road.arc.end(),d)-road.arc.begin();
            sites.push_back({road.at(i,16.27f,0),25.f});
            plots.push_back({road.at(i,16.27f,0),road.right[i],21.2f,9.7f});
        }
        if(Map::alps()) for(float d:{535.f,2170.f,4495.f,6920.f,8370.f,980.f,2405.f,6130.f,7735.f,9130.f}) {
            size_t i=std::lower_bound(road.arc.begin(),road.arc.end(),d)-road.arc.begin();
            bool stop=d==535 || d==2170 || d==4495 || d==6920 || d==8370;
            sites.push_back({road.at(i,stop?9.6f:-10.65f,0),stop?4.1f:9.f});
            plots.push_back({sites.back().first,road.right[i],stop?2.8f:8.2f,stop?2.f:3.7f});
        }
        for(size_t i=0;Map::alps() && i<road.line.size();i+=4) if(road.arc[i]>3835 && road.arc[i]<4075)
            sites.push_back({road.at(i,0,0),10.f}), plots.push_back({road.at(i,0,0),road.right[i],5,8.6f});
        for(auto &q:Carpentry::floors) plots.push_back({q.at,q.way,q.half,q.deep});
        meadow.create(s,plots);
        shrubs.create(s,[&](Point p) {return occupied(p);});
        ID canopy=material(s,true);
        bark=material(s,true);
        leaves=material(s,true);
        using Mat=wi::scene::MaterialComponent;
        map(s,bark,Mat::BASECOLORMAP,"Barks.dds"); map(s,bark,Mat::NORMALMAP,"BarkNormals.dds");
        map(s,leaves,Mat::BASECOLORMAP,"Boughs.dds"); map(s,leaves,Mat::NORMALMAP,"BoughNormals.dds");
        // The engine's own use of this slot is off for plain materials. SurfacePolicy.hlsli reads the baked normals from it.
        map(s,canopy,Mat::BASECOLORMAP,"TreeViews.dds"); map(s,canopy,Mat::ANISOTROPYMAP,"TreeNormals.dds");
        shaded={canopy,shrubs.material};
        shaded.insert(shaded.end(),meadow.materials.begin(),meadow.materials.end());
        auto &crowns=*s.materials.GetComponent(canopy);
        crowns.SetCastShadow(false);
        crowns.SetDoubleSided(false);
        crowns.SetAlphaRef(.55f);
        crowns.SetReflectance(.008f);
        crowns.userdata.x=0x54524545;
        auto &foliage=*s.materials.GetComponent(leaves);
        foliage.SetAlphaRef(.60f);
        foliage.SetNormalMapStrength(.8f);
        s.materials.GetComponent(bark)->SetNormalMapStrength(.85f);
        // NEED in SurfacePolicy.hlsli keeps foliage from glinting at a distance.
        for(ID id:{leaves,shrubs.material}) s.materials.GetComponent(id)->userdata.x=0x4e454544;
        // How Game/Wind.hlsli moves them: 1 leaves, 2 flat views, 3 wood.
        foliage.userdata.y=1; crowns.userdata.y=2; s.materials.GetComponent(bark)->userdata.y=3;
        load(s);
        auto grow=[&](const char *name,bool orchard,bool check) {
            for(auto p:points(name)) {
                if((check && occupied(p)) || Carpentry::barred(p.x,p.z,.55f)) continue;
                float room=orchard?4.8f:30.f;
                // Crowns stay clear of the 6.85 m wide half of the road. In the maple wood they may reach over its edge.
                const float clear=Map::alps()?8.4f:7.f-Track::slim;
                if(check) for(size_t i=0;i<road.line.size();i+=6) {
                    float x=road.line[i].x-p.x, z=road.line[i].z-p.z;
                    if(x*x+z*z<1100) room=std::min(room,sqrtf(x*x+z*z)-clear);
                }
                forest[cellOf(p,groveSize)].trees.push_back(plant(p,orchard,room));
            }
        };
        grow("Forest",false,false);
        grow("Orchard",true,true);
        grow("Fir",false,true);
        groves(s,canopy);
    }
    enum class TreeView { Auto, Detailed, Distant };
    Point lastSurvey{0,-10000,0};
    // Height counts only beyond 55 m, as in rtReach of Game/Wind.hlsli.
    static float reach(Point at,Point eye) {
        float x=at.x-eye.x, z=at.z-eye.z, y=std::max(0.f,fabsf(at.y-eye.y)-55.f);
        return sqrtf(x*x+y*y+z*z);
    }
    // Single trees and merged crowns overlap between 611 and 870 m, where the shader fades every tree on its own.
    // Only the groves there need a second object.
    std::vector<ID> spare;
    void thin(Scene &s,Point eye) {
        if(fabsf(eye.x-lastSurvey.x)+fabsf(eye.y-lastSurvey.y)+fabsf(eye.z-lastSurvey.z)<8) return;
        lastSurvey=eye;
        for(auto &[cell,g]:forest) {
            if(!g.mass) continue;
            float d=reach({(cell.first+.5f)*groveSize,g.trees.front().at.y,(cell.second+.5f)*groveSize},eye);
            const bool both=d>520-corner() && d<960+corner();
            if(!g.modelled) s.objects.GetComponent(g.object)->meshID=d<960+corner()?g.coarse:g.mass;
            if(both==bool(g.crowd)) continue;
            if(both) {
                if(spare.empty()) spare.push_back(object(s,g.mass));
                g.crowd=spare.back(); spare.pop_back();
                auto &crowd=*s.objects.GetComponent(g.crowd);
                crowd.meshID=g.mass;
                crowd.draw_distance=4200;
            } else spare.push_back(g.crowd);
            s.objects.GetComponent(g.crowd)->SetRenderable(both);
            if(!both) g.crowd={};
        }
    }
    void streamTrees(Scene &s,Point eye,TreeView view) {
        thin(s,eye);
        auto &set=branches;
        float span=groveSize;
        auto [cx,cz]=cellOf(eye,span);
        constexpr int radius=4;
        const float load=211*Quality::made().swap+57+corner(), unload=load+14;  // The largest swap distance, its fade and half a grove.
        auto tileDistance=[&](Cell cell) {
            return reach({(cell.first+.5f)*span,forest.at(cell).trees.front().at.y,(cell.second+.5f)*span},eye);
        };
        // Wicked uses object opacity for dithered coverage in opaque passes. The model is complete before its card
        // starts to fade, so the background never shows through.
        auto blend=[&](Slot &slot) {
            const auto &trees=forest.at(slot.cell).trees;
            bool cards=false;
            for(size_t i=0;i<trees.size();++i) {
                float d=reach(trees[i].at,eye), t=std::clamp((1.08f*trees[i].swap-d)/(.08f*trees[i].swap),0.f,1.f);
                if(view!=TreeView::Auto) t=view==TreeView::Detailed ? 1.f : 0.f;
                cards|=d>.86f*trees[i].swap;
                auto &nearTree=*s.objects.GetComponent(slot.instances[i]);
                nearTree.color.w=t;
                nearTree.SetRenderable(t>0.f);
            }
            auto &farTree=*s.objects.GetComponent(slot.object);
            // Any opacity below one turns on the fade per tree.
            farTree.color.w=view==TreeView::Distant ? 1.f : .9f;
            farTree.SetRenderable(view==TreeView::Auto ? cards : view==TreeView::Distant);
        };
        Slot *freeSlot=nullptr;
        for(auto &slot:set.slots) {
            if(slot.active && tileDistance(slot.cell)>unload) {
                {
                    forest.at(slot.cell).modelled=false;
                    lastSurvey.y=-10000;  // After a jump it may already belong to the merged crowns.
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
            if(d>load) continue;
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
            auto &g=forest.at(next);
            g.modelled=true;
            slot.object=g.object;
            s.objects.GetComponent(g.object)->SetRenderable(false);
            // The main view swaps this grove for modelled trees, so keep its cards for the lake.
            if(!slot.mirror) {
                slot.mirror=object(s,g.coarse);
                auto &copy=*s.objects.GetComponent(slot.mirror);
                copy.SetNotVisibleInMainCamera(true);
                copy.draw_distance=4200;
            }
            s.objects.GetComponent(slot.mirror)->meshID=g.coarse;
            s.objects.GetComponent(slot.mirror)->SetRenderable(true);
            s.objects.GetComponent(g.object)->SetNotVisibleInReflections(true);
            for(size_t i=0;i<g.trees.size();++i) {
                const auto &tree=g.trees[i];
                ID mesh=models[tree.model].mesh;
                if(i==slot.instances.size()) {
                    slot.instances.push_back(object(s,mesh));
                    s.objects.GetComponent(slot.instances.back())->SetNotVisibleInReflections(true);
                }
                ID id=slot.instances[i];
                auto &transform=*s.transforms.GetComponent(id);
                transform.ClearTransform();
                transform.Scale(Point{tree.scale,tree.scale,tree.scale});
                transform.RotateRollPitchYaw(Point{0,tree.turn,0});
                transform.Translate(tree.at);
                auto &instance=*s.objects.GetComponent(id);
                instance.color={tree.tint.x,tree.tint.y,tree.tint.z,1};
                instance.meshID=mesh;
                instance.SetRenderable(true);
            }
            slot.cell=next;
            slot.active=true;
            blend(slot);
            return;
        }
    }
    // One tree of every kind in a row along the wind, for the specimens check.
    std::vector<Point> parade(Scene &s,Point middle,float gap) {
        std::vector<Point> feet;
        auto wind=s.weather.windDirection;
        float l=hypotf(wind.x,wind.z);
        for(unsigned kind=0;kind<Kinds;kind++) {
            const auto &group=family[kind];
            const auto &m=models[group[group.size()/2]];
            float along=(kind-3.5f)*gap;
            Point p{middle.x+wind.x/l*along,0,middle.z+wind.z/l*along};
            p.y=meadow.ground(int((p.x+2500)/meadow.step),int((p.z+2500)/meadow.step));
            auto id=object(s,m.mesh);
            auto &t=*s.transforms.GetComponent(id);
            t.ClearTransform(); t.Translate(p); t.UpdateTransform();
            feet.push_back(p);
        }
        return feet;
    }
    void visible(Scene &s,bool enabled,bool grassEnabled) {
        shrubs.show(s,grassEnabled);
        if(!grassEnabled) meadow.hide(s);
        for(auto id:objects) s.objects.GetComponent(id)->SetRenderable(enabled);
        for(auto id:spare) s.objects.GetComponent(id)->SetRenderable(false);
        if(!enabled) return;
        for(auto &slot:branches.slots) {
            size_t count=slot.active ? forest.at(slot.cell).trees.size() : 0;
            if(slot.active) s.objects.GetComponent(slot.object)->SetRenderable(false);
            if(slot.mirror) s.objects.GetComponent(slot.mirror)->SetRenderable(slot.active);
            for(size_t i=0;i<slot.instances.size();++i)
                s.objects.GetComponent(slot.instances[i])->SetRenderable(i<count);
        }
    }
};
}
