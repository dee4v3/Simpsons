//=============================================================================
// Copyright (c) 2002 Radical Games Ltd.  All rights reserved.
//=============================================================================

#include "vertprog.hpp"
#include "context.hpp"
#include "display.hpp"
#include "direct3d.hpp"
#include "../pddiext.hpp"
#include "util.hpp"
#include "../base/debug.hpp"
#include "resource.h"
#include <stdio.h>

// vs_2_0 bytecode for the skin shaders, compiled into the DLL. pddidx8.vcxproj
// runs fxc (FxCompile) on each vsh/<name>.hlsl and writes <name>_vsh.h to the
// intermediate directory, declaring <name>VertexShaderTokens. The original
// built vsh/<name>.vsh into vsh/<name>.h token arrays the same way.
#include "skin_vsh.h"
#include "skin_onebone_vsh.h"
#include "skin_hktoon_vsh.h"
#include "skin_onebone_hktoon_vsh.h"

// Hash() - a hashing function that uses the "hashpjw"
// algorithm.  Taken from Dragon book, p436
inline unsigned long Hash(const char* x)
{
    unsigned long h = 0;
    unsigned long g;

    while (*x != 0)
    {
        h = (h << 4) + *x++;
        if ((g = h & 0xf0000000) != 0)
        {
            h = (h ^ (g >> 24)) ^ g;
        }
    }
    return h;
}

d3dVertexProgramManager::d3dVertexProgramManager(d3dContext* c)
{
    context = c;
    nTemplates = 0;

    // Template 0 is fixed-function vertex processing: every buffer that does
    // not name a vertex shader uses it
    AddTemplate("", NULL, 0);

    // The same four skin shaders the original built in (its VSH_TEST path).
    // projtex is left out: the original never loaded it, and nothing asks for
    // it by name (the projected-texture shader's type is "texproj").
    AddTemplate("skin",                skinVertexShaderTokens,                sizeof(skinVertexShaderTokens));
    AddTemplate("skin_onebone",        skin_oneboneVertexShaderTokens,        sizeof(skin_oneboneVertexShaderTokens));
    AddTemplate("skin_hktoon",         skin_hktoonVertexShaderTokens,         sizeof(skin_hktoonVertexShaderTokens));
    AddTemplate("skin_onebone_hktoon", skin_onebone_hktoonVertexShaderTokens, sizeof(skin_onebone_hktoonVertexShaderTokens));
}

d3dVertexProgramManager::~d3dVertexProgramManager()
{
    for (unsigned i = 0; i < nTemplates; i++)
    {
        delete[] vsTemplates[i].shaderTokens;
    }
}

void d3dVertexProgramManager::AddTemplate(const char* name, const BYTE* bytecode, unsigned size)
{
    PDDIASSERT(nTemplates < (unsigned)maxTemplates);

    Template& entry = vsTemplates[nTemplates];
    entry.name = Hash(name);
    entry.shaderTokens = NULL;
    entry.nPrograms = 0;

    if (bytecode)
    {
        // fxc writes the bytecode as a BYTE array, but D3D9 reads shader
        // tokens as DWORDs, so keep a DWORD-aligned copy
        entry.shaderTokens = new DWORD[(size + sizeof(DWORD) - 1) / sizeof(DWORD)];
        memcpy(entry.shaderTokens, bytecode, size);
    }

    nTemplates++;
}

void d3dVertexProgramManager::Reset(void)
{
    for (unsigned i = 0; i < nTemplates; i++)
    {
        for (int j = 0; j < vsTemplates[i].nPrograms; j++)
        {
            // Release DX9 objects so they can be recreated
            if (vsTemplates[i].programs[j].vertexShader)
            {
                vsTemplates[i].programs[j].vertexShader->Release();
                vsTemplates[i].programs[j].vertexShader = NULL;
            }

            if (vsTemplates[i].programs[j].vertexDeclaration)
            {
                vsTemplates[i].programs[j].vertexDeclaration->Release();
                vsTemplates[i].programs[j].vertexDeclaration = NULL;
            }
        }
    }
}

