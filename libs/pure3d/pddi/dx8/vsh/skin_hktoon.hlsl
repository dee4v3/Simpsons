//=============================================================================
// skin_hktoon.hlsl
//
// Three-bone skinned vertex shader for the HK toon shader (compile as vs_2_0).
//
// HLSL translation of the original vs.1.1 shader (vsh/old/skin_hktoon.vsh).
// Each step mirrors the original assembly, quirks included, so characters
// light exactly as they did in the original game. The matching assembly is
// quoted in the comments.
//
// The PC build uses this shader for every skinned mesh that has blend
// weights (see d3dPrimBuffer::Create in prim.cpp).
//
// Inputs (vertex declaration built in d3dVertexProgramManager::GetVertexProgram):
//   POSITION      float3    object-space position (w expands to 1)
//   BLENDWEIGHT   float3    .x = joint 1 weight, .y = joint 2 weight;
//                           joint 3 gets 1 - (.x + .y); .z is not read
//   BLENDINDICES  D3DCOLOR  palette register offsets (bone * 3) for
//                           joints 1-3 in .x/.y/.z (see SkinIndices in prim.cpp)
//   NORMAL        float3    object-space normal
//   TEXCOORD0     float2    base texture UV (expands to u, v, 0, 1)
//
// Outputs:
//   POSITION      clip-space position
//   COLOR0        lit diffuse colour, clamped to 1 at the top
//   COLOR1        always 0 (no specular)
//   TEXCOORD0     base texture UV, passed through
//   TEXCOORD1     .x = toon lighting intensity, .y = 0
//
// Constant registers (uploaded by d3dContext::LoadSkinConstants and
// d3dExtHardwareSkinning::SetMatrix in context.cpp):
//   c0        (0, 1, palette index scale, 0.5). The engine uploads 256 as the
//             index scale; the original header comment says 255.
//   c2-c5     projection matrix, transposed (one dp4 per output component)
//   c6        material diffuse colour
//   c7        material specular (power in w); not read by this shader
//   c8        material emissive + ambient
//   c9, c10   light 0 direction, colour
//   c11, c12  light 1 direction, colour
//   c13, c14  light 2 direction, colour
//   c15, c16  light 3 direction, colour
//   c17+      matrix palette: 3 registers per bone, the rows of the
//             transposed bone-to-camera matrix
//
// Every 0 and 1 comes from c0, as in the original, so the compiler adds no
// literal constant (def) registers of its own.
//=============================================================================

//-----------------------------------------------------------------------------
// Constant registers
//-----------------------------------------------------------------------------

// Bones one primitive buffer may use (d3dExtHardwareSkinning::MaxMatrixPaletteSize)
#define MAX_PALETTE_BONES       25

// Registers each bone matrix takes in the palette (3 rows of 4 floats)
#define REGISTERS_PER_BONE      3

float4 g_Constants                : register(c0);
float4 g_Projection[4]            : register(c2);
float4 g_MaterialDiffuse          : register(c6);
float4 g_MaterialEmissive         : register(c8);
float4 g_Light0Direction          : register(c9);
float4 g_Light0Colour             : register(c10);
float4 g_Light1Direction          : register(c11);
float4 g_Light1Colour             : register(c12);
float4 g_Light2Direction          : register(c13);
float4 g_Light2Colour             : register(c14);
float4 g_Light3Direction          : register(c15);
float4 g_Light3Colour             : register(c16);
float4 g_MatrixPalette[MAX_PALETTE_BONES * REGISTERS_PER_BONE] : register(c17);

// Named parts of c0, used wherever the original assembly reads c0
#define CONST_ZERO              g_Constants.x
#define CONST_ONE               g_Constants.y
#define INDEX_SCALE             g_Constants.z

//-----------------------------------------------------------------------------
// Vertex input and output
// The v#/o# comments name the original vs.1.1 registers. vs_2_0 binds inputs
// by semantic, so the compiled shader may number them differently.
//-----------------------------------------------------------------------------

struct VS_INPUT
{
    float4 Position     : POSITION;         // v0
    float4 BlendWeights : BLENDWEIGHT;      // v1
    float4 BlendIndices : BLENDINDICES;     // v2
    float4 Normal       : NORMAL;           // v3
    float4 TexCoord0    : TEXCOORD0;        // v7
};

