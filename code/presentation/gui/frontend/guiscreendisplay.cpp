//===========================================================================
// Copyright (C) 2003 Radical Entertainment Ltd.  All rights reserved.
//
// Component:   CGuiScreenDisplay
//
// Description: Implementation of the CGuiScreenDisplay class.
//
// Authors:     Tony Chu
//
// Revisions		Date			Author	    Revision
//                  2003/06/16      TChu        Created for SRR2
//
//===========================================================================

//===========================================================================
// Includes
//===========================================================================
#include <presentation/gui/frontend/guiscreendisplay.h>
#include <presentation/gui/guimenu.h>

#include <data/config/gameconfigmanager.h>
#include <main/win32platform.h>
#include <memory/srrmemory.h>
#include <render/RenderFlow/renderflow.h>

#include <raddebug.hpp> // Foundation
#include <screen.h>
#include <page.h>
#include <group.h>
#include <text.h>

// Scrooby's concrete text class (libs\scrooby\src), needed to append value
// strings: the public Scrooby::Text interface can only replace existing ones.
#include <FeText.h>

#include <string.h>

//===========================================================================
// Global Data, Local Data, Local Classes
//===========================================================================


// Scrooby group names of the menu rows, in eMenuItem order.  The
// Anti-aliasing row uses the page's "ColourDepth" group: the compiled
// Display pages (frontend.p3d and ingame.p3d) cannot be rebuilt, so the
// old Colour Depth row is relabelled at run time instead.
const char* DISPLAY_MENU_ITEMS[] =
{
    "Resolution",
    "ColourDepth",
    "DisplayMode",
    "Gamma",
    "ApplyChanges",

    ""
};

const float SLIDER_ICON_SCALE = 0.5f;

// Text of the relabelled anti-aliasing row and of its values.  These are
// hard-coded English strings because the text bible has no entries for them.
static const char* const ANTI_ALIASING_LABEL = "Anti-aliasing";
static const char* const ANTI_ALIASING_OFF_VALUE = "Off";
static const char* const ANTI_ALIASING_VALUE_FORMAT = "%dx";    // samples per pixel

// Size of the string table Scrooby's loader gives each text object
// (FeProjectChunkHandler::LoadTextChunk).  Appending beyond it would make
// the table grow, which Scrooby asserts on, so it is never done.
static const int SCROOBY_TEXT_MAX_STRINGS = 64;

//===========================================================================
// SetMultiTextString
//===========================================================================
// Description: Puts a hard-coded string at a value index of a Scrooby text
//              object, replacing the string there or, one past the end,
//              appending a new one.
//
// Constraints: Strings must be appended in index order.
//
// Parameters:  pText - the text object
//              index - the value index
//              string - the text to show
//
// Return:      true if the string is now at that index.
//
//===========================================================================
static bool SetMultiTextString( Scrooby::Text* pText, int index, const char* string )
{
    rAssert( pText != NULL );
    if( pText == NULL )
    {
        return false;
    }

    int numStrings = pText->GetNumOfStrings();
    if( index < numStrings )
    {
        pText->SetString( index, string );
        return true;
    }

    // FeText is the only implementation of Scrooby::Text.
    FeText* pFeText = dynamic_cast< FeText* >( pText );
    rAssert( pFeText != NULL );
    rAssert( index == numStrings );
    if( pFeText == NULL || index != numStrings || index >= SCROOBY_TEXT_MAX_STRINGS )
    {
        return false;
    }

    pFeText->AddHardCodedString( string );
    return true;
}

//===========================================================================
// Public Member Functions
//===========================================================================

