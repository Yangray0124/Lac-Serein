// Motion blur for driving, in place of the middle part of motionblurCS.hlsl.
// Game/Race.h leaves the place of the car in the unused colour of the rain: x, height, z and the way it points.
// The car and the ground around it stay sharp. The streaks grow with the distance from it and are full at the sides.
// The engine mixes everything near a fast pixel into slow ones as well. Here a pixel spreads only as far as it moves itself.
	const float share=motionblur_strength/128;
	const float2 size=postprocess.resolution;
	const float4 car=GetWeather().rain_color;
	float2 heading;
	sincos(car.w,heading.x,heading.y);
#define RT_FREE(uv_,out_) { \
		const float3 at=reconstruct_position(uv_,texture_depth.SampleLevel(sampler_point_clamp,uv_,0))-car.xyz; \
		const float3 side=float3(abs(at.x*heading.y-at.z*heading.x)-1.1,max(at.y-1.2,-at.y-.4),abs(at.x*heading.x+at.z*heading.y)-2.8); \
		out_=smoothstep(1.2,9,length(max(side,0))); }
	const float4 center=input[pixel];
	color=center;
	float free;
	RT_FREE(uv,free)
	const float2 way=neighborhoodmax[(pixel+(dither((float2)pixel)-.5)*16)/MOTIONBLUR_TILESIZE]*share*free;
	const float reach=length(way*size);
	[branch] if(reach>.75) {
		const float depth=texture_lineardepth.SampleLevel(sampler_point_clamp,uv,0)*GetCamera().z_far;
		const float mine=length(texture_velocity.SampleLevel(sampler_point_clamp,uv,0).xy*size)*share*free*.5;
		const float start=blue_noise(pixel).x;
		float4 sum=0;
		[loop] for(int i=0;i<14;i++) {
			const float t=(i+start)/14-.5;
			const float2 there=GetCamera().clamp_uv_to_scissor(uv+way*t);
			const float off=abs(t)*reach;
			const float far_=texture_lineardepth.SampleLevel(sampler_point_clamp,there,0)*GetCamera().z_far;
			float loose;
			RT_FREE(there,loose)
			const float its=length(texture_velocity.SampleLevel(sampler_point_clamp,there,0).xy*size)*share*loose*.5;
			// Whatever is in front spreads by its own movement, whatever is behind shows as far as this pixel moves.
			const float front=saturate(.5+(depth-far_)/(.04*depth+.1));
			const float weight=(front*saturate(its-off+1)+(1-front)*saturate(mine-off+1))*saturate(loose*25);
			sum+=float4(input.SampleLevel(sampler_linear_clamp,there,0).rgb,1)*weight;
		}
		sum/=14;
		color.rgb=sum.rgb+(1-sum.a)*center.rgb;
	}
#undef RT_FREE
