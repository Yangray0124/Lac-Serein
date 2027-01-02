#pragma once
#include "Runs.h"
#include <chrono>

namespace alpine {
// racetest replay: the computer drives a race, then the run is looked at from every side, compared with what really happened, made into a short
// video and deleted. With "trial" a time trial, with "quick" only the first part of the race. "keep" leaves the run for "racetest tape".
struct ReplayTest {
    struct Step { const char *name; std::function<void()> go; int hold=40; std::function<bool()> ready={}; };
    std::vector<Step> steps;
    size_t next=0;
    int frame=0;
    // left: the run stays for the test "tape".
    bool on=false,left=false;
    // Where the cars really were.
    struct Truth { float clock; std::vector<Machine> cars; int place; std::vector<int> laps; };
    std::vector<Truth> truth;
    std::chrono::steady_clock::time_point began;

    void start(Race &r,wi::scene::Scene &s,Watch &w,Runs &list,Pages &p,runtime::Input &input,std::ostream &log) {
        std::filesystem::remove_all("Replays-test");
        r.shelf="Replays-test"; r.records="records-test.bin"; r.keeping=true; r.automatic=true; r.muted=false;
        r.bestLap=0; r.bestAt.clear(); r.ghost.clear();
        r.laps=0; r.mode=wi::arguments::HasArgument("trial")?Race::Trial:Race::Duel;
        r.sound.record();
        const bool quick=wi::arguments::HasArgument("quick"),trial=r.mode==Race::Trial;
        auto check=[&log](const std::string &what,bool good) {log<<"replay: "<<what<<(good?" ok":" FAILED")<<std::endl;};
        auto tap=[&input](int key) {return [&input,key] {input.taps[key]=true;};};
        auto esc=[&p] {p.escape=true;};
        auto look=[&](const char *name,Watch::View v,float t,int seat=0) {
            steps.push_back({name,[&r,&s,&w,v,t,seat] {w.still=true; w.view=v; r.ride(seat); w.seek(r,s,t); w.idle=9;},50});
        };
        steps.push_back({nullptr,[&r,&s] {r.begin(s);},2});
        // The race in a hurry. Now and then the real places of the cars are written down.
        steps.push_back({quick || trial?nullptr:"replay-result",[] {},1,[this,&r,quick,trial] {
            const float end=trial?330.f:quick?44.f:1e9f;
            if(r.clock<end && r.phase!=Race::Done) {
                for(int k=0;k<8 && r.phase!=Race::Done;k++) {
                    r.simulate(.05f);
                    if(r.clock>10 && (truth.empty() || r.clock>truth.back().clock+7.3f)) {
                        Truth t{r.clock,{},r.field[0].place,{}};
                        for(auto &d:r.field) {t.cars.push_back(d.car); t.laps.push_back(d.laps);}
                        truth.push_back(t);
                    }
                }
                return false;
            }
            return quick || trial || r.after>7;
        }});
        if(quick || trial) steps.push_back({nullptr,[&r] {r.rerun();},6});
        else steps.push_back({nullptr,tap('V'),6});
        steps.push_back({"replay-start",[this,&r,&w,&log,check] {
            check("shown after the race",w.on && r.watching);
            log<<"replay: "<<w.tape.head.cars<<" cars, "<<w.tape.clocks.size()<<" moments, "<<w.last()<<" s, "<<w.tape.events.size()<<" events, "<<w.tape.head.bytes()/1e6<<" MB, place "<<w.tape.head.place[0]<<", time "<<Race::stamp(w.tape.head.finish[0]-w.tape.head.lightsOut)<<", best "<<Race::stamp(w.tape.head.best[0])<<std::endl;
            w.idle=0;
        },60});
        steps.push_back({nullptr,[this,&r,&s,&w,&log,check] {
            float most=0,high=0,turned=0;
            bool places=true,laps=true;
            w.still=true;
            for(auto &t:truth) {
                if(t.clock>w.last()) break;
                w.move(r,t.clock,0);
                for(size_t k=0;k<t.cars.size();k++) {
                    const auto &a=t.cars[k],&b=r.field[k].car;
                    most=std::max(most,hypotf(float(a.x-b.x),float(a.z-b.z))); high=std::max(high,fabsf(a.y-b.y)); turned=std::max(turned,fabsf(wrapAngle(a.yaw-b.yaw)));
                    laps&=r.field[k].laps==t.laps[k];
                }
                places&=r.field[0].place==t.place;
            }
            log<<"replay: "<<truth.size()<<" moments compared, at most "<<most*100<<" cm, "<<high*100<<" cm in height and "<<turned*57.3f<<" degrees away"<<std::endl;
            check("cars where they were",!truth.empty() && most<.10f && high<.03f && turned<.02f);
            check("same places",places); check("same laps",laps);
            w.seek(r,s,w.first());
        },4});
        const float a=trial?60.f:quick?30.f:64.f;
        look("replay-chase",Watch::Chase,a);
        look("replay-far",Watch::Far_,a+1);
        look("replay-roll",Watch::Roll,a+2);
        look("replay-helmet",Watch::Helmet,a+3);
        look("replay-roadside",Watch::Roadside,a+4);
        look("replay-aerial",Watch::Aerial,a+5);
        look("replay-front",Watch::Front,a+6);
        look("replay-side",Watch::Side,a+7);
        look("replay-orbit",Watch::Orbit,a+8);
        if(!trial) look("replay-other",Watch::Chase,a+9,2);
        if(!quick && !trial) steps.push_back({"replay-finish",[&r,&s,&w] {r.ride(0); w.view=Watch::Auto; w.still=true; w.seek(r,s,w.tape.head.finish[0]+.1f); w.idle=0;},50});
        // Time goes on, slowly and fast, and stops at the end.
        steps.push_back({nullptr,[&r,&s,&w,a] {r.ride(0); w.view=Watch::Auto; w.seek(r,s,a); w.rate=3; w.still=false; w.idle=0;},10});
        steps.push_back({nullptr,tap(VK_DOWN),4});
        steps.push_back({"replay-slow",[&w,check] {check("half speed",w.rate==2 && !w.still);},60});
        steps.push_back({nullptr,tap('I'),4});
        steps.push_back({nullptr,[&w,tap] {tap(VK_RIGHT)();},4});
        steps.push_back({nullptr,tap('O'),4});
        steps.push_back({nullptr,tap(VK_SPACE),4});
        steps.push_back({"replay-marked",[&w,&log,check] {
            log<<"replay: marked from "<<w.from<<" to "<<w.until<<std::endl;
            check("five seconds marked",w.still && w.from>0 && w.until-w.from>4.8f && w.until-w.from<6.2f);
        },30});
        steps.push_back({nullptr,tap('E'),4});
        steps.push_back({"replay-sheet",[&w,check] {check("asks for the video",w.sheet && w.pieces.size()>=2);},30});
        steps.push_back({nullptr,[this,&r,&s,&w,check] {
            std::filesystem::remove("replay-test.mp4");
            began=std::chrono::steady_clock::now();
            check("video begun",w.make(r,s,"replay-test.mp4"));
        },4});
        steps.push_back({"replay-making",[] {},1,[&w] {return w.job.frames>150 || !w.job.on;}});
        steps.push_back({"replay-made",[] {},20,[&w] {return !w.job.on;}});
        steps.push_back({nullptr,[this,&w,&log,check] {
            std::error_code bad;
            const auto size=std::filesystem::file_size("replay-test.mp4",bad);
            log<<"replay: video of "<<w.cinema.frames<<" pictures and "<<w.cinema.samples<<" samples, "<<(bad?0:size)/1e6<<" MB, made in "<<std::chrono::duration<float>(std::chrono::steady_clock::now()-began).count()<<" s, "<<w.word<<std::endl;
            check("video written",!bad && size>1000000 && w.cinema.frames>250 && w.cinema.samples==w.cinema.frames*Cinema::rate/Cinema::fps);
        },4});
        // One that is given up leaves no file.
        steps.push_back({nullptr,[&r,&s,&w] {w.open(); w.make(r,s,"replay-none.mp4");},4});
        steps.push_back({nullptr,esc,30,[&w] {return w.job.frames>40;}});
        steps.push_back({nullptr,[&w,check] {check("cancelled",!w.job.on && !std::filesystem::exists("replay-none.mp4"));},4});
        steps.push_back({nullptr,esc,30});
        steps.push_back({"replay-list",[&r,&w,&list,check] {check("back in the list",!w.on && !r.watching && list.open && list.list.size()==1 && r.phase==Race::Menu && r.seat==0);},60});
        if(wi::arguments::HasArgument("keep")) {left=true; on=true; return;}
        steps.push_back({nullptr,tap('K'),4});
        steps.push_back({nullptr,[&list,check] {check("kept",list.list[0].head.kept && Replay::list("Replays-test")[0].head.kept);},2});
        steps.push_back({nullptr,tap(VK_DELETE),4});
        steps.push_back({"replay-delete",[&list,check] {check("asks before it deletes",list.sure && list.list.size()==1);},20});
        steps.push_back({nullptr,tap(VK_DELETE),4});
        steps.push_back({"replay-empty",[&list,check] {check("deleted",list.list.empty() && Replay::list("Replays-test").empty());},20});
        steps.push_back({nullptr,esc,30});
        steps.push_back({"replay-menu",[&r,&list,check] {check("menu again",!list.open && !r.paused && r.phase==Race::Menu && r.mode==(wi::arguments::HasArgument("trial")?Race::Trial:Race::Duel));},30});
        on=true;
    }
    // False when all is done.
    bool step(Race &r) {
        if(next>=steps.size()) {
            on=false;
            r.taping=false;
            std::error_code bad;
            std::filesystem::remove(r.records,bad);
            if(!left) std::filesystem::remove_all("Replays-test",bad);
            return false;
        }
        auto &at=steps[next];
        if(frame==0) {
            if(at.ready && !at.ready()) return true;
            at.go();
        }
        if(++frame<at.hold) return true;
        if(at.name) runtime::capture((std::string(at.name)+".jpg").c_str());
        next++; frame=0;
        return true;
    }
};
}