//===========================================================================
// CGuiScreenDisplay::CGuiScreenDisplay
//===========================================================================
// Description: Constructor.
//
// Constraints:	None.
//
// Parameters:	None.
//
// Return:      N/A.
//
//===========================================================================
CGuiScreenDisplay::CGuiScreenDisplay
(
    Scrooby::Screen* pScreen,
    CGuiEntity* pParent
)
:   CGuiScreen( pScreen, pParent, GUI_SCREEN_ID_DISPLAY ),
    m_pMenu( NULL ),
    m_changedGamma( false ),
    m_numResolutionValues( 0 ),
    m_numAntiAliasingValues( 0 )
{
MEMTRACK_PUSH_GROUP( "CGuiScreenDisplay" );
    static_assert( MAX_NUM_RESOLUTION_VALUES >= Win32Platform::NUM_RESOLUTIONS,
                   "m_resolutionValues must have room for every resolution" );

    // Retrieve the Scrooby drawing elements.
    //
    Scrooby::Page* pPage = m_pScroobyScreen->GetPage( "Display" );
    rAssert( pPage != NULL );

    // Create a menu.
    //
    m_pMenu = new CGuiMenu( this, NUM_MENU_ITEMS );
    rAssert( m_pMenu != NULL );

    // Add menu items
    //
    char itemName[ 32 ];

    for( int i = 0; i < MENU_ITEM_GAMMA; i++ )
    {
        Scrooby::Group* group = pPage->GetGroup( DISPLAY_MENU_ITEMS[ i ] );
        rAssert( group != NULL );

        sprintf( itemName, "%s_Value", DISPLAY_MENU_ITEMS[ i ] );
        Scrooby::Text* pTextValue = group->GetText( itemName );

        sprintf( itemName, "%s_ArrowL", DISPLAY_MENU_ITEMS[ i ] );
        Scrooby::Sprite* pLArrow = group->GetSprite( itemName );

        sprintf( itemName, "%s_ArrowR", DISPLAY_MENU_ITEMS[ i ] );
        Scrooby::Sprite* pRArrow = group->GetSprite( itemName );

        Scrooby::Text* pTextLabel = group->GetText( DISPLAY_MENU_ITEMS[ i ] );

        // The compiled page holds only the original six resolutions and the
        // 16/32-bit colour depths; put in the real values before the menu
        // item is added.
        if( i == MENU_ITEM_RESOLUTION )
        {
            SetUpResolutionValues( pTextValue );
        }
        else if( i == MENU_ITEM_ANTI_ALIASING )
        {
            SetUpAntiAliasingRow( pTextLabel, pTextValue );
        }

        m_pMenu->AddMenuItem( pTextLabel,
                              pTextValue,
                              NULL,
                              NULL,
                              pLArrow,
                              pRArrow,
                              SELECTION_ENABLED | VALUES_WRAPPED | TEXT_OUTLINE_ENABLED );
    }

    // AddMenuItem counted every string in the text objects, which can be
    // more than were set up (fewer resolutions than the page's six, or a
    // text object that was already extended).  Cycle through only ours.
    m_pMenu->SetSelectionValueCount( MENU_ITEM_RESOLUTION, m_numResolutionValues );
    m_pMenu->SetSelectionValueCount( MENU_ITEM_ANTI_ALIASING, m_numAntiAliasingValues );

    // Add the gamma slider
    Scrooby::Group* pgroup = pPage->GetGroup( "Gamma" );
    rAssert(pgroup  != NULL );

    Scrooby::Text* pText = pgroup->GetText( "Gamma" );

    Scrooby::Group* sliderGroup = pgroup->GetGroup( "Gamma_Slider" );
    rAssert( sliderGroup != NULL );

    sliderGroup->ResetTransformation();

    m_pMenu->AddMenuItem( pText,
                          NULL,
                          NULL,
                          sliderGroup->GetSprite( "Gamma_Slider" ),
                          NULL,
                          NULL,
                          SELECTION_ENABLED | VALUES_WRAPPED | TEXT_OUTLINE_ENABLED );

    m_pMenu->GetMenuItem( MENU_ITEM_GAMMA )->m_slider.m_type = Slider::HORIZONTAL_SLIDER_ABOUT_CENTER;

    Scrooby::Sprite* soundOnIcon = pgroup->GetSprite( "Gamma_Icon" );
    soundOnIcon->ScaleAboutCenter( SLIDER_ICON_SCALE );

    // Add the apply changes button

    pgroup = pPage->GetGroup( "Menu" );
    rAssert( pgroup != NULL );

    m_pMenu->AddMenuItem( pgroup->GetText( "ApplyChanges" ) );

MEMTRACK_POP_GROUP("CGuiScreenDisplay");
}


