#pragma once
#include "Race.h"
#include "Mood.h"
#include <array>
#include <filesystem>
#include <functional>

namespace alpine {
// Drives the game without anybody at the keys and photographs it.
//   racetest          one race of a lap, seen from every camera
//   racetest trial    time trial: two laps, ghost, reset, pause, saved record and every mood
//   racetest drift    keys only: drifts through three bends, flames, sparks, a night start, and the numbers of every drift
//   racetest car      the parked car from close by, in the sun, at dusk and in the rain
//   racetest night    a start in the dark from every camera, the lamps of the cars from close by, and the switch for them
//   racetest land     keys only: a touch of the wheel, across the meadow and back, into the wood, a shortcut and the lake
//   racetest dust     what the tyres lift: from the road, the shoulder and the meadow, and behind rivals. With storm: the spray
//   racetest garage   the garage from several sides, the door and the way of the camera to the grid
// "quick" ends the race after the first bends. Stretches between two pictures run faster than real time.
struct RaceTest {
    struct Step { std::string name; std::function<void()> prepare; float until=0; int hold=8; };
    bool on=false;
    std::vector<Step> steps;
    size_t next=0;
    int waited=-1,frames=0;
    float worst=0;
    std::function<void(float)> drive;
    std::string tape="race-sound.wav";

