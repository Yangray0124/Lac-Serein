#pragma once
#include <runtime/Terrain.h>
#include <Utility/meshoptimizer/meshoptimizer.h>
#include <map>
namespace alpine {
using SceneMesh=wi::scene::MeshComponent;
using Entity=wi::ecs::Entity;
// Vertices flagged in fixed keep their exact position in every simplified level.
inline void simplify(SceneMesh &m,float ratio,float error,bool lock,const std::vector<unsigned char> &fixed={}) {
    if(!fixed.empty() && fixed.size()!=m.vertex_positions.size()) throw std::runtime_error("LOD lock mismatch");
    const auto base=m.subsets.front();
    std::vector<unsigned> out(base.indexCount);
    auto size=meshopt_simplifyWithAttributes(out.data(),m.indices.data(),base.indexCount,
        &m.vertex_positions[0].x,m.vertex_positions.size(),sizeof(DirectX::XMFLOAT3),
        static_cast<const float*>(nullptr),0,nullptr,0,fixed.empty()?nullptr:fixed.data(),
        size_t(base.indexCount*ratio)/3*3,error,lock?meshopt_SimplifyLockBorder:0,nullptr);
    if(!size || size%3) throw std::runtime_error("Invalid LOD");
    m.subsets_per_lod=1;
    auto &subset=m.subsets.emplace_back();
    subset.materialID=base.materialID;
    subset.indexOffset=uint32_t(m.indices.size());
    subset.indexCount=uint32_t(size);
    m.indices.insert(m.indices.end(),out.begin(),out.begin()+size);
}

// Use a common source for all border positions and normals. Retain material
// subsets for buildings, lock terrain edges in every simplification pass.
struct Sectors {
    std::vector<runtime::Terrain> tiles;
    // The deck clears the ground by 0.13 m, far less than the coarse LOD error.
    // Keep the terrain beside the road exact so distant levels cannot bury it.
    static constexpr float corridor=20;
    using Key=std::pair<int,int>;
    std::map<Key,std::vector<DirectX::XMFLOAT3>> roadside;
    static Key roadCell(float x,float z) {
        return {int(floorf(x/corridor)),int(floorf(z/corridor))};
    }
    bool nearRoad(DirectX::XMFLOAT3 p) const {
        auto [cx,cz]=roadCell(p.x,p.z);
        for(int z=cz-1;z<=cz+1;z++) for(int x=cx-1;x<=cx+1;x++) {
            auto it=roadside.find({x,z});
            if(it==roadside.end()) continue;
            for(auto q:it->second) if(hypotf(p.x-q.x,p.z-q.z)<corridor) return true;
        }
        return false;
    }
    void split(wi::scene::Scene &scene,SceneMesh &src,float span,bool land) {
        struct Cell { std::vector<unsigned> triangles; };
        std::map<Key,Cell> cells;
        for(unsigned i=0;i<src.indices.size();i+=3) {
            auto p=src.vertex_positions[src.indices[i]];
            cells[{int(floorf(p.x/span)),int(floorf(p.z/span))}].triangles.push_back(i);
        }
        std::vector<unsigned> remap(src.vertex_positions.size(),~0u);
        for(auto &[key,c]:cells) {
            Entity id=scene.Entity_CreateMesh(land?"Rock sector":"Village sector");
            auto &m=*scene.meshes.GetComponent(id);
            m.SetQuantizedPositionsDisabled(true);
            m.SetDoubleSided(!land);
            size_t slot=0,previous=~size_t(0);
            for(auto i:c.triangles) {
                while(slot<src.subsets.size() && i>=src.subsets[slot].indexOffset+src.subsets[slot].indexCount) ++slot;
                if(slot==src.subsets.size()) throw std::runtime_error("Missing sector material");
                if(previous!=slot) {
                    auto &part=m.subsets.emplace_back();
                    part.materialID=src.subsets[slot].materialID;
                    part.indexOffset=uint32_t(m.indices.size());
                    part.indexCount=0;
                    previous=slot;
                }
                for(unsigned j=i;j<i+3;++j) {
                    unsigned k=src.indices[j];
                    if(remap[k]==~0u) {
                        remap[k]=uint32_t(m.vertex_positions.size());
                        m.vertex_positions.push_back(src.vertex_positions[k]);
                        m.vertex_normals.push_back(src.vertex_normals[k]);
                        m.vertex_colors.push_back(src.vertex_colors[k]);
                        m.vertex_tangents.push_back(src.vertex_tangents[k]);
                        m.vertex_uvset_0.push_back(src.vertex_uvset_0[k]);
                    }
                    m.indices.push_back(remap[k]);
                }
                m.subsets.back().indexCount+=3;
            }
            for(auto i:c.triangles) for(unsigned j=i;j<i+3;++j) remap[src.indices[j]]=~0u;
            if(land) {
                auto &tile=tiles.emplace_back();
                tile.meshID=id;
                tile.materialID=m.subsets[0].materialID;
                tile.count=int(m.vertex_colors.size());
                tile.peak=1000;
                tile.colors.assign(m.vertex_colors.begin(),m.vertex_colors.end());
                std::vector<unsigned char> fixed;
                for(auto p:m.vertex_positions) fixed.push_back(nearRoad(p)?meshopt_SimplifyVertex_Lock:0);
                simplify(m,.31f,.002f,true,fixed);
                simplify(m,.085f,.008f,true,fixed);
                simplify(m,.035f,.013f,true,fixed);
            }
            m.CreateRenderData();
            auto obj=scene.Entity_CreateObject(land?"Rock sector":"Village sector");
            scene.objects.GetComponent(obj)->meshID=id;
        }
    }
    void create(wi::scene::Scene &s, runtime::Terrain &base,const std::vector<DirectX::XMFLOAT3> &road) {
        if(road.empty()) throw std::runtime_error("Terrain needs the road centreline");
        roadside.clear();
        for(auto p:road) roadside[roadCell(p.x,p.z)].push_back(p);
        // Moving the CPU mesh out first keeps references valid across registry growth.
        SceneMesh source=std::move(*s.meshes.GetComponent(base.meshID));
        for(size_t i=0;i<s.objects.GetCount();++i) if(s.objects[i].meshID==base.meshID) {
            s.Entity_Remove(s.objects.GetEntity(i));
            break;
        }
        s.Entity_Remove(base.meshID);
        base.meshID={};
        base.colors.clear();
        split(s,source,240,true);
    }
    void heightView(wi::scene::Scene &s,bool enabled) {
        for(auto &tile:tiles) tile.heightView(s,enabled);
    }
};
}
