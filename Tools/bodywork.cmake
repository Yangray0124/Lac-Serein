# Give cars the surfaces of Game/Bodywork.hlsli and the motion blur of Game/Blur.hlsli. Only the shader copies in Build are changed.
foreach(file Surround Bodywork Blur Focus Brook Sunward)
    file(COPY "${game}/${file}.hlsli" DESTINATION "${dir}")
endforeach()
function(swap file count from to)
    file(READ "${dir}/${file}" code)
    string(REPLACE "${from}" "" rest "${code}")
    string(LENGTH "${code}" a)
    string(LENGTH "${rest}" b)
    string(LENGTH "${from}" size)
    math(EXPR found "(${a}-${b})/${size}")
    if(NOT found EQUAL count)
        message(FATAL_ERROR "Unexpected layout of ${file}, ${found} matches")
    endif()
    string(REPLACE "${from}" "${to}" code "${code}")
    file(WRITE "${dir}/${file}" "${code}")
endfunction()
# Reflections of the sky make room for the land.
swap(lightingHF.hlsli 1 "inline half3 GetAmbient(in float3 N)" "#include \"Surround.hlsli\"\ninline half3 GetAmbient(in float3 N)")
swap(lightingHF.hlsli 1 "	ambient += GetAmbientColor();" "	ambient += GetAmbientColor();\n	ambient = lerp(ambient, rtRoom.rgb, rtRoom.a);")
swap(lightingHF.hlsli 1 "envColor = cubemap.SampleLevel(sampler_linear_clamp, surface.R, MIP).rgb * surface.F;"
    "envColor = lerp(cubemap.SampleLevel(sampler_linear_clamp, surface.R, MIP).rgb, rtLandBase.rgb, rtLandBase.a) * surface.F;")
swap(lightingHF.hlsli 1 "envColor += cubemap.SampleLevel(sampler_linear_clamp, surface.clearcoat.R, MIP).rgb * surface.clearcoat.F;"
    "envColor += lerp(cubemap.SampleLevel(sampler_linear_clamp, surface.clearcoat.R, MIP).rgb, rtLandCoat.rgb, rtLandCoat.a) * surface.clearcoat.F;")
swap(SurfaceObject.hlsli 1 "#include \"SurfacePolicy.hlsli\"" "#include \"SurfacePolicy.hlsli\"\n#include \"Bodywork.hlsli\"\n#include \"Brook.hlsli\"")
swap(SurfaceObject.hlsli 1 "surface.clearcoat.N = normalize(surface.clearcoat.N);"
    "surface.clearcoat.N = normalize(surface.clearcoat.N + rtCoatBend);\n\tsurface.clearcoat.roughness += .3 * rtCoatDirt;\n\tsurface.clearcoat.factor *= rtCoatShare;")
