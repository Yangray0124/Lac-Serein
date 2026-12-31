# Give cars the surfaces of Game/Bodywork.hlsli and the motion blur of Game/Blur.hlsli. Only the shader copies in Build are changed.
foreach(file Surround Bodywork Blur)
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
swap(lightingHF.hlsli 1 "inline half3 EnvironmentReflection_Global(in Surface surface)" "#include \"Surround.hlsli\"\ninline half3 EnvironmentReflection_Global(in Surface surface)")
swap(lightingHF.hlsli 1 "envColor = cubemap.SampleLevel(sampler_linear_clamp, surface.R, MIP).rgb * surface.F;"
    "envColor = lerp(cubemap.SampleLevel(sampler_linear_clamp, surface.R, MIP).rgb, rtLandBase.rgb, rtLandBase.a) * surface.F;")
swap(lightingHF.hlsli 1 "envColor += cubemap.SampleLevel(sampler_linear_clamp, surface.clearcoat.R, MIP).rgb * surface.clearcoat.F;"
    "envColor += lerp(cubemap.SampleLevel(sampler_linear_clamp, surface.clearcoat.R, MIP).rgb, rtLandCoat.rgb, rtLandCoat.a) * surface.clearcoat.F;")
swap(SurfaceObject.hlsli 1 "#include \"SurfacePolicy.hlsli\"" "#include \"SurfacePolicy.hlsli\"\n#include \"Bodywork.hlsli\"")
swap(SurfaceObject.hlsli 1 "surface.clearcoat.N = normalize(surface.clearcoat.N);"
    "surface.clearcoat.N = normalize(surface.clearcoat.N + rtCoatBend);\n\tsurface.clearcoat.roughness += .3 * rtCoatDirt;\n\tsurface.clearcoat.factor *= rtCoatShare;")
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
