#pragma once
#include <runtime/Terrain.h>
namespace alpine
{
inline void environment(wi::scene::Scene &scene)
{
    auto &sky = scene.weathers.Create(wi::ecs::CreateEntity());
    sky.skyMapName="Serein/Sky.hdr";
    sky.skyMap=wi::resourcemanager::Load(sky.skyMapName);
    sky.colorGradingMapName="Serein/Grade.png";
    sky.colorGradingMap=wi::resourcemanager::Load(sky.colorGradingMapName,wi::resourcemanager::Flags::IMPORT_COLORGRADINGLUT);
    if(!sky.skyMap.IsValid() || !sky.colorGradingMap.IsValid())
        throw std::runtime_error("Missing Serein sky or grade");
    sky.SetRealisticSky();
    sky.SetRealisticSkyAerialPerspective(true);
    sky.atmosphereParameters.aerialPerspectiveScale = 1.15f;
    sky.skyExposure = 0.93f;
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
    sky.fogHeightStart = 65;
    sky.fogHeightEnd = 1470;
    sky.ambient = {0.163f, 0.196f, 0.245f};
    sky.fogStart = 180;
    sky.fogDensity = 0.000121f;
    sky.SetOceanEnabled();
    sky.windDirection = {.43f,0,.19f};
    sky.windSpeed = 1.65f;
    sky.windRandomness = .65f;
    sky.windWaveSize = .055f;
    auto &lake = sky.oceanParameters;
    lake.waterHeight = 0;
    lake.wave_amplitude = 32;
    lake.choppy_scale = .65f;
    lake.time_scale = .21f;
    lake.surfaceDisplacementTolerance = 1.45f;
    lake.waterColor = {0.016f, 0.151f, 0.177f, 0.57f};
    lake.extinctionColor = {0.05f, 0.66f, 0.76f, 1};
    auto sun = scene.Entity_CreateLight("Afternoon", {}, {1, 0.958f, 0.899f}, 6.4f, 10000,
                                        wi::scene::LightComponent::DIRECTIONAL);
    scene.transforms.GetComponent(sun)->RotateRollPitchYaw(XMFLOAT3{.733f,2.167f,0.f});
    auto light = scene.lights.GetComponent(sun);
    light->SetCastShadow(true);
    light->SetVolumetricsEnabled(true);
    light->volumetric_boost=.12f;
    light->radius=.035f;
    light->SetVolumetricCloudsEnabled(true);
    light->cascade_distances = {30, 150, 680, 3100};
    if(wi::arguments::HasArgument("upscale")) light->cascade_distances={42,221,1320};
    for(float x:{-55.f,55.f}) {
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
}
} // namespace alpine

