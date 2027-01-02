#include "Quality.h"
#include "Terrain.h"
#include "Circuit.h"
#include "Boats.h"
#include "Vegetation.h"
#include "Mood.h"
#include "Cliffs.h"
#include "Cableway.h"
#include "Momiji.h"
#include "RaceTest.h"
#include "PaceTest.h"
#include "Hud.h"
#include "PagesTest.h"
#include "Film.h"
#include "ReplayTest.h"
#include "Curtain.h"
#include "Porter.h"
#include "Shade.h"
#include <runtime/SurfaceLayers.h>
#include <cstdio>
#include <chrono>
#include <numeric>
#include <set>
#include <sstream>
#include <runtime/Runtime.h>
using namespace DirectX;
struct Viewer final : runtime::View
{
    alpine::Sectors sectors;
    alpine::Cliffs cliffs;
    alpine::Lakeshore shore;
    alpine::Transit transit;
    alpine::Railway railway;
    alpine::Cableway cableway;
    alpine::Boats boats;
    alpine::Flags flags;
    alpine::Race race;
    alpine::RaceTest raceTest;
    alpine::PaceTest paceTest;
    alpine::Canvas canvas_;
    alpine::Hud display;
    alpine::Pages pages;
    alpine::PagesTest pagesTest;
    mutable alpine::Film film;
    mutable alpine::Watch watch;
    alpine::Runs runs;
    alpine::ReplayTest replayTest;
    // A picture for a video shows nothing of how it is made.
    mutable bool clean=false;
    // Height of the picture that is drawn for, when it is not the screen.
    int tall=0;
    // The run to show after a start with the other circuit, and whether a video was asked for.
    std::string tapeWish;
    bool tapeVideo=false;
    void play(const std::filesystem::path &file,int circuit,bool video) {
        if(circuit!=alpine::Map::chosen) {
            if(circuit<0 || circuit>=alpine::Map::Places || !alpine::Map::built(circuit)) return;
            tapeWish=file.filename().string(); tapeVideo=video;
            race.headline="REPLAY"; race.land=circuit;
            race.leave();
            return;
        }
        race.headline.clear();
        race.paused=false; runs.open=false;
        if(!watch.start(race,*scene,file)) {race.open(*scene); return;}
        if(video) watch.open();
    }
    mutable alpine::Porter porter;
    mutable alpine::Lull lull;
    mutable alpine::Shade shade;
    HWND window=nullptr;
    runtime::Terrain terrain, ridges;
    runtime::SurfaceLayers layers;
    runtime::FlyCamera fly;
    bool hud = true, wire = false, height = false, preview = false, verify = false;
    bool review=false, roadside=false, forestCheck=false, harbour=false, specimens=false;
    std::vector<XMFLOAT3> row;
    // Free captures listed in shots.txt: name, eye, target, then an optional clock in seconds for the train and the cable car.
    struct Shot { std::string name; XMFLOAT3 eye,at; float clock=-1; };
    std::vector<Shot> shots;
    bool survey=false,bench=false,continuous=false,profile=false;
    // laptest quick measures ten stretches of 270 m instead of the lap. Each starts with frames for the scene to settle, which do not count.
    bool quick=false;
    static constexpr int stretch=140,settling=50;
    std::array<std::vector<float>,10> spans;
    bool pipelineReady=false;
    double born=GetTickCount64()/1000.,mark=born;
    // How long each part of the loading took, in seconds, for viewer.log.
    std::ostringstream stages;
    void stage(const char *name) {
        const double now=GetTickCount64()/1000.;
        stages<<", "<<name<<' '<<roundf(float(now-mark)*100)/100;
        mark=now;
    }
    std::ofstream timings;
    std::chrono::steady_clock::time_point last;
    bool clouds = false;
    alpine::Moods moods;
    alpine::Lighting lighting;
    // Mood changes happen behind a short fade: 1 to 0 darkens, 0 to -1 brightens again.
    float fade=-1;
    size_t nextMood=0;
    bool autoMood=false;
    float moodTime=0;
    bool look=false;
    size_t lookFirst=0,lookLast=0;
    // No weather reaches the garage. It changes when the camera is outside again.
    int wanted=-1;
    void changeMood(size_t index) {
        if(race.hall.shown) {wanted=int(index%moods.list.size()); return;}
        if(fade>0) return;
        nextMood=index%moods.list.size();
        fade=1;
        moodTime=0;
    }
    alpine::Circuit route;
    alpine::Momiji maple;
    alpine::Vegetation plants;
    bool foliage = true, trees = true, grass = true;
    bool showRate=true;
    // Pictures since the last count and the time they took. The number on the screen is the average of half a second.
    int counted=0,pictures=0;
    float counting=0;
    // Half seconds in a row in which a race ran slowly or had time to spare, and whether the first was mentioned.
    int slow=0,ample=0;
    bool advised=false;
    // What the quality can change while the game runs. The rest is made at the start.
    void sharpen() {
        const auto &q=alpine::Quality::now();
        wi::renderer::SetShadowProps2D(q.shadow);
        // A cover is drawn larger and scaled down.
        resolutionScale=q.lines>0?std::clamp(alpine::Quality::lines()/std::max(1,tall?tall:GetSystemMetrics(SM_CYSCREEN)),.34f,1.f):wi::arguments::HasArgument("cover")?1.5f:1.f;
        // A smaller picture is put together from the last ones, which brings back fine detail.
        setFSR2Sharpness(.5f);
        setFSR2Enabled(resolutionScale<1);
        alpine::Quality::focus(resolutionScale);
        setReflectionsEnabled(q.lake);
        setAO(q.corners?AO_HBAO:AO_DISABLED);
    }
    // Pictures and timings must not depend on what somebody has set by hand.
    static bool unattended() {
        for(const char *word:{"review","roadside","forestcheck","look","boats","specimens","survey","laptest","tourtest","racetest","shots","verify","pages","film"}) if(wi::arguments::HasArgument(word)) return true;
        return false;
    }
    // The settings behind Escape. The window belongs to the command that started the game, so it is not saved.
    void prepare() {
        auto toggle=[](bool &value) {return std::pair{std::function<int()>([&value] {return value?0:1;}),std::function<void(int)>([&value](int v) {value=v==0;})};};
        auto [line,setLine]=toggle(race.guide);
        auto [rate,setRate]=toggle(showRate);
        std::vector<std::string> loud,weather;
        for(int k=0;k<=10;k++) loud.push_back(k?std::to_string(k*10)+" %":"OFF");
        for(auto &m:moods.list) {weather.push_back(m.label); std::transform(weather.back().begin(),weather.back().end(),weather.back().begin(),::toupper);}
        pages.settings={
            {"line","RACING LINE","Arrows on the road. Yellow and red ask for less speed.",{"ON","OFF"},line,setLine},
            {"camera","CAMERA","Where the race is seen from. The same as the key C.",{alpine::Race::views,alpine::Race::views+alpine::Race::Views},[this] {return int(race.view);},[this](int v) {race.view=alpine::Race::View(v);}},
            {"sound","SOUND","Engines, tyres, wind and signals.",loud,[this] {return race.muted?0:race.loud;},[this](int v) {race.muted=v==0; if(v) race.loud=v;},true},
            {"display","DISPLAY","Full: with map and running order. Small: place and speed only.",{"FULL","SMALL","OFF"},[this] {return race.shown;},[this](int v) {race.shown=v;}},
            {"weather","WEATHER","Time of day, light and wind. The same as the key T.",weather,[this] {return race.sky();},[this](int v) {changeMood(v);},false,false},
            {"lamp","HEADLIGHTS","Auto: they burn at night, at dusk and in the wet. The key H switches them.",{"AUTO","ON","OFF"},[this] {return race.beams;},[this](int v) {race.beams=v;}},
            {"blur","MOTION BLUR","Streaks at high speed.",{"ON","OFF"},[this] {return getMotionBlurEnabled()?0:1;},[this](int v) {setMotionBlurEnabled(v==0);}},
            {"picture","QUALITY",std::string("Auto chooses what suits this graphics card: ")+std::array{"low","medium","high"}[alpine::Quality::fitting]+". Grass, trees and textures follow at the next start.",{"AUTO","LOW","MEDIUM","HIGH"},[] {return alpine::Quality::chosen;},[this](int v) {wi::graphics::GetDevice()->WaitForGPU(); alpine::Quality::choose(v); sharpen();}},
            {"window","WINDOW","The same as Alt and Enter.",{"FULL SCREEN","WINDOW"},[this] {return window && (GetWindowLongPtrW(window,GWL_STYLE)&WS_CAPTION)==WS_CAPTION?1:0;},[this](int) {PostMessageW(window,WM_SYSKEYDOWN,VK_RETURN,0);},false,false},
            {"rate","FPS","Pictures a second, in the upper right corner of the race.",{"ON","OFF"},rate,setRate}};
        for(auto &m:moods.list) {auto &name=race.skies.emplace_back(m.name); for(char &c:name) c=char(toupper(c));}
        race.sky=[this] {return wanted>=0?wanted:int(fade>0?nextMood:moods.current);};
        race.weather=[this](int v) {changeMood(v);};
        pages.act=[this](alpine::Pages::Act a) {
            using Act=alpine::Pages;
            if(a==Act::Begin) {route.touring=false; race.open(*scene);}
            if(a==Act::Restart) race.begin(*scene);
            if(a==Act::Lobby) race.open(*scene);
            if(a==Act::Tour) race.close(*scene);
            if(a==Act::Tapes) {
                if(race.phase==alpine::Race::Off) {route.touring=false; race.open(*scene);}
                race.browse();
            }
        };
        race.browse=[this] {runs.start(race); race.paused=true;};
        race.rerun=[this] {
            race.conclude();
            race.saved();
            play(std::filesystem::path(race.shelf)/race.lastRun,alpine::Map::chosen,false);
        };
        runs.act=[this](const alpine::Replay::Entry &run,alpine::Runs::Act a) {play(run.file,run.head.circuit,a==alpine::Runs::Video);};
        watch.moods=int(moods.list.size());
        watch.leave=[this] {watch.stop(race,*scene); race.browse();};
        watch.sky=[this](int k) {
            wanted=-1; fade=0; moodTime=0;
            if(size_t(k)==moods.current) return;
            wi::graphics::GetDevice()->WaitForGPU();
            moods.apply(*scene,*this,size_t(k));
        };
        watch.tall=[this](int lines) {wi::graphics::GetDevice()->WaitForGPU(); tall=lines; if(alpine::Quality::now().lines>0) sharpen();};
        // The program ends and wWinMain starts it again with the other circuit.
        race.leave=[this] {
            pages.land=race.land;
            pages.write();
            travel=race.land;
            wish=race.wishes();
            boxed=window && (GetWindowLongPtrW(window,GWL_STYLE)&WS_CAPTION)==WS_CAPTION;
            raise(travel,!boxed);
            PostMessageW(window,WM_CLOSE,0,0);
        };
    }
    // Everything in the scene by name: how many there are, how many are drawn, how many the lake shows and how many may cast a shadow.
    void census(std::ostream &out) const {
        struct Row { int all=0,drawn=0,mirror=0,shade=0; double triangles=0,mirrored=0,shaded=0; std::set<size_t> meshes; };
        std::map<std::string,Row> rows;
        const auto weight=[this](const wi::scene::ObjectComponent &o) {
            uint32_t a=0,b=0;
            double n=0;
            const auto &m=scene->meshes[o.mesh_index];
            m.GetLODSubsetRange(o.lod,a,b);
            for(;a<b;a++) n+=m.subsets[a].indexCount/3;
            return n;
        };
        const auto row=[&](size_t i)->Row& {
            auto *name=scene->names.GetComponent(scene->objects.GetEntity(i));
            return rows[name?name->name:"?"];
        };
        for(size_t i=0;i<scene->objects.GetCount();i++) {
            auto &r=row(i);
            const auto &o=scene->objects[i];
            r.all++;
            if(!o.IsRenderable() || !o.IsCastingShadow() || o.mesh_index>=scene->meshes.GetCount()) continue;
            if(wi::math::Distance(camera->Eye,o.center)>std::min(720.f,o.draw_distance)+o.radius) continue;
            r.shade++; r.shaded+=weight(o);
        }
        for(const bool lake:{false,true}) {
            const auto &v=lake?visibility_reflection:visibility_main;
            if(lake && !visibility_main.planar_reflection_visible) continue;
            for(uint32_t k=0;k<v.object_counter.load();k++) {
                const auto i=v.visibleObjects[k];
                const auto &o=scene->objects[i];
                if(!o.IsRenderable() || (lake?o.IsNotVisibleInReflections():o.IsNotVisibleInMainCamera() || scene->occlusion_results_objects[i].IsOccluded())) continue;
                if(wi::math::Distance(v.camera->Eye,o.center)>o.fadeDistance+o.radius) continue;
                auto &r=row(i);
                (lake?r.mirror:r.drawn)++; (lake?r.mirrored:r.triangles)+=weight(o);
                if(!lake) r.meshes.insert(o.mesh_index*8ull+o.lod);
            }
        }
        // The cars part by part: how far away, which level and how many triangles.
        for(uint32_t k=0;k<visibility_main.object_counter.load();k++) {
            const auto i=visibility_main.visibleObjects[k];
            const auto &o=scene->objects[i];
            auto *name=scene->names.GetComponent(scene->objects.GetEntity(i));
            if(!name || name->name!="Car" || !o.IsRenderable() || scene->occlusion_results_objects[i].IsOccluded()) continue;
            out<<"  car part at "<<int(wi::math::Distance(camera->Eye,o.center)*10)/10.f<<" m, radius "<<o.radius<<", level "<<o.lod<<": "<<int(weight(o))<<std::endl;
        }
        // Memory of the graphics card: meshes by name, then every texture of the materials once.
        std::map<std::string,std::pair<int,double>> meshes;
        double held=0;
        for(size_t i=0;i<scene->meshes.GetCount();i++) {
            auto *name=scene->names.GetComponent(scene->meshes.GetEntity(i));
            auto &m=meshes[name?name->name:"?"];
            m.first++; m.second+=scene->meshes[i].GetMemoryUsageGPU()/1e6;
            held+=(scene->meshes[i].GetMemoryUsageGPU()+65535)/65536*65536/1e6;  // The engine hands out 64 KB at a time.
        }
        std::vector<std::pair<std::string,std::pair<int,double>>> sizes(meshes.begin(),meshes.end());
        std::sort(sizes.begin(),sizes.end(),[](auto &a,auto &b) {return a.second.second>b.second.second;});
        double all=0,pictures=0;
        for(auto &m:sizes) all+=m.second.second;
        std::map<std::string,double> textures;
        for(size_t i=0;i<scene->materials.GetCount();i++) for(auto &t:scene->materials[i].textures) if(t.resource.IsValid() && t.resource.GetTexture().IsValid())
            textures[t.name]=wi::graphics::ComputeTextureMemorySizeInBytes(t.resource.GetTexture().GetDesc())/1e6;
        for(auto &t:textures) pictures+=t.second;
        const auto use=wi::graphics::GetDevice()->GetMemoryUsage();
        out<<"graphics memory "<<use.usage/1e6<<" of "<<use.budget/1e6<<" MB, meshes "<<all<<" MB in "<<held<<" MB, "<<textures.size()<<" textures of materials "<<pictures<<" MB"<<std::endl;
        for(size_t i=0;i<std::min<size_t>(18,sizes.size());i++) out<<"  "<<sizes[i].first<<": "<<sizes[i].second.first<<" meshes, "<<sizes[i].second.second<<" MB"<<std::endl;
        out<<scene->objects.GetCount()<<" objects, "<<scene->transforms.GetCount()<<" transforms, "<<scene->meshes.GetCount()<<" meshes, "<<scene->materials.GetCount()<<" materials, "<<scene->lights.GetCount()<<" lights"<<std::endl;
        // All of this goes to the graphics card again for every picture.
        size_t pieces=0;
        for(size_t i=0;i<scene->meshes.GetCount();i++) pieces+=scene->meshes[i].subsets.size();
        out<<"sent for every picture: objects "<<scene->objects.GetCount()*sizeof(ShaderMeshInstance)/1e6<<" MB, "<<pieces<<" pieces of meshes "<<pieces*sizeof(ShaderGeometry)/1e6<<" MB"<<std::endl;
        out<<"shadow maps of the sun: "<<shade.kept<<" times an object drawn into one, "<<shade.cut<<" left out"<<std::endl;
        for(auto &[name,r]:rows) out<<"  "<<name<<": "<<r.all<<", drawn "<<r.drawn<<" in "<<r.meshes.size()<<" kinds with "<<int(r.triangles/1000)<<"k triangles, lake "<<r.mirror<<" with "<<int(r.mirrored/1000)<<"k, shadow up to "<<r.shade<<" with "<<int(r.shaded/1000)<<"k"<<std::endl;
    }
    // What racetest pace cost leaves out, one after the other. The first is nothing.
    std::vector<alpine::PaceTest::Part> parts() {
        auto named=[this](std::vector<std::string> words) {
            return [this,words](bool out) {
                for(size_t i=0;i<scene->objects.GetCount();i++) {
                    auto *mesh=scene->names.GetComponent(scene->objects[i].meshID);
                    auto *own=scene->names.GetComponent(scene->objects.GetEntity(i));
                    for(auto &w:words) if((mesh && mesh->name.find(w)!=std::string::npos) || (own && own->name.find(w)!=std::string::npos)) {
                        // Only what was visible comes back.
                        static std::set<wi::ecs::Entity> hidden;
                        const auto id=scene->objects.GetEntity(i);
                        if(out && scene->objects[i].IsRenderable()) {hidden.insert(id); scene->objects[i].SetRenderable(false);}
                        else if(!out && hidden.erase(id)) scene->objects[i].SetRenderable(true);
                        break;
                    }
                }
            };
        };
        auto size=[this](float scale) {return [this,scale](bool out) {wi::graphics::GetDevice()->WaitForGPU(); resolutionScale=out?scale:1.f; setFSR2Enabled(out);};};
        // Coarser shading for some materials, named by their mark in SurfacePolicy.hlsli. Outlines stay sharp.
        auto coarse=[this](std::vector<uint32_t> marks,wi::graphics::ShadingRate rate=wi::graphics::ShadingRate::RATE_2X2) {
            return [this,marks,rate](bool out) {
                for(size_t i=0;i<scene->materials.GetCount();i++) {
                    auto &m=scene->materials[i];
                    for(auto mark:marks) if(mark==1 || (mark==0x80000000u?m.userdata.x>=mark:mark==0x43415200u?(m.userdata.x&0xffffff00u)==mark:m.userdata.x==mark)) m.shadingRate=out?rate:wi::graphics::ShadingRate::RATE_1X1;
                }
            };
        };
        if(wi::arguments::HasArgument("rates")) return {{"nothing",[](bool) {}},
            {"coarse grass",coarse({0x47524153u})},
            {"coarse trees",coarse({0x4e454544u,0x54524545u})},
            {"coarse ground",coarse({0x80000000u})},
            {"coarse road",coarse({0x41535048u})},
            {"coarse cars",coarse({0x43415200u})},
            {"coarse everything",coarse({1})},
            {"village",named({"Village"})},
            {"ground",named({"Rock"})},
            {"shrubs and boulders",named({"Shrubs","Outcrop"})},
            {"people and props",named({"Crowd","Seats","Prop"})},
            {"meadow",[this](bool out) {grass=!out; plants.visible(*scene,true,!out);}},
            {"trees",[this](bool out) {trees=!out; plants.visible(*scene,!out,true);}},
            {"cars",named({"Car"})},
            {"reflection of the lake",[this](bool out) {wi::graphics::GetDevice()->WaitForGPU(); setReflectionsEnabled(!out);}},
            {"shadows",[this](bool out) {setShadowsEnabled(!out);}}};
        return {{"nothing",[](bool) {}},
            {"waiting for the screen",[](bool out) {wi::eventhandler::SetVSync(!out);}},
            {"shadows",[this](bool out) {setShadowsEnabled(!out);}},
            {"reflection of the lake",[this](bool out) {wi::graphics::GetDevice()->WaitForGPU(); setReflectionsEnabled(!out);}},
            {"trees",[this](bool out) {trees=!out; plants.visible(*scene,!out,true);}},
            {"meadow",[this](bool out) {grass=!out; plants.visible(*scene,true,!out);}},
            {"AO",[this](bool out) {wi::graphics::GetDevice()->WaitForGPU(); setAO(out?AO_DISABLED:AO_HBAO);}},
            {"motion blur",[this](bool out) {wi::graphics::GetDevice()->WaitForGPU(); setMotionBlurEnabled(!out);}},
            {"bloom",[this](bool out) {wi::graphics::GetDevice()->WaitForGPU(); setBloomEnabled(!out);}},
            {"TAA",[](bool out) {wi::renderer::SetTemporalAAEnabled(!out);}},
            {"village",named({"Village"})},
            {"raceway",named({"Raceway"})},
            {"cars",named({"Car"})},
            {"people and props",named({"Kit","Seats","Person","Prop"})},
            {"shrubs",named({"Shrubs","Outcrop"})},
            {"occlusion test",[](bool out) {wi::renderer::SetOcclusionCullingEnabled(!out);}},
            {"1600x900",size(1600/1920.f)},
            {"1280x720",size(2/3.f)},
            {"nearly all pixels",size(.12f)}};
    }
    // The circuit to start again with, or -1, in a window or not.
    int travel=-1;
    bool boxed=false;
    // The menu of the program before this one, which had loaded the other circuit. The race begins without asking again.
    std::string wish;
    // The cover, or the picture of the circuit that was chosen in the program before this one. It is a window of its own while nothing can be
    // drawn and then lies over the scene until that is ready.
    alpine::Curtain curtain;
    float opening=1;
    int front() const {return wish.empty()?alpine::Map::Places:alpine::Map::chosen;}
    void raise(int land,bool whole) {
        const bool cover=land==alpine::Map::Places;
        const auto text=race.summary();
        curtain.open(std::filesystem::path(alpine::Map::picture(land)).wstring(),cover?.5f:0,whole,cover?L"":std::wstring(text.begin(),text.end()),cover?L"":L"LOADING");
    }
    void home()
    {
        fly.speed = 90;
        if(!alpine::Map::alps()) {fly.pos={-350,420,-1700}; fly.yaw=.12f; fly.pitch=-.20f; return;}
        fly.pos = {-420, 545, -1800};
        fly.yaw = .24f;
        fly.pitch = -.27f;
    }
    // A little above the road, looking along it.
    void beside(float metres,float side,float speed)
    {
        // Asked for before the road is loaded. start() asks again.
        if(route.line.empty()) return;
        const size_t i=std::lower_bound(route.arc.begin(),route.arc.end(),metres)-route.arc.begin();
        const auto p=route.at(i,side,2.4f),q=route.at(i+30,side,2.4f);
        fly.pos=p; fly.yaw=atan2f(q.x-p.x,q.z-p.z); fly.pitch=atan2f(q.y-p.y,hypotf(q.x-p.x,q.z-p.z)); fly.speed=speed;
    }
    void lakeStart()
    {
        if(!alpine::Map::alps()) {beside(alpine::Map::now().slim+40,7,30); return;}
        fly.pos = {96, 50, -67};
        fly.yaw = .12f;
        fly.pitch = -.038f;
        fly.speed = 35;
    }
    void shoreline()
    {
        if(!alpine::Map::alps()) {beside(1905,-3.5f,6); return;}
        fly.pos = {-95, 18.3f, -1132};
        fly.pitch = -0.12f;
        fly.yaw = 1.23f;
        fly.speed = 6;
    }
    void Load() override
    {
        curtain.belong();
        wi::renderer::SetOcclusionCullingEnabled(true);
        alpine::Map::start(unattended(),alpine::Pages::file,[](const char *word) {return wi::arguments::HasArgument(word);});
        alpine::Track::narrow(alpine::Map::narrow());
        race.land=pages.land=alpine::Map::chosen;
        alpine::Quality::start(unattended(),alpine::Pages::file);
        profile=wi::arguments::HasArgument("profile");
        if(profile) wi::profiler::SetEnabled(true);
        setExposure(1.04f);
        setContrast(1.024f);
        setSaturation(.955f);
        setColorGradingEnabled(true);
        setMotionBlurStrength(18.f);
        setTonemap(wi::renderer::Tonemap::ACES);
        setEyeAdaptionKey(0.19f);
        setEyeAdaptionRate(1.4f);
        setBloomThreshold(2.0f);
        setBloomEnabled(true);
        setShadowsEnabled(true);
        setAOPower(1.18f);
        setAORange(2.4f);
        // Contact shadows need normals for the whole screen first, 3.8 ms a frame. HBAO grounds objects for .1 ms.
        wi::renderer::SetScreenSpaceShadowsEnabled(false);
        setSSREnabled(false);
        setFXAAEnabled(false);
        wi::renderer::SetTemporalAAEnabled(true);
        sharpen();
        canvas_.fonts();
        wi::RenderPath3D::Load();
        lakeStart();
    }
    void start() override
    {
        setEyeAdaptionEnabled(true);
        setMotionBlurEnabled(alpine::Quality::built>alpine::Quality::Low);
        // Films and tests run beside other programs. What a stage of the loading leaves behind goes back to Windows before the next one.
        const bool spare=wi::arguments::HasArgument("film") || wi::arguments::HasArgument("racetest") || wi::arguments::HasArgument("pages");
        const auto rest=[spare] {if(spare) alpine::Film::rest();};
        const bool alps=alpine::Map::alps();
        stage("engine");
        alpine::Quality::Early pictures;
        pictures.start();
        race.garage.prepare();
        alpine::Sectors::read(*scene,terrain,alpine::Map::own("Land.tri"));
        route.load();
        if(alps) {
            transit.load();
            transit.grade(*scene->meshes.GetComponent(terrain.meshID));
            transit.open(*scene->meshes.GetComponent(terrain.meshID));
        }
        sectors.create(*scene,terrain,alps?transit.anchors(route.line):route.line);
        pictures.wait();
        stage("land");
        if (alps && terrain.peak != 1000.f)
            throw std::runtime_error("Expected summit at 1000 m");
        layers.bind(*scene->materials.GetComponent(terrain.materialID),
            {"Surfaces/rock_face_03","Surfaces/aerial_grass_rock","Surfaces/gravelly_sand","Surfaces/snow_02"}, true);
        alpine::Quality::mark(*scene->materials.GetComponent(terrain.materialID));
        rest();
        stage("ground maps");
        cliffs.create(*scene,terrain.materialID);
        stage("cliffs");
        ridges.create(*scene,alpine::Map::own("Ridges.bin").c_str());
        alpine::Quality::pare(*scene,ridges.meshID);
        auto &outer = *scene->materials.GetComponent(ridges.materialID);
        outer.userdata = scene->materials.GetComponent(terrain.materialID)->userdata;
        outer.SetOcclusionEnabled_Primary(true);
        scene->materials.GetComponent(terrain.materialID)->SetReflectance(.012f);
        outer.SetReflectance(.012f);
        outer.SetDirty();
        moods.sun=alpine::environment(*scene);
        moods.read("Sky/moods.txt");
        rest();
        stage("backdrop");
        route.create(*scene);
        stage("road");
        alpine::Scenery::create(*scene,route);
        stage("buildings");
        if(!alps) {maple.create(*scene,route); stage("maple pass");}
        rest();
        if(alps) {
            alpine::Districts::create(*scene,route);
            rest();
            shore.create(*scene,route);
            railway.create(*scene,transit);
            cableway.create(*scene,transit,route);
            boats.create(*scene);
            rest();
            stage("railway, lift and boats");
        }
        plants.create(*scene,route);
        rest();
        stage("plants");
        race.create(*scene,route,plants);
        stage("race");
        alpine::Quality::trim(*scene);
        rest();
        flags.create(*scene);
        for(auto id:{terrain.materialID,ridges.materialID,alpine::Crags::material}) moods.attach(*scene,id);
        moods.attachRock(*scene,terrain.materialID);
        for(auto id:{terrain.materialID,ridges.materialID}) moods.attachBlocks(*scene,id);
        if(alps) moods.attach(*scene,boats.paint);
        for(auto *group:{&route.shaded,&alpine::Scenery::shaded,&plants.shaded})
            for(auto id:*group) moods.attach(*scene,id);
        lighting.create(*scene);
        alpine::Moods::separate(*scene,race.hall.things);
        size_t firstMood=0;
        for(size_t i=0;i<moods.list.size();++i) if(wi::arguments::HasArgument(moods.list[i].name)) firstMood=i;
        if(const int asked=race.obey(wish);asked>=0) firstMood=std::min(size_t(asked),moods.list.size()-1);
        stage("lamps and flags");
        moods.apply(*scene,*this,firstMood);
        stage("sky");
        // look captures one mood, look with moods captures them all.
        look=wi::arguments::HasArgument("look");
        lookFirst=wi::arguments::HasArgument("moods")?0:firstMood;
        lookLast=wi::arguments::HasArgument("moods")?moods.list.size()-1:firstMood;
        survey=wi::arguments::HasArgument("survey");
        if(survey) hud=false;
        continuous=wi::arguments::HasArgument("tourtest");
        bench=continuous || wi::arguments::HasArgument("laptest");
        if(bench) { hud=false; route.touring=true; quick=wi::arguments::HasArgument("quick"); }

        forestCheck=wi::arguments::HasArgument("forestcheck");
        roadside=!forestCheck && wi::arguments::HasArgument("roadside");
        harbour=wi::arguments::HasArgument("boats");
        specimens=wi::arguments::HasArgument("specimens");
        review=!forestCheck && !roadside && wi::arguments::HasArgument("review");
        if(review || roadside || forestCheck || look || harbour || specimens) hud=false;
        if(wi::arguments::HasArgument("shots")) {
            // Names every material on screen that has no texture, and the extra ground triangles of the building sites.
            std::map<std::string,int> plain;
            for(size_t i=0;i<scene->meshes.GetCount();i++) for(auto &part:scene->meshes[i].subsets) {
                auto *mat=scene->materials.GetComponent(part.materialID);
                if(mat && !mat->textures[wi::scene::MaterialComponent::BASECOLORMAP].resource.IsValid()) {
                    auto *name=scene->names.GetComponent(part.materialID);
                    plain[name?name->name:"?"]++;
                }
            }
            std::ofstream list("bare.txt");
            list<<"site triangles "<<transit.added<<std::endl;
            for(auto &[name,n]:plain) list<<name<<' '<<n<<std::endl;
            // Every quad of the buildings, for Tools/overlaps.py. About 220 MB.
            const bool all=wi::arguments::HasArgument("faces");
            std::ofstream faces;
            if(all) faces.open("faces.bin",std::ios::binary);
            for(size_t i=0;all && i<scene->meshes.GetCount();i++) {
                auto &m=scene->meshes[i];
                auto *title=scene->names.GetComponent(scene->meshes.GetEntity(i));
                const bool built=title && title->name=="Village sector";
                if(!title || (m.subsets_per_lod && !built) || m.vertex_uvset_0.empty() || m.vertex_colors.empty() || title->name.find("Meadow")!=std::string::npos) continue;
                for(size_t q=0;q<(m.subsets_per_lod?m.subsets_per_lod:m.subsets.size());q++) {
                    auto &part=m.subsets[q];
                    auto *name=scene->names.GetComponent(part.materialID);
                    char text[24]{};
                    if(name) snprintf(text,sizeof text,"%s",name->name.c_str());
                    for(uint32_t k=0;k+5<part.indexCount;k+=6) {
                        const uint32_t *v=&m.indices[part.indexOffset+k];
                        if(v[2]!=v[3] || v[1]!=v[4]) continue;
                        const uint32_t mesh=uint32_t(i);
                        faces.write((char*)&mesh,4); faces.write(text,24);
                        for(int j:{0,1,2,5}) faces.write((char*)&m.vertex_positions[v[j]],12);
                        faces.write((char*)&m.vertex_colors[v[0]],4);
                    }
                }
            }
            std::ifstream in("shots.txt");
            for(std::string text;std::getline(in,text);) {
                std::istringstream words(text);
                Shot s;
                if(!(words>>s.name>>s.eye.x>>s.eye.y>>s.eye.z>>s.at.x>>s.at.y>>s.at.z)) continue;
                if(!(words>>s.clock)) s.clock=-1;
                shots.push_back(s);
            }
            if(shots.empty()) throw std::runtime_error("shots.txt is missing or empty");
            hud=false;
        }
        if(look || specimens || !shots.empty()) setMotionBlurEnabled(false);
        raceTest.on=wi::arguments::HasArgument("racetest");
        alpine::Quality::finish(*scene);
        canvas_.load();
        if(!alpine::Map::alps()) lakeStart();
        prepare();
        pages.readOnly=unattended();
        pages.read();
        if(wi::arguments::HasArgument("film")) {
            film.cover=wi::arguments::HasArgument("cover");
            film.create(wi::arguments::HasArgument("draft"),wi::arguments::HasArgument("patch"));
            film.weather=[this](const std::string &name) {for(size_t k=0;k<moods.list.size();k++) if(moods.list[k].name==name && k!=moods.current) {wi::graphics::GetDevice()->WaitForGPU(); moods.apply(*scene,*this,k);}};
            film.trains=[this](float t) {railway.time=cableway.time=t;};
        }
        race.staged=(!raceTest.on || wi::arguments::HasArgument("garage") || wi::arguments::HasArgument("travel") || wi::arguments::HasArgument("replay") || wi::arguments::HasArgument("tape")) && !film.on;
        // Runs that a test drives are nobody's.
        race.keeping=!unattended();
        if(wi::arguments::HasArgument("tape")) race.shelf="Replays-test";
        race.waiting=race.obey(wish)>=0;
        if(wi::arguments::HasArgument("race") || raceTest.on || film.on) race.open(*scene);
        preview = wi::arguments::HasArgument("preview");
        verify = wi::arguments::HasArgument("verify");
    }
    void tick(float dt) override
    {
        auto &taps = input.taps;
        // A film sets the time itself. The race can wait while everything else moves.
        const float real=std::max(dt,.0001f);
        float raceTime=dt;
        counted++; counting+=dt;
        if(counting>=.5f) {
            pictures=int(counted/counting+.5f); counted=0; counting=0;
            const bool running=race.phase==alpine::Race::Run && !race.paused && !watch.job.on,low=alpine::Quality::level==alpine::Quality::Low;
            const int fit=running && low?alpine::Quality::fit(pictures):alpine::Quality::size;
            slow=running && (low?fit>alpine::Quality::size:pictures<25)?slow+1:0;
            ample=fit<alpine::Quality::size?ample+1:0;
            if(low && (slow>=5 || ample>=6) && (!pages.readOnly || wi::arguments::HasArgument("adapt"))) {
                wi::graphics::GetDevice()->WaitForGPU();
                alpine::Quality::resize(fit); slow=ample=0;
                sharpen();
            }
            if(slow>=12 && !advised && !race.watching && !pages.readOnly && alpine::Quality::level>alpine::Quality::Low) {advised=true; race.say("RUNS SLOWLY?   ESC   SETTINGS   QUALITY",7);}
        }
        if(film.on) {
            race.mood=&moods.list[moods.current];
            for(int k=0;k<40 && film.hurry();k++) {
                const auto [all,ride]=film.step(race,boats,input);
                if(!film.hurry()) break;
                if(alpine::Map::alps()) boats.update(*scene,all*race.tempo,fly.pos);
                race.update(*scene,input,ride,pages.pointer,lighting);
                display.update(race,all);
                race.sound.expose(alpine::Mixer::rate/film.fps);
            }
            const auto [all,ride]=film.step(race,boats,input);
            dt=all; raceTime=ride;
            fade=film.rolling?film.light():-1;
        }
        if(paceTest.on) raceTime=paceTest.beat(dt);
        // The page behind Escape keeps all keys while it is open.
        // While a video is made every picture is a sixtieth of a second, however long it takes.
        if(watch.job.on) dt=raceTime=1.f/alpine::Cinema::fps;
        // So do the list of runs and a run that is shown again.
        const bool esc=(watch.on || runs.open) && std::exchange(pages.escape,false),listed=runs.update(race,input,pages.pointer,esc,dt);
        if(watch.on && !listed) watch.update(race,*scene,input,pages.pointer,esc,dt);
        const bool away=listed || watch.on,paged=away || pages.update(race,input,dt);
        if(away) pages.show=std::max(0.f,pages.show-dt*6);
        if(pages.busy && !watch.job.on && window && GetForegroundWindow()!=window) PostMessageW(window,WM_KILLFOCUS,0,0);
        pages.busy=watch.job.on;
        const bool racing=race.phase!=alpine::Race::Off;
        // Everything around the cars slows down with them at the finish.
        const float pace=film.on || watch.job.on?race.tempo:wi::renderer::GetGameSpeed();
        // The engine blurs by speed in scene time. In slow motion the shutter stays as short as it was.
        setMotionBlurStrength((racing?race.shutter():18.f)*pace);
        if(!racing && taps[VK_RETURN]) {route.touring=false; race.open(*scene); taps[VK_RETURN]=false;}
        // The game has its own keys. Only the moods and the function keys below stay.
        if(racing) taps[VK_HOME]=taps[VK_F4]=taps[VK_F8]=taps[VK_F11]=false;
        if(taps[VK_HOME] || taps[VK_F4] || taps[VK_F8] || taps[VK_F11]) route.touring=false;
        if(!racing && taps['R']) route.touring=!route.touring;
        if(taps['T']) changeMood(race.sky()+1);
        if(taps['Y']) {autoMood=!autoMood; moodTime=0;}
        if(autoMood && (moodTime+=dt)>75) changeMood(moods.current+1);
        if(fade>-1 && !film.on) {
            float before=fade;
            fade-=std::min(dt,.05f)*2.6f;
            if(before>0 && fade<=0) {
                wi::graphics::GetDevice()->WaitForGPU();
                moods.apply(*scene,*this,nextMood);
            }
        }
        if(wanted>=0 && !race.hall.shown) {
            const int next=wanted;
            wanted=-1;
            if(race.phase==alpine::Race::Menu && size_t(next)!=moods.current) {
                wi::graphics::GetDevice()->WaitForGPU();
                moods.apply(*scene,*this,next);
            } else if(size_t(next)!=moods.current) changeMood(next);
        }
        if(!racing && taps['B']) setMotionBlurEnabled(!getMotionBlurEnabled());
        if(!racing && taps['G']) setColorGradingEnabled(!getColorGradingEnabled());
        if (taps[VK_HOME])
            home();
        if (taps[VK_F8]) lakeStart();
        if (taps[VK_F4]) shoreline();
        if (taps[VK_F7]) foliage=!foliage;
        if (taps[VK_F9]) grass=!grass;
        if (taps[VK_F10]) trees=!trees;
        if(alpine::Map::alps()) {
            railway.update(*scene,dt*pace);
            cableway.update(*scene,dt*pace);
            boats.update(*scene,dt*pace,fly.pos);
        }
        if(taps[VK_F7] || taps[VK_F9]) for(auto id:shore.plants) scene->objects.GetComponent(id)->SetRenderable(foliage && grass);
        if (taps[VK_F7] || taps[VK_F9] || taps[VK_F10])
            plants.visible(*scene,foliage && trees,foliage && grass);
        if (taps[VK_F11]) {
            fly.pos={92,380,720};
            fly.yaw=alpine::Map::alps()?2.7f:3.5f;
            fly.pitch=-.31f;
            fly.speed=35;
        }
        if (taps[VK_F5])
        {
            clouds = !clouds;
            auto &sky = scene->weathers[0];
            sky.SetVolumetricClouds(clouds);
            sky.SetVolumetricCloudsCastShadow(clouds);
        }
        if (taps[VK_F6])
        {
            wi::graphics::GetDevice()->WaitForGPU();
            setEyeAdaptionEnabled(!getEyeAdaptionEnabled());
        }
        if (taps[VK_F1])
            hud = !hud;
        if (taps[VK_F2])
        {
            wire = !wire;
            wi::renderer::SetWireframeMode(wire ? wi::renderer::WIREFRAME_ONLY : wi::renderer::WIREFRAME_DISABLED);
        }
        if (taps[VK_F3] && !alpine::Quality::waits())
        {
            height = !height;
            wi::graphics::GetDevice()->WaitForGPU();
            sectors.heightView(*scene, height);
            cliffs.sectors.heightView(*scene, height);
        }
        if(route.touring) {
            if(continuous) route.travel=readyFrames>150?route.travel+32.f*std::min(dt,.08f):0.f;
            else if(quick) {const int k=std::max(int(readyFrames)-150,0); route.travel=std::min(k/stretch,9)*route.arc.back()/10+std::max(k%stretch-settling,0)*3.f;}
            else if(bench) route.travel=readyFrames>150?(readyFrames-150)*3.f:0.f;
            else route.travel=fmodf(route.travel+32.f*std::min(dt,.08f),route.arc.back());
            fly.pos=route.sample(route.travel);
            auto p=route.sample(route.travel+15.f);
            fly.yaw=atan2f(p.x-fly.pos.x,p.z-fly.pos.z);
            fly.pitch=atan2f(p.y-fly.pos.y,15.f)-.034f;
            fly.update(*camera,{},0);
        } else if(race.phase==alpine::Race::Off) fly.update(*camera,paged?runtime::Input{}:input,dt);
        race.mood=&moods.list[moods.current];
        auto range=wi::profiler::BeginRangeCPU("Game: race");
        race.update(*scene,input,raceTime,pages.pointer,lighting);
        wi::profiler::EndRange(range);
        if(film.on) {
            wi::renderer::SetGameSpeed((film.taking()?race.tempo:1)/film.fps/real);
            if(film.taking() || film.hurry()) race.sound.expose(alpine::Mixer::rate/film.fps);
        }
        if(watch.job.on) {
            wi::renderer::SetGameSpeed(std::max(race.tempo,1e-4f)/alpine::Cinema::fps/real);
            watch.hear(race);
        }
        display.update(race,dt);
        pages.settle();
        pages.hide=!pages.open && race.phase>alpine::Race::Menu && !(race.phase==alpine::Race::Done && race.board) && !(watch.on && (watch.still || watch.sheet || watch.idle<3.6f));
        if(race.phase!=alpine::Race::Off) race.apply(*camera,fly);
        range=wi::profiler::BeginRangeCPU("Game: flags");
        flags.update(*scene,dt*pace,fly.pos);
        // The garage is darker than the land, and its tubes must not fog the picture.
        const bool indoors=race.hall.shown && race.phase==alpine::Race::Menu;
        setEyeAdaptionKey(indoors?.125f:moods.list[moods.current].key);
        setBloomThreshold(indoors?3.6f:2.f);
        if(!alpine::Map::alps()) maple.tick(*scene,fly.pos,race.hall.shown && race.phase==alpine::Race::Menu);
        wi::profiler::EndRange(range);
        range=wi::profiler::BeginRangeCPU("Game: lights");
        lighting.update(*scene,moods.list[moods.current],fly.pos,racing && !race.field.empty()?XMFLOAT3{float(race.me().car.x),race.me().car.y,float(race.me().car.z)}:fly.pos);
        wi::profiler::EndRange(range);
        range=wi::profiler::BeginRangeCPU("Game: trees");
        if (foliage && trees) {
            auto mode=alpine::Vegetation::TreeView::Auto;
            // Two views, one with the sun behind the camera and one against it.
            if(forestCheck && (readyFrames<180 || readyFrames>360))
                mode=readyFrames<90 || (readyFrames>360 && readyFrames<=480) ? alpine::Vegetation::TreeView::Detailed : alpine::Vegetation::TreeView::Distant;
            plants.streamTrees(*scene,fly.pos,mode);
        }
        wi::profiler::EndRange(range);
        range=wi::profiler::BeginRangeCPU("Game: meadow");
        if (foliage && grass) plants.meadow.stream(*scene,{fly.pos,fly.yaw,fly.pitch,camera->width/std::max(1.f,camera->height)});
        wi::profiler::EndRange(range);
        if(race.phase==alpine::Race::Off) {
            camera->zNearP = 0.3f;
            camera->zFarP = 10000;
            camera->fov = XMConvertToRadians(57.f);
            camera->UpdateCamera();
        }
    }
    void PreRender() override
    {
        if(pipelineReady) wi::RenderPath3D::PreRender();
    }
    void Render() const override
    {
        if(!pipelineReady) return;
        flags.upload(*scene);
        race.fx.upload(*scene);
        lighting.upload(*scene);
        alpine::Quality::spare(*scene,visibility_main);
        const bool carried=porter.send(*scene),calm=lull.begin(*scene);
        shade.begin(*scene,visibility_main);
        wi::RenderPath3D::Render();
        if(carried) porter.turn(*scene);
        if(calm) lull.end(*scene);
        shade.end(*scene);
        if(film.taking()) film.shoot([this](wi::graphics::CommandList cmd) {Compose(cmd);});
        if(watch.job.taking) {
            clean=true;
            watch.reel.shoot([this](wi::graphics::CommandList cmd) {Compose(cmd);});
            clean=false;
        }
    }
    void Compose(wi::graphics::CommandList cmd) const override
    {
        if(!pipelineReady) {
            const alpine::Brush brush(canvas_,cmd,GetLogicalWidth(),GetLogicalHeight(),pages.pointer);
            alpine::Hud::warm(brush);
            alpine::Hud::poster(brush,front(),1,race.summary(),"LOADING");
            return;
        }
        wi::RenderPath3D::Compose(cmd);
        if(fade>-1) {
            wi::image::Params cover(0,0,GetLogicalWidth(),GetLogicalHeight(),{0,0,0,1-fabsf(fade)});
            cover.blendFlag=wi::enums::BLENDMODE_ALPHA;
            wi::image::Draw(nullptr,cover,cmd);
        }
        pages.pointer.hits.clear();
        const alpine::Brush brush(canvas_,cmd,GetLogicalWidth(),GetLogicalHeight(),pages.pointer);
        if(hud && race.phase!=alpine::Race::Off) display.draw(brush,race);
        if(hud && showRate && race.phase!=alpine::Race::Off && !film.on && !race.watching) alpine::Hud::rate(brush,pictures);
        if(hud && race.phase==alpine::Race::Off && !pages.open) tour(brush);
        if(clean) brush.rule(-1,-1,brush.W+2,alpine::Brush::H+2,{0,0,0,1-watch.light()});
        else if(hud || watch.job.on || watch.sheet) watch.draw(brush,race);
        runs.draw(brush,race);
        pages.draw(brush,race,input);
        alpine::Hud::poster(brush,front(),opening,race.summary(),"LOADING");
    }
    // The few words over the free flight. All keys are listed behind Escape.
    void tour(const alpine::Brush &b) const
    {
        using C=alpine::Canvas;
        const auto dim=alpine::Brush::faded(C::white,.80f);
        b.veil("haze",-190,-170,760,470,.36f,.62f);
        b.veil("haze",-260,900,1560,330,.30f,.55f);
        b.text(48,38,17,alpine::Map::alps()?"A L P I N E    /    0 2":"T O U G E    /    0 3",C::mint,alpine::Brush::Left,.08f);
        b.text(46,60,46,alpine::Map::now().name,C::white,alpine::Brush::Left,.08f);
        b.text(48,122,18,height?std::string("ELEVATION    /    0 - 1,000 M"):std::string(alpine::Map::now().region)+"    /    "+alpine::Map::now().length,dim);
        b.text(48,150,18,moods.list[moods.current].label+(autoMood?"    /    changing":""),dim);
        char line[160];
        snprintf(line,sizeof line,"%d FPS    /    X %.0f    Y %.0f    Z %.0f m    /    %.0f m/s",pictures,fly.pos.x,fly.pos.y,fly.pos.z,route.touring?32.f:fly.speed);
        b.text(48,972,17,line,dim);
        float x=48;
        x=b.hint(x,1010,{"ENTER"},"RACE",C::mint);
        x=b.hint(x,1010,{"ESC"},"CONTROLS AND SETTINGS",C::mint);
        x=b.hint(x,1010,{"R"},route.touring?"STOP THE TOUR":"GUIDED TOUR");
        x=b.hint(x,1010,{"T"},"WEATHER");
        x=b.hint(x,1010,{"W","A","S","D"},"FLY");
        b.hint(x,1010,{"F1"},"HIDE THIS");
    }
    unsigned readyFrames = 0,waited = 0;
    wi::jobsystem::context nudge;
    void afterFrame(HWND h, std::ostream &log) override
    {
        auto &taps = input.taps;
        auto &keys = input.keys;
        window=watch.window=h;
        pages.attach(h);
        // The program draws by itself now.
        if(travel<0 && frames>=3) curtain.close();
        if(pages.quitting) {PostMessage(h,WM_CLOSE,0,0); return;}
        // Wicked publishes finished pipelines on EVENT_THREAD_SAFE_POINT
        // at the beginning of the next frame. Never draw meshes before it.
        if(!pipelineReady) {
            // A worker of the engine can miss the call for the last job of a burst and would sleep for ever. Empty jobs wake all of them.
            if(++waited%30==0) {
                nudge.priority=wi::jobsystem::Priority::Low;
                for(uint32_t k=wi::jobsystem::GetThreadCount(nudge.priority);k>0;k--) wi::jobsystem::Execute(nudge,[](wi::jobsystem::JobArgs) {});
            }
            if(!wi::renderer::IsPipelineCreationActive()) {
                pipelineReady=true;
                if(waited>=30) log<<"shader workers were woken after "<<waited<<" frames"<<std::endl;
                stage("first picture");
                log<<"pipeline ready after "<<frames<<" loading frames, "<<GetTickCount64()/1000.-born<<" s"<<stages.str()<<std::endl;
            }
            return;
        }
        ++readyFrames;
        // Trees and shadows near the camera need a moment. Tests look at the scene at once.
        if(readyFrames>45 || unattended()) opening=std::max(0.f,opening-(unattended()?1.f:std::min(1/std::max(fps,20.f),.05f)*2.2f));
        // The cover is not shown again.
        if(opening<=0) canvas_.posters[alpine::Map::Places]={};
        if(race.waiting && travel<0 && readyFrames>45) {
            race.waiting=false;
            if(tapeWish.empty()) race.begin(*scene);
            else play(std::filesystem::path(race.shelf)/std::exchange(tapeWish,{}),alpine::Map::chosen,tapeVideo);
        }
        if(bench) {
            using Clock=std::chrono::steady_clock;
            if(readyFrames==30) {
                wi::graphics::GetDevice()->WaitForGPU();
                SetWindowLongPtr(h,GWL_STYLE,WS_POPUP|WS_VISIBLE);
                SetWindowPos(h,nullptr,0,0,1920,1080,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
            }
            if(readyFrames==150) {
                RECT r{}; GetClientRect(h,&r);
                auto size=GetInternalResolution();
                log<<"lap "<<r.right<<"x"<<r.bottom<<" internal "<<size.x<<"x"<<size.y<<std::endl;
                if(r.right!=1920 || r.bottom!=1080 || size.x!=uint32_t(1920*resolutionScale) || size.y!=uint32_t(1080*resolutionScale)) {
                    log<<"lap rejected, unexpected render size"<<std::endl;
                    bench=false;
                    route.touring=false;
                    PostMessage(h,WM_CLOSE,0,0);
                    return;
                }
                if(!quick) {
                    timings.exceptions(std::ios::failbit|std::ios::badbit);
                    timings.open(continuous?"tour.csv":"lap.csv");
                    timings<<"metres,ms\n";
                }
                last=Clock::now();
            } else if(readyFrames>150) {
                auto now=Clock::now();
                if(quick) {
                    const int k=int(readyFrames)-151;
                    if(k<stretch*10) {
                        // The next frames stand still, so the capture costs the numbers nothing.
                        if(profile && k%stretch==stretch-1) runtime::capture(("profile-"+std::to_string(k/stretch)+".jpg").c_str());
                        if(k%stretch>settling) spans[k/stretch].push_back(std::chrono::duration<float,std::milli>(now-last).count());
                        last=now;
                        return;
                    }
                    float sum=0;
                    for(auto &v:spans) {
                        const float mean=std::accumulate(v.begin(),v.end(),0.f)/v.size();
                        log<<"stretch "<<mean<<" ms"<<std::endl;
                        sum+=mean/10;
                    }
                    log<<"quick lap "<<sum<<" ms, FPS "<<1000/sum<<std::endl;
                    bench=route.touring=false;
                    PostMessage(h,WM_CLOSE,0,0);
                    return;
                }
                timings<<route.travel<<","<<std::chrono::duration<double,std::milli>(now-last).count()<<"\n";
                last=now;
                // Pass timings are drawn on screen. Captures stall, so never use these laps as benchmarks.
                if(profile && readyFrames%1000==0) runtime::capture(("profile-"+std::to_string(readyFrames/1000)+".jpg").c_str());
                if(route.travel>=route.arc.back()) {
                    timings.close();
                    log<<"lap complete "<<route.arc.back()<<std::endl;
                    PostMessage(h,WM_CLOSE,0,0);
                }
            }
            return;
        }
        // Regenerated terrain moves the buildings. Look at the densest group from the lake side.
        auto overlook=[&](const char *file,float away,float up) {
            struct Site {float x,z,y,c,s;};
            std::ifstream in(file,std::ios::binary);
            std::vector<Site> sites;
            for(Site p;in.read((char*)&p,sizeof p);) sites.push_back(p);
            if(sites.empty()) return;
            auto crowd=[&](const Site &p) {
                return std::count_if(sites.begin(),sites.end(),[&](const Site &q){return hypotf(p.x-q.x,p.z-q.z)<75;});
            };
            auto p=*std::max_element(sites.begin(),sites.end(),[&](const Site &a,const Site &b){return crowd(a)<crowd(b);});
            float d=hypotf(p.x,p.z);
            fly.pos={p.x*(1-away/d),p.y+up,p.z*(1-away/d)};
            fly.yaw=atan2f(p.x,p.z);
            fly.pitch=-atan2f(up-3,away);
        };
        if(look) {
            // Full HD captures of the same places for before and after comparisons.
            static constexpr const char *names[]={"lake","drive","cut","field","wide","station","bridge","village","face","wall","meadow","yard","verge","shelter","cafe","shop"};
            // Name views on the command line to capture only those.
            std::vector<size_t> chosen;
            for(size_t i=0;i<std::size(names);++i) if(wi::arguments::HasArgument(names[i])) chosen.push_back(i);
            // Both sides of the road every 400 metres, numbered from 100.
            constexpr size_t both=100;
            if(wi::arguments::HasArgument("scan")) for(size_t i=0;i<48;++i) chosen.push_back(both+i);
            if(chosen.empty()) for(size_t i=0;i<std::size(names);++i) chosen.push_back(i);
            constexpr unsigned hold=64, settle=520; // Overlay notices from graphics tools fade within a few seconds.
            if(readyFrames==1) {
                wi::graphics::GetDevice()->WaitForGPU();
                SetWindowLongPtr(h,GWL_STYLE,WS_POPUP|WS_VISIBLE);
                SetWindowPos(h,nullptr,0,0,1920,1080,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
            }
            unsigned frame=readyFrames>settle?readyFrames-settle-1:0;
            size_t views=chosen.size(), step=frame/hold, mood=lookFirst+step%(lookLast-lookFirst+1), view=step/(lookLast-lookFirst+1);
            if(readyFrames<=settle) view=0;
            if(view>=views) {PostMessage(h,WM_CLOSE,0,0);look=false;return;}
            view=chosen[view];
            auto along=[&](float d,float yaw,float pitch) {
                fly.pos=route.sample(d);
                auto q=route.sample(d+16);
                fly.yaw=atan2f(q.x-fly.pos.x,q.z-fly.pos.z)+yaw;
                fly.pitch=pitch;
            };
            if(view>=both) along((view-both)/2*400.f+120,view%2?1.05f:-1.05f,.12f);
            switch(view) {
            case 0: lakeStart(); fly.pitch=.03f; break;
            case 1: along(4200,0,.03f); break;
            case 2: along(3750,.22f,.04f); break;
            case 3: along(5370,.39f,.03f); break;
            case 4: home(); break;
            case 5: along(2150,.36f,.05f); break;
            case 6: along(60,-.2f,0); break;
            case 7: overlook("Serein/Village.bin",92,27); break;
            // Square on to rock, near and far. Oblique views hide stretching.
            case 8: along(3690,1.25f,.42f); break;
            case 9: fly.pos={92,420,900}; fly.yaw=0; fly.pitch=.12f; break;
            // Standing height in open grass, beside a house and behind the guard rail.
            case 10: fly.pos={-412.6f,10.9f,-1127.8f}; fly.yaw=2.6f; fly.pitch=-.10f; break;
            case 11: fly.pos={-853,27.2f,-902}; fly.yaw=2.76f; fly.pitch=-.28f; break;
            case 13: along(6912,.95f,.02f); break;
            case 14: along(7722,-.75f,0); break;
            case 15: along(8946,.62f,0); break;
            case 12: {
                along(5370,.30f,-.10f);
                auto q=route.sample(5386);
                float dx=q.x-fly.pos.x,dz=q.z-fly.pos.z,d=hypotf(dx,dz);
                fly.pos.x+=9.6f*dz/d; fly.pos.z-=9.6f*dx/d; fly.pos.y+=.2f; break;
            }
            }
            if(readyFrames>settle && frame%hold==0 && mood!=moods.current) moods.apply(*scene,*this,mood);
            if(readyFrames>settle && frame%hold==hold-1)
                runtime::capture((view>=both ? "scan-"+std::to_string((view-both)/2*400+120)+(view%2?"-right.jpg":"-left.jpg")
                    : "look-"+moods.list[mood].name+"-"+names[view]+".jpg").c_str());
            return;
        }
        if(wi::arguments::HasArgument("pages")) {
            if(readyFrames==1) {
                wi::graphics::GetDevice()->WaitForGPU();
                SetWindowLongPtr(h,GWL_STYLE,WS_POPUP|WS_VISIBLE);
                SetWindowPos(h,nullptr,0,0,1920,1080,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
            }
            if(readyFrames==200) pagesTest.create(h,pages,race,input,log,*this);
            if(pagesTest.on) pagesTest.step(h);
            return;
        }
        if(film.on) {
            if(readyFrames==1) {
                wi::graphics::GetDevice()->WaitForGPU();
                SetWindowLongPtr(h,GWL_STYLE,WS_POPUP|WS_VISIBLE);
                SetWindowPos(h,nullptr,0,0,alpine::Film::width,alpine::Film::height,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
            }
            if(readyFrames%(film.rolling?900:60)==10) film.rest();
            if(readyFrames==260) film.start(race,*scene);
            if(film.done()) {film.finish(race,log); PostMessage(h,WM_CLOSE,0,0);}
            return;
        }
        if(raceTest.on) {
            if(readyFrames==1) {
                wi::graphics::GetDevice()->WaitForGPU();
                SetWindowLongPtr(h,GWL_STYLE,WS_POPUP|WS_VISIBLE);
                SetWindowPos(h,nullptr,0,0,1920,1080,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
                size_t limits=0;
                for(int i=0;i<race.track.count();i++) limits+=race.track.high[i]<9 || race.track.low[i]>-9;
                log<<"Car "<<race.garage.file<<" triangles, "<<race.garage.triangles<<" in the finest level, limited width at "<<limits<<" of "<<race.track.count()<<", "<<race.solidParts<<" solid points on "<<race.track.rails.tiles.size()+race.track.rest.tiles.size()<<" tiles"<<std::endl;
            }
            if(wi::arguments::HasArgument("pace")) {
                if(readyFrames==262) {
                    paceTest.parts=parts();
                    paceTest.census=[this,&log] {census(log);};
                    paceTest.start(race,*scene);
                }
                if(readyFrames>262 && !paceTest.step(race,log)) PostMessage(h,WM_CLOSE,0,0);
                return;
            }
            if(wi::arguments::HasArgument("travel")) {
                // First the way out of the garage to the other circuit, then, in the program that this one starts, the arrival there.
                if(wish.empty()) {
                    if(readyFrames==200) {race.land=(alpine::Map::chosen+1)%alpine::Map::Places; race.mode=alpine::Race::Duel; race.laps=2; race.level=0; race.team=4; changeMood(moods.list.size()-1);}
                    if(readyFrames==260) runtime::capture("travel-menu.jpg");
                    if(readyFrames==262) input.taps[VK_RETURN]=true;
                    if(race.card>=1 && race.leaving>0 && !race.waiting) runtime::capture("travel-card.jpg");
                } else {
                    for(auto [at,name]:{std::pair{44,"travel-wait.jpg"},std::pair{70,"travel-fade.jpg"},std::pair{300,"travel-grid.jpg"}}) if(readyFrames==at) runtime::capture(name);
                    if(readyFrames==302) {
                        log<<"arrived: "<<alpine::Map::now().name<<", "<<race.summary()<<", car "<<race.team<<", weather "<<moods.list[moods.current].name<<", phase "<<race.phase<<", hall "<<race.hall.shown<<std::endl;
                        PostMessage(h,WM_CLOSE,0,0);
                    }
                }
                return;
            }
            // A run that "racetest replay keep" has left on the other circuit: this program ends, the next one shows it.
            if(wi::arguments::HasArgument("tape")) {
                const bool there=watch.on && readyFrames>=300;
                if(readyFrames==200 && !watch.on) {
                    for(auto &run:alpine::Replay::list(race.shelf)) if(run.head.circuit!=alpine::Map::chosen) {log<<"replay: a run of the other circuit"<<std::endl; runs.act(run,alpine::Runs::Show); return;}
                    log<<"replay: no run of the other circuit FAILED"<<std::endl;
                    PostMessage(h,WM_CLOSE,0,0);
                }
                if(there) {
                    runtime::capture("tape-there.jpg");
                    log<<"replay: shown on "<<alpine::Map::now().name<<" at "<<watch.t<<" s"<<(race.watching && race.headline.empty() && !race.waiting?" ok":" FAILED")<<std::endl;
                    PostMessage(h,WM_CLOSE,0,0);
                }
                return;
            }
            if(wi::arguments::HasArgument("replay")) {
                if(readyFrames==200) replayTest.start(race,*scene,watch,runs,pages,input,log);
                if(readyFrames>200 && !replayTest.step(race)) PostMessage(h,WM_CLOSE,0,0);
                return;
            }
            if(wi::arguments::HasArgument("garage")) {
                if(readyFrames==200) race.sound.record();
                if(readyFrames>262 && !raceTest.garage(race,input,log)) PostMessage(h,WM_CLOSE,0,0);
                return;
            }
            if(readyFrames==260) runtime::capture("race-menu.jpg");
            if(readyFrames==262) raceTest.start(race,*scene,input,log,moods,[this](size_t k) {wi::graphics::GetDevice()->WaitForGPU(); moods.apply(*scene,*this,k);});
            if(readyFrames>262 && !raceTest.step(race,fps,log)) PostMessage(h,WM_CLOSE,0,0);
            return;
        }
        if(!shots.empty()) {
            constexpr unsigned hold=60, settle=420;
            if(readyFrames==1) {
                wi::graphics::GetDevice()->WaitForGPU();
                SetWindowLongPtr(h,GWL_STYLE,WS_POPUP|WS_VISIBLE);
                SetWindowPos(h,nullptr,0,0,1920,1080,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
            }
            unsigned frame=readyFrames>settle?readyFrames-settle-1:0;
            size_t i=frame/hold;
            if(i>=shots.size()) {PostMessage(h,WM_CLOSE,0,0);shots.clear();return;}
            const auto &s=shots[i];
            float x=s.at.x-s.eye.x,y=s.at.y-s.eye.y,z=s.at.z-s.eye.z;
            if(s.clock>=0) railway.time=cableway.time=s.clock;
            fly.pos=s.eye; fly.yaw=atan2f(x,z); fly.pitch=atan2f(y,hypotf(x,z));
            if(readyFrames>settle && frame%hold==hold-1) runtime::capture(("shot-"+s.name+".jpg").c_str());
            return;
        }
        if(survey) {
            static constexpr struct {float distance,yaw,pitch; const char *file;} views[]={
                {391,0,-.04f,"pavement.jpg"}, {960,-.39f,-.06f,"terrace.jpg"},
                {2150,.36f,-.035f,"station.jpg"}, {3750,.22f,.04f,"cut.jpg"},
                {3810,0,.02f,"portal.jpg"},{3942,0,.03f,"gallery.jpg"},
                {4048,0,0,"exit.jpg"},{5370,.39f,-.03f,"field.jpg"},
                {8380,0,-.045f,"hamlet.jpg"},{0,0,0,"marina.jpg"},
                {-1,0,0,"arches.jpg"},{-2,0,0,"lift.jpg"},{-3,0,0,"ferry.jpg"},
                {-6,0,0,"train.jpg"},{-7,0,0,"tunnel.jpg"},{-8,0,0,"summit.jpg"},{-9,0,0,"dock.jpg"},
                {-4,0,0,"verge.jpg"},{-5,0,0,"cottages.jpg"},{879,.67f,.04f,"arrival.jpg"},{8954,.82f,.02f,"shops.jpg"}};
            size_t index=(readyFrames-1)/72;
            if(readyFrames%72==1 && index<std::size(views)) {
                auto v=views[index];
                fly.pos=route.sample(std::max(0.f,v.distance));
                auto q=route.sample(v.distance+16);
                fly.yaw=atan2f(q.x-fly.pos.x,q.z-fly.pos.z)+v.yaw;
                fly.pitch=v.pitch;
                auto aim=[&](XMFLOAT3 eye,XMFLOAT3 at,float clock) {
                    railway.time=cableway.time=clock;
                    fly.pos=eye;
                    fly.yaw=atan2f(at.x-eye.x,at.z-eye.z); fly.pitch=atan2f(at.y-eye.y,hypotf(at.x-eye.x,at.z-eye.z));
                };
                if(v.distance==-1) aim({-1812,105,-322},{-1986,125,-354},14);
                if(v.distance==-2) aim({1514.9f,31.7f,-378.6f},{1562,33.5f,-363.8f},10);
                if(v.distance==-6) aim({-1858,123.5f,248},{-1883,122.8f,212},52.6f);
                if(v.distance==-7) aim({-1826.5f,120,357},{-1821,117,387},63);
                if(v.distance==-8) aim({2049.5f,352,-380.4f},{2118,349,-341.7f},72);
                if(v.distance==-9) aim({1615.5f,44,-348.7f},{1578,34,-363.2f},3);
                if(v.distance==-3) {
                    auto p=scene->transforms.GetComponent(boats.launch)->translation_local;
                    fly.pos={p.x+15,4,p.z-26}; fly.yaw=-.41f; fly.pitch=-.11f;
                }
                if(v.distance==-4) {fly.pos=route.sample(1790); fly.yaw+=1.f; fly.pitch=-.23f;}
                if(v.distance==-5) overlook("Serein/Houses.bin",48,15);
                if(v.distance==0) {
                    struct {float x,z,y,c,s;} p;
                    std::ifstream in("Serein/Piers.bin",std::ios::binary);
                    if(in.read((char*)&p,sizeof p)) {
                        // Stand off the end of the first pier and look back along it.
                        fly.pos={p.x+p.c*46-p.s*17,4.6f,p.z+p.s*46+p.c*17};
                        fly.yaw=atan2f(p.x+p.c*12-fly.pos.x,p.z+p.s*12-fly.pos.z); fly.pitch=-.07f;
                    }
                }
            }
            if(readyFrames%72==0 && index<std::size(views)) {
                runtime::capture(views[index].file);
                log<<views[index].file<<" "<<fps<<" FPS"<<std::endl;
                if(index+1==std::size(views)) PostMessage(h,WM_CLOSE,0,0);
            }
            return;
        }
        if(forestCheck) {
            switch(readyFrames) {
            case 1: fly.pos=route.sample(1300); fly.yaw=.61f; fly.pitch=-.046f; break;
            case 90: runtime::capture("forest-detail.jpg"); break;
            case 180: runtime::capture("forest-distant.jpg"); break;
            case 270: runtime::capture("forest-auto.jpg"); fly.yaw=1.345f; break;
            case 360: {
                runtime::capture("forest-road.jpg");
                fly.pos=route.sample(6912);
                auto q=route.sample(6928);
                fly.yaw=atan2f(q.x-fly.pos.x,q.z-fly.pos.z)+.95f;
                fly.pitch=.12f;
                break;
            }
            case 480: runtime::capture("forest-back-detail.jpg"); break;
            case 570: runtime::capture("forest-back-distant.jpg"); PostMessage(h,WM_CLOSE,0,0); break;
            }
        }
        if(roadside) {
            auto approach=[&](float distance) {
                fly.pos=route.sample(distance);
                auto p=route.sample(distance+15.f);
                fly.yaw=atan2f(p.x-fly.pos.x,p.z-fly.pos.z);
                fly.pitch=atan2f(p.y-fly.pos.y,15.f);
            };
            switch(readyFrames) {
            case 1: approach(25); break;
            case 90: runtime::capture("bridge-lamps.jpg"); approach(603); break;
            case 180: runtime::capture("turn-left.jpg"); approach(2641); break;
            case 270: runtime::capture("turn-right.jpg"); PostMessage(h,WM_CLOSE,0,0); break;
            }
        }
        if(specimens) {
            // One tree of each kind, close and from afar, then a series in light and strong wind.
            auto aim=[&](XMFLOAT3 at,float away,float up,float high) {
                auto w=scene->weather.windDirection;
                float l=hypotf(w.x,w.z);
                fly.pos={at.x-w.z/l*away,at.y+up,at.z+w.x/l*away};
                fly.yaw=atan2f(at.x-fly.pos.x,at.z-fly.pos.z);
                fly.pitch=atan2f(at.y+high-fly.pos.y,away);
            };
            unsigned f=readyFrames;
            if(f==1) row=plants.parade(*scene,{-398,0,-1150},8.6f);
            if(f>=60 && f<300 && f%30==0) aim(row[f/30-2],9,1.8f,4.5f);
            if(f>=60 && f<300 && f%30==29) runtime::capture(("specimen-"+std::to_string(f/30-2)+".jpg").c_str());
            if(f==300 || f==700) {
                aim({(row[3].x+row[4].x)/2,row[3].y,(row[3].z+row[4].z)/2},40,3,9);
                if(f==700) for(size_t i=0;i<moods.list.size();i++) if(moods.list[i].name=="storm") moods.apply(*scene,*this,i);
            }
            unsigned g=f>=700?f-700:f-300;
            if(f>=300 && g>=60 && g<360 && g%10==0) {
                std::string file=std::string(f<700?"wind-day-":"wind-storm-")+std::to_string(g/10-6)+".jpg";
                runtime::capture(file.c_str());
                log<<file<<" at "<<scene->time<<" s, wind "<<scene->weather.windSpeed<<" m/s"<<std::endl;
            }
            if(f==1080) PostMessage(h,WM_CLOSE,0,0);
        }
        if(harbour) {
            // Stills of one place moments apart show whether boats, foam and waves move.
            auto aim=[&](XMFLOAT3 eye,XMFLOAT3 at) {
                fly.pos=eye;
                fly.yaw=atan2f(at.x-eye.x,at.z-eye.z);
                fly.pitch=atan2f(at.y-eye.y,hypotf(at.x-eye.x,at.z-eye.z));
            };
            auto p=boats.place(),d=boats.heading();
            auto beside=[&](float u,float y,float v) {return XMFLOAT3{p.x+d.x*u-d.z*v,y,p.z+d.z*u+d.x*v};};
            auto berth=boats.berths.front().at;
            unsigned f=readyFrames;
            if(f==1) aim(beside(6,5,-27),beside(5,1,0));
            if(f>=300 && f<380) aim(beside(-17,5.5f,9),beside(0,1,0));
            if(f>=380 && f<460) aim(beside(12,3,8),beside(0,1.3f,0));
            if(f==460) aim({berth.x*.985f,3.2f,berth.z*.985f},{berth.x,1.6f,berth.z});
            if(f==620) aim({96,3,-67},{96,0,-90});
            static constexpr unsigned shots[]={120,180,298,378,458,540,618,700,730,840};
            for(size_t i=0;i<std::size(shots);++i) if(f==shots[i]) {
                runtime::capture(("boats-"+std::to_string(i)+".jpg").c_str());
                auto m=scene->transforms.GetComponent(boats.launch)->world;
                log<<"boats-"<<i<<" at "<<std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count()
                   <<" s, bow along course "<<m._11*d.x+m._13*d.z<<", FPS "<<fps<<std::endl;
            }
            if(f==400) {
                float low=9,high=-9;
                for(int k=0;k<2500;++k) {
                    float y=scene->GetOceanPosAt(XMFLOAT3{float(k%50),0,float(k/50)}).y;
                    low=std::min(low,y); high=std::max(high,y);
                }
                log<<"Waves "<<low<<" to "<<high<<" m, boat at "<<boats.ride.y<<" m, roll "<<boats.ride.roll<<", pitch "<<boats.ride.pitch<<std::endl;
            }
            if(f==850) PostMessage(h,WM_CLOSE,0,0);
        }
        if(review && readyFrames%90==0) {
            log<<"view "<<readyFrames<<" FPS "<<fps<<std::endl;
            switch(readyFrames) {
            case 90: runtime::capture("lake.jpg"); home(); break;
            case 180: runtime::capture("wide.jpg"); overlook("Serein/Village.bin",92,27); break;
            case 270: runtime::capture("village.jpg"); fly.pos=route.sample(1300); break;
            case 360: runtime::capture("grove.jpg"); route.travel=4200; route.touring=true; break;
            case 450: runtime::capture("drive.jpg"); route.touring=false;
                overlook("Serein/Houses.bin",34,7); break;
            case 540: runtime::capture("chalet.jpg");
            {
                fly.pos=route.sample(3700);
                auto q=route.sample(3716);
                fly.yaw=atan2f(q.x-fly.pos.x,q.z-fly.pos.z)+.62f; fly.pitch=.24f; break;
            }
            case 630: runtime::capture("cliff.jpg");
                route.travel=1210; route.touring=true; break;
            case 720: runtime::capture("approach.jpg");break;
            case 810: runtime::capture("pass.jpg");route.touring=false;
                fly.pos={-853,27.2f,-902}; fly.yaw=2.76f; fly.pitch=-.53f; break;
            case 900: runtime::capture("turf.jpg"); PostMessage(h,WM_CLOSE,0,0);break;
            }
        }
        if (verify)
        {
            switch (readyFrames)
            {
            case 100:
                taps[VK_F1] = true;
                break;
            case 130:
                runtime::capture("hud.jpg");
                taps[VK_F1] = taps[VK_F2] = true;
                break;
            case 170:
                runtime::capture("wire.jpg");
                taps[VK_F2] = taps[VK_F3] = true;
                break;
            case 210:
                runtime::capture("height.jpg");
                taps[VK_F3] = true;
                keys[87] = true;
                break;
            case 255:
                keys[87] = false;
                taps[VK_HOME] = true;
                log << "Camera moved to Z " << fly.pos.z << std::endl;
                break;
            case 300:
                runtime::capture("reset.jpg");
                log << "Reset Z " << fly.pos.z << std::endl;
                log << "Mood " << moods.list[moods.current].name;
                shoreline();
                taps['T']=true;
                hud=false;
                break;
            case 360:
                runtime::capture("shore.jpg");
                log << " to " << moods.list[moods.current].name << " after T, fade " << fade << std::endl;
                PostMessage(h, WM_CLOSE, 0, 0);
                verify = false;
                break;
            }
        }
        if (readyFrames == 150 && preview)
        {
            preview = false;
            runtime::capture("AlpineLake.jpg");
        }
    }
};
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR args, int)
{
    static Viewer view;
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr,path,MAX_PATH);
    std::filesystem::current_path(std::filesystem::path(path).parent_path());
    wi::arguments::Parse(args);
    // Loading takes longer than Windows waits before it calls a program hung and covers its windows.
    DisableProcessWindowsGhosting();
    {
        std::wistringstream words(args);
        for(std::wstring word;words>>word;) {
            if(word.rfind(L"wish=",0)==0) view.wish.assign(word.begin()+5,word.end());
            if(word.rfind(L"replay=",0)==0 || word.rfind(L"video=",0)==0) {
                // Only the name of a file in the folder of the runs.
                view.tapeVideo=word[0]==L'v';
                view.tapeWish=std::filesystem::path(word.substr(word.find(L'=')+1)).filename().string();
                view.race.headline="REPLAY";
            }
        }
    }
    if(!Viewer::unattended() || wi::arguments::HasArgument("travel") || wi::arguments::HasArgument("tape")) {
        alpine::Map::start(Viewer::unattended(),alpine::Pages::file,[](const char *word) {return wi::arguments::HasArgument(word);});
        view.race.obey(view.wish);
        view.raise(view.front(),wi::arguments::HasArgument("fullscreen"));
    }
    const int result=runtime::run(L"Lac Serein   /   Alpine Grand Prix", view, args);
    // What was driven last is written before the program ends, and half a video is no video.
    if(view.watch.job.on) view.watch.cinema.close(false);
    view.race.conclude();
    view.race.saved();
    if(view.travel<0) return result;
    // The same words as before, with the other circuit and what the menu said.
    std::wistringstream words(args);
    std::wstring line=L"\""+std::wstring(path)+L"\"";
    for(std::wstring word;words>>word;) if(word!=L"race" && word!=L"serein" && word!=L"momiji" && word!=L"fullscreen" && word.rfind(L"wish=",0) && word.rfind(L"replay=",0) && word.rfind(L"video=",0)) line+=L" "+word;
    if(!view.boxed) line+=L" fullscreen";
    for(const char *c=alpine::Map::at(view.travel).word;;c++) {
        if(c==alpine::Map::at(view.travel).word) line+=L" race ";
        if(!*c) break;
        line+=wchar_t(*c);
    }
    line+=L" wish="+std::wstring(view.wish.begin(),view.wish.end());
    if(!view.tapeWish.empty()) line+=(view.tapeVideo?L" video=":L" replay=")+std::wstring(view.tapeWish.begin(),view.tapeWish.end());
    STARTUPINFOW info{sizeof(info)};
    PROCESS_INFORMATION started{};
    if(!CreateProcessW(path,line.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&info,&started)) return 1;
    AllowSetForegroundWindow(started.dwProcessId);
    alpine::Curtain::handOver(started.dwProcessId);
    view.curtain.close();
    // Taking the scene apart piece by piece takes half a minute and holds the memory that the next circuit needs. Everything is written already.
    TerminateProcess(GetCurrentProcess(),result);
    return result;
}




