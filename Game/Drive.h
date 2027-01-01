#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <functional>
#include <stdexcept>
#include <vector>

// Driving without any drawing: the circuit as the cars see it, the car itself and the computer drivers.
namespace alpine {
inline float ramp(float a,float b,float v) {
    const float t=std::clamp((v-a)/(b-a),0.f,1.f);
    return t*t*(3-2*t);
}
inline float wrapAngle(float a) {
    while(a>3.14159265f) a-=6.2831853f;
    while(a<-3.14159265f) a+=6.2831853f;
    return a;
}

// Everything a car can run into, seen from above: the distance to the nearest wall on a grid of quarter metres, and trunks.
struct Solids {
    static constexpr float cell=.25f,reach=.7f,plot=16;
    static constexpr int side=32,across=640,plots=320;
    struct Post { float x,z,r; };
    using Tile=std::array<uint8_t,side*side>;
    std::vector<int> table=std::vector<int>(size_t(across)*across,-1);
    std::vector<Tile> tiles;
    std::vector<std::vector<Post>> trunks=std::vector<std::vector<Post>>(size_t(plots)*plots);
    // A tree trunk, kept as it is.
    void post(float x,float z,float r) {
        const float out=r+reach;
        for(int j=int(floorf((z-out)/plot));j<=int(floorf((z+out)/plot));j++) for(int i=int(floorf((x-out)/plot));i<=int(floorf((x+out)/plot));i++) {
            const int a=i+plots/2,b=j+plots/2;
            if(a>=0 && b>=0 && a<plots && b<plots) trunks[size_t(b)*plots+a].push_back({x,z,r});
        }
    }
    // One point of a wall. Points closer together than a cell make it tight.
    void add(float x,float z,float r) {
        const float out=r+reach;
        auto low=[&](float v) {return int(floorf((v-out)/cell));};
        for(int j=low(z);j<=low(z)+int(2*out/cell)+1;j++) for(int i=low(x);i<=low(x)+int(2*out/cell)+1;i++) {
            const int a=i+across*side/2,b=j+across*side/2;
            if(a<0 || b<0 || a>=across*side || b>=across*side) continue;
            const float d=hypotf(i*cell-x,j*cell-z)-r;
            if(d>=reach) continue;
            int &t=table[size_t(b/side)*across+a/side];
            if(t<0) {t=int(tiles.size()); tiles.emplace_back(); tiles.back().fill(255);}
            auto &v=tiles[t][size_t(b%side)*side+a%side];
            v=std::min(v,uint8_t((std::max(d,-.3f)+.3f)*255));
        }
    }
    float at(double x,double z) const {
        const float u=float(x)/cell+across*side/2,w=float(z)/cell+across*side/2;
        const int i=int(floorf(u)),j=int(floorf(w));
        if(i<0 || j<0 || i+1>=across*side || j+1>=across*side) return reach;
        auto get=[&](int a,int b) {const int t=table[size_t(b/side)*across+a/side]; return t<0?255.f:float(tiles[t][size_t(b%side)*side+a%side]);};
        const float f=u-i,g=w-j;
        float near_=reach;
        const int a=int(floorf(float(x)/plot))+plots/2,b=int(floorf(float(z)/plot))+plots/2;
        if(a>=0 && b>=0 && a<plots && b<plots) for(auto &p:trunks[size_t(b)*plots+a]) near_=std::min(near_,hypotf(float(x)-p.x,float(z)-p.z)-p.r);
        return std::min(near_,((get(i,j)*(1-f)+get(i+1,j)*f)*(1-g)+(get(i,j+1)*(1-f)+get(i+1,j+1)*f)*g)/255-.3f);
    }
};

// Height of what was built to stand on beside the road: viewing decks, yards and car parks.
struct Floors {
    static constexpr float cell=.5f,none=-1e6f;
    static constexpr int side=32,across=320;
    using Tile=std::array<float,side*side>;
    std::vector<int> table=std::vector<int>(size_t(across)*across,-1);
    std::vector<Tile> tiles;
    float get(int i,int j) const {
        const int a=i+across*side/2,b=j+across*side/2;
        if(a<0 || b<0 || a>=across*side || b>=across*side) return none;
        const int t=table[size_t(b/side)*across+a/side];
        return t<0?none:tiles[t][size_t(b%side)*side+a%side];
    }
    void raise(int i,int j,float y) {
        const int a=i+across*side/2,b=j+across*side/2;
        if(a<0 || b<0 || a>=across*side || b>=across*side) return;
        int &t=table[size_t(b/side)*across+a/side];
        if(t<0) {t=int(tiles.size()); tiles.emplace_back(); tiles.back().fill(none);}
        auto &v=tiles[t][size_t(b%side)*side+a%side];
        v=std::max(v,y);
    }
    float at(float x,float z) const {
        const float u=x/cell,w=z/cell;
        const int i=int(floorf(u)),j=int(floorf(w));
        const float a=get(i,j),b=get(i+1,j),c=get(i,j+1),d=get(i+1,j+1),f=u-i,g=w-j;
        if(std::min({a,b,c,d})>none) return (a*(1-f)+b*f)*(1-g)+(c*(1-f)+d*f)*g;
        return f<.5f?(g<.5f?a:c):(g<.5f?b:d);
    }
};

struct Track {
    using P=DirectX::XMFLOAT3;
    struct Corner { float from,apex,to,way,radius,angle; };
    // Place on the circuit: index, metres along the lap, metres right of the centre, direction of the road and its gradient.
    struct Spot { int i=0; float s=0,side=0,yaw=0,grade=0,level=0; };
    // Where the asphalt and the shoulder end, in metres from the middle. slim is what a narrower road lacks on each side.
    static inline float slim=0, asphalt=6.05f, verge=6.85f;
    static void narrow(float by) {slim=by; asphalt=6.05f-by; verge=6.85f-by;}
    std::vector<P> line,right;
    std::vector<float> arc;
    // Racing line, its speed and curvature, and how far a car body may reach to the left and to the right.
    std::vector<float> ideal,pace,bend,low,high;
    std::vector<Corner> corners;
    // One bit for a kerb on the left, two for one on the right.
    std::vector<unsigned char> kerbs;
    float start=0,split[2]{},west=0,south=0,span=1;
    std::function<float(float,float)> ground;
    // What stands at the height of the road, and what stands on the land. They differ on bridges and above tunnels.
    Solids rails,rest;
    Floors floors;
    // Where a wheel that comes from height y stands: on the land, or on a floor it can roll onto.
    float stand(double x,double z,float y) const {
        const float land=ground(float(x),float(z)),floor_=floors.at(float(x),float(z));
        return floor_<y+.3f?std::max(land,floor_):land;
    }

