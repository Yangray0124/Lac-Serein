#pragma once
#include "Canvas.h"
#include "Car.h"
#include "Effects.h"
#include "Hall.h"
#include "Raceway.h"
#include "Replay.h"
#include "Sound.h"
#include "Vegetation.h"
#include <ctime>
#include <future>
#include <random>
#include <sstream>
#include <runtime/Runtime.h>

namespace alpine {
// The game on top of the circuit: menu, grid, timing, opponents and cameras. Hud.h draws it, Pages.h pauses it.
struct Race {
    using P=DirectX::XMFLOAT3;
    using Scene=wi::scene::Scene;
    using Color=Canvas::Color;
    enum Phase { Off, Menu, Grid, Run, Done };
    enum Mode { Duel, Trial, Free };
    enum View { Chase, Far_, Roll, Helmet, Trackside, Views };
    enum Row { Kind, Paint, Laps, Rivals, Start, Leave, Land, Sky, Tapes };
    struct Driver {
        Machine car;
        Pilot pilot;
        int laps=-1,team=0,place=0;
        float since=0,began=0,best=0,last=0,finish=0,sector=0,skill=1;
        bool human=false,clean=true;
        float progress(float length) const {return laps*length+since;}
    };
    // One moment of the best lap, for the ghost.
    struct Frame_ { float time,x,y,z,yaw,pitch,roll,angle; };
    static constexpr int most=6;
    static constexpr const char *modes[]={"RACE","TIME TRIAL","FREE DRIVE"},*levels[]={"RELAXED","NORMAL","FAST"},*views[]={"CHASE","FAR","ROLL BAR","HELMET","TRACKSIDE"};
    static constexpr int lapChoice[]={1,2,3,5};
    static constexpr float pace[]={.80f,.88f,.97f};

