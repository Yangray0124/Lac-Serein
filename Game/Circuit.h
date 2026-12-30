#pragma once
#include "Sectors.h"
#include <fstream>
#include <vector>

namespace alpine {
struct Circuit {
    using P=DirectX::XMFLOAT3;
    using Mesh=wi::scene::MeshComponent;
    std::vector<P> line, right;
    std::vector<float> arc;
    float travel=0;
    bool touring=false;
    static void map(wi::scene::MaterialComponent &mat,int slot,const std::string &name) {
        auto &tex=mat.textures[slot];
        tex.name="Serein/"+name;
        tex.resource=wi::resourcemanager::Load(tex.name);
        if(!tex.resource.IsValid() || !tex.resource.GetTexture().IsValid())
            throw std::runtime_error("Missing map "+tex.name);
        mat.SetDirty();
    }
    P at(size_t i,float side,float lift) const {
        i%=line.size();
        auto p=line[i], n=right[i];
        return {p.x+n.x*side,p.y+lift,p.z+n.z*side};
    }
    static void quad(Mesh &m,P a,P b,P c,P d,P color,float u=1,float v=0,float end=1) {
        using namespace DirectX;
        auto i=uint32_t(m.vertex_positions.size());
        XMVECTOR tangent=XMVector3Normalize(XMLoadFloat3(&b)-XMLoadFloat3(&a));
        XMVECTOR normal=XMVector3Normalize(XMVector3Cross(XMLoadFloat3(&c)-XMLoadFloat3(&a),tangent));
        XMFLOAT3 n;
        XMFLOAT4 t;
        XMStoreFloat3(&n,normal);
        XMStoreFloat4(&t,XMVectorSetW(tangent,-1));
        for(auto p:{a,b,c,d}) {
            m.vertex_positions.push_back(p);
            m.vertex_normals.push_back(n);
            m.vertex_tangents.push_back(t);
            m.vertex_colors.push_back(wi::Color::fromFloat3(color).rgba);
        }
        m.vertex_uvset_0.insert(m.vertex_uvset_0.end(),{{0,v},{u,v},{0,end},{u,end}});
        m.indices.insert(m.indices.end(),{i,i+1,i+2,i+2,i+1,i+3});
    }
    // The terrain needs the centreline before the road mesh is built.
    void load() {
        std::ifstream in("Serein/Circuit.bin",std::ios::binary|std::ios::ate);
        in.exceptions(std::ios::failbit|std::ios::badbit);
        auto bytes=std::streamoff(in.tellg());
        if(bytes!=6144*sizeof(P)) throw std::runtime_error("Circuit data mismatch");
        line.resize(6144);
        in.seekg(0);
        in.read(reinterpret_cast<char*>(line.data()),bytes);
        const size_t count=line.size();
        arc.push_back(0);
        double length=0;
        for(size_t i=0;i<count;i++) {
            auto a=line[(i+count-1)%count],b=line[(i+1)%count],p=line[i];
            float d=hypotf(b.x-a.x,b.z-a.z);
            if(!(d>.1f)) throw std::runtime_error("Degenerate circuit tangent");
            right.push_back({(b.z-a.z)/d,0,(a.x-b.x)/d});
            length+=hypotf(b.x-p.x,b.z-p.z);
            arc.push_back(float(length));
        }
    }
    void create(wi::scene::Scene &s) {
        using Mat=wi::scene::MaterialComponent;
        if(line.empty()) throw std::runtime_error("Circuit is not loaded");
        const size_t count=line.size();
        auto road=s.Entity_CreateMaterial("Weathered asphalt");
        auto &tar=*s.materials.GetComponent(road);
        map(tar,Mat::BASECOLORMAP,"diff.jpg");
        map(tar,Mat::NORMALMAP,"nor_gl.jpg");
        map(tar,Mat::SURFACEMAP,"arm.jpg");
        tar.SetOcclusionEnabled_Primary(true);
        tar.SetNormalMapStrength(.43f);
        tar.SetRoughness(.94f);
        tar.SetUseVertexColors(true);
        tar.userdata.x=0x41535048u; // ASPH, secondary wear projection
        auto trim=s.Entity_CreateMaterial("Markings and concrete");
        shaded={road,trim};
        auto &paint=*s.materials.GetComponent(trim);
        paint.SetUseVertexColors(true);
        paint.SetRoughness(.73f);
        paint.userdata.x=0x5241494cu; // RAIL
        paint.SetDoubleSided(true);
        Mesh m;
        m.SetQuantizedPositionsDisabled(true);
        m.SetDoubleSided(true);
        m.subsets.resize(2);
        m.subsets[0].materialID=road;
        m.subsets[1].materialID=trim;
        // Wrap a whole number of repeats around the lap. Rebase V per segment
        // for half precision UVs while keeping adjacent endpoints continuous.
        float repeats=roundf(arc.back()/3.38f);
        for(size_t i=0;i<count;i++) {
            float origin=floorf(arc[i]*repeats/arc.back());
            constexpr float cuts[]={-6,-3.85f,-3,-2.15f,0,2.15f,3,3.85f,6};
            for(int j=0;j<8;j++) {
                float l=cuts[j],r=cuts[j+1];
                quad(m,at(i,l,0),at(i,r,0),at(i+1,l,0),at(i+1,r,0),{1,1,1});
                for(int k=0;k<4;k++) {
                    auto idx=m.vertex_positions.size()-4+k;
                    P p=m.vertex_positions[idx];
                    float x=(k%2?r:l),d=arc[i+k/2];
                    float wash=sinf(p.x*.19f+p.z*.071f)+.52f*sinf(p.z*.45f-p.x*.25f);
                    float rut=std::max(0.f,1.f-fabsf(fabsf(fabsf(x)-3.f)-.85f)*1.35f);
                    float shade=.68f+.043f*wash+.042f*sinf(p.z*.036f-p.x*.042f)
                                -rut*(.069f+.03f*sinf(.12f*p.x+.31f*p.z));
                    m.vertex_colors[idx]=wi::Color::fromFloat3({shade,shade,shade*.985f}).rgba;
                    m.vertex_uvset_0[idx]={x*.316f+.24f*wash+.062f*sinf(p.z*.92f+p.x*.4f),
                        d*repeats/arc.back()-origin+.21f*sinf(p.x*.42f-p.z*.21f)+.083f*x};
                }
            }
        }
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        m.subsets[1].indexOffset=m.subsets[0].indexCount;
        P white{.83f,.81f,.72f}, stone{.28f,.29f,.30f}, steel{.39f,.42f,.43f};
        float postAt=0;
        const float period=arc.back()/roundf(arc.back()/12.f);
        for(size_t i=0;i<count;i++) {
            bool post=arc[i]>=postAt;
            if(post) postAt+=3.9f;
            bool bridge=i<90 || i>=count-90;
            auto strip=[&](float a,float b,float y,float z,P rgb) {
                quad(m,at(i,a,y),at(i,b,z),at(i+1,a,y),at(i+1,b,z),rgb);
            };
            // Clip the 4 m painted dashes to each road segment.
            float start=floorf(arc[i]/period)*period;
            for(float mark=start;mark<arc[i+1];mark+=period) {
                float a=std::max(arc[i],mark),b=std::min(arc[i+1],mark+4);
                if(b-a<.001f) continue;
                auto edge=[&](float d,float offset) {
                    float t=(d-arc[i])/(arc[i+1]-arc[i]);
                    auto p=at(i,offset,.018f),q=at(i+1,offset,.018f);
                    return P{p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t,p.z+(q.z-p.z)*t};
                };
                quad(m,edge(a,-.07f),edge(a,.07f),edge(b,-.07f),edge(b,.07f),white);
            }
            for(int sgn:{-1,1}) {
                float side=float(sgn);
                strip(side*5.34f,side*5.51f,.02f,.02f,white);
                // Sloped aggregate shoulder with a separate dark drainage channel.
                P edge=bridge?stone:P{.265f,.241f,.208f};
                strip(side*6,side*6.6f,0,-.028f,edge);
                strip(side*6.6f,side*6.85f,-.028f,-.04f,bridge?stone:P{.145f,.139f,.122f});
                strip(side*6.85f,side*6.85f,-.04f,bridge?-1.65f:-.40f,stone);
                if(bridge || sgn==-1 || line[i].y>36) {
                    // Corrugated steel W-beam, folded return, posts and reflectors.
                    constexpr float y[]={.49f,.53f,.615f,.695f,.78f,.815f};
                    constexpr float x[]={6.47f,6.375f,6.458f,6.365f,6.46f,6.505f};
                    for(int j=0;j<5;j++)
                        strip(side*x[j],side*x[j+1],y[j],y[j+1],j==1||j==3?P{.195f,.22f,.23f}:steel);
                    if(post) {
                        auto plate=[&](float u,float v,float low,float high,float width,P color){
                            P p=at(i,u*side,0),q=at(i,v*side,0);
                            auto offset=[&](P r,float dy,float w){return P{r.x-right[i].z*w,r.y+dy,r.z+right[i].x*w};};
                            quad(m,offset(p,low,-width),offset(p,low,width),offset(q,high,-width),offset(q,high,width),color);
                        };
                        plate(6.51f,6.51f,-.14f,.79f,.072f,stone);
                        plate(6.35f,6.36f,.586f,.63f,.027f,{.092f,.115f,.12f});
                        if(int(postAt/3.9f)%4==0)
                            plate(6.352f,6.357f,.688f,.766f,.109f,side>0?white:P{.84f,.079f,.022f});
                    }
                }
            }
            if(bridge) {
                strip(6.85f,-6.85f,-1.65f,-1.65f,stone);
                if((i+24)%48==0) {
                    for(int j=0;j<16;j++) {
                        auto pier=[&](int k,float dy) {
                            float t=k*.39269908f;
                            return P{line[i].x+1.75f*cosf(t),dy,line[i].z+4.9f*sinf(t)};
                        };
                        quad(m,pier(j,-5),pier(j+1,-5),pier(j,line[i].y-1),pier(j+1,line[i].y-1),stone);
                    }
                }
            }
        }
        m.subsets[1].indexCount=uint32_t(m.indices.size())-m.subsets[1].indexOffset;
        Sectors{}.split(s,m,280,false);
    }
    std::vector<wi::ecs::Entity> shaded;
    P sample(float distance) const {
        float d=fmodf(distance,arc.back());
        size_t i=std::upper_bound(arc.begin(),arc.end(),d)-arc.begin()-1;
        P a=at(i,1.9f,1.55f),b=at(i+1,1.9f,1.55f);
        float t=(d-arc[i])/(arc[i+1]-arc[i]);
        return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
    }
};
}