//===========================================================================
// CGuiScreenDisplay::~CGuiScreenDisplay
//===========================================================================
// Description: Destructor.
//
// Constraints:	None.
//
// Parameters:	None.
//
// Return:      N/A.
//
//===========================================================================
CGuiScreenDisplay::~CGuiScreenDisplay()
{
    if( m_pMenu != NULL )
    {
        delete m_pMenu;
        m_pMenu = NULL;
    }
}


//===========================================================================
// CGuiScreenDisplay::HandleMessage
//===========================================================================
// Description: 
//
// Constraints:	None.
//
// Parameters:	None.
//
// Return:      N/A.
//
//===========================================================================
void CGuiScreenDisplay::HandleMessage
(
	eGuiMessage message, 
	unsigned int param1,
	unsigned int param2 
)
{
    if( m_state == GUI_WINDOW_STATE_RUNNING )
    {
        switch( message )
        {
            case GUI_MSG_MENU_SELECTION_MADE:
            {
                switch( param1 )
                {
                    case MENU_ITEM_APPLY_CHANGES:
                    {
                        ApplySettings();
                        break;
                    }
                }
                break;
            }
            case GUI_MSG_MENU_SELECTION_VALUE_CHANGED:
            {
                rAssert( m_pMenu );
                GuiMenuItem* currentItem = m_pMenu->GetMenuItem( param1 );
                rAssert( currentItem );

                switch( param1 )
                {
                    case MENU_ITEM_GAMMA:
                    {
                        float gamma = 2 * currentItem->m_slider.m_value + 0.5f;
                        GetRenderFlow()->SetGamma( gamma );
                        m_changedGamma = true;

                        break;
                    }
                }
                break;
            }
        }

        // relay message to menu
        if( m_pMenu != NULL )
        {
            m_pMenu->HandleMessage( message, param1, param2 );
        }
    }

	// Propogate the message up the hierarchy.
	//
	CGuiScreen::HandleMessage( message, param1, param2 );
}

//===========================================================================
// CGuiScreenDisplay::InitIntro
//===========================================================================
// Description: 
//
// Constraints:	None.
//
// Parameters:	None.
//
// Return:      N/A.
//
//===========================================================================
void CGuiScreenDisplay::InitIntro()
{
    // update settings
    //
    UpdateMenuFromSettings();

    GuiMenuItem* menuItem = m_pMenu->GetMenuItem( MENU_ITEM_GAMMA );
    rAssert( menuItem );
    menuItem->m_slider.SetValue( ( GetRenderFlow()->GetGamma() - 0.5f ) / 2.0f );
}


//===========================================================================
// CGuiScreenDisplay::InitRunning
//===========================================================================
// Description: 
//
// Constraints:	None.
//
// Parameters:	None.
//
// Return:      N/A.
//
//===========================================================================
void CGuiScreenDisplay::InitRunning()
{
}


//===========================================================================
// CGuiScreenDisplay::InitOutro
//===========================================================================
// Description: 
//
// Constraints:	None.
//
// Parameters:	None.
//
// Return:      N/A.
//
//===========================================================================
void CGuiScreenDisplay::InitOutro()
{
    // Save the config if we've changed the gamma settings
    if( m_changedGamma )
    {
        GetGameConfigManager()->SaveConfigFile();
        m_changedGamma = false;
    }
}


//---------------------------------------------------------------------
// Private Functions
//---------------------------------------------------------------------

