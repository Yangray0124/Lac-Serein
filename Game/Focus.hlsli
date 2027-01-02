// Where the player's car is: x, height, z and the way it points. The height is -499 while nobody races.
// Rain is not in use, so its colour carries the place, see Race::focus(). C++ and HLSL disagree by four bytes about where that field begins:
// the shader never sees its first number, and the last one it reads is padding. Three numbers arrive, so height and direction share one.
#ifndef RT_FOCUS
#define RT_FOCUS
inline float4 rtFocus() {
	const float3 p=GetWeather().rain_color.xyz;
	return float4(p.y,floor(p.x)/20,p.z,frac(p.x)*6.2831853);
}
// How little antialiasing may keep of the last frames at a place on the road that moves by this many pixels: from 0 to about 1. The shadow of the
// car and the shade below it run over the road, so what the road looked like a frame ago is wrong there and would follow the tail like a ghost.
inline float rtFresh(float3 at,float pixels) {
	const float4 car=rtFocus();
	const float3 d=at-car.xyz;
	[branch] if(pixels<1.5 || abs(d.y)>1.2 || dot(d.xz,d.xz)>200) return 0;
	float s,c;
	sincos(car.w,s,c);
	const float2 here=float2(d.x*c-d.z*s,d.x*s+d.z*c);
	// Along the way to the sun up to the height of the wing. The lamps beside the road throw shadows to every side.
	const float3 sun=GetSunDirection();
	const float2 up=float2(sun.x*c-sun.z*s,sun.x*s+sun.z*c)*1.05/max(sun.y,.2);
	const float lamps=GetZenithColor().z>.02?1.6:0;
	float away=9;
	[unroll] for(int k=0;k<4;k++) {
		const float2 q=here+up*(k/3.);
		// Behind the car the last three frames still count.
		away=min(away,max(abs(q.x)-1.5-lamps,max(q.y-2.8-lamps,-q.y-6.2-lamps)));
	}
	return .78*(1-smoothstep(0,1.3,away))*smoothstep(1.5,7,pixels);
}
// Whether a point belongs to the car, or did a frame ago.
inline bool rtOnCar(float3 at) {
	const float4 car=rtFocus();
	const float3 d=at-car.xyz;
	float s,c;
	sincos(car.w,s,c);
	return abs(d.x*c-d.z*s)<1.25 && abs(d.x*s+d.z*c)<4.6 && d.y>-.2 && d.y<1.4;
}
// How much of a puff of smoke or dust shows at a place. None below the car: no light gets there, and a pale puff in the gap between tyre and road
// makes the wheel look as if it floated.
inline float rtBeside(float3 at) {
	const float4 car=rtFocus();
	const float3 d=at-car.xyz;
	[branch] if(dot(d.xz,d.xz)>9 || d.y>.45) return 1;
	float s,c;
	sincos(car.w,s,c);
	const float2 here=abs(float2(d.x*c-d.z*s,d.x*s+d.z*c));
	return max(smoothstep(0,.25,max(here.x-.95,here.y-1.95)),smoothstep(.16,.45,d.y));
}
#endif
