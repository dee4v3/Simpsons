//=============================================================================
// Copyright (C) 2002 Radical Entertainment Ltd.  All rights reserved.
//
// File:        pccam.cpp
//
// Description: Implement PCCam
//
// History:     7/25/2003 + Created -- Cary Brisebois
//
//=============================================================================

//========================================
// System Includes
//========================================
// Foundation Tech
#include <raddebug.hpp>
#include <radmath/radmath.hpp>

//========================================
// Project Includes
//========================================
#include <camera/pccam.h>
#include <camera/isupercamtarget.h>
#include <camera/supercammanager.h>
#include <camera/supercamcentral.h>
#include <camera/supercamconstants.h>
#include <camera/supercamcontroller.h>

#include <worldsim/character/character.h>
#include <worldsim/character/charactercontroller.h>
#include <worldsim/character/charactermappable.h>
#include <worldsim/avatarmanager.h>
#include <worldsim/avatar.h>

#include <ai/actor/intersectionlist.h>
#include <choreo/utility.hpp>

#include <input/inputmanager.h>
#include <input/usercontrollerwin32.h>
#include <input/mouse.h>
#include <input/realcontroller.h>

#include <roads/geometry.h>

//*****************************************************************************
//
// Global Data, Local Data, Local Classes
//
//*****************************************************************************
const float DEFAULT_LENGTH = 5.5f;
const float gMaxRodLength = DEFAULT_LENGTH;
const float gMinRodLength = 0.6f;

const rmt::Vector gOffset( 0.0f, 1.75f, 0.0f );

const float DEFAULT_PITCH = 0.24f;      // ~14 deg above horizontal looking gently down
const float MIN_PITCH = -0.35f;         // ~20 deg looking up
const float MAX_PITCH = 1.15f;          // ~66 deg looking down (avoids overhead gimbal lock)

const float MOUSE_YAW_SCALE = 0.0045f;   // radians per raw DirectInput count (scaled by mousesensitivityx)
const float MOUSE_PITCH_SCALE = 0.0038f; // radians per raw DirectInput count (scaled by mousesensitivityy)
const float STICK_YAW_SPEED = 2.4f;      // radians/sec for keyboard/gamepad camera rotate
const float STICK_PITCH_SPEED = 1.6f;    // radians/sec for keyboard/gamepad camera pitch

const float CAMERA_WALL_CLEARANCE = 0.25f;
const float CAMERA_RECOVER_SPEED = 8.0f;

const float gMaxLookUp = 1.5f;

//*****************************************************************************
//
// Public Member Functions
//
//*****************************************************************************

//=============================================================================
// PCCam::PCCam
//=============================================================================
// Description: Constructor.
//
// Parameters:  None.
//
// Return:      N/A.
//
//=============================================================================
PCCam::PCCam() :
    mTarget( NULL ),
    mCollisionOffset( NULL ),
    mNumCollisions( 0 ),
    m_fAngularSpeed( 0.0f ),
    m_fYawVelocity( 0.0f ),
    m_fPitchVelocity( 0.0f ),
    mFOVDelta( 0.0f ),
    mLastPCCamFacing( 0 ),
    m_fInterpolationSpeed( 0.1f ),
    mYaw( 0.0f ),
    mPitch( DEFAULT_PITCH ),
    mCurrentDist( DEFAULT_LENGTH ),
    mMouseDeltaX( 0.0f ),
    mInitialized( false )
{
    mGroundOffset.Set( 0.0f, 0.0f, 0.0f );
}

//=============================================================================
// PCCam::~PCCam
//=============================================================================
// Description: Destructor.
//
// Parameters:  None.
//
// Return:      N/A.
//
//=============================================================================
PCCam::~PCCam()
{
}

//=============================================================================
// PCCam::GetCameraHeadingXZ
//=============================================================================
void PCCam::GetCameraHeadingXZ( rmt::Vector* heading ) const
{
    rmt::Vector fwd = choreo::DEFAULT_FACING_VECTOR;
    choreo::RotateYVector( mYaw, fwd );
    fwd.y = 0.0f;
    *heading = fwd;
}

