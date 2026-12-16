Shader "Portable/Unlit" {
 Properties {
   [MainTexture] _UnlitColorMap("Screen",2D)="white" {}
   _Color("Tint",Color)=(1,1,1,1)
   _EmissiveColor("Emission",Color)=(0,0,0,0)
   _SurfaceType("Transparent",Float)=0
   _SrcBlend("Source",Float)=1
   _DstBlend("Destination",Float)=0
   _ZWrite("Depth writes",Float)=1
   _CullMode("Cull",Float)=2
   _AlphaCutoff("Cutoff",Float)=0.5
   _AlphaCutoffEnable("Alpha test",Float)=0
 }
 SubShader {
  Tags {"RenderType"="Opaque" "Queue"="Geometry"}
  Pass {
   Cull [_CullMode]
   Blend [_SrcBlend] [_DstBlend]
   ZWrite [_ZWrite]
   CGPROGRAM
   #pragma vertex vert
   #pragma fragment frag
   #pragma target 3.0
   #include "UnityCG.cginc"
     #include "Atmosphere.cginc"
   sampler2D _UnlitColorMap;
   float4 _UnlitColorMap_ST;
   half4 _Color, _EmissiveColor;
   half _AlphaCutoffEnable, _AlphaCutoff, _SurfaceType;
   struct v2f {float4 p:SV_POSITION;float2 uv:TEXCOORD0;float3 world:TEXCOORD1;};
   v2f vert(appdata_base v) {
      v2f o; o.p=UnityObjectToClipPos(v.vertex);
      o.world=mul(unity_ObjectToWorld,v.vertex).xyz;
      o.uv=TRANSFORM_TEX(v.texcoord,_UnlitColorMap);
      return o;
   }
   half4 frag(v2f i):SV_Target {
      half4 c=tex2D(_UnlitColorMap,i.uv)*_Color;
      if (_AlphaCutoffEnable>0.5) clip(c.a-_AlphaCutoff);
      half alpha=_SurfaceType>0.5 ? saturate(c.a) : 1.0;
      return half4(LCAtmosphere(c.rgb+_EmissiveColor.rgb,i.world)*alpha,alpha);
   }
   ENDCG
  }
 }
}