//===========================================================================
// CGuiScreenDisplay::ApplySettings
//===========================================================================
// Description: Applies the current display settings to teh game. 
//
// Constraints:	None.
//
// Parameters:	None.
//
// Return:      N/A.
//
//===========================================================================
void CGuiScreenDisplay::ApplySettings()
{
    Win32Platform* plat = Win32Platform::GetInstance();

    // Retrieve the settings, translating the rows' value indices.
    //
    Win32Platform::Resolution res = plat->GetResolution();
    int resolutionIndex = m_pMenu->GetSelectionValue( MENU_ITEM_RESOLUTION );
    if( resolutionIndex >= 0 && resolutionIndex < m_numResolutionValues )
    {
        res = static_cast< Win32Platform::Resolution >( m_resolutionValues[ resolutionIndex ] );
    }

    int samples = plat->GetAntiAliasing();
    int antiAliasingIndex = m_pMenu->GetSelectionValue( MENU_ITEM_ANTI_ALIASING );
    if( antiAliasingIndex >= 0 && antiAliasingIndex < m_numAntiAliasingValues )
    {
        samples = Win32Platform::GetAntiAliasingLevel( antiAliasingIndex );
    }

    bool fullscreen = m_pMenu->GetSelectionValue( MENU_ITEM_DISPLAY_MODE ) == 1;

    // Set the resolution.  SetResolution re-initialises the display, which
    // is also what applies the new anti-aliasing setting.
    int previousSamples = plat->GetAntiAliasing();
    plat->SetAntiAliasing( samples );

    if( plat->SetResolution( res, Win32Platform::DisplayBPP, fullscreen ) )
    {
        // Save the change to the config file.
        GetGameConfigManager()->SaveConfigFile();
        m_changedGamma = false;
    }
    else
    {
        // Refused: the monitor does not offer the mode, or the window would
        // not fit on the desktop.  The display has not changed, so put the
        // anti-aliasing setting back and show what is really active.
        // Nothing is saved (a changed gamma is still saved by InitOutro).
        plat->SetAntiAliasing( previousSamples );
        UpdateMenuFromSettings();
    }
}

//===========================================================================
// CGuiScreenDisplay::UpdateMenuFromSettings
//===========================================================================
// Description: Sets the Resolution, Anti-aliasing and Display Mode rows to
//              the settings the platform is really using.
//
// Constraints: None.
//
// Parameters:  None.
//
// Return:      N/A.
//
//===========================================================================
void CGuiScreenDisplay::UpdateMenuFromSettings()
{
    Win32Platform* plat = Win32Platform::GetInstance();

    // The active resolution is normally listed, since only supported modes
    // can be set.  If it is not, the row is left as it is.
    Win32Platform::Resolution res = plat->GetResolution();
    for( int i = 0; i < m_numResolutionValues; i++ )
    {
        if( m_resolutionValues[ i ] == res )
        {
            m_pMenu->SetSelectionValue( MENU_ITEM_RESOLUTION, i );
            break;
        }
    }

    // The platform only keeps offered levels, so a match is always found;
    // otherwise show "Off".
    int samples = plat->GetAntiAliasing();
    int antiAliasingIndex = 0;
    for( int i = 0; i < m_numAntiAliasingValues; i++ )
    {
        if( Win32Platform::GetAntiAliasingLevel( i ) == samples )
        {
            antiAliasingIndex = i;
            break;
        }
    }
    m_pMenu->SetSelectionValue( MENU_ITEM_ANTI_ALIASING, antiAliasingIndex );

    bool fullscreen = plat->IsFullscreen();
    m_pMenu->SetSelectionValue( MENU_ITEM_DISPLAY_MODE,
                                fullscreen ? 1 : 0 );
}

