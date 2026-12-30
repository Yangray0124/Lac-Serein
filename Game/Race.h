#pragma once
#include "Car.h"
#include "Raceway.h"
#include "Sound.h"
#include "Vegetation.h"
#include <random>
#include <runtime/Runtime.h>

namespace alpine {
// The game on top of the circuit: menu, grid, timing, opponents, cameras and the display.
struct Race {
    using P=DirectX::XMFLOAT3;
    using Scene=wi::scene::Scene;
    using Color=wi::Color;
    enum Phase { Off, Menu, Grid, Run, Done };
    enum Mode { Duel, Trial, Free };
    enum View { Chase, Far_, Roll, Helmet, Trackside, Views };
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
    static constexpr const char *modes[]={"RACE","TIME TRIAL","FREE DRIVE"},*levels[]={"RELAXED","NORMAL","FAST"};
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
    float clock=0,lightsOut=0,message=0,wrong=0,shake=0,beepLeft=0;
    std::string note;
    Color noteColor;
    bool paused=false,muted=false,back=false,automatic=false,help=true,guide=true;
    Keyboard keys;
    // Arrows on the road along the racing line. Yellow and red ask for less speed.
    static constexpr int arrows=26;
    float arrowGap=8;
    std::vector<Entity> line;
    // Best lap of the time trial: total, sectors, time at every tenth metre and the ghost.
    float bestLap=0,bestSector[3]{},sectorTime[3]{},delta=0;
    int sector=0;
    std::vector<float> bestAt,nowAt;
    std::string records="records.bin";
    std::vector<Frame_> ghost,taken;
    // Camera state.
    P eye{};
    float yaw=0,pitch=0,fov=57,tilt=0,behind=0,orbit=0,closeUp=.3f;
    wi::Resource map;
    // Red lamps over the grid, switched on one pair after the other.
    std::vector<Entity> lamps;
    // Tyre smoke or dust behind each rear wheel of the player.
    Entity smoke[2]{};
    static inline Race *active=nullptr;
    static inline WNDPROC chain=nullptr;
    static inline bool escape=false;

    // Escape closes the program outside the game. In the game it pauses.
    static LRESULT CALLBACK listen(HWND h,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_KEYDOWN && w==VK_ESCAPE && active && active->phase!=Off) {
            if(!(l&(1<<30))) escape=true;
            return 0;
        }
        return CallWindowProcW(chain,h,msg,w,l);
    }
    void attach(HWND h) {
        if(chain) return;
        active=this;
        chain=WNDPROC(SetWindowLongPtrW(h,GWLP_WNDPROC,LONG_PTR(listen)));
    }

