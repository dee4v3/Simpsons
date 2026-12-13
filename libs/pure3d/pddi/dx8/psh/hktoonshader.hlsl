//=============================================================================
// hktoonshader.hlsl
//
// HK toon pixel shader (compile as ps_2_0). Adds the toon lighting ramp to
// the vertex lighting to give hard-edged toon shading.
//
// HLSL translation of the original ps.1.1 shader (vsh/old/hktoonshader.psh).
// Each step mirrors the original assembly; the matching instructions are
// quoted in the comments.
//
// Reference only: nothing compiles or loads this file. The original used its
// pixel shader only when TOON_USE_PS was defined in shaders/hktoonshader.cpp,
// which it never was; d3dHKToonShader::SetPass gets a similar result from
// fixed-function texture stages instead. The TOON_USE_PS code there is still
// DX8 (it expects the deleted hktoonshaderPixelShaderTokens array), so turning
// it on would also mean compiling this file as ps_2_0 at run time. Pair it
// with a vs_2_0 vertex shader (skin_hktoon or skin_onebone_hktoon).
//
//     result = c1 * toon * base + c1 * base * diffuse
//
// Inputs (from skin_hktoon / skin_onebone_hktoon):
//   COLOR0      vertex-lit diffuse colour (v0)
//   TEXCOORD0   base texture UV (t0)
//   TEXCOORD1   toon ramp coordinate: .x = lighting intensity, .y = 0 (t1)
//
// Samplers (set by d3dHKToonShader::SetPass):
//   s0          base texture
//   s1          toon lighting ramp (clamped, unfiltered)
//
// Constant registers (uploaded by d3dHKToonShader::PreRender):
//   c0          0.7 on all channels; uploaded but not read by this shader
//   c1          0.6 on all channels; toon scale
//=============================================================================

//-----------------------------------------------------------------------------
// Constant registers and samplers
//-----------------------------------------------------------------------------

float4    g_ToonScale     : register(c1);

sampler2D BaseMap         : register(s0);
sampler2D ToonLightingMap : register(s1);

//-----------------------------------------------------------------------------
// Pixel input
//-----------------------------------------------------------------------------

struct PS_INPUT
{
    float4 Diffuse   : COLOR0;      // v0
    float2 BaseCoord : TEXCOORD0;   // t0
    float2 ToonCoord : TEXCOORD1;   // t1
};

//-----------------------------------------------------------------------------
// main
//-----------------------------------------------------------------------------
float4 main(PS_INPUT input) : COLOR0
{
    //     tex t0                    ; base map, texture coordinate set 0
    //     tex t1                    ; toon lighting map, texture coordinate set 1
    float4 baseColour = tex2D(BaseMap, input.BaseCoord);
    float4 toonLight  = tex2D(ToonLightingMap, input.ToonCoord);

    //     mul r0, t1, t0            ; toon * base
    //     mul r0, r0, c1            ; scaled by the toon scale
    float4 result = toonLight * baseColour;
    result = result * g_ToonScale;

    //     mul r1, t0, v0            ; base * vertex lighting
    //     mad r0, c1, r1, r0        ; scaled and added
    float4 litBase = baseColour * input.Diffuse;
    result = g_ToonScale * litBase + result;

    // The original left base-texture alpha switched off:
    //     ; mov r0.a, t0.a          ; TODO turn this on for character alpha

    // ps.1.1 clamps its output colour to [0, 1]
    return saturate(result);
}
