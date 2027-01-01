#pragma once
#include "Car.h"
#include "Raceway.h"
#include <set>

namespace alpine {
// The garage of the menu, a closed room that belongs to no circuit. It is only there while the menu is open, and then nothing else is seen.
// The car turns on a plate. Bays 2 to 4 wait for the cars of friends.
struct Hall {
    using P=Scenery::P;
    using Mesh=Scenery::Mesh;
    using Frame=Scenery::Frame;
    using Batches=Scenery::Batches;
    using Scene=wi::scene::Scene;
    static constexpr float half=7.35f,rear=-8.3f,front=8.6f,high=5.3f,lift=1.02f,gateWide=3.3f,gateHigh=3.95f;
    // Where the car stands, in the frame of the hall: u to the right, v towards the door.
    static constexpr float plateU=1.35f,plateV=-.9f,plateHigh=.065f;
    static constexpr P steel{.060f,.064f,.070f},dark{.028f,.030f,.033f},pale{.52f,.53f,.53f},amber{.62f,.40f,.03f},rubber{.020f,.020f,.021f};
    P base{};
    float ux=1,uz=0;
    std::vector<Entity> things,lamps;
    std::vector<float> power;
    Entity plate{},screen[2]{};
    bool shown=false;
    // Direction of the car on the plate, seen from the door.
    float turn=2.45f,day=0;

    P at(float u,float y,float v) const {return {base.x+ux*u-uz*v,base.y+y,base.z+uz*u+ux*v};}
    // Heading of somebody who looks along v, out of the door.
    float yaw() const {return atan2f(-uz,ux);}

