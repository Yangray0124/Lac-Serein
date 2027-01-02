// The engine draws everything into the shadow maps a little further from the light than it is, or surfaces would shade themselves. On the road
// that is about 17 cm for the sun, more than the rubber at the foot of a tyre is thick: light fell through below it, and the shadow began a
// hand's breadth beside the wheel. Cars are moved back towards the light by as much. When a car is lit it takes the same step,
// so that it does not shade itself either. Everything else stays as it was.
#ifndef RT_SUNWARD
#define RT_SUNWARD
// Set by Bodywork.hlsli for the pixels of a car.
static float rtNearer=0;
// The share of the depth of a map of the sun, for all its maps alike: their pixels grow with them.
static const float rtSunStep=.0011;
// Depth of a place in the map of a light, before the division by w.
inline float rtSunward(float4 pos,float4x4 m) {
	const float turn=dot(m[2].xyz,m[3].xyz);
	// Lamps see things in perspective. There the step grows with the distance.
	return any(m[3].xyz!=0)?turn*pos.w+(pos.z-turn*pos.w)/(1-.012):pos.z+rtSunStep;
}
#endif
