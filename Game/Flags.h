#pragma once
#include "Cloth.h"
#include "Scenery.h"

namespace alpine {
// Every flag of the scene, moved by the same wind as the trees. Builders call hoist(), create() turns the list into cloth.
struct Flags {
    using P=Scenery::P;
    using Mesh=wi::scene::MeshComponent;
    using Scene=wi::scene::Scene;
    // Picture in Serein/Boards.png: left, top, right, bottom in pixels. Drawn by boards() in Tools/race.py.
    struct Art { float x0,y0,x1,y1; };
    static constexpr float sheet=2048,sleep=420;
    static constexpr Art swiss{771,1603,1084,1916},checks{1090,1602,1566,1918},canton{1603,1603,2043,1896};
    // Hoist on the axis of the pole. On a carrier the points are in its own coordinates.
    struct Mast { P top,foot; float wide,pole; Art art; wi::ecs::Entity carrier; };
    static inline std::vector<Mast> masts;
    static void hoist(P top,P foot,float wide,Art art,float pole=.05f,wi::ecs::Entity carrier=wi::ecs::INVALID_ENTITY) {masts.push_back({top,foot,wide,pole,art,carrier});}

    struct Flag {
        Cloth cloth;
        Mast mast;
        wi::ecs::Entity mesh{},object{};
        P spot{};
        // Frames still to be sent, so that both buffers of the engine hold the same shape when a flag goes to sleep.
        mutable int fresh=3;
        std::vector<Mesh::Vertex_POS32W> pos;
        std::vector<Mesh::Vertex_NOR> nor;
        std::vector<Mesh::Vertex_TAN> tan;
    };
    std::vector<Flag> flags;
    wi::ecs::Entity material{};
    int awake=0;

