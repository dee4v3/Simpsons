/*===========================================================================
    $Workfile:: ddsurf.cpp           $
    $Revision:: 77                   $
    $Author:: Neall                  $
    25-Aug-97 Created by Neall

    PDDI DirectDraw surface, and display classes

    Copyright (c)1997, 1998, 1999 Radical Entertainment, Inc.
    All rights reserved.
===========================================================================*/
#include "display.hpp"
#include "util.hpp"
#include "../base/debug.hpp"

#include <math.h>
#include <stdio.h>

D3DFORMAT colourFormatTable[2][4] = {
    {  D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8  },  // 16 bit
    {  D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8 , D3DFMT_R5G6B5, D3DFMT_X1R5G5B5 }    // 32 bit
};

D3DFORMAT depthFormatTable[4][7] = {
    { D3DFMT_D16, D3DFMT_D16_LOCKABLE, D3DFMT_D15S1, D3DFMT_D32, D3DFMT_D24X8, D3DFMT_D24S8, D3DFMT_D24X4S4}, // 16 bit
    { D3DFMT_D32, D3DFMT_D24X8, D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D16, D3DFMT_D16_LOCKABLE, D3DFMT_D15S1},  // 32 bit
    { D3DFMT_D15S1, D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D16, D3DFMT_D16_LOCKABLE, D3DFMT_D32, D3DFMT_D24X8}, // 16 bit, stencil
    { D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D15S1, D3DFMT_D32, D3DFMT_D24X8, D3DFMT_D16, D3DFMT_D16_LOCKABLE}  // 32 bit, stencil
};
static const int depthFormatCount = sizeof(depthFormatTable[0]) / sizeof(depthFormatTable[0][0]);

// Multisample anti-aliasing (pddiDisplayInit::nSamples). The sample counts
// the renderer offers, highest first. A request between two of them gets the
// lower one, and a request below the lowest (0 or 1) means off. When the
// hardware cannot multisample the chosen colour and depth formats at a count,
// InitDisplay steps down this list until it can, ending at off.
static const int multiSampleCounts[] = { 16, 8, 4, 2 };
static const int multiSampleCountTotal = sizeof(multiSampleCounts) / sizeof(multiSampleCounts[0]);
static const int multiSampleOff = 0;

// The highest offered sample count that is not above 'requested', or
// multiSampleOff when 'requested' is below the lowest offered count.
static int OfferedSampleCountAtMost(int requested)
{
    for(int i = 0; i < multiSampleCountTotal; i++)
    {
        if(multiSampleCounts[i] <= requested)
        {
            return multiSampleCounts[i];
        }
    }
    return multiSampleOff;
}

// The next offered sample count below 'samples' (multiSampleOff below the lowest).
static int NextLowerSampleCount(int samples)
{
    return OfferedSampleCountAtMost(samples - 1);
}

// D3D9's multisample type for a sample count. D3DMULTISAMPLE_n_SAMPLES has
// the value n (D3DMULTISAMPLE_2_SAMPLES == 2 ... D3DMULTISAMPLE_16_SAMPLES == 16).
static D3DMULTISAMPLE_TYPE MultiSampleTypeFor(int samples)
{
    return (samples == multiSampleOff) ? D3DMULTISAMPLE_NONE : D3DMULTISAMPLE_TYPE(samples);
}

// Fill in the multisampling part of the present parameters. D3D9 does not
// allow D3DSWAPEFFECT_FLIP with a multisampled back buffer, so multisampling
// uses DISCARD; without multisampling the swap chain stays FLIP, as the game
// always had. Quality level 0 is valid for every supported
// D3DMULTISAMPLE_n_SAMPLES type. The auto depth buffer is created with the
// back buffer's multisample type.
static void SetMultiSampleParameters(D3DPRESENT_PARAMETERS& pp, int samples)
{
    pp.MultiSampleType    = MultiSampleTypeFor(samples);
    pp.MultiSampleQuality = 0;
    pp.SwapEffect         = (samples == multiSampleOff) ? D3DSWAPEFFECT_FLIP : D3DSWAPEFFECT_DISCARD;
}

// The display mode format a full-screen back buffer format is shown in: D3D9
// shows a back buffer with alpha in the matching display format without it.
static D3DFORMAT DisplayFormatFor(D3DFORMAT backBufferFormat)
{
    switch(backBufferFormat)
    {
        case D3DFMT_A8R8G8B8: return D3DFMT_X8R8G8B8;
        case D3DFMT_A1R5G5B5: return D3DFMT_X1R5G5B5;
        default:              return backBufferFormat;
    }
}