    static Entity bright(Scene &s,const char *name,XMFLOAT4 glow) {
        const auto id=s.Entity_CreateMaterial(name);
        auto &m=*s.materials.GetComponent(id);
        m.SetBaseColor({.9f,.9f,.9f,1}); m.SetEmissiveColor(glow); m.SetRoughness(.5f); m.SetDoubleSided(true); m.SetUseVertexColors(true);
        Circuit::map(m,wi::scene::MaterialComponent::BASECOLORMAP,"Sheet_Diffuse.jpg");
        return id;
    }
    static Entity whole(Scene &s,Mesh &m,Entity material,const char *name) {
        const auto id=s.Entity_CreateMesh(name);
        auto &mesh=*s.meshes.GetComponent(id);
        mesh=std::move(m);
        mesh.SetQuantizedPositionsDisabled(true); mesh.SetDoubleSided(true);
        if(mesh.subsets.empty()) {
            mesh.subsets.resize(1);
            mesh.subsets[0].materialID=material;
            mesh.subsets[0].indexCount=uint32_t(mesh.indices.size());
        }
        mesh.CreateRenderData();
        const auto object=s.Entity_CreateObject(name);
        auto &o=*s.objects.GetComponent(object);
        o.meshID=id;
        o.SetNotVisibleInReflections(true);
        return object;
    }
    void create(Scene &s,const Track &track) {
        const float s0=track.start-62;
        const P from=track.place(s0-6,0),to=track.place(s0+6,0);
        const float way=atan2f(to.x-from.x,to.z-from.z);
        base=track.place(s0,0);
        // The shaders know the height in steps of 5 cm.
        base.y=ceilf((base.y+lift)*20)/20;
        // v is the way the road goes.
        ux=cosf(way); uz=-sinf(way);
        const size_t before=s.objects.GetCount();
        Mesh m,tubes,floor;
        Batches parts;
        const Frame f{m,base,ux,uz,&parts},t{tubes,base,ux,uz,nullptr},g{floor,base,ux,uz,nullptr};
        // Floor of sealed concrete in large fields with cut joints.
        constexpr int across=4,along=5;
        for(int a=0;a<across;a++) for(int b=0;b<along;b++) {
            const float u0=-half+2*half*a/across+.004f,u1=-half+2*half*(a+1)/across-.004f,v0=rear+(front+.35f-rear)*b/along+.004f,v1=rear+(front+.35f-rear)*(b+1)/along-.004f;
            Circuit::quad(floor,g.pt(u0,0,v0),g.pt(u1,0,v0),g.pt(u0,0,v1),g.pt(u1,0,v1),{1,1,1});
            auto uv=floor.vertex_uvset_0.end()-4;
            const float s_=.17f*(a*3+b*5);
            uv[0]={u0/3.1f+s_,v0/3.1f}; uv[1]={u1/3.1f+s_,v0/3.1f}; uv[2]={u0/3.1f+s_,v1/3.1f}; uv[3]={u1/3.1f+s_,v1/3.1f};
        }
        f.box(0,-.30f,(rear+front+.35f)/2,2*half,.292f,front+.35f-rear,dark);
        // The plate that turns: a ring let into the floor, a light around it, ribbed sheet on top.
        Scenery::lathe(f,plateU,plateV,{{3.02f,.002f},{3.02f,.052f},{2.98f,.060f},{2.90f,.062f}},pale,Scenery::Plain,72);
        Scenery::lathe(t,plateU,plateV,{{3.10f,.010f},{3.08f,.016f},{3.045f,.016f},{3.025f,.010f}},{1,1,1},Scenery::Plain,72);
        // Walls: concrete to the height of the chest, sheet above, steel columns in front.
        const Frame side=Scenery::turned(f);
        for(float e:{-1.f,1.f}) {
            side.box((rear+front)/2,0,-e*(half+.10f),front-rear+.4f,1.15f,.22f,{1,1,1},Scenery::Concrete);
            side.panel(side.pt(rear,1.13f,-e*(half+.03f)),side.pt(front,1.13f,-e*(half+.03f)),side.pt(rear,high,-e*(half+.03f)),side.pt(front,high,-e*(half+.03f)),{.105f,.112f,.125f},Scenery::Metal);
            side.box((rear+front)/2,1.14f,-e*(half-.03f),front-rear,.07f,.15f,steel);
            for(int k=0;k<5;k++) column(f,e*(half-.10f),rear+.12f+(front-rear-.24f)*k/4,e);
        }
        f.box(0,0,rear-.10f,2*half+.4f,1.15f,.22f,{1,1,1},Scenery::Concrete);
        f.panel(f.pt(-half,1.13f,rear-.03f),f.pt(half,1.13f,rear-.03f),f.pt(-half,high,rear-.03f),f.pt(half,high,rear-.03f),{.105f,.112f,.125f},Scenery::Metal);
        // The front leaves room for the door.
        for(float e:{-1.f,1.f}) {
            const float mid=e*(half+gateWide)/2,w=half-gateWide;
            f.box(mid,0,front+.10f,w,1.15f,.24f,{1,1,1},Scenery::Concrete);
            f.panel(f.pt(mid-w/2,1.13f,front+.02f),f.pt(mid+w/2,1.13f,front+.02f),f.pt(mid-w/2,high,front+.02f),f.pt(mid+w/2,high,front+.02f),{.105f,.112f,.125f},Scenery::Metal);
            // Frame of the door with black and yellow edges, rails for the door.
            f.box(e*(gateWide+.11f),0,front-.02f,.24f,gateHigh+.15f,.30f,steel);
            for(int k=0;k<8;k++) f.box(e*(gateWide+.11f),.10f+.16f*k,front-.18f,.246f,.078f,.012f,k%2?amber:dark);
            Scenery::beam(f,{e*(gateWide-.03f),0,front+.20f},{e*(gateWide-.03f),high,front+.20f},{.035f,0,0},{0,0,.06f},pale,Scenery::Plain);
        }
        f.panel(f.pt(-gateWide,gateHigh,front+.02f),f.pt(gateWide,gateHigh,front+.02f),f.pt(-gateWide,high,front+.02f),f.pt(gateWide,high,front+.02f),{.105f,.112f,.125f},Scenery::Metal);
        f.box(0,gateHigh,front-.02f,2*gateWide+.46f,.24f,.30f,steel);
        Scenery::rod(f,{-gateWide,gateHigh+.55f,front-.20f},{gateWide,gateHigh+.55f,front-.20f},.060f,pale);
        for(float e:{-1.f,0.f,1.f}) {f.box(e*(gateWide-.2f),gateHigh+.42f,front-.12f,.07f,.28f,.24f,steel); Scenery::lathe(Frame{m,f.pt(e*(gateWide-.5f),gateHigh+.55f,front-.20f),ux,uz,&parts},0,0,{{.10f,-.10f},{.14f,-.08f},{.14f,.08f},{.10f,.10f}},dark,Scenery::Plain,14);}
        // Roof: sheet on purlins, purlins on trusses.
        f.panel(f.pt(-half-.1f,high,rear-.1f),f.pt(-half-.1f,high,front+.2f),f.pt(half+.1f,high,rear-.1f),f.pt(half+.1f,high,front+.2f),{.10f,.105f,.115f},Scenery::Metal);
        for(int k=0;k<9;k++) side.box((rear+front)/2,high-.17f,half-.4f-(2*half-.8f)*k/8,front-rear,.15f,.08f,steel);
        for(int k=0;k<5;k++) truss(f,rear+.12f+(front-rear-.24f)*k/4);
        // A duct of spiral sheet with outlets, a tray with cables, pipes for air.
        const float duct=-4.9f;
        for(float v=rear+.2f;v<front-.4f;v+=.30f) Scenery::rod(f,{duct,4.28f,v},{duct,4.28f,v+.293f},v-float(int(v/.6f))*.6f>.3f?.262f:.257f,pale);
        for(float v:{-5.5f,-1.5f,2.5f,6.2f}) {f.box(duct+.28f,4.10f,v,.20f,.20f,.46f,pale); for(int k=0;k<4;k++) f.box(duct+.385f,4.13f+.045f*k,v,.02f,.012f,.42f,dark);}
        for(float e:{-.16f,.16f}) side.box((rear+front)/2,4.52f,-(5.6f+e),front-rear,.07f,.02f,pale);
        for(int k=0;k<40;k++) f.box(5.6f,4.525f,rear+.3f+.42f*k,.32f,.018f,.04f,pale);
        for(int k=0;k<6;k++) Scenery::rod(f,{5.49f+.042f*k,4.56f,rear},{5.49f+.042f*k,4.56f+.01f*(k%2),front},.017f,k%3==1?P{.32f,.10f,.02f}:k%3?rubber:P{.05f,.09f,.16f});
        for(float y:{3.55f,3.70f}) Scenery::rod(f,{half-.22f,y,rear},{half-.22f,y,front},.022f,y>3.6f?P{.05f,.14f,.34f}:pale);
        // Honeycomb of light tubes over the car. Each edge is lit once.
        const float size=1.18f,level=4.12f;
        std::set<std::pair<int,int>> seen;
        for(int a=-2;a<=2;a++) for(int b=-2;b<=3;b++) {
            const float cu=plateU+1.5f*size*a-.3f,cv=plateV+1.7320508f*size*(b+.5f*(a&1))-.4f;
            for(int k=0;k<6;k++) {
                auto corner=[&](int j) {const float q=1.0471976f*j; return XMFLOAT2{cu+size*cosf(q),cv+size*sinf(q)};};
                const auto p=corner(k),q=corner(k+1);
                if(!seen.insert({int(roundf((p.x+q.x)*20)),int(roundf((p.y+q.y)*20))}).second) continue;
                const P c{p.x+(q.x-p.x)*.05f,level,p.y+(q.y-p.y)*.05f},d{p.x+(q.x-p.x)*.95f,level,p.y+(q.y-p.y)*.95f};
                Scenery::rod(t,c,d,.021f,{1,1,1});
                const P n=Scenery::unit({-(q.y-p.y),0,q.x-p.x});
                Scenery::beam(f,{p.x,level+.045f,p.y},{q.x,level+.045f,q.y},{n.x*.026f,0,n.z*.026f},{0,.022f,0},pale,Scenery::Plain);
                if(k%2==0) Scenery::rod(f,{p.x,level+.06f,p.y},{p.x,high-.2f,p.y},.004f,pale);
            }
        }
        // Bays: lines on the floor and large numbers.
        auto stripe=[&](float u0,float v0,float u1,float v1,P tone) {f.panel(f.pt(u0,.004f,v0),f.pt(u1,.004f,v0),f.pt(u0,.004f,v1),f.pt(u1,.004f,v1),tone);};
        for(float v:{-8.0f,-2.7f,2.6f,7.9f}) stripe(-half+.25f,v-.05f,-2.55f,v+.05f,{.66f,.66f,.64f});
        stripe(-2.65f,-8.0f,-2.55f,7.95f,{.66f,.66f,.64f});
        for(float u:{-gateWide,gateWide-.12f}) stripe(u,5.2f,u+.12f,front,{.62f,.40f,.03f});
        fitting(s,f,t);
        auto flat=s.Entity_CreateMaterial("Hall");
        Circuit::finish(*s.materials.GetComponent(flat),.55f);
        Scenery::furnish(s,m,flat,parts,1);
        whole(s,m,flat,"Hall");
        auto ground=s.Entity_CreateMaterial("Hall floor");
        {
            using Mat=wi::scene::MaterialComponent;
            auto &mat=*s.materials.GetComponent(ground);
            Circuit::map(mat,Mat::BASECOLORMAP,"concrete_wall_008_Diffuse.jpg");
            Circuit::map(mat,Mat::NORMALMAP,"concrete_wall_008_nor_gl.jpg");
            Circuit::map(mat,Mat::SURFACEMAP,"concrete_wall_008_arm.jpg");
            mat.SetUseVertexColors(true); mat.SetDoubleSided(true);
            mat.SetBaseColor({.50f,.54f,.66f,1}); mat.SetRoughness(.34f); mat.SetReflectance(.045f); mat.SetNormalMapStrength(.22f);
        }
        whole(s,floor,ground,"Hall floor");
        whole(s,tubes,bright(s,"Hall light",{.92f,.96f,1,3.1f}),"Hall light");
        screens(s);
        door(s);
        disc(s);
        for(size_t k=before;k<s.objects.GetCount();k++) things.push_back(s.objects.GetEntity(k));
        auto lamp=[&](P p,float range,float strength,P tone={.93f,.97f,1}) {
            const auto id=s.Entity_CreateLight("Hall lamp",p,tone,0,range,wi::scene::LightComponent::POINT);
            s.lights.GetComponent(id)->SetCastShadow(false);
            lamps.push_back(id); power.push_back(strength);
        };
        // Soft light from the tubes, and one lamp straight above the car that gives it a shadow.
        for(float u:{-.9f,3.6f}) for(float v:{-3.4f,1.6f}) lamp(at(u,3.75f,v),11,8);
        lamp(at(-5.2f,3.5f,3.4f),8,5,{1,.86f,.70f});
        lamp(at(-4.6f,3.5f,-5.6f),8,4,{1,.86f,.70f});
        lamp(at(5.4f,3.4f,6.0f),8,6);
        {
            const auto id=s.Entity_CreateLight("Hall lamp",at(plateU,4.9f,plateV),{.95f,.98f,1},0,12,wi::scene::LightComponent::SPOT);
            auto &l=*s.lights.GetComponent(id);
            l.SetCastShadow(true); l.outerConeAngle=1.05f; l.innerConeAngle=.35f; l.radius=.5f;
            lamps.push_back(id); power.push_back(150);
        }
        show(s,false);
    }
    static void column(const Frame &f,float u,float v,float e) {
        // An H-section: two flanges and a web, a foot plate with bolts.
        for(float z:{-.085f,.085f}) f.box(u,0,v+z,.17f,high-.1f,.014f,steel);
        f.box(u,0,v,.012f,high-.1f,.156f,steel);
        f.box(u,0,v,.30f,.018f,.30f,steel);
        for(float a:{-.11f,.11f}) for(float b:{-.12f,.12f}) Scenery::rod(f,{u+a,.015f,v+b},{u+a,.05f,v+b},.014f,pale);
        Scenery::beam(f,{u-e*.02f,high-1.0f,v},{u-e*.85f,high-.28f,v},{0,0,.035f},{0,.035f,0},steel,Scenery::Plain);
    }
    static void truss(const Frame &f,float v) {
        const float top=high-.26f,low=high-.78f;
        for(float z:{-.035f,.035f}) {f.box(0,top-.06f,v+z,2*half-.2f,.06f,.012f,steel); f.box(0,low,v+z,2*half-1.7f,.06f,.012f,steel);}
        f.box(0,top,v,2*half-.2f,.012f,.13f,steel); f.box(0,low-.012f,v,2*half-1.7f,.012f,.13f,steel);
        const int n=14;
        for(int k=0;k<n;k++) {
            const float a=-half+.9f+(2*half-1.8f)*k/n,b=-half+.9f+(2*half-1.8f)*(k+1)/n;
            Scenery::rod(f,{k%2?a:b,top-.03f,v},{k%2?b:a,low+.03f,v},.019f,steel);
        }
    }
    // Everything a team leaves standing in its garage.
    static void fitting(Scene &s,const Frame &f,const Frame &t) {
        auto prop=[&](const char *name,float u,float y,float v,float fu,float fv,float scale=1,P tone={1,1,1}) {Kit::put(s,name,f.pt(u,y,v),f.yaw(fu,fv),scale,tone,60,"Hall prop");};
        const float wall=half-.20f;
        // Right-hand wall: bench with drawers, tool board above it, shelves, wheels.
        for(float v:{-4.6f,-3.86f}) prop("metal_tool_chest",wall-.36f,0,v,-1,0);
        f.box(wall-.30f,.655f,-4.23f,.62f,.05f,1.62f,{1,1,1},Scenery::Timber);
        const Frame g=Scenery::turned(f);
        // In the turned frame +u is +v of f and +v is -u of f.
        g.box(-4.2f,1.25f,-(wall+.02f),3.3f,1.25f,.035f,{.075f,.08f,.088f});
        for(int a=0;a<21;a++) for(int b=0;b<8;b++) g.box(-5.72f+.152f*a,1.32f+.15f*b,-(wall-.004f),.022f,.022f,.004f,{.012f,.012f,.013f});
        static constexpr P grips[]={{.45f,.03f,.02f},{.05f,.12f,.32f},{.62f,.40f,.03f},{.02f,.02f,.022f}};
        for(int k=0;k<17;k++) {
            const float v=-5.62f+.172f*k,y=1.95f+.16f*(k%2),l=.16f+.022f*(k*7%9);
            // Spanners with an open jaw above, drivers and hammers below.
            Scenery::rod(f,{wall-.035f,y,v},{wall-.035f,y+l,v},.010f,{.55f,.56f,.57f});
            for(float e:{-.020f,.020f}) Scenery::rod(f,{wall-.035f,y+l,v},{wall-.035f,y+l+.045f,v+e},.009f,{.55f,.56f,.57f});
            const float w=1.40f+.05f*(k%3);
            Scenery::rod(f,{wall-.04f,w,v},{wall-.04f,w+.11f,v},.017f,grips[k%4]);
            Scenery::rod(f,{wall-.04f,w+.11f,v},{wall-.04f,w+.27f,v},.006f,{.50f,.51f,.52f});
        }
        prop("classic_laptop",wall-.34f,.705f,-3.75f,-1,.15f,.62f);
        prop("steel_frame_shelves_01",wall-.32f,0,-6.1f,-1,0);
        prop("steel_frame_shelves_01",wall-.32f,0,-7.2f,-1,0);
        for(int k=0;k<5;k++) prop(k%2?"cardboard_box_01":"plastic_crate_01",wall-.32f,.17f+.47f*(k%4)+.02f,-6.4f-.55f*(k%3),-1,.2f*(k-2),.82f);
        prop("tool_cart",4.95f,0,-3.6f,-1,.5f);
        prop("hand_truck",wall-.35f,0,-1.95f,-1,.1f);
        prop("metal_jerrycan",wall-.30f,0,-1.2f,-1,.3f);
        prop("metal_jerrycan",wall-.34f,0,-.85f,-1,-.2f);
        for(int k=0;k<3;k++) Raceway::tyres(f,wall-.44f,0,.05f+.83f*k,k==1?4:3);
        // Left: a car under its cover keeps bay two, more wheels and crates in the corner.
        prop("covered_car",-5.0f,0,5.25f,0,1);
        for(int k=0;k<2;k++) Raceway::tyres(f,-half+.62f,0,1.35f-.80f*k,2+k);
        prop("wooden_crate_01",-half+.65f,0,-7.3f,1,.1f);
        prop("wooden_crate_01",-half+.68f,.355f,-7.25f,1,-.15f);
        prop("portable_generator",-half+.60f,0,-6.1f,1,0);
        prop("plastic_monobloc_chair_01",-half+.75f,0,-4.9f,1,.4f);
        // Beside the door and on the walls.
        prop("korean_fire_extinguisher_01",gateWide+.55f,0,front-.30f,0,-1);
        prop("power_box_01",-gateWide-.62f,1.45f,front-.10f,0,-1);
        prop("utility_box_01",-gateWide-1.35f,1.20f,front-.12f,0,-1);
        prop("security_camera_01",half-.45f,3.35f,front-.30f,-.7f,-1);
        prop("exterior_aircon_unit",-half+.30f,2.9f,-3.0f,1,0);
        prop("metal_trash_can",half-.75f,0,front-.55f,0,-1);
        // Somebody works at the bench, somebody looks at the car.
        P shirt{.045f,.055f,.075f};
        Kit::put(s,"max-work",f.pt(wall-1.02f,0,-4.35f),f.yaw(1,-.05f),1,shirt,60,"Hall prop");
        Kit::put(s,"sam-hips",f.pt(4.75f,0,1.7f),f.yaw(-1,-.75f),1,shirt,60,"Hall prop");
        // Strips of light along the foot of both long walls.
        for(float e:{-1.f,1.f}) Scenery::rod(t,{e*(half-.045f),1.235f,rear+.3f},{e*(half-.045f),1.235f,front-.3f},.010f,{1,1,1});
    }
    // Lit pictures of the circuits on the wall beside the door.
    void screens(Scene &s) {
        for(int k=0;k<2;k++) {
            Mesh picture,rim;
            Batches parts;
            const Frame w=Scenery::turned(Frame{picture,base,ux,uz,nullptr}),r=Scenery::turned(Frame{rim,base,ux,uz,&parts});
            const float mid=k?6.55f:3.35f,y=1.62f,wide=2.88f,tall=1.62f,v=-(half-.16f);
            // Seen from the middle of the hall the picture runs from the door (left) to the back (right).
            Circuit::quad(picture,w.pt(mid+wide/2,y+tall,v),w.pt(mid-wide/2,y+tall,v),w.pt(mid+wide/2,y,v),w.pt(mid-wide/2,y,v),{1,1,1});
            auto uv=picture.vertex_uvset_0.end()-4;
            uv[0]={1,0}; uv[1]={0,0}; uv[2]={1,1}; uv[3]={0,1};
            // The wall on the right is seen with the door to its left.
            std::swap(uv[0],uv[1]); std::swap(uv[2],uv[3]);
            r.box(mid,y-.05f,v-.05f,wide+.10f,tall+.10f,.08f,dark);
            for(float e:{-1.f,1.f}) {r.box(mid+e*(wide/2+.025f),y-.05f,v+.005f,.05f,tall+.10f,.05f,dark); r.box(mid,y+(e>0?tall:-.05f),v+.005f,wide+.1f,.05f,.05f,dark);}
            screen[k]=s.Entity_CreateMaterial("Hall screen");
            auto &mat=*s.materials.GetComponent(screen[k]);
            const std::string file=std::string(Map::at(k).folder)+"/Poster.jpg";
            for(int slot:{wi::scene::MaterialComponent::BASECOLORMAP,wi::scene::MaterialComponent::EMISSIVEMAP}) {
                auto &tex=mat.textures[slot];
                tex.name=std::filesystem::exists(file)?file:"Serein/Mist.png";
                tex.resource=wi::resourcemanager::Load(tex.name);
            }
            mat.SetBaseColor({.25f,.25f,.25f,1}); mat.SetEmissiveColor({1,1,1,1}); mat.SetRoughness(.22f); mat.SetReflectance(.04f); mat.SetDoubleSided(true); mat.SetUseVertexColors(true);
            whole(s,picture,screen[k],"Hall screen");
            auto flat=s.Entity_CreateMaterial("Hall frame");
            Circuit::finish(*s.materials.GetComponent(flat),.5f);
            whole(s,rim,flat,"Hall frame");
        }
    }
    // Sections with two panels each, a row of windows at eye height and a rubber lip.
    void door(Scene &s) {
        Mesh m;
        Batches parts;
        const Frame f{m,base,ux,uz,&parts};
        constexpr int rows=7;
        const float h=gateHigh/rows,v=front+.20f;
        for(int k=0;k<rows;k++) {
            const float y=h*k+.01f;
            const bool glass=k==3;
            if(!glass) {
                f.box(0,y,v,2*gateWide-.03f,h-.012f,.045f,{.085f,.090f,.100f});
                for(int a=0;a<4;a++) f.box(-gateWide+gateWide*(a+.5f)/2,y+.10f,v-.024f,gateWide/2-.20f,h-.21f,.014f,{.066f,.070f,.078f});
            } else {
                for(float q:{0.f,h-.09f}) f.box(0,y+q,v,2*gateWide-.03f,.078f,.045f,{.085f,.090f,.100f});
                for(int a=0;a<=4;a++) f.box(std::clamp(-gateWide+gateWide*a/2.f,-gateWide+.07f,gateWide-.07f),y,v,.12f,h-.012f,.045f,{.085f,.090f,.100f});
                // Frosted plastic lets the day through.
                for(int a=0;a<4;a++) f.box(-gateWide+gateWide*(a+.5f)/2,y+.07f,v,gateWide/2-.10f,h-.15f,.012f,{.50f,.54f,.56f});
            }
            for(float u:{-gateWide+.12f,-1.1f,1.1f,gateWide-.12f}) {f.box(u,y-.05f,v-.034f,.07f,.10f,.022f,pale); Scenery::rod(f,{u-.035f,y,v-.045f},{u+.035f,y,v-.045f},.010f,pale);}
        }
        f.box(0,-.015f,v,2*gateWide-.03f,.03f,.055f,rubber);
        f.box(0,.80f,v-.045f,.22f,.05f,.05f,rubber);
        auto flat=s.Entity_CreateMaterial("Hall door");
        Circuit::finish(*s.materials.GetComponent(flat),.5f);
        whole(s,m,flat,"Hall door");
    }
    void show(Scene &s,bool on) {
        shown=on;
        for(auto id:things) if(auto *o=s.objects.GetComponent(id)) o->SetRenderable(on);
        for(size_t k=0;k<lamps.size();k++) s.lights.GetComponent(lamps[k])->intensity=on?power[k]:0;
        // No sun reaches the room, so nothing outside has to cast a shadow.
        for(size_t k=0;k<s.lights.GetCount();k++) if(auto &sun=s.lights[k];sun.GetType()==wi::scene::LightComponent::DIRECTIONAL && on!=!sun.IsCastingShadow()) {
            sun.SetCastShadow(!on);
            if(on) {day=sun.intensity; sun.intensity=0;} else sun.intensity=day;
        }
        place(s);
        tell(s);
    }
    // Adds four to the wetness that Mood.h puts into the sky. Game/Surround.hlsli then lights what stands in here by itself.
    void tell(Scene &s) const {
        auto &wet=s.weathers[0].zenith.x;
        wet=(wet>3.5f?wet-4:wet)+(shown?4.f:0.f);
    }
    void place(Scene &s) {
        if(!plate) return;
        auto &round=*s.transforms.GetComponent(plate);
        round.ClearTransform();
        round.RotateRollPitchYaw(P{0,yaw()+turn,0});
        round.Translate(at(plateU,0,plateV));
    }
    // The car on the plate.
    Garage::Pose pose(Garage::Pose p) const {
        const P c=at(plateU,plateHigh,plateV);
        p.x=c.x; p.z=c.z; p.y=c.y; p.yaw=yaw()+turn;
        p.roadPitch=p.roadRoll=p.pitch=p.roll=p.angle=p.nod=p.lean=p.heat=p.heave=0; p.rest=1; p.braking=false;
        return p;
    }
    // Ribbed sheet with a row of bolts. It carries the car round.
    void disc(Scene &s) {
        Mesh m;
        Batches parts;
        const Frame f{m,{0,0,0},1,0,&parts};
        Scenery::lathe(f,0,0,{{2.895f,.050f},{2.895f,.062f},{1.45f,.064f},{0,.064f}},{.115f,.118f,.124f},Scenery::Plain,72);
        for(int k=0;k<36;k++) {
            const float a=.17453293f*k,c=cosf(a),q=sinf(a),in=k%3?k%3==1?1.5f:.9f:.4f;
            Scenery::beam(f,{in*c,.064f,in*q},{2.80f*c,.064f,2.80f*q},{-q*.008f,0,c*.008f},{0,.0025f,0},{.34f,.35f,.36f},Scenery::Plain,false);
            const float b=a+.0872665f;
            Scenery::lathe(f,2.84f*cosf(b),2.84f*sinf(b),{{.016f,.062f},{.014f,.068f},{0,.069f}},pale,Scenery::Plain,6);
        }
        auto flat=s.Entity_CreateMaterial("Hall plate");
        Circuit::finish(*s.materials.GetComponent(flat),.42f);
        Scenery::furnish(s,m,flat,parts,1);
        plate=whole(s,m,flat,"Hall plate");
    }
    // chosen is the circuit on the menu. Its picture is lit, the other one is dim.
    void tick(Scene &s,int chosen,float dt) {
        if(!shown) return;
        turn+=dt*.20f;
        if(turn>6.2831853f) turn-=6.2831853f;
        place(s);
        tell(s);
        for(int k=0;k<2;k++) {
            auto &mat=*s.materials.GetComponent(screen[k]);
            const float want=k==chosen?1.15f:.16f,now=mat.emissiveColor.w;
            mat.SetEmissiveColor({1,1,1,now+(want-now)*(1-expf(-6*dt))});
        }
    }
};
}