    // Free width beside the road, measured from everything that was built: rails, walls, shelters, kiosks, barriers.
    size_t walls(const Scene &s) {
        constexpr float cell=16;
        std::map<std::pair<int,int>,int> around;
        auto key=[&](float x,float z) {return std::pair{int(floorf(x/cell)),int(floorf(z/cell))};};
        for(int i=0;i<track.count();i++) {
            const auto [cx,cz]=key(track.line[i].x,track.line[i].z);
            for(int z=-1;z<=1;z++) for(int x=-1;x<=1;x++) around.emplace(std::pair{cx+x,cz+z},i);
        }
        size_t found=0;
        for(size_t k=0;k<s.objects.GetCount();k++) {
            const auto &o=s.objects[k];
            const auto *m=s.meshes.GetComponent(o.meshID);
            const auto *name=s.names.GetComponent(o.meshID);
            if(!m || !name || (name->name!="Village sector" && name->name.find("Raceway")==std::string::npos)) continue;
            for(auto &part:m->subsets) for(uint32_t i=0;i+2<part.indexCount;i+=3) {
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
                        if(up<.3f || up>1.1f || out<5.9f || out>9.6f) continue;
                        auto &edge=spot.side>0?track.high:track.low;
                        edge[spot.i]=spot.side>0?std::min(edge[spot.i],out-.03f):std::max(edge[spot.i],.03f-out);
                        found++;
                    }
                }
            }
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
    void create(Scene &s,const Circuit &route,const Meadow &grass) {
        meadow=&grass;
        track.load(route.line,route.right,route.arc,"Serein/Race.bin");
        track.ground=[this](float x,float z) {
            const float half=meadow->across/2.f-.5f,fx=x/meadow->step+half,fz=z/meadow->step+half;
            const int i=int(floorf(fx)),j=int(floorf(fz));
            const float u=fx-i,v=fz-j;
            return (meadow->ground(i,j)*(1-u)+meadow->ground(i+1,j)*u)*(1-v)+(meadow->ground(i,j+1)*(1-u)+meadow->ground(i+1,j+1)*u)*v;
        };
        // First what stands there anyway, then the race equipment, which must keep clear of it.
        walls(s);
        raceway.create(s,route,track);
        lamps=raceway.lamps;
        track.high.assign(track.high.size(),9.3f);
        track.low.assign(track.low.size(),-9.3f);
        walls(s);
        garage.load(s);
        for(int i=0;i<most;i++) garage.show(s,garage.add(s,i),false);
        // The ghost is one more car, see-through.
        garage.show(s,garage.add(s,0,true),false);
        arrow(s);
        for(auto &id:smoke) {
            id=s.Entity_CreateEmitter("Tyre smoke");
            auto &e=*s.emitters.GetComponent(id);
            e.SetMaxParticleCount(220);
            e.SetVolumeEnabled(true);
            e.size=.55f; e.scaleX=e.scaleY=3.4f;
            e.life=1.1f; e.random_life=.5f; e.normal_factor=.3f; e.random_factor=.5f;
            e.drag=.97f; e.gravity={0,.5f,0};
            e.count=0;
            auto &m=*s.materials.GetComponent(id);
            auto &tex=m.textures[wi::scene::MaterialComponent::BASECOLORMAP];
            tex.name="Serein/Mist.png";
            tex.resource=wi::resourcemanager::Load(tex.name);
            m.SetBaseColor({.8f,.8f,.82f,.16f});
        }
        map=wi::resourcemanager::Load("Serein/Minimap.png");
        if(!map.IsValid()) throw std::runtime_error("Missing Serein/Minimap.png");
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

    void say(const std::string &text,float seconds,Color color=Color(249,252,252)) {note=text; message=seconds; noteColor=color;}
    void beep(float pitch,float seconds) {sound.beepPitch=pitch; beepLeft=seconds;}
    Driver &me() {return field.front();}
    const Driver &me() const {return field.front();}

    void open(Scene &s) {
        phase=Menu;
        paused=false;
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
        phase=Off;
        for(int i=0;i<=most;i++) garage.show(s,i,false);
        for(auto id:lamps) s.objects.GetComponent(id)->SetRenderable(false);
        for(auto id:smoke) s.emitters.GetComponent(id)->count=0;
        for(auto id:line) s.objects.GetComponent(id)->SetRenderable(false);
    }
    void begin(Scene &s) {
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
            else d.car.put(track,mode==Trial?track.start-420:track.start-7,mode==Trial?0:-2.6f,mode==Trial?55.f:0.f);
            d.skill=pace[level]*(1.012f-.008f*slot);
            d.since=track.since(d.car.at.s);
            garage.dress(s,k,d.team);
        }
        for(auto &d:field) all.push_back(&d.car);
        for(int i=0;i<most;i++) garage.show(s,i,i<cars);
        phase=mode==Duel?Grid:Run;
        clock=0;
        lightsOut=2.4f+5+.5f+1.3f*float(std::random_device{}()%1000)/1000;
        paused=false; sector=0; delta=0;
        for(auto &t:sectorTime) t=0;
        nowAt.assign(size_t(track.length()/10)+1,0.f);
        keys={};
        taken.clear();
        message=0;
        yaw=me().car.yaw;
        if(mode==Trial) say("FLYING START",2.5f);
        if(mode==Free) say("FREE DRIVE",2.5f);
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
        const float push=k['W']||k[VK_UP]?1.f:0.f,slow=k['S']||k[VK_DOWN]||k[VK_SPACE]?1.f:0.f;
        const float turn=float((k['D']||k[VK_RIGHT])-(k['A']||k[VK_LEFT]));
        auto toward=[](float now,float goal,float step) {return now+std::clamp(goal-now,-step,step);};
        c.throttle=std::max(gas,toward(c.throttle,push,dt*(push>c.throttle?5.f:9.f)));
        c.brake=std::max(stop,toward(c.brake,slow,dt*(slow>c.brake?6.f:10.f)));
        if(fabsf(stick.x)>.08f) {
            const float x=(fabsf(stick.x)-.08f)/.92f;
            c.steer=(stick.x>0?1.f:-1.f)*powf(x,1.6f);
        } else {
            c.steer=keys.steer(track,c,turn,help,dt);
        }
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
            say(bestLap?"NEW BEST LAP   "+stamp(time):"LAP TIME   "+stamp(time),4,Color(154,255,225));
            bestLap=time;
            for(int k=0;k<3;k++) bestSector[k]=sectorTime[k];
            bestAt=nowAt; ghost=taken;
            if(!automatic) write();
            beep(1320,.18f);
        } else say("LAP TIME   "+stamp(time),3.5f);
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
            say(text,3,mode==Trial && bestLap && sectorTime[sector]>bestSector[sector]?Color(255,206,92):Color(154,255,225));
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
        const int n=std::max(1,int(ceilf(dt*240)));
        const float h=dt/n;
        const float length=track.length();
        for(int i=0;i<n;i++) {
            clock+=h;
            const bool wait=phase==Grid && clock<lightsOut;
            for(auto &d:field) {
                d.car.held=wait;
                const bool self=d.human && !automatic && !d.finish;
                if(!self) {
                    // The field stays together a little: leaders ease off, stragglers push.
                    const float gap=mode==Duel && !d.human?d.progress(length)-me().progress(length):0;
                    d.pilot.skill=(d.human?.97f:d.skill)*(1-.025f*std::clamp(gap/260,-1.f,1.f))*(d.finish?.72f:1);
                    if(!wait) d.pilot.drive(track,d.car,all,h);
                    else d.car.throttle=.35f+.25f*sinf(clock*9+d.team);
                }
            }
            for(auto &d:field) d.car.step(track,h);
            for(size_t a=0;a<field.size();a++) for(size_t b=a+1;b<field.size();b++) Machine::collide(field[a].car,field[b].car);
            for(auto &d:field) {
                const float before=d.since;
                d.since=track.since(d.car.at.s);
                follow(d,before,h);
                if((!d.human || automatic) && d.pilot.stuck>3) {d.car.put(track,d.car.at.s,0,14); d.pilot.stuck=0;}
            }
            if(phase!=Grid) timing();
        }
        if(phase==Grid && clock>=lightsOut) {
            phase=Run;
            // Lap times count from the green light on, not from the first crossing of the line.
            say("GO",1.4f,Color(154,255,225));
            beep(1320,.5f);
        }
        order();
        if(mode==Duel && phase==Run && me().finish) {phase=Done; paused=false; message=0;}
    }
    void retry() {
        auto &c=me().car;
        const float s=c.at.s;
        c.put(track,s,std::clamp(c.at.side,-3.f,3.f),0);
        me().clean=me().clean && mode!=Trial;
        yaw=c.yaw;
    }

    bool pressed(runtime::Input &input,int key,wi::input::BUTTON pad) const {return input.taps[key] || wi::input::Press(pad);}
    void menu(Scene &s,runtime::Input &input) {
        const int rows=mode==Duel?7:5;
        auto up=[&] {return pressed(input,VK_UP,wi::input::GAMEPAD_BUTTON_UP) || input.taps['W'];};
        auto down=[&] {return pressed(input,VK_DOWN,wi::input::GAMEPAD_BUTTON_DOWN) || input.taps['S'];};
        const int step=int(pressed(input,VK_RIGHT,wi::input::GAMEPAD_BUTTON_RIGHT) || input.taps['D'])-int(pressed(input,VK_LEFT,wi::input::GAMEPAD_BUTTON_LEFT) || input.taps['A']);
        if(up()) row=(row+rows-1)%rows;
        if(down()) row=(row+1)%rows;
        const int what=item(row);
        auto cycle=[&](int v,int n) {return (v+step+n)%n;};
        if(step) {
            if(what==0) mode=Mode(cycle(mode,3));
            if(what==1) team=cycle(team,Garage::teams);
            if(what==2) help=!help;
            if(what==3) laps=cycle(laps,int(std::size(lapChoice)));
            if(what==4) level=cycle(level,3);
            row=std::min(row,(mode==Duel?7:5)-1);
            garage.dress(s,0,team);
            beep(990,.04f);
        }
        if(pressed(input,VK_RETURN,wi::input::GAMEPAD_BUTTON_XBOX_A)) {
            if(what==6) close(s);
            else {beep(1320,.12f); begin(s);}
        }
        if(escape || pressed(input,VK_BACK,wi::input::GAMEPAD_BUTTON_XBOX_B)) close(s);
        escape=false;
    }
    // Rows of the menu: mode, car, steering, laps, rivals, start, leave. Laps and rivals only matter in a race.
    int item(int r) const {return mode==Duel || r<3?r:r+2;}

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
        const float jolt=shake*.02f*sinf(clock*71),jolt2=shake*.016f*sinf(clock*93+1);
        const float flip=back?3.14159265f:0;
        // The camera trails the car's nose a little and leads into the slide.
        const float course=speed>4?c.yaw+atan2f(c.slide,std::max(c.speed,4.f))*.5f:c.yaw;
        behind+=wrapAngle(course-behind)*(1-expf(-(9.f+speed*.07f)*dt));
        behind=wrapAngle(behind);
        const float rush=ramp(15,92,speed);
        const float slope=c.roadPitch;
        View use=phase==Done?Trackside:view;
        if(use==Chase || use==Far_) {
            const float away=(use==Chase?5.4f:8.2f)+.7f*rush-c.ax*.012f,high=use==Chase?1.52f:2.35f;
            const float turn=behind+flip;
            eye=local(0,high-away*slope*(back?-1.f:1.f)+jolt,-away,turn);
            // Stay above ground behind a crest or a bank.
            const auto spot=track.locate(eye.x,eye.z,c.at.i);
            eye.y=std::max(eye.y,track.height(eye.x,eye.z,spot)+.45f);
            look(local(jolt2,.78f+4*slope*(back?-1.f:1.f),4,turn));
            fov=ease(fov,60+13*rush,5,dt);
        } else if(use==Roll || use==Helmet) {
            const bool top=use==Roll;
            const float lean=c.roadPitch+c.pitch;
            eye=local(0,(top?1.18f:.87f)+(top?-.55f:.20f)*lean+jolt*.6f,top?-.55f:.20f,c.yaw);
            yaw=c.yaw+flip+jolt2*.2f; pitch=(back?-1.f:1.f)*lean-(top?.075f:.045f);
            tilt=c.roadRoll-c.roll;
            if(back) eye=local(0,1.25f,-1.1f,c.yaw);
            fov=ease(fov,(top?64:70)+10*rush,5,dt); closeUp=.08f;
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
    void apply(wi::scene::CameraComponent &cam,runtime::FlyCamera &fly) const {
        fly.pos=eye; fly.yaw=yaw; fly.pitch=pitch;
        fly.update(cam,{},0);
        cam.fov=XMConvertToRadians(fov);
        cam.zNearP=closeUp; cam.zFarP=10000;
        if(tilt!=0) {
            const XMVECTOR up=XMVector3TransformNormal(XMVectorSet(0,1,0,0),XMMatrixRotationAxis(XMLoadFloat3(&cam.At),-tilt));
            XMStoreFloat3(&cam.Up,up);
        }
        cam.UpdateCamera();
    }
    void draw(Scene &s) {
        for(size_t k=0;k<field.size();k++) garage.place(s,int(k),Garage::pose(field[k].car));
        // The helmet fills the view from inside.
        const bool shadow=mode==Trial && phase==Run && !ghost.empty() && me().laps>=0;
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
        const auto &c=me().car;
        const float v=fabsf(c.speed);
        const float skid=ramp(.10f,.24f,fabsf(c.slipRear))*ramp(5,18,v),dust=c.grass*ramp(6,25,v),puff=phase==Menu || paused?0:std::max({skid,dust,c.hit>.3f?.6f:0.f});
        for(int k=0;k<2;k++) {
            auto &e=*s.emitters.GetComponent(smoke[k]);
            e.count=puff*150;
            const auto [px,pz]=c.point(k?.79f:-.79f,-1.75f);
            const auto [vx,vz]=c.velocity(0,0);
            e.velocity={vx*.35f,.7f,vz*.35f};
            auto &tr=*s.transforms.GetComponent(smoke[k]);
            tr.ClearTransform();
            tr.Scale(P{.25f,.08f,.25f});
            tr.Translate(P{float(px),c.y+.10f,float(pz)});
            s.materials.GetComponent(smoke[k])->SetBaseColor(dust>skid?XMFLOAT4{.42f,.36f,.25f,.20f}:XMFLOAT4{.80f,.80f,.82f,.15f});
        }
        lead(s);
        const int lit=phase==Grid && clock<lightsOut?std::clamp(int(clock-2.4f)+(clock>2.4f?1:0),0,5):0;
        for(size_t k=0;k<lamps.size();k++) s.objects.GetComponent(lamps[k])->SetRenderable(int(k)<lit);
    }
    void lead(Scene &s) {
        const auto &c=me().car;
        const bool on=guide && (phase==Grid || phase==Run) && (view==Chase || view==Far_ || view==Roll || view==Helmet);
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
        beepLeft=std::max(0.f,beepLeft-dt);
        sound.beep=beepLeft>0?1.f:0.f;
        sound.volume=muted || phase==Off?0.f:phase==Menu?.35f:paused?.0f:.8f;
        const auto &c=me().car;
        const float cut=c.shift>0?.15f:1;
        const bool inside=phase!=Done && (view==Roll || view==Helmet);
        const float away=phase==Menu?1.f:std::max(1.f,hypotf(eye.x-float(c.x),eye.z-float(c.z))/7);
        sound.engine[0].rpm=c.rpm;
        sound.engine[0].load=c.throttle*cut;
        sound.engine[0].gain=phase==Menu?.10f:(inside?.50f:.42f)/away;
        sound.engine[0].pan=0;
        // The two nearest rivals.
        std::vector<std::pair<float,const Driver*>> around;
        for(size_t k=1;k<field.size();k++) around.push_back({hypotf(float(field[k].car.x)-eye.x,float(field[k].car.z)-eye.z),&field[k]});
        std::sort(around.begin(),around.end(),[](auto &a,auto &b) {return a.first<b.first;});
        for(int k=1;k<Sound::voices;k++) {
            const bool on=size_t(k)<=around.size();
            sound.engine[k].gain=on?.5f/std::max(1.f,around[k-1].first/6):0.f;
            if(!on) continue;
            const auto &o=around[k-1].second->car;
            const float dx=float(o.x)-eye.x,dz=float(o.z)-eye.z,l=std::max(hypotf(dx,dz),1.f);
            // Pitch rises while a car comes closer.
            const float s=sinf(o.yaw),q=cosf(o.yaw),toward=-(o.speed*(s*dx+q*dz)-c.speed*(sinf(c.yaw)*dx+cosf(c.yaw)*dz))/l;
            sound.engine[k].rpm=o.rpm*340/(340-std::clamp(toward,-90.f,90.f));
            sound.engine[k].load=o.throttle;
            sound.engine[k].pan=(dx*cosf(yaw)-dz*sinf(yaw))/l;
        }
        const float v=fabsf(c.speed)/92;
        sound.wind=std::min(1.f,v*(inside?1.f:.8f)/sqrtf(away));
        sound.tyre=ramp(.085f,.19f,std::max(fabsf(c.slipFront),fabsf(c.slipRear)))*std::min(1.f,v*4)*(1-c.grass)/away;
        sound.gravel=c.rumble/away;
        if(c.hit>.12f && c.hit>lastHit+.05f) sound.knock=std::min(1.f,c.hit*1.4f);
        lastHit=c.hit;
        wi::input::ControllerFeedback shakeIt{};
        shakeIt.vibration_left=paused?0:std::min(1.f,c.hit+c.rumble*.5f);
        shakeIt.vibration_right=paused?0:std::min(1.f,.6f*sound.tyre+.4f*c.rumble);
        wi::input::SetControllerFeedback(shakeIt);
    }
    float lastHit=0;

    void update(Scene &s,runtime::Input &input,float dt) {
        dt=std::min(dt,.1f);
        orbitGuard();
        if(phase==Off) {sound.volume=0; escape=false; return;}
        if(input.taps['M']) muted=!muted;
        if(input.taps['L']) guide=!guide;
        message=std::max(0.f,message-dt);
        if(phase==Menu) {
            menu(s,input);
            if(phase==Off) {noise(dt); return;}
            if(phase==Menu) {camera(dt); draw(s); noise(dt); return;}
            camera(dt);
        }
        if(phase!=Done && (escape || input.taps['P'] || wi::input::Press(wi::input::GAMEPAD_BUTTON_XBOX_START))) paused=!paused;
        else if(phase==Done && (escape || pressed(input,VK_RETURN,wi::input::GAMEPAD_BUTTON_XBOX_A))) {escape=false; open(s); camera(dt); draw(s); return;}
        escape=false;
        if(paused) {
            if(pressed(input,VK_BACK,wi::input::GAMEPAD_BUTTON_XBOX_B)) {open(s); camera(dt); draw(s); return;}
            if(input.taps[VK_RETURN]) {begin(s); return;}
            draw(s);
            noise(dt);
            return;
        }
        if(pressed(input,'C',wi::input::GAMEPAD_BUTTON_XBOX_Y)) view=View((view+1)%Views);
        back=input.keys['V'] || wi::input::Down(wi::input::GAMEPAD_BUTTON_XBOX_L1);
        if(phase==Run && (pressed(input,'R',wi::input::GAMEPAD_BUTTON_XBOX_X))) retry();
        if(!automatic && !me().finish) controls(input,dt);
        const int before=std::clamp(int(clock-2.4f)+(clock>2.4f?1:0),0,5);
        simulate(dt);
        if(phase==Grid) {
            const int after=std::clamp(int(clock-2.4f)+(clock>2.4f?1:0),0,5);
            if(after>before) beep(660,.16f);
        }
        const auto &c=me().car;
        wrong=cosf(wrapAngle(c.yaw-c.at.yaw))*c.speed<-4 || cosf(wrapAngle(c.yaw-c.at.yaw))<-.5f?wrong+dt:0;
        camera(dt);
        draw(s);
        noise(dt);
    }
    void orbitGuard() {if(orbit>6.2831853f) orbit-=6.2831853f;}

    // Everything drawn over the picture. Sizes are for a height of 1080.
    void display(wi::graphics::CommandList cmd,float width,float height) const {
        if(phase==Off) return;
        const float u=height/1080;
        const Color white(249,252,252),mint(154,255,225),amber(255,206,92),red(255,84,64),dim(196,210,214);
        auto text=[&](float x,float y,int size,const std::string &t,Color color,int align=0) {
            wi::font::Params p(x*u,y*u,std::max(8,int(size*u)));
            p.color=color;
            p.shadowColor=Color(0,12,22,230);
            p.h_align=align==1?wi::font::WIFALIGN_CENTER:align==2?wi::font::WIFALIGN_RIGHT:wi::font::WIFALIGN_LEFT;
            wi::font::Draw(t,p,cmd);
        };
        auto plate=[&](float x,float y,float w,float h,XMFLOAT4 color,float round=10) {
            wi::image::Params p(x*u,y*u,w*u,h*u,color);
            p.blendFlag=wi::enums::BLENDMODE_ALPHA;
            if(round>0) {
                p.enableCornerRounding();
                for(auto &c:p.corners_rounding) c={round*u,8};
            }
            wi::image::Draw(nullptr,p,cmd);
        };
        const float W=width/u,H=1080;
        const XMFLOAT4 glass{.008f,.022f,.034f,.62f};
        if(phase==Menu) {
            plate(56,150,560,mode==Duel?656.f:524.f,glass,18);
            text(92,182,17,"A L P I N E    G R A N D    P R I X",mint);
            text(90,208,52,"Lac Serein",white);
            text(92,276,18,"9.57 KM   /   16 CORNERS",dim);
            const int rows=mode==Duel?7:5;
            for(int r=0;r<rows;r++) {
                const float y=326+r*66.f;
                const bool on=r==row;
                if(on) plate(76,y-8,520,56,{.60f,1,.88f,.16f},10);
                const int what=item(r);
                const char *names[]={"MODE","CAR","STEERING","LAPS","RIVALS","START","BACK TO TOUR"};
                const std::string values[]={modes[mode],Garage::liveries[team].name,help?"ASSISTED":"FREE",std::to_string(lapChoice[laps]),levels[level],"",""};
                text(96,y+6,24,names[what],on?white:dim);
                if(!values[what].empty()) text(572,y+6,24,on?"<   "+values[what]+"   >":values[what],on?mint:white,2);
            }
            if(bestLap) text(92,H-140,20,"BEST LAP   "+stamp(bestLap),amber);
            plate(56,H-104,560,44,glass,12);
            text(92,H-92,18,"Arrows  Select     Enter  Confirm     Esc  Tour",dim);
            return;
        }
        const auto &d=me();
        const auto &c=d.car;
        const float length=track.length();
        // Left: place, lap and times.
        plate(36,34,300,mode==Duel?170.f:196.f,glass,14);
        char line[96];
        if(mode==Duel) {
            snprintf(line,sizeof line,"P%d",d.place);
            text(56,46,60,line,white);
            snprintf(line,sizeof line,"/ %d",int(field.size()));
            text(136,78,24,line,dim);
            snprintf(line,sizeof line,"LAP  %d / %d",std::clamp(d.laps+1,1,lapChoice[laps]),lapChoice[laps]);
            text(316,56,24,line,mint,2);
            text(56,126,20,"TIME",dim);
            text(316,124,24,stamp(phase==Grid?0:d.finish?d.finish-lightsOut:clock-lightsOut),white,2);
            text(56,160,20,"BEST",dim);
            text(316,158,24,stamp(d.best),amber,2);
        } else {
            text(56,48,18,modes[mode],mint);
            const bool running=d.laps>=0;
            text(56,72,44,stamp(running?clock-d.began:0),d.clean?white:amber);
            if(mode==Trial && running && bestLap && delta) {
                snprintf(line,sizeof line,"%+.2f",delta);
                text(316,50,22,line,delta>0?amber:mint,2);
            }
            text(56,134,20,"LAST",dim);
            text(316,132,24,stamp(d.last),white,2);
            text(56,168,20,"BEST",dim);
            text(316,166,24,stamp(mode==Trial?bestLap:d.best),amber,2);
        }
        if(mode==Duel && phase!=Done) {
            // Running order with the gaps to the player.
            std::vector<const Driver*> list(field.size());
            for(auto &o:field) if(o.place>0) list[o.place-1]=&o;
            float y=226;
            for(auto *o:list) {
                if(!o) continue;
                plate(36,y,300,32,o->human?XMFLOAT4{.10f,.42f,.36f,.70f}:glass,6);
                const auto &paint=Garage::liveries[o->team].paint;
                plate(44,y+6,6,20,{powf(paint.x,.45f),powf(paint.y,.45f),powf(paint.z,.45f),1},2);
                snprintf(line,sizeof line,"%d",o->place);
                text(62,y+5,19,line,dim);
                text(90,y+5,19,o->human?"YOU":Garage::liveries[o->team].name,white);
                if(!o->human) {
                    const float gap=(o->progress(length)-d.progress(length))/std::max(20.f,.5f*(c.speed+o->car.speed));
                    if(fabsf(gap)<200) {snprintf(line,sizeof line,"%+.1f",-gap); text(324,y+5,19,line,dim,2);}
                }
                y+=36;
            }
        }
        // Right: map with every car on it.
        const float size=300,mx=W-size-34,my=30;
        plate(mx-8,my-6,size+16,size*.70f+12,{.008f,.022f,.034f,.42f},16);
        {
            wi::image::Params p(mx*u,(my-size*.15f)*u,size*u,size*u);
            p.blendFlag=wi::enums::BLENDMODE_ALPHA;
            wi::image::Draw(&map.GetTexture(),p,cmd);
            auto dot=[&](double x,double z,float r,XMFLOAT4 color) {
                const float px=mx+float((x-track.west)/track.span)*size,py=my-size*.15f+(1-float((z-track.south)/track.span))*size;
                plate(px-r-1.5f,py-r-1.5f,2*r+3,2*r+3,{0,.03f,.05f,.9f},r+1.5f);
                plate(px-r,py-r,2*r,2*r,color,r);
            };
            for(size_t k=field.size();k-->1;) {
                const auto &paint=Garage::liveries[field[k].team].paint;
                dot(field[k].car.x,field[k].car.z,5,{powf(paint.x,.45f),powf(paint.y,.45f),powf(paint.z,.45f),1});
            }
            dot(c.x,c.z,7,{.35f,1,.82f,1});
        }
        if(phase==Done) {
            const float w=640,x=W/2-w/2,h=190+52.f*field.size();
            plate(x,170,w,h,{.008f,.022f,.034f,.80f},18);
            snprintf(line,sizeof line,d.place==1?"VICTORY":"FINISHED  P%d",d.place);
            text(W/2,192,46,line,d.place==1?mint:white,1);
            float y=268;
            std::vector<const Driver*> list(field.size());
            for(auto &o:field) if(o.place>0) list[o.place-1]=&o;
            for(auto *o:list) {
                if(!o) continue;
                if(o->human) plate(x+20,y-6,w-40,44,{.60f,1,.88f,.18f},8);
                snprintf(line,sizeof line,"%d",o->place);
                text(x+44,y,26,line,dim);
                text(x+92,y,26,o->human?"YOU":Garage::liveries[o->team].name,white);
                text(x+w-190,y,26,o->finish?stamp(o->finish-lightsOut):"RUNNING",o->finish?white:dim,2);
                text(x+w-44,y,26,stamp(o->best),amber,2);
                y+=52;
            }
            text(W/2,y+18,20,"Enter  Continue",dim,1);
            return;
        }
        // Speed, gear and revs.
        const float gx=W-352,gy=H-176;
        plate(gx,gy,318,140,glass,16);
        snprintf(line,sizeof line,"%d",int(fabsf(c.speed)*3.6f+.5f));
        text(gx+206,gy+36,72,line,white,2);
        text(gx+214,gy+84,20,"KM/H",dim);
        text(gx+290,gy+22,48,c.speed<-.5f?"R":c.held?"N":std::to_string(c.gear),mint,2);
        const float rev=std::clamp((c.rpm-Machine::idle)/(Machine::limit-Machine::idle),0.f,1.f);
        for(int k=0;k<18;k++) {
            const bool on=rev*18>k+.3f;
            const XMFLOAT4 tone=k<10?XMFLOAT4{.35f,1,.82f,1}:k<15?XMFLOAT4{1,.78f,.25f,1}:XMFLOAT4{1,.25f,.16f,1};
            plate(gx+18+k*15.8f,gy+14,12.4f,9,on?tone:XMFLOAT4{1,1,1,.13f},2);
        }
        plate(gx+18,gy+122,136*std::max(.01f,c.throttle),6,{.35f,1,.82f,.95f},2);
        plate(gx+164,gy+122,136*std::max(.01f,c.brake),6,{1,.33f,.22f,.95f},2);
        if(phase==Grid && clock>2.4f) {
            const int lit=std::clamp(int(clock-2.4f)+1,0,5);
            plate(W/2-170,120,340,84,{.008f,.012f,.016f,.80f},16);
            for(int k=0;k<5;k++) plate(W/2-148+k*62.f,138,48,48,k<lit?XMFLOAT4{1,.10f,.05f,1}:XMFLOAT4{.16f,.05f,.045f,1},24);
        }
        if(message>0) text(W/2,mode==Duel && phase==Grid?230.f:150.f,note=="GO"?84:34,note,noteColor,1);
        if(wrong>1) text(W/2,210,44,"WRONG WAY",red,1);
        if(paused) {
            plate(W/2-460,H/2-130,920,240,{.008f,.022f,.034f,.82f},18);
            text(W/2,H/2-104,46,"PAUSED",white,1);
            text(W/2,H/2-30,22,"P  Resume      Enter  Restart      Backspace  Menu",mint,1);
            text(W/2,H/2+18,19,"WASD  Drive     C  Camera     V  Look back     R  Reset to track     L  Racing line     M  Sound",dim,1);
            text(W/2,H/2+52,19,"Gamepad: triggers, left stick, Y camera, X reset, Start pause",dim,1);
        } else if(clock<9 && phase!=Done)
            text(W/2,H-58,19,"WASD or arrows  Drive     C  Camera     V  Look back     R  Reset     L  Racing line     P  Pause     M  Sound",dim,1);
    }
};
}