struct VS_OUTPUT
{
    float4 Position     : POSITION;         // oPos
    float4 Diffuse      : COLOR0;           // oD0
    float4 Specular     : COLOR1;           // oD1
    float4 TexCoord0    : TEXCOORD0;        // oT0
    float2 ToonCoord    : TEXCOORD1;        // oT1.xy
};

//-----------------------------------------------------------------------------
// TransformPosition
//
// Transforms a position by the palette matrix at register offset 'offset'.
//     dp4 r.x, v0, c[a0.x + 17]
//     dp4 r.y, v0, c[a0.x + 18]
//     dp4 r.z, v0, c[a0.x + 19]
//-----------------------------------------------------------------------------
float3 TransformPosition(float4 position, int offset)
{
    return float3(dot(position, g_MatrixPalette[offset]),
                  dot(position, g_MatrixPalette[offset + 1]),
                  dot(position, g_MatrixPalette[offset + 2]));
}

//-----------------------------------------------------------------------------
// TransformNormal
//
// Rotates a normal by the palette matrix at register offset 'offset'
// (dp3, so the translation column is ignored).
//     dp3 r.x, v3, c[a0.x + 17]
//     dp3 r.y, v3, c[a0.x + 18]
//     dp3 r.z, v3, c[a0.x + 19]
//-----------------------------------------------------------------------------
float3 TransformNormal(float3 normal, int offset)
{
    return float3(dot(normal, g_MatrixPalette[offset].xyz),
                  dot(normal, g_MatrixPalette[offset + 1].xyz),
                  dot(normal, g_MatrixPalette[offset + 2].xyz));
}

//-----------------------------------------------------------------------------
// AddDirectionalLight
//
// Adds one directional light's diffuse term to the running colour, in the
// same order as the original:
//     dp3 r0, r11, -c9          ; facing = N . -direction
//     mul r1, r0.x, c10         ; scale the light colour
//     max r1, c0.x, r1          ; clamp each channel at 0
//     mad r8, r1, c6, r8        ; colour += clamped * material diffuse
// The clamp comes after scaling by the light colour and covers all four
// channels, so the light's alpha also feeds the result's alpha.
//-----------------------------------------------------------------------------
float4 AddDirectionalLight(float4 colour, float3 normal, float4 lightDirection, float4 lightColour)
{
    float  facing       = dot(normal, -lightDirection.xyz);
    float4 contribution = max(CONST_ZERO, facing * lightColour);
    return contribution * g_MaterialDiffuse + colour;
}