//=============================================================================
// PCCam::Update
//=============================================================================
// Description: Third-person mouse-look orbit camera with explicit yaw/pitch
//              state so collisions or transitions never corrupt look direction
//              or fight character movement.
//
// Parameters:  ( unsigned int milliseconds )
//
// Return:      void 
//
//=============================================================================
void PCCam::Update( unsigned int milliseconds )
{
    rAssert( mTarget );
    if ( !mTarget )
    {
        return;
    }

    float dt = rmt::Clamp( milliseconds * 0.001f, 0.0f, 0.1f );
    float timeMod = milliseconds / 16.0f;

    rmt::Vector targetPos;
    mTarget->GetPosition( &targetPos );

    const bool isCut = GetFlag( (Flag)CUT );
    const bool isFirst = GetFlag( (Flag)FIRST_TIME );

    if ( !mInitialized || isFirst || isCut )
    {
        bool yawSet = false;
        if ( !isCut && isFirst )
        {
            // Exiting a car or transitioning from another camera: inherit its
            // horizontal heading so there is no jarring snap.
            rmt::Vector camHeading;
            GetHeading( &camHeading );
            camHeading.y = 0.0f;
            if ( camHeading.MagnitudeSqr() > 0.001f )
            {
                mYaw = choreo::GetWorldAngle( camHeading.x, camHeading.z );
                yawSet = true;
            }
        }

        if ( !yawSet )
        {
            rmt::Vector targetHeading;
            mTarget->GetHeading( &targetHeading );
            targetHeading.y = 0.0f;
            if ( targetHeading.MagnitudeSqr() > 0.001f )
            {
                mYaw = choreo::GetWorldAngle( targetHeading.x, targetHeading.z );
            }
        }

        mPitch = DEFAULT_PITCH;
        mCurrentDist = DEFAULT_LENGTH;
        mFOVDelta = 0.0f;
        mMouseDeltaX = 0.0f;
        m_fYawVelocity = 0.0f;
        m_fPitchVelocity = 0.0f;
        mInitialized = true;

        UserController* uc = GetInputManager()->GetController( 0 );
        if ( uc )
        {
            uc->ResetMouseLookDelta();
        }
    }

    // Consume full accumulated raw DirectInput mouse deltas for this frame
    // (every buffered USB mouse packet summed together, zero deadzone).
    mMouseDeltaX = 0.0f;
    m_fAngularSpeed = timeMod;
    m_fPitchVelocity = 0.0f;
    m_fYawVelocity = 0.0f;

    float mouseX = 0.0f;
    float mouseY = 0.0f;
    UserController* uc = GetInputManager()->GetController( 0 );
    if ( uc )
    {
        uc->ConsumeMouseLookDelta( mouseX, mouseY );
    }

    float stickX = 0.0f;
    float stickY = 0.0f;

    if ( mController )
    {
        stickX = mController->GetAxisValue( SuperCamController::stickX );
        stickY = mController->GetAxisValue( SuperCamController::stickY );
        if ( GetSuperCamManager()->GetSCC( GetPlayerID() )->IsInvertedCameraEnabled() )
        {
            stickX = -stickX;
        }
    }

    // Update explicit yaw and pitch directly (responsive 1:1 mouse look, no floaty drift)
    mYaw += mouseX * MOUSE_YAW_SCALE + stickX * STICK_YAW_SPEED * dt;
    mYaw = choreo::Wrap( 0.0f, rmt::PI_2, mYaw );

    mPitch += mouseY * MOUSE_PITCH_SCALE - stickY * STICK_PITCH_SPEED * dt;
    mPitch = rmt::Clamp( mPitch, MIN_PITCH, MAX_PITCH );

    // Compute camera forward unit vector on XZ plane
    rmt::Vector forward;
    GetCameraHeadingXZ( &forward );

    // Anchor target at upper torso/head height
    rmt::Vector lookFrom = targetPos;
    lookFrom.Add( gOffset );

    rmt::Vector lookTo = lookFrom;

    // When pitching below horizontal (looking up), keep the camera safely above
    // the ground while smoothly tilting the look target upward.
    float orbitPitch = mPitch;
    if ( orbitPitch < 0.0f )
    {
        float lookUpFrac = -orbitPitch / (-MIN_PITCH);
        lookTo.y += gMaxLookUp * lookUpFrac;
        orbitPitch = rmt::Max( orbitPitch, -0.22f );
    }

    float cosPitch = rmt::Cos( orbitPitch );
    float sinPitch = rmt::Sin( orbitPitch );

    rmt::Vector backDir( -forward.x * cosPitch, sinPitch, -forward.z * cosPitch );
    rmt::Vector uncollidedPos = lookFrom + backDir * gMaxRodLength;

    // Resolve wall collision before SetCameraValues() so mCameraVirtualPosition
    // is never placed inside a building while a camera transition is active.
    IntersectionList& iList = GetSuperCamManager()->GetSCC( GetPlayerID() )->GetIntersectionList();

    float targetDist = gMaxRodLength;
    rmt::Vector intersection( 0.0f, 0.0f, 0.0f );
    if ( iList.TestCameraRay( lookFrom, uncollidedPos, &intersection, 0.05f ) )
    {
        float hitDist = ( intersection - lookFrom ).Magnitude() - CAMERA_WALL_CLEARANCE;
        targetDist = rmt::Clamp( hitDist, gMinRodLength, gMaxRodLength );
    }

    if ( isCut || isFirst || targetDist < mCurrentDist )
    {
        // Pull in immediately so the camera never clips through walls
        mCurrentDist = targetDist;
    }
    else
    {
        // Ease smoothly back out when obstructions clear
        float alpha = rmt::Clamp( CAMERA_RECOVER_SPEED * dt, 0.0f, 1.0f );
        mCurrentDist += ( targetDist - mCurrentDist ) * alpha;
    }

    rmt::Vector desiredPos = lookFrom + backDir * mCurrentDist;

    //---------  Goofin' with the FOV
    if ( mController )
    {
        float zoom = mController->GetValue( SuperCamController::zToggle );
        float FOV = GetFOV();

        if ( isCut )
        {
            FilterFov( zoom, SUPERCAM_DEFAULT_MIN_FOV, SUPERCAM_DEFAULT_MAX_FOV, FOV, mFOVDelta, 1.0f, timeMod );
        }
        else
        {
            FilterFov( zoom, SUPERCAM_DEFAULT_MIN_FOV, SUPERCAM_DEFAULT_MAX_FOV, FOV, mFOVDelta, SUPERCAM_DEFAULT_FOV_LAG, timeMod );
        }

        SetFOV( FOV );
    }

    SetNearPlane( 0.15f );
    SetCameraValues( milliseconds, desiredPos, lookTo );
    SetFlag( (Flag)FIRST_TIME, false );
}