d3dVertexProgram* d3dVertexProgramManager::GetVertexProgram(const char* name, pddiPrimType primType, unsigned vertexMask, unsigned aux)
{
    Template* base = &vsTemplates[0];
    unsigned id = Hash(name);
    bool compressed = (aux & pddiExtVertexProgram::COMPRESSED) != 0;

    // Find the template with the matching name
    for (unsigned i = 0; i < nTemplates; i++)
    {
        if (vsTemplates[i].name == id)
        {
            base = &vsTemplates[i];
            break;
        }
    }

    // Look for an existing program with the same parameters
    for (unsigned i = 0; i < (unsigned)base->nPrograms; i++)
    {
        if ((primType == base->programs[i].GetPrimType()) &&
            (vertexMask == base->programs[i].GetFormat()) &&
            (aux == base->programs[i].GetAuxFormat()))
        {
            return &base->programs[i];
        }
    }

    // No matching program found, create a new one
    PDDIASSERT(base->nPrograms < maxPrograms);
    d3dVertexProgram* program = &base->programs[base->nPrograms];
    program->Setup(context, NULL);
    base->nPrograms++;

    // Build DX9 vertex declaration elements from the vertex format mask
    D3DVERTEXELEMENT9 elements[maxElementCount];
    int elementCount = 0;
    unsigned stride = 0;

    // Position is always first
    elements[elementCount].Stream = 0;
    elements[elementCount].Offset = stride;
    elements[elementCount].Type = D3DDECLTYPE_FLOAT3;
    elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
    elements[elementCount].Usage = D3DDECLUSAGE_POSITION;
    elements[elementCount].UsageIndex = 0;
    elementCount++;
    stride += 12; // 3 floats = 12 bytes

    // Blend weights (if present)
    if (vertexMask & PDDI_V_WEIGHTS)
    {
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_FLOAT3;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_BLENDWEIGHT;
        elements[elementCount].UsageIndex = 0;
        elementCount++;
        stride += 12; // 3 floats = 12 bytes
    }

    // Blend indices (if present)
    if (vertexMask & PDDI_V_INDICES)
    {
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_D3DCOLOR;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_BLENDINDICES;
        elements[elementCount].UsageIndex = 0;
        elementCount++;
        stride += 4; // D3DCOLOR = 4 bytes
    }

    // Normal (if present)
    if (vertexMask & PDDI_V_NORMAL)
    {
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_FLOAT3;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_NORMAL;
        elements[elementCount].UsageIndex = 0;
        elementCount++;
        stride += 12; // 3 floats = 12 bytes
    }

    // Diffuse color (if present)
    if (vertexMask & PDDI_V_COLOUR)
    {
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_D3DCOLOR;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_COLOR;
        elements[elementCount].UsageIndex = 0;
        elementCount++;
        stride += 4; // D3DCOLOR = 4 bytes
    }

    // Both diffuse and specular color (if present)
    if (vertexMask & PDDI_V_COLOUR2)
    {
        // Diffuse color
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_D3DCOLOR;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_COLOR;
        elements[elementCount].UsageIndex = 0;
        elementCount++;
        stride += 4; // D3DCOLOR = 4 bytes

        // Specular color
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_D3DCOLOR;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_COLOR;
        elements[elementCount].UsageIndex = 1;
        elementCount++;
        stride += 4; // D3DCOLOR = 4 bytes
    }
    // Just specular color (if present)
    else if (vertexMask & PDDI_V_SPECULAR)
    {
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_D3DCOLOR;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_COLOR;
        elements[elementCount].UsageIndex = 1;
        elementCount++;
        stride += 4; // D3DCOLOR = 4 bytes
    }

    // Texture coordinates
    unsigned uvCount = vertexMask & 0xf;
    for (unsigned i = 0; i < uvCount; i++)
    {
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_FLOAT2;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_TEXCOORD;
        elements[elementCount].UsageIndex = i;
        elementCount++;
        stride += 8; // 2 floats = 8 bytes
    }

    // Point size (if present)
    // Size and W go to texture coordinates 7 and 6, the registers the original
    // DX8 declaration used (v14 and v13). Fixed-function processing ignores
    // them there; declaring size as PSIZE would make fixed function replace
    // D3DRS_POINTSIZE with a per-vertex size that nothing writes.
    if (vertexMask & PDDI_V_SIZE)
    {
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_FLOAT1;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_TEXCOORD;
        elements[elementCount].UsageIndex = 7;
        elementCount++;
        stride += 4; // 1 float = 4 bytes
    }

    // W coordinate (if present)
    if (vertexMask & PDDI_V_W)
    {
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_FLOAT1;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_TEXCOORD;
        elements[elementCount].UsageIndex = 6;
        elementCount++;
        stride += 4; // 1 float = 4 bytes
    }

    // Binormal (if present)
    if (vertexMask & PDDI_V_BINORMAL)
    {
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_FLOAT3;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_BINORMAL;
        elements[elementCount].UsageIndex = 0;
        elementCount++;
        stride += 12; // 3 floats = 12 bytes
    }

    // Tangent (if present)
    if (vertexMask & PDDI_V_TANGENT)
    {
        elements[elementCount].Stream = 0;
        elements[elementCount].Offset = stride;
        elements[elementCount].Type = D3DDECLTYPE_FLOAT3;
        elements[elementCount].Method = D3DDECLMETHOD_DEFAULT;
        elements[elementCount].Usage = D3DDECLUSAGE_TANGENT;
        elements[elementCount].UsageIndex = 0;
        elementCount++;
        stride += 12; // 3 floats = 12 bytes
    }

    // Terminate the element array
    D3DVERTEXELEMENT9 endElement = D3DDECL_END();
    elements[elementCount] = endElement;
    elementCount++;

    // Set software vertex processing if required
    DWORD usage = 0;
    if (!context->IsHardwareVertexShader() && (vertexMask & PDDI_V_INDICES))
    {
        usage |= D3DUSAGE_SOFTWAREPROCESSING;
        context->GetDisplay()->GetD3DDevice()->SetSoftwareVertexProcessing(TRUE);
    }

    // Store the program data
    program->SetData(primType, vertexMask, aux, stride);
    program->SetShaderData(base->shaderTokens, elements, elementCount);

    return program;
}

void d3dVertexProgramManager::AddVertexProgram(const char* name)
{
    unsigned id = Hash(name);
    for (unsigned i = 0; i < nTemplates; i++)
    {
        if (vsTemplates[i].name == id)
        {
            // Program already added
            return;
        }
    }

    // Shaders are compiled into the DLL, so there is nothing to load for a
    // new name. GetVertexProgram gives it fixed-function vertex processing.
    char message[256];
    _snprintf_s(message, sizeof(message), _TRUNCATE, "pddidx8: no built-in vertex shader named '%s'\n", name);
    OutputDebugString(message);
}