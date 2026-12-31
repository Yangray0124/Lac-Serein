#pragma once
#include "Race.h"
#include "Mood.h"
#include <filesystem>
#include <functional>

namespace alpine {
// Drives the game without anybody at the keys and photographs it.
//   racetest          one race of a lap, seen from every camera
//   racetest trial    time trial: two laps, ghost, reset, pause, saved record and every mood
//   racetest land     keys only: a touch of the wheel, across the meadow and back, into the wood, a shortcut and the lake
// "quick" ends the race after the first bends. Stretches between two pictures run faster than real time.
struct RaceTest {
    struct Step { std::string name; std::function<void()> prepare; float until=0; int hold=8; };
    bool on=false;
    std::vector<Step> steps;
    size_t next=0;
    int waited=-1,frames=0;
    float worst=0;
    std::function<void(float)> drive;

    void start(Race &race,wi::scene::Scene &s,runtime::Input &input,std::ostream &log,Moods &moods,std::function<void(size_t)> mood) {
        race.automatic=true; race.muted=false;
        race.sound.record();
        race.records="records-test.bin";
        race.bestLap=0; race.bestAt.clear(); race.ghost.clear();
        race.laps=0;
        if(wi::arguments::HasArgument("land")) {land(race,s,input,log); return;}
        if(!wi::arguments::HasArgument("trial")) {
            race.mode=Race::Duel;
            race.begin(s);
            static constexpr float moments[]={1.2f,6.7f,12,16,20,25,31,38,46,55,64,75,84,93,101,110,118,126,134,142};
            for(size_t k=0;k<std::size(moments);k++) {
                if(moments[k]>32 && wi::arguments::HasArgument("quick")) break;
                steps.push_back({"race-"+std::to_string(k),[&race,k] {race.view=k<4?Race::Chase:Race::View(k%Race::Views);},moments[k]});
            }
            // Seconds after the line: slow motion, the car at the camera, the roll-out and the table.
            if(!wi::arguments::HasArgument("quick")) for(auto [name,t]:{std::pair{"race-line",.05f},{"race-flag",.7f},{"race-past",1.5f},{"race-away",2.7f},{"race-front",3.9f},{"race-result",7.f},{"race-side",14.f}})
                steps.push_back({name,[] {},-1000-t,1});
            return;
        }
        race.mode=Race::Trial;
        race.begin(s);
        auto view=[&race](Race::View v) {return [&race,v] {race.view=v;};};
        steps.push_back({"trial-start",view(Race::Chase),2});
        steps.push_back({"trial-sector",view(Race::Helmet),52});
        steps.push_back({"trial-lap",view(Race::Chase),-2});
        // Back to walking pace: the ghost of the first lap drives away.
        steps.push_back({"trial-ghost",[&race] {race.retry();},-3,24});
        steps.push_back({"trial-delta",view(Race::Roll),-20});
        for(size_t k=1;k<moods.list.size();k++)
            steps.push_back({"trial-"+moods.list[k].name,[&race,mood,k] {race.view=k%2?Race::Chase:Race::Far_; mood(k);},-20.f-11*k,110});
        steps.push_back({"trial-end",[&race,&input,&log] {
            const float best=race.bestLap;
            const auto path=race.ghost.size();
            race.write();
            race.bestLap=0; race.bestAt.clear(); race.ghost.clear();
            race.read();
            log<<"record "<<best<<" s with "<<path<<" ghost points, read back "<<(race.bestLap==best && race.ghost.size()==path && path>0?"equal":"DIFFERENT")<<std::endl;
            std::filesystem::remove(race.records);
            // The keys reach the pedals and the wheel.
            input.keys['W']=input.keys['A']=true;
            for(int k=0;k<20;k++) race.controls(input,.02f);
            log<<"keys W and A: throttle "<<race.me().car.throttle<<", brake "<<race.me().car.brake<<", wheel "<<race.keys.held<<std::endl;
            input.keys['W']=input.keys['A']=false;
        },-20.f-11*moods.list.size(),4});
    }
    void land(Race &race,wi::scene::Scene &s,runtime::Input &input,std::ostream &log) {
        race.automatic=false; race.help=false;
        race.mode=Race::Free; race.view=Race::Chase;
        race.begin(s);
        auto put=[&race](float s,float side,float v) {race.me().car.put(race.track,s,side,v); race.keys={}; race.yaw=race.behind=race.me().car.yaw;};
        put(3340,-2,28);
        drive=[&race,&input,&log,put,said=0,moved=false,key=0,since=0.f,before=0.f,nose=0.f](float t) mutable {
            // The second half begins beside a wood.
            if(t>12.4f && !moved) {moved=true; put(6345,0,26);}
            for(int k:{int('W'),int('S'),VK_LEFT,VK_RIGHT}) input.keys[k]=false;
            const auto &c=race.me().car;
            // Hold about a hundred.
            input.keys['W']=c.speed<=28;
            if(t<2.6f) key=t>=1 && t<1.15f?VK_RIGHT:0;
            else {
                // Steers by touches like a hand: out to the meadow, along it, back to the road, then past the wood.
                const float goal=t<7?21.f:t<12.4f?1.f:t<17?13.f:-2.f,look=10+.75f*c.speed;
                const auto to=race.track.place(c.at.s+look,goal);
                const float miss=wrapAngle(atan2f(float(to.x-c.x),float(to.z-c.z))-c.yaw)-c.turn*.12f;
                const int wish=fabsf(miss)<.03f?0:miss>0?VK_RIGHT:VK_LEFT;
                since+=t-before;
                if(wish!=key && since>.06f) {key=wish; since=0;}
            }
            before=t;
            if(key) input.keys[key]=true;
            for(float at:{.98f,1.15f,1.45f,1.75f,2.5f}) if(t>=at && said<int(at*100)) {
                said=int(at*100);
                if(at<1) nose=c.yaw;
                log<<"touch "<<at<<" s: nose turned "<<wrapAngle(c.yaw-nose)*57.29578f<<" degrees, side "<<c.at.side<<std::endl;
            }
        };
        auto tell=[&race,&log](const char *what) {
            const auto &c=race.me().car;
            log<<what<<": "<<c.at.side<<" m from the middle, "<<(c.wild?"on the land":"on the road")<<", "<<c.speed*3.6f<<" km/h, height over the land "<<c.y-race.track.ground(float(c.x),float(c.z))<<", hit "<<c.hit<<", note \""<<race.note<<"\""<<std::endl;
        };
        steps.push_back({"land-touch",[tell] {tell("after a touch");},2.6f});
        steps.push_back({"land-out",[tell] {tell("out");},5.2f});
        steps.push_back({"land-far",[tell] {tell("far out");},7.0f});
        steps.push_back({"land-turn",[tell] {tell("turning back");},9.0f});
        steps.push_back({"land-back",[tell] {tell("back");},12.0f});
        steps.push_back({"land-wood",[tell] {tell("wood");},17.0f});
        steps.push_back({"land-stop",[tell] {tell("later");},20.0f});
        // A cut of 700 metres in the time trial costs the way, in a free drive it does not.
        for(bool trial:{false,true}) steps.push_back({trial?"land-cut":"land-free",[&race,put,tell,trial] {
            race.mode=trial?Race::Trial:Race::Free;
            put(2500,0,20);
            auto &c=race.me().car;
            race.simulate(1/60.f);
            const auto p=race.track.place(3200,5);
            c.x=p.x; c.z=p.z; c.wild=true;
            for(int k=0;k<20;k++) race.simulate(1/60.f);
            tell(trial?"cut in the trial":"cut in a free drive");
        },trial?22.f:21.f,40});
        // The nearest wood that stands on gentle land, straight into a trunk.
        steps.push_back({"land-tree",[&race,put,tell,&log] {
            race.mode=Race::Free;
            const auto &t=race.track;
            for(float s=300;s<t.length();s+=20) for(float side:{-24.f,-18.f,18.f,24.f}) {
                const auto p=t.place(s,side);
                const int a=int(floorf(p.x/Solids::plot))+Solids::plots/2,b=int(floorf(p.z/Solids::plot))+Solids::plots/2;
                for(auto &trunk:t.rest.trunks[size_t(b)*Solids::plots+a]) {
                    const float yaw=t.heading(s),x=trunk.x-14*sinf(yaw),z=trunk.z-14*cosf(yaw);
                    if(trunk.r<.2f || fabsf(t.ground(x,z)-t.ground(trunk.x,trunk.z))>1.5f || t.rest.at(x,z)<.6f || fabsf(t.locate(x,z,t.index(s)).side)<11) continue;
                    put(s,0,20);
                    auto &c=race.me().car;
                    c.x=x; c.z=z; c.y=t.ground(x,z); c.wild=true; c.at=t.locate(x,z,t.index(s));
                    float least=99,hardest=0;
                    for(int k=0;k<60;k++) {race.simulate(1/60.f); least=std::min(least,hypotf(float(c.x-trunk.x),float(c.z-trunk.z))); hardest=std::max(hardest,c.hit);}
                    tell("into a trunk");
                    log<<"trunk of "<<trunk.r<<" m, the middle of the car came as close as "<<least<<" m, hardest hit "<<hardest<<std::endl;
                    race.yaw=race.behind=c.yaw;
                    return;
                }
            }
            log<<"no tree on gentle land"<<std::endl;
        },23,40});
        // Against the edge of a viewing deck, which is too high to roll onto.
        steps.push_back({"land-deck",[&race,put,tell,&log] {
            race.mode=Race::Free;
            put(2403,-3,5);
            auto &c=race.me().car;
            c.yaw=wrapAngle(c.yaw-1.1f);
            float drop=0;
            for(int k=0;k<200 && c.at.side>-10.2f;k++) {
                c.throttle=.35f; c.steer=0;
                race.automatic=false; c.step(race.track,1/60.f);
                drop=std::max(drop,race.track.floors.at(float(c.x),float(c.z))-c.y);
            }
            c.speed=c.slide=c.turn=0;
            tell("at the deck");
            const auto [nx,nz]=c.point(0,Machine::nose);
            const bool in=race.track.floors.at(float(nx),float(nz))>c.y+.3f;
            log<<(in?"FAILED: the nose is inside the deck":"the nose stays out of the deck")<<", deepest "<<drop<<" m"<<std::endl;
            race.yaw=race.behind=c.yaw;
        },25,40});
        steps.push_back({"land-lake",[&race,put,tell,&log] {
            race.mode=Race::Free;
            for(float s=0;s<race.track.length();s+=20) for(float side:{-22.f,22.f}) {
                const auto p=race.track.place(s,side);
                if(race.track.ground(p.x,p.z)>-1.2f) continue;
                put(s,0,3);
                auto &c=race.me().car;
                c.x=p.x; c.z=p.z; c.wild=true; c.at.side=side; c.y=.3f;
                for(int k=0;k<60;k++) race.simulate(1/60.f);
                tell("in the lake");
                for(int k=0;k<90;k++) race.simulate(1/60.f);
                tell("a moment later");
                return;
            }
            log<<"no lake beside the road"<<std::endl;
        },27,40});
    }
    // Negative times count from the start of the second lap.
    static float now(const Race &race,float until) {
        const auto &d=race.me();
        if(until>=0) return race.clock-until;
        if(until<=-1000) return race.phase==Race::Done?race.after+until+1000:-99;
        return d.laps>0?race.clock-d.began+until:-99;
    }
    bool step(Race &race,float fps,std::ostream &log) {
        if(drive) drive(race.clock);
        // No race of one lap takes this long.
        if(race.clock>400) {
            for(auto &o:race.field) log<<"Car "<<o.team<<" at "<<o.car.at.s<<" m, side "<<o.car.at.side<<", "<<o.car.speed*3.6f<<" km/h, wild "<<o.car.wild<<", laps "<<o.laps<<std::endl;
            log<<"FAILED: the race did not end"<<std::endl;
            next=steps.size();
        }
        if(next>=steps.size()) {
            drive=nullptr;
            for(auto &o:race.field) log<<"Car "<<o.team<<" place "<<o.place<<" best "<<o.best<<" finish "<<(o.finish?o.finish-race.lightsOut:0)<<std::endl;
            log<<"slowest average "<<1/worst<<" FPS"<<std::endl;
            on=false;
            race.sound.save(race.mode==Race::Duel?"race-sound.wav":race.mode==Race::Trial?"trial-sound.wav":"land-sound.wav");
            return false;
        }
        if(++frames>40) worst=std::max(worst,1/std::max(fps,1.f));
        auto &at=steps[next];
        // Hurry until two seconds before the picture.
        // The last metres before the line pass at normal speed.
        const auto &me=race.me();
        const float rest=race.mode==Race::Duel?Race::lapChoice[race.laps]*race.track.length()-me.progress(race.track.length()):1e9f;
        for(int k=0;k<6 && !drive && !race.paused && race.phase!=Race::Done && rest>240 && now(race,at.until)<-2.2f;k++) race.simulate(.05f);
        if(now(race,at.until)<0) return true;
        if(waited<0) {at.prepare(); waited=0; return true;}
        if(++waited<at.hold) return true;
        runtime::capture((at.name+".jpg").c_str());
        const auto &d=race.me();
        log<<at.name<<" at "<<race.clock<<" s, "<<d.car.at.s<<" m, "<<d.car.speed*3.6f<<" km/h, side "<<d.car.at.side<<", place "<<d.place<<", lap "<<d.laps<<", difference "<<race.delta<<", FPS "<<fps<<std::endl;
        next++; waited=-1;
        race.paused=false;
        return true;
    }
};
}
