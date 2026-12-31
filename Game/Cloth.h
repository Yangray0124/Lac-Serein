#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <vector>

// A flag as a net of small masses, without any drawing. Coordinates are metres from the top of the hoist, with world directions.
namespace alpine {
struct Cloth {
    using P=DirectX::XMFLOAT3;
    struct Link { int a,b; float rest,give; };
    // Woven polyester weighs 110 g a square metre. The air that has to move along weighs more than the cloth.
    static constexpr float cloth=.11f,carried=.15f,air=1.2f,rate=1/360.f;
    int nx=0,ny=0;
    float wide=0,high=0,dx=0,dy=0;
    std::vector<P> at,was,speed,push,normal,swirl;
    std::vector<Link> links;
    // Rows of the hoist that are tied to the pole.
    std::vector<int> ties;
    double time=0;
    float left=0,seed=0;

    static P add(P a,P b,float k=1) {return {a.x+b.x*k,a.y+b.y*k,a.z+b.z*k};}
    static float dot(P a,P b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
    static P cross(P a,P b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
    int id(int i,int j) const {return j*(nx+1)+i;}
    int count() const {return int(at.size());}

    // The hoist runs from the origin along the unit vector down. The cloth starts straight out in the wind.
    void create(float width,float height,P down,P wind,float luck,float cell=.105f) {
        wide=width; high=height; seed=luck;
        nx=std::max(6,int(roundf(wide/cell))); ny=std::max(5,int(roundf(high/cell)));
        dx=wide/nx; dy=high/ny;
        const float l=std::max(hypotf(wind.x,wind.z),1e-3f);
        for(int j=0;j<=ny;j++) for(int i=0;i<=nx;i++) {
            const float u=i*dx,v=j*dy;
            const float side=.05f*u*sinf(3.4f*u+luck);
            at.push_back({down.x*v+(wind.x*.96f*u-wind.z*side)/l,down.y*v-.10f*u*u/wide,down.z*v+(wind.z*.96f*u+wind.x*side)/l});
        }
        was=at;
        speed.assign(at.size(),{}); push=speed; normal=speed; swirl=speed;
        auto link=[&](int i,int j,int k,int m,float give) {
            if(k<0 || k>nx || m>ny) return;
            links.push_back({id(i,j),id(k,m),hypotf((k-i)*dx,(m-j)*dy),give});
        };
        // From the pole outwards, so that a pull at the hoist reaches the far edge in one round.
        for(int i=0;i<=nx;i++) for(int j=0;j<=ny;j++) {
            link(i,j,i+1,j,0); link(i,j,i,j+1,0);
            link(i,j,i+1,j+1,3e-5f); link(i,j,i-1,j+1,3e-5f);
            link(i,j,i+2,j,2.5e-3f); link(i,j,i,j+2,2.5e-3f);
        }
        const int knots=high>1.2f?4:3;
        for(int k=0;k<knots;k++) ties.push_back(k*ny/(knots-1));
        shade();
    }
    // Eddies the size of the cloth, carried along by the wind. They grow behind the pole.
    P eddy(P p,P way,float flow) const {
        static constexpr float length[]={2.9f,1.55f,.86f,.49f},share[]={.40f,.34f,.24f,.14f};
        const float along=p.x*way.x+p.z*way.z;
        float side=0,lift=0;
        for(int k=0;k<4;k++) {
            const float q=6.2831853f/length[k];
            const float turn=q*(along-float(fmod(time*.62*flow,length[k])))+seed*(3.1f+k)+q*.42f*(k%2?1:-1)*p.y;
            side+=share[k]*sinf(turn); lift+=share[k]*sinf(turn*.93f+1.7f+k);
        }
        const float grow=flow*(.15f+.20f*std::clamp(along/std::max(wide,.1f),0.f,1.f));
        return {-way.z*side*grow,.45f*lift*grow,way.x*side*grow};
    }
    void blow(P wind) {
        std::fill(push.begin(),push.end(),P{});
        for(int j=0;j<ny;j++) for(int i=0;i<nx;i++) {
            const int q[4]={id(i,j),id(i+1,j),id(i,j+1),id(i+1,j+1)};
            const P u=add(at[q[3]],at[q[0]],-1),v=add(at[q[1]],at[q[2]],-1);
            P n=cross(u,v);
            const float twice=sqrtf(dot(n,n))+1e-9f,area=twice*.5f;
            n={n.x/twice,n.y/twice,n.z/twice};
            P mid{},own{};
            for(int k:q) {mid=add(mid,at[k],.25f); own=add(own,speed[k],.25f);}
            P past=add(add(wind,swirl[q[0]]),own,-1);
            const float fast=sqrtf(dot(past,past)),through=dot(past,n);
            // Pressure across the cloth and a little friction along it.
            P f{n.x*through,n.y*through,n.z*through};
            f=add({f.x*1.05f,f.y*1.05f,f.z*1.05f},add(past,n,-through),.035f);
            // Air that speeds up over a fold pulls it out further. This is what makes flags flutter.
            const int a=std::max(i-2,0),b=std::min(i+3,nx);
            const P ahead=add(add(at[id(b,j)],at[id(b,j+1)]),add(at[id(a,j)],at[id(a,j+1)]));
            const float reach=(b-a)*.5f*dx,fold=(dot(ahead,n)*.5f-2*dot(mid,n))/(reach*reach);
            const float slip=std::max(0.f,fast*fast-through*through);
            const float k=.5f*air*area*.25f;
            const float suck=-std::clamp(fold,-6.f,6.f)*slip*.15f;
            for(int e:q) push[e]=add(push[e],add({f.x*fast,f.y*fast,f.z*fast},n,suck),k);
        }
    }
    // One short step. down is the unit vector along the hoist.
    void step(P wind,P down) {
        const float h=rate,mass=(cloth+carried)*dx*dy,weight=9.81f*cloth/(cloth+carried);
        time+=h;
        blow(wind);
        for(int n=0;n<count();n++) {
            const int i=n%(nx+1),j=n/(nx+1);
            // Hems carry half a cell.
            const float part=(i==0||i==nx?.5f:1.f)*(j==0||j==ny?.5f:1.f);
            const float k=h/(mass*part),rub=1-.9f*h;
            P &v=speed[n];
            v={(v.x+push[n].x*k)*rub,(v.y+push[n].y*k-weight*h)*rub,(v.z+push[n].z*k)*rub};
            // A fold that snaps over in a gale stays below this.
            const float fast=sqrtf(dot(v,v)),top=22;
            if(fast>top) v={v.x*top/fast,v.y*top/fast,v.z*top/fast};
            was[n]=at[n];
            at[n]=add(at[n],v,h);
        }
        auto tied=[&](int n) {return n%(nx+1)==0 && std::find(ties.begin(),ties.end(),n/(nx+1))!=ties.end();};
        auto hold=[&] {for(int j:ties) {const float v=j*dy; at[id(0,j)]={down.x*v,down.y*v,down.z*v};}};
        hold();
        for(auto &l:links) {
            P &a=at[l.a],&b=at[l.b];
            const P d=add(b,a,-1);
            const float long_=sqrtf(dot(d,d))+1e-9f,off=long_-l.rest;
            // Bending links only resist being folded.
            if(l.give>1e-3f && off>0) continue;
            const float wa=l.a%(nx+1)?1.f:tied(l.a)?0.f:1.f,wb=l.b%(nx+1)?1.f:tied(l.b)?0.f:1.f;
            if(wa+wb==0) continue;
            const float k=off/(long_*(wa+wb+l.give*mass/(h*h)));
            a=add(a,d,k*wa); b=add(b,d,-k*wb);
        }
        // No point can be farther from a knot than the cloth reaches.
        for(int n=0;n<count();n++) {
            const int i=n%(nx+1),j=n/(nx+1);
            if(!i) continue;
            for(int knot:{ties.front(),ties.back()}) {
                const P d=add(at[n],at[id(0,knot)],-1);
                const float most=hypotf(i*dx,(j-knot)*dy)*1.004f,l=sqrtf(dot(d,d));
                if(l>most) at[n]=add(at[id(0,knot)],d,most/l);
            }
        }
        hold();
        for(int n=0;n<count();n++) {const P d=add(at[n],was[n],-1); speed[n]={d.x/h,d.y/h,d.z/h};}
    }
    void shade() {
        std::fill(normal.begin(),normal.end(),P{});
        for(int j=0;j<ny;j++) for(int i=0;i<nx;i++) {
            const int q[4]={id(i,j),id(i+1,j),id(i,j+1),id(i+1,j+1)};
            const P n=cross(add(at[q[3]],at[q[0]],-1),add(at[q[1]],at[q[2]],-1));
            for(int k:q) normal[k]=add(normal[k],n);
        }
        for(auto &n:normal) {const float l=sqrtf(dot(n,n))+1e-9f; n={n.x/l,n.y/l,n.z/l};}
    }
    // Runs as many short steps as the frame needs, at most those of a 30th of a second.
    void update(float dt,P wind,P down) {
        left=std::min(left+dt,1/30.f);
        const float flow=std::max(hypotf(wind.x,wind.z),.05f);
        // Eddies change slowly compared with the threads, so once a frame will do.
        for(int n=0;n<count();n++) swirl[n]=eddy(at[n],{wind.x/flow,0,wind.z/flow},flow);
        for(;left>=rate;left-=rate) step(wind,down);
        shade();
    }
    // Longest thread compared with its length at rest.
    float stretch() const {
        float most=0;
        for(auto &l:links) if(l.give==0) {const P d=add(at[l.b],at[l.a],-1); most=std::max(most,sqrtf(dot(d,d))/l.rest);}
        return most;
    }
};
}