    void start(Race &race,wi::scene::Scene &s,runtime::Input &input,std::ostream &log,Moods &moods,std::function<void(size_t)> mood) {
        race.automatic=true; race.muted=false;
        race.sound.record();
        race.records="records-test.bin";
        race.bestLap=0; race.bestAt.clear(); race.ghost.clear();
        race.laps=0;
        if(wi::arguments::HasArgument("land")) {tape="land-sound.wav"; land(race,s,input,log); return;}
        if(wi::arguments::HasArgument("dust")) {tape="dust-sound.wav"; dust(race,s); return;}
        if(wi::arguments::HasArgument("drift")) {tape="drift-sound.wav"; drift(race,s,input,log,moods,mood); return;}
        if(wi::arguments::HasArgument("car")) {tape="car-sound.wav"; portrait(race,s,moods,mood); return;}
        if(wi::arguments::HasArgument("night")) {tape="night-sound.wav"; night(race,s,input,log); return;}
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
        tape="trial-sound.wav";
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
            for(int k=0;k<20;k++) {race.controls(input,.02f); race.me().car.steer=race.keys.steer(race.me().car,race.turning,.02f);}
            log<<"keys W and A: throttle "<<race.me().car.throttle<<", brake "<<race.me().car.brake<<", wheel "<<race.keys.held<<std::endl;
            input.keys['W']=input.keys['A']=false;
        },-20.f-11*moods.list.size(),4});
    }
    void drift(Race &race,wi::scene::Scene &s,runtime::Input &input,std::ostream &log,Moods &moods,std::function<void(size_t)> mood) {
        race.automatic=false;
        race.mode=Race::Free; race.view=Race::Chase;
        race.begin(s);
        // Bend from a to b, speed at its start and the moment on the clock.
        struct Bend { float when,a,b,v; };
        drive=[&race,&input,&log,bend=-1,key=0,done=false,since=0.f,before=0.f,peak=0.f,wide=0.f,held=0.f](float t) mutable {
            static constexpr Bend lake[]={{0,2658,2784,33},{8,3080,3260,42},{17,7350,7528,37},{26,293,900,0},{35,9560,9900,80}},
                pass[]={{0,1988,2090,28},{8,2357,2454,27},{17,3609,3720,19},{26,293,620,0},{35,180,560,70}};
            const auto &bends=Map::alps()?lake:pass;
            for(int k:{int('W'),int('S'),VK_LEFT,VK_RIGHT,VK_SPACE}) input.keys[k]=false;
            auto &c=race.me().car;
            const auto &track=race.track;
            auto end=[&] {if(bend>=0 && bend<3) log<<"drift "<<bend<<": space for "<<held<<" s, at most "<<peak*57.3f<<" degrees and "<<wide<<" m from the middle, now "<<hypotf(c.speed,c.slide)*3.6f<<" km/h"<<(done && !c.wild && wide<9?"":", FAILED")<<std::endl;};
            for(int k=bend+1;k<int(std::size(bends));k++) if(t>=bends[k].when) {
                end();
                bend=k; done=false; peak=wide=held=0; key=0; since=0;
                const auto &b=bends[k];
                const float sign=track.value(track.bend,(b.a+b.b)/2)>0?1.f:-1.f;
                c.put(track,k==3?track.start-7:b.a-22-b.v*1.1f,k<3?-sign*1.5f:-2,b.v);
                race.keys={}; race.yaw=race.behind=c.yaw;
            }
            const auto &b=bends[bend];
            const float v=hypotf(c.speed,c.slide),dt=t-before;
            before=t; since+=dt;
            input.keys['W']=bend>2 || v<=b.v+1;
            if(bend>2) return;
            const float sign=track.value(track.bend,(b.a+b.b)/2)>0?1.f:-1.f,s=c.at.s;
            // Both keys until the nose points out of the bend, then only touches.
            const float out=wrapAngle(c.yaw-track.heading(b.b+12))*sign;
            const bool space=!done && s>b.a-12;
            if(space && out>-.03f) done=true;
            int want=0;
            if(space) want=1;
            else if(done) {const float e=wrapAngle(c.yaw-track.heading(s+v*.45f))*sign-(sign-c.at.side)*sign*.012f; want=fabsf(e)<.05f?0:e>0?-1:1;}
            else {const auto q=track.place(s+6+.55f*v,0); const float miss=wrapAngle(atan2f(float(q.x-c.x),float(q.z-c.z))-c.yaw)*sign; want=fabsf(miss)<.03f?0:miss>0?1:-1;}
            if(want!=key && since>.06f) {key=want; since=0;}
            if(key) input.keys[key*sign>0?VK_RIGHT:VK_LEFT]=true;
            input.keys[VK_SPACE]=space;
            held+=space?dt:0;
            peak=std::max(peak,fabsf(atan2f(c.slide,std::max(c.speed,1.f)))); wide=std::max(wide,fabsf(c.at.side));
        };
        auto view=[&race](Race::View v) {return [&race,v] {race.view=v;};};
        auto burn=[&race](float power) {race.fx.ignite(race.fx.burns[0],power); race.fx.burns[0].hold=.4f;};
        steps.push_back({"drift-in",view(Race::Chase),2.75f,2});
        steps.push_back({"drift-mid",view(Race::Chase),3.3f,2});
        steps.push_back({"drift-out",[burn] {burn(.9f);},3.9f,4});
        steps.push_back({"drift-behind",[&input] {input.keys['V']=true;},5.0f,14});
        steps.push_back({"drift-far",[&race,&input] {input.keys['V']=false; race.view=Race::Far_;},10.3f,14});
        steps.push_back({"drift-far2",view(Race::Far_),11.4f,2});
        steps.push_back({"drift-side",view(Race::Trackside),12.0f,14});
        steps.push_back({"drift-helmet",view(Race::Helmet),19.1f,14});
        steps.push_back({"drift-roll",view(Race::Roll),19.9f,14});
        steps.push_back({"drift-night",[&race,mood,n=moods.list.size()] {race.view=Race::Chase; mood(n-1);},23.5f,2});
        steps.push_back({"drift-launch",[] {},26.9f,2});
        steps.push_back({"drift-flame",[burn] {burn(1);},28.2f,4});
        steps.push_back({"drift-fast",[mood] {mood(0);},36.4f,14});
        steps.push_back({"drift-sparks",[&race,burn] {race.fx.scratch=.5f; burn(.8f);},37.4f,8});
        steps.push_back({"drift-marks",[&race,&input] {input.keys['V']=false; race.view=Race::Far_;},38.3f,14});
    }
    // The word night on the command line has already chosen the weather.
    void night(Race &race,wi::scene::Scene &s,runtime::Input &input,std::ostream &log) {
        race.mode=Race::Duel;
        race.begin(s);
        auto view=[&race](Race::View v) {return [&race,v] {race.view=v; race.still={};};};
        auto from=[&race](Race::Still at) {return [&race,at] {race.still=at;};};
        steps.push_back({"night-grid",from({{3.4f,1.2f,6.5f},{-.6f,.4f,-1.5f},48}),1.2f,60});
        steps.push_back({"night-front",from({{1.5f,.85f,4.6f},{.1f,.42f,1.2f},38}),1.6f,30});
        steps.push_back({"night-tail",from({{-1.5f,1.0f,-4.4f},{0,.5f,-1.5f},42}),2.0f,30});
        steps.push_back({"night-start",view(Race::Chase),7.5f,14});
        steps.push_back({"night-chase",view(Race::Chase),14,14});
        steps.push_back({"night-far",view(Race::Far_),18,14});
        steps.push_back({"night-helmet",view(Race::Helmet),23,14});
        steps.push_back({"night-roll",view(Race::Roll),27,14});
        steps.push_back({"night-side",view(Race::Trackside),32,14});
        steps.push_back({"night-back",[&race,&input] {race.view=Race::Chase; input.keys['V']=true;},36,14});
        steps.push_back({"night-off",[&race,&input,&log] {
            input.keys['V']=false;
            const bool before=race.lit();
            input.taps['H']=true;
            log<<"headlights by themselves "<<(before?"on":"off, FAILED")<<std::endl;
        },40,14});
        steps.push_back({"night-on",[&race,&input,&log] {
            log<<"headlights after the key H "<<(race.lit()?"on, FAILED":"off")<<std::endl;
            input.taps['H']=true;
        },44,14});
        steps.push_back({"night-gallery",[&race,&log] {
            log<<"headlights after the key H again "<<(race.lit()?"on":"off, FAILED")<<std::endl;
            race.me().car.put(race.track,3900,-2,40);
        },46,14});
        steps.push_back({"night-lake",[&race] {race.me().car.put(race.track,6300,-2,40);},48,14});
        steps.push_back({"night-shop",[&race] {race.me().car.put(race.track,Map::alps()?8900:3120,-2,40);},50,14});
    }
    void dust(Race &race,wi::scene::Scene &s) {
        race.mode=Race::Duel; race.automatic=true; race.view=Race::Chase;
        race.begin(s);
        auto view=[&race](Race::View v) {return [&race,v] {race.view=v; race.still={};};};
        // Close to the rear wheel, from the side and from the front. The camera rides along.
        const Race::Still wheel{{2.6f,.55f,-4.2f},{.2f,.30f,-1.6f},52},side{{5.2f,.9f,-3.5f},{0,.35f,-3.6f},58},nose{{2.4f,.75f,5.6f},{-.2f,.35f,-1.5f},55};
        auto at=[&race](float s_,float side_,float v,bool wild,Race::Still from) {
            return [&race,s_,side_,v,wild,from] {
                auto &c=race.me().car;
                c.put(race.track,s_,side_,v);
                c.wild=wild;
                if(wild) c.y=race.track.ground(float(c.x),float(c.z));
                race.still=from; race.view=Race::Chase; race.behind=race.yaw=c.yaw;
            };
        };
        const float straight=Map::alps()?7600.f:300.f,bend=Map::alps()?4700.f:2450.f,grass=Map::alps()?7540.f:700.f;
        steps.push_back({"dust-start",view(Race::Chase),8.2f,2});
        steps.push_back({"dust-rivals",view(Race::Chase),11,2});
        steps.push_back({"dust-road",view(Race::Far_),17,8});
        // Close behind the car that runs next in front.
        steps.push_back({"dust-ahead",[&race] {
            const Machine *next=nullptr;
            auto &c=race.me().car;
            for(auto &o:race.field) if(&o.car!=&c && (!next || race.track.since(o.car.at.s)<race.track.since(next->at.s))) next=&o.car;
            c.put(race.track,next->at.s-13,next->at.side+1.2f,next->speed);
            race.still={}; race.view=Race::Chase; race.behind=race.yaw=c.yaw;
        },18,40});
        steps.push_back({"dust-wheel",at(straight,1.0f,48,false,wheel),19,26});
        steps.push_back({"dust-side",at(straight,1.0f,48,false,side),20,26});
        steps.push_back({"dust-nose",at(straight,1.0f,48,false,nose),21,26});
        steps.push_back({"dust-edge",at(straight,4.9f-Track::slim,45,false,wheel),22,16});
        steps.push_back({"dust-meadow",at(grass,-13,24,true,wheel),23,24});
        steps.push_back({"dust-meadow-side",at(grass,-13,24,true,side),24,24});
        steps.push_back({"dust-chase",at(bend,2.2f,38,false,{}),26,46});
        steps.push_back({"dust-chase-meadow",at(grass,-12,26,true,{}),28,34});
        if(!Map::alps()) {
            steps.push_back({"dust-slabs",at(240,-10,24,true,wheel),30,24});
            steps.push_back({"dust-kerb",at(240,5.9f,24,false,nose),31,24});
        }
    }
    void portrait(Race &race,wi::scene::Scene &s,Moods &moods,std::function<void(size_t)> mood) {
        race.automatic=false; race.shown=2;
        race.mode=Race::Free; race.view=Race::Chase;
        race.begin(s);
        drive=[&race,placed=false](float) mutable {
            if(!placed) {placed=true; race.me().car.put(race.track,88,-2,0);}
        };
        // Across, up and along from the middle of the car, then the point to look at.
        struct View { const char *name; Race::Still at; };
        static constexpr View views[]={
            {"front",{{2.5f,1.05f,4.1f},{.1f,.42f,.7f},40}}, {"side",{{4.3f,.95f,.2f},{0,.45f,.1f},52}}, {"rear",{{-2.3f,1.15f,-4.1f},{-.1f,.45f,-.8f},42}},
            {"nose",{{1.1f,.85f,3.3f},{.15f,.30f,2.2f},42}}, {"cockpit",{{.95f,1.30f,1.0f},{0,.62f,.1f},42}}, {"pod",{{1.9f,.80f,.5f},{.45f,.42f,-.35f},42}},
            {"tyre",{{-1.75f,.55f,2.1f},{-.72f,.36f,1.68f},42}}, {"wheel",{{1.95f,.62f,-2.4f},{.72f,.36f,-1.68f},42}}, {"wing",{{.8f,1.15f,-3.5f},{0,.68f,-2.2f},42}},
            {"pipe",{{.42f,.72f,-2.95f},{0,.50f,-2.0f},42}}, {"top",{{.5f,3.6f,-.9f},{0,.2f,.15f},50}},
            // Where the tyres meet the road and their shadows begin, on the side away from the sun.
            {"foot",{{-2.7f,.62f,-3.1f},{-.95f,.10f,-1.68f},30}}, {"step",{{-2.7f,.62f,3.1f},{-.95f,.10f,1.68f},30}}};
        float t=3;
        for(auto &v:views) steps.push_back({std::string("car-")+v.name,[&race,at=v.at] {race.still=at;},t+=.2f,40});
        // Brakes after a long stop.
        steps.push_back({"car-hot",[&race] {race.still={{-1.5f,.50f,2.6f},{-.76f,.36f,1.68f},30}; race.me().car.heat=1;},t+=.2f,40});
        for(size_t k=1;k<moods.list.size();k++) steps.push_back({"car-"+moods.list[k].name,[&race,mood,k] {race.still=views[k%2?0:2].at; mood(k);},t+=.2f,110});
        for(size_t k=1;k<moods.list.size();k++) steps.push_back({"foot-"+moods.list[k].name,[&race,mood,k] {race.still=views[std::size(views)-2].at; mood(k);},t+=.2f,110});
    }
    void land(Race &race,wi::scene::Scene &s,runtime::Input &input,std::ostream &log) {
        race.automatic=false;
        race.mode=Race::Free; race.view=Race::Chase;
        race.begin(s);
        auto put=[&race](float s,float side,float v) {race.me().car.put(race.track,s,side,v); race.keys={}; race.yaw=race.behind=race.me().car.yaw;};
        // On the pass the level ground lies along the village street and at the top.
        put(Map::alps()?3340.f:30.f,-2,28);
        drive=[&race,&input,&log,put,said=0,moved=false,key=0,since=0.f,before=0.f,nose=0.f](float t) mutable {
            // The second half begins beside a wood.
            if(t>12.4f && !moved) {moved=true; put(Map::alps()?6345.f:2900.f,0,26);}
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
        if(Map::alps()) steps.push_back({"land-deck",[&race,put,tell,&log] {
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
    // Moments of the garage in seconds. Pictures with a place are taken from there: right, up, towards the door, and what to look at.
    struct Look { float when; const char *name; std::array<float,6> from{}; float turn=-1; int key=0; };
    bool garage(Race &race,runtime::Input &input,std::ostream &log) {
        static constexpr float go=5.2f;
        static const std::vector<Look> looks={{.6f,"garage-menu",{},2.45f},{.9f,"garage-tail",{},5.2f},{1.0f,nullptr,{},-1,VK_RIGHT},{1.9f,"garage-other",{},3.6f},{2.0f,nullptr,{},-1,VK_LEFT},
            {2.3f,"garage-bench",{1.0f,1.6f,-7.2f,7,1.3f,-2.5f}},{2.6f,"garage-wall",{-3.2f,1.5f,-1.5f,7.2f,1.7f,3.5f}},{2.9f,"garage-left",{4.6f,1.6f,-6.8f,-5,1,4}},{3.2f,"garage-roof",{-5.5f,1.1f,7.0f,2,3.6f,-4}},
            {3.5f,"garage-back",{5.6f,1.8f,7.4f,-1,.8f,-3}},{3.8f,"garage-near",{-1.2f,.75f,1.9f,1.35f,.45f,-.9f},2.6f},{4.1f,"garage-floor",{-2.2f,.45f,-4.6f,1.35f,.35f,-.9f},3.9f},
            {go,nullptr,{},2.45f,VK_RETURN},{go+.20f,"garage-card-0"},{go+1.2f,"garage-card-1"},{go+2.2f,"garage-card-2"},{go+2.9f,"garage-grid-0"},{go+5.2f,"garage-grid-1"}};
        static uint64_t born=GetTickCount64();
        static int held=-1;
        if(next>=looks.size()) {log<<"garage: phase "<<race.phase<<", hall "<<(race.hall.shown?"still there":"gone")<<std::endl; on=false; race.sound.save("garage-sound.wav"); return false;}
        const auto &l=looks[next];
        if((GetTickCount64()-born)/1000.f<l.when) return true;
        // A new place needs a few pictures until the antialiasing has settled. The clock waits meanwhile.
        if(held<0) {
            held=0;
            if(l.turn>=0) race.hall.turn=l.turn;
            const auto &f=l.from;
            if(f[1]>0) race.outside={race.hall.at(f[0],f[1],f[2]),race.hall.at(f[3],f[4],f[5]),62}; else race.outside={};
            if(l.key) input.taps[l.key]=true;
        }
        const int rest=!l.name?0:l.when<go?24:0;
        if(++held<=rest) {born+=16; return true;}
        if(l.name) {
            runtime::capture((std::string(l.name)+".jpg").c_str());
            log<<l.name<<" at "<<l.when<<" s, phase "<<race.phase<<", leaving "<<race.leaving<<", card "<<race.card<<std::endl;
        }
        held=-1; next++;
        return true;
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
            race.sound.save(tape);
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