    Track track;
    Garage garage;
    Raceway raceway;
    Sound sound;
    const Meadow *meadow=nullptr;
    std::vector<Driver> field;
    std::vector<Machine*> all;
    Phase phase=Off;
    Mode mode=Duel;
    View view=Chase;
    int row=0,laps=1,level=1,team=0;
    float clock=0,lightsOut=0,message=0,wrong=0,shake=0;
    std::string note;
    Color noteColor{};
    // Seconds since the message appeared, negative while it waits.
    float noteAge=0;
    bool paused=false,muted=false,back=false,automatic=false,guide=true;
    // Headlights: by themselves in the dark and in the wet, always, or never.
    int beams=0;
    const Mood *mood=nullptr;
    std::vector<Entity> beam;
    bool lit() const {return phase==Menu && hall.shown?false:beams==1 || (beams==0 && mood && (mood->night>0 || mood->wet>0));}
    // Loudness from 0 to 10, and how much of the display is drawn: all, only place and speed, nothing.
    int loud=8,shown=0;
    // Seconds since the player crossed the last line, the side of the road where the camera waits, and the speed of time.
    float after=0,lens=-5.2f,tempo=1;
    bool board=false;
    Keyboard keys;
    // What the arrow keys ask for, and whether they steer and not the gamepad.
    float turning=0;
    bool keyed=false;
    // Arrows on the road along the racing line. Yellow and red ask for less speed.
    static constexpr int arrows=26;
    float arrowGap=8;
    std::vector<Entity> line;
    // Best lap of the time trial: total, sectors, time at every tenth metre and the ghost.
    float bestLap=0,bestSector[3]{},sectorTime[3]{},delta=0;
    int sector=0;
    std::vector<float> bestAt,nowAt;
    std::string records;
    size_t solidParts=0;
    std::vector<Frame_> ghost,taken;
    // Camera state.
    P eye{};
    // Time in the water, and where the player left the road.
    float soaked=0,left_=0;
    float yaw=0,pitch=0,fov=57,tilt=0,behind=0,orbit=0,closeUp=.3f,pull=0,cut=0;
    int seen=-1;
    // A fixed place beside the car for close pictures, in the axes of the car. No field of view means that it is off.
    struct Still { P eye{},at{}; float fov=0; bool tied=false; } still;
    // A place in the world to look from instead, for Film.h.
    Still outside;
    // Such a view keeps the sound of the car, at half the strength, so that nothing breaks off at a cut.
    float quiet=1;
    // The race goes by in front of it, so it has its own microphone.
    bool near_=false;
    // Red lamps over the grid, switched on one pair after the other.
    std::vector<Entity> lamps;
    Effects fx;
    // Free width beside the road, measured from everything that was built: rails, walls, shelters, kiosks, barriers.
    size_t walls(const Scene &s) {
        constexpr float cell=16;
        std::map<std::pair<int,int>,int> around;
        auto key=[&](float x,float z) {return std::pair{int(floorf(x/cell)),int(floorf(z/cell))};};
        for(int i=0;i<track.count();i++) {
            const auto [cx,cz]=key(track.line[i].x,track.line[i].z);
            for(int z=-1;z<=1;z++) for(int x=-1;x<=1;x++) around.emplace(std::pair{cx+x,cz+z},i);
        }
        // All cores look for places, each in objects of its own. Afterwards the places are taken over one after the other.
        struct Place { int i; float out; bool right; };
        std::vector<std::vector<Place>> places(s.objects.GetCount());
        each(places.size(),[&](size_t k) {
            const auto &o=s.objects[k];
            if(o.IsNotVisibleInMainCamera()) return;
            const auto *m=s.meshes.GetComponent(o.meshID);
            const auto *name=s.names.GetComponent(o.meshID);
            if(!m || !name || (name->name!="Village sector" && name->name.find("Raceway")==std::string::npos)) return;
            for(auto &part:detailed(*m)) for(uint32_t i=0;i+2<part.indexCount;i+=3) {
                P v[3];
                for(int j=0;j<3;j++) v[j]=m->vertex_positions[m->indices[part.indexOffset+i+j]];
                auto at=around.find(key(v[0].x,v[0].z));
                if(at==around.end()) continue;
                const float wide=std::max({hypotf(v[0].x-v[1].x,v[0].z-v[1].z),hypotf(v[1].x-v[2].x,v[1].z-v[2].z),hypotf(v[2].x-v[0].x,v[2].z-v[0].z)});
                // Marker posts bend out of the way.
                if(wide<.3f) continue;
                int hint=at->second;
                for(int j=0;j<3;j++) {
                    const P &a=v[j],&b=v[(j+1)%3];
                    const float l=sqrtf((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z));
                    const int n=std::clamp(int(l/.7f),1,60);
                    for(int q=0;q<=n;q++) {
                        const float t=float(q)/n;
                        const float x=a.x+(b.x-a.x)*t,y=a.y+(b.y-a.y)*t,z=a.z+(b.z-a.z)*t;
                        const auto spot=track.locate(x,z,hint);
                        hint=spot.i;
                        const float up=y-spot.level,out=fabsf(spot.side);
                        if(up<.3f || up>1.1f || out<5.9f-Track::slim || out>9.6f-Track::slim) continue;
                        places[k].push_back({spot.i,out,spot.side>0});
                    }
                }
            }
        });
        size_t found=0;
        for(auto &list:places) for(auto &p:list) {
            auto &edge=p.right?track.high:track.low;
            edge[p.i]=p.right?std::min(edge[p.i],p.out-.03f):std::max(edge[p.i],.03f-p.out);
            found++;
        }
        // Rails and walls have vertices only every few metres.
        for(auto *edge:{&track.high,&track.low}) {
            auto copy=*edge;
            for(int i=0;i<track.count();i++) for(int d=-2;d<=2;d++) {
                const float o=copy[track.wrap(i+d)];
                (*edge)[i]=edge==&track.high?std::min((*edge)[i],o):std::max((*edge)[i],o);
            }
        }
        track.smooth();
        return found;
    }
    // The parts of a mesh without their coarser levels.
    static std::vector<wi::scene::MeshComponent::MeshSubset> detailed(const wi::scene::MeshComponent &m) {
        return {m.subsets.begin(),m.subsets_per_lod?m.subsets.begin()+m.subsets_per_lod:m.subsets.end()};
    }
    // Everything a car can hit within 330 m of the road, cut at the height of its body: what was built, rocks and trunks.
    size_t obstacles(const Scene &s,const Vegetation &plants) {
        constexpr float cell=48;
        constexpr int far_=7;
        std::map<std::pair<int,int>,int> around;
        auto key=[&](float x,float z) {return std::pair{int(floorf(x/cell)),int(floorf(z/cell))};};
        for(int i=0;i<track.count();i+=8) {
            const auto [cx,cz]=key(track.line[i].x,track.line[i].z);
            for(int z=-far_;z<=far_;z++) for(int x=-far_;x<=far_;x++) {
                const float dx=(cx+x+.5f)*cell-track.line[i].x,dz=(cz+z+.5f)*cell-track.line[i].z;
                auto [at,added]=around.emplace(std::pair{cx+x,cz+z},i);
                if(added) continue;
                const P &old=track.line[at->second];
                if(dx*dx+dz*dz<powf((cx+x+.5f)*cell-old.x,2)+powf((cz+z+.5f)*cell-old.z,2)) at->second=i;
            }
        }
        // First the floors beside the road that a car can roll onto. Benches and walls are too narrow to count.
        struct Step { int a,b; float y; };
        std::vector<std::vector<Step>> steps(s.meshes.GetCount());
        each(steps.size(),[&](size_t k) {
            const auto *name=s.names.GetComponent(s.meshes.GetEntity(k));
            if(!name || (name->name!="Village sector" && name->name.find("Raceway")==std::string::npos)) return;
            const auto &m=s.meshes[k];
            for(auto &part:detailed(m)) for(uint32_t i=0;i+2<part.indexCount;i+=3) {
                P v[3];
                for(int j=0;j<3;j++) v[j]=m.vertex_positions[m.indices[part.indexOffset+i+j]];
                const float ux=v[1].x-v[0].x,uy=v[1].y-v[0].y,uz=v[1].z-v[0].z,wx=v[2].x-v[0].x,wy=v[2].y-v[0].y,wz=v[2].z-v[0].z;
                const float nx=uy*wz-uz*wy,ny=uz*wx-ux*wz,nz=ux*wy-uy*wx,area=sqrtf(nx*nx+ny*ny+nz*nz);
                const float longest=sqrtf(std::max({ux*ux+uz*uz,wx*wx+wz*wz,(ux-wx)*(ux-wx)+(uz-wz)*(uz-wz)}));
                if(fabsf(ny)<.95f*area || area<(Map::alps()?1.1f:.95f)*longest) continue;
                const auto near_=around.find(key(v[0].x,v[0].z));
                if(near_==around.end()) continue;
                const auto spot=track.locate(v[0].x,v[0].z,near_->second);
                if(fabsf(v[0].y-spot.level)>1.2f) continue;
                constexpr float c=Floors::cell,slack=.12f;
                const int x0=int(ceilf(std::min({v[0].x,v[1].x,v[2].x})/c)),x1=int(floorf(std::max({v[0].x,v[1].x,v[2].x})/c));
                const int z0=int(ceilf(std::min({v[0].z,v[1].z,v[2].z})/c)),z1=int(floorf(std::max({v[0].z,v[1].z,v[2].z})/c));
                for(int b=z0;b<=z1;b++) for(int a=x0;a<=x1;a++) {
                    const float px=a*c-v[0].x,pz=b*c-v[0].z,f=(pz*wx-px*wz)/ny,g=(px*uz-pz*ux)/ny;
                    const float edge=slack*longest/area;
                    if(f<-edge || g<-edge || f+g>1+edge) continue;
                    const float y=v[0].y+uy*f+wy*g,land=track.ground(a*c,b*c);
                    // The road and its shoulder have their own height.
                    if(y<land+.04f || y>land+1.9f || fabsf(track.locate(a*c,b*c,spot.i).side)<7.1f-Track::slim) continue;
                    steps[k].push_back({a,b,y});
                }
            }
        });
        for(auto &list:steps) for(auto &q:list) track.floors.raise(q.a,q.b,q.y);
        // The cores look for points, each in objects of its own. Whether a point of a wall is needed depends on those before it,
        // so the points are added in the order of the objects, a batch at a time to save memory.
        struct Point { float x,z,r; bool beside,wall; };
        constexpr size_t batch=256;
        std::vector<std::vector<Point>> points(batch);
        size_t found=0;
        const auto search=[&](size_t k,std::vector<Point> &out_) {
            const auto &o=s.objects[k];
            if(o.IsNotVisibleInMainCamera()) return;
            const auto *m=s.meshes.GetComponent(o.meshID);
            const auto *name=s.names.GetComponent(o.meshID),*own=s.names.GetComponent(s.objects.GetEntity(k));
            if(!m || !name || m->vertex_positions.empty()) return;
            if(own && (own->name=="Outcrop" || own->name=="Prop")) {
                const bool prop=own->name=="Prop";
                const auto *t=s.transforms.GetComponent(s.objects.GetEntity(k));
                const auto world=t->GetLocalMatrix();
                if(around.find(key(t->translation_local.x,t->translation_local.z))==around.end()) return;
                const size_t step=std::max<size_t>(1,m->vertex_positions.size()/900);
                for(size_t i=0;i<m->vertex_positions.size();i+=step) {
                    P p;
                    XMStoreFloat3(&p,XMVector3Transform(XMLoadFloat3(&m->vertex_positions[i]),world));
                    const float up=p.y-track.ground(p.x,p.z);
                    // The car rolls over low stones.
                    if(up<(prop?.28f:.5f) || up>1.3f) continue;
                    out_.push_back({p.x,p.z,prop?.08f:.16f,false,false});
                }
                return;
            }
            if(name->name!="Village sector" && name->name.find("Raceway")==std::string::npos) return;
            for(auto &part:detailed(*m)) for(uint32_t i=0;i+2<part.indexCount;i+=3) {
                P v[3];
                for(int j=0;j<3;j++) v[j]=m->vertex_positions[m->indices[part.indexOffset+i+j]];
                const float wide=std::max({hypotf(v[0].x-v[1].x,v[0].z-v[1].z),hypotf(v[1].x-v[2].x,v[1].z-v[2].z),hypotf(v[2].x-v[0].x,v[2].z-v[0].z)});
                // Marker posts bend out of the way.
                if(wide<.3f) continue;
                const auto near_=around.find(key(v[0].x,v[0].z));
                if(near_==around.end()) continue;
                // Beside the road heights count from the road, elsewhere from the land and from a floor above it.
                float land[3],road[3],deck[3];
                bool close=false,raised=true;
                int hint=near_->second;
                for(int j=0;j<3;j++) {
                    const auto spot=track.locate(v[j].x,v[j].z,hint);
                    hint=spot.i;
                    close|=fabsf(spot.side)<9.6f-Track::slim;
                    road[j]=v[j].y-spot.level;
                    land[j]=v[j].y-track.ground(v[j].x,v[j].z);
                    const float floor_=track.floors.at(v[j].x,v[j].z);
                    raised&=floor_>Floors::none;
                    deck[j]=v[j].y-floor_;
                }
                for(const float *up:{road,land,deck}) {
                    const bool beside=up==road;
                    if(beside?!close:up==deck && !raised) continue;
                    const float low=std::min({up[0],up[1],up[2]}),high=std::max({up[0],up[1],up[2]});
                    // A step of up to 28 cm is rolled over.
                    for(float cut:{.28f,.42f,.60f,.78f,.96f}) {
                        if(low>cut || high<=cut) continue;
                        P end[2];
                        int n=0;
                        for(int j=0;j<3 && n<2;j++) {
                            const int q=(j+1)%3;
                            if((up[j]<=cut)==(up[q]<=cut)) continue;
                            const float t=(cut-up[j])/(up[q]-up[j]);
                            end[n++]={v[j].x+(v[q].x-v[j].x)*t,0,v[j].z+(v[q].z-v[j].z)*t};
                        }
                        if(n<2) continue;
                        const int steps=std::clamp(int(ceilf(hypotf(end[1].x-end[0].x,end[1].z-end[0].z)/.16f)),1,600);
                        for(int q=0;q<=steps;q++) {
                            const float t=float(q)/steps,x=end[0].x+(end[1].x-end[0].x)*t,z=end[0].z+(end[1].z-end[0].z)*t;
                            const auto spot=track.locate(x,z,hint);
                            const float out=fabsf(spot.side);
                            const bool level=fabsf(track.ground(x,z)-spot.level)<2;
                            if(beside?out<5.9f-Track::slim || out>9.6f-Track::slim:out<9.6f-Track::slim && level && up==land) continue;
                            if(up==deck && out<7.1f-Track::slim) continue;
                            out_.push_back({x,z,.12f,beside,true});
                        }
                    }
                }
            }
        };
        for(size_t from=0;from<s.objects.GetCount();from+=batch) {
            const size_t n=std::min(batch,s.objects.GetCount()-from);
            each(n,[&](size_t k) {points[k].clear(); search(from+k,points[k]);});
            for(size_t k=0;k<n;k++) for(auto &p:points[k]) {
                auto &layer=p.beside?track.rails:track.rest;
                if(p.wall && layer.at(p.x,p.z)<=-.03f) continue;
                layer.add(p.x,p.z,p.r);
                found++;
            }
        }
        for(auto &[at,grove]:plants.forest) for(auto &tree:grove.trees) {
            const float tall=plants.models[tree.model].height*tree.scale;
            if(tall<3.5f || around.find(key(tree.at.x,tree.at.z))==around.end()) continue;
            track.rest.post(tree.at.x,tree.at.z,.05f+.012f*tall);
            found++;
        }
        return found;
    }
    void create(Scene &s,const Circuit &route,const Vegetation &plants) {
        meadow=&plants.meadow;
        track.load(route.line,route.right,route.arc,Map::own("Race.bin").c_str());
        if(!Map::alps()) {track.street[0]=Map::street[0]; track.street[1]=Map::street[1];}
        track.ground=[this](float x,float z) {
            const float half=meadow->across/2.f-.5f,fx=x/meadow->step+half,fz=z/meadow->step+half;
            const int i=int(floorf(fx)),j=int(floorf(fz));
            const float u=fx-i,v=fz-j;
            return (meadow->ground(i,j)*(1-u)+meadow->ground(i+1,j)*u)*(1-v)+(meadow->ground(i,j+1)*(1-u)+meadow->ground(i+1,j+1)*u)*v;
        };
        // First what stands there anyway, then the race equipment, which must keep clear of it.
        walls(s);
        Kit::load(s);
        raceway.create(s,route,track);
        Kit::place(s);
        lamps=raceway.lamps;
        track.high.assign(track.high.size(),9.3f-Track::slim);
        track.low.assign(track.low.size(),Track::slim-9.3f);
        walls(s);
        solidParts=obstacles(s,plants);
        hall.create(s,track);
        garage.load(s);
        for(int i=0;i<most;i++) garage.show(s,garage.add(s,i),false);
        // The ghost is one more car, see-through.
        garage.show(s,garage.add(s,0,true),false);
        // Only the player's lamps throw shadows.
        for(int i=0;i<most;i++) {
            beam.push_back(Lighting::spot(s,"Headlights",{0,-50,0},{0,-50,1},{1,.97f,.93f},i?110.f:170.f,38,37));
            auto &light=*s.lights.GetComponent(beam[i]);
            light.SetCastShadow(i==0);
            light.forced_shadow_resolution=1024;
            Circuit::map(s.materials.Create(beam[i]),Garage::Mat::BASECOLORMAP,"Beam.png");
        }
        arrow(s);
        fx.create(s);
        fx.clear(s,track);
        if(records.empty()) records=Map::now().records;
        read();
        sound.start();
    }