# SurfacePolicy.hlsli uses this kind of material for the maple pass, the garage and the cars.
swap(SurfaceObject.hlsli 2 "#ifdef TERRAINBLENDED" "#if 0 // TERRAINBLENDED")
# Two more kinds that nothing uses draw the ground and the roads, the second one those of the maple pass. Nothing of what the engine does with
# them may remain, so their names go before anything else is read.
swap(SurfaceObject.hlsli 1 "#define WI_OBJECTSHADER_HF" "#define WI_OBJECTSHADER_HF
#ifdef CARTOON
#undef CARTOON
#define RT_GROUND
#endif
#ifdef ANISOTROPIC
#undef ANISOTROPIC
#define RT_GROUND
#define RT_GUEST
#endif")
# Noise from three sides. A side that has no share is left out.
swap(Projection.hlsli 1 "struct LayerSample {" "float rtSide(float3 P,float3 side,float2 warp,float wide,float tall) {
    float sum=0;
    [branch] if(side.x>0) sum+=side.x*rtNoise(P.zy/float2(wide,tall)+warp);
    [branch] if(side.y>0) sum+=side.y*rtNoise(P.xz/float2(wide,wide)+warp);
    [branch] if(side.z>0) sum+=side.z*rtNoise(P.xy/float2(wide,tall)-warp);
    return sum;
}
struct LayerSample {")
# Pictures in front of lamps have numbers that need more than 16 bits. The headlights stayed dark.
swap(ShaderInterop_Renderer.h 1 "inline min16uint GetTextureIndex()" "inline uint GetTextureIndex()")
# A wheel at speed looks the same from frame to frame. Antialiasing must not follow its rotation, or the tyre smears into the road.
swap(visibility_velocityCS.hlsl 1 "bool still_position(PrimitiveID prim, uint2 pixel" "float3 rolling_position(PrimitiveID prim, uint2 pixel, float2 uv, float3 pre)
{
	ShaderMeshInstance inst = load_instance(prim.instanceIndex);
	ShaderMaterial material = load_material(load_geometry(inst.geometryOffset + prim.subsetIndex).materialIndex);
	if ((material.userdata.x & 0xffffff00u) != 0x43415200u)
		return pre;
	float4x4 now = inst.transform.GetMatrix(), was = inst.transformPrev.GetMatrix();
	float same = (dot(now[0].xyz, was[0].xyz) + dot(now[1].xyz, was[1].xyz) + dot(now[2].xyz, was[2].xyz) - 1) * .5;
	float3 at = reconstruct_position(uv, texture_depth[pixel]);
	return lerp(pre, at + float3(was[0].w - now[0].w, was[1].w - now[1].w, was[2].w - now[2].w), smoothstep(.04, .2, acos(clamp(same, -1, 1))));
}

bool still_position(PrimitiveID prim, uint2 pixel")
swap(visibility_velocityCS.hlsl 1 "pre = surface.pre;" "pre = rolling_position(prim, pixel, uv, surface.pre);")
swap(motionblurCS.hlsl 1 "	const float strength = motionblur_strength;" "#include \"Blur.hlsli\"\n#if 0")
swap(motionblurCS.hlsl 1 "	//color = float4(sum.www, 1);" "#endif // Blur.hlsli")
# A road that a car hid one frame ago must not keep its colours, or a pale copy of the tail lamp follows every car. The engine allows
# a metre of difference in depth, which is more than there is between a tail and the road. This asks where the road itself was before.
# Only close to the player's car (see Blur.hlsli): among leaves and blades it would throw away too much and make them flicker.
swap(temporalaaCS.hlsl 1 "	if (length(velocity) > 0.01 && abs(depth_current - depth_history) > 1)" "	const float3 rtHere = reconstruct_position(uv, texture_depth[DTid.xy]), rtCar = rtFocus().xyz;
	const float4 rtBefore = mul(GetCamera().previous_view_projection, float4(rtHere, 1));
	const bool rtStill = length(clipspace_to_uv(rtBefore.xy / rtBefore.w) - uv - velocity) < 0.0015;
	const bool rtClose = rtStill && abs(rtHere.y - rtCar.y) < 0.6 && distance(rtHere.xz, rtCar.xz) < 12;
	bool rtHidden = rtClose && depth_history < rtBefore.w - max(0.2, 0.015 * rtBefore.w);
	// The road right beside the outline of the car has taken on some of its colour. Carried along, that would draw the outline on the road again.
	if (rtClose && !rtHidden)
	{
		float rtNearest = 0;
		for (int rtSide = 0; rtSide < 8; ++rtSide)
		{
			const float2 rtStep = float2(rtSide < 3 ? -1 : rtSide < 5 ? 0 : 1, rtSide == 0 || rtSide == 3 || rtSide == 5 ? -1 : rtSide == 1 || rtSide == 6 ? 0 : 1);
			rtNearest = max(rtNearest, texture_depth_history.SampleLevel(sampler_point_clamp, prevUV + 1.5 * rtStep * postprocess.resolution_rcp, 0));
		}
		rtHidden = compute_lineardepth(rtNearest) < rtBefore.w - 0.06 && rtOnCar(reconstruct_position(prevUV, rtNearest, GetCamera().previous_inverse_view_projection));
	}
	if (rtHidden || length(velocity) > 0.01 && abs(depth_current - depth_history) > 1)")
swap(temporalaaCS.hlsl 1 "	blendfactor = is_saturated(prevUV) ? blendfactor : 1.0;" "	blendfactor = is_saturated(prevUV) ? blendfactor : 1.0;
	if (rtStill)
		blendfactor = max(blendfactor, rtFresh(rtHere, length(velocity * GetCamera().internal_resolution)));")
# Dust and spray of Game/Debris.h cover much of the picture. One look at the shadow map is enough for them, and right in front of the lens they
# would only cost time.
swap(emittedparticlePS_soft_lighting.hlsl 1 "//#define DISABLE_SOFT_SHADOWMAP" "#define DISABLE_SOFT_SHADOWMAP")
swap(emittedparticlePS_soft.hlsl 1 "	opacity = saturate(opacity);" "	if (material.userdata.x == 0x44555354u)
		opacity *= smoothstep(0.8, 3.2, input.pos.w);
	// Nothing is worked out for what is too thin to see. The rest starts from zero there: a step would draw a rim around each puff
	// in front of the dark below a car.
	opacity = saturate(opacity) * rtBeside(pos3D) - 0.003;
	if (opacity <= 0)
		return 0;")
# The shadow of a car begins at its wheels, see Sunward.hlsli.
swap(objectHF.hlsli 1 "	Out.pos = mul(camera.view_projection, Out.pos);" "	Out.pos = mul(camera.view_projection, Out.pos);
#if defined(OBJECTSHADER_LAYOUT_SHADOW) || defined(OBJECTSHADER_LAYOUT_SHADOW_TEX)
	[branch]
	if ((material.userdata.x & 0xffffff00u) == 0x43415200u)
		Out.pos.z = rtSunward(Out.pos, camera.view_projection);
#endif")
swap(shadowHF.hlsli 1 "#include \"globals.hlsli\"" "#include \"globals.hlsli\"\n#include \"Sunward.hlsli\"")
swap(lightingHF.hlsli 1 "shadow_2D(light, shadow_pos.z, shadow_uv.xy, best_cascade, surface.pixel)" "shadow_2D(light, shadow_pos.z + rtNearer * rtSunStep, shadow_uv.xy, best_cascade, surface.pixel)")
swap(lightingHF.hlsli 1 "shadow_2D(light, shadow_pos.z, shadow_uv.xy, fallback_cascade, surface.pixel)" "shadow_2D(light, shadow_pos.z + rtNearer * rtSunStep, shadow_uv.xy, fallback_cascade, surface.pixel)")
swap(lightingHF.hlsli 2 "			shadow_pos.xyz /= shadow_pos.w;" "			[branch]
			if (rtNearer > 0)
				shadow_pos.z = rtSunward(shadow_pos, load_entitymatrix(light.GetMatrixIndex() + 0));
			shadow_pos.xyz /= shadow_pos.w;")
foreach(file motionblurCS temporalaaCS emittedparticlePS_soft)
    swap(${file}.hlsl 1 "#include \"globals.hlsli\"" "#include \"globals.hlsli\"\n#include \"Focus.hlsli\"")
endforeach()
# Dust close to a car takes the same step as the car, or the car would seem to stand between it and the sun.
swap(emittedparticlePS_soft.hlsl 1 "	float3 pos3D = input.GetPos3D();" "	float3 pos3D = input.GetPos3D();
	rtNearer = 1;")
# The engine looks at every pixel for water in front of the lens. High above the lake there is none.
swap(underwaterCS.hlsl 1 "	float2 uv = (DTid.xy + 0.5f) * postprocess.resolution_rcp;" "	[branch]
	if (GetCamera().position.y > GetWeather().ocean.water_height + 6)
	{
		output[DTid.xy] = input[DTid.xy];
		return;
	}
	float2 uv = (DTid.xy + 0.5f) * postprocess.resolution_rcp;")
