#pragma once
#include "Drive.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

namespace alpine {
// What happened in a run: where every car was and what it did, thirty times a second. The picture, the sound, smoke and marks are all made from that
// again, so a run can be seen from every side, slowly or from the middle on. It does not depend on how the cars are driven, and an older file still
// shows the same after a change of the physics. Does not need the engine.
struct Replay {
    static constexpr uint32_t mark=0x4e52534c,version=1;
    static constexpr int most=6;
    // Seconds between two moments, and the longest run.
    static constexpr float beat=1/30.f,longest=2400;
    static constexpr const char *ending=".run";
#pragma pack(push,1)
    // One car at one moment. Angles in 1/20000, speeds in 1/300 m/s. close is the nearest point of the road, progress the metres since the start.
    struct Car {
        float x,y,z,progress;
        int16_t yaw,roadPitch,roadRoll,pitch,roll,angle,heave,speed,slide,turn,ax,ay,slipFront,slipRear,close;
        uint16_t rpm;
        uint8_t throttle,brake,drift,heat,hit,rumble,grass,wet,gap,shift;
        int8_t touchX,touchZ;
        uint8_t gear,flags;
    };
#pragma pack(pop)
    enum Flag : uint8_t { Wild=1, Held=2, Sliding=4, Hand=8 };
    // Times of a driver change only now and then. So does the weather: what is then its number and car is -1.
    struct Event { float clock=0; int32_t car=0,what=0; float began=0,best=0,last=0,finish=0; };
    struct Head {
        uint32_t mark=Replay::mark,version=Replay::version;
        int64_t date=0;
        int32_t circuit=0,mode=0,laps=0,level=0,cars=0,moments=0,events=0,mood=0,kept=0,done=0;
        int32_t team[most]{},place[most]{};
        float length=0,lightsOut=0,seconds=0,finish[most]{},best[most]{};
        // Whether the numbers can be true, whoever wrote the file.
        bool sane() const {
            return mark==Replay::mark && version==Replay::version && cars>0 && cars<=most && moments>1 && moments<longest/beat+60 && events>=0 && events<100000
                && circuit>=0 && mode>=0 && mode<3 && length>100 && length<1e5f && seconds>0 && seconds<longest+60 && std::isfinite(lightsOut);
        }
        uintmax_t bytes() const {return sizeof(Head)+uintmax_t(events)*sizeof(Event)+uintmax_t(moments)*(4+cars*sizeof(Car));}
    } head;
    std::vector<Event> events;
    std::vector<float> clocks;
    std::vector<Car> cars;

    template<class T> static T whole(float v,float scale) {
        return T(std::clamp(std::round(v*scale),float(std::numeric_limits<T>::min()),float(std::numeric_limits<T>::max())));
    }
    static Car pack(const Machine &m,float progress) {
        Car c{};
        c.x=float(m.x); c.y=m.y; c.z=float(m.z); c.progress=progress;
        c.yaw=whole<int16_t>(wrapAngle(m.yaw),10000); c.roadPitch=whole<int16_t>(m.roadPitch,20000); c.roadRoll=whole<int16_t>(m.roadRoll,20000);
        c.pitch=whole<int16_t>(m.pitch+m.tilt,20000); c.roll=whole<int16_t>(m.roll,20000); c.angle=whole<int16_t>(m.angle,20000); c.heave=whole<int16_t>(m.heave,50000);
        c.speed=whole<int16_t>(m.speed,300); c.slide=whole<int16_t>(m.slide,300); c.turn=whole<int16_t>(m.turn,4000);
        c.ax=whole<int16_t>(m.ax,100); c.ay=whole<int16_t>(m.ay,100);
        c.slipFront=whole<int16_t>(m.slipFront,20000); c.slipRear=whole<int16_t>(m.slipRear,20000);
        c.close=int16_t(m.at.i); c.rpm=whole<uint16_t>(m.rpm,4);
        auto share=[](float v) {return whole<uint8_t>(v,255);};
        c.throttle=share(m.throttle); c.brake=share(m.brake); c.drift=share(m.drift); c.heat=share(m.heat); c.hit=share(m.hit); c.rumble=share(m.rumble); c.grass=share(m.grass);
        c.wet=whole<uint8_t>(m.wet,100); c.gap=whole<uint8_t>(m.gap,100); c.shift=whole<uint8_t>(m.shift,2000);
        c.touchX=whole<int8_t>(m.touchX,100); c.touchZ=whole<int8_t>(m.touchZ,40);
        c.gear=uint8_t(m.gear); c.flags=uint8_t((m.wild?Wild:0)|(m.held?Held:0)|(m.sliding?Sliding:0)|(m.hand>.5f?Hand:0));
        return c;
    }