    // Saved best lap.
    void read() {
        std::ifstream in(records,std::ios::binary);
        if(!in) return;
        uint32_t head[4]{};
        in.read((char*)head,16);
        const uint32_t cells=uint32_t(track.length()/10)+1;
        if(!in || head[0]!=0x31524c53u || head[1]!=cells || head[2]>20000 || !head[2]) return;
        float times[4];
        std::vector<float> at(cells);
        std::vector<Frame_> path(head[2]);
        in.read((char*)times,16); in.read((char*)at.data(),cells*4ull); in.read((char*)path.data(),path.size()*sizeof(Frame_));
        if(!in || !(times[0]>40 && times[0]<3000)) return;
        bestLap=times[0];
        for(int k=0;k<3;k++) bestSector[k]=times[k+1];
        bestAt=std::move(at); ghost=std::move(path);
    }
    void write() const {
        std::ofstream out(records,std::ios::binary);
        const uint32_t head[4]={0x31524c53u,uint32_t(bestAt.size()),uint32_t(ghost.size()),0};
        const float times[4]={bestLap,bestSector[0],bestSector[1],bestSector[2]};
        out.write((char*)head,16); out.write((char*)times,16);
        out.write((char*)bestAt.data(),bestAt.size()*4); out.write((char*)ghost.data(),ghost.size()*sizeof(Frame_));
    }

    void say(const std::string &text,float seconds,Color color=Canvas::white,float delay=0) {note=text; message=seconds+delay; noteAge=-delay; noteColor=color;}
    // Short ones are the tick of a menu, long ones the horn of the start lamps, high or low.
    void beep(float pitch,float seconds) {if(seconds>=.1f) sound.lamp=pitch>1000?2.f:1.f; else if(seconds>0) sound.tick=1;}
    // The driver that the camera and the display belong to. Only when a run is shown again can it be another one than the player.
    int seat=0;
    Driver &me() {return field[seat];}
    const Driver &me() const {return field[seat];}

    // Every run is recorded while it is driven, see Replay.h, and written when it ends. Tests keep theirs apart or none at all.
    Replay tape;
    bool taping=false,keeping=true;
    std::string shelf="Replays",lastRun;
    std::vector<Replay::Event> told;
    int toldSky=0;
    std::future<bool> saving;
    // Seconds that the recording goes on after the last line, and the shortest run that is worth keeping.
    static constexpr float rollOut=12,least=15;
    void roll() {
        Replay::Head h;
        h.date=int64_t(std::time(nullptr)); h.circuit=Map::chosen; h.mode=mode; h.laps=lapChoice[laps]; h.level=level; h.cars=int(field.size());
        h.mood=toldSky=sky?sky():0; h.length=track.length(); h.lightsOut=mode==Duel?lightsOut:0;
        for(size_t k=0;k<field.size();k++) h.team[k]=field[k].team;
        tape.start(h);
        told.assign(field.size(),{});
        taping=true;
    }
    void expose() {
        const float length=track.length();
        tape.clocks.push_back(clock);
        for(size_t k=0;k<field.size();k++) {
            const auto &d=field[k];
            tape.cars.push_back(Replay::pack(d.car,d.progress(length)));
            auto &old=told[k];
            if(d.began==old.began && d.best==old.best && d.last==old.last && d.finish==old.finish) continue;
            old={clock,int(k),0,d.began,d.best,d.last,d.finish};
            tape.events.push_back(old);
        }
        if(const int now=sky?sky():0;now!=toldSky) tape.events.push_back({clock,-1,toldSky=now});
    }
    // Ends the recording. The file is written beside the game, which goes on meanwhile.
    void conclude() {
        if(!std::exchange(taping,false)) return;
        auto &h=tape.head;
        h.moments=int(tape.clocks.size()); h.events=int(tape.events.size()); h.seconds=tape.seconds(); h.done=field[0].finish>0;
        for(size_t k=0;k<field.size();k++) {h.finish[k]=field[k].finish; h.best[k]=field[k].best; h.place[k]=field[k].place;}
        if(!h.sane() || (!h.done && h.seconds-h.lightsOut<least)) {tape={}; return;}
        char day[32];
        std::tm when{};
        const std::time_t date=h.date;
        localtime_s(&when,&date);
        std::strftime(day,sizeof day,"%Y-%m-%d_%H-%M-%S",&when);
        lastRun=std::string(day)+"_"+Map::now().word+Replay::ending;
        const auto path=std::filesystem::path(shelf)/lastRun;
        saving=std::async(std::launch::async,[run=std::make_shared<Replay>(std::move(tape)),path] {
            const bool good=run->write(path);
            Replay::tidy(path.parent_path());
            return good;
        });
        tape={};
    }
    bool saved() {return !saving.valid() || saving.get();}

    // A run is shown again. Watch.h puts the cars where they were and says how much of the run went by since the last picture.
    bool watching=false;
    float passed=0;
    struct Choice { Mode mode=Duel; int laps=1,level=1,team=0,sky=0,shown=0; View view=Chase; } before;
    void stage(Scene &s,const Replay::Head &h) {
        conclude();
        before={mode,laps,level,team,sky?sky():0,shown,view};
        leaving=-1; waiting=false; card=dim=0;
        hall.show(s,false);
        mode=Mode(h.mode%3); level=std::clamp(h.level,0,2);
        for(int k=0;k<int(std::size(lapChoice));k++) if(lapChoice[k]==h.laps) laps=k;
        field.assign(std::min(h.cars,most),{});
        for(size_t k=0;k<field.size();k++) {
            field[k].human=k==0; field[k].team=std::clamp(h.team[k],0,Garage::teams-1);
            garage.dress(s,int(k),field[k].team);
        }
        for(int k=0;k<=most;k++) garage.show(s,k,k<int(field.size()));
        ride(0);
        watching=true; passed=0; lightsOut=h.lightsOut; clock=0; phase=Run;
        paused=board=back=false; after=0; tempo=1; message=wrong=shake=0; sector=0; delta=0;
        fx.clear(s,track);
    }
    // The car that is followed comes first in the list of the effects, which are made for it.
    void ride(int k) {
        seat=std::clamp(k,0,int(field.size())-1);
        all.assign(1,&me().car);
        for(auto &d:field) if(&d!=&me()) all.push_back(&d.car);
    }
    void strike(Scene &s) {
        watching=false; passed=0; near_=false; outside={}; still={};
        mode=before.mode; laps=before.laps; level=before.level; team=before.team; shown=before.shown; view=before.view;
        open(s);
        if(weather) weather(before.sky);
    }

