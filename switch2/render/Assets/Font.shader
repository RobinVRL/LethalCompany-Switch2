Shader "Portable/Font" {
 Properties {
  _MainTex("Atlas", 2D) = "white" {}
  _FaceColor("Face",Color)=(1,1,1,1)
  _FaceDilate("Dilate",Float)=0
  _GradientScale("Scale",Float)=5
  _TextureWidth("Width",Float)=512
  _TextureHeight("Height",Float)=512
  _WeightNormal("Weight",Float)=0
  _WeightBold("Bold",Float)=0.75
  _OutlineSoftness("Softness",Float)=0
  _OutlineWidth("Outline",Float)=0
  _StencilComp("Compare",Float)=8
  _Stencil("Stencil",Float)=0
  _StencilOp("Operation",Float)=0
  _StencilWriteMask("Write",Float)=255
  _StencilReadMask("Read",Float)=255
  _ColorMask("Channels",Float)=15
 }
 SubShader {
  Tags { "Queue"="Transparent" "RenderType"="Transparent" }
  Stencil { Ref [_Stencil] Comp [_StencilComp] Pass [_StencilOp] ReadMask [_StencilReadMask] WriteMask [_StencilWriteMask] }
  Cull Off Lighting Off ZWrite Off ZTest [unity_GUIZTestMode]
  Blend SrcAlpha OneMinusSrcAlpha
  ColorMask [_ColorMask]
  Pass {
   CGPROGRAM
   #pragma vertex vert
   #pragma fragment frag
   #pragma target 3.0
   #include "UnityCG.cginc"
   sampler2D _MainTex;
   half4 _FaceColor;
   half _FaceDilate, _OutlineSoftness;
   struct mesh {float4 p:POSITION; float2 uv:TEXCOORD0; half4 color:COLOR;};
   struct v2f {float4 p:SV_POSITION; float2 uv:TEXCOORD0; half4 color:COLOR;};
   v2f vert(mesh v) { v2f o; o.p=UnityObjectToClipPos(v.p);o.uv=v.uv;o.color=v.color*_FaceColor;return o; }
   half4 frag(v2f i):SV_Target {
      half d=tex2D(_MainTex,i.uv).a+_FaceDilate*0.5;
      half edge=max(0.005,fwidth(d)*0.6)+saturate(_OutlineSoftness)*0.25;
      return half4(i.color.rgb,i.color.a*smoothstep(0.5-edge,0.5+edge,d));
   }
   ENDCG
  }
 }
}