//===========================================================================
// CGuiScreenDisplay::SetUpResolutionValues
//===========================================================================
// Description: Fills the Resolution row with the resolutions the monitor
//              supports, smallest first, and records which
//              Win32Platform::Resolution each value index stands for.
//
// Constraints: Call before the row's menu item is added.
//
// Parameters:  pValues - the row's value text ("Resolution_Value")
//
// Return:      N/A.
//
//===========================================================================
void CGuiScreenDisplay::SetUpResolutionValues( Scrooby::Text* pValues )
{
    rAssert( pValues != NULL );
    Win32Platform* plat = Win32Platform::GetInstance();

    Win32Platform::Resolution supported[ MAX_NUM_RESOLUTION_VALUES ];
    int numSupported = plat->GetSupportedResolutions( supported, MAX_NUM_RESOLUTION_VALUES );
    // Make sure the active mode is in the list, so the row can always show
    // what is really in use. (A start-up fallback can leave the game in a
    // mode the adapter does not list; without this the row would point at
    // a different mode, and an Apply that only changes anti-aliasing would
    // switch resolution too.) Insert it in width-then-height order.
    Win32Platform::Resolution active = plat->GetResolution();
    bool activeListed = false;
    for( int i = 0; i < numSupported; i++ )
    {
        if( supported[ i ] == active )
        {
            activeListed = true;
            break;
        }
    }

    int activeWidth = 0;
    int activeHeight = 0;
    if( !activeListed &&
        numSupported < MAX_NUM_RESOLUTION_VALUES &&
        Win32Platform::TranslateResolution( active, activeWidth, activeHeight ) )
    {
        int insertAt = numSupported;
        for( int i = 0; i < numSupported; i++ )
        {
            int width = 0;
            int height = 0;
            Win32Platform::TranslateResolution( supported[ i ], width, height );
            if( width > activeWidth || ( width == activeWidth && height > activeHeight ) )
            {
                insertAt = i;
                break;
            }
        }

        for( int i = numSupported; i > insertAt; i-- )
        {
            supported[ i ] = supported[ i - 1 ];
        }
        supported[ insertAt ] = active;
        numSupported++;
    }

    m_numResolutionValues = 0;
    for( int i = 0; i < numSupported; i++ )
    {
        const char* menuString = Win32Platform::GetResolutionMenuString( supported[ i ] );
        rAssert( menuString != NULL );
        if( menuString == NULL ||
            !SetMultiTextString( pValues, m_numResolutionValues, menuString ) )
        {
            break;
        }

        m_resolutionValues[ m_numResolutionValues ] = supported[ i ];
        m_numResolutionValues++;
    }
}

//===========================================================================
// CGuiScreenDisplay::SetUpAntiAliasingRow
//===========================================================================
// Description: Turns the page's Colour Depth row into the Anti-aliasing
//              row: new label, and values Off / 2x / 4x / 8x (one per
//              Win32Platform anti-aliasing level, in the same order).
//
// Constraints: Call before the row's menu item is added.
//
// Parameters:  pLabel - the row's label text ("ColourDepth")
//              pValues - the row's value text ("ColourDepth_Value")
//
// Return:      N/A.
//
//===========================================================================
void CGuiScreenDisplay::SetUpAntiAliasingRow( Scrooby::Text* pLabel, Scrooby::Text* pValues )
{
    // The label is a single-string text object; its text-bible string
    // ("Colour Depth") is replaced by a hard-coded one.
    rAssert( pLabel != NULL );
    if( pLabel != NULL )
    {
        SetMultiTextString( pLabel, 0, ANTI_ALIASING_LABEL );
    }

    rAssert( pValues != NULL );
    m_numAntiAliasingValues = 0;

    int numLevels = Win32Platform::GetNumAntiAliasingLevels();
    for( int i = 0; i < numLevels; i++ )
    {
        int samples = Win32Platform::GetAntiAliasingLevel( i );

        char valueText[ 16 ];
        if( samples == 0 )
        {
            strcpy_s( valueText, ANTI_ALIASING_OFF_VALUE );
        }
        else
        {
            sprintf_s( valueText, ANTI_ALIASING_VALUE_FORMAT, samples );
        }

        if( !SetMultiTextString( pValues, m_numAntiAliasingValues, valueText ) )
        {
            break;
        }

        m_numAntiAliasingValues++;
    }
}
