/*===========================================================================
    dddisplay.hpp
    25-Aug-97 Created by Neall

    Copyright (c)1997, 1998, 1999 Radical Entertainment, Inc.
    All rights reserved.
===========================================================================*/

#ifndef _DISPLAY_HPP
#define _DISPLAY_HPP

#include "../pddi.hpp"
#include "../pddiext.hpp"
#include "direct3d.hpp"
#include "util.hpp"

class d3dSurface;

class d3dDisplay : public pddiDisplay
{
public:
    d3dDisplay(pddiDisplayInfo* info, LPDIRECT3D9);
    virtual ~d3dDisplay();

    // public interface stuff
    virtual long ProcessWindowMessage(void* hWnd, unsigned message, unsigned wParam, long lParam);
    virtual void SetWindowHandle(void* hWnd);
    virtual void* GetWindowHandle();
    
    virtual bool InitDisplay(int x, int y, int bpp);
    virtual bool InitDisplay(const pddiDisplayInit*);

    pddiDisplayInfo* GetDisplayInfo(void) { return displayInfo;}

    virtual int GetHeight() { return displayHeight; }
    virtual int GetWidth()  { return displayWidth; }
    virtual int GetDepth()  { return displayDepth; }
    virtual pddiDisplayMode GetDisplayMode() { return displayMode; }
    virtual int GetNumColourBuffer()         { return nColourBuffer; }
    virtual unsigned GetBufferMask()         { return bufferMask; }

    virtual unsigned GetFreeVideoMem();
    virtual unsigned GetFreeTextureMem();

    virtual void SwapBuffers(void);

    unsigned Screenshot(pddiColour* buffer, int nBytes);
    unsigned Screenshot(pddiColour* buffer, int nBytes, const pddiRect& rectangle, pddiBuffer source = PDDI_BUFFER_FRONT);

	void Snapshot(void);
	LPDIRECT3DTEXTURE9  GetSnapshotTexture(void) { return snapshot;}

    // class specific stuff
    bool HasReset(void);

    bool              IsHardwareTransform(void) { return hwTrans;}
    bool              IsHardwareVertexShader ( void ){ return hwVertexShader; }
    LPDIRECT3D9       GetD3D(void)       { return d3d;}
    LPDIRECT3DDEVICE9 GetD3DDevice(void) { return d3dDevice;}
    D3DCAPS9*         GetCaps(void)      { return &d3dCaps;}
    D3DFORMAT         GetColourBufferFormat(void) { return colourBufferFormat;}

    void SetGamma(float r, float g, float b);
    void GetGamma(float* r, float* g, float* b);
    HRESULT Reset() { ReleaseParkedDepthSurface(); return d3dDevice->Reset(&d3dpp); };

    // Multisample anti-aliasing actually in effect on the back buffer: 0 when
    // off, otherwise the number of samples (2, 4, 8 or 16). It can be lower
    // than pddiDisplayInit::nSamples asked for, when the hardware cannot
    // multisample the chosen colour and depth formats at that count.
    int GetMultiSampleCount(void) { return multiSampleCount; }

    // Rendering into a texture while multisampling is on (see
    // d3dContext::SetRenderTarget): the multisampled auto depth buffer cannot
    // be bound with a texture target, so the display holds it (one reference)
    // until the back buffer is the target again. Park takes over the caller's
    // reference; Unpark hands it back (NULL when nothing is parked). Every
    // device Reset releases a parked surface first, because Reset fails while
    // the application holds the auto depth buffer, and Reset binds it again.
    void ParkAutoDepthSurface(LPDIRECT3DSURFACE9 depth);
    LPDIRECT3DSURFACE9 UnparkAutoDepthSurface(void);

protected:
    LPDIRECT3D9       d3d;
    LPDIRECT3DDEVICE9 d3dDevice;
    D3DPRESENT_PARAMETERS d3dpp;
    D3DCAPS9 d3dCaps;
    D3DGAMMARAMP initialGammaRamp;
    D3DFORMAT colourBufferFormat;
    D3DFORMAT depthBufferFormat;
    D3DDISPLAYMODE origMode;
	LPDIRECT3DTEXTURE9 snapshot;
    bool hwTrans;
    bool hwVertexShader;

//   DDCAPS driverCaps;
//   DDCAPS helCaps;

    pddiDisplayInit  displayInit;
    pddiDisplayInfo* displayInfo;

    HWND hWnd;

    bool reset;
    bool isActive;
    bool ignoreResize;
    
    d3dSurface* backBuffer;  
	LPDIRECT3DSURFACE9 frontTmpBuffer;

    int      adapterID;
    int      nColourBuffer;
    unsigned bufferMask;

    pddiDisplayMode displayMode;   
    int  displayHeight;
    int  displayWidth;
    int  displayDepth;

    bool forceInit;
    bool ignoreDisplayChange;

    unsigned windowStyle;

    float gammaR, gammaG, gammaB;

    bool lockToVsync;
    bool asyncSwap;

    // Samples per pixel in effect (0 = no multisampling); see GetMultiSampleCount.
    int multiSampleCount;

    // The auto depth buffer while a render-target texture is bound with
    // multisampling on, or NULL; see ParkAutoDepthSurface.
    LPDIRECT3DSURFACE9 parkedDepthSurface;

    void Activate(bool);
    void HandleKeys(DWORD wParam, LONG lParam);

    void ReleaseParkedDepthSurface(void);
    bool CanMultiSample(D3DFORMAT format, bool windowed, int samples);
    UINT HighestRefreshRate(int width, int height, D3DFORMAT displayFormat);
};

#endif //_DISPLAY_HPP

