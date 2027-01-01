// What Game/Bodywork.hlsli leaves for the lighting of the same pixel. Everything but cars keeps these values.
#ifndef RT_SURROUND
#define RT_SURROUND
// Light from the land in the direction of the reflection, and how much of the sky it hides. Base layer and lacquer.
static float4 rtLandBase=0, rtLandCoat=0;
// Ripples in the lacquer, dirt on it, and the share of it that is there.
static float3 rtCoatBend=0;
static float rtCoatDirt=0, rtCoatShare=1;

// The garage of Game/Hall.h. While it stands, the wetness is four higher and rtFocus() tells the middle of its plate, the height of its floor
// and the way its door faces. What stands inside gets the light of the lamps and walls in there instead of that of the sky.
#include "Focus.hlsli"
static float4 rtRoom=0;
// To the right, up and towards the door, from the middle of the plate.
inline float3 rtRoomTurn(float3 d) {const float a=rtFocus().w, s=sin(a), c=cos(a); return float3(d.x*c-d.z*s,d.y,d.x*s+d.z*c);}
static const float3 rtRoomLow=float3(-8.70,0,-7.40), rtRoomHigh=float3(6.00,5.30,9.50);
inline bool rtRoomHolds(float3 P) {
	if(GetZenithColor().x<3.5) return false;
	const float3 q=rtRoomTurn(P-rtFocus().xyz);
	return all(q>rtRoomLow-float3(.3,.4,.3)) && all(q<rtRoomHigh+float3(.3,.1,.6));
}
// Light from all sides in there. up is the height of the normal.
inline float3 rtRoomSoft(float up) {return lerp(float3(.070,.072,.078),float3(.165,.172,.188),.5+.5*up);}
// What a ray sees in there: walls, strips of light and the honeycomb of tubes at the ceiling. A rough surface sees all of it wider and weaker.
inline float3 rtRoomRay(float3 q,float3 r,float rough) {
	r=select(abs(r)<1e-4,1e-4,r);
	const float3 k=(select(r>0,rtRoomHigh,rtRoomLow)-q)/r;
	const float t=min(k.x,min(k.y,k.z));
	const float3 h=q+r*t;
	float3 c;
	if(t==k.y) c=r.y>0?float3(.022,.024,.028):float3(.085,.088,.095);
	else {
		c=lerp(float3(.115,.115,.118),float3(.030,.033,.040),smoothstep(1.05,1.25+rough,h.y))*lerp(1,.45,saturate((h.y-1.2)/4));
		const float wide=.016+rough*t*.5;
		// The strips end a little before the corners, for a rough surface softly.
		if(t==k.x) c+=smoothstep(0,.3+3*wide,min(h.z-rtRoomLow.z,rtRoomHigh.z-h.z))*float3(5.5,5.8,6)*(.016/wide)*exp(-pow((h.y-1.235)/wide,2));
	}
	const float far=(4.12-q.y)/max(r.y,.02);
	[branch] if(r.y>.02 && far>0) {
		const float side=1.18;
		const float2 p=q.xz+r.xz*far-float2(-.3,-.4), l=float2(3,1.7320508)*side;
		const float2 a=p-l*round(p/l), b=(p-l*.5)-l*round((p-l*.5)/l), e=abs(lerp(b,a,dot(a,a)<dot(b,b)?1:0));
		const float away=max(.8660254*side-max(e.y,dot(e,float2(.8660254,.5))),0), wide=.028+rough*far*.5;
		const float there=smoothstep(4.9,4.6,abs(p.x))*smoothstep(-5.4,-5.1,p.y)*smoothstep(8.4,8.1,p.y);
		c+=there*float3(6.6,6.9,7.2)*min(1,.040/wide)*exp(-pow(away/wide,2));
	}
	return c;
}
#endif
