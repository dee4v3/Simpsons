//===========================================================================
// Copyright (C) 2003 Radical Entertainment Ltd.  All rights reserved.
//
// Component:   CGuiScreenDisplay
//
// Description: 
//              
//
// Authors:     Tony Chu
//
// Revisions		Date			Author	    Revision
//                  2003/06/16      TChu        Created for SRR2
//
//===========================================================================

#ifndef GUISCREENDISPLAY_H
#define GUISCREENDISPLAY_H

//===========================================================================
// Nested Includes
//===========================================================================
#include <presentation/gui/guiscreen.h>

//===========================================================================
// Forward References
//===========================================================================
class CGuiMenu;

//===========================================================================
// Interface Definitions
//===========================================================================
class CGuiScreenDisplay : public CGuiScreen
{
public:
    CGuiScreenDisplay( Scrooby::Screen* pScreen, CGuiEntity* pParent );
    virtual ~CGuiScreenDisplay();

	virtual void HandleMessage( eGuiMessage message, 
			                    unsigned int param1 = 0,
								unsigned int param2 = 0 );

    virtual CGuiMenu* HasMenu() { return m_pMenu; }

protected:
    void InitIntro();
	void InitRunning();
	void InitOutro();

private:
    void ApplySettings();

    // Shows the display settings that are really active in the menu rows.
    void UpdateMenuFromSettings();

    // Fill the Resolution and Anti-aliasing rows' value strings at run time
    // (the compiled Scrooby pages only hold the original values).
    void SetUpResolutionValues( Scrooby::Text* pValues );
    void SetUpAntiAliasingRow( Scrooby::Text* pLabel, Scrooby::Text* pValues );

private:
    enum eMenuItem
    {
        MENU_ITEM_RESOLUTION,
        MENU_ITEM_ANTI_ALIASING,    // the page's "ColourDepth" row, relabelled
        MENU_ITEM_DISPLAY_MODE,
        MENU_ITEM_GAMMA,
        MENU_ITEM_APPLY_CHANGES,

        NUM_MENU_ITEMS
    };

    // Room for the Resolution row's values; at least
    // Win32Platform::NUM_RESOLUTIONS (checked in the .cpp file).
    enum { MAX_NUM_RESOLUTION_VALUES = 32 };

    CGuiMenu* m_pMenu;
    bool      m_changedGamma;

    // Resolution row: m_resolutionValues[ value index ] is the
    // Win32Platform::Resolution shown at that index.  Only the modes the
    // monitor supports are listed, smallest first.  Stored as int so this
    // header does not need win32platform.h (and with it windows.h).
    int       m_resolutionValues[ MAX_NUM_RESOLUTION_VALUES ];
    int       m_numResolutionValues;

    // Anti-aliasing row: value index i is Win32Platform::GetAntiAliasingLevel( i ).
    int       m_numAntiAliasingValues;
};

#endif // GUISCREENDISPLAY_H
