#pragma once
#include "Race.h"
#include "Mood.h"
#include <filesystem>
#include <functional>

namespace alpine {
// Drives the game without anybody at the keys and photographs it.
//   racetest          one race of a lap, seen from every camera
//   racetest trial    time trial: two laps, ghost, reset, pause, saved record and every mood
// "quick" ends the race after the first bends. Stretches between two pictures run faster than real time.
struct RaceTest {
    struct Step { std::string name; std::function<void()> prepare; float until=0; int hold=8; };
    bool on=false;
    std::vector<Step> steps;
    size_t next=0;
    int waited=-1,frames=0;
    float worst=0;

    void start(Race &race,wi::scene::Scene &s,runtime::Input &input,std::ostream &log,Moods &moods,std::function<void(size_t)> mood) {
        race.automatic=true; race.muted=false;
        race.sound.record();
        race.records="records-test.bin";
        race.bestLap=0; race.bestAt.clear(); race.ghost.clear();
        race.laps=0;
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
    // Negative times count from the start of the second lap.
    static float now(const Race &race,float until) {
        const auto &d=race.me();
        if(until>=0) return race.clock-until;
        if(until<=-1000) return race.phase==Race::Done?race.after+until+1000:-99;
        return d.laps>0?race.clock-d.began+until:-99;
    }
    bool step(Race &race,float fps,std::ostream &log) {
        if(next>=steps.size()) {
            for(auto &o:race.field) log<<"Car "<<o.team<<" place "<<o.place<<" best "<<o.best<<" finish "<<(o.finish?o.finish-race.lightsOut:0)<<std::endl;
            log<<"slowest average "<<1/worst<<" FPS"<<std::endl;
            on=false;
            race.sound.save(race.mode==Race::Duel?"race-sound.wav":"trial-sound.wav");
            return false;
        }
        if(++frames>40) worst=std::max(worst,1/std::max(fps,1.f));
        auto &at=steps[next];
        // Hurry until two seconds before the picture.
        // The last metres before the line pass at normal speed.
        const auto &me=race.me();
        const float rest=race.mode==Race::Duel?Race::lapChoice[race.laps]*race.track.length()-me.progress(race.track.length()):1e9f;
        for(int k=0;k<6 && !race.paused && race.phase!=Race::Done && rest>240 && now(race,at.until)<-2.2f;k++) race.simulate(.05f);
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