    // A new recording.
    void start(const Head &h) {
        head=h;
        events.clear(); clocks.clear(); cars.clear();
        clocks.reserve(size_t(240/beat)); cars.reserve(size_t(240/beat)*h.cars);
    }
    bool due(float clock) const {return clocks.empty() || (clock>=clocks.back()+beat-.0005f && clock<longest);}
    // Runs that are on their way know their length only at the end.
    float seconds() const {return clocks.empty()?0:clocks.back();}
    // The moment before a time.
    int moment(float t) const {return std::clamp(int(std::upper_bound(clocks.begin(),clocks.end(),t)-clocks.begin())-1,0,std::max(0,int(clocks.size())-1));}

    // Whether a car was put somewhere else between a moment and the next, which is no movement.
    bool jump(int k,int car) const {
        const Car &a=cars[size_t(k)*head.cars+car],&b=cars[size_t(k+1)*head.cars+car];
        const float h=clocks[k+1]-clocks[k],way=std::hypot(b.x-a.x,b.z-a.z),fast=std::max(std::hypot(a.speed/300.f,a.slide/300.f),std::hypot(b.speed/300.f,b.slide/300.f));
        return way>1.2f+1.3f*fast*h;
    }
    // Puts the cars where they were at a time. passed is how much of it went by since the last picture, which turns the wheels.
    void pose(float t,float passed,const std::vector<Machine*> &to,std::vector<float> &progress,const Track &track) const {
        const int k=moment(t),last=int(clocks.size())-1;
        progress.resize(head.cars);
        for(int i=0;i<head.cars && i<int(to.size());i++) {
            const Car &a=cars[size_t(k)*head.cars+i];
            const bool still=k>=last || jump(k,i);
            const Car &b=still?a:cars[size_t(k+1)*head.cars+i];
            const float h=still?1:clocks[k+1]-clocks[k],u=still?0:std::clamp((t-clocks[k])/h,0.f,1.f);
            // A curve through both places with the speed the car had there.
            const float u2=u*u,u3=u2*u,h01=3*u2-2*u3,h10=u3-2*u2+u,h11=u3-u2;
            auto curve=[&](float p,float q,float v,float w) {return p+(q-p)*h01+h*(h10*v+h11*w);};
            auto mix=[u](float p,float q) {return p+(q-p)*u;};
            auto velocity=[](const Car &c) {
                const float y=c.yaw/10000.f,s=sinf(y),o=cosf(y),f=c.speed/300.f,l=c.slide/300.f;
                return std::pair{f*s+l*o,f*o-l*s};
            };
            const auto [ax,az]=velocity(a);
            const auto [bx,bz]=velocity(b);
            auto rise=[&](int at) {
                const int from=at>0 && !jump(at-1,i)?at-1:at,until=at<last && !jump(at,i)?at+1:at;
                return until>from?(cars[size_t(until)*head.cars+i].y-cars[size_t(from)*head.cars+i].y)/(clocks[until]-clocks[from]):0.f;
            };
            Machine &m=*to[i];
            m.x=curve(a.x,b.x,ax,bx); m.z=curve(a.z,b.z,az,bz);
            m.y=still?a.y:curve(a.y,b.y,rise(k),rise(k+1));
            const float from=a.yaw/10000.f;
            m.yaw=wrapAngle(from+curve(0,wrapAngle(b.yaw/10000.f-from),a.turn/4000.f,b.turn/4000.f));
            m.roadPitch=mix(a.roadPitch,b.roadPitch)/20000; m.roadRoll=mix(a.roadRoll,b.roadRoll)/20000;
            m.pitch=mix(a.pitch,b.pitch)/20000; m.tilt=0; m.roll=mix(a.roll,b.roll)/20000; m.angle=mix(a.angle,b.angle)/20000; m.heave=mix(a.heave,b.heave)/50000;
            m.speed=mix(a.speed,b.speed)/300; m.slide=mix(a.slide,b.slide)/300; m.turn=mix(a.turn,b.turn)/4000;
            m.ax=mix(a.ax,b.ax)/100; m.ay=mix(a.ay,b.ay)/100;
            m.slipFront=mix(a.slipFront,b.slipFront)/20000; m.slipRear=mix(a.slipRear,b.slipRear)/20000;
            m.rpm=mix(a.rpm,b.rpm)/4;
            m.throttle=mix(a.throttle,b.throttle)/255; m.brake=mix(a.brake,b.brake)/255; m.drift=mix(a.drift,b.drift)/255; m.heat=mix(a.heat,b.heat)/255;
            m.rumble=mix(a.rumble,b.rumble)/255; m.grass=mix(a.grass,b.grass)/255; m.wet=mix(a.wet,b.wet)/100; m.gap=mix(a.gap,b.gap)/100;
            m.hit=a.hit/255.f; m.shift=a.shift/2000.f;
            m.touchX=a.touchX/100.f; m.touchZ=a.touchZ/40.f;
            m.gear=std::clamp(int(a.gear),1,8);
            m.wild=a.flags&Wild; m.held=a.flags&Held; m.sliding=a.flags&Sliding; m.hand=a.flags&Hand?1.f:0.f;
            m.at=track.locate(m.x,m.z,track.wrap(a.close));
            for(int w=0;w<4;w++) m.spin[w]=fmodf(m.spin[w]+m.speed/.36f*passed*(w<2?1:1+m.drift*(.7f*m.throttle-.35f*(1-m.throttle))),6.2831853f);
            progress[i]=mix(a.progress,b.progress);
        }
    }
    // The last thing that was told of a car before a time.
    Event told(int car,float t) const {
        Event out;
        for(auto &e:events) {if(e.clock>t+.0005f) break; if(e.car==car) out=e;}
        return out;
    }

