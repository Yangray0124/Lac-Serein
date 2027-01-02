#pragma once
#include "Sectors.h"
#include <array>
#include <fstream>
#include <vector>

namespace alpine {
// Alignment of the railway and the cable car from Tools/transit.py, and the openings of the tunnels.
struct Transit {
    using P=DirectX::XMFLOAT3;
    // A tunnel mouth: distance along the line and the direction in which the tunnel runs.
    struct Gate { float s; int way; };
    struct Pier { int bridge; float s,foot; };
    // Rope support: place, height of the ground below it and distance along the rope line.
    struct Post { P at; float ground,s; };
    static constexpr float step=2;
    // Inside of the tunnels, measured from rail level.
    static constexpr float bore=2.75f, spring=3, fill=8.4f, retain=6.7f;
    std::vector<P> rail;
    std::vector<Gate> gates;
    std::vector<Pier> piers;
    std::vector<Post> posts;
    std::vector<DirectX::XMFLOAT2> yard;
    // Grid spacing in Sites.bin, one point in every cell of finely split ground, and the number of extra triangles.
    static constexpr float fine=.25f;
    std::map<std::pair<int,int>,P> detail;
    size_t added=0;

    void load() {
        std::ifstream in("Serein/Transit.bin",std::ios::binary);
        in.exceptions(std::ios::failbit|std::ios::badbit);
        auto block=[&](size_t stride) {
            uint32_t n=0;
            in.read((char*)&n,4);
            if(!n || n>100000 || n%stride) throw std::runtime_error("Invalid transit data");
            std::vector<float> data(n);
            in.read((char*)data.data(),n*4ull);
            return data;
        };
        auto line=block(3),mouths=block(2),stands=block(3),table=block(4),edge=block(2);
        for(size_t i=0;i<line.size();i+=3) rail.push_back({line[i],line[i+1],line[i+2]});
        for(size_t i=0;i<mouths.size();i+=2) gates.push_back({mouths[i],mouths[i+1]>0?1:-1});
        for(size_t i=0;i<stands.size();i+=3) piers.push_back({int(stands[i]),stands[i+1],stands[i+2]});
        for(size_t i=0;i<table.size();i+=4) {
            Post p{{table[i],table[i+1],table[i+2]},table[i+3],0};
            if(!posts.empty()) p.s=hypotf(p.at.x-posts[0].at.x,p.at.z-posts[0].at.z);
            posts.push_back(p);
        }
        for(size_t i=0;i<edge.size();i+=2) yard.push_back({edge[i],edge[i+1]});
        if(gates.size()!=4 || posts.size()<2) throw std::runtime_error("Incomplete transit data");
    }
    float length() const {return step*(rail.size()-1);}
    P at(float s) const {
        float k=std::clamp(s/step,0.f,float(rail.size()-1)-.001f);
        size_t i=size_t(k);
        float t=k-i;
        const P a=rail[i],b=rail[i+1];
        return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
    }
    // Horizontal direction of travel.
    P way(float s) const {
        s=std::clamp(s,2.f,length()-2);
        P a=at(s-2),b=at(s+2);
        float d=hypotf(b.x-a.x,b.z-a.z);
        return {(b.x-a.x)/d,0,(b.z-a.z)/d};
    }
    // A point beside the track. Positive v lies on the +v side of a Scenery frame that looks along the line.
    P beside(float s,float v,float lift) const {
        P p=at(s),d=way(s);
        return {p.x-d.z*v,p.y+lift,p.z+d.x*v};
    }
    // How far a point lies inside the nearest tunnel. Negative in the open.
    float depth(float s) const {
        if(s<gates[0].s) return gates[0].s-s;
        if(s>gates[3].s) return s-gates[3].s;
        if(s>gates[1].s && s<gates[2].s) return std::min(s-gates[1].s,gates[2].s-s);
        return s<gates[1].s?-std::min(s-gates[0].s,gates[1].s-s):-std::min(s-gates[2].s,gates[3].s-s);
    }
    // Rope height. Every span hangs in a parabola, and the rope runs level inside the stations.
    float rope(float s) const {
        if(s<=0) return posts.front().at.y;
        if(s>=posts.back().s) return posts.back().at.y;
        size_t k=1;
        while(s>posts[k].s) k++;
        const auto &a=posts[k-1],&b=posts[k];
        float t=(s-a.s)/(b.s-a.s);
        return a.at.y+(b.at.y-a.at.y)*t-.00034f*(s-a.s)*(b.s-s);
    }
    P along() const {
        const auto &a=posts.front(),&b=posts.back();
        return {(b.at.x-a.at.x)/b.s,0,(b.at.z-a.at.z)/b.s};
    }

