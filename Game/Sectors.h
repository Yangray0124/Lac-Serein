#pragma once
#include "Quality.h"
#include <runtime/Terrain.h>
#include <Utility/meshoptimizer/meshoptimizer.h>
#include <map>
namespace alpine {
using SceneMesh=wi::scene::MeshComponent;
using Entity=wi::ecs::Entity;
// Four coarser levels for a mesh of many separate boards, boxes and bars with one subset per material. Most pieces are boxes
// whose 52 triangles draw edges rounded by a few millimetres. A simplifier cannot remove those one by one, so sides that
// are narrower than half a pixel go first, unless a piece has no wider ones. Round things and large shapes are left to the simplifier.
inline void pare(SceneMesh &m) {
    using P=DirectX::XMFLOAT3;
    // Sides narrower than this go, and pieces shorter than that. Narrow pieces go at three times the length: louvres and brackets.
    struct Level { float narrow,small,error; };
    static constexpr Level levels[]={{.038f,0,.022f},{.075f,.12f,.08f},{.15f,.30f,.20f},{.30f,.75f,.45f}};
    // Boxes, bars and single boards have at most this many triangles.
    static constexpr unsigned simple=60;
    const auto base=m.subsets;
    if(base.empty()) return;
    const auto *at=m.vertex_positions.data();
    std::vector<unsigned> root(m.vertex_positions.size());
    struct Piece { unsigned count=0; float widest=0; P low{9e9f,9e9f,9e9f},high{-9e9f,-9e9f,-9e9f}; };
    struct Shape { std::vector<unsigned> piece; std::vector<float> width,longest; std::vector<Piece> pieces; };
    std::vector<Shape> shapes(base.size());
    // Where two colours meet, as in the chequered line, the simplifier must not run one into the other.
    std::vector<unsigned char> seam(m.vertex_positions.size());
    auto apart=[&](unsigned a,unsigned b) {
        for(int k=0;k<24;k+=8) if(std::abs(int(m.vertex_colors[a]>>k&255)-int(m.vertex_colors[b]>>k&255))>40) return true;
        return false;
    };
    for(size_t q=0;q<base.size();q++) {
        const auto *from=m.indices.data()+base[q].indexOffset;
        const size_t n=base[q].indexCount;
        auto &shape=shapes[q];
        // Faces of one piece meet in the same places without sharing vertices.
        std::vector<unsigned> same(n);
        meshopt_generateShadowIndexBuffer(same.data(),from,n,&at[0].x,m.vertex_positions.size(),sizeof(P),sizeof(P));
        if(!m.vertex_colors.empty()) {
            for(size_t i=0;i<n;i++) if(apart(from[i],same[i])) seam[same[i]]=meshopt_SimplifyVertex_Protect;
            for(size_t i=0;i<n;i++) seam[from[i]]|=seam[same[i]];
        }
        for(auto i:same) root[i]=i;
        auto find=[&](unsigned i) {while(root[i]!=i) i=root[i]=root[root[i]]; return i;};
        for(size_t i=0;i<n;i+=3) {root[find(same[i])]=find(same[i+1]); root[find(same[i+1])]=find(same[i+2]);}
        std::map<unsigned,unsigned> number;
        for(size_t i=0;i<n;i+=3) {
            const unsigned k=number.emplace(find(same[i]),unsigned(shape.pieces.size())).first->second;
            if(k==shape.pieces.size()) shape.pieces.emplace_back();
            auto &piece=shape.pieces[k];
            const auto a=DirectX::XMLoadFloat3(at+from[i]),b=DirectX::XMLoadFloat3(at+from[i+1]),c=DirectX::XMLoadFloat3(at+from[i+2]);
            auto length=[](DirectX::XMVECTOR v) {return DirectX::XMVectorGetX(DirectX::XMVector3Length(v));};
            const auto ab=DirectX::XMVectorSubtract(b,a),ac=DirectX::XMVectorSubtract(c,a);
            const float longest=std::max({length(ab),length(ac),length(DirectX::XMVectorSubtract(c,b)),1e-6f});
            const float width=length(DirectX::XMVector3Cross(ab,ac))/longest;
            shape.piece.push_back(k); shape.width.push_back(width); shape.longest.push_back(longest);
            piece.count++; piece.widest=std::max(piece.widest,width);
            auto low=DirectX::XMLoadFloat3(&piece.low),high=DirectX::XMLoadFloat3(&piece.high);
            for(auto v:{a,b,c}) {low=DirectX::XMVectorMin(low,v); high=DirectX::XMVectorMax(high,v);}
            DirectX::XMStoreFloat3(&piece.low,low); DirectX::XMStoreFloat3(&piece.high,high);
        }
    }
    // Normal and place in the picture. Sliding a picture by a tenth of its width counts as 5 cm.
    std::vector<std::array<float,5>> traits(m.vertex_positions.size());
    for(size_t i=0;i<traits.size();i++) traits[i]={m.vertex_normals[i].x,m.vertex_normals[i].y,m.vertex_normals[i].z,m.vertex_uvset_0[i].x,m.vertex_uvset_0[i].y};
    for(const auto &level:levels) for(size_t q=0;q<base.size();q++) {
        auto part=base[q];
        const auto &shape=shapes[q];
        std::vector<unsigned> kept,out;
        for(size_t t=0;t<shape.piece.size();t++) {
            const auto &piece=shape.pieces[shape.piece[t]];
            const auto *from=m.indices.data()+part.indexOffset+t*3;
            if(piece.count<=simple) {
                const float whole=std::hypot(piece.high.x-piece.low.x,piece.high.y-piece.low.y,piece.high.z-piece.low.z);
                if(whole<level.small*(piece.widest<level.narrow?3.f:1.f)) continue;
                if(shape.width[t]<std::min(level.narrow,piece.widest*.6f)) continue;
                // The ends of a long bar are as wide as its sides, but only dots from here.
                if(level.small>0 && shape.longest[t]<std::min(level.small,whole*.3f)) continue;
                out.insert(out.end(),from,from+3);
            } else kept.insert(kept.end(),from,from+3);
        }
        if(!kept.empty()) {
            std::vector<unsigned> less(kept.size());
            less.resize(meshopt_simplifyWithAttributes(less.data(),kept.data(),kept.size(),&at[0].x,m.vertex_positions.size(),sizeof(P),
                traits[0].data(),sizeof(traits[0]),std::array<float,5>{.012f,.012f,.012f,.5f,.5f}.data(),5,seam.data(),0,level.error,
                meshopt_SimplifyErrorAbsolute|meshopt_SimplifyPermissive|meshopt_SimplifyPrune|meshopt_SimplifySparse,nullptr));
            out.insert(out.end(),less.begin(),less.end());
        }
        // All levels need the same number of subsets.
        if(out.empty()) out.assign(m.indices.begin()+part.indexOffset,m.indices.begin()+part.indexOffset+3);
        part.indexOffset=uint32_t(m.indices.size());
        part.indexCount=uint32_t(out.size());
        m.subsets.push_back(part);
        m.indices.insert(m.indices.end(),out.begin(),out.end());
    }
    m.subsets_per_lod=uint32_t(base.size());
}
// Two coarser levels for a mesh of many separate boards, boxes and bars with one subset per material. The rounds go first,
// then small parts.
inline void thin(SceneMesh &m) {
    const auto base=m.subsets;
    if(base.empty()) return;
    for(auto [ratio,error]:{std::pair{.34f,.022f},std::pair{.10f,.11f}}) for(auto part:base) {
        const auto *from=m.indices.data()+part.indexOffset;
        std::vector<unsigned> out(part.indexCount);
        auto size=meshopt_simplifyWithAttributes(out.data(),from,part.indexCount,&m.vertex_positions[0].x,m.vertex_positions.size(),sizeof(DirectX::XMFLOAT3),
            &m.vertex_normals[0].x,sizeof(DirectX::XMFLOAT3),std::array<float,3>{.012f,.012f,.012f}.data(),3,nullptr,
            size_t(part.indexCount*ratio)/3*3,error,meshopt_SimplifyErrorAbsolute|meshopt_SimplifyPermissive|meshopt_SimplifyPrune|meshopt_SimplifySparse,nullptr);
        if(!size) {out.assign(from,from+3); size=3;}
        part.indexOffset=uint32_t(m.indices.size());
        part.indexCount=uint32_t(size);
        m.subsets.push_back(part);
        m.indices.insert(m.indices.end(),out.begin(),out.begin()+size);
    }
    m.subsets_per_lod=uint32_t(base.size());
}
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
    void split(wi::scene::Scene &scene,SceneMesh &src,float span,bool land,bool road=false) {
        struct Cell { std::vector<unsigned> triangles; };
        std::map<Key,Cell> cells;
        for(unsigned i=0;i<src.indices.size();i+=3) {
            auto p=src.vertex_positions[src.indices[i]];
            cells[{int(floorf(p.x/span)),int(floorf(p.z/span))}].triangles.push_back(i);
        }
        std::vector<unsigned> remap(src.vertex_positions.size(),~0u);
        std::vector<Entity> made;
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
                        if(!src.vertex_uvset_1.empty()) m.vertex_uvset_1.push_back(src.vertex_uvset_1[k]);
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
            }
            made.push_back(id);
            if(road) Quality::roads.insert(id);
        }
        // References stay valid from here on: no more meshes are added.
        each(made.size(),[&](size_t k) {
            auto &m=*scene.meshes.GetComponent(made[k]);
            if(!land) return road?thin(m):pare(m);
            std::vector<unsigned char> fixed;
            for(auto p:m.vertex_positions) fixed.push_back(nearRoad(p)?meshopt_SimplifyVertex_Lock:0);
            simplify(m,.31f,.002f,true,fixed);
            simplify(m,.085f,.008f,true,fixed);
            simplify(m,.035f,.013f,true,fixed);
        });
        for(auto id:made) {
            if(!Quality::waits() || road) scene.meshes.GetComponent(id)->CreateRenderData();
            auto obj=scene.Entity_CreateObject(land?"Rock sector":"Village sector");
            auto &o=*scene.objects.GetComponent(obj);
            o.meshID=id;
            // Buildings change their level at 70, 135, 270 and 540 m, where the largest error is about half a pixel.
            // The road keeps the old, finer levels: its picture and its rubber show every shift.
            const float bias=land?0.f:road?.6f:2+log2f(span/280);
            o.lod_bias=bias;
            // The picture in the lake has a quarter of the size, so it gets a coarser copy of its own.
            o.SetNotVisibleInReflections(true);
            const auto mirror=scene.Entity_CreateObject(land?"Rock mirror":"Village mirror");
            auto &m=*scene.objects.GetComponent(mirror);
            m.meshID=id;
            m.lod_bias=bias+(land?1.f:road?2.f:2.6f);
            m.SetNotVisibleInMainCamera(true);
            m.SetCastShadow(false);
            if(!land) m.draw_distance=1200;
        }
    }
    // Reads a TRI1 file as runtime::Terrain::createIndexed does. That one also sends the whole land to the graphics card,
    // only for split() to replace it by its tiles a moment later.
    static void read(wi::scene::Scene &s,runtime::Terrain &base,const std::string &path) {
        using namespace DirectX;
        std::ifstream in(path,std::ios::binary);
        in.exceptions(std::ios::badbit|std::ios::failbit);
        struct Header { char magic[4]; uint32_t vertices,indices; float span; } header;
        in.read((char*)&header,sizeof header);
        if(memcmp(header.magic,"TRI1",4) || !header.vertices || header.vertices>16777216 || !header.indices || header.indices>100663296 ||
            header.indices%3 || !std::isfinite(header.span) || header.span<=0) throw std::runtime_error("Invalid indexed terrain: "+path);
        const size_t count=header.vertices,faces=header.indices/3;
        base.count=int(count);
        base.materialID=s.Entity_CreateMaterial("Terrain");
        auto &mat=*s.materials.GetComponent(base.materialID);
        mat.SetUseVertexColors(true);
        mat.SetRoughness(.94f);
        mat.SetCastShadow(true);
        base.meshID=s.Entity_CreateMesh("Terrain");
        auto &m=*s.meshes.GetComponent(base.meshID);
        m.SetQuantizedPositionsDisabled(true);
        m.vertex_positions.resize(count);
        m.vertex_colors.resize(count);
        m.indices.resize(header.indices);
        in.read((char*)m.vertex_positions.data(),count*sizeof(XMFLOAT3));
        in.read((char*)m.vertex_colors.data(),count*sizeof(uint32_t));
        in.read((char*)m.indices.data(),m.indices.size()*sizeof(uint32_t));
        m.vertex_normals.resize(count,XMFLOAT3{0,0,0});
        m.vertex_tangents.resize(count);
        m.vertex_uvset_0.resize(count);
        constexpr size_t part=65536;
        std::vector<XMFLOAT3> slope(faces);
        each((faces+part-1)/part,[&](size_t k) {
            for(size_t t=k*part;t<std::min(faces,(k+1)*part);t++) {
                const auto *ids=&m.indices[t*3];
                if(std::max({ids[0],ids[1],ids[2]})>=count) throw std::runtime_error("Terrain index out of range");
                const auto a=XMLoadFloat3(&m.vertex_positions[ids[0]]);
                const auto face=XMVector3Cross(XMLoadFloat3(&m.vertex_positions[ids[2]])-a,XMLoadFloat3(&m.vertex_positions[ids[1]])-a);
                if(!(XMVectorGetY(face)>0)) throw std::runtime_error("Invalid terrain winding");
                XMStoreFloat3(&slope[t],face);
            }
        });
        // In the order of the file, because the sum of floating point numbers depends on it.
        for(size_t t=0;t<faces;t++) for(int k=0;k<3;k++) {
            auto &normal=m.vertex_normals[m.indices[t*3+k]];
            XMStoreFloat3(&normal,XMLoadFloat3(&normal)+XMLoadFloat3(&slope[t]));
        }
        each((count+part-1)/part,[&](size_t k) {
            for(size_t i=k*part;i<std::min(count,(k+1)*part);i++) {
                auto &normal=m.vertex_normals[i];
                XMStoreFloat3(&normal,XMVector3Normalize(XMLoadFloat3(&normal)));
                XMStoreFloat4(&m.vertex_tangents[i],XMVectorSetW(XMVector3Normalize(XMVectorSet(normal.y,-normal.x,0,0)),1));
                const auto &p=m.vertex_positions[i];
                m.vertex_uvset_0[i]={.5f+p.x/header.span,.5f-p.z/header.span};
            }
        });
        base.peak=m.vertex_positions[0].y;
        for(auto &p:m.vertex_positions) base.peak=std::max(base.peak,p.y);
        m.subsets.resize(1);
        m.subsets[0].materialID=base.materialID;
        m.subsets[0].indexCount=header.indices;
    }
    static SceneMesh take(wi::scene::Scene &s,runtime::Terrain &base) {
        // Moving the CPU mesh out first keeps references valid across registry growth.
        SceneMesh source=std::move(*s.meshes.GetComponent(base.meshID));
        for(size_t i=0;i<s.objects.GetCount();++i) if(s.objects[i].meshID==base.meshID) {
            s.Entity_Remove(s.objects.GetEntity(i));
            break;
        }
        s.Entity_Remove(base.meshID);
        base.meshID={};
        base.colors.clear();
        return source;
    }
    void create(wi::scene::Scene &s, runtime::Terrain &base,const std::vector<DirectX::XMFLOAT3> &road) {
        if(road.empty()) throw std::runtime_error("Terrain needs the road centreline");
        roadside.clear();
        for(auto p:road) roadside[roadCell(p.x,p.z)].push_back(p);
        SceneMesh source=take(s,base);
        split(s,source,240,true);
    }
    void heightView(wi::scene::Scene &s,bool enabled) {
        for(auto &tile:tiles) tile.heightView(s,enabled);
    }
};
}