    // First into another file, so that a full disk leaves no half one behind.
    bool write(const std::filesystem::path &path) const {
        std::error_code bad;
        std::filesystem::create_directories(path.parent_path(),bad);
        auto half=path;
        half+=".part";
        {
            std::ofstream out(half,std::ios::binary);
            out.write((const char*)&head,sizeof head); out.write((const char*)events.data(),events.size()*sizeof(Event));
            out.write((const char*)clocks.data(),clocks.size()*4); out.write((const char*)cars.data(),cars.size()*sizeof(Car));
            out.close();
            if(!out) {std::filesystem::remove(half,bad); return false;}
        }
        std::filesystem::rename(half,path,bad);
        return !bad;
    }
    static bool peek(const std::filesystem::path &path,Head &h) {
        std::ifstream in(path,std::ios::binary);
        std::error_code bad;
        return in.read((char*)&h,sizeof h) && h.sane() && std::filesystem::file_size(path,bad)==h.bytes() && !bad;
    }
    // The runs in a folder, the newest first. Files that are broken or come from another version are left out and left alone.
    struct Entry { std::filesystem::path file; Head head; };
    static std::vector<Entry> list(const std::filesystem::path &folder) {
        std::vector<Entry> out;
        std::error_code bad;
        for(std::filesystem::directory_iterator at(folder,bad),end;!bad && at!=end;at.increment(bad)) {
            Entry e{at->path()};
            if(e.file.extension()==ending && peek(e.file,e.head)) out.push_back(std::move(e));
        }
        std::stable_sort(out.begin(),out.end(),[](const Entry &a,const Entry &b) {return a.head.date!=b.head.date?a.head.date>b.head.date:a.file>b.file;});
        return out;
    }
    // Only so many stay, and those that somebody wants to keep.
    static constexpr int recent=30;
    static void tidy(const std::filesystem::path &folder) {
        int n=0;
        std::error_code bad;
        for(auto &e:list(folder)) if(!e.head.kept && ++n>recent) std::filesystem::remove(e.file,bad);
    }
    static bool keep(const std::filesystem::path &path,bool want) {
        Head h;
        if(!peek(path,h)) return false;
        h.kept=want;
        std::fstream out(path,std::ios::binary|std::ios::in|std::ios::out);
        return bool(out.write((const char*)&h,sizeof h));
    }
    bool read(const std::filesystem::path &path) {
        if(!peek(path,head)) return false;
        std::ifstream in(path,std::ios::binary);
        in.seekg(sizeof head);
        events.resize(head.events); clocks.resize(head.moments); cars.resize(size_t(head.moments)*head.cars);
        in.read((char*)events.data(),events.size()*sizeof(Event)); in.read((char*)clocks.data(),clocks.size()*4); in.read((char*)cars.data(),cars.size()*sizeof(Car));
        if(!in) return false;
        for(size_t k=0;k<clocks.size();k++) if(!std::isfinite(clocks[k]) || (k && clocks[k]<=clocks[k-1])) return false;
        for(auto &c:cars) if(!(fabsf(c.x)<1e5f && fabsf(c.y)<1e5f && fabsf(c.z)<1e5f && fabsf(c.progress)<1e7f)) return false;
        for(auto &e:events) if(!std::isfinite(e.clock) || e.car>=head.cars || e.car<-1) return false;
        return true;
    }
};
}
