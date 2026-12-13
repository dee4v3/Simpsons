//=============================================================================
// Copyright (c) 2002 Radical Games Ltd.  All rights reserved.
//=============================================================================

#ifndef _VERTPROG_HPP_
#define _VERTPROG_HPP_

#include "../pddienum.hpp"
#include "direct3d.hpp"
#include "context.hpp"
#include "display.hpp"

const int maxPrograms = 32;
const int maxTemplates = 16;
const int maxElementCount = 64;

class d3dContext;
class d3dShader;

//-----------------------------------------------------------------------------
// d3dVertexProgram
//
// One vertex format drawn with one vertex shader (or with fixed-function
// vertex processing). In DX8 the vertex declaration was part of the vertex
// shader handle; in DX9 they are separate objects, so Bind() sets both before
// each draw.
//-----------------------------------------------------------------------------
class d3dVertexProgram
{
public:
    unsigned GetStride(void) { return stride; }
    unsigned GetFormat(void) { return vertexFormat; }
    unsigned GetAuxFormat(void) { return vertexFormatAux; }
    pddiPrimType GetPrimType(void) { return primType; }

    // The vertex shader, created on first use. NULL means fixed-function
    // vertex processing, which every buffer without a named vertex shader uses.
    // (The original made those a DX8 shader handle with a declaration and no
    // tokens.)
    IDirect3DVertexShader9* GetD3DVS(void)
    {
        if (!vertexShader && shaderTokens) // need to rebuild
        {
            LPDIRECT3DDEVICE9 device = context->GetDisplay()->GetD3DDevice();
            DDVERIFY(device->CreateVertexShader(shaderTokens, &vertexShader));
            PDDIASSERT(vertexShader && "Invalid vertex shader handle");
        }
        return vertexShader;
    }

    // The vertex declaration for this format, created on first use
    IDirect3DVertexDeclaration9* GetVertexDeclaration(void)
    {
        if (!vertexDeclaration)
        {
            LPDIRECT3DDEVICE9 device = context->GetDisplay()->GetD3DDevice();
            DDVERIFY(device->CreateVertexDeclaration(elements, &vertexDeclaration));
        }
        PDDIASSERT(vertexDeclaration && "Invalid vertex declaration");
        return vertexDeclaration;
    }

    // Sets this program's vertex declaration and vertex shader for the next draw
    void Bind(LPDIRECT3DDEVICE9 device)
    {
        device->SetVertexDeclaration(GetVertexDeclaration());
        device->SetVertexShader(GetD3DVS());
    }

    virtual void Setup(d3dContext* c, d3dShader*) { context = c; }

    d3dVertexProgram()
    {
        vertexShader = NULL;
        vertexDeclaration = NULL;
        shaderTokens = NULL;
    }

    ~d3dVertexProgram()
    {
        if (vertexShader) vertexShader->Release();
        if (vertexDeclaration) vertexDeclaration->Release();
    }

protected:
    friend class d3dVertexProgramManager;

    void SetData(pddiPrimType pr, unsigned vf, unsigned vfa, unsigned s)
    {
        primType = pr;
        vertexFormat = vf;
        vertexFormatAux = vfa;
        stride = s;
    }

    // tokens: vs_2_0 bytecode owned by d3dVertexProgramManager, or NULL for
    // fixed function. elementArray must end with D3DDECL_END().
    void SetShaderData(const DWORD* tokens, const D3DVERTEXELEMENT9* elementArray, int elementCount)
    {
        PDDIASSERT(elementCount <= maxElementCount);
        shaderTokens = tokens;
        memcpy(elements, elementArray, elementCount * sizeof(D3DVERTEXELEMENT9));
    }

    pddiPrimType primType;

    unsigned vertexFormat;
    unsigned vertexFormatAux;
    unsigned stride;

    IDirect3DVertexShader9* vertexShader;
    IDirect3DVertexDeclaration9* vertexDeclaration;

    // info needed to rebuild the DX9 objects
    const DWORD* shaderTokens;
    D3DVERTEXELEMENT9 elements[maxElementCount];
    d3dContext* context;
};

//-----------------------------------------------------------------------------
// d3dVertexProgramManager
//
// Named vertex shaders ("templates") and the programs built from them, one per
// vertex format. The skin shaders are compiled into the DLL: see vertprog.cpp.
//-----------------------------------------------------------------------------
class d3dVertexProgramManager
{
public:
    d3dVertexProgramManager(d3dContext* c);
    ~d3dVertexProgramManager();

    // Registers a vertex shader by name. Only the shaders built into the DLL
    // exist, so this cannot add a new one.
    void AddVertexProgram(const char* name);

    // Gets (or creates) the program for a shader name and vertex format. An
    // unknown name gets fixed-function vertex processing, as in the original.
    d3dVertexProgram* GetVertexProgram(const char* name, pddiPrimType primType, unsigned format, unsigned aux);

    // Releases every shader and declaration; they are recreated on next use
    void Reset(void);

protected:
    // Adds a named template. bytecode is fxc output, or NULL for fixed function.
    void AddTemplate(const char* name, const BYTE* bytecode, unsigned size);

    d3dContext* context;
    unsigned nTemplates;

    struct Template
    {
        unsigned name;
        DWORD* shaderTokens;    // DWORD-aligned copy of the bytecode; NULL = fixed function
        int nPrograms;
        d3dVertexProgram programs[maxPrograms];
    } vsTemplates[maxTemplates];
};

#endif
