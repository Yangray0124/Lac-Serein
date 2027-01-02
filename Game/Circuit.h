#pragma once
#include "Sectors.h"
#include "Drive.h"
#include <array>
#include <fstream>
#include <tuple>
#include <vector>

namespace alpine {
struct Circuit {
    using P=DirectX::XMFLOAT3;
    using Mesh=wi::scene::MeshComponent;
    std::vector<P> line, right;
    std::vector<float> arc;
    // Height of the guard rail at every point, left and right, 0 where a car may leave the road. From Tools/rails.py.
    std::vector<std::array<uint8_t,2>> rail;
    // Bridges in metres along the lap, from and to. The first circuit has one on both sides of its first metre.
    std::vector<std::array<float,2>> bridges;
    bool above(size_t i) const {
        if(Map::alps()) return i<90 || i>=line.size()-90;
        return std::any_of(bridges.begin(),bridges.end(),[&](auto &b) {return arc[i]>=b[0] && arc[i]<b[1];});
    }
    float travel=0;
    bool touring=false;
    // The line everybody drives, in metres right of the centre, and how much rubber lies on it, from 0 to 1.
    std::vector<float> ideal,rubber;
    void wear() {
        Track track;
        track.load(line,right,arc,Map::own("Race.bin").c_str());
        const int n=track.count();
        std::vector<float> hard(n);
        for(int i=0;i<n;i++) {
            // Tyres leave the most where they brake and turn.
            const float v=track.pace[i],next=track.value(track.pace,arc[i]+12),before=track.value(track.pace,arc[i]-12);
            hard[i]=.40f+.60f*ramp(5,30,hypotf(v*v*track.bend[i],v*(next-before)/24));
        }
        ideal=track.ideal;
        rubber.resize(n);
        for(int i=0;i<n;i++) {
            float sum=0;
            for(int k=-16;k<=16;k++) sum+=hard[track.wrap(i+k)];
            rubber[i]=sum/33;
        }
    }
    // Share of the paint that tyres have worn off or blackened at this distance from the centre.
    float worn(size_t i,float side) const {
        const float off=(side-ideal[i%ideal.size()])/1.75f;
        return rubber[i%rubber.size()]*expf(-off*off*off*off);
    }
    static void map(wi::scene::MaterialComponent &mat,int slot,const std::string &name) {
        auto &tex=mat.textures[slot];
        tex.name=Map::any(name);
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
        XMVECTOR normal=XMVector3Cross(XMLoadFloat3(&c)-XMLoadFloat3(&a),tangent);
        // Fans repeat a corner. Their fourth point still gives the plane.
        if(XMVectorGetX(XMVector3LengthSq(normal))<1e-9f) normal=XMVector3Cross(XMLoadFloat3(&d)-XMLoadFloat3(&a),XMLoadFloat3(&b)-XMLoadFloat3(&a));
        normal=XMVector3Normalize(normal);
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
    // A painted or metal face. The grain is laid flat on it in metres, so it has one size everywhere and runs on across joints.
    static void coat(Mesh &m,P a,P b,P c,P d,P color) {
        constexpr float size=1.2f;
        quad(m,a,b,c,d,color);
        const size_t from=m.vertex_positions.size()-4;
        const P n=m.vertex_normals[from];
        const int axis=fabsf(n.y)>.7f?1:fabsf(n.x)>fabsf(n.z)?0:2;
        XMFLOAT2 uv[4],low{1e9f,1e9f},high{-1e9f,-1e9f};
        for(int k=0;k<4;k++) {
            const P p=m.vertex_positions[from+k];
            uv[k]=axis==1?XMFLOAT2{p.x,p.z}:XMFLOAT2{axis?p.x:p.z,p.y};
            uv[k].x/=size; uv[k].y/=size;
            low={std::min(low.x,uv[k].x),std::min(low.y,uv[k].y)};
            high={std::max(high.x,uv[k].x),std::max(high.y,uv[k].y)};
        }
        // Far from the origin the coordinates lose precision. Whole repeats can go.
        if(std::max({-low.x,-low.y,high.x,high.y})>24) for(auto &q:uv) {q.x-=floorf(low.x); q.y-=floorf(low.y);}
        const XMVECTOR normal=XMLoadFloat3(&n),u=axis?XMVectorSet(1,0,0,0):XMVectorSet(0,0,1,0),v=axis==1?XMVectorSet(0,0,1,0):XMVectorSet(0,1,0,0);
        const XMVECTOR t=XMVector3Normalize(u-normal*XMVector3Dot(u,normal));
        XMFLOAT4 tangent;
        XMStoreFloat4(&tangent,XMVectorSetW(t,XMVectorGetX(XMVector3Dot(XMVector3Cross(normal,t),v))<0?-1.f:1.f));
        for(int k=0;k<4;k++) {m.vertex_uvset_0[from+k]=uv[k]; m.vertex_tangents[from+k]=tangent;}
    }
    // Scanned grain for coat(). The colour stays with the vertices. moving: the object travels, so its dirt must not slide over it.
    static void finish(wi::scene::MaterialComponent &mat,float rough,bool moving=false) {
        using Mat=wi::scene::MaterialComponent;
        map(mat,Mat::BASECOLORMAP,"Sheet_Diffuse.jpg");
        map(mat,Mat::NORMALMAP,"Sheet_nor_gl.jpg");
        map(mat,Mat::SURFACEMAP,"Sheet_arm.jpg");
        mat.SetUseVertexColors(true);
        mat.SetDoubleSided(true);
        mat.SetBaseColor({2,2,2,1});
        mat.SetRoughness(std::min(1.f,rough/.8f));
        mat.SetNormalMapStrength(moving?.35f:.9f);
        mat.userdata.x=0x434f4154u; // COAT
        mat.userdata.y=moving;
    }
    // The terrain needs the centreline before the road mesh is built.
    void load() {
        std::ifstream in(Map::own("Circuit.bin"),std::ios::binary|std::ios::ate);
        in.exceptions(std::ios::failbit|std::ios::badbit);
        auto bytes=std::streamoff(in.tellg());
        if(bytes!=6144*sizeof(P)) throw std::runtime_error("Circuit data mismatch");
        line.resize(6144);
        in.seekg(0);
        in.read(reinterpret_cast<char*>(line.data()),bytes);
        std::ifstream guard(Map::own("Rails.bin"),std::ios::binary);
        guard.exceptions(std::ios::failbit|std::ios::badbit);
        rail.resize(line.size());
        guard.read(reinterpret_cast<char*>(rail.data()),std::streamsize(rail.size()*2));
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
        if(Map::alps()) return;
        std::ifstream spans(Map::own("Bridges.bin"),std::ios::binary);
        if(!spans) throw std::runtime_error("Missing "+Map::own("Bridges.bin"));
        for(std::array<float,2> b;spans.read((char*)b.data(),8);) {
            if(!(b[0]>=0 && b[1]>b[0] && b[1]<=arc.back())) throw std::runtime_error("Invalid "+Map::own("Bridges.bin"));
            bridges.push_back(b);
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
        wear();
        auto trim=s.Entity_CreateMaterial("Markings and concrete");
        auto gravel=s.Entity_CreateMaterial("Shoulder"),cast=s.Entity_CreateMaterial("Bridge concrete");
        shaded={road,trim,gravel,cast};
        auto &paint=*s.materials.GetComponent(trim);
        finish(paint,.73f);
        paint.userdata.x=0x5241494cu; // RAIL
        for(auto [id,scan,tone]:{std::tuple{gravel,"gravel_ground_01_",XMFLOAT4{.95f,1.06f,1.42f,1}},std::tuple{cast,"concrete_wall_008_",XMFLOAT4{1.18f,1.30f,1.80f,1}}}) {
            auto &mat=*s.materials.GetComponent(id);
            map(mat,Mat::BASECOLORMAP,std::string(scan)+"Diffuse.jpg");
            map(mat,Mat::NORMALMAP,std::string(scan)+"nor_gl.jpg");
            map(mat,Mat::SURFACEMAP,std::string(scan)+"arm.jpg");
            mat.SetUseVertexColors(true); mat.SetDoubleSided(true); mat.SetOcclusionEnabled_Primary(true);
            mat.SetBaseColor(tone);
            mat.SetRoughness(.95f);
        }
        Mesh m;
        m.SetQuantizedPositionsDisabled(true);
        m.SetDoubleSided(true);
        m.subsets.resize(4);
        m.subsets[0].materialID=road;
        m.subsets[1].materialID=trim;
        m.subsets[2].materialID=gravel;
        m.subsets[3].materialID=cast;
        std::array<std::vector<uint32_t>,2> scanned;
        // For the road: distance from the racing line and rubber on it, see SurfacePolicy.hlsli.
        std::vector<XMFLOAT2> driven;
        // Wrap a whole number of repeats around the lap. Rebase V per segment
        // for half precision UVs while keeping adjacent endpoints continuous.
        float repeats=roundf(arc.back()/3.38f);
        // A narrower road loses this much on each side. Its lanes move in by half of it.
        const float slim=Track::slim,half=slim*.5f;
        for(size_t i=0;i<count;i++) {
            float origin=floorf(arc[i]*repeats/arc.back());
            const float cuts[]={slim-6,half-3.85f,half-3,half-2.15f,0,2.15f-half,3-half,3.85f-half,6-slim};
            for(int j=0;j<8;j++) {
                float l=cuts[j],r=cuts[j+1];
                quad(m,at(i,l,0),at(i,r,0),at(i+1,l,0),at(i+1,r,0),{1,1,1});
                for(int k=0;k<4;k++) {
                    auto idx=m.vertex_positions.size()-4+k;
                    P p=m.vertex_positions[idx];
                    float x=(k%2?r:l),d=arc[i+k/2];
                    float wash=sinf(p.x*.19f+p.z*.071f)+.52f*sinf(p.z*.45f-p.x*.25f);
                    float rut=std::max(0.f,1.f-fabsf(fabsf(fabsf(x)-(3.f-half))-.85f)*1.35f);
                    float shade=.68f+.043f*wash+.042f*sinf(p.z*.036f-p.x*.042f)
                                -rut*(.069f+.03f*sinf(.12f*p.x+.31f*p.z));
                    m.vertex_colors[idx]=wi::Color::fromFloat3({shade,shade,shade*.985f}).rgba;
                    const size_t row=(i+k/2)%count;
                    driven.push_back({x-ideal[row],rubber[row]});
                    m.vertex_uvset_0[idx]={x*.316f+.24f*wash+.062f*sinf(p.z*.92f+p.x*.4f),
                        d*repeats/arc.back()-origin+.21f*sinf(p.x*.42f-p.z*.21f)+.083f*x};
                }
            }
        }
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        m.subsets[1].indexOffset=m.subsets[0].indexCount;
        P white{.83f,.81f,.72f}, stone{.28f,.29f,.30f}, steel{.39f,.42f,.43f};
        // Guard rails in Japan are painted white.
        if(!Map::alps()) {steel={.74f,.74f,.71f}; stone={.66f,.66f,.63f};}
        float postAt=0;
        const float period=arc.back()/roundf(arc.back()/12.f);
        for(size_t i=0;i<count;i++) {
            bool post=arc[i]>=postAt;
            if(post) postAt+=3.9f;
            const bool bridge=above(i);
            auto strip=[&](float a,float b,float y,float z,P rgb) {
                coat(m,at(i,a,y),at(i,b,z),at(i+1,a,y),at(i+1,b,z),rgb);
            };
            // Gravel or concrete, laid out in metres along the road. run is the distance across from the first edge.
            auto bed=[&](int part,float a,float b,float y,float z,float run,float tone) {
                const float size=part?2.71f:3.f,from=arc[i]/size-floorf(arc[i]/size),to=from+(arc[i+1]-arc[i])/size,next=run+hypotf(b-a,z-y);
                quad(m,at(i,a,y),at(i+1,a,y),at(i,b,z),at(i+1,b,z),{tone,tone,tone});
                const size_t k=m.vertex_uvset_0.size()-4;
                m.vertex_uvset_0[k]={from,run/size}; m.vertex_uvset_0[k+1]={to,run/size};
                m.vertex_uvset_0[k+2]={from,next/size}; m.vertex_uvset_0[k+3]={to,next/size};
                scanned[part].insert(scanned[part].end(),m.indices.end()-6,m.indices.end());
                m.indices.resize(m.indices.size()-6);
            };
            // Clip the 4 m painted dashes to each road segment.
            // Japanese mountain roads have one unbroken yellow line.
            const bool whole=!Map::alps();
            const P middle=whole?P{.78f,.46f,.055f}:white;
            float start=floorf(arc[i]/period)*period;
            for(float mark=start;mark<arc[i+1];mark+=period) {
                float a=std::max(arc[i],mark),b=std::min(arc[i+1],mark+(whole?period:4));
                if(b-a<.001f) continue;
                auto edge=[&](float d,float offset) {
                    float t=(d-arc[i])/(arc[i+1]-arc[i]);
                    auto p=at(i,offset,.018f),q=at(i+1,offset,.018f);
                    return P{p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t,p.z+(q.z-p.z)*t};
                };
                const float left=1-.60f*worn(i,0);
                coat(m,edge(a,-.07f),edge(a,.07f),edge(b,-.07f),edge(b,.07f),{middle.x*left,middle.y*left,middle.z*left});
            }
            for(int sgn:{-1,1}) {
                float side=float(sgn);
                const float left=1-.60f*worn(i,side*(5.1f-slim));
                strip(side*(5.34f-slim),side*(5.51f-slim),.02f,.02f,{white.x*left,white.y*left,white.z*left});
                // Sloped aggregate shoulder with a separate dark drainage channel.
                bed(bridge,side*(6-slim),side*(6.6f-slim),0,-.028f,.3f,bridge?.95f:.9f);
                bed(1,side*(6.6f-slim),side*(6.85f-slim),-.028f,-.04f,.9f,bridge?.95f:.52f);
                bed(1,side*(6.85f-slim),side*(6.85f-slim),-.04f,bridge?-1.65f:-.40f,1.15f,.95f);
                // The red bridges of the pass bring a parapet of their own, see Momiji.h. The rail stops in front of its first post, where the
                // beam curls away from the road and has a post of its own.
                constexpr float curl=.13f,apart=.10f+.07f+curl;
                float cut[2]={arc[i],arc[i+1]};
                bool ends[2]={};
                if(!Map::alps()) for(auto &b:bridges) {
                    if(cut[0]<b[0] && cut[1]>b[0]-apart) {cut[1]=b[0]-apart; ends[1]=true;}
                    else if(cut[1]>b[1] && cut[0]<b[1]+apart) {cut[0]=b[1]+apart; ends[0]=true;}
                    else if(cut[0]>=b[0] && cut[1]<=b[1]) cut[1]=cut[0];
                }
                if(cut[1]<=cut[0]) continue;
                const float tall=rail[i][sgn>0]/255.f,next=rail[(i+1)%count][sgn>0]/255.f;
                if(tall>0 || next>0) {
                    // Corrugated steel W-beam, folded return, posts and reflectors.
                    constexpr float y[]={.49f,.53f,.615f,.695f,.78f,.815f};
                    constexpr float x[]={6.47f,6.375f,6.458f,6.365f,6.46f,6.505f};
                    const float whole=arc[i+1]-arc[i];
                    const auto high=[&](float d) {return d<=arc[i]?tall:d>=arc[i+1]?next:tall+(next-tall)*(d-arc[i])/whole;};
                    const auto between=[&](float d,float side_,float y_) {
                        if(d==arc[i]) return at(i,side_,y_);
                        if(d==arc[i+1]) return at(i+1,side_,y_);
                        const P p=at(i,side_,y_),q=at(i+1,side_,y_);
                        const float t=(d-arc[i])/whole;
                        return P{p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t,p.z+(q.z-p.z)*t};
                    };
                    // The end of a rail leads down into the ground and a little away from the road.
                    auto spot=[&](float d,int j,float out=0) {
                        const float t=high(d);
                        return between(d,side*(x[j]-slim+out+.35f*(1-t)*(1-t)),y[j]-.88f*(1-t)*(1-t));
                    };
                    const auto shade=[&](int j) {return j==1||j==3?P{.195f,.22f,.23f}:steel;};
                    for(int j=0;j<5;j++) coat(m,spot(cut[0],j),spot(cut[0],j+1),spot(cut[1],j),spot(cut[1],j+1),shade(j));
                    // A post at the end of a rail that is already on its way down stands lower as well.
                    auto stand=[&](float d,float low_) {
                        const float sink=.88f*low_*low_,out=.35f*low_*low_;
                        auto plate=[&](float u,float v,float low,float top,float width,P color){
                            P p=between(d,(u-slim+out)*side,-sink),q=between(d,(v-slim+out)*side,-sink);
                            auto offset=[&](P r,float dy,float w){return P{r.x-right[i].z*w,r.y+dy,r.z+right[i].x*w};};
                            coat(m,offset(p,low,-width),offset(p,low,width),offset(q,top,-width),offset(q,top,width),color);
                        };
                        plate(6.51f,6.51f,-.14f,.79f,.072f,stone);
                        plate(6.35f,6.36f,.586f,.63f,.027f,{.092f,.115f,.12f});
                        if(int(postAt/3.9f)%4==0)
                            plate(6.352f,6.357f,.688f,.766f,.109f,side>0?white:P{.84f,.079f,.022f});
                    };
                    const auto reach=[&](float d) {
                        float least=1e9f;
                        if(!Map::alps()) for(auto &b:bridges) least=std::min(least,d<b[0]?b[0]-d:d>b[1]?d-b[1]:0.f);
                        return least;
                    };
                    if(post && tall>.72f && reach(arc[i])>1.6f) stand(arc[i],0);
                    for(int e:{0,1}) {
                        // The post of a sleeve stands where the rail has its full shape, which may be one segment away from the cut.
                        if(!Map::alps()) for(auto &b:bridges) {
                            const float d=e?b[0]-apart-.42f:b[1]+apart+.42f;
                            if(d>=arc[i] && d<arc[i+1] && high(d)>.5f) stand(d,1-high(d));
                        }
                        if(!ends[e]) continue;
                        constexpr int parts=6;
                        for(int k=0;k<parts;k++) {
                            auto bow=[&](int n,int j) {
                                const float a=1.9f*n/parts,way=(e?1.f:-1.f)*curl*sinf(a),t=high(cut[e]);
                                const float ahead=(cut[e]+way-arc[i])/whole,out=side*(x[j]-slim+curl*(1-cosf(a))+.35f*(1-t)*(1-t)),up=y[j]-.88f*(1-t)*(1-t);
                                const P p=at(i,out,up),q=at(i+1,out,up);
                                return P{p.x+(q.x-p.x)*ahead,p.y+(q.y-p.y)*ahead,p.z+(q.z-p.z)*ahead};
                            };
                            for(int j=0;j<5;j++) {
                                if(e) coat(m,bow(k,j),bow(k,j+1),bow(k+1,j),bow(k+1,j+1),shade(j));
                                else coat(m,bow(k+1,j),bow(k+1,j+1),bow(k,j),bow(k,j+1),shade(j));
                            }
                        }
                    }
                }
            }
            if(bridge) {
                bed(1,6.85f-slim,slim-6.85f,-1.65f,-1.65f,0,.9f);
                if(Map::alps() && (i+24)%48==0) {
                    for(int j=0;j<16;j++) {
                        auto pier=[&](int k,float dy) {
                            float t=k*.39269908f;
                            return P{line[i].x+1.75f*cosf(t),dy,line[i].z+4.9f*sinf(t)};
                        };
                        const float round=j*1.42f/2.71f,tall=line[i].y+4;
                        quad(m,pier(j,-5),pier(j+1,-5),pier(j,line[i].y-1),pier(j+1,line[i].y-1),{.95f,.95f,.95f});
                        const size_t k=m.vertex_uvset_0.size()-4;
                        m.vertex_uvset_0[k]={round,0}; m.vertex_uvset_0[k+1]={round+.524f,0};
                        m.vertex_uvset_0[k+2]={round,tall/2.71f}; m.vertex_uvset_0[k+3]={round+.524f,tall/2.71f};
                        scanned[1].insert(scanned[1].end(),m.indices.end()-6,m.indices.end());
                        m.indices.resize(m.indices.size()-6);
                    }
                }
            }
        }
        m.subsets[1].indexCount=uint32_t(m.indices.size())-m.subsets[1].indexOffset;
        for(int k=0;k<2;k++) {
            m.subsets[2+k].indexOffset=uint32_t(m.indices.size());
            m.subsets[2+k].indexCount=uint32_t(scanned[k].size());
            m.indices.insert(m.indices.end(),scanned[k].begin(),scanned[k].end());
        }
        driven.resize(m.vertex_positions.size());
        m.vertex_uvset_1=std::move(driven);
        Sectors{}.split(s,m,280,false,true);
    }
    std::vector<wi::ecs::Entity> shaded;
    P sample(float distance) const {
        float d=fmodf(distance,arc.back());
        size_t i=std::upper_bound(arc.begin(),arc.end(),d)-arc.begin()-1;
        P a=at(i,1.9f-Track::slim*.4f,1.55f),b=at(i+1,1.9f-Track::slim*.4f,1.55f);
        float t=(d-arc[i])/(arc[i+1]-arc[i]);
        return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
    }
};
}
