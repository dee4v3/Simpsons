//=============================================================================
// Copyright (C) 2002 Radical Entertainment Ltd.  All rights reserved.
//
// Component:   Win32Platform   
//
// Description: Abstracts the differences for setting up and shutting down
//              the different platforms.
//
// History:     + Stolen and cleaned up from Penthouse -- Darwin Chau
//
//=============================================================================

#ifndef WIN32PLATFORM_H
#define WIN32PLATFORM_H

//========================================
// System Includes
//========================================

#include <windows.h>

//========================================
// Nested Includes
//========================================
#include "platform.h" // base class
#include <data/config/gameconfig.h> // interface

//========================================
// Forward References
//========================================
struct IRadMemoryHeap;
class tPlatform;
class tContext;


struct MOUSETRACKER 
{
    DWORD cbSize;
    DWORD dwFlags;
    HWND  hwndTrack;
};

//=============================================================================
//
// Synopsis:    Provides abstraction for setting up and closing a win32 exe.
//
//=============================================================================
class Win32Platform : public Platform, public GameConfigHandler
{
public:

    //
    // Display resolutions the game offers.  The first six are the original
    // 2003 modes and keep their values; modes added by the PC port are only
    // ever appended, so an existing value never changes meaning.  The sizes
    // and the strings used in simpsons.ini and the Display menu all come
    // from one table in win32platform.cpp.
    //
    enum Resolution
    {
        // Original 4:3 and 5:4 modes.
        Res_640x480 = 0,
        Res_800x600,
        Res_1024x768,
        Res_1152x864,
        Res_1280x1024,
        Res_1600x1200,

        // Modes added by the PC port: widescreen, ultrawide and high 4:3
        // resolutions up to 4K.
        Res_1280x720,
        Res_1366x768,
        Res_1600x900,
        Res_1920x1080,
        Res_1920x1200,
        Res_1920x1440,
        Res_2048x1536,
        Res_2560x1080,
        Res_2560x1440,
        Res_2560x1600,
        Res_3440x1440,
        Res_3840x1600,
        Res_3840x2160,

        NUM_RESOLUTIONS
    };

    // Colour depth of the display.  The PC port always renders in 32-bit
    // colour; the old 16-bit choice (the Display menu's Colour Depth row)
    // was removed, and its menu row now selects anti-aliasing instead.
    static const int DisplayBPP = 32;

public:

    // Static Methods for accessing this singleton.
    static Win32Platform* CreateInstance( HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow );
    static Win32Platform* GetInstance();
    static void DestroyInstance();

    // Had to workaround our nice clean design cause FTech must be init'ed
    // before anything else is done.
    static bool InitializeWindow( HINSTANCE hInstance );
    static void InitializeFoundation();
    static void InitializeMemory();
    static void ShutdownMemory();

    // Implement Platform interface.
    virtual void InitializePlatform();
    virtual void ShutdownPlatform();

    virtual void LaunchDashboard();
    virtual void ResetMachine();

    virtual void DisplaySplashScreen( SplashScreen screenID, 
        const char* overlayText = NULL, 
        float fontScale = 1.0f, 
        float textPosX = 0.0f,
        float textPosY = 0.0f,
        tColour textColour = tColour( 255,255,255 ),
        int fadeFrames = 3 );

    virtual void DisplaySplashScreen( const char* textureName,
        const char* overlayText = NULL, 
        float fontScale = 1.0f, 
        float textPosX = 0.0f,
        float textPosY = 0.0f,
        tColour textColour = tColour( 255,255,255 ),
        int fadeFrames = 3 );

    virtual bool OnDriveError( radFileError error, const char* pDriveName, void* pUserData );  
    virtual void OnControllerError(const char *msg);

    HWND GetHwnd() const { return mhWnd; }

    // Set the resolution of the display, or increase the size of the window.
    // Returns true if the change was successful, false if the resolution is
    // not supported or, in windowed mode, if the window would not fit on the
    // desktop.  On failure nothing changes.
    bool SetResolution( Resolution res, int bpp, bool fullscreen );

    Resolution GetResolution() const;
    int GetBPP() const;
    bool IsFullscreen() const;

