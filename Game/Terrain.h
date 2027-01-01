#pragma once
#include <runtime/Terrain.h>
#include "Map.h"
namespace alpine
{
inline wi::ecs::Entity environment(wi::scene::Scene &scene)
{
    auto &sky = scene.weathers.Create(wi::ecs::CreateEntity());
    // Sky image, sun, fog and grade come from the active preset in Mood.h.
    sky.SetRealisticSky();
    sky.SetRealisticSkyAerialPerspective(false); // Mood haze does this job for less.
    sky.SetVolumetricClouds(false);
    sky.SetVolumetricCloudsCastShadow(false);
    auto &clouds = sky.volumetricCloudParameters;
    clouds.cloudStartHeight = 1650.f;
    clouds.cloudThickness = 2600.f;
    clouds.layerFirst.coverageAmount = 0.86f;
    clouds.layerFirst.weatherScale = 0.000045f;
    clouds.layerFirst.windSpeed = 5.f;
    clouds.layerFirst.coverageWindSpeed = 8.f;
    sky.SetHeightFog(true);
    sky.SetOceanEnabled(Map::alps());
    sky.windDirection = {.43f,0,.19f};
    // Game/Mood.h sets the speed. Game/Wind.hlsli moves the plants.
    sky.windSpeed = 4.f;
    auto &lake = sky.oceanParameters;
    lake.waterHeight = 0;
    lake.wave_amplitude = 32;
    lake.choppy_scale = .65f;
    lake.time_scale = .21f;
    lake.surfaceDisplacementTolerance = 1.45f;
    lake.waterColor = {0.016f, 0.151f, 0.177f, 0.57f};
    lake.extinctionColor = {0.05f, 0.66f, 0.76f, 1};
    auto sun = scene.Entity_CreateLight("Sun", {}, {1,1,1}, 6.4f, 10000,
                                        wi::scene::LightComponent::DIRECTIONAL);
    auto light = scene.lights.GetComponent(sun);
    light->SetCastShadow(true);
    light->SetVolumetricsEnabled(true);
    light->volumetric_boost=.12f;
    light->radius=.035f;
    light->SetVolumetricCloudsEnabled(true);
    // Beyond the last cascade the terrain uses shadows baked by Tools/daylight.py.
    light->cascade_distances = {34, 170, 720};
    if(Map::alps()) for(float x:{-55.f,55.f}) {
        auto id=scene.Entity_CreateEmitter("Drifting spray",XMFLOAT3{x,.7f,-1118});
        auto &e=*scene.emitters.GetComponent(id);
        e.SetMaxParticleCount(64);
        e.SetVolumeEnabled(true);
        e.size=2.2f;
        e.count=6;
        e.life=5.f;
        e.random_life=.45f;
        e.normal_factor=0;
        e.random_factor=.24f;
        e.velocity={1.1f,.23f,.34f};
        auto tr=scene.transforms.GetComponent(id);
        tr->Scale(XMFLOAT3{12,.42f,3});
        auto &m=*scene.materials.GetComponent(id);
        m.SetBaseColor({.75f,.9f,1,.093f});
        auto &tex=m.textures[wi::scene::MaterialComponent::BASECOLORMAP];
        tex.name="Serein/Mist.png";
        tex.resource=wi::resourcemanager::Load(tex.name);
        if(!tex.resource.IsValid()) throw std::runtime_error("Missing mist sprite");
    }
    return sun;
}
} // namespace alpine

