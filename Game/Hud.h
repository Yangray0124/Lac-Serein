#pragma once
#include "Race.h"

namespace alpine {
// What the race draws over the picture: place, times, running order, map, rev counter, the menu and the results.
// There are no panels. Text stands on the scene, and where that is too bright a haze without borders dims it.
struct Hud {
    using Color=Canvas::Color;
    static constexpr Color white=Canvas::white,mint=Canvas::mint,amber=Canvas::amber,red=Canvas::red;
    static constexpr Color dim{.84f,.91f,.93f,.86f};
    // Seconds since the picture began to fade in or out, kept between frames.
    float shown=0,wash=0,hints=0;
    float dial=0;

    // Dark paint is lifted so that its mark stays visible on dark ground.
    static Color paint(int team) {
        const auto &p=Garage::liveries[team%Garage::teams].paint;
        const Color c{powf(p.x,.42f),powf(p.y,.42f),powf(p.z,.42f),1};
        return Brush::mix(c,{.75f,.80f,.84f,1},.45f*(1-ramp(.10f,.42f,.3f*c.x+.6f*c.y+.1f*c.z)));
    }
    static const char *suffix(int n) {return n==1?"ST":n==2?"ND":n==3?"RD":"TH";}
    static float toward(float now,float goal,float step) {return now+std::clamp(goal-now,-step,step);}
    void update(const Race &r,float dt) {
        bool drive=(r.phase==Race::Grid || r.phase==Race::Run) && !r.paused;
        // Everything leaves the picture just before the car crosses the last line.
        if(drive && r.phase==Race::Run && r.mode==Race::Duel && !r.watching) {
            const auto &d=r.me();
            if(Race::lapChoice[r.laps]*r.track.length()-d.progress(r.track.length())<d.car.speed*.3f) drive=false;
        }
        shown=toward(shown,drive?1.f:0.f,dt*(drive?3.f:7.f));
        wash=toward(wash,!r.paused && ((r.phase==Race::Menu && r.leaving<0) || (r.phase==Race::Done && r.board))?1.f:0.f,dt*3.5f);
        hints=toward(hints,drive && !r.watching && r.clock<9?1.f:0.f,dt*2);
        dial+=(std::clamp((r.phase==Race::Off || r.field.empty()?0.f:r.me().car.rpm-2000)/(Machine::limit-2000.f),0.f,1.f)-dial)*(1-expf(-22*dt));
    }
    // Text column on the left of the menu and of the results.
    static void column(const Brush &b,float t) {b.veil("fade",-12,-90,1192,Brush::H+180,.66f,t);}
    static void ribbon(const Brush &b,float x,float y,float w,Color c) {b.picture("ribbon",x,y,w,w/15,c);}