    // The menu is a place of its own, a garage without a view of the circuit, except in tests and films. Between the garage and the road
    // stands the picture of the circuit. It also covers the time in which another circuit loads.
    Hall hall;
    bool staged=false,waiting=false;
    // Seconds since START, below zero at other times. How much of the picture shows, and how dark the screen is.
    float leaving=-1,card=0,dim=0;
    static constexpr float rise=.35f,hold=1.9f;
    // What the menu says, for a program that starts with the other circuit.
    std::string wishes() const {return std::to_string(mode)+","+std::to_string(laps)+","+std::to_string(level)+","+std::to_string(team)+","+std::to_string(sky?sky():0);}
    // Returns the kind of weather. Words that somebody made up change nothing.
    int obey(const std::string &text) {
        int v[5]{};
        char comma;
        std::istringstream in(text);
        for(int k=0;k<5;k++) if((k && !(in>>comma)) || !(in>>v[k]) || v[k]<0) return -1;
        mode=Mode(v[0]%3); laps=v[1]%int(std::size(lapChoice)); level=v[2]%3; team=v[3]%Garage::teams;
        return v[4];
    }
    // Stands below the picture of a circuit in place of the menu's choice.
    std::string headline;
    std::string summary() const {
        if(!headline.empty()) return headline;
        std::string out=modes[mode];
        if(mode==Duel) out+="     "+std::to_string(lapChoice[laps])+(laps?" LAPS":" LAP")+"     "+levels[level]+" RIVALS";
        return out+(skies.empty() || !sky?"":"     "+skies[sky()%skies.size()]);
    }
    void open(Scene &s) {
        conclude();
        phase=Menu; seat=0;
        leaving=-1;
        if(staged && !waiting) dim=1;
        hall.show(s,staged && !waiting);
        paused=false;
        tempo=1; board=false; message=0;
        field.assign(1,{});
        field[0].human=true;
        me().car.put(track,track.start-7,-2.6f);
        me().car.held=true;
        for(int i=0;i<most;i++) garage.show(s,i,i==0);
        garage.show(s,most,false);
        garage.dress(s,0,team);
        for(auto id:lamps) s.objects.GetComponent(id)->SetRenderable(false);
    }
    void close(Scene &s) {
        conclude();
        phase=Off;
        leaving=-1; card=dim=0;
        hall.show(s,false);
        tempo=1;
        for(int i=0;i<=most;i++) garage.show(s,i,false);
        for(auto id:beam) s.lights.GetComponent(id)->intensity=0;
        for(auto id:lamps) s.objects.GetComponent(id)->SetRenderable(false);
        fx.clear(s,track);
        for(auto id:line) s.objects.GetComponent(id)->SetRenderable(false);
    }
    void begin(Scene &s) {
        conclude();
        leaving=-1; seat=0;
        hall.show(s,false);
        const int cars=mode==Duel?most:1;
        field.assign(cars,{});
        all.clear();
        // The player starts fourth.
        for(int k=0;k<cars;k++) {
            auto &d=field[k];
            d.human=k==0;
            d.team=k==0?team:(team+k)%Garage::teams;
            const int slot=mode!=Duel?0:k==0?3:k<=3?k-1:k;
            if(mode==Duel) d.car.put(track,track.start-7-8.f*slot,slot%2?2.6f:-2.6f);
            else d.car.put(track,mode==Trial?std::max(track.start-420,8.f):track.start-7,mode==Trial?0:-2.6f,mode==Trial?55.f:0.f);
            d.skill=pace[level]*(1.012f-.008f*slot);
            d.since=track.since(d.car.at.s);
            garage.dress(s,k,d.team);
        }
        for(auto &d:field) all.push_back(&d.car);
        for(int i=0;i<most;i++) garage.show(s,i,i<cars);
        fx.clear(s,track);
        phase=mode==Duel?Grid:Run;
        clock=0;
        lightsOut=2.4f+5+.5f+1.3f*float(std::random_device{}()%1000)/1000;
        paused=false; sector=0; delta=0;
        tempo=1; after=0; board=false;
        for(auto &t:sectorTime) t=0;
        nowAt.assign(size_t(track.length()/10)+1,0.f);
        keys={}; soaked=0; left_=me().car.at.s;
        taken.clear();
        message=0;
        yaw=behind=me().car.yaw;
        if(mode==Trial) say("FLYING START",2.5f);
        if(mode==Free) say("FREE DRIVE",2.5f);
        if(keeping) roll();
    }
    static std::string stamp(float t) {
        if(!(t>0)) return "-:--.---";
        char text[24];
        const int ms=int(roundf(t*1000));
        snprintf(text,sizeof text,"%d:%02d.%03d",ms/60000,ms/1000%60,ms%1000);
        return text;
    }

    void controls(runtime::Input &input,float dt) {
        auto &c=me().car;
        auto &k=input.keys;
        const auto stick=wi::input::GetAnalog(wi::input::GAMEPAD_ANALOG_THUMBSTICK_L);
        const float gas=wi::input::GetAnalog(wi::input::GAMEPAD_ANALOG_TRIGGER_R).x,stop=wi::input::GetAnalog(wi::input::GAMEPAD_ANALOG_TRIGGER_L).x;
        const float push=k['W']||k[VK_UP]?1.f:0.f,slow=k['S']||k[VK_DOWN]?1.f:0.f;
        const bool loose=k[VK_SPACE] || wi::input::Down(wi::input::GAMEPAD_BUTTON_XBOX_R1);
        const float turn=float((k['D']||k[VK_RIGHT])-(k['A']||k[VK_LEFT]));
        auto toward=[](float now,float goal,float step) {return now+std::clamp(goal-now,-step,step);};
        c.throttle=std::max(gas,toward(c.throttle,push,dt*(push>c.throttle?5.f:9.f)));
        c.brake=std::max(stop,toward(c.brake,slow,dt*(slow>c.brake?6.f:10.f)));
        c.hand=toward(c.hand,loose?1.f:0.f,dt*12);
        c.coast=turn==0 && fabsf(stick.x)<=.08f;
        turning=turn; keyed=fabsf(stick.x)<=.08f;
        if(!keyed) c.steer=(stick.x>0?1.f:-1.f)*powf((fabsf(stick.x)-.08f)/.92f,1.6f);
    }
    void follow(Driver &d,float before,float dt) {
        const float length=track.length();
        if(before>length*.8f && d.since<length*.2f) {
            d.laps++;
            // The exact moment lies between two steps.
            const float at=clock-(d.car.speed>1?d.since/d.car.speed:0);
            if(d.laps>0) {
                d.last=at-d.began;
                if(!d.best || d.last<d.best) d.best=d.last;
                if(d.human) lapped(d.last);
            } else if(d.human) {taken.clear(); sector=0;}
            d.began=at;
            if(mode==Duel && d.laps>=lapChoice[laps] && !d.finish) d.finish=at;
        } else if(before<length*.2f && d.since>length*.8f) d.laps--;
        (void)dt;
    }
    void lapped(float time) {
        sectorTime[2]=time-sectorTime[0]-sectorTime[1];
        nowAt.back()=time;
        const bool valid=me().clean && sectorTime[0]>0 && sectorTime[1]>0;
        if(mode==Trial && valid && (!bestLap || time<bestLap)) {
            say(bestLap?"NEW BEST LAP   "+stamp(time):"LAP TIME   "+stamp(time),4,Canvas::mint,.7f);
            bestLap=time;
            for(int k=0;k<3;k++) bestSector[k]=sectorTime[k];
            bestAt=nowAt; ghost=taken;
            if(!automatic) write();
            beep(1320,.18f);
        } else say("LAP TIME   "+stamp(time),3.5f,Canvas::white,.7f);
        me().clean=true;
        sector=0;
        std::fill(nowAt.begin(),nowAt.end(),0.f);
        taken.clear();
    }
    // Sector times, difference to the best lap and the recording for the ghost.
    void timing() {
        auto &d=me();
        if(d.laps<0 || d.finish) return;
        const float time=clock-d.began;
        const size_t cell=std::min(size_t(std::max(d.since,0.f)/10),nowAt.size()-1);
        for(size_t k=cell;k<nowAt.size() && !nowAt[k];k--) {nowAt[k]=time; if(!k) break;}
        if(mode==Trial && !bestAt.empty() && bestAt[cell]>0) delta=time-bestAt[cell];
        if(sector<2 && d.since>track.since(track.split[sector]) && d.since<track.since(track.split[sector])+400) {
            float before=0;
            for(int k=0;k<sector;k++) before+=sectorTime[k];
            sectorTime[sector]=time-before;
            char text[64];
            if(mode==Trial && bestLap) snprintf(text,sizeof text,"SECTOR %d   %s   %+.3f",sector+1,stamp(sectorTime[sector]).c_str(),sectorTime[sector]-bestSector[sector]);
            else snprintf(text,sizeof text,"SECTOR %d   %s",sector+1,stamp(sectorTime[sector]).c_str());
            say(text,3,mode==Trial && bestLap && sectorTime[sector]>bestSector[sector]?Canvas::amber:Canvas::mint);
            sector++;
        }
        if(taken.empty() || time-taken.back().time>.04f) {
            const auto &c=d.car;
            if(taken.size()<20000) taken.push_back({time,float(c.x),c.y,float(c.z),c.yaw,c.roadPitch,c.roadRoll,c.angle});
        }
    }
    void order() {
        std::vector<Driver*> list;
        for(auto &d:field) list.push_back(&d);
        const float length=track.length();
        std::stable_sort(list.begin(),list.end(),[&](const Driver *a,const Driver *b) {
            if(a->finish>0 || b->finish>0) return a->finish>0 && (!(b->finish>0) || a->finish<b->finish);
            return a->progress(length)>b->progress(length);
        });
        for(size_t k=0;k<list.size();k++) list[k]->place=int(k)+1;
    }
    void simulate(float dt) {
        if(dt<=0) return;
        const int n=std::max(1,int(ceilf(dt*240)));
        const float h=dt/n;
        const float length=track.length();
        for(int i=0;i<n;i++) {
            clock+=h;
            const bool wait=phase==Grid && clock<lightsOut;
            for(auto &d:field) {
                d.car.held=wait;
                const bool self=d.human && !automatic && !d.finish;
                if(self && keyed) d.car.steer=keys.steer(d.car,turning,h);
                if(!self) {
                    d.car.hand=0; d.car.coast=false;
                    // The field stays together a little: leaders ease off, stragglers push.
                    const float gap=mode==Duel && !d.human?d.progress(length)-me().progress(length):0;
                    d.pilot.skill=(d.human?.97f:d.skill)*(1-.025f*std::clamp(gap/260,-1.f,1.f))*(d.finish?.72f:1);
                    if(!wait) d.pilot.drive(track,d.car,all,h);
                    else d.car.throttle=.35f+.25f*sinf(clock*9+d.team);
                }
            }
            for(auto &d:field) d.car.step(track,h);
            for(size_t a=0;a<field.size();a++) for(size_t b=a+1;b<field.size();b++) Machine::collide(field[a].car,field[b].car);
            astray(h);
            for(auto &d:field) {
                const float before=d.since;
                d.since=track.since(d.car.at.s);
                follow(d,before,h);
                if((!d.human || automatic) && d.pilot.stuck>3) {d.car.put(track,d.car.at.s,0,14); d.pilot.stuck=0;}
            }
            if(phase!=Grid) timing();
            if(taping && tape.due(clock)) expose();
        }
        if(phase==Grid && clock>=lightsOut) {
            phase=Run;
            // Lap times count from the green light on, not from the first crossing of the line.
            say("GO",1.4f,Canvas::mint);
            beep(1320,.5f);
        }
        order();
        if(taping && me().finish && clock>me().finish+rollOut) conclude();
        if(mode==Duel && phase==Run && me().finish) {
            // The car passes between the camera and the middle of the road.
            phase=Done; after=0; board=false; message=0;
            sound.cheer=me().place<=3?.55f:.35f;
            lens=me().car.at.side<-1.2f?5.2f:-5.2f;
        }
    }
    // The player may drive anywhere. Only a cut across the land costs something, and the lake is no road.
    void astray(float dt) {
        auto &d=me();
        auto &c=d.car;
        if(!d.human || automatic || d.finish) return;
        if(mode==Trial && d.clean && fabsf(c.at.side)>9.3f-Track::slim) {d.clean=false; say("OFF TRACK   THIS LAP DOES NOT COUNT",2.5f,Canvas::amber);}
        soaked=c.wet>.45f?soaked+dt:0;
        const bool cut=mode!=Free && c.skipped>120;
        if(!c.wild) left_=cut?left_:c.at.s;
        c.skipped=0;
        if(!cut && soaked<1.6f) return;
        soaked=0;
        const float s=left_;
        c.put(track,s,std::clamp(c.at.side,-3.f,3.f),0);
        yaw=behind=c.yaw;
        keys={};
        say(cut?"SHORTCUT   BACK TO WHERE YOU LEFT THE ROAD":"BACK ON THE ROAD",3,Canvas::amber);
    }
    void retry() {
        auto &c=me().car;
        c.put(track,c.wild?c.home:c.at.s,std::clamp(c.at.side,-3.f,3.f),0);
        me().clean=me().clean && mode!=Trial;
        yaw=c.yaw;
    }

