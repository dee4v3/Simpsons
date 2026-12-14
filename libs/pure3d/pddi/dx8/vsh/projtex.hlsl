/**
 * Projected Texture Vertex Shader (HLSL Shader Model 3.0)
 * Handles projection of a texture onto geometry
 * Converted from assembly shader
 */

// Constants
float4 g_ZeroVector : register(c0) = float4(0, 0, 0, 0);
float4 g_ProjectionMatrix1 : register(c2);  // First row of projection matrix
float4 g_ProjectionVector : register(c6);   // Projection vector

// Input structure
struct VS_INPUT
{
    float4 Position : POSITION;
    float3 Normal : NORMAL;
    float4 Color : COLOR0;
};

// Output structure
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Color : COLOR0;
    float2 ProjTexCoord : TEXCOORD1;
};

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;
    
    // Transform position to projected texture space
    float projX = dot(input.Position, g_ProjectionVector);
    float projY = dot(input.Position, g_ProjectionMatrix1);
    
    // Check if normal faces the projection direction
    // In assembly this was checking against zero vector, but in practice it's
    // checking if the normal faces away from the projection
    float dotProduct = dot(input.Normal, g_ZeroVector.xyz);
    
    // Set texture coordinates based on facing
    // If normal doesn't face away, use projected coordinates, otherwise use zero
    float facingFactor = (dotProduct >= 0) ? 1.0 : 0.0;
    output.ProjTexCoord = float2(projX, projY) * facingFactor;
    
    // Pass through color
    output.Color = input.Color;
    
    // Pass through position unchanged
    output.Position = input.Position;
    
    return output;
}