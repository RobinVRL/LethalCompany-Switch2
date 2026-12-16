Shader "Portable/Surface" {
 Properties {
   [MainTexture] _BaseColorMap("Albedo", 2D) = "white" {}
   _Color("Tint",Color) = (1,1,1,1)
   _SurfaceType("Transparent", Float)=0
   _SrcBlend("Source",Float)=1
   _DstBlend("Destination",Float)=0
   _ZWrite("Depth writes",Float)=1
   _CullMode("Cull",Float)=0
   _EmissiveColor("Emission", Color) = (0,0,0,0)
   _AlphaCutoff("Cut", Float) = 0.5
   _AlphaCutoffEnable("Alpha test", Float) = 0
 }
 SubShader {
   Tags {"RenderType"="Opaque" "Queue"="Geometry"}
   Pass {
     Tags {"LightMode"="ForwardBase"}
     Cull [_CullMode]
     ZWrite [_ZWrite]
     Blend [_SrcBlend] [_DstBlend]
     CGPROGRAM
     #pragma vertex vert
     #pragma fragment frag
     #pragma target 3.0
     #include "UnityCG.cginc"
     #include "Atmosphere.cginc"
     #include "Lighting.cginc"
     sampler2D _BaseColorMap;
     float4 _BaseColorMap_ST;
     half4 _Color, _EmissiveColor;
     half _SurfaceType;
     half _AlphaCutoff, _AlphaCutoffEnable;
     struct v2f {float4 p:SV_POSITION; float2 uv:TEXCOORD0; half3 n:TEXCOORD1; float3 world:TEXCOORD2;};
     v2f vert(appdata_base v) {
       v2f o; o.p=UnityObjectToClipPos(v.vertex);
       o.uv=TRANSFORM_TEX(v.texcoord, _BaseColorMap);
       o.world=mul(unity_ObjectToWorld,v.vertex).xyz;
       o.n=UnityObjectToWorldNormal(v.normal);
       return o;
     }
     half4 frag(v2f i):SV_Target {
       half4 albedo=tex2D(_BaseColorMap,i.uv)*_Color;
       if (_AlphaCutoffEnable>0.5) clip(albedo.a-_AlphaCutoff);
       half3 n=normalize(i.n);
       half sky=saturate(0.45+n.y*0.35);
       half key=saturate(dot(n,normalize(UnityWorldSpaceLightDir(i.world)+0.001)));
       float3 eye=_WorldSpaceCameraPos.xyz-i.world;
       half lamp=saturate(dot(n,normalize(eye)))/(1.0+dot(eye,eye)*0.06);
       half2 factors=lerp(half2(1,1),_LCLight.yz,_LCLight.x);
       half3 lighting=(0.18+sky*.30)*factors.x+lamp*.6+key*saturate(_LightColor0.rgb)*factors.y;
       // Saved Lit materials use One / OneMinusSrcAlpha or One / One.
       // Multiply once for either blend. Opaque alphas often carry mask data.
       half alpha=_SurfaceType>0.5 ? saturate(albedo.a) : 1.0;
       return half4(LCAtmosphere(albedo.rgb*lighting+_EmissiveColor.rgb,i.world)*alpha,alpha);
     }
     ENDCG
   }
 }
}
