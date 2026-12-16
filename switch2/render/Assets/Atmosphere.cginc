#ifndef LC_ATMOSPHERE
#define LC_ATMOSPHERE
float4 _LCHaze, _LCHeight, _LCSun, _LCLight;
float4 _LCBox0, _LCBox1, _LCBox2;
float4 _LCSize0, _LCSize1, _LCSize2;
float4 _LCTint0, _LCTint1, _LCTint2;
half _DstBlend;

// Clip the visible camera ray to a local fog box. Positions are relative
// to the eye, so distance only accumulates in front of the visible surface.
void LCVolume(float3 rcpRay, float end, float4 box, float3 extent,
              float3 tint, inout float4 optical)
{
    if (box.w <= 0) return;
    float3 center = box.xyz * rcpRay;
    float3 radius = extent * abs(rcpRay);
    float3 lo = center-radius;
    float3 hi = center+radius;
    float enter = max(_LCHeight.z,max(lo.x,max(lo.y,lo.z)));
    float leave = min(end,min(hi.x,min(hi.y,hi.z)));
    optical += float4(tint,1) * (max(0, leave-enter)*box.w);
}

half3 LCAtmosphere(half3 color, float3 world)
{
    if (_LCHaze.w <= 0) return color;
    float3 eye = _WorldSpaceCameraPos;
    float3 delta = world-eye;
    float d = max(.0001,length(delta));
    if (d <= _LCHeight.z) return color;
    float3 ray = delta/d;
    float3 inv = (step(0,ray)*2-1) / max(abs(ray),.00001);
    float altitude = max(0,(eye.y+world.y)*.5-_LCHeight.x);
    float depth = (d-_LCHeight.z)*_LCHaze.w*exp2(-altitude*_LCHeight.y);
    float4 optical = float4(_LCHaze.rgb,1)*depth;
    LCVolume(inv,d,_LCBox0,_LCSize0.xyz,_LCTint0.rgb,optical);
    LCVolume(inv,d,_LCBox1,_LCSize1.xyz,_LCTint1.rgb,optical);
    LCVolume(inv,d,_LCBox2,_LCSize2.xyz,_LCTint2.rgb,optical);
    float transmission = exp2(-1.442695*optical.w);
    float3 air = optical.rgb/max(.00001,optical.w);
    float glow = saturate(dot(ray,_LCSun.xyz));
    glow *= glow;
    air += float3(1,.78,.48)*(glow*glow*glow*_LCSun.w);
    // Additive effects contribute emitted light only. Material alpha is
    // applied after scattering so transparent glass stays transparent.
    if (abs(_DstBlend-1)<.01) air=0;
    return lerp(air,color,transmission);
}
#endif