//=============================================================================
// PCCam::UpdateForPhysics
//=============================================================================
// Description: Resolves camera obstructions using a thin raycast (so nearby
//              objects in front of the player never falsely trigger collision)
//              with immediate pull-in and smooth zoom-out recovery.
//
// Parameters:  ( unsigned int milliseconds )
//
// Return:      void 
//
//=============================================================================
void PCCam::UpdateForPhysics( unsigned int milliseconds )
{
    (void)milliseconds;

    if ( !mTarget )
    {
        SetFlag( (Flag)CUT, false );
        return;
    }

    rmt::Vector lookFrom;
    mTarget->GetPosition( &lookFrom );
    lookFrom.Add( gOffset );

    IntersectionList& iList = GetSuperCamManager()->GetSCC( GetPlayerID() )->GetIntersectionList();

    if ( GetFlag( (Flag)TRANSITION ) || GetFlag( (Flag)SHAKE ) )
    {
        // During a transition or shake, SetCameraValues( 0, ... ) would not move
        // the actual rendered camera (TransitionCamera scales by 0 ms), and the
        // intermediate spherical blend arc can still swing through a nearby wall.
        // Clamp the actual rendered camera position directly against walls.
        tPointCamera* cam = GetCameraNonConst();
        if ( cam )
        {
            rmt::Vector actualPos;
            rmt::Vector actualTarg;
            cam->GetPosition( &actualPos );
            cam->GetTarget( &actualTarg );

            rmt::Vector rayDir;
            rayDir.Sub( actualPos, lookFrom );
            float actualDist = rayDir.NormalizeSafe();

            rmt::Vector intersection( 0.0f, 0.0f, 0.0f );
            if ( actualDist > gMinRodLength &&
                 iList.TestCameraRay( lookFrom, actualPos, &intersection, 0.05f ) )
            {
                float hitDist = ( intersection - lookFrom ).Magnitude() - CAMERA_WALL_CLEARANCE;
                float clampedDist = rmt::Clamp( hitDist, gMinRodLength, actualDist );
                if ( clampedDist < actualDist )
                {
                    rmt::Vector clampedPos = lookFrom + rayDir * clampedDist;
                    CorrectDist( clampedPos, actualTarg );
                    cam->SetPosition( clampedPos );
                    cam->SetTarget( actualTarg );
                    cam->SetVUp( UpdateVUP( clampedPos, actualTarg ) );
                    SetFlag( (Flag)DIRTY_HEADING, true );
                }
            }
        }

        SetFlag( (Flag)CUT, false );
        return;
    }

    rmt::Vector desiredPos;
    GetPosition( &desiredPos );

    rmt::Vector rayDir;
    rayDir.Sub( desiredPos, lookFrom );
    float desiredDist = rayDir.NormalizeSafe();
    if ( desiredDist < gMinRodLength )
    {
        desiredDist = rmt::Clamp( mCurrentDist, gMinRodLength, gMaxRodLength );
        rmt::Vector forward;
        GetCameraHeadingXZ( &forward );
        rayDir.Set( -forward.x, rmt::Sin( DEFAULT_PITCH ), -forward.z );
        rayDir.NormalizeSafe();
        desiredPos = lookFrom + rayDir * desiredDist;
    }

    // Re-check against post-physics target position so character movement during
    // the physics substep cannot push the camera into a wall. Smooth zoom-out
    // recovery already ran once in PCCam::Update().
    float clampedDist = desiredDist;
    rmt::Vector intersection( 0.0f, 0.0f, 0.0f );
    if ( iList.TestCameraRay( lookFrom, desiredPos, &intersection, 0.05f ) )
    {
        float hitDist = ( intersection - lookFrom ).Magnitude() - CAMERA_WALL_CLEARANCE;
        clampedDist = rmt::Clamp( hitDist, gMinRodLength, desiredDist );
        if ( clampedDist < mCurrentDist )
        {
            mCurrentDist = clampedDist;
        }
    }

    rmt::Vector newPos = lookFrom + rayDir * clampedDist;

    if ( mGroundOffset.y > 0.0f )
    {
        newPos.Add( mGroundOffset );
    }

    SetNearPlane( 0.15f );

    rmt::Vector camTarg;
    GetTarget( &camTarg );
    SetCameraValues( 0, newPos, camTarg );

    SetFlag( (Flag)CUT, false );
}

//=============================================================================
// PCCam::SetCollisionOffset
//=============================================================================
// Description: Comment
//
// Parameters:  ( const rmt::Vector* offset, unsigned int numCollisions, const rmt::Vector& groundOffset )
//
// Return:      void 
//
//=============================================================================
void PCCam::SetCollisionOffset( const rmt::Vector* offset, unsigned int numCollisions, const rmt::Vector& groundOffset )
{
    mCollisionOffset = offset;
    mNumCollisions = numCollisions;
    mGroundOffset = groundOffset;
}

//=============================================================================
// PCCam::GetIntersectionRadius
//=============================================================================
// Description: Comment
//
// Parameters:  ()
//
// Return:      float 
//
//=============================================================================
float PCCam::GetIntersectionRadius() const
{
    return gMaxRodLength + 1.0f;
}

//*****************************************************************************
//
// Private Member Functions
//
//*****************************************************************************
