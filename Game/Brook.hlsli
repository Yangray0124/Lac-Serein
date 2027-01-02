// The stream of the maple pass, drawn over its bed. Tools/momiji.py knows how deep the water is at every place, so shallow water shows the gravel
// below it and the edge needs no line. Vertex colour holds the direction of the current and how steeply it falls, the picture coordinates hold the
// depth in metres, the white water that boulders make, and the place along and across the stream. A depth below -5 marks the still basins of the baths.
#if defined(TRANSPARENT) && defined(TERRAINBLENDED) && defined(OBJECTSHADER_USE_UVSETS)
[branch] if(material.userdata.x==0x5354524du) {
    #define RT_LEAVES(v) lerp(lerp(float3(.030,.040,.016),float3(.165,.100,.021),smoothstep(.30,.45,v)),float3(.150,.036,.011),smoothstep(.50,.66,v))
    const bool still=uvsets.x<-5;
    const float2 along=normalize(input.color.rg*2-1+1e-4), over=float2(-along.y,along.x);
    // Boulders and ledges below break up the line where the water begins to fall.
    const float deep=still?.55:uvsets.x, fast=still?0:saturate(input.color.b*(.55+.9*rtNoise(surface.P.xz*.42))), stones=still?0:saturate(uvsets.y);
    const float force=saturate(1.15*fast+.85*stones), close_=1-smoothstep(45,210,dist);
    // Two copies of the ripples ride on the current and take turns, so nothing is ever drawn out. Both keep the same time everywhere and only go
    // further where the water falls, or the ripples would curl up into rings.
    const float time=GetTime()*.55, ride=still?.25:lerp(1.1,4.0,saturate(input.color.b));
    float2 lean=0; float white=0, tall=0, bubbles=.5*(1-close_);
    [unroll] for(int k=0;k<2;++k) {
        const float turn=frac(time+k*.5), share=1-abs(turn*2-1);
        const float2 q=uvsets.zw-float2((turn-.5)*ride,0)+k*17.3;
        static const float2 size[3]={float2(.42,1.05),float2(1.5,2.9),float2(4.9,6.7)};
        static const float power[3]={.50,.33,.17};
        [unroll] for(int j=0;j<3;++j) {
            const float2 at=q*size[j]+j*9.1, d=float2(.12,0);
            const float here=rtNoise(at);
            [branch] if(j==0 || close_>0) lean+=share*power[j]*(j?close_:1)*(float2(rtNoise(at+d.xy),rtNoise(at+d.yx))-here)/.12*size[j];
            tall+=share*power[j]*here;
        }
        // Foam is torn into threads along the current.
        white+=share*(.46*rtNoise(q*float2(.75,2.3)+3)+.34*rtNoise(q*float2(2.6,6.1)));
        [branch] if(close_>0) bubbles+=share*(.6*rtNoise(q*float2(7.3,13.1))+.4*rtNoise(q*float2(17.9,23.7)));
    }
    const float edge=1-smoothstep(.02,.20,deep);
    const float froth=white+.20*lerp(.5,bubbles,close_)+.20*(tall-.5)+.10*edge*fast;
    float foam=smoothstep(lerp(.84,.42,force),lerp(1.04,.74,force),froth)*lerp(.72,.45+.85*bubbles,close_);
    const float2 tilt=(along*lean.x+over*lean.y)*lerp(.015,.085,saturate(force*1.2))*(still?.5:1);
    // The engine turns the normal of a back face down. Water looks up from both sides.
    const float3 level=normalize(input.nor)*(input.nor.y<0?-1:1);
    surface.N=normalize(lerp(float3(0,1,0),level,.6)+float3(-tilt.x,0,-tilt.y));
    // Light that comes up again through the water has lost its red first. What is left of the ground shows through.
    const float facing=saturate(dot(surface.N,surface.V)), down=sqrt(1-(1-facing*facing)/1.77);
    const float path=max(deep,0)/down;
    float3 body=lerp(float3(.048,.064,.038),float3(.013,.044,.034),smoothstep(.1,1.5,deep));
    float cover=1-.93*exp(-path*(still?1.9:.78));
    const float mirror=.02+.98*pow(1-facing,5);
    cover=1-(1-cover)*(1-mirror);
    // Red leaves gather in the slack water along the banks.
    const float heap=still?0:smoothstep(.60,.80,rtNoise(surface.P.xz*.9))*(1-smoothstep(.12,.45,deep))*(1-smoothstep(.1,.35,force));
    float speck=0;
    [branch] if(heap>0 && dist<160) speck=step(.60,rtNoise(surface.P.xz*17))*heap;
    surface.baseColor.rgb=lerp(lerp(body,float3(.56,.61,.62),saturate(foam)),RT_LEAVES(.36+.4*rtNoise(surface.P.xz*3.3)),speck);
    surface.baseColor.a=saturate(max(cover,max(saturate(foam)*.90,speck))*(still?1:smoothstep(0,.07,deep+.03*(tall-.5))));
    surfaceMap.g=lerp(lerp(.06+.09*force,.26,smoothstep(30,300,dist)),.65,max(foam,speck));
    surfaceMap.b=0;
    // Low rays meet the wood on both banks instead of the sky.
    const float3 R=reflect(-surface.V,surface.N), sky=GetAmbient(float3(0,1,0)), sun=GetSunColor()*(1-.7*GetZenithColor().y)/PI;
    const float2 way=float2(atan2(R.x,R.z)*6,R.y*9);
    const float crowns=rtNoise(way*1.1+surface.P.xz*.02);
    // The trees reach high on both sides, but up and down the stream there is open sky.
    const float across=abs(dot(normalize(R.xz+1e-4),over)), top=lerp(.42,.85,across);
    const float wood=1-smoothstep(top-.26,top+.20,R.y+.26*(rtNoise(way*.8+surface.P.xz*.02)-.5));
    // Much of what shows is trunks and shade below the crowns.
    const float3 leaves=lerp(float3(.026,.030,.016),RT_LEAVES(.20+.46*crowns),.30+.45*crowns);
    rtLandBase=float4(leaves*(.45+.9*crowns)*(sun*(.34+.40*saturate(GetSunDirection().y))+sky*.85),wood*(still?.55:.92));
    #undef RT_LEAVES
}
#endif