//-----------------------------------------------------------------------------
// main
//-----------------------------------------------------------------------------
VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;

    //-------------------------------------------------------------------------
    // Palette offsets
    //     mul r9, v2, c0.z
    //     mov a0.x, r9.x  (then r9.y, r9.z)
    // Each index byte already holds bone * 3, a register offset. vs.1.1
    // 'mov a0.x' rounds down, which is why the engine scales by 256 instead of
    // 255: byte / 255 * 256 = byte + byte / 255, which rounds down to byte.
    // The int conversion here rounds down the same way.
    //-------------------------------------------------------------------------
    int3 paletteOffset = (int3)(input.BlendIndices.xyz * INDEX_SCALE);

    //-------------------------------------------------------------------------
    // Joint 1
    //     mov r0.w, c0.y
    //     dp4 r0.xyz ...            ; TransformPosition
    //     mul r10, v1.x, r0
    //     dp3 r11.xyz ...           ; TransformNormal
    //-------------------------------------------------------------------------
    float4 jointPosition;
    jointPosition.w   = CONST_ONE;
    jointPosition.xyz = TransformPosition(input.Position, paletteOffset.x);

    float4 blendedPosition = input.BlendWeights.x * jointPosition;

    float3 jointNormal0 = TransformNormal(input.Normal.xyz, paletteOffset.x);

    //-------------------------------------------------------------------------
    // Joint 2
    //     dp4 r0.xyz ...
    //     mad r10, v1.y, r0, r10
    //     dp3 r0.xyz ...
    //-------------------------------------------------------------------------
    jointPosition.xyz = TransformPosition(input.Position, paletteOffset.y);
    blendedPosition   = input.BlendWeights.y * jointPosition + blendedPosition;

    float3 jointNormal1 = TransformNormal(input.Normal.xyz, paletteOffset.y);

    //-------------------------------------------------------------------------
    // Blended normal, kept exactly as the original computes it:
    //     add r4, c0.y, -v1.x       ; 1 - weight 1
    //     mad r11, r0, r4, r11      ; normal1 * (1 - weight 1) + normal0
    //     dp3/rsq/mul               ; normalize
    // Joint 1's normal is not scaled by its weight, and joint 3 does not
    // contribute. The original also computes 'mul r2, r11, v1.x' but never
    // uses r2, so it is left out here.
    //-------------------------------------------------------------------------
    float3 blendedNormal = jointNormal1 * (CONST_ONE - input.BlendWeights.x) + jointNormal0;
    blendedNormal = normalize(blendedNormal);

    //-------------------------------------------------------------------------
    // Joint 3, weighted by whatever joints 1 and 2 leave
    //     add r0.x, v1.x, v1.y
    //     sub r6.x, c0.y, r0.x
    //     dp4 r0.xyz ...
    //     mad r10, r6.x, r0, r10
    // r10.w ends up as weight1 + weight2 + weight3, which is 1.
    //-------------------------------------------------------------------------
    float jointWeight2 = CONST_ONE - (input.BlendWeights.x + input.BlendWeights.y);

    jointPosition.xyz = TransformPosition(input.Position, paletteOffset.z);
    blendedPosition   = jointWeight2 * jointPosition + blendedPosition;

    //-------------------------------------------------------------------------
    // Projection
    //     dp4 oPos.x, r10, c2  (through c5 for oPos.w)
    // The original writes no fog value here (its 'mov oFog.x' is commented out).
    //-------------------------------------------------------------------------
    output.Position = float4(dot(blendedPosition, g_Projection[0]),
                             dot(blendedPosition, g_Projection[1]),
                             dot(blendedPosition, g_Projection[2]),
                             dot(blendedPosition, g_Projection[3]));

    //-------------------------------------------------------------------------
    // Lighting: emissive + ambient, then four directional lights
    //     mov r8, c8
    //-------------------------------------------------------------------------
    float4 colour = g_MaterialEmissive;
    colour = AddDirectionalLight(colour, blendedNormal, g_Light0Direction, g_Light0Colour);
    colour = AddDirectionalLight(colour, blendedNormal, g_Light1Direction, g_Light1Colour);
    colour = AddDirectionalLight(colour, blendedNormal, g_Light2Direction, g_Light2Colour);
    colour = AddDirectionalLight(colour, blendedNormal, g_Light3Direction, g_Light3Colour);

    //     min oD0, r8, c0.y         ; clamp the top only
    //     mov r9, c0.x
    //     min oD1, r9, c0.y         ; always 0
    output.Diffuse  = min(colour, CONST_ONE);
    output.Specular = CONST_ZERO;

    //-------------------------------------------------------------------------
    // Texture coordinates
    //     mov oT0, v7
    //-------------------------------------------------------------------------
    output.TexCoord0 = input.TexCoord0;

    //-------------------------------------------------------------------------
    // Toon lighting intensity: the average of the unclamped colour's RGB,
    // clamped to 1 at the top. The original builds 1/3 at run time from c0.
    //     dp3 r1.x, c0.yyy, r8.xyz  ; r + g + b
    //     dp3 r0.x, c0.yyy, c0.yyy  ; 3
    //     rcp r0.x, r0.x            ; 1/3
    //     mul r2.x, r1.x, r0.x
    //     min r2.x, r2.x, c0.y
    //     mov oT1.x, r2.x
    //     mov oT1.y, c0.x
    //-------------------------------------------------------------------------
    float colourSum = dot(g_Constants.yyy, colour.rgb);
    float intensity = colourSum / dot(g_Constants.yyy, g_Constants.yyy);

    output.ToonCoord.x = min(intensity, CONST_ONE);
    output.ToonCoord.y = CONST_ZERO;

    return output;
}