    // Splits triangles at the edges for which want(start,end,middle) is true. It may also move the middle.
    template<class Want> static void divide(SceneMesh &m,std::vector<unsigned> &patch,int passes,Want want) {
        while(passes--) {
            // Both triangles beside an edge take the same decision, so no gaps open.
            std::map<std::pair<unsigned,unsigned>,unsigned> middle;
            auto halve=[&](unsigned a,unsigned b) {
                const std::pair<unsigned,unsigned> key=std::minmax(a,b);
                auto it=middle.find(key);
                if(it!=middle.end()) return it->second;
                const P p=m.vertex_positions[key.first],q=m.vertex_positions[key.second];
                P c{(p.x+q.x)/2,(p.y+q.y)/2,(p.z+q.z)/2};
                unsigned id=~0u;
                if(want(p,q,c)) {
                    id=unsigned(m.vertex_positions.size());
                    const P n=m.vertex_normals[key.first],o=m.vertex_normals[key.second];
                    P mean;
                    XMStoreFloat3(&mean,XMVector3Normalize(XMLoadFloat3(&n)+XMLoadFloat3(&o)));
                    m.vertex_positions.push_back(c);
                    m.vertex_normals.push_back(mean);
                    m.vertex_tangents.push_back(XMFLOAT4(m.vertex_tangents[key.first]));
                    const auto t=m.vertex_uvset_0[key.first],u=m.vertex_uvset_0[key.second];
                    m.vertex_uvset_0.push_back({(t.x+u.x)/2,(t.y+u.y)/2});
                    const uint32_t x=m.vertex_colors[key.first],y=m.vertex_colors[key.second];
                    m.vertex_colors.push_back(((x>>1)&0x7f7f7f7fu)+((y>>1)&0x7f7f7f7fu));
                }
                middle[key]=id;
                return id;
            };
            std::vector<unsigned> next;
            for(size_t i=0;i<patch.size();i+=3) {
                unsigned v[]={patch[i],patch[i+1],patch[i+2]};
                unsigned e[]={halve(v[0],v[1]),halve(v[1],v[2]),halve(v[2],v[0])};
                const int cuts=(e[0]!=~0u)+(e[1]!=~0u)+(e[2]!=~0u);
                if(!cuts) {next.insert(next.end(),{v[0],v[1],v[2]});continue;}
                if(cuts==3) {next.insert(next.end(),{v[0],e[0],e[2],e[0],v[1],e[1],e[2],e[1],v[2],e[0],e[1],e[2]});continue;}
                // Turn the triangle until the first edge is cut and the last one is not.
                while(e[0]==~0u || e[2]!=~0u) {std::rotate(v,v+1,v+3);std::rotate(e,e+1,e+3);}
                if(cuts==1) next.insert(next.end(),{v[0],e[0],v[2],e[0],v[1],v[2]});
                else next.insert(next.end(),{e[0],v[1],e[1],v[0],e[0],e[1],v[0],e[1],v[2]});
            }
            const bool done=next.size()==patch.size();
            patch=std::move(next);
            if(done) break;
        }
    }
    // Finished ground of every building site. Triangles are split wherever they stray more than a few centimetres from it,
    // so kerbs, walls and banks meet the grass in a clean line.
    static constexpr unsigned gone=~0u;
    // Takes the triangles with a corner in some area out of a mesh. They leave gaps, which close() removes.
    template<class In> static std::vector<unsigned> cut(SceneMesh &m,In in) {
        constexpr size_t part=3*65536;
        std::vector<std::vector<size_t>> found((m.indices.size()+part-1)/part);
        each(found.size(),[&](size_t k) {
            for(size_t i=k*part;i<std::min(m.indices.size(),(k+1)*part);i+=3) {
                const unsigned *v=&m.indices[i];
                if(v[0]!=gone && (in(m.vertex_positions[v[0]]) || in(m.vertex_positions[v[1]]) || in(m.vertex_positions[v[2]]))) found[k].push_back(i);
            }
        });
        std::vector<unsigned> out;
        for(auto &list:found) for(size_t i:list) for(int j=0;j<3;j++) {out.push_back(m.indices[i+j]); m.indices[i+j]=gone;}
        return out;
    }
    static void close(SceneMesh &m) {
        m.indices.erase(std::remove(m.indices.begin(),m.indices.end(),gone),m.indices.end());
        m.subsets[0].indexCount=uint32_t(m.indices.size());
    }
    void grade(SceneMesh &m) {
        std::ifstream in("Serein/Sites.bin",std::ios::binary);
        in.exceptions(std::ios::failbit|std::ios::badbit);
        uint32_t count=0;
        in.read((char*)&count,4);
        if(!count || count>64) throw std::runtime_error("Invalid building sites");
        const size_t before=m.indices.size();
        while(count--) {
            P low{};
            uint32_t n[2]{};
            in.read((char*)&low.x,4); in.read((char*)&low.z,4); in.read((char*)n,8);
            if(n[0]<2 || n[1]<2 || n[0]>4096 || n[1]>4096) throw std::runtime_error("Invalid building site");
            std::vector<float> level(size_t(n[0])*n[1]);
            in.read((char*)level.data(),level.size()*4);
            const float wide=(n[0]-1)*fine,deep=(n[1]-1)*fine;
            auto within=[&](P p,float edge) {return p.x>low.x+edge && p.z>low.z+edge && p.x<low.x+wide-edge && p.z<low.z+deep-edge;};
            auto height=[&](P p) {
                const float u=std::clamp((p.x-low.x)/fine,0.f,n[0]-1.001f),v=std::clamp((p.z-low.z)/fine,0.f,n[1]-1.001f);
                const size_t i=size_t(u),j=size_t(v);
                const float s=u-i,t=v-j,*row=&level[j*n[0]+i],*next=row+n[0];
                return (row[0]*(1-s)+row[1]*s)*(1-t)+(next[0]*(1-s)+next[1]*s)*t;
            };
            std::vector<unsigned> patch=cut(m,[&](const P &p) {return within(p,0);});
            divide(m,patch,6,[&](P p,P q,P &c) {
                const float l=hypotf(p.x-q.x,p.z-q.z);
                if(l<.34f || !within(c,.3f)) return false;
                const float side=std::min(l*.3f,.9f),x=(q.z-p.z)/l*side,z=(p.x-q.x)/l*side;
                float stray=0;
                // Beside the edge as well, for changes in the middle of a large triangle.
                const int steps=std::max(2,int(l/.3f));
                for(int k=1;k<steps;k++) for(int w=-1;w<=1;w++) {
                    const float t=float(k)/steps;
                    P s{p.x+(q.x-p.x)*t+x*w,p.y+(q.y-p.y)*t,p.z+(q.z-p.z)*t+z*w};
                    if(!within(s,0)) continue;
                    // Off the edge only the bend counts, not the slope across it.
                    const P o{s.x-2*x*w,0,s.z-2*z*w};
                    stray=std::max(stray,fabsf((w && within(o,0)?(height(s)+height(o))/2:height(s))-s.y));
                }
                if(stray<.045f) return false;
                c.y=height(c);
                return true;
            });
            std::map<unsigned,P> normals;
            for(auto i:patch) if(within(m.vertex_positions[i],7)) normals[i]={0,0,0};
            for(size_t i=0;i<patch.size();i+=3) {
                const XMVECTOR a=XMLoadFloat3(&m.vertex_positions[patch[i]]),b=XMLoadFloat3(&m.vertex_positions[patch[i+1]]),c=XMLoadFloat3(&m.vertex_positions[patch[i+2]]);
                XMVECTOR n=XMVector3Cross(b-a,c-a);
                if(XMVectorGetY(n)<0) n=-n;
                for(int j=0;j<3;j++) if(auto it=normals.find(patch[i+j]);it!=normals.end()) XMStoreFloat3(&it->second,XMLoadFloat3(&it->second)+n);
                const P p=m.vertex_positions[patch[i]];
                auto &spot=detail[{int(floorf(p.x/12)),int(floorf(p.z/12))}];
                spot=p;
            }
            for(auto &[i,n]:normals) XMStoreFloat3(&m.vertex_normals[i],XMVector3Normalize(XMLoadFloat3(&n)+XMVectorSet(0,1e-5f,0,0)));
            m.indices.insert(m.indices.end(),patch.begin(),patch.end());
        }
        close(m);
        added=(m.indices.size()-before)/3;
    }

