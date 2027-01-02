#pragma once
#include "WickedEngine.h"
#include "Quality.h"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace alpine {
// Lighting presets from Assets/Sky/moods.txt. Tools/daylight.py bakes shadows from the same file.
struct Mood {
    using F3=DirectX::XMFLOAT3;
    std::string name,label,sky;
    float disc=0,bearing=0,elevation=45,intensity=5,skylight=1,key=.19f,shade=.7f,drift=.5f,wet=0,night=0,flood=0,shafts=0,wind=4;
    float fogStart=150,fogDensity=.0001f,fogLow=60,fogHigh=1400;
    F3 light{1,1,1},ambient{.15f,.18f,.23f},haze{-1,-1,-1};
};

struct Moods {
    std::vector<Mood> list;
    size_t current=0;
    wi::ecs::Entity sun{};
    // Every material that samples the baked masks.
    std::vector<wi::ecs::Entity> shaded;
    wi::Resource relief,rock,blocks;
    std::vector<wi::Resource> skies,grades,shadows;

    void read(const std::string &path) {
        std::ifstream in(path);
        if(!in) throw std::runtime_error("Missing "+path);
        std::string line,key;
        while(std::getline(in,line)) {
            std::istringstream row(line);
            if(!(row>>key) || key[0]=='#') continue;
            if(key=="mood") {
                row>>list.emplace_back().name;
                continue;
            }
            if(list.empty()) throw std::runtime_error("Mood settings before a mood");
            auto &m=list.back();
            auto f3=[&](Mood::F3 &v){row>>v.x>>v.y>>v.z;};
            if(key=="label") {std::getline(row>>std::ws,m.label);continue;}
            else if(key=="sky") row>>m.sky;
            else if(key=="disc") row>>m.disc;
            else if(key=="sun") row>>m.bearing>>m.elevation;
            else if(key=="light") {f3(m.light);row>>m.intensity;}
            else if(key=="skylight") row>>m.skylight;
            else if(key=="ambient") f3(m.ambient);
            else if(key=="fog") row>>m.fogStart>>m.fogDensity>>m.fogLow>>m.fogHigh;
            else if(key=="haze") f3(m.haze);
            else if(key=="key") row>>m.key;
            else if(key=="shade") row>>m.shade;
            else if(key=="drift") row>>m.drift;
            else if(key=="wet") row>>m.wet;
            else if(key=="night") row>>m.night;
            else if(key=="flood") row>>m.flood;
            else if(key=="shafts") row>>m.shafts;
            else if(key=="wind") row>>m.wind;
            else if(key=="grade") {float skip;for(int i=0;i<4;i++) row>>skip;}
            else throw std::runtime_error("Unknown mood setting "+key);
            if(row.fail()) throw std::runtime_error("Bad mood setting: "+line);
        }
        if(list.empty()) throw std::runtime_error("No moods");
        skies.resize(list.size()); grades.resize(list.size()); shadows.resize(list.size());
        relief=load(Map::own("Relief.png"));
        rock=load(Map::own("Rock.png"));
        blocks=load("Serein/Blocks.png");
    }
    static wi::Resource load(const std::string &path,wi::resourcemanager::Flags flags=wi::resourcemanager::Flags::NONE) {
        auto r=wi::resourcemanager::Load(path,flags);
        if(!r.IsValid() || !r.GetTexture().IsValid()) throw std::runtime_error("Missing texture: "+path);
        return r;
    }
    // SHEENCOLORMAP and CLEARCOATMAP are unused by plain PBR materials, so they carry the baked masks.
    void attach(wi::scene::Scene &s,wi::ecs::Entity material) {
        shaded.push_back(material);
        auto &tex=s.materials.GetComponent(material)->textures[wi::scene::MaterialComponent::SHEENCOLORMAP];
        tex.name=Map::own("Relief.png");
        tex.resource=relief;
    }
    // The maple pass and the garage are drawn by a shader of their own, see the head of SurfacePolicy.hlsli.
    static void separate(wi::scene::Scene &s,const std::vector<wi::ecs::Entity> &room) {
        using Mat=wi::scene::MaterialComponent;
        auto guest=[](Mat &m) {if(m.shaderType==Mat::SHADERTYPE_PBR) m.shaderType=Mat::SHADERTYPE_PBR_TERRAINBLENDED;};
        if(!Map::alps()) for(size_t k=0;k<s.materials.GetCount();k++) guest(s.materials[k]);
        // So do ground and roads, which grass, trees and buildings should not have to carry. See SurfacePolicy.hlsli.
        for(size_t k=0;k<s.materials.GetCount();k++) {
            auto &m=s.materials[k];
            const bool land=(m.userdata.x&0x80000000u)!=0 || m.userdata.x==0x41535048u;
            if(land && (m.shaderType==Mat::SHADERTYPE_PBR || m.shaderType==Mat::SHADERTYPE_PBR_TERRAINBLENDED))
                m.shaderType=Map::alps()?Mat::SHADERTYPE_CARTOON:Mat::SHADERTYPE_PBR_ANISOTROPIC;
        }
        for(auto id:room) if(const auto *o=s.objects.GetComponent(id)) if(const auto *m=s.meshes.GetComponent(o->meshID))
            for(auto &part:m->subsets) if(auto *skin=s.materials.GetComponent(part.materialID)) guest(*skin);
    }
    // Fine normals, cracks and stains for walls whose mesh is simplified by distance.
    void attachRock(wi::scene::Scene &s,wi::ecs::Entity material) {
        auto &tex=s.materials.GetComponent(material)->textures[wi::scene::MaterialComponent::CLEARCOATNORMALMAP];
        tex.name=Map::own("Rock.png");
        tex.resource=rock;
    }
    // Broken faces for steep rock, projected from the sides by the shader. Plain PBR leaves this slot unused.
    void attachBlocks(wi::scene::Scene &s,wi::ecs::Entity material) {
        auto &tex=s.materials.GetComponent(material)->textures[wi::scene::MaterialComponent::SHEENROUGHNESSMAP];
        tex.name="Serein/Blocks.png";
        tex.resource=blocks;
    }
    void apply(wi::scene::Scene &s,wi::RenderPath3D &path,size_t index) {
        current=index%list.size();
        const auto &m=list[current];
        auto &sky=s.weathers[0];
        if(!skies[current].IsValid()) {
            skies[current]=load("Sky/"+m.sky);
            grades[current]=load(Map::own("Grade-"+m.name+".png"),wi::resourcemanager::Flags::IMPORT_COLORGRADINGLUT);
            shadows[current]=load(Map::own("Sun-"+m.name+".png"));
        }
        sky.skyMapName="Sky/"+m.sky;
        sky.skyMap=skies[current];
        sky.colorGradingMapName=Map::own("Grade-"+m.name+".png");
        sky.colorGradingMap=grades[current];
        for(auto id:shaded) {
            auto &mat=*s.materials.GetComponent(id);
            auto &tex=mat.textures[wi::scene::MaterialComponent::CLEARCOATMAP];
            tex.name=Map::own("Sun-"+m.name+".png");
            tex.resource=shadows[current];
            mat.SetDirty();
        }
        float azimuth=XMConvertToRadians(m.bearing),height=XMConvertToRadians(m.elevation);
        // Bring the photographed sun to the light's bearing.
        sky.sky_rotation=XM_PIDIV2-azimuth-XM_PI*(1-2*m.disc);
        sky.skyExposure=m.skylight;
        sky.ambient=m.ambient;
        sky.fogStart=m.fogStart; sky.fogDensity=m.fogDensity;
        sky.fogHeightStart=m.fogLow; sky.fogHeightEnd=m.fogHigh;
        sky.SetOverrideFogColor(m.haze.x>=0);
        if(m.haze.x>=0) sky.horizon=m.haze;
        // The photographic sky never reads zenith. SurfacePolicy.hlsli gets wetness, cloud drift and the strength of the lamps from it.
        sky.zenith={m.wet+(Map::alps()?0.f:2.f),m.drift,std::max(m.flood,m.night*.01f)};
        sky.windSpeed=m.wind;
        auto &tr=*s.transforms.GetComponent(sun);
        tr.ClearTransform();
        tr.RotateRollPitchYaw(Mood::F3{XM_PIDIV2-height,azimuth,0});
        tr.UpdateTransform();
        auto &light=*s.lights.GetComponent(sun);
        light.color=m.light;
        light.intensity=m.intensity;
        // Under the floodlights moonlight hardly shows, so two maps are enough for its shadows. In LOW as well, but there the first one has to
        // stay short: the engine moves shadows back by a few pixels of the map, and with coarse pixels that is more than a car is high.
        light.cascade_distances=Quality::built==Quality::Low?std::vector<float>{28,720}:m.flood>.5f?std::vector<float>{60,720}:std::vector<float>{34,170,720};
        path.setEyeAdaptionKey(m.key);
        path.setLightShaftsEnabled(m.shafts>0);
        path.setLightShaftsStrength(m.shafts);
    }
};
}
