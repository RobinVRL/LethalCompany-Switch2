Shader "Portable/Overlay" {
 Properties {
  [PerRendererData] _MainTex("Sprite", 2D) = "white" {}
  _Color("Tint",Color) = (1,1,1,1)
  _StencilComp("Compare",Float)=8
  _Stencil("Stencil",Float)=0
  _StencilOp("Operation",Float)=0
  _StencilWriteMask("Write",Float)=255
  _StencilReadMask("Read",Float)=255
  _ColorMask("Channels",Float)=15
 }
 SubShader {
  Tags { "Queue"="Transparent" "RenderType"="Transparent" "CanUseSpriteAtlas"="True"}
  Stencil { Ref [_Stencil] Comp [_StencilComp] Pass [_StencilOp] ReadMask [_StencilReadMask] WriteMask [_StencilWriteMask] }
  Cull Off Lighting Off ZWrite Off ZTest [unity_GUIZTestMode]
  Blend SrcAlpha OneMinusSrcAlpha
  ColorMask [_ColorMask]
  Pass {
   CGPROGRAM
   #pragma vertex vert
   #pragma fragment frag
   #include "UnityCG.cginc"
   sampler2D _MainTex;
   half4 _Color, _TextureSampleAdd;
   struct mesh {float4 p:POSITION; float2 uv:TEXCOORD0; half4 color:COLOR;};
   struct v2f {float4 p:SV_POSITION; float2 uv:TEXCOORD0; half4 color:COLOR;};
   v2f vert(mesh v) { v2f o; o.p=UnityObjectToClipPos(v.p);o.uv=v.uv;o.color=v.color*_Color;return o; }
   half4 frag(v2f i):SV_Target { return (tex2D(_MainTex,i.uv)+_TextureSampleAdd)*i.color; }
   ENDCG
  }
 }
}