bool g_videoCardLayerdShaderBusted = false;

// What hardware vertex processing needs to run the built-in skin shaders
// (vertprog.cpp, vsh/*.hlsl): vs_2_0, and constant registers c0-c16 plus a
// matrix palette from c17 of 25 bones, 3 registers each.
static const DWORD skinShaderVersion = D3DVS_VERSION(2, 0);
static const DWORD skinPaletteStart = 17;
static const DWORD skinPaletteBones = 25;
static const DWORD skinRegistersPerBone = 3;
static const DWORD skinShaderConstants = skinPaletteStart + skinPaletteBones * skinRegistersPerBone;

//------------------------------------------------------------------------
d3dDisplay::d3dDisplay(pddiDisplayInfo* info, LPDIRECT3D9 d)
{
    displayInfo = info;
    d3d = d;
    adapterID = displayInfo->id;;
    d3dDevice = NULL;
	snapshot = NULL;

    hWnd = NULL;
    backBuffer = NULL;
	frontTmpBuffer = NULL;

    nColourBuffer = 2;
    bufferMask = PDDI_BUFFER_COLOUR;
    displayMode = PDDI_DISPLAY_WINDOW;
    displayHeight = 0;
    displayWidth = 0;
    displayDepth = 0;
    reset = false;
    isActive = true;
    ignoreResize = false;
    ignoreDisplayChange = false;
    forceInit = false;

    windowStyle = 0;

    gammaR = 1.0f;
    gammaG = 1.0f;
    gammaB = 1.0f;
    
    d3d->GetAdapterDisplayMode(adapterID, &origMode);
    d3d->GetDeviceCaps(adapterID, D3DDEVTYPE_HAL, &d3dCaps);

    hwTrans = false;

    lockToVsync = false;
    asyncSwap = true;

	m_ForceVSync = false;

    multiSampleCount = multiSampleOff;
    parkedDepthSurface = NULL;

    //[cbc]Collect display specific disable hacks here
    D3DADAPTER_IDENTIFIER9 adaptID;
    if(d && D3D_OK == d->GetAdapterIdentifier(adapterID, 0, &adaptID))
    {
        if(adaptID.VendorId == 4098)
        {
            switch(adaptID.DeviceId)
            {
            case 20825://RADEON 7000 SERIES, ok 
            case 20804://RADEON 7200 SERIES, ok
            case 20823://ALL-IN-WONDER RADEON 7500, ok
                //These ones work
                g_videoCardLayerdShaderBusted = false;
                break;
            case 20812://RADEON 8500 SERIES, known bad
            case 19558://ATI MOBILITY RADEON 9000, known bad
            case 18790://RADEON 9000, known bad
                //These do not work
                g_videoCardLayerdShaderBusted = true;
                break;
            default:
                //Default to ok
                g_videoCardLayerdShaderBusted = false;
            }
        }
    }        
}


d3dDisplay::~d3dDisplay()
{
    ReleaseParkedDepthSurface();

    if(d3dDevice)
    {
        // jpatry: Hide the window before destroying the context.
        // This fixes a problem with desktop background being left in a 
        // "shrunken" state, and some windows being moved to fit in the 
		// smaller resolution of the game's window.
        if (hWnd)
        {
            ShowWindow(hWnd, SW_HIDE);
        }
        d3dDevice->Release();
    }

	if( snapshot )
		snapshot->Release( );

	if( frontTmpBuffer )
		frontTmpBuffer->Release( );

}

