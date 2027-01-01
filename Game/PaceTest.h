#pragma once
#include "Race.h"
#include <chrono>
#include <functional>
#include <numeric>

namespace alpine {
// Measures how long a picture takes while six cars race.
//   racetest pace          a dozen moments of the same race, every picture one sixtieth of a second later, averages in viewer.log
//   racetest pace full     the whole race in real time as the player gets it, pace.csv with every picture
//   racetest pace profile  as the first with the engine's own timings in pace-0.jpg and so on, and a count of everything in the scene
//   racetest pace cost     stands still at some of the moments and leaves out one thing after the other, to see what it costs.
//                          With "profile" the engine's timings without each part are in pace-0-trees.jpg and so on
// "stills" takes a picture of every moment as pace-0.jpg and so on, which shows the same thing in every version of the program.
// "brief" takes a third of the moments, with "cost" only two. A mood on the command line sets the weather.
struct PaceTest {
    using Clock=std::chrono::steady_clock;
    struct Part { std::string name; std::function<void(bool)> leave; };
    bool on=false,full=false,cost=false;
    std::vector<Part> parts;
    std::function<void()> census;
    static constexpr float moments[]={4,11,18,28,40,52,64,78,92,106,120,136};
    static constexpr int settling=60,stretch=90,calm=12,look=20,rounds=1;
    int moment=-1,count=0;
    size_t part=0;
    bool held=false;
    std::vector<std::vector<float>> spans;
    std::vector<std::vector<std::vector<float>>> costs;
    std::vector<float> all;
    std::ofstream table;
    Clock::time_point last;
    wi::scene::Scene *scene=nullptr;

    void start(Race &race,wi::scene::Scene &s) {
        race.automatic=true; race.muted=false; race.mode=Race::Duel; race.laps=0; race.records="records-test.bin";
        race.view=Race::Chase;
        race.sound.record();
        race.begin(s);
        // The lights usually go out at a random time.
        race.lightsOut=8.5f;
        scene=&s;
        on=true;
        full=wi::arguments::HasArgument("full"); cost=wi::arguments::HasArgument("cost");
        if(full) {table.open("pace.csv"); table<<"clock,metres,ms\n";}
        last=Clock::now();
    }
    // What the clock of the race moves by in this picture.
    float beat(float dt) const {return full?dt:held?1e-4f:1/60.f;}
    static float middle(std::vector<float> v) {std::nth_element(v.begin(),v.begin()+v.size()/2,v.end()); return v[v.size()/2];}
    static float mean(const std::vector<float> &v) {return std::accumulate(v.begin(),v.end(),0.f)/std::max<size_t>(1,v.size());}
    static float worst(std::vector<float> v,float share) {std::sort(v.begin(),v.end()); return v[std::min(v.size()-1,size_t(v.size()*share))];}

    // Once after every picture. False when all is measured.
    bool step(Race &race,std::ostream &log) {
        const auto now=Clock::now();
        const float ms=std::chrono::duration<float,std::milli>(now-last).count();
        last=now;
        // Waves and wind are the same in every run.
        if(!full) scene->time=100+race.clock;
        if(full) {
            if(race.clock>1) {all.push_back(ms); table<<race.clock<<','<<race.me().car.at.s<<','<<ms<<'\n';}
            // "brief" ends six seconds after the start.
            if(wi::arguments::HasArgument("brief")?race.clock<race.lightsOut+6:race.phase!=Race::Done || race.after<2) return true;
            log<<"race "<<all.size()<<" pictures, FPS "<<1000/mean(all)<<", ms middle "<<middle(all)<<" p95 "<<worst(all,.95f)<<" p99 "<<worst(all,.99f)<<" worst "<<worst(all,1)
               <<", over 25 ms "<<std::count_if(all.begin(),all.end(),[](float v) {return v>25;})<<", over 40 ms "<<std::count_if(all.begin(),all.end(),[](float v) {return v>40;})<<std::endl;
            return finish(race);
        }
        if(moment<0) return next(race);
        count++;
        if(cost) {
            if(count<=settling) {held=count>settling-20; return true;}
            // The engine's own timings are averages over the last pictures, so they take longer to settle.
            const int look=wi::profiler::IsEnabled()?60:PaceTest::look,k=count-settling-1,at=k%(calm+look);
            part=size_t(k/(calm+look));
            const size_t turn=part%parts.size();
            if(at==0) parts[turn].leave(true);
            if(at>=calm) costs[moment][turn].push_back(ms);
            if(at==calm+look-1) {
                if(wi::profiler::IsEnabled()) runtime::capture(("pace-"+std::to_string(moment)+"-"+parts[turn].name+".jpg").c_str());
                parts[turn].leave(false);
                if(part+1==parts.size()*rounds) {
                    const float whole=mean(costs[moment][0]);
                    log<<"at "<<moments[moment]<<" s: "<<whole<<" ms";
                    for(size_t p=1;p<parts.size();p++) log<<", "<<parts[p].name<<' '<<whole-mean(costs[moment][p]);
                    log<<std::endl;
                    held=false;
                    return next(race) || report(race,log);
                }
            }
            return true;
        }
        if(count>settling) spans[moment].push_back(ms);
        if(count<settling+stretch) return true;
        log<<"at "<<moments[moment]<<" s, "<<race.me().car.at.s<<" m: "<<mean(spans[moment])<<" ms, FPS "<<1000/mean(spans[moment])<<", slowest "<<worst(spans[moment],1)<<std::endl;
        if(wi::profiler::IsEnabled() && census) census();
        if(wi::profiler::IsEnabled() || wi::arguments::HasArgument("stills")) runtime::capture(("pace-"+std::to_string(moment)+".jpg").c_str());
        last=Clock::now();
        return next(race) || report(race,log);
    }
    bool next(Race &race) {
        const bool brief=wi::arguments::HasArgument("brief");
        moment+=moment<0?1:cost && brief?6:cost || brief?3:1;
        if(moment>=int(std::size(moments))) return false;
        spans.resize(moment+1); costs.resize(moment+1);
        costs[moment].resize(parts.size());
        count=0;
        // Straight to one second before the moment. The last step is as long as it takes to be there at the same time in every run.
        const auto goal=race.lightsOut+moments[moment]-settling/60.f;
        while(race.clock<goal-1e-4f && race.phase!=Race::Done) race.simulate(std::min(.05f,float(goal-race.clock)));
        return true;
    }
    bool report(Race &race,std::ostream &log) {
        if(cost) {
            std::vector<float> sum(parts.size());
            int n=0;
            for(auto &m:costs) if(!m.empty() && !m[0].empty()) {n++; for(size_t p=0;p<parts.size();p++) sum[p]+=mean(m[p]);}
            log<<"on average "<<sum[0]/n<<" ms, without"<<std::endl;
            for(size_t p=1;p<parts.size();p++) log<<"  "<<parts[p].name<<": "<<(sum[0]-sum[p])/n<<" ms less"<<std::endl;
        } else {
            float sum=0,n=0;
            for(auto &v:spans) if(!v.empty()) {sum+=mean(v); n++;}
            sum/=n;
            log<<"race pace "<<sum<<" ms, FPS "<<1000/sum<<std::endl;
        }
        return finish(race);
    }
    bool finish(Race &race) {
        on=false; table.close();
        race.sound.save("pace-sound.wav");
        std::filesystem::remove("pace-sound.wav");
        return false;
    }
};
}