    int count() const {return int(line.size());}
    float length() const {return arc.back();}
    int wrap(int i) const {const int n=count(); return (i%n+n)%n;}
    float lap(float s) const {s=fmodf(s,length()); return s<0?s+length():s;}
    // Metres driven since the start line, between zero and one lap.
    float since(float s) const {return lap(s-start);}
    int index(float s) const {
        s=lap(s);
        return std::min(int(std::upper_bound(arc.begin(),arc.end(),s)-arc.begin())-1,count()-1);
    }
    float value(const std::vector<float> &list,float s) const {
        s=lap(s);
        const int i=index(s);
        const float t=(s-arc[i])/std::max(arc[i+1]-arc[i],1e-4f);
        return list[i]+(list[wrap(i+1)]-list[i])*t;
    }
    void load(const std::vector<P> &centre,const std::vector<P> &normal,const std::vector<float> &run,const char *path) {
        line=centre; right=normal; arc=run;
        std::ifstream in(path,std::ios::binary);
        in.exceptions(std::ios::failbit|std::ios::badbit);
        uint32_t size[2]{};
        in.read((char*)size,8);
        if(size[0]!=line.size() || !size[1] || size[1]>64) throw std::runtime_error("Racing data does not fit the circuit");
        float head[6]{};
        in.read((char*)head,sizeof head);
        start=head[0]; split[0]=head[1]; split[1]=head[2]; west=head[3]; south=head[4]; span=head[5];
        std::vector<float> rows(size[0]*3ull);
        in.read((char*)rows.data(),rows.size()*4);
        for(size_t i=0;i<rows.size();i+=3) {ideal.push_back(rows[i]); pace.push_back(rows[i+1]); bend.push_back(rows[i+2]);}
        corners.resize(size[1]);
        in.read((char*)corners.data(),corners.size()*sizeof(Corner));
        low.assign(line.size(),slim-9.3f); high.assign(line.size(),9.3f-slim);
        kerbs.assign(line.size(),0);
        for(auto &c:corners) for(int i=index(c.from-26);i!=index(c.to+30);i=wrap(i+1)) {
            // Inside of the bend, and on its outside where cars run wide at the exit.
            const bool inner=lap(arc[i]-c.from+10)<c.to-c.from+22, outer=lap(arc[i]-c.apex)<c.to-c.apex+30;
            if(inner) kerbs[i]|=c.way>0?2:1;
            if(outer) kerbs[i]|=c.way>0?1:2;
        }
    }
    // Obstacles narrow the free width. A gentle funnel leads back to the road instead of a sudden step.
    void smooth() {
        const int n=count();
        for(int turn=0;turn<2;turn++) for(int k=0;k<2*n;k++) {
            const int i=wrap(turn?-k:k),j=wrap(turn?i+1:i-1);
            const float gap=.3f*(turn?arc[i+1]-arc[i]:arc[j+1]-arc[j]);
            high[i]=std::min(high[i],high[j]+gap);
            low[i]=std::max(low[i],low[j]-gap);
        }
    }
    // Follows a car from its last place, so the two sides of a hairpin are never mixed up.
    Spot locate(double x,double z,int close) const {
        auto away=[&](int i) {const P &p=line[wrap(i)]; const double a=x-p.x,b=z-p.z; return a*a+b*b;};
        int best=close;
        double least=away(best);
        for(int step:{8,3,1}) for(bool moved=true;moved;) {
            moved=false;
            for(int k:{-step,step}) if(const double d=away(best+k);d<least) {least=d; best+=k; moved=true;}
        }
        best=wrap(best);
        auto along=[&](int i) {
            const P &a=line[i],&b=line[wrap(i+1)];
            const float dx=b.x-a.x,dz=b.z-a.z;
            return float(((x-a.x)*dx+(z-a.z)*dz)/(dx*dx+dz*dz));
        };
        float t=along(best);
        if(t<0) {best=wrap(best-1); t=along(best);}
        t=std::clamp(t,0.f,1.f);
        const int next=wrap(best+1);
        const P &a=line[best],&b=line[next],&m=right[best],&n=right[next];
        P r{m.x+(n.x-m.x)*t,0,m.z+(n.z-m.z)*t};
        const float l=hypotf(r.x,r.z),step=arc[best+1]-arc[best];
        Spot out;
        out.i=best;
        out.s=arc[best]+step*t;
        out.side=float(((x-a.x-(b.x-a.x)*t)*r.x+(z-a.z-(b.z-a.z)*t)*r.z)/l);
        out.yaw=atan2f(-r.z,r.x);
        out.grade=(b.y-a.y)/step;
        out.level=a.y+(b.y-a.y)*t;
        return out;
    }
    // The part of the road closest to a place far from it.
    int nearest(double x,double z) const {
        int best=0;
        double least=1e18;
        for(int i=0;i<count();i+=6) {
            const double a=x-line[i].x,b=z-line[i].z;
            if(a*a+b*b<least) {least=a*a+b*b; best=i;}
        }
        return best;
    }
    P place(float s,float side,float lift=0) const {
        s=lap(s);
        const int i=index(s),j=wrap(i+1);
        const float t=(s-arc[i])/(arc[i+1]-arc[i]);
        const P &a=line[i],&b=line[j],&m=right[i],&n=right[j];
        return {a.x+(b.x-a.x)*t+(m.x+(n.x-m.x)*t)*side,a.y+(b.y-a.y)*t+lift,a.z+(b.z-a.z)*t+(m.z+(n.z-m.z)*t)*side};
    }
    float heading(float s) const {
        s=lap(s);
        const int i=index(s);
        const float t=(s-arc[i])/(arc[i+1]-arc[i]);
        const P &a=right[i],&b=right[wrap(i+1)];
        return atan2f(-a.z-(b.z-a.z)*t,a.x+(b.x-a.x)*t);
    }
    // The stone pavement along the street of the maple pass, from one place to another along the road. Momiji.h builds it with the same figures.
    float street[2]{};
    bool paved(const Spot &at) const {
        const float out=fabsf(at.side);
        return at.s>street[0] && at.s<street[1] && out>5.85f && out<12.75f;
    }
    float height(double x,double z,const Spot &at) const {
        const float road=beside(x,z,at);
        if(!paved(at)) return road;
        const float out=fabsf(at.side),top=at.level+(out<6.12f?.052f:.055f+.003f*(out-6.12f));
        // The tyre rolls up the kerb stones instead of jumping.
        const float up=ramp(5.85f,5.98f,out)*ramp(street[0]-.05f,street[0]+.22f,at.s)*(1-ramp(street[1]-.22f,street[1]+.05f,at.s));
        return road+(top-road)*up;
    }
    // Where a wheel of a car on the road or on the land stands.
    float under(double x,double z,float y,bool wild,int hint) const {
        const auto at=locate(x,z,hint);
        return !wild || paved(at)?height(x,z,at):stand(x,z,y);
    }
    float beside(double x,double z,const Spot &at) const {
        const float out=fabsf(at.side),edge=out+slim;
        float road=at.level;
        // Kerbs rise to three centimetres and fall again towards the shoulder.
        if(edge>5.5f && edge<6.35f && kerbs[at.i]&(at.side<0?1:2)) road+=.034f*(1-powf((edge-5.95f)/.45f,2));
        else if(out>asphalt) road-=std::min(out-asphalt,.6f)*.047f;
        if(out<verge || !ground) return road;
        const float t=ramp(verge,verge+1.3f,out);
        return road+(ground(float(x),float(z))-road)*t;
    }
};

struct Machine {
    // The same figures as in Tools/race.py. mu leaves a margin over the grip the racing line was planned with.
    static constexpr float mass=800, inertia=1050, front=1.72f, rear=1.64f, base=front+rear, tall=.31f;
    static constexpr float lift=.5f*1.12f*2.5f, drag=.5f*1.12f*1.22f, power=540e3f, mu=1.40f, top=94;
    static constexpr float half=1.0f, nose=2.62f, tail=2.05f, idle=3200, limit=11800;
    static constexpr float reach[8]={23,32,42,52,62,73,84,96};
    // Driver input: steering from -1 (left) to 1, pedals from 0 to 1.
    // hand is the handbrake that sets the tail loose, coast means that nobody touches the steering.
    float steer=0,throttle=0,brake=0,hand=0;
    bool held=false,coast=false;
    // Brake discs, from cold to about a thousand degrees.
    float heat=0;
    // How far the tail is loose, and whether the car still slides from a drift.
    float drift=0;
    bool sliding=false;
    double x=0,z=0;
    float y=0,yaw=0,speed=0,slide=0,turn=0;
    float angle=0,rpm=idle,pitch=0,roll=0,roadPitch=0,roadRoll=0,ax=0,ay=0;
    float slipFront=0,slipRear=0,spin[4]{};
    // Where the body last touched something, across and along the car.
    float touchX=0,touchZ=0;
    int gear=1;
    float shift=0,hit=0,rumble=0,grass=0;
    // How far the body is held up, and turned up at the nose, so that nothing below it enters the ground.
    float heave=0,tilt=0;
    // Away from the road the car stands on the land. gap is the air below it, wet the depth of the water.
    bool wild=false;
    float rise=0,gap=0,wet=0;
    // Last place on the road, and how far along the lap the car has skipped since.
    float home=0,skipped=0,strayed=0;
    int tick=0;
    Track::Spot at;