//------------------------------------------------------------------------
long d3dDisplay::ProcessWindowMessage(void* hWnd, unsigned message, unsigned wParam, long lParam)
{
    switch(message)
    {
        case WM_ACTIVATEAPP:
            if(displayMode == PDDI_DISPLAY_FULLSCREEN) Activate(wParam == TRUE);
            break;

        case WM_ACTIVATE:
            if(displayMode == PDDI_DISPLAY_FULLSCREEN) Activate(wParam != WA_INACTIVE);
            break;

        case WM_DISPLAYCHANGE:
            if(!ignoreDisplayChange)
            {
                forceInit = true;
                if(displayMode == PDDI_DISPLAY_FULLSCREEN) 
                {
                    displayDepth  = wParam; 
                    displayWidth  = LOWORD(lParam); 
                    displayHeight = HIWORD(lParam); 
                };
            }
            break;

        case WM_SIZE:
        {
            Activate(lParam != 0);
            
            if(lParam == 0)
                break;

            if(!ignoreResize)
            {
                RECT clientRect;
                GetClientRect((HWND)hWnd, &clientRect);
                //InitDisplay(clientRect.right, clientRect.bottom, displayDepth);
            }
            break;
        }

        case WM_KEYUP:
            HandleKeys(wParam, lParam);
            break;

        case WM_PAINT:
        {
            RECT r;
            PAINTSTRUCT ps;
            if(GetUpdateRect((HWND)hWnd, &r, false))
            {
                BeginPaint((HWND)hWnd, &ps);
                EndPaint((HWND)hWnd, &ps);
            }
            break;
        }
    }

    return true;
}

void d3dDisplay::Activate(bool active)
{
/*
    if(isActive == active)
        return;

    if(!active)
    {
        SendMessage((HWND)hWnd, WM_PDDI_DRAW_ENABLE, 0, 0);
    }
    else
    {
        HRESULT res = d3dDevice->TestCooperativeLevel();
        switch(res)
        {
            case D3D_OK:
                SendMessage((HWND)hWnd, WM_PDDI_DRAW_ENABLE, 1, 0);
                break;
            case D3DERR_DEVICELOST:
                return;
                break;
            case D3DERR_DEVICENOTRESET:
                if(d3dDevice->Reset(&d3dpp) == D3D_OK)
                {
                    SendMessage((HWND)hWnd, WM_PDDI_DRAW_ENABLE, 1, 0);
                    reset = true;
                }
                else
                {
                    return;
                }
                break;
            default:
                break;
        }
    }
    isActive = active;
*/
}

//------------------------------------------------------------------------
#define KEYPRESSED(x) (GetKeyState((x)) & (1<<(sizeof(int)*8)-1))

void d3dDisplay::HandleKeys(DWORD wParam, LONG lParam)
{
    //
}

//------------------------------------------------------------------------
void d3dDisplay::SetWindowHandle(void* wnd)
{
    hWnd = (HWND)wnd;
}

//------------------------------------------------------------------------
bool d3dDisplay::InitDisplay(int x, int y, int bpp)
{
    // check we are not trying to init to the same resolution
    if((x == displayWidth) &&  (y == displayHeight) && (bpp == displayDepth))
    {
        return true;
    }

    // fill in the relevent portions of the casced display init structure
    displayInit.xsize = x;
    displayInit.ysize = y;
    displayInit.bpp = bpp;

    // do the full init
    return InitDisplay(&displayInit);
}

