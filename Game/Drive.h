#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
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

struct Track {
    using P=DirectX::XMFLOAT3;
    struct Corner { float from,apex,to,way,radius,angle; };
    // Place on the circuit: index, metres along the lap, metres right of the centre, direction of the road and its gradient.
    struct Spot { int i=0; float s=0,side=0,yaw=0,grade=0,level=0; };
    static constexpr float asphalt=6.05f, verge=6.85f;
    std::vector<P> line,right;
    std::vector<float> arc;
    // Racing line, its speed and curvature, and how far a car body may reach to the left and to the right.
    std::vector<float> ideal,pace,bend,low,high;
    std::vector<Corner> corners;
    // One bit for a kerb on the left, two for one on the right.
    std::vector<unsigned char> kerbs;
    float start=0,split[2]{},west=0,south=0,span=1;
    std::function<float(float,float)> ground;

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
        low.assign(line.size(),-9.3f); high.assign(line.size(),9.3f);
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
    P place(float s,float side,float lift=0) const {
        s=lap(s);
        const int i=index(s),j=wrap(i+1);
        const float t=(s-arc[i])/(arc[i+1]-arc[i]);
        const P &a=line[i],&b=line[j],&m=right[i],&n=right[j];
        return {a.x+(b.x-a.x)*t+(m.x+(n.x-m.x)*t)*side,a.y+(b.y-a.y)*t+lift,a.z+(b.z-a.z)*t+(m.z+(n.z-m.z)*t)*side};
    }
    float heading(float s) const {
        const P &r=right[index(s)];
        return atan2f(-r.z,r.x);
    }
    float height(double x,double z,const Spot &at) const {
        const float out=fabsf(at.side);
        float road=at.level;
        // Kerbs rise to three centimetres and fall again towards the shoulder.
        if(out>5.5f && out<6.35f && kerbs[at.i]&(at.side<0?1:2)) road+=.034f*(1-powf((out-5.95f)/.45f,2));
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
    float steer=0,throttle=0,brake=0;
    bool held=false;
    double x=0,z=0;
    float y=0,yaw=0,speed=0,slide=0,turn=0;
    float angle=0,rpm=idle,pitch=0,roll=0,roadPitch=0,roadRoll=0,ax=0,ay=0;
    float slipFront=0,slipRear=0,spin[4]{};
    int gear=1;
    float shift=0,hit=0,rumble=0,grass=0;
    Track::Spot at;

    void put(const Track &track,float s,float side,float velocity=0) {
        const auto p=track.place(s,side);
        x=p.x; z=p.z; yaw=track.heading(s);
        speed=velocity; slide=turn=angle=pitch=roll=ax=ay=0;
        steer=throttle=brake=0;
        gear=1;
        while(gear<8 && speed>reach[gear-1]*.93f) gear++;
        at=track.locate(x,z,track.index(s));
        y=track.height(x,z,at);
        settle(track,1);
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
            auto spot=track.locate(px,pz,at.i);
            h[k++]=track.height(px,pz,spot);
        }
        const float mean=(h[0]+h[1]+h[2]+h[3])/4;
        y+=(mean-y)*blend;
        roadPitch+=(atan2f(h[0]+h[1]-h[2]-h[3],2*base)-roadPitch)*blend;
        roadRoll+=(atan2f(h[0]+h[2]-h[1]-h[3],3.2f)-roadRoll)*blend;
    }
    void step(const Track &track,float dt) {
        const float v=fabsf(speed);
        const float weight=mass*9.81f+lift*speed*speed;
        const float shiftLoad=std::clamp(mass*ax*tall/base,-weight*.3f,weight*.3f);
        const float loadFront=weight*.485f-shiftLoad,loadRear=weight*.515f+shiftLoad;
        // Each side of the car can leave the asphalt on its own.
        const float left=fabsf(at.side-.8f),other=fabsf(at.side+.8f);
        grass=.5f*(ramp(Track::asphalt+.2f,Track::verge+.3f,left)+ramp(Track::asphalt+.2f,Track::verge+.3f,other));
        const float grip=mu*(1-.52f*grass);
        const float wide=steering();
        angle+=std::clamp(std::clamp(steer,-1.f,1.f)*wide-angle,-2.6f*dt,2.6f*dt);

        // Gearbox. A short cut in drive marks every change.
        shift=std::max(0.f,shift-dt);
        rpm=std::max(float(idle),v/reach[gear-1]*limit);
        if(!shift) {
            if(gear<8 && rpm>limit*.985f && throttle>.1f) {gear++; shift=.07f;}
            else if(gear>1 && v<reach[gear-2]*(throttle>.6f?.78f:.70f)) {gear--; shift=.09f;}
        }
        if(held || speed<2) rpm=std::max(rpm,idle+(limit*.72f-idle)*throttle);

        const float engine=power*(1-.35f*powf(std::max(0.f,rpm/limit-.93f)/.07f,2));
        float push=throttle*(shift?0:engine/std::max(v,11.f));
        float stop=brake*mass*15.5f*(1+.9f*speed*speed/6400);
        if(brake>.05f && speed<.6f && !held) {
            // Reverse gear.
            push=speed>-9?-brake*3600:0;
            stop=0;
        }
        if(held) {push=0; stop=mass*20;}
        else if(throttle<.05f && speed>1) stop+=520+rpm*.09f;
        const float roof=grip*loadRear,nosed=grip*loadFront;
        const float way=speed>=0?1.f:-1.f, fade=std::min(1.f,v/.4f);
        // Traction control and anti-lock brakes hold back what the tyres cannot take.
        // The rear tyres keep what they need to hold the car in the bend.
        const float lent=std::min(1.f,fabsf(slipRear)/.115f),spare=roof*sqrtf(1-.93f*lent*lent);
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

        const float c=cosf(angle),s=sinf(angle);
        const float resist=drag*speed*v+way*fade*(130+grass*mass*2.6f);
        const float climb=mass*9.81f*sinf(atanf(at.grade))*cosf(wrapAngle(yaw-at.yaw));
        const float ahead=(driveRear+driveFront*c-sideFront*s-resist-climb)/mass;
        const float across=(sideRear+sideFront*c+driveFront*s)/mass;
        ax+=(ahead-ax)*std::min(1.f,dt*22);
        ay+=(across-ay)*std::min(1.f,dt*22);
        float dv=ahead+turn*slide, du=across-turn*speed;
        float dr=(front*(sideFront*c+driveFront*s)-rear*sideRear)/inertia;
        // Stability control eases the car back when the tail steps out.
        const float want=speed*tanf(angle)/(base*(1+speed*speed/5200)), loose=ramp(.05f,.16f,fabsf(slipRear));
        dr+=(std::clamp(want,-grip*12/u,grip*12/u)-turn)*(1.1f+6.5f*loose);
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
        fence(track,dt);

        const float lock=stop*.6f>nosed*.9f?.82f:1.f;
        for(int k=0;k<4;k++) spin[k]=fmodf(spin[k]+speed/.36f*dt*(k<2?lock:1),6.2831853f);
        const bool edge=fabsf(at.side)+.9f>5.55f && fabsf(at.side)<6.9f && track.kerbs[at.i]&(at.side<0?1:2);
        rumble+=((edge?1.f:.55f*grass)*std::min(1.f,v/20)-rumble)*std::min(1.f,dt*18);
        hit=std::max(0.f,hit-dt*2.5f);
        settle(track,std::min(1.f,dt*26));
        pitch+=(ax*.0021f-pitch)*std::min(1.f,dt*9);
        roll_(dt);
    }
    void roll_(float dt) {roll+=(ay*.0019f-roll)*std::min(1.f,dt*9);}
    // Guard rails, walls and the trees beyond the verge.
    void fence(const Track &track,float dt) {
        const float psi=wrapAngle(yaw-at.yaw),s=sinf(psi),c=cosf(psi);
        // World direction of the road's right-hand side.
        const float nx=cosf(at.yaw),nz=-sinf(at.yaw);
        for(float along:{nose,-tail}) for(float across:{-half,half}) {
            const float side=at.side+across*c+along*s,run=at.s+along*c-across*s;
            const float a=track.value(track.low,run),b=track.value(track.high,run);
            const float deep=side>b?side-b:side<a?side-a:0;
            if(deep==0) continue;
            const float out=deep>0?1.f:-1.f;
            const float back=std::clamp(deep,-6*dt-fabsf(speed)*dt,6*dt+fabsf(speed)*dt);
            x-=back*nx; z-=back*nz; at.side-=back;
            const auto [vx,vz]=velocity(across,along);
            const float into=(vx*nx+vz*nz)*out,slip=vx*nz*-1+vz*nx;
            if(into<=0) continue;
            const float arm=along*c-across*s;
            const float j=1.18f*into/(1/mass+arm*arm/inertia);
            const float rub=std::clamp(slip*mass*.12f,-.22f*j,.22f*j);
            // The rail takes the push outward and scrubs along the side.
            this->push(-j*nx*out-rub*-nz,-j*nz*out-rub*nx,across,along);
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

// Turns the two states of a key into smooth steering.
struct Keyboard {
    float held=0;
    // Steering that keeps the car parallel to the road where it is now, or takes it across at a few metres a second.
    static float follow(const Track &track,const Machine &car,float across) {
        const float v=std::max(car.speed,4.f),look=6+.40f*v;
        const auto p=track.place(car.at.s+look,std::clamp(car.at.side,-4.7f,4.7f)+across*look*std::min(.55f,6.5f/v));
        const float dx=float(p.x-car.x),dz=float(p.z-car.z),error=wrapAngle(atan2f(dx,dz)-car.yaw);
        if(fabsf(error)>.9f) return 0;
        const float curve=2*sinf(error)/std::max(hypotf(dx,dz),1.f),lean=curve*v*v/(9.81f+Machine::lift*v*v/Machine::mass);
        return std::clamp((atanf(Machine::base*curve)+lean*.042f-(car.turn-curve*v)*.05f)/car.steering(),-1.f,1.f);
    }
    // turn is -1, 0 or 1. With help the road bends are taken care of and the keys choose the line.
    float steer(const Track &track,const Machine &car,float turn,bool help,float dt) {
        const float v=fabsf(car.speed);
        const float rate=turn*held<=0?6.f:3.2f;
        held+=std::clamp(turn-held,-rate*dt,rate*dt);
        if(!help) return held;
        const float aid=ramp(5,16,v)*(car.speed>0);
        return held+(follow(track,car,held)-held)*aid;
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