    void menu(const Brush &b,const Race &r) const {
        column(b,wash);
        Brush q=b;
        q.alpha=b.alpha*wash;
        const float x=96;
        const Map &land=Map::at(r.land);
        q.text(x,104,18,land.head,mint,Brush::Left,.10f,6);
        q.text(x-4,126,88,land.name,white,Brush::Left,.08f);
        ribbon(q,x,236,390,Brush::faded(white,.75f));
        float at=x+q.text(x,276,19,land.length,white)+26;
        at+=q.text(at,276,19,land.corners,white)+26;
        if(r.bestLap && r.land==Map::chosen) q.text(at,276,19,"BEST LAP  "+Race::stamp(r.bestLap),amber);
        const int rows=r.rows();
        static constexpr const char *names[]={"MODE","CAR","LAPS","RIVALS","","","CIRCUIT","WEATHER"};
        float y=rows>6?332.f:344.f;
        for(int k=0;k<rows;k++) {
            const int what=r.item(k),id=Race::touchRow+what;
            const bool on=k==r.row;
            if(what==Race::Start) {
                y+=16;
                if(on) q.picture("glow",x-70,y-40,440,144,Brush::faded(mint,.30f));
                q.round(on?"pill":"frame",x,y,300,62,on?mint:Brush::faded(white,.6f),13);
                q.icon("race",x+22,y+13,36,on?Canvas::ink:white);
                const bool stay=r.land==Map::chosen;
                q.text(x+74,y+17,25,"START",on?Canvas::ink:white,Brush::Left,.24f,1,on?0.f:.7f);
                q.key("ENTER",x+206,y+17,28,on?white:Brush::faded(white,.75f));
                if(!stay) q.text(x+326,y+21,17,"Loads the other circuit first, up to a minute.",dim);
                q.touch(x,y,300,62,id);
                y+=88;
                continue;
            }
            if(what==Race::Leave || what==Race::Tapes) {
                const bool runs=what==Race::Tapes;
                q.icon(runs?"film":"tour",x,y-1,30,on?mint:dim);
                const float w=q.text(x+44,y+3,21,runs?"REPLAYS":"BACK TO TOUR",on?mint:dim,Brush::Left,on?.2f:.05f);
                if(on) q.rule(x+44,y+30,w,2,mint);
                q.touch(x-10,y-10,260,46,id);
                y+=48;
                continue;
            }
            if(on) {
                q.picture("fade",x-24,y-15,620,54,Brush::faded(mint,.20f));
                q.rule(x-24,y-15,4,54,mint);
            }
            q.touch(x-24,y-15,640,54,id,-1);
            q.text(x,y+3,17,names[what],on?white:dim,Brush::Left,.08f,1.5f);
            const float left=x+146;
            if(what==Race::Land) q.choice(left,y-1,22,{Map::at(0).shout,Map::at(1).shout},r.land,on,id);
            if(what==Race::Sky) q.choice(left,y,20,r.skies,r.sky(),on,id);
            if(what==Race::Kind) q.choice(left,y-1,22,{Race::modes,Race::modes+3},r.mode,on,id);
            if(what==Race::Laps) q.choice(left,y-1,22,{"1","2","3","5"},r.laps,on,id);
            if(what==Race::Rivals) q.choice(left,y-1,22,{Race::levels,Race::levels+3},r.level,on,id);
            if(what==Race::Paint) {
                for(int c=0;c<Garage::teams;c++) {
                    const float cx=left+c*50.f;
                    q.round("pill",cx,y,38,24,paint(c),8);
                    if(c==r.team) q.round("frame",cx-5,y-5,48,34,on?mint:white,11);
                    q.touch(cx-6,y-10,50,46,id,c);
                }
                q.text(left+Garage::teams*50.f+14,y+1,19,Garage::liveries[r.team].name,on?mint:white,Brush::Left,.1f);
            }
            y+=60;
        }
        float h=x;
        h=q.hint(h,1006,{"UP","DOWN"},"SELECT");
        h=q.hint(h,1006,{"LEFT","RIGHT"},"CHANGE");
        h=q.hint(h,1006,{"ENTER"},"CONFIRM");
        q.hint(h,1006,{"ESC"},"MENU");
    }
    void results(const Brush &b,const Race &r) const {
        // One line in the corner while the car rolls out, then the table.
        const auto &d=r.me();
        char line[96];
        const float corner=ramp(2.3f,2.8f,r.after)*(1-wash);
        const std::string title=d.place==1?"VICTORY":"FINISHED";
        if(corner>0) {
            Brush q=b;
            q.alpha=b.alpha*corner;
            const float x=96-26*(1-ramp(2.3f,3.f,r.after));
            q.veil("haze",x-210,800,800,330,.42f,.6f);
            ribbon(q,x,900,300,Brush::faded(white,.85f));
            const float w=q.text(x-3,926,64,std::to_string(d.place),d.place==1?mint:white,Brush::Left,.2f);
            q.text(x+w+4,936,22,suffix(d.place),d.place==1?mint:white,Brush::Left,.2f);
            q.text(x+w+48,952,30,title,white,Brush::Left,.12f,2);
        }
        if(wash<=0) return;
        column(b,wash);
        Brush q=b;
        q.alpha=b.alpha*wash;
        const float x=96;
        q.text(x,104,18,"RACE RESULT",mint,Brush::Left,.10f,6);
        q.text(x-4,126,88,title,white,Brush::Left,.10f);
        ribbon(q,x,236,390,Brush::faded(white,.75f));
        q.text(x+430,292,15,"TIME",dim,Brush::Right,.05f,1.5f);
        q.text(x+590,292,15,"BEST LAP",dim,Brush::Right,.05f,1.5f);
        std::vector<const Race::Driver*> list(r.field.size());
        for(auto &o:r.field) if(o.place>0) list[o.place-1]=&o;
        float quick=1e9f;
        for(auto &o:r.field) if(o.best>0) quick=std::min(quick,o.best);
        float y=332;
        const Race::Driver *first=list.empty()?nullptr:list[0];
        for(auto *o:list) {
            if(!o) continue;
            if(o->human) {
                q.picture("fade",x-24,y-14,700,54,Brush::faded(mint,.24f));
                q.rule(x-24,y-14,4,54,mint);
            }
            snprintf(line,sizeof line,"%d",o->place);
            q.text(x+18,y-2,28,line,o->place==1?amber:white,Brush::Right,.2f);
            q.round("pill",x+40,y+1,8,24,paint(o->team),4);
            q.text(x+64,y+1,23,o->human?"YOU":Garage::liveries[o->team].name,white,Brush::Left,o->human?.22f:.06f);
            if(!o->finish) q.text(x+430,y+2,21,"ON TRACK",dim,Brush::Right);
            else if(o==first) q.text(x+430,y+1,23,Race::stamp(o->finish-r.lightsOut),white,Brush::Right,.08f);
            else {snprintf(line,sizeof line,"+%.3f",o->finish-first->finish); q.text(x+430,y+1,23,line,white,Brush::Right,.04f);}
            q.text(x+590,y+1,23,Race::stamp(o->best),o->best==quick?amber:dim,Brush::Right,.04f);
            y+=60;
        }
        y+=26;
        q.round("pill",x,y,276,58,mint,13);
        q.text(x+30,y+16,23,"CONTINUE",Canvas::ink,Brush::Left,.22f,0,0);
        q.key("ENTER",x+186,y+16,26);
        q.touch(x,y,276,58,Race::touchNext);
        q.round("frame",x+300,y,276,58,Brush::faded(white,.6f),13);
        q.text(x+326,y+17,22,"RACE AGAIN",white,Brush::Left,.12f);
        q.key("R",x+524,y+16,26);
        q.touch(x+300,y,276,58,Race::touchAgain);
        if(!r.rerun) return;
        q.round("frame",x+600,y,276,58,Brush::faded(white,.6f),13);
        q.text(x+626,y+17,22,"REPLAY",white,Brush::Left,.12f);
        q.key("V",x+824,y+16,26);
        q.touch(x+600,y,276,58,Race::touchTape);
    }
    void standing(const Brush &q,const Race &r) const {
        const auto &d=r.me();
        char line[96];
        const float x=52;
        q.veil("haze",-150,-150,820,r.mode==Race::Duel?380.f:420.f,.30f,.55f);
        if(r.mode==Race::Duel) {
            const float w=q.text(x-5,22,116,std::to_string(d.place),white,Brush::Left,.16f);
            q.text(x+w+2,42,27,suffix(d.place),mint,Brush::Left,.2f);
            snprintf(line,sizeof line,"/ %d",int(r.field.size()));
            q.text(x+w+4,88,25,line,dim);
            const float a=x+166;
            snprintf(line,sizeof line,"%d / %d",std::clamp(d.laps+1,1,Race::lapChoice[r.laps]),Race::lapChoice[r.laps]);
            q.text(a,44,15,"LAP",dim,Brush::Left,.05f,1.5f);
            q.text(a,66,32,line,white,Brush::Left,.1f);
            q.rule(a+88,48,1.5f,52,Brush::faded(white,.35f));
            q.text(a+110,44,15,"TIME",dim,Brush::Left,.05f,1.5f);
            q.text(a+110,66,32,r.phase==Race::Grid?"0:00.000":Race::stamp(r.clock-r.lightsOut),white,Brush::Left,.1f);
            if(d.best) {
                q.rule(a+262,48,1.5f,52,Brush::faded(white,.35f));
                q.text(a+284,44,15,"BEST LAP",dim,Brush::Left,.05f,1.5f);
                q.text(a+284,66,32,Race::stamp(d.best),amber,Brush::Left,.1f);
            }
            return;
        }
        const bool running=d.laps>=0;
        q.text(x,38,17,Race::modes[r.mode],mint,Brush::Left,.1f,3);
        q.text(x-3,58,70,running?Race::stamp(r.clock-d.began):"0:00.000",d.clean?white:amber,Brush::Left,.10f);
        if(r.mode==Race::Trial && running && !r.watching && r.bestLap && r.delta) {
            snprintf(line,sizeof line,"%+.2f",r.delta);
            q.text(x+286,74,38,line,r.delta>0?amber:mint,Brush::Left,.16f);
        }
        const float best=r.mode==Race::Trial && !r.watching?r.bestLap:d.best;
        float a=x;
        for(auto [name,value,tone]:{std::tuple{"LAST LAP",d.last,white},std::tuple{"BEST LAP",best,amber}}) {
            if(!(value>0)) continue;
            a+=q.text(a,152,15,name,dim,Brush::Left,.05f,1.5f)+10;
            a+=q.text(a,145,24,Race::stamp(value),tone,Brush::Left,.08f)+30;
        }
    }
    void order(const Brush &q,const Race &r) const {
        const auto &d=r.me();
        char line[64];
        std::vector<const Race::Driver*> list(r.field.size());
        for(auto &o:r.field) if(o.place>0) list[o.place-1]=&o;
        q.veil("haze",-130,120,580,380,.42f,.66f);
        float y=196;
        const float x=52;
        for(auto *o:list) {
            if(!o) continue;
            if(o->human) {
                q.picture("fade",x-12,y-7,330,34,Brush::faded(mint,.42f));
                q.rule(x-12,y-7,3,34,mint);
            }
            snprintf(line,sizeof line,"%d",o->place);
            q.text(x+16,y,19,line,white,Brush::Right,.12f);
            q.round("pill",x+28,y,6,20,paint(o->team),3);
            q.text(x+46,y,19,o->human?"YOU":Garage::liveries[o->team].name,white,Brush::Left,o->human?.22f:.04f);
            if(o!=&d) {
                const float gap=(o->progress(r.track.length())-d.progress(r.track.length()))/std::max(20.f,.5f*(d.car.speed+o->car.speed));
                if(fabsf(gap)<200) {snprintf(line,sizeof line,"%+.1f",-gap); q.text(x+238,y,19,line,Brush::faded(white,.9f),Brush::Right,.04f);}
            }
            y+=36;
        }
    }
    void plan(const Brush &q,const Race &r) const {
        const float size=310,x=q.W-size-40,y=-14;
        q.veil("haze",x-90,y-60,size+180,size+90,.26f,.40f);
        wi::image::Params p(x*q.u,y*q.u,size*q.u,size*q.u,Color{1,1,1,q.alpha});
        p.blendFlag=wi::enums::BLENDMODE_ALPHA;
        wi::image::Draw(&q.art.map.GetTexture(),p,q.cmd);
        auto dot=[&](const Machine &c,float s,Color tone) {
            const float px=x+float((c.x-r.track.west)/r.track.span)*size,py=y+(1-float((c.z-r.track.south)/r.track.span))*size;
            q.picture("dot",px-s-1.8f,py-s-1.8f,2*s+3.6f,2*s+3.6f,{0,.05f,.08f,.95f});
            q.picture("dot",px-s,py-s,2*s,2*s,tone);
            return std::pair{px,py};
        };
        for(size_t k=r.field.size();k-->0;) if(int(k)!=r.seat) dot(r.field[k].car,4.6f,paint(r.field[k].team));
        const auto &c=r.me().car;
        const float px=x+float((c.x-r.track.west)/r.track.span)*size,py=y+(1-float((c.z-r.track.south)/r.track.span))*size;
        q.picture("glow",px-26,py-26,52,52,Brush::faded(mint,.75f));
        dot(c,7,mint);
    }
    void speed(const Brush &q,const Race &r) const {
        const auto &c=r.me().car;
        const float cx=q.W-196,cy=Brush::H-176,R=150;
        q.picture("glow",cx-250,cy-250,500,500,{.01f,.035f,.05f,.62f});
        q.picture("dial",cx-170,cy-170,340,340,white);
        // Forty-two marks over 252 degrees. The last ones ask for the next gear.
        constexpr int n=42;
        const bool full=dial>.955f;
        for(int k=0;k<n;k++) {
            const float t=(k+.5f)/n,a=(-126+252*t)*.0174533f,lit=std::clamp(dial*n-k,0.f,1.f);
            const Color hot=t<.62f?Brush::mix(white,mint,t/.62f):t<.84f?amber:red;
            const Color tone=full?red:hot;
            const float mx=cx+137*sinf(a),my=cy-137*cosf(a);
            if(lit>0) q.picture("mark",mx-6,my-12,12,24,Brush::faded(tone,lit),a);
        }
        (void)R;
        q.text(cx,cy-60,92,std::to_string(int(hypotf(c.speed,c.slide)*3.6f+.5f)),white,Brush::Middle,.12f);
        q.text(cx,cy+34,17,"KM/H",dim,Brush::Middle,.08f,2);
        q.text(cx,cy+66,64,c.speed<-.5f?"R":c.held?"N":std::to_string(c.gear),full?red:mint,Brush::Middle,.2f);
        // Brake to the left of the gear, throttle to the right.
        for(int side:{0,1}) {
            const float v=side?c.throttle:c.brake,w=62,y=cy+104,x=side?cx+38:cx-38-w;
            q.rule(x,y,w,4,Brush::faded(white,.20f));
            if(v>.02f) q.rule(side?x:x+w*(1-v),y,w*v,4,side?mint:red);
        }
    }
    void messages(const Brush &q,const Race &r) const {
        if(r.message>0 && r.noteAge>0) {
            Brush m=q;
            m.alpha=q.alpha*std::min(1.f,r.noteAge/.18f)*std::min(1.f,r.message/.4f);
            if(r.note=="GO") {
                const float grow=1+.25f*ramp(0,1.2f,r.noteAge);
                m.text(q.W/2,250-60*grow,130,"GO",r.noteColor,Brush::Middle,.3f,6,.75f,grow);
            } else {
                const float y=132,w=m.width(r.note,31,.12f,1);
                m.text(q.W/2,y,31,r.note,r.noteColor,Brush::Middle,.12f,1);
                m.picture("fade",q.W/2+w/2+18,y+18,150,2,Brush::faded(white,.7f));
                m.picture("fade",q.W/2-w/2-168,y+18,150,2,Brush::faded(white,.7f),0,true);
            }
        }
        if(r.wrong>1) q.text(q.W/2,204,50,"WRONG WAY",red,Brush::Middle,.25f,3);
        if(r.phase==Race::Grid && r.clock>2.4f) {
            const int lit=std::clamp(int(r.clock-2.4f)+1,0,5);
            for(int k=0;k<5;k++) {
                const float x=q.W/2+(k-2)*74.f,y=150;
                if(k<lit) q.picture("glow",x-66,y-66,132,132,Brush::faded(red,.85f));
                q.picture("dot",x-25,y-25,50,50,k<lit?Color{1,.20f,.12f,1}:Color{.03f,.05f,.06f,.55f});
                q.picture("ring",x-29,y-29,58,58,Brush::faded(white,k<lit?.95f:.55f));
            }
        }
    }
    void help(const Brush &b) const {
        Brush q=b;
        q.alpha=b.alpha*hints;
        if(q.alpha<=.01f) return;
        const float y=1006;
        q.veil("haze",b.W/2-650,y-60,1300,146,.25f,.5f);
        float x=b.W/2-530;
        x=q.hint(x,y,{"W","A","S","D"},"DRIVE");
        x=q.hint(x,y,{"SPACE"},"DRIFT");
        x=q.hint(x,y,{"C"},"CAMERA");
        x=q.hint(x,y,{"V"},"LOOK BACK");
        x=q.hint(x,y,{"R"},"BACK TO TRACK");
        q.hint(x,y,{"ESC"},"MENU");
    }
    // Pictures a second, above the map. It turns yellow and red when the movement begins to stutter.
    static void rate(const Brush &b,int pictures) {
        if(pictures<=0) return;
        const float x=b.W-44,y=17;
        const float w=b.text(x,y+5,14,"FPS",Brush::faded(white,.72f),Brush::Right,.10f,1);
        b.text(x-w-7,y,22,std::to_string(pictures),pictures<30?red:pictures<45?amber:white,Brush::Right,.18f);
    }
    // Has the large letters made before the race, which would stop for a moment at each new one.
    static void warm(const Brush &b) {
        for(auto [size,letters]:{std::pair{130.f,"GO"},std::pair{116.f,"123456"},std::pair{92.f,"0123456789"},std::pair{70.f,"0123456789:."},std::pair{64.f,"123456789RN"},std::pair{50.f,"WRONG WAY"}}) b.width(letters,size);
    }
    void draw(const Brush &b,const Race &r) const {
        if(r.phase==Race::Off || r.paused) return;
        if(r.card>0 || r.dim>0) {
            Brush q=b;
            q.alpha=1;
            scene(q,r);
            poster(q,r.land,r.card,r.summary(),r.waiting || r.land!=Map::chosen?"LOADING":"");
            if(r.dim>0) q.rule(-1,-1,q.W+2,Brush::H+2,Brush::faded({0,0,0,1},r.dim));
            return;
        }
        scene(b,r);
    }
    // The picture of a circuit or the cover fills the screen. The name of a circuit stands in the lower left corner, the title of the cover
    // in the middle of the foot, so another shape of screen loses the other edges.
    static void poster(const Brush &b,int land,float strength,const std::string &line,const std::string &below) {
        if(strength<=0) return;
        const auto &picture=b.art.posters[land];
        b.rule(-1,-1,b.W+2,Brush::H+2,{.024f,.039f,.047f,strength});
        if(picture.IsValid()) {
            const float w=std::max(b.W,Brush::H*16/9),h=w*9/16;
            wi::image::Params p((land==Map::Places?(b.W-w)/2:0)*b.u,(Brush::H-h)*b.u,w*b.u,h*b.u,{1,1,1,strength});
            p.blendFlag=wi::enums::BLENDMODE_ALPHA;
            wi::image::Draw(&picture.GetTexture(),p,b.cmd);
        }
        if(land==Map::Places) return;
        b.text(b.W-96,930,30,line,Brush::faded(white,strength),Brush::Right,.1f,1);
        b.text(b.W-96,982,30,below,Brush::faded(mint,strength),Brush::Right,.1f,3);
    }
    void scene(const Brush &b,const Race &r) const {
        if(r.phase==Race::Menu) {warm(b); menu(b,r); return;}
        if(r.phase==Race::Done) results(b,r);
        if(shown<=0 || r.shown==2) return;
        Brush q=b;
        q.alpha=b.alpha*shown;
        standing(q,r);
        speed(q,r);
        messages(q,r);
        if(r.shown==1) return;
        if(r.mode==Race::Duel) order(q,r);
        plan(q,r);
        help(q);
    }
};
}
