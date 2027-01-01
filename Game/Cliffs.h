#pragma once
#include "Sectors.h"

namespace alpine {
// Jointed rock from Tools/cliffs.py. Shares the terrain material, so both surfaces shade alike.
struct Cliffs {
    Sectors sectors;
    void create(wi::scene::Scene &s,Entity material) {
        std::ifstream in(Map::own("Cliffs.bin"),std::ios::binary);
        in.exceptions(std::ios::badbit|std::ios::failbit);
        unsigned n,k;
        in.read((char*)&n,4).read((char*)&k,4);
        if(!n || n>6000000 || !k || k>36000000 || k%3) throw std::runtime_error("Invalid cliffs");
        SceneMesh m;
        m.vertex_positions.resize(n); m.vertex_normals.resize(n); m.vertex_colors.resize(n); m.indices.resize(k);
        in.read((char*)m.vertex_positions.data(),12ull*n).read((char*)m.vertex_normals.data(),12ull*n);
        in.read((char*)m.vertex_colors.data(),4ull*n).read((char*)m.indices.data(),4ull*k);
        if(*std::max_element(m.indices.begin(),m.indices.end())>=n) throw std::runtime_error("Bad cliff index");
        m.vertex_tangents.resize(n); m.vertex_uvset_0.resize(n);
        for(unsigned i=0;i<n;i++) {
            auto p=m.vertex_positions[i],v=m.vertex_normals[i];
            float d=std::max(hypotf(v.x,v.y),.0001f);
            m.vertex_tangents[i]={v.y/d,-v.x/d,0,1};
            m.vertex_uvset_0[i]={.5f+p.x/5000,.5f-p.z/5000};
        }
        m.subsets.resize(1);
        m.subsets[0].materialID=material;
        m.subsets[0].indexCount=k;
        sectors.split(s,m,120,true);
    }
};
}