    // Resolution table queries.
    // TranslateResolution gives the size of a mode; for a value outside the
    // table it returns false and gives the starting resolution's size.
    // GetResolutionMenuString gives the "W x H" text the Display menu shows
    // (NULL for a value outside the table).
    static bool TranslateResolution( Resolution res, int& x, int& y );
    static const char* GetResolutionMenuString( Resolution res );

    // True if the primary display adapter lists the mode at this colour depth.
    bool IsResolutionSupported( Resolution res, int bpp ) const;

    // Fills 'resolutions' with the table modes the display adapter supports
    // at DisplayBPP, sorted by width and then height, and returns how many
    // were written (never more than maxResolutions).
    int GetSupportedResolutions( Resolution* resolutions, int maxResolutions ) const;

    // Multisample anti-aliasing, as samples per pixel (0 = off).  The levels
    // offered are GetAntiAliasingLevel( 0 .. GetNumAntiAliasingLevels()-1 ),
    // lowest first, starting with off.  SetAntiAliasing only records the
    // value (an unknown value becomes off); it takes effect at the next
    // SetResolution, which re-initialises the display.
    static int GetNumAntiAliasingLevels();
    static int GetAntiAliasingLevel( int index );
    void SetAntiAliasing( int samples );
    int GetAntiAliasing() const;

    // Implementation of the GameConfigHandler interface
    virtual const char* GetConfigName() const;
    virtual int GetNumProperties() const;
    virtual void LoadDefaults();
    virtual void LoadConfig( ConfigString& config );
    virtual void SaveConfig( ConfigString& config );

private:

    // Constructors, Destructors, and Operators
    Win32Platform( HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow );
    virtual ~Win32Platform();

    // Unused Constructors, Destructors, and Operators
    Win32Platform( const Win32Platform& aPlatform );
    Win32Platform& operator=( const Win32Platform& aPlatform );

    // Methods from Platform
    virtual void InitializeFoundationDrive();
    virtual void ShutdownFoundation();

    virtual void InitializePure3D();
    virtual void ShutdownPure3D();

    // Initializes the d3d context
    void InitializeContext();

    // Applies the display mode read from the config file (or the defaults),
    // falling back to a working mode if the monitor refuses it.
    void ApplyConfiguredResolution( Resolution res, bool fullscreen );

    // Puts the display in the mode saved in the config file (or the default
    // mode) at start-up, instead of waiting for boot-up to load the file.
    void ApplyStartupDisplayMode();

    // Window placement.  The work area is cached while the desktop is shown
    // at its own resolution, because exclusive fullscreen changes the
    // monitor's mode (and so its work area) until the game leaves it.
    void UpdateDesktopWorkArea();
    bool DoesWindowFitDesktop( Resolution res ) const;

    // Mouse tracking method
    static BOOL TrackMouseEvent( MOUSETRACKER* pMouseEventTracker );
    static void CALLBACK TrackMouseTimerProc( HWND hWnd, UINT uMsg, UINT idEvent,DWORD dwTime );

    // Windows methods.
    void ResizeWindow();
    static void ShowTheCursor( bool show );
    static LRESULT CALLBACK WndProc( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam );

private:

    // Pointer to the one and only instance of this singleton.
    static Win32Platform* spInstance;

    // Private Attributes
    // Had to make these static because of the initialization order problem.
    static HINSTANCE mhInstance;
    static HWND mhWnd;
    static HANDLE mhMutex;
    static bool mShowCursor;

    // Pure 3D attributes
    tPlatform* mpPlatform; 
    tContext* mpContext;

    // window properties.
    Resolution mResolution;
    int mbpp;
    bool mFullscreen;

    // Anti-aliasing samples per pixel passed to the renderer (0 = off).
    int mAntiAliasing;

    // The anti-aliasing setting the display was last initialised with
    // (mAntiAliasing can be changed ahead of the next initialisation).
    int mContextAntiAliasing;

    // Work area (desktop minus taskbar) of the monitor the game window is
    // on, as last seen while the game was windowed.  Windows are centred in
    // it, and windowed modes that do not fit in it are refused.
    RECT mDesktopWorkArea;
};

#endif // WIN32PLATFORM_H
