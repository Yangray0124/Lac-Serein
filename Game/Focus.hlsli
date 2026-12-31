// Where the player's car is: x, height, z and the way it points. The height is -499 while nobody races.
// Rain is not in use, so its colour carries the place, see Race::focus(). C++ and HLSL disagree by four bytes about where that field begins:
// the shader never sees its first number, and the last one it reads is padding. Three numbers arrive, so height and direction share one.
inline float4 rtFocus() {
	const float3 p=GetWeather().rain_color.xyz;
	return float4(p.y,floor(p.x)/20,p.z,frac(p.x)*6.2831853);
}