    static P move(const XMFLOAT4X4 &m,P p) {P o; XMStoreFloat3(&o,XMVector3Transform(XMLoadFloat3(&p),XMLoadFloat4x4(&m))); return o;}
    static P along(P a,P b) {const P d=Cloth::add(b,a,-1); const float l=std::max(sqrtf(Cloth::dot(d,d)),1e-4f); return {d.x/l,d.y/l,d.z/l};}
    // Gusts of Game/Wind.hlsli without inertia, as felt by grass.
    static float gust(P at,P way,float speed,float time) {
        static constexpr float g[4][4]={{.08055f,.9394f,-.3429f,.19f},{.15325f,.8678f,.4969f,.17f},{.27318f,.7776f,-.6288f,.13f},{.52360f,.6216f,.7833f,.09f}},phase[]={1.9f,4.1f,2.6f,5.2f};
        float sum=0;
        for(int i=0;i<4;i++) sum+=g[i][3]*sinf(g[i][0]*((way.x*g[i][1]-way.z*g[i][2])*at.x+(way.x*g[i][2]+way.z*g[i][1])*at.z-speed*g[i][1]*time)+phase[i]);
        return sum;
    }
    // The cloth hangs on the lee side of its pole.
    static std::pair<P,P> ends(const Scene &s,const Mast &m,P way) {
        P a=m.top,b=m.foot;
        if(m.carrier!=wi::ecs::INVALID_ENTITY) {const auto &w=s.transforms.GetComponent(m.carrier)->world; a=move(w,a); b=move(w,b);}
        for(P *p:{&a,&b}) {p->x+=way.x*(m.pole+.03f); p->z+=way.z*(m.pole+.03f);}
        return {a,b};
    }
    static P heading(const Scene &s) {
        const auto &w=s.weathers[0].windDirection;
        const float l=std::max(hypotf(w.x,w.z),1e-4f);
        return {w.x/l,0,w.z/l};
    }
    void create(Scene &s) {
        using Mat=wi::scene::MaterialComponent;
        material=s.Entity_CreateMaterial("Flag cloth");
        auto &mat=*s.materials.GetComponent(material);
        Circuit::map(mat,Mat::BASECOLORMAP,"Boards.png");
        Circuit::map(mat,Mat::NORMALMAP,"Canvas_nor_gl.jpg");
        mat.textures[Mat::NORMALMAP].uvset=1;
        mat.SetNormalMapStrength(.35f);
        mat.SetRoughness(.82f);
        mat.SetReflectance(.02f);
        mat.SetDoubleSided(true);
        mat.userdata.x=0x464c4147u; // FLAG, light through the cloth in SurfacePolicy.hlsli
        Scenery::shaded.push_back(material);
        const P way=heading(s);
        flags.resize(masts.size());
        for(size_t k=0;k<masts.size();k++) {
            auto &f=flags[k];
            f.mast=masts[k];
            const auto [top,foot]=ends(s,f.mast,way);
            f.spot=top;
            const P d=Cloth::add(foot,top,-1);
            const float high=sqrtf(Cloth::dot(d,d));
            // Small flags need a finer net to fold at all.
            f.cloth.create(f.mast.wide,high,along(top,foot),{way.x*4,0,way.z*4},float(k)*1.7f,std::min(.105f,high/9));
            // Bring it into its natural shape before anybody looks.
            for(int n=0;n<120;n++) f.cloth.update(1/60.f,{way.x*4,0,way.z*4},along(top,foot));
            const auto &c=f.cloth;
            f.mesh=s.Entity_CreateMesh("Flag cloth");
            auto &m=*s.meshes.GetComponent(f.mesh);
            m.vertex_positions.assign(c.at.begin(),c.at.end());
            m.vertex_normals.assign(c.normal.begin(),c.normal.end());
            for(int j=0;j<=c.ny;j++) for(int i=0;i<=c.nx;i++) {
                const float u=float(i)/c.nx,v=float(j)/c.ny;
                m.vertex_uvset_0.push_back({(f.mast.art.x0+(f.mast.art.x1-f.mast.art.x0)*u)/sheet,(f.mast.art.y0+(f.mast.art.y1-f.mast.art.y0)*v)/sheet});
                m.vertex_uvset_1.push_back({u*f.mast.wide/.45f,v*high/.45f});
                m.vertex_tangents.push_back({way.x,0,way.z,1});
            }
            for(int j=0;j<c.ny;j++) for(int i=0;i<c.nx;i++) {
                const uint32_t a=c.id(i,j),b=c.id(i+1,j),e=c.id(i,j+1),g=c.id(i+1,j+1);
                // Alternate diagonals, so folds have no preferred direction.
                if((i+j)%2) m.indices.insert(m.indices.end(),{a,b,e,b,g,e}); else m.indices.insert(m.indices.end(),{a,b,g,a,g,e});
            }
            m.subsets.resize(1);
            m.subsets[0].materialID=material;
            m.subsets[0].indexCount=uint32_t(m.indices.size());
            m.SetQuantizedPositionsDisabled(true);
            m.SetDoubleSided(true);
            m.CreateRenderData();
            m.CreateStreamoutRenderData();
            f.object=s.Entity_CreateObject("Flag cloth");
            auto &o=*s.objects.GetComponent(f.object);
            o.meshID=f.mesh;
            o.draw_distance=1400;
            write(s,f);
        }
    }
    static void write(Scene &s,Flag &f) {
        const auto &c=f.cloth;
        const int n=c.count();
        f.pos.resize(n); f.nor.resize(n); f.tan.resize(n);
        P low{9e9f,9e9f,9e9f},high{-9e9f,-9e9f,-9e9f};
        for(int k=0;k<n;k++) {
            const P &p=c.at[k];
            f.pos[k].FromFULL(p,0);
            f.nor[k].FromFULL(c.normal[k]);
            const int i=k%(c.nx+1);
            const P d=Cloth::add(c.at[k+(i<c.nx?1:0)],c.at[k-(i>0?1:0)],-1);
            f.tan[k].FromFULL({d.x,d.y,d.z,1});
            low={std::min(low.x,p.x),std::min(low.y,p.y),std::min(low.z,p.z)};
            high={std::max(high.x,p.x),std::max(high.y,p.y),std::max(high.z,p.z)};
        }
        s.meshes.GetComponent(f.mesh)->aabb=wi::primitive::AABB(low,high);
        auto &tr=*s.transforms.GetComponent(f.object);
        tr.ClearTransform();
        tr.Translate(f.spot);
        tr.UpdateTransform();
    }
    void update(Scene &s,float dt,P eye) {
        const P way=heading(s);
        const float mean=s.weathers[0].windSpeed;
        awake=0;
        wi::jobsystem::context ctx;
        for(auto &f:flags) {
            const auto [top,foot]=ends(s,f.mast,way);
            // Felt wind of a flag on a boat.
            P own=dt>0?Cloth::add(top,f.spot,-1):P{};
            if(dt>0) own={own.x/dt,own.y/dt,own.z/dt};
            if(f.mast.carrier==wi::ecs::INVALID_ENTITY || Cloth::dot(own,own)>400) own={};
            const bool near_=hypotf(top.x-eye.x,top.z-eye.z)<sleep;
            if(near_) {f.fresh=3; awake++;}
            else if(f.fresh==0) continue;
            f.spot=top;
            const P down=along(top,foot);
            // A few metres above ground the wind is stronger than the mean near the grass.
            const float blow=near_?mean*1.12f*std::max(.15f,1+1.25f*gust(top,way,mean,s.time)):0;
            wi::jobsystem::Execute(ctx,[&s,&f,near_,dt,down,wind=P{way.x*blow-own.x,-own.y,way.z*blow-own.z}](wi::jobsystem::JobArgs) {
                if(near_ && dt>0) f.cloth.update(dt,wind,down);
                write(s,f);
            });
        }
        wi::jobsystem::Wait(ctx);
    }
    // Before the frame is drawn. The scene has already swapped the buffers of this frame and the last.
    void upload(const Scene &s) const {
        auto *device=wi::graphics::GetDevice();
        wi::graphics::CommandList cmd;
        for(auto &f:flags) {
            if(f.fresh==0) continue;
            f.fresh--;
            const auto &m=*s.meshes.GetComponent(f.mesh);
            if(!cmd.IsValid()) cmd=device->BeginCommandList();
            device->UpdateBuffer(&m.streamoutBuffer,f.pos.data(),cmd,m.so_pos.size,m.so_pos.offset);
            device->UpdateBuffer(&m.streamoutBuffer,f.nor.data(),cmd,m.so_nor.size,m.so_nor.offset);
            if(m.so_tan.IsValid()) device->UpdateBuffer(&m.streamoutBuffer,f.tan.data(),cmd,m.so_tan.size,m.so_tan.offset);
            const auto ready=wi::graphics::GPUBarrier::Buffer(&m.streamoutBuffer,wi::graphics::ResourceState::COPY_DST,wi::graphics::ResourceState::SHADER_RESOURCE);
            device->Barrier(&ready,1,cmd);
        }
    }
};
}