    void put(const Track &track,float s,float side,float velocity=0) {
        const auto p=track.place(s,side);
        x=p.x; z=p.z; yaw=track.heading(s);
        speed=velocity; slide=turn=angle=pitch=roll=ax=ay=0;
        steer=throttle=brake=hand=drift=heat=0;
        wild=sliding=coast=false; rise=gap=wet=skipped=strayed=heave=tilt=0; home=track.lap(s);
        gear=1;
        while(gear<8 && speed>reach[gear-1]*.93f) gear++;
        at=track.locate(x,z,track.index(s));
        y=track.height(x,z,at);
        settle(track,1);
        clearance(track,1);
    }
    float steering() const {
        const float v2=std::max(speed*speed,4.f);
        return std::min(.40f,atanf(base*mu*(9.81f+lift*v2/mass)/v2)+.075f);
    }
    // World position of a point of the body in plan.
    std::pair<double,double> point(float across,float along) const {
        const float s=sinf(yaw),c=cosf(yaw);
        return {x+across*c+along*s,z-across*s+along*c};
    }
    // Push at a point of the body, in newton seconds along world x and z.
    void push(float ix,float iz,float across,float along) {
        const float s=sinf(yaw),c=cosf(yaw);
        const float ahead=ix*s+iz*c,side=ix*c-iz*s;
        speed+=ahead/mass; slide+=side/mass;
        turn+=(along*side-across*ahead)/inertia;
    }
    std::pair<float,float> velocity(float across,float along) const {
        const float s=sinf(yaw),c=cosf(yaw),u=speed-across*turn,v=slide+along*turn;
        return {u*s+v*c,u*c-v*s};
    }
    void settle(const Track &track,float blend) {
        // Four wheel contacts give the lean of the ground.
        float h[4];
        int k=0;
        for(float along:{front,-rear}) for(float across:{-.8f,.8f}) {
            const auto [px,pz]=point(across,along);
            h[k++]=track.under(px,pz,y,wild,at.i);
        }
        const float mean=(h[0]+h[1]+h[2]+h[3])/4;
        // A car that leaves the land over a crest flies until the land comes up again.
        const float dt=blend/26,old=y;
        // The smoothing below would trail behind on a slope, so that a fast car sinks in uphill.
        const float climb=blend<1?speed*dt*sinf(roadPitch):0;
        if(wild && blend<1) {
            rise-=9.81f*dt;
            const float to=std::max(mean,-.55f);
            if(y+rise*dt>to+.01f) {y+=rise*dt; gap=y-to; return;}
            if(rise<-5) hit=std::max(hit,std::min(.5f,-.045f*rise));
            y+=climb; y+=(to-y)*blend;
            rise=std::clamp((y-old)/dt,-30.f,.5f*fabsf(speed));
            wet=std::max(0.f,-mean);
        } else {
            y+=climb; y+=(mean-y)*blend;
            rise=blend<1?std::clamp((y-old)/dt,-8.f,8.f):0;
            wet=0;
        }
        gap=0;
        roadPitch+=(atan2f(h[0]+h[1]-h[2]-h[3],2*base)-roadPitch)*blend;
        roadRoll+=(atan2f(h[0]+h[2]-h[1]-h[3],3.2f)-roadRoll)*blend;
    }
    // The front wing hangs three centimetres above the road, two thirds of a metre ahead of the wheels. In a hollow, over a kerb and under the
    // brakes the springs give way before it touches: the nose or the whole body comes up.
    void clearance(const Track &track,float dt) {
        static constexpr float below[][3]={{1.0f,2.65f,.029f},{1.0f,2.05f,.029f},{.64f,1.0f,.043f},{.56f,-.3f,.043f},{.54f,-1.6f,.014f},{.5f,-2.25f,.09f}};
        float nose_=0,rest=0;
        if(gap<=0) for(auto &[across,along,high]:below) for(float e:{-1.f,1.f}) {
            const auto [px,pz]=point(e*across,along);
            const float land=track.under(px,pz,y,wild,at.i);
            const float body=y+high+along*sinf(roadPitch+pitch)+e*across*sinf(roll-roadRoll);
            auto &most=along>1.5f?nose_:rest;
            most=std::max(most,std::min(land+.007f-body,.35f));
        }
        const float turn_=(nose_-rest)/3.9f,up=rest+turn_*1.55f;
        heave+=(up-heave)*std::min(1.f,dt*(up>heave?60.f:14.f));
        tilt+=(turn_-tilt)*std::min(1.f,dt*(turn_>tilt?60.f:14.f));
    }
    void step(const Track &track,float dt) {
        const float v=fabsf(speed);
        const float weight=mass*9.81f+lift*speed*speed;
        const float shiftLoad=std::clamp(mass*ax*tall/base,-weight*.3f,weight*.3f);
        const float loadFront=weight*.485f-shiftLoad,loadRear=weight*.515f+shiftLoad;
        // Each side of the car can leave the asphalt on its own.
        const float left=fabsf(at.side-.8f),other=fabsf(at.side+.8f);
        grass=wild?1:.5f*(ramp(Track::asphalt+.2f,Track::verge+.3f,left)+ramp(Track::asphalt+.2f,Track::verge+.3f,other));
        // Stone slabs hold almost as well as the road.
        if(track.paved(at)) grass=.15f;
        const float grip=mu*(1-.32f*grass)*(1-.97f*ramp(.06f,.30f,gap));
        const float wide=steering();
        // The wheels come back to the middle faster than they turn in.
        const float aim=std::clamp(steer,-1.f,1.f)*wide,quick=(aim*angle<=0 || fabsf(aim)<fabsf(angle)?5.2f:2.6f)*dt;
        angle+=std::clamp(aim-angle,-quick,quick);
        // The handbrake frees the tail. It takes hold again more slowly than it lets go.
        const float free=hand*ramp(6,11,speed)*(gap>.1f?0:1);
        drift+=(free-drift)*(1-expf(-(free>drift?11.f:3.6f)*dt));
        if(drift<.004f && free<=0) drift=0;
        // Direction of the nose against the way the car really moves, to the right positive.
        const float lead=speed>1?-atan2f(slide,speed):0,inside=std::clamp(steer*(lead<0?-1.f:1.f)*ramp(.02f,.10f,fabsf(lead)),-1.f,1.f);
        sliding=drift>.3f || (sliding && fabsf(lead)>.035f && speed>5);
        if(drift>0) {
            // The front wheels point where the car goes, a little to the inside.
            const float path=atan2f(slide+front*turn,std::max(speed,2.f)),lean=std::clamp(lead*1.1f+steer*.06f,-.13f,.13f);
            const float into=angle+std::clamp(std::clamp(path+lean,-.62f,.62f)-angle,-5.5f*dt,5.5f*dt);
            angle+=(into-angle)*std::min(1.f,drift*1.6f);
        }

        // Gearbox. A short cut in drive marks every change.
        shift=std::max(0.f,shift-dt);
        rpm=std::max(float(idle),v/reach[gear-1]*limit);
        if(!shift) {
            if(gear<8 && rpm>limit*.985f && throttle>.1f) {gear++; shift=.07f;}
            else if(gear>1 && v<reach[gear-2]*(throttle>.6f?.78f:.70f)) {gear--; shift=.09f;}
        }
        if(held || speed<2) rpm=std::max(rpm,idle+(limit*.72f-idle)*throttle);
        // Spinning wheels let the engine race.
        rpm=std::min(limit*1.f,rpm*(1+.22f*drift*throttle));

        const float engine=power*(1-.35f*powf(std::max(0.f,rpm/limit-.93f)/.07f,2));
        float push=throttle*(shift?0:engine/std::max(v,11.f));
        float stop=brake*mass*15.5f*(1+.9f*speed*speed/6400),haul=0;
        heat=std::clamp(heat+(brake*v*.013f*(1.1f-heat)-heat*(.16f+v*.0035f))*dt,0.f,1.f);
        if(brake>.05f && speed<.6f && !held) {
            // Reverse gear. On the land it always finds enough hold to climb backwards out of a hollow or away from a tree.
            push=speed>-9?-brake*(3600+2400*grass):0;
            haul=wild?brake*6*ramp(9,5,v):0;
            stop=0;
        }
        if(held) {push=0; stop=mass*20;}
        else if(throttle<.05f && speed>1) stop+=520+rpm*.09f;
        stop+=hand*(1-throttle*ramp(3,8,v))*mass*(v<8?7.f:2.6f)*std::min(1.f,v/2);
        const float roof=grip*loadRear,nosed=grip*loadFront;
        const float way=speed>=0?1.f:-1.f, fade=std::min(1.f,v/.4f);
        // Traction control and anti-lock brakes hold back what the tyres cannot take.
        // The rear tyres keep what they need to hold the car in the bend.
        const float lent=std::min(1.f,fabsf(slipRear)/.115f),spare=roof*std::max(sqrtf(1-.93f*lent*lent),.55f*drift);
        const float driveRear=std::clamp(push,-spare*.93f,spare*.93f)-way*fade*std::min(stop*.40f,spare*.86f);
        const float driveFront=-way*fade*std::min(stop*.60f,nosed*.90f);

        const float u=std::max(v,1.5f);
        slipFront=angle*way-atan2f(slide+front*turn,u);
        slipRear=-atan2f(slide-rear*turn,u);
        auto side=[&](float slip,float stiff,float load,float used) {
            const float full=grip*load,left=sqrtf(std::max(.10f,1-(used/full)*(used/full)));
            return full*left*sinf(1.42f*atanf(stiff*slip));
        };
        const float sideFront=side(slipFront,17.5f,loadFront,driveFront);
        const float sideRear=side(slipRear,21.f,loadRear,driveRear);

        // Pulling the other way in a drift lets the car run straighter. Into a bend the tyres hold as much as the bend asks for.
        float deep=.26f;
        if(drift>0 && inside>0 && !wild) {
            const float v2=speed*speed+slide*slide,over=wrapAngle(yaw-lead-at.yaw),s=at.s+6+v*.22f,part=std::max(8.f,v*.2f);
            const float bent=wrapAngle(track.heading(s+part)-track.heading(s-part))/(2*part),way_=lead<0?-1.f:1.f;
            const float need=v2*bent+(way_*1.2f-at.side)*1.1f-sqrtf(v2)*sinf(over)*1.7f;
            deep=std::clamp(need*way_*mass/std::max(fabsf(sideRear+sideFront),mass),.40f,1.40f)-1;
        }
        // Once the handbrake is off the tyres dig in and the slide ends soon.
        const float bite=1+drift*(inside>0?deep*inside:.62f*inside)+(sliding?.55f*(1-drift)*ramp(.05f,.25f,fabsf(lead)):0);
        const float c=cosf(angle),s=sinf(angle);
        const float resist=drag*speed*v+way*fade*(130+grass*mass*1.1f*(gap>.1f?0:1)+mass*std::min(wet*30,24.f));
        const float climb=mass*9.81f*(wild?sinf(roadPitch):sinf(atanf(at.grade))*cosf(wrapAngle(yaw-at.yaw)));
        // Sideways tyres cost speed. The engine makes up for a part of it.
        const float kept=drift*throttle*.55f*std::max(0.f,(sideRear+sideFront)*bite*sinf(lead));
        const float ahead=(driveRear+driveFront*c-sideFront*bite*s-resist-climb+kept)/mass-haul;
        const float across=((sideRear+sideFront*c)*bite+driveFront*s)/mass+(wild?9.81f*sinf(roadRoll):0);
        ax+=(ahead-ax)*std::min(1.f,dt*22);
        ay+=(across-ay)*std::min(1.f,dt*22);
        float dv=ahead+turn*slide, du=across-turn*speed;
        float dr=(front*(sideFront*c+driveFront*s)-rear*sideRear)/inertia;
        // Stability control eases the car back when the tail steps out.
        const float want=speed*tanf(angle)/(base*(1+speed*speed/5200)), loose=ramp(.05f,.16f,fabsf(slipRear));
        dr+=(std::clamp(want,-grip*12/u,grip*12/u)-turn)*(1.1f+6.5f*loose);
        if(const float hold=std::max(drift,sliding && coast?.6f:0.f);hold>0) {
            // The keys choose the angle of the drift. Without one the nose keeps its direction and the slide runs out.
            const float curve=(across*cosf(lead)+ahead*sinf(lead))/std::max(speed,6.f),most=.66f-.26f*ramp(28,80,v);
            const float go=std::clamp((steer*most-lead)*(inside<0?3.4f:4.2f),-1.9f,1.9f);
            dr+=hold*(((curve+go)*drift*std::min(1.f,fabsf(steer)*1.4f)-turn)*9-dr);
        }
        speed+=dv*dt; slide+=du*dt; turn+=dr*dt;
        if(held || (v<.5f && throttle<.05f && brake<.05f)) {speed*=1-std::min(1.f,6*dt); }
        // Below walking pace tyres simply roll where they point.
        const float roll=1-ramp(1.5f,6,v);
        if(roll>0) {
            const float spinTo=speed*tanf(angle)/base;
            turn+=(spinTo-turn)*std::min(1.f,roll*30*dt);
            slide+=(rear*spinTo-slide)*std::min(1.f,roll*30*dt);
        }
        const float sy=sinf(yaw),cy=cosf(yaw);
        x+=double(speed*sy+slide*cy)*dt;
        z+=double(speed*cy-slide*sy)*dt;
        yaw=wrapAngle(yaw+turn*dt);
        at=track.locate(x,z,at.i);
        roam(track,dt);
        fence(track,dt);

        const float lock=stop*.6f>nosed*.9f?.82f:1.f;
        for(int k=0;k<4;k++) spin[k]=fmodf(spin[k]+speed/.36f*dt*(k<2?lock:1+drift*(.7f*throttle-.35f*(1-throttle))),6.2831853f);
        const bool edge=fabsf(at.side)+.9f>5.55f-Track::slim && fabsf(at.side)<6.9f-Track::slim && track.kerbs[at.i]&(at.side<0?1:2);
        rumble+=((edge?1.f:.55f*grass)*std::min(1.f,v/20)-rumble)*std::min(1.f,dt*18);
        hit=std::max(0.f,hit-dt*2.5f);
        settle(track,std::min(1.f,dt*26));
        // Racing springs are hard: a degree at most.
        pitch+=(std::clamp(ax*.0009f,-.018f,.012f)-pitch)*std::min(1.f,dt*9);
        roll_(dt);
        clearance(track,dt);
    }
    void roll_(float dt) {roll+=(std::clamp(ay*.0007f,-.018f,.018f)-roll)*std::min(1.f,dt*9);}
    // Leaves the road for the land and comes back to it.
    void roam(const Track &track,float dt) {
        const float out=fabsf(at.side);
        if(!track.ground) {home=at.s; return;}
        if(out>Track::verge+1.3f) wild=true;
        // Below a bridge or on top of a tunnel the car stays where it is.
        else if(wild && fabsf(track.height(x,z,at)-track.under(x,z,y,true,at.i))<.3f) {
            wild=false;
            skipped=track.lap(at.s-home);
            skipped=skipped>track.length()/2?0:skipped-strayed;
        }
        if(!wild) {home=at.s; strayed=0; return;}
        strayed+=fabsf(speed)*dt;
        // Another part of the circuit may be closer by now.
        if(++tick%30 || out<14) return;
        const auto other=track.locate(x,z,track.nearest(x,z));
        if(fabsf(other.side)>10 || fabsf(other.side)>out-4) return;
        at=other;
    }
    // Rails, walls, houses, rocks and trunks stop the car, and so does land that rises too steeply for its nose.
    void fence(const Track &track,float dt) {
        if(!track.ground) return;
        const bool apart=fabsf(track.ground(float(x),float(z))-at.level)>2;
        const float ahead=sinf(yaw-at.yaw),beside=cosf(yaw-at.yaw),middle=at.side,road=at.level;
        // On the road only what stands at its level counts. Beside it the land counts too, as long as it is about as high:
        // the girders of a bridge stand on the land just below the road.
        auto room=[&](double px,double pz,float side) {
            if(wild) return apart?track.rest.at(px,pz):std::min(track.rails.at(px,pz),track.rest.at(px,pz));
            const float a=track.rails.at(px,pz);
            return fabsf(side)<5.9f-Track::slim || fabsf(track.ground(float(px),float(pz))-road)>1.2f?a:std::min(a,track.rest.at(px,pz));
        };
        for(int turn_=0;turn_<3;turn_++) {
            constexpr float skin=.06f;
            float deep=0,nx=0,nz=0,across=0,along=0;
            auto test=[&](float a,float l) {
                const auto [px,pz]=point(a,l);
                const float d=skin-room(px,pz,middle+a*beside+l*ahead);
                if(d>deep) {deep=d; across=a; along=l;}
                return std::max(.1f,-d);
            };
            // Round the outline with strides as long as the free space. Wider gaps would catch a trunk like the teeth of a gear.
            for(float l:{nose,-tail}) {
                for(float a=-half;a<half;) a+=test(a,l);
                test(half,l);
            }
            for(float a:{-half,half}) for(float l=.1f-tail;l<nose;) l+=test(a,l);
            if(deep>0) {
                const auto [px,pz]=point(across,along);
                constexpr float e=.2f;
                const float side=middle+across*beside+along*ahead;
                nx=room(px+e,pz,side)-room(px-e,pz,side); nz=room(px,pz+e,side)-room(px,pz-e,side);
                if(hypotf(nx,nz)<.02f) {nx=float(x-px); nz=float(z-pz);}
            } else if(wild && gap<.3f) for(float l:{nose,-tail}) {
                const auto [px,pz]=point(0,l);
                const float gx=float(px),gz=float(pz),up=track.ground(gx,gz)-y-l*sinf(roadPitch);
                if(up<.45f || up<deep) continue;
                deep=std::min(up-.45f,.02f); across=0; along=l;
                nx=track.ground(gx-.7f,gz)-track.ground(gx+.7f,gz); nz=track.ground(gx,gz-.7f)-track.ground(gx,gz+.7f);
            }
            const float size=hypotf(nx,nz);
            if(deep<=0 || size<1e-5f) return;
            nx/=size; nz/=size;
            const float back=std::min(deep,(6+fabsf(speed))*dt);
            x+=back*nx; z+=back*nz;
            const auto [vx,vz]=velocity(across,along);
            const float into=-(vx*nx+vz*nz),slip=vx*nz-vz*nx;
            if(into<=0) continue;
            const float s=sinf(yaw),c=cosf(yaw),arm=along*(nx*c-nz*s)-across*(nx*s+nz*c);
            const float j=1.18f*into/(1/mass+arm*arm/inertia);
            const float rub=std::clamp(slip*mass*.12f,-.22f*j,.22f*j);
            // The rail takes the push outward and scrubs along the side.
            push(j*nx-rub*nz,j*nz+rub*nx,across,along);
            touchX=across; touchZ=along;
            turn=std::clamp(turn,-2.2f,2.2f);
            hit=std::max(hit,std::min(1.f,into/7));
        }
    }
    // Two cars touch. Boxes are pushed apart along the shallowest overlap.
    static void collide(Machine &a,Machine &b) {
        const float dx=float(b.x-a.x),dz=float(b.z-a.z);
        if(dx*dx+dz*dz>30) return;
        const float mid=(nose-tail)/2,long_=(nose+tail)/2-.06f,wide=half-.04f;
        const auto ca=a.point(0,mid),cb=b.point(0,mid);
        const float ex=float(cb.first-ca.first),ez=float(cb.second-ca.second);
        struct Axis {float x,z;};
        const Axis axes[4]={{sinf(a.yaw),cosf(a.yaw)},{cosf(a.yaw),-sinf(a.yaw)},{sinf(b.yaw),cosf(b.yaw)},{cosf(b.yaw),-sinf(b.yaw)}};
        float least=1e9f;
        Axis best{};
        for(auto &n:axes) {
            auto extent=[&](int k) {return long_*fabsf(axes[k].x*n.x+axes[k].z*n.z)+wide*fabsf(axes[k+1].x*n.x+axes[k+1].z*n.z);};
            const float gap=ex*n.x+ez*n.z,deep=extent(0)+extent(2)-fabsf(gap);
            if(deep<=0) return;
            if(deep<least) {least=deep; best=gap<0?Axis{-n.x,-n.z}:n;}
        }
        a.x-=best.x*least/2; a.z-=best.z*least/2;
        b.x+=best.x*least/2; b.z+=best.z*least/2;
        // Contact in the middle of the overlap, seen from each car.
        const double px=(ca.first+cb.first)/2,pz=(ca.second+cb.second)/2;
        auto local=[&](const Machine &m) {
            const float s=sinf(m.yaw),c=cosf(m.yaw),u=float(px-m.x),w=float(pz-m.z);
            return std::pair{std::clamp(u*c-w*s,-half,half),std::clamp(u*s+w*c,-tail,nose)};
        };
        const auto la=local(a),lb=local(b);
        const auto va=a.velocity(la.first,la.second),vb=b.velocity(lb.first,lb.second);
        const float into=(va.first-vb.first)*best.x+(va.second-vb.second)*best.z;
        if(into<=0) return;
        const float j=1.15f*into*mass*.36f;
        a.push(-j*best.x,-j*best.z,la.first,la.second);
        b.push(j*best.x,j*best.z,lb.first,lb.second);
        for(auto *m:{&a,&b}) {
            m->turn=std::clamp(m->turn,-1.6f,1.6f);
            m->hit=std::max(m->hit,std::min(1.f,into/8));
        }
    }
};

// Turns the two states of a key into steering. A key turns the car, and as soon as it is let go the car goes straight on
// in the direction it points. Nothing ever turns it back along the road.
struct Keyboard {
    float held=0;
    // Direction the car keeps while no key is down.
    float course=0;
    // Steering angle for a turn rate, as a share of the full lock.
    static float wheel(const Machine &car,float rate) {
        const float v=std::max(car.speed,4.f),pull=9.81f+Machine::lift*v*v/Machine::mass;
        const float most=Machine::mu*pull*.96f/v;
        rate=std::clamp(rate,-most,most);
        const float curve=rate/v,lean=curve*v*v/pull;
        return std::clamp((atanf(Machine::base*curve)+lean*.042f-(car.turn-rate)*.085f)/car.steering(),-1.f,1.f);
    }
    // turn is -1, 0 or 1. Belongs in every step of the physics: once a picture is too late on a slow computer, and the car would sway.
    float steer(const Machine &car,float turn,float dt) {
        const float v=fabsf(car.speed),aid=ramp(4,12,v)*(car.speed>0);
        // A touch answers at once. After that the wheel turns more slowly, or holding the key a moment
        // too long would throw the car across the road.
        const float rate=turn*held<0?14.f:turn==0?11.f:car.hand>.1f?6.f:fabsf(held)<.30f-.17f*ramp(18,75,v)?9.f:2.f-1.6f*ramp(18,75,v);
        held+=std::clamp(turn-held,-rate*dt,rate*dt);
        // The direction gives way as soon as the nose is pushed off it, so nothing is ever turned back.
        const float off=wrapAngle(car.yaw-course);
        if(turn!=0 || fabsf(off)>.6f) course=car.yaw;
        else course=wrapAngle(car.yaw-std::clamp(off,-.004f,.004f));
        // In a drift the keys give the angle, and the direction of the nose afterwards stays.
        if(car.hand>.1f || car.drift>.25f) {course=car.yaw; return held;}
        const float raw=(held<0?-1.f:1.f)*powf(fabsf(held),1.2f);
        if(aid<=0 || turn!=0) return raw;
        // Only a tail that slides out is caught.
        const float slip=car.slide/std::max(v,8.f),over=car.sliding?0:slip-std::clamp(slip,-.05f,.05f);
        const float straight=wheel(car,wrapAngle(course-car.yaw)*6.5f+over*4);
        return raw+(straight-raw)*aid;
    }
};

// Drives along the ideal line and passes slower cars.
struct Pilot {
    float skill=1,bias=0,aim=0,stuck=0;
    void drive(const Track &track,Machine &car,const std::vector<Machine*> &others,float dt) {
        const float v=std::max(car.speed,1.f),s=car.at.s,look=7+.42f*v;
        float want=std::min(track.value(track.pace,s+v*.10f),track.value(track.pace,s+v*.22f+2))*skill;
        float shiftTo=0;
        for(auto *o:others) {
            if(o==&car) continue;
            float gap=track.lap(o->at.s-s);
            if(gap>track.length()/2) gap-=track.length();
            const float beside=o->at.side-car.at.side,closing=car.speed-o->speed;
            if(gap>-5.5f && gap<4.8f && fabsf(beside)<4) {
                // Side by side: leave the other car its room. The one behind gives way before a bend or a wall.
                const float room=ramp(3.6f,2.2f,fabsf(beside));
                shiftTo=(beside>0?-1:1)*(.7f+1.1f*room);
                const bool tight=want<car.speed-2 || fabsf(car.at.side)>3.9f || fabsf(track.value(track.bend,s+v*.6f))>1/330.f;
                if(gap>.2f && tight) want=std::min(want,o->speed-1.2f-1.8f*room);
                continue;
            }
            if(gap<=0 || gap>9+v*.55f+std::max(closing,0.f)*1.4f || fabsf(o->at.side-car.at.side)>3.2f) continue;
            const bool straight=fabsf(track.value(track.bend,s+v*.9f))<1/330.f && fabsf(track.value(track.bend,s+v*1.8f))<1/250.f;
            if(closing>-1.5f && gap<9+v*.40f && straight) {
                // Go round on the side with more road.
                const float room=o->at.side>0?-1.f:1.f;
                shiftTo=o->at.side+room*2.9f-track.value(track.ideal,s+look);
            }
            if(gap<7.5f+v*.10f && fabsf(beside)<2.3f) want=std::min(want,o->speed+(gap-6.8f)*.9f);
        }
        bias+=std::clamp(shiftTo-bias,-2.6f*dt,2.6f*dt);
        const float side=std::clamp(track.value(track.ideal,s+look)+bias,-4.6f,4.6f);
        const auto p=track.place(s+look,side);
        const float dx=float(p.x-car.x),dz=float(p.z-car.z);
        const float error=wrapAngle(atan2f(dx,dz)-car.yaw),away=std::max(hypotf(dx,dz),1.f);
        const float curve=2*sinf(error)/away;
        // Tyres need slip on top of the pure geometry.
        const float lean=curve*v*v/(9.81f+Machine::lift*v*v/Machine::mass);
        aim+=(atanf(Machine::base*curve)+lean*.042f-aim)*std::min(1.f,dt*18);
        car.steer=std::clamp((aim-(car.turn-curve*v)*.06f)/car.steering(),-1.f,1.f);
        const float miss=want-car.speed;
        car.throttle=std::clamp(.45f+miss*.45f,0.f,1.f)*(miss>-.4f);
        car.brake=std::clamp((-miss-.4f)*.30f,0.f,1.f);
        // Reverse out after a crash.
        stuck=fabsf(car.speed)<1.5f && !car.held?stuck+dt:0;
    }
};
}