    bool pressed(runtime::Input &input,int key,wi::input::BUTTON pad) const {return input.taps[key] || wi::input::Press(pad);}
    // Numbers of the places that react to the mouse: rows of the menu, then the two buttons below the results.
    static constexpr int touchRow=400,touchNext=450,touchAgain=451,touchTape=452;
    // Opens the list of recent runs, and shows the last one again.
    std::function<void()> browse,rerun;
    // The circuit that the menu shows. Another one than that around the car needs a new start of the program.
    int land=Map::chosen;
    std::function<void()> leave;
    static bool several() {return Map::built(Map::Serein) && Map::built(Map::Momiji);}
    // Short names of the kinds of weather, which one it is, and how to change it.
    std::vector<std::string> skies;
    std::function<int()> sky;
    std::function<void(int)> weather;
    int rows() const {return (mode==Duel?7:5)+several()+!skies.empty();}
    void menu(Scene &s,runtime::Input &input,const Pointer &mouse) {
        const int rows=this->rows();
        const auto *hit=mouse.under();
        const bool over=hit && hit->id>=touchRow && hit->id<=touchRow+Tapes;
        auto up=[&] {return pressed(input,VK_UP,wi::input::GAMEPAD_BUTTON_UP) || input.taps['W'];};
        auto down=[&] {return pressed(input,VK_DOWN,wi::input::GAMEPAD_BUTTON_DOWN) || input.taps['S'];};
        const int step=int(pressed(input,VK_RIGHT,wi::input::GAMEPAD_BUTTON_RIGHT) || input.taps['D'])-int(pressed(input,VK_LEFT,wi::input::GAMEPAD_BUTTON_LEFT) || input.taps['A']);
        if(up()) row=(row+rows-1)%rows;
        if(down()) row=(row+1)%rows;
        if(over && (mouse.moved || mouse.click)) for(int r=0;r<rows;r++) if(item(r)==hit->id-touchRow) row=r;
        const int what=item(row),pick=over && mouse.click?hit->value:-1;
        auto cycle=[&](int v,int n) {return pick>=0?pick:(v+step+n)%n;};
        if(what==Land && (step || pick>=0)) {land=cycle(land,Map::Places); beep(990,.04f);}
        if(what==Sky && (step || pick>=0)) {weather(cycle(sky(),int(skies.size()))); beep(990,.04f);}
        if(what<Start && (step || pick>=0)) {
            if(what==Kind) mode=Mode(cycle(mode,3));
            if(what==Paint) team=cycle(team,Garage::teams);
            if(what==Laps) laps=cycle(laps,int(std::size(lapChoice)));
            if(what==Rivals) level=cycle(level,3);
            for(int r=0;r<this->rows();r++) if(item(r)==what) row=r;
            garage.dress(s,0,team);
            beep(990,.04f);
        }
        const bool enter=pressed(input,VK_RETURN,wi::input::GAMEPAD_BUTTON_XBOX_A);
        if((enter && what==Leave) || (over && mouse.click && what==Leave) || pressed(input,VK_BACK,wi::input::GAMEPAD_BUTTON_XBOX_B)) close(s);
        else if(what==Tapes && (enter || (over && mouse.click))) {if(browse) browse();}
        else if(enter || (over && mouse.click && what==Start)) {beep(1320,.12f); if(hall.shown) leaving=0; else if(land!=Map::chosen && leave) leave(); else begin(s);}
    }
    // What a row of the menu is. Laps and rivals only matter in a race.
    int item(int r) const {
        if(several() && --r<0) return Land;
        if(!skies.empty() && --r<0) return Sky;
        const int what=mode==Duel || r<2?r:r+2;
        return what<=Start?what:what==Start+1?Tapes:Leave;
    }

