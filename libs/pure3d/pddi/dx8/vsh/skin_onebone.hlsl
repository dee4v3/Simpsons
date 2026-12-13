//=============================================================================
// skin_onebone.hlsl
//
// One-bone skinned vertex shader (compile as vs_2_0).
//
// HLSL translation of the original vs.1.1 shader (vsh/old/skin_onebone.vsh).
// Each step mirrors the original assembly, quirks included, so meshes light
// exactly as they did in the original game. The matching assembly is quoted
// in the comments.
//
// The PC build never selects this shader: d3dPrimBuffer::Create in prim.cpp
// always picks skin_hktoon or skin_onebone_hktoon. It is kept, like the
// original, for anything that asks for "skin_onebone" by name.
//
// Inputs (vertex declaration built in d3dVertexProgramManager::GetVertexProgram):
//   POSITION      float3    object-space position (w expands to 1)
//   BLENDINDICES  D3DCOLOR  .x = palette register offset (bone * 3)
//                           (see SkinIndices in prim.cpp)
//   NORMAL        float3    object-space normal
//   TEXCOORD0     float2    base texture UV (expands to u, v, 0, 1)
//
// Outputs:
//   POSITION      clip-space position
//   COLOR0        lit diffuse colour, clamped to 1 at the top
//   COLOR1        always 0 (no specular)
//   TEXCOORD0     base texture UV, passed through
//   FOG           camera-space z (only this skin shader writes fog)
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
    float  Fog          : FOG;              // oFog.x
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
    // Palette offset
    //     mul r0.x, v2.x, c0.z
    //     mov a0.x, r0.x
    // The index byte already holds bone * 3, a register offset. vs.1.1
    // 'mov a0.x' rounds down, which is why the engine scales by 256 instead of
    // 255: byte / 255 * 256 = byte + byte / 255, which rounds down to byte.
    // The int conversion here rounds down the same way.
    //-------------------------------------------------------------------------
    int paletteOffset = (int)(input.BlendIndices.x * INDEX_SCALE);

    //-------------------------------------------------------------------------
    // Object space to camera space
    //     mov r10.w, c0.y
    //     dp4 r10.xyz ...           ; TransformPosition
    //     dp3 r11.xyz ...           ; TransformNormal
    // The normal is NOT normalized, as in the original, so any scale in the
    // bone matrix carries into the lighting.
    //-------------------------------------------------------------------------
    float4 cameraPosition;
    cameraPosition.w   = CONST_ONE;
    cameraPosition.xyz = TransformPosition(input.Position, paletteOffset);

    float3 cameraNormal = TransformNormal(input.Normal.xyz, paletteOffset);

    //-------------------------------------------------------------------------
    // Projection
    //     dp4 oPos.x, r10, c2  (through c5 for oPos.w)
    //-------------------------------------------------------------------------
    output.Position = float4(dot(cameraPosition, g_Projection[0]),
                             dot(cameraPosition, g_Projection[1]),
                             dot(cameraPosition, g_Projection[2]),
                             dot(cameraPosition, g_Projection[3]));

    //-------------------------------------------------------------------------
    // Fog: camera-space z
    //     mov oFog.x, r10.z
    // The game uses table (per-pixel) fog, which ignores this value, but the
    // original writes it, so this does too.
    //-------------------------------------------------------------------------
    output.Fog = cameraPosition.z;

    //-------------------------------------------------------------------------
    // Lighting: emissive + ambient, then four directional lights
    //     mov r8, c8
    //-------------------------------------------------------------------------
    float4 colour = g_MaterialEmissive;
    colour = AddDirectionalLight(colour, cameraNormal, g_Light0Direction, g_Light0Colour);
    colour = AddDirectionalLight(colour, cameraNormal, g_Light1Direction, g_Light1Colour);
    colour = AddDirectionalLight(colour, cameraNormal, g_Light2Direction, g_Light2Colour);
    colour = AddDirectionalLight(colour, cameraNormal, g_Light3Direction, g_Light3Colour);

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

    return output;
}