    // Cuts the ground at every mouth. The coarse triangles are split first, so the step behind the headwall is sharp and
    // stays inside the masonry, and the triangles across the track can go.
    void open(SceneMesh &m) const {
        struct Local { float s,y,v; };
        for(const auto &g:gates) {
            const P mouth=at(g.s),d=way(g.s);
            auto local=[&](P p) {
                float s=((p.x-mouth.x)*d.x+(p.z-mouth.z)*d.z);
                P c=at(g.s+s),e=way(g.s+s);
                return Local{s*g.way,p.y-c.y,(p.z-c.z)*e.x-(p.x-c.x)*e.z};
            };
            auto inside=[](Local q) {return q.s>-21 && q.s<14 && fabsf(q.v)<13;};
            std::vector<unsigned> patch=cut(m,[&](const P &p) {return fabsf(p.x-mouth.x)<36 && fabsf(p.z-mouth.z)<36;});
            divide(m,patch,7,[&](P p,P q,P &c) {
                const auto l=local(c);
                const bool sharp=fabsf(l.s)<2.6f || (l.s>0 && fabsf(fabsf(l.v)-retain)<1.6f);
                return inside(l) && hypotf(p.x-q.x,p.z-q.z)>(sharp?.42f:1.2f);
            });
            std::map<unsigned,XMFLOAT3> normals;
            for(auto i:patch) {
                auto &p=m.vertex_positions[i];
                const auto l=local(p);
                if(!inside(l)) continue;
                const float level=p.y-l.y;
                if(l.s<.55f) p.y=std::min(p.y,level-1.05f+std::max(fabsf(l.v)-3.3f,0.f)*3.2f);
                else if(fabsf(l.v)<retain) p.y=std::max(p.y,level+fill);
                normals[i]={0,0,0};
            }
            std::vector<unsigned> kept;
            for(size_t i=0;i<patch.size();i+=3) {
                Local q[3];
                for(int j=0;j<3;j++) q[j]=local(m.vertex_positions[patch[i+j]]);
                const float v=(q[0].v+q[1].v+q[2].v)/3;
                bool front=std::min({q[0].s,q[1].s,q[2].s})<.55f,back=std::max({q[0].s,q[1].s,q[2].s})>=.55f;
                if(front && back && fabsf(v)<bore+.2f && fabsf(q[0].s)<4) continue;
                kept.insert(kept.end(),patch.begin()+i,patch.begin()+i+3);
                XMVECTOR a=XMLoadFloat3(&m.vertex_positions[patch[i]]),b=XMLoadFloat3(&m.vertex_positions[patch[i+1]]),c=XMLoadFloat3(&m.vertex_positions[patch[i+2]]);
                XMVECTOR n=XMVector3Cross(b-a,c-a);
                if(XMVectorGetY(n)<0) n=-n;
                for(int j=0;j<3;j++) if(auto it=normals.find(patch[i+j]);it!=normals.end()) XMStoreFloat3(&it->second,XMLoadFloat3(&it->second)+n);
            }
            // The space of the train must be free from the open cutting to the lining.
            for(size_t i=0;i<kept.size();i+=3) {
                Local mean{};
                for(int j=0;j<3;j++) {auto l=local(m.vertex_positions[kept[i+j]]); mean.s+=l.s/3; mean.y+=l.y/3; mean.v+=l.v/3;}
                if(fabsf(mean.s)<12 && fabsf(mean.v)<1.7f && mean.y>-.3f && mean.y<5.2f) throw std::runtime_error("Ground left in a tunnel mouth");
            }
            for(auto &[i,n]:normals) XMStoreFloat3(&m.vertex_normals[i],XMVector3Normalize(XMLoadFloat3(&n)+XMVectorSet(0,1e-5f,0,0)));
            m.indices.insert(m.indices.end(),kept.begin(),kept.end());
        }
        close(m);
    }
    // Ground beside these points keeps its full detail at any distance.
    std::vector<P> anchors(std::vector<P> road) const {
        for(const auto &g:gates) for(float s:{-9.f,0.f,9.f}) road.push_back(at(g.s+s));
        for(const auto &[cell,p]:detail) road.push_back(p);
        return road;
    }
};
}
