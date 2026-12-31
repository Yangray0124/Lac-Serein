// What Game/Bodywork.hlsli leaves for the lighting of the same pixel. Everything but cars keeps these values.
#ifndef RT_SURROUND
#define RT_SURROUND
// Light from the land in the direction of the reflection, and how much of the sky it hides. Base layer and lacquer.
static float4 rtLandBase=0, rtLandCoat=0;
// Ripples in the lacquer, dirt on it, and the share of it that is there.
static float3 rtCoatBend=0;
static float rtCoatDirt=0, rtCoatShare=1;
#endif