bool d3dDisplay::InitDisplay(const pddiDisplayInit* init)
{
    displayInit = *init;

    int x = init->xsize;
    int y = init->ysize;
    int bpp = init->bpp;
    pddiDisplayMode mode = init->displayMode;
    int colourBufferCount = 1;
    unsigned bufMask = init->bufferMask;
    lockToVsync = init->lockToVsync;
    asyncSwap = init->asyncSwap;

    bool needResize = false;
    ignoreResize = true;
    PDDIASSERT(hWnd);

    nColourBuffer = colourBufferCount;
    bufferMask = bufMask;
    displayDepth = bpp;

    switch(mode)
    {
        case PDDI_DISPLAY_WINDOW :
            {
                // can't lock to vsync in windowed mode
                lockToVsync = false;

                // restore borders if we've been to fullscreen
                if(displayMode == PDDI_DISPLAY_FULLSCREEN)
                {
                    SetWindowLong(hWnd, GWL_STYLE, windowStyle);
                    needResize = true;

                    displayWidth = x;
                    displayHeight = y;

                }
                else
                {
                    RECT clientRect;
                    GetClientRect(hWnd, &clientRect);
                    displayWidth = clientRect.right;
                    displayHeight = clientRect.bottom;
                }
            }
            break;
        case PDDI_DISPLAY_FULLSCREEN:
            {
                displayWidth = x;
                displayHeight = y;

                // remove window borders and stuff
                if(displayMode == PDDI_DISPLAY_WINDOW)
                {
                    windowStyle = GetWindowLong(hWnd, GWL_STYLE);
                }
                unsigned style = windowStyle & ~(WS_MAXIMIZEBOX | WS_MINIMIZEBOX | WS_THICKFRAME );
                SetWindowLong(hWnd, GWL_STYLE, style);
            }
    }

    displayMode = mode;

    if(displayMode == PDDI_DISPLAY_WINDOW)
    {
        D3DDISPLAYMODE mode;
        d3d->GetAdapterDisplayMode(adapterID, &mode);
        colourBufferFormat = mode.Format;
        displayDepth = DisplayBitDepth(mode.Format);
    }
    else
    {
        D3DFORMAT* testColourFormats = colourFormatTable[(displayDepth == 32) ? 1 : 0];

        colourBufferFormat = D3DFMT_UNKNOWN;
        for(int i = 0; i < 4; i++)
        {
            if(D3D_OK == d3d->CheckDeviceFormat(adapterID, D3DDEVTYPE_HAL, testColourFormats[i], 
                                                            D3DUSAGE_RENDERTARGET, D3DRTYPE_SURFACE , testColourFormats[i]))
            {
                colourBufferFormat = testColourFormats[i];
                break;
            }
        }
        PDDIASSERT(colourBufferFormat != D3DFMT_UNKNOWN);

        if(displayDepth != DisplayBitDepth(colourBufferFormat))
        {
            // TODO : warn
        }
    }

    // Multisample anti-aliasing: start from the offered sample count at or
    // below the request (pddiDisplayInit::nSamples; 0 or 1 = off) and step
    // down until the hardware can multisample both the back buffer format and
    // a depth format at that count, with the real windowed/full-screen flag.
    // A depth format that cannot be multisampled is passed over for the next
    // one in the table; if none can be at this count, the count goes down
    // rather than going without a depth buffer. With multisampling off this
    // picks the depth format exactly as before: the first one in the table
    // the adapter supports.
    const bool windowed = (displayMode == PDDI_DISPLAY_WINDOW);
    int samples = OfferedSampleCountAtMost(init->nSamples);
    {
        D3DFORMAT* testDepthFormats = depthFormatTable[((displayDepth == 32) ? 1 : 0) | ((bufferMask & PDDI_BUFFER_STENCIL) ? 2 : 0)];

        for(;;)
        {
            depthBufferFormat = D3DFMT_UNKNOWN;

            const bool multiSampled = (samples != multiSampleOff);
            if(!multiSampled || CanMultiSample(colourBufferFormat, windowed, samples))
            {
                for(int i = 0; i < depthFormatCount; i++)
                {
                    if((D3D_OK == d3d->CheckDeviceFormat(adapterID, D3DDEVTYPE_HAL, colourBufferFormat,
                                                                    D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE , testDepthFormats[i])) &&
                       (!multiSampled || CanMultiSample(testDepthFormats[i], windowed, samples)))
                    {
                        depthBufferFormat = testDepthFormats[i];
                        break;
                    }
                }
            }

            if((depthBufferFormat != D3DFMT_UNKNOWN) || !multiSampled)
            {
                break;
            }
            samples = NextLowerSampleCount(samples);
        }
        PDDIASSERT(depthBufferFormat != D3DFMT_UNKNOWN);
    }

    // A request of 1 sample is "off" rather than a reduction.
    if((init->nSamples > 1) && (samples < init->nSamples))
    {
        char note[160];
        sprintf_s(note, sizeof(note), "PDDI Direct3D: anti-aliasing reduced from %d to %d samples (0 = off); the higher count is not supported for this mode\n",
                  init->nSamples, samples);
        OutputDebugString(note);
    }

    /*
     D3DFMT_D16_LOCKABLE         =  70,
     D3DFMT_D32                  =  71,
     D3DFMT_D15S1                =  73,
     D3DFMT_D24S8                =  75,
     D3DFMT_D16                  =  80,
     D3DFMT_D24X8                =  77,
     D3DFMT_D24X4S4              =  79,
    */


    ZeroMemory( &d3dpp, sizeof(d3dpp) );
    d3dpp.Windowed               = mode == PDDI_DISPLAY_WINDOW;
    d3dpp.BackBufferCount        = nColourBuffer ;
    SetMultiSampleParameters(d3dpp, samples);   // MultiSampleType, MultiSampleQuality and SwapEffect
    d3dpp.EnableAutoDepthStencil = TRUE;
    d3dpp.AutoDepthStencilFormat = depthBufferFormat;
    d3dpp.hDeviceWindow          = hWnd;
    d3dpp.BackBufferWidth        = displayWidth;
    d3dpp.BackBufferHeight       = displayHeight;
    d3dpp.BackBufferFormat       = colourBufferFormat;
    // Full screen runs at the highest refresh rate the adapter lists for this
    // exact mode, rather than the driver's default (often 60 Hz). A window
    // shows at the desktop's rate, and D3D9 requires 0 for it.
    d3dpp.FullScreen_RefreshRateInHz = windowed ? 0 :
        HighestRefreshRate(displayWidth, displayHeight, DisplayFormatFor(colourBufferFormat));
    // DX8 only applied this to fullscreen (FullScreen_PresentationInterval) and
    // never waited for vsync in a FLIP window. DX9 applies it to windows too,
    // and its DEFAULT waits for vsync, so use the same setting in both modes.
    // (lockToVsync is always false in windowed mode; see above.)
    d3dpp.PresentationInterval = lockToVsync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;

    if(d3dDevice)
    {
        // Reset fails while the application holds the auto depth buffer.
        ReleaseParkedDepthSurface();

        ignoreDisplayChange = true;
        HRESULT rc = d3dDevice->Reset(&d3dpp);

        if(FAILED(rc) && (samples != multiSampleOff))
        {
            // The checks above passed, but a multisampled Reset can still
            // fail (for example out of video memory at a high resolution).
            // Try once more without multisampling, so d3dpp, which the
            // device-lost loop in SwapBuffers resets with again, holds the
            // parameters the game always used.
            char note[160];
            sprintf_s(note, sizeof(note), "PDDI Direct3D: Reset with %d-sample anti-aliasing failed (0x%08lX); retrying without anti-aliasing\n",
                      samples, (unsigned long)rc);
            OutputDebugString(note);

            samples = multiSampleOff;
            SetMultiSampleParameters(d3dpp, samples);
            rc = d3dDevice->Reset(&d3dpp);
        }
        ignoreDisplayChange = false;

/*      if(rc != D3DERR_DEVICELOST)
        {
            DDVERIFY(rc);
        }*/

        reset = true;
        forceInit = false;
    }
    else
    {
        unsigned int behavior = D3DCREATE_MULTITHREADED;

        // Test if the hardware can run the skin vertex shaders. The original
        // tested for vs 1.1 with "main >= 1 && sub >= 1", which worked because
        // DX8 reported 1.1 for every capable card. DX9 reports the real
        // version (2.0, 3.0), where the sub version is 0.
        hwVertexShader = (d3dCaps.VertexShaderVersion >= skinShaderVersion) &&
                         (d3dCaps.MaxVertexShaderConst >= skinShaderConstants);

        if(d3dCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
        {            
            hwTrans = true;
        }
        else
        {         
            hwTrans = false;
        }

        if( hwVertexShader && hwTrans ){
            behavior |= D3DCREATE_HARDWARE_VERTEXPROCESSING;
        }
        else{
            behavior |= D3DCREATE_SOFTWARE_VERTEXPROCESSING;
        }

        DDVERIFY(d3d->CreateDevice( adapterID, D3DDEVTYPE_HAL, hWnd, behavior, &d3dpp, &d3dDevice ));

        // Get the initial gamma ramp.
        if( d3dDevice != NULL )
        {
            d3dDevice->GetGammaRamp(0, &initialGammaRamp);
            for(int i = 0; i < 256; i++)
            {
                initialGammaRamp.red[i] = (int(initialGammaRamp.red[i]) << 8) | 0xff;
                initialGammaRamp.green[i] = (int(initialGammaRamp.green[i]) << 8) | 0xff;
                initialGammaRamp.blue[i] = (int(initialGammaRamp.blue[i]) << 8) | 0xff;
            }
        }
    }

    multiSampleCount = samples;

    if(needResize)
    {
        RECT clientRect;
        clientRect.left = 0;
        clientRect.top = 0;
        clientRect.right = displayWidth;
        clientRect.bottom = displayHeight;

        unsigned windowStyle = GetWindowLong(hWnd, GWL_STYLE);
        AdjustWindowRect(&clientRect, windowStyle, FALSE);
        SetWindowPos(hWnd,HWND_NOTOPMOST,0,0, 
            clientRect.right-clientRect.left,
            clientRect.bottom-clientRect.top, SWP_NOMOVE);
        ShowWindow(hWnd, TRUE);
    }

    ignoreResize = false;

	//create a texture for capturing snapshot
	if(init->enableSnapshot)
    {

		LPDIRECT3DSURFACE9 pRenderTarget;
		d3dDevice->GetRenderTarget(0, &pRenderTarget);
		D3DSURFACE_DESC descRenderTarget;
		pRenderTarget->GetDesc(&descRenderTarget);
    
        DDVERIFY(d3dDevice->CreateTexture(descRenderTarget.Width, descRenderTarget.Height, 1, D3DUSAGE_RENDERTARGET, /*descRenderTarget.Format*/D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &snapshot, 0));
        pRenderTarget->Release();

        D3DDEVICE_CREATION_PARAMETERS dcp;
        dcp.AdapterOrdinal = D3DADAPTER_DEFAULT;
        d3dDevice->GetCreationParameters(&dcp);
        D3DDISPLAYMODE dm;
        dm.Width = dm.Height = 0;
        d3d->GetAdapterDisplayMode(dcp.AdapterOrdinal, &dm);

		//create temporary front buffer
        DDVERIFY(d3dDevice->CreateOffscreenPlainSurface(dm.Width, dm.Height, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &frontTmpBuffer, NULL));
    }

    return d3dDevice != NULL;

    /*
#ifdef P3DDEBUG
    char buf[255];
    wsprintf(buf, "PDDI DirectDraw: Primary: %d, 3D: %d, '%s', '%s'\n",
        displayInfo->pddiInfo.primary, displayInfo->pddiInfo.hardware,
        displayInfo->driverName, displayInfo->driverDesc);
    OutputDebugString(buf);
#endif
    */
}

bool d3dDisplay::HasReset(void)
{
    if(forceInit)
        InitDisplay(&displayInit);

    forceInit = false;
    bool wasReset = reset;
    reset = false;
    return wasReset;
}

//------------------------------------------------------------------------
void d3dDisplay::SwapBuffers(void)
{
    HRESULT hr = d3dDevice->Present(0,0,0,0);

    if(hr == D3DERR_DEVICELOST || hr == D3DERR_DEVICENOTRESET)
    {
        hr = d3dDevice->TestCooperativeLevel();
        while (hr != D3D_OK)
        {
            if (hr == D3DERR_DEVICENOTRESET)
            {
                // Reset fails while the application holds the auto depth buffer.
                ReleaseParkedDepthSurface();
                hr = d3dDevice->Reset(&d3dpp);

                // A multisampled Reset that fails for a reason other than the
                // device still being lost (for example out of video memory)
                // would fail the same way on every pass, and this loop would
                // never end. Try the next pass without multisampling; the
                // InitDisplay after recovery (forceInit) asks for it again.
                if (FAILED(hr) && (hr != D3DERR_DEVICELOST) && (d3dpp.MultiSampleType != D3DMULTISAMPLE_NONE))
                {
                    SetMultiSampleParameters(d3dpp, multiSampleOff);
                    multiSampleCount = multiSampleOff;
                }
            }
            ::Sleep(500);
            // Make sure we're still processing messages
            MSG msg;
            while(PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
            {
                TranslateMessage( &msg );
                DispatchMessage( &msg );

                if( msg.message == WM_SYSCOMMAND && msg.wParam == SC_CLOSE )
                {
                    return;
                }
            }
            hr = d3dDevice->TestCooperativeLevel();
        }

        forceInit = true;
        reset = true;
        SendMessage((HWND)hWnd, WM_PDDI_DRAW_ENABLE, 1, 0);
    }
}

//------------------------------------------------------------------------
// Multisampling support
//------------------------------------------------------------------------
// Whether the hardware can multisample 'format' (a back buffer or depth
// buffer format) with 'samples' samples, in a window or full screen. D3D9
// requires both the colour and the depth format to pass this check.
bool d3dDisplay::CanMultiSample(D3DFORMAT format, bool windowed, int samples)
{
    return D3D_OK == d3d->CheckDeviceMultiSampleType(adapterID, D3DDEVTYPE_HAL, format,
                                                     windowed ? TRUE : FALSE, MultiSampleTypeFor(samples), NULL);
}

// The highest refresh rate the adapter lists for a full-screen mode of exactly
// this size in 'displayFormat', or D3DPRESENT_RATE_DEFAULT (the driver's
// choice) when it lists none.
UINT d3dDisplay::HighestRefreshRate(int width, int height, D3DFORMAT displayFormat)
{
    UINT best = D3DPRESENT_RATE_DEFAULT;
    UINT modeCount = d3d->GetAdapterModeCount(adapterID, displayFormat);
    for(UINT i = 0; i < modeCount; i++)
    {
        D3DDISPLAYMODE mode;
        if((D3D_OK == d3d->EnumAdapterModes(adapterID, displayFormat, i, &mode)) &&
           (mode.Width == (UINT)width) && (mode.Height == (UINT)height) &&
           (mode.RefreshRate > best))
        {
            best = mode.RefreshRate;
        }
    }
    return best;
}

void d3dDisplay::ParkAutoDepthSurface(LPDIRECT3DSURFACE9 depth)
{
    ReleaseParkedDepthSurface();
    parkedDepthSurface = depth;
}

LPDIRECT3DSURFACE9 d3dDisplay::UnparkAutoDepthSurface(void)
{
    LPDIRECT3DSURFACE9 depth = parkedDepthSurface;
    parkedDepthSurface = NULL;
    return depth;
}

void d3dDisplay::ReleaseParkedDepthSurface(void)
{
    if(parkedDepthSurface)
    {
        parkedDepthSurface->Release();
        parkedDepthSurface = NULL;
    }
}

//------------------------------------------------------------------------
//------------------------------------------------------------------------
unsigned d3dDisplay::Screenshot(pddiColour* buffer, int nBytes)
{
    pddiRect rect; 
    rect.top = 0;
    rect.left = 0;
    rect.bottom = displayHeight;
    rect.right = displayWidth;
    return Screenshot(buffer, nBytes, rect);
}

unsigned d3dDisplay::Screenshot(pddiColour* buffer, int nBytes, const pddiRect& rectangle, pddiBuffer source)
{

    // define the areas to copy
    POINT upperLeft;
    upperLeft.x = rectangle.left;
    upperLeft.y = rectangle.top;

    RECT rect; 
    rect.top = rectangle.top;
    rect.left = rectangle.left;
    rect.bottom = rectangle.bottom;
    rect.right = rectangle.right;

    int width = rect.right - rect.left;
    int height = rect.bottom - rect.top;

    PDDIASSERT(nBytes >= width * height * 4);

    if(source == PDDI_BUFFER_BACK)
    {
        // create a temp destination buffer the size of the whole screen
        // it'll be in a fixed format we can copy easily
        LPDIRECT3DSURFACE9 dest;
        DDVERIFY( d3dDevice->CreateOffscreenPlainSurface( width, height, colourBufferFormat, D3DPOOL_SCRATCH, &dest, 0 ) ); // TODO : breaks in 16bpp

        // grab the back buffer
        LPDIRECT3DSURFACE9 src;
        DDVERIFY( d3dDevice->GetBackBuffer( 0, 0, D3DBACKBUFFER_TYPE_MONO, &src) );

        // suck the bits out of the back buffer
        POINT origin = {0,0};
        HRESULT res = d3dDevice->StretchRect(src, &rect, dest, NULL, D3DTEXF_NONE);

        // copy the bits across to the supplied colour buffer
        D3DLOCKED_RECT lock;
        DDVERIFY( dest->LockRect( &lock, NULL, D3DLOCK_READONLY ) );

        unsigned char* scanline = (unsigned char*)lock.pBits;
        pddiColour* walk = buffer;

        for( int i = 0; i < height; i++ )
        {
            memcpy( walk, scanline, width * 4 );
            walk += width;
            scanline += lock.Pitch;
        }
    
        // clean up
        dest->UnlockRect();
        dest->Release();
        src->Release();
    }
    else // PDDI_BUFFER_FRONT
    {
        // figure out how big the screen is in the current display mode 
        // In windowed mode, the front buffer is the WHOLE screen, not the rendering area
        // so we can't just use displayWidth/displayHeight
        D3DDEVICE_CREATION_PARAMETERS dcp;
        dcp.AdapterOrdinal = D3DADAPTER_DEFAULT;
        d3dDevice->GetCreationParameters(&dcp);
        D3DDISPLAYMODE dm;
        dm.Width = dm.Height = 0;
        d3d->GetAdapterDisplayMode(dcp.AdapterOrdinal, &dm);

        // create a surface
        LPDIRECT3DSURFACE9 src;
        DDVERIFY(d3dDevice->CreateOffscreenPlainSurface(dm.Width, dm.Height, D3DFMT_A8R8G8B8, D3DPOOL_SCRATCH, &src, 0));

        // this copies the bits from the front buffer
//        DDVERIFY(d3dDevice->GetFrontBuffer(src));
		d3dDevice->GetFrontBufferData(0, src);

        // get real location in windowed mode
        if(displayMode == PDDI_DISPLAY_WINDOW)
        {
            ClientToScreen(hWnd, &upperLeft);
            OffsetRect(&rect, upperLeft.x, upperLeft.y);
        }

        // copy the bits from the temp surface to supplied colour buffer
        D3DLOCKED_RECT lock;
        DDVERIFY(src->LockRect(&lock, &rect, D3DLOCK_READONLY));

        unsigned char* scanline = ((unsigned char*)lock.pBits);
        pddiColour* walk = buffer;

        for( int i = 0; i < height; i++ )
        {
            memcpy( walk, scanline, width * 4 );
            walk += width;
            scanline += lock.Pitch;
        }
    
        // cleanup 
        src->UnlockRect();
        src->Release();
    }
    return width*height*4;
}

//------------------------------------------------------------------------
unsigned d3dDisplay::GetFreeVideoMem()
{
    return 0; // TODO : remove
}

//------------------------------------------------------------------------
unsigned d3dDisplay::GetFreeTextureMem()
{
    return d3dDevice->GetAvailableTextureMem();
}

//------------------------------------------------------------------------
void* d3dDisplay::GetWindowHandle()
{
    return hWnd;
}

void d3dDisplay::GetGamma(float* r, float* g, float* b)
{
    *r = gammaR;
    *g = gammaG;
    *b = gammaB;
}

void d3dDisplay::SetGamma(float r, float g, float b)
{
//   if(displayMode != PDDI_DISPLAY_FULLSCREEN)
//      return;

    gammaR = r;
    gammaG = g;
    gammaB = b;

    D3DGAMMARAMP gamma;

    double igr = 1.0 / (double)r;
    double igg = 1.0 / (double)g;
    double igb = 1.0 / (double)b;

    const double n = 1.0 / 65535.0;

    for(int i=0; i < 256; i++)
    {
        double gcr = pow((double)initialGammaRamp.red[i]   * n, igr);
        double gcg = pow((double)initialGammaRamp.green[i] * n, igg);
        double gcb = pow((double)initialGammaRamp.blue[i]  * n, igb);

        gamma.red[i] =   (WORD)(65535.0 * __min(1.0, gcr));
        gamma.green[i] = (WORD)(65535.0 * __min(1.0, gcg));
        gamma.blue[i] =  (WORD)(65535.0 * __min(1.0, gcb));
    }

    d3dDevice->SetGammaRamp(0, D3DSGR_CALIBRATE, &gamma);
}


void d3dDisplay::Snapshot(void)
{
    if(snapshot)
    {      

		POINT upperLeft;

		upperLeft.x = upperLeft.y = 0;
        
        // this copies the bits from the front buffer
//        DDVERIFY(d3dDevice->GetFrontBuffer(src));
		d3dDevice->GetFrontBufferData(0, frontTmpBuffer );

		RECT rect; 
		rect.top = 0;
		rect.left = 0;
		rect.bottom = 480;
		rect.right = 640;


		POINT corner;
		corner.x = corner.y = 0;

        // get real location in windowed mode
        if(displayMode == PDDI_DISPLAY_WINDOW)
        {
            ClientToScreen(hWnd, &upperLeft);
            OffsetRect(&rect, upperLeft.x, upperLeft.y);
        }

        LPDIRECT3DSURFACE9 snapshotSurface;     
        snapshot->GetSurfaceLevel(0, &snapshotSurface);

		d3dDevice->StretchRect( frontTmpBuffer, &rect, snapshotSurface, NULL, D3DTEXF_NONE);
	     snapshotSurface->Release();		

/*		
        LPDIRECT3DSURFACE8 renderTarget;
        LPDIRECT3DSURFACE8 snapshotSurface;
        d3dDevice->GetRenderTarget(&renderTarget);
        snapshot->GetSurfaceLevel(0, &snapshotSurface);

        d3dDevice->CopyRects(renderTarget, NULL, 0, snapshotSurface, NULL); 

        renderTarget->Release();
        snapshotSurface->Release();
*/
    }

}