    static float ease(float now,float goal,float rate,float dt) {return now+(goal-now)*(1-expf(-rate*dt));}
    void camera(float dt) {
        const auto &c=me().car;
        const float speed=fabsf(c.speed);
        const float cx=float(c.x),cz=float(c.z);
        auto local=[&](float across,float up,float along,float turn) {
            const float s=sinf(turn),k=cosf(turn);
            return P{cx+across*k+along*s,c.y+up,cz-across*s+along*k};
        };
        auto look=[&](P at) {
            yaw=atan2f(at.x-eye.x,at.z-eye.z);
            pitch=atan2f(at.y-eye.y,hypotf(at.x-eye.x,at.z-eye.z));
        };
        closeUp=.3f; tilt=0;
        if(outside.fov>0) {eye=outside.eye; look(outside.at); fov=outside.fov; behind=c.yaw; seen=-1; return;}
        if(still.fov>0) {
            eye=local(still.eye.x,still.eye.y,still.eye.z,c.yaw);
            look(local(still.at.x,still.at.y,still.at.z,c.yaw));
            fov=still.fov; closeUp=.04f;
            if(still.tied) {
                // The camera leans with the road under the car. The same numbers show the same car then, wherever it drives.
                Garage::Pose p=Garage::pose(c);
                p.pitch=p.roll=p.heave=0;
                eye=Garage::fix(p,still.eye); look(Garage::fix(p,still.at));
                const P foot=Garage::fix(p,{}),head=Garage::fix(p,{0,1,0});
                const P ahead{sinf(yaw)*cosf(pitch),sinf(pitch),cosf(yaw)*cosf(pitch)},up{head.x-foot.x,head.y-foot.y,head.z-foot.z};
                tilt=-atan2f(ahead.x*up.z-ahead.z*up.x,up.y-ahead.y*(ahead.x*up.x+ahead.y*up.y+ahead.z*up.z));
            }
            return;
        }
        // For a moment after a jump the camera still settles.
        cut=std::max(0.f,cut-dt);
        if(const int now=int(view)*2+back;now!=seen) {seen=now; cut=.18f; fov=view==Roll?70.f:view==Helmet?76.f:68.f;}
        if(phase==Menu && hall.shown) {
            orbit+=dt*.16f;
            // From the back of the garage, with the door on the left and the screens behind the car. The car sits right of the menu.
            const P from{-4.55f+.30f*sinf(orbit*2),1.46f+.12f*sinf(orbit*1),-5.9f+.25f*cosf(orbit*3)};
            eye=hall.at(from.x,from.y,from.z);
            look(hall.at(Hall::plateU,.60f,Hall::plateV));
            yaw-=.19f; fov=46;
            return;
        }
        if(phase==Menu) {
            orbit+=dt*.16f;
            const float a=c.yaw+2.5f+orbit;
            eye={cx+6.4f*sinf(a),c.y+1.35f+.25f*sinf(orbit*.7f),cz+6.4f*cosf(a)};
            // The car sits right of the menu.
            look({cx,c.y+.45f,cz});
            yaw-=.17f; fov=46;
            return;
        }
        if(phase==Grid && clock<2.4f) {
            // A slow pass along the front row before the lights.
            const float t=clock/2.4f;
            const P front=track.place(track.start+9-6*t,-5+1.2f*t,.9f+.5f*t);
            eye=front;
            look(track.place(track.start-14,0,.8f));
            fov=50;
            behind=c.yaw;
            return;
        }
        shake=ease(shake,std::max(c.hit*.9f,c.rumble*.35f),14,dt);
        // Above two hundred the air shakes the camera a little.
        const float air=.0032f*ramp(48,90,speed);
        const float jolt=shake*.02f*sinf(clock*71)+air*(sinf(clock*83)+sinf(clock*131+2)),jolt2=shake*.016f*sinf(clock*93+1)+air*.8f*sinf(clock*107+1);
        const float flip=back?3.14159265f:0;
        // The camera trails the car's nose a little and leads into the slide.
        // In a drift it looks along the way, so the car shows its side.
        const float slip=speed>4?atan2f(c.slide,std::max(c.speed,4.f)):0,course=c.yaw+slip*(.5f+.18f*c.drift);
        behind+=wrapAngle(course-behind)*(1-expf(-(9.f+speed*.07f-4.f*c.drift)*dt));
        // It falls back while the car pulls and comes close when it brakes.
        pull=ease(pull,std::clamp(c.ax,-22.f,14.f),3.2f,dt);
        behind=wrapAngle(behind);
        const float rush=ramp(15,92,speed);
        const float slope=c.roadPitch;
        View use=phase==Done?Trackside:view;
        if(phase==Done && after<3.3f) {
            // Low beside the road behind the line: the car comes through under the gantry and rushes past.
            eye=track.place(track.start+27,lens,.85f);
            const float away=hypotf(cx-eye.x,cz-eye.z),past=ramp(4,34,track.since(c.at.s)-27);
            look({cx,c.y+1.9f-1.3f*ramp(26,9,away)-.3f*past,cz});
            fov=46-22*past;
            return;
        }
        if(phase==Done && fmodf(after-3.3f,17)<9) {
            // From the front, with room for the results on the left.
            eye=track.place(c.at.s+10.5f,std::clamp(c.at.side*.3f+2.6f,-4.f,4.4f),1.3f);
            look({cx,c.y+.75f,cz});
            yaw-=.21f; fov=43;
            return;
        }
        if(use==Chase || use==Far_) {
            const float away=(use==Chase?5.3f:8.1f)+.55f*rush+pull*(pull>0?.045f:.020f),high=(use==Chase?1.52f:2.35f)-.20f*rush;
            const float turn=behind+flip;
            eye=local(0,high-away*slope*(back?-1.f:1.f)+jolt,-away,turn);
            // Stay above ground behind a crest or a bank.
            const auto spot=track.locate(eye.x,eye.z,c.at.i);
            eye.y=std::max(eye.y,track.under(eye.x,eye.z,float(c.y),c.wild,spot.i)+.45f);
            look(local(jolt2,.78f+4*slope*(back?-1.f:1.f),4,turn));
            fov=ease(fov,59+19*powf(rush,.85f),4,dt);
        } else if(use==Roll || use==Helmet) {
            const bool top=use==Roll;
            const float lean=c.roadPitch+c.pitch+c.tilt;
            eye=local(0,(top?1.18f:.87f)+(top?-.55f:.20f)*lean+jolt*.6f,top?-.55f:.20f,c.yaw);
            yaw=c.yaw+slip*.45f*c.drift+flip+jolt2*.2f; pitch=(back?-1.f:1.f)*lean-(top?.075f:.045f);
            tilt=c.roadRoll-c.roll;
            if(back) eye=local(0,1.25f,-1.1f,c.yaw);
            fov=ease(fov,(top?64:70)+14*powf(rush,.85f),4,dt); closeUp=.08f;
        } else {
            constexpr float gap=230;
            const float s=(floorf(track.since(c.at.s)/gap)+.55f)*gap+track.start;
            const int i=track.index(s);
            const bool under=track.lap(s)>3825 && track.lap(s)<4090;
            const float side=under?-4.6f:track.bend[i]>0?-7.6f:std::min(track.high[i]+.9f,8.6f);
            eye=track.place(s,side);
            const auto spot=track.locate(eye.x,eye.z,i);
            eye.y=under?spot.level+2.9f:std::max(track.ground(eye.x,eye.z),spot.level)+3.0f;
            look({cx,c.y+.55f,cz});
            const float away=hypotf(cx-eye.x,cz-eye.z);
            fov=std::clamp(2*atanf(5.2f/std::max(away,4.f))*57.3f,9.f,62.f);
        }
    }
    // Shutter of the motion blur in the units of the engine: 18 is a short one, 64 half of a frame at 60 a second.
    float shutter() const {
        if(field.empty() || phase==Menu) return 18;
        const auto &c=me().car;
        // A turning camera and a jump to another view blur enough by themselves.
        return cut>0?3.f:18+18*ramp(25,80,hypotf(c.speed,c.slide))*(1-.7f*c.drift);
    }
    void apply(wi::scene::CameraComponent &cam,runtime::FlyCamera &fly) const {
        fly.pos=eye; fly.yaw=yaw; fly.pitch=pitch;
        fly.update(cam,{},0);
        cam.fov=XMConvertToRadians(fov);
        // What lies behind the walls of the garage is not even looked at.
        cam.zNearP=closeUp; cam.zFarP=phase==Menu && hall.shown?40.f:10000.f;
        if(tilt!=0) {
            const XMVECTOR up=XMVector3TransformNormal(XMVectorSet(0,1,0,0),XMMatrixRotationAxis(XMLoadFloat3(&cam.At),-tilt));
            XMStoreFloat3(&cam.Up,up);
        }
        cam.UpdateCamera();
    }
    // Tells the shaders where the car is, see Focus.hlsli. Height in steps of 5 cm, the direction as a share of a full turn behind the point.
    static void focus(Scene &s,float x,float y,float z,float way) {
        const float turn=way/6.2831853f;
        s.weathers[0].rain_color={0,floorf(y*20)+std::min(turn-floorf(turn),.998f),x,z};
    }
    void draw(Scene &s,Lighting &lights) {
        // Light is told in shares of the lamps along the road, which are as bright as the picture needs them. By day headlights hardly count.
        const bool on=lit();
        const float dark=mood?std::max({mood->flood,mood->night*.25f,.02f}):.02f;
        for(size_t k=0;k<field.size();k++) {
            auto pose=Garage::pose(field[k].car);
            pose.beams=on;
            if(phase==Menu && hall.shown) {pose=hall.pose(pose); pose.beams=false;}
            garage.place(s,int(k),pose);
            auto &light=*s.lights.GetComponent(beam[k]);
            // The engine packs candela into 16 bits, and 65504 is the most it can hold.
            const float full=(k?34000.f:56000.f)*dark;
            float power=full;
            // Whoever follows closely would paint the car ahead white. An eye gets used to that and this picture does not, so the lamps give way.
            for(size_t j=0;on && j<field.size();j++) if(j!=k) {
                const float u=float(field[j].car.x-pose.x),v=float(field[j].car.z-pose.z),ahead=u*sinf(pose.yaw)+v*cosf(pose.yaw)-Machine::nose,off=fabsf(u*cosf(pose.yaw)-v*sinf(pose.yaw));
                if(ahead<0 || ahead>90) continue;
                const float gap=std::max(ahead-Machine::tail,1.f);
                power=std::min(power,full/(1+full/(gap*gap*24*dark)*(1-ramp(.8f,2.6f,off-gap*.10f))));
            }
            // The road throws light forward at such a flat angle that whoever looks into the lamps would see it white.
            const float front=float(eye.x-pose.x)*sinf(pose.yaw)+float(eye.z-pose.z)*cosf(pose.yaw),away=std::max(sqrtf(float((eye.x-pose.x)*(eye.x-pose.x)+(eye.z-pose.z)*(eye.z-pose.z))),.1f);
            power*=1-.88f*ramp(.45f,.90f,front/away)*ramp(3,7,away)*(1-ramp(160,320,away));
            light.intensity=on?power:0;
            // From the height of the nose the road would hardly be lit at all. A place above it shows more of the road.
            if(on) Lighting::point(s,beam[k],Garage::fix(pose,{0,1.5f,2.6f}),Garage::fix(pose,{0,1.5f,42.6f}));
            const float x=float(eye.x-pose.x),z=float(eye.z-pose.z);
            if(x*x+z*z>1500*1500) continue;
            // Glow of the lamps, for whoever looks into them.
            auto shine=[&](P at,float way,P tone,float size,float power) {
                const P p=Garage::fix(pose,at),q=Garage::fix(pose,{at.x,at.y,at.z+way});
                const P d{eye.x-p.x,eye.y-p.y,eye.z-p.z};
                const float l=std::max(sqrtf(d.x*d.x+d.y*d.y+d.z*d.z),.1f),c=(d.x*(q.x-p.x)+d.y*(q.y-p.y)+d.z*(q.z-p.z))/l;
                if(c>0) lights.moving.push_back({p,tone,size,power*(.06f*c+.94f*powf(c,way>0?7.f:2.5f))});
            };
            const float show=dark<.1f?.35f:1;
            for(float side:{-1.f,1.f}) {
                if(on) shine({side*Garage::headlamp.x,Garage::headlamp.y,Garage::headlamp.z},1,{1,.97f,.93f},.62f,.55f*show);
                if(on || pose.braking) shine({side*Garage::strip.x,Garage::strip.y,Garage::strip.z},-1,{1,.030f,.012f},.34f,(pose.braking?.22f:.035f)*show);
            }
            if(on || pose.braking) shine(Garage::tail,-1,{1,.030f,.012f},.42f,(pose.braking?.34f:.05f)*show);
        }
        for(size_t k=field.size();k<beam.size();k++) s.lights.GetComponent(beam[k])->intensity=0;
        if(!field.empty()) {
            const auto &c=me().car;
            // Game/Blur.hlsli keeps the car and the ground around it sharp.
            if(hall.shown) {const P p=hall.at(Hall::plateU,0,Hall::plateV); focus(s,p.x,p.y,p.z,hall.yaw());}
            else focus(s,float(c.x),c.y,float(c.z),c.yaw);
            garage.around(s,track.lap(c.at.s)/track.length()*96);
        }
        // The helmet fills the view from inside.
        const bool shadow=mode==Trial && phase==Run && !watching && !ghost.empty() && me().laps>=0;
        bool visible=false;
        if(shadow) {
            const float t=clock-me().began;
            auto b=std::upper_bound(ghost.begin(),ghost.end(),t,[](float v,const Frame_ &f) {return v<f.time;});
            if(b!=ghost.begin() && b!=ghost.end()) {
                const auto &q=*b,&p=*(b-1);
                const float w=(t-p.time)/std::max(q.time-p.time,1e-4f);
                Garage::Pose at;
                at.x=p.x+(q.x-p.x)*w; at.z=p.z+(q.z-p.z)*w; at.y=p.y+(q.y-p.y)*w;
                at.yaw=p.yaw+wrapAngle(q.yaw-p.yaw)*w;
                at.roadPitch=p.pitch; at.roadRoll=p.roll; at.angle=p.angle;
                for(auto &a:at.spin) a=fmodf(t*150,6.2831853f);
                // Out of the way when both cars are in the same place.
                visible=hypotf(float(at.x-me().car.x),float(at.z-me().car.z))>4;
                garage.place(s,most,at);
            }
        }
        garage.show(s,most,visible);
        lead(s);
        const int lit=phase==Grid && clock<lightsOut?std::clamp(int(clock-2.4f)+(clock>2.4f?1:0),0,5):0;
        for(size_t k=0;k<lamps.size();k++) s.objects.GetComponent(lamps[k])->SetRenderable(int(k)<lit);
    }
    void lead(Scene &s) {
        const auto &c=me().car;
        const bool on=guide && !watching && (phase==Grid || phase==Run) && (view==Chase || view==Far_ || view==Roll || view==Helmet);
        // A whole number of rounds of the arrows, so each one stays where it is until the car has passed it.
        const int whole=int(track.length()/8)/arrows*arrows,first=int(c.at.s/arrowGap)+1;
        arrowGap=track.length()/whole;
        for(int k=0;k<arrows;k++) {
            const int n=(first+k)%whole;
            const auto id=line[n%arrows];
            auto &o=*s.objects.GetComponent(id);
            const float at=n*arrowGap,ahead=track.lap(at-c.at.s);
            o.SetRenderable(on && ahead>3);
            if(!on) continue;
            const float want=track.value(track.pace,at)*.95f,slow=(c.speed*c.speed-want*want)/(2*std::max(ahead,6.f));
            const P tone=slow>14?P{1,.05f,.03f}:slow>5?P{1,.58f,.03f}:P{.05f,.85f,.42f};
            const float solid=.62f*ramp(3,12,ahead)*(1-ramp(arrows*arrowGap*.55f,arrows*arrowGap*.96f,ahead));
            o.color={tone.x,tone.y,tone.z,std::max(solid,.02f)};
            const P p=track.place(at,track.value(track.ideal,at),.035f);
            const P q=track.place(at+2,track.value(track.ideal,at+2),.035f);
            auto &tr=*s.transforms.GetComponent(id);
            tr.ClearTransform();
            tr.RotateRollPitchYaw(P{-atan2f(q.y-p.y,2),atan2f(q.x-p.x,q.z-p.z),0});
            tr.Translate(p);
        }
    }
    void arrow(Scene &s) {
        const auto skin=s.Entity_CreateMaterial("Racing line");
        auto &mat=*s.materials.GetComponent(skin);
        mat.shaderType=wi::scene::MaterialComponent::SHADERTYPE_UNLIT;
        mat.userBlendMode=wi::enums::BLENDMODE_ALPHA;
        mat.SetDoubleSided(true);
        const auto id=s.Entity_CreateMesh("Racing line");
        auto &m=*s.meshes.GetComponent(id);
        for(float side:{-1.f,1.f}) Circuit::quad(m,{0,0,2.1f},{side*.62f,0,.7f},{0,0,.6f},{side*.62f,0,-.8f},{1,1,1});
        m.subsets.resize(1);
        m.subsets[0].materialID=skin;
        m.subsets[0].indexCount=uint32_t(m.indices.size());
        m.SetDoubleSided(true);
        m.CreateRenderData();
        for(int k=0;k<arrows;k++) {
            const auto o=s.Entity_CreateObject("Racing line");
            s.objects.GetComponent(o)->meshID=id;
            s.objects.GetComponent(o)->SetCastShadow(false);
            s.objects.GetComponent(o)->SetRenderable(false);
            line.push_back(o);
        }
    }
    void noise(float dt) {
        const bool view_=outside.fov>0 && !near_;
        if(dt>0) quiet+=((view_?.5f:1.f)-quiet)*(1-expf(-2.5f*dt));
        sound.volume=muted || phase==Off?0.f:(phase==Menu || paused?.55f:1.f)*loud*.1f*quiet;
        // A pause silences everything but the menu. Slow motion lowers every pitch.
        sound.hush=paused || (watching && tempo<=0);
        const float low=.5f+.5f*std::min(tempo,1.3f);
        const auto &c=me().car;
        const bool inside=phase!=Done && outside.fov<=0 && (view==Roll || view==Helmet);
        const P eye=view_?P{float(c.x)-6*sinf(c.yaw),this->eye.y,float(c.z)-6*cosf(c.yaw)}:this->eye;
        const float yaw=view_?c.yaw:this->yaw;
        // The microphones beside the road reach further than those on the car.
        const float reach=outside.fov>0?(near_?3.4f:1.f):view==Trackside || phase==Done?2.2f:1.f;
        // A cut to another place is no movement.
        const float moved=hypotf(eye.x-lastEye.x,eye.z-lastEye.z);
        if(dt>0 && moved<8) {
            const float t=1-expf(-12*dt),run=1/(dt*std::max(.05f,tempo));
            drift.x+=((eye.x-lastEye.x)*run-drift.x)*t; drift.z+=((eye.z-lastEye.z)*run-drift.z)*t;
        } else drift={};
        lastEye=eye;
        // One car as heard from the camera. Its pitch rises while it comes closer and falls behind the camera.
        auto hear=[&](Mixer::Tone &tone,const Machine &m,float gain,float near_,float tune=1) {
            const float dx=float(m.x)-eye.x,dz=float(m.z)-eye.z,l=std::max(hypotf(dx,dz),1.f);
            const float toward=-((m.speed*sinf(m.yaw)-drift.x)*dx+(m.speed*cosf(m.yaw)-drift.z)*dz)/l;
            tone.revs=tune*low*m.rpm/Machine::limit*343/(343-std::clamp(toward,-95.f,95.f)*ramp(2,9,l));
            // The gearbox cuts the fuel on the way up and blips the throttle on the way down.
            tone.load=m.shift>0?(m.throttle>.3f?.05f:.75f):m.throttle;
            tone.gain=gain/std::max(1.f,l/(near_*reach));
            tone.pan=(dx*cosf(yaw)-dz*sinf(yaw))/l*ramp(1.5f,8,l);
            tone.dull=std::min(1.f,l/750);
        };
        const float away=std::max(1.f,hypotf(eye.x-float(c.x),eye.z-float(c.z))/7);
        hear(sound.engine[0],c,phase==Menu?.22f:inside?.80f:.72f,7);
        // The nearest rivals.
        // A voice stays with its car while others overtake it. It fades out before it goes to another one.
        std::vector<std::pair<float,int>> around;
        for(size_t k=0;k<field.size();k++) {
            if(int(k)==seat) continue;
            float d=hypotf(float(field[k].car.x)-eye.x,float(field[k].car.z)-eye.z);
            for(int e=1;e<Sound::voices;e++) if(ears[e].car==int(k)) d*=.75f;
            around.push_back({d,int(k)});
        }
        std::sort(around.begin(),around.end());
        around.resize(std::min<size_t>(around.size(),Sound::voices-1));
        for(int e=1;e<Sound::voices;e++) {
            auto &ear=ears[e];
            const bool wanted=std::any_of(around.begin(),around.end(),[&](auto &a) {return a.second==ear.car;});
            ear.open=std::clamp(ear.open+(wanted?dt:-dt)*3,0.f,1.f);
            if(!wanted && ear.open<=0) {
                ear.car=-1;
                for(auto &a:around) if(std::none_of(std::begin(ears),std::end(ears),[&](auto &o) {return o.car==a.second;})) {ear.car=a.second; break;}
            }
            // Two engines at nearly the same pitch throb against each other. No two cars are geared quite alike.
            static constexpr float tune[6]={1,.957f,1.038f,.982f,1.061f,.935f};
            if(ear.car>=0 && ear.car!=seat && size_t(ear.car)<field.size()) hear(sound.engine[e],field[ear.car].car,.62f*ear.open,6,tune[ear.car%6]);
            else sound.engine[e].gain=0;
        }
        const float v=fabsf(c.speed)/92;
        sound.speed=std::min(1.f,v)*low;
        sound.wind=std::min(1.f,v*(inside?1.f:.8f)/sqrtf(away));
        const float skid=ramp(.085f,.19f,std::max(fabsf(c.slipFront),fabsf(c.slipRear)))*std::min(1.f,v*4)*(1-c.grass);
        sound.tyre=skid/away;
        sound.dirt=c.rumble/away;
        // People on the grandstands beside the start.
        float people=0;
        if(Map::alps()) for(float at:{237.f,293.f,349.f}) {
            const auto p=track.place(at,14);
            const float d=std::min(hypotf(p.x-eye.x,p.z-eye.z),hypotf(p.x-this->eye.x,p.z-this->eye.z));
            people+=ramp(900,300,d)/(1+d*d/(60*60));
        }
        sound.crowd=.52f*std::min(1.f,people);
        // No sound of the circuit reaches the garage.
        if(phase==Menu && hall.shown) {sound.crowd=sound.wind=0; sound.engine[0].gain=.055f*(1-card); sound.engine[0].pan=0;}
        if(c.hit>.12f && c.hit>lastHit+.05f) {
            if(c.hit>.55f) sound.crash=std::min(1.f,c.hit); else sound.hit=std::min(.8f,c.hit*1.5f);
        }
        lastHit=c.hit;
        wi::input::ControllerFeedback shakeIt{};
        shakeIt.vibration_left=paused || watching?0:std::min(1.f,c.hit+c.rumble*.5f);
        shakeIt.vibration_right=paused || watching?0:std::min(1.f,.6f*skid+.4f*c.rumble);
        wi::input::SetControllerFeedback(shakeIt);
    }
    float lastHit=0;
    // Which car of the field each engine voice plays, and how far it is turned up.
    struct Ear { int car=-1; float open=0; } ears[Sound::voices];
    // Where the camera was and how fast it moves, for the pitch of cars that come and go.
    XMFLOAT3 lastEye{},drift{};

    // Slow motion while the car crosses the line and passes the camera.
    static float slowed(float t) {return 1-.76f*ramp(0,.2f,t)*(1-ramp(2.3f,3.2f,t));}
    void update(Scene &s,runtime::Input &input,float dt,const Pointer &mouse,Lighting &lights) {
        dt=std::min(dt,.1f);
        orbitGuard();
        if((phase!=Done || paused) && !watching) tempo=1;
        wi::renderer::SetGameSpeed(std::max(tempo,1e-4f));
        if(phase==Off) {sound.volume=0; focus(s,0,-499,0,0); return;}
        if(paused) {
            // The picture stands still below the page of Pages.h.
            if(phase==Menu) camera(dt);
            fx.quiet(s);
            draw(s,lights);
            noise(dt);
            return;
        }
        if(input.taps['M']) muted=!muted;
        if(watching) {
            message=std::max(0.f,message-dt); noteAge+=dt;
            if(passed>0) fx.update(s,track,all,eye,mood?mood->wet:0,passed,sound);
            camera(passed);
            draw(s,lights);
            noise(passed);
            return;
        }
        if(input.taps['L']) guide=!guide;
        if(input.taps['H']) {
            beams=lit()?2:1;
            say(lit()?"HEADLIGHTS ON":"HEADLIGHTS OFF",1.6f);
        }
        message=std::max(0.f,message-dt);
        noteAge+=dt;
        dim=std::max(0.f,dim-dt*2.8f);
        hall.tick(s,land,dt);
        if(leaving<0 && !waiting) card=std::max(0.f,card-dt*2.2f);
        if(phase==Menu) {
            if(waiting) card=1;
            else if(leaving<0) menu(s,input,mouse);
            else {
                leaving+=dt;
                card=std::max(card,std::clamp(leaving/rise,0.f,1.f));
                if(land!=Map::chosen && leave) {
                    // The last picture has to reach the screen first.
                    if(leaving>rise+.15f) {waiting=true; leaving=-1; leave();}
                } else if(leaving>=hold) begin(s);
                // The circuit gets ready behind the picture, from the grid and in its own light.
                else if(leaving>rise+.1f && hall.shown) hall.show(s,false);
            }
            if(phase==Off) {noise(dt); return;}
            camera(dt);
            draw(s,lights);
            noise(dt);
            return;
        }
        if(phase==Done) {
            after+=dt;
            tempo=slowed(after);
            const bool enter=pressed(input,VK_RETURN,wi::input::GAMEPAD_BUTTON_XBOX_A);
            const auto *hit=board && mouse.click?mouse.under():nullptr;
            if(board && (enter || (hit && hit->id==touchNext))) {open(s); camera(dt); draw(s,lights); return;}
            if(board && (pressed(input,'R',wi::input::GAMEPAD_BUTTON_XBOX_X) || (hit && hit->id==touchAgain))) {begin(s); return;}
            if(board && rerun && (pressed(input,'V',wi::input::GAMEPAD_BUTTON_XBOX_Y) || (hit && hit->id==touchTape))) {rerun(); return;}
            // The results wait until the car has passed. Enter brings them at once.
            if(enter) after=std::max(after,4.61f);
            board=after>4.6f;
        }
        if(pressed(input,'C',wi::input::GAMEPAD_BUTTON_XBOX_Y)) view=View((view+1)%Views);
        back=input.keys['V'] || wi::input::Down(wi::input::GAMEPAD_BUTTON_XBOX_L1);
        if(phase==Run && (pressed(input,'R',wi::input::GAMEPAD_BUTTON_XBOX_X))) retry();
        if(!automatic && !me().finish) controls(input,dt);
        const int before=std::clamp(int(clock-2.4f)+(clock>2.4f?1:0),0,5);
        simulate(dt*tempo);
        fx.update(s,track,all,eye,mood?mood->wet:0,dt*tempo,sound);
        if(phase==Grid) {
            const int after_=std::clamp(int(clock-2.4f)+(clock>2.4f?1:0),0,5);
            if(after_>before) beep(660,.16f);
        }
        const auto &c=me().car;
        wrong=!c.wild && (cosf(wrapAngle(c.yaw-c.at.yaw))*c.speed<-4 || cosf(wrapAngle(c.yaw-c.at.yaw))<-.5f)?wrong+dt:0;
        camera(dt);
        draw(s,lights);
        noise(dt);
    }
    void orbitGuard() {if(orbit>6.2831853f) orbit-=6.2831853f;}
};
}
