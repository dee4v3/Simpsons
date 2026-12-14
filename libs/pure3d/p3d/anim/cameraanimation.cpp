//=============================================================================
// Copyright (c) 2002 Radical Games Ltd.  All rights reserved.
//=============================================================================


#include <p3d/anim/cameraanimation.hpp>
#include <p3d/anim/channel.hpp>
#include <p3d/error.hpp>
#include <p3d/vectorcamera.hpp>
#include <radmath/radmath.hpp>

using namespace RadicalMathLibrary;

//-------------------------------------------------------------------------
// Camera cut detection (see DetectCameraCut)
//
// A camera animation can hold several shots back to back: one shot ends on
// a whole frame and the next starts on the following frame somewhere else.
// Interpolating across that step would show a camera halfway between the
// two shots, so the controller snaps to the whole frame instead.
//
// The original test called any step longer than cameraCutEpsilon a cut.
// That only works at 30 fps, where a camera is shown on whole frames anyway.
// Above 30 fps it also caught every smooth move faster than 15 m/s (0.5 m
// per 30 fps frame), such as the mission start fly-ins, which then never
// interpolated and moved in 30 Hz steps. A step is now a cut only if it is
// also cameraCutNeighbourRatio times longer than the steps just before and
// after it: a jump between shots stands out from its neighbours, and steady
// motion does not. Across the game's camera animations, smooth steps are at
// most about 1.02 times their neighbours, and cuts at least 20 times.
//-------------------------------------------------------------------------
const float cameraCutEpsilon = 0.5f;        // shortest step (metres, or look-vector length) that can be a cut
const float cameraCutNeighbourRatio = 4.0f; // how many times longer than the neighbouring steps a cut must be
const bool detectCameraCut = true;

//=========================================================================
// ChannelStep
//=========================================================================
// Description: How far a vector channel moves from one frame to another.
//              Frames outside the animation clamp to its first or last key.
//
// Parameters:  channel - the position or look channel
//              from, to - the two frames to compare
//
// Return:      the length of the change between the two frames
//=========================================================================
static inline float ChannelStep(const tVectorChannel* channel, float from, float to)
{
    rmt::Vector fromValue, toValue;
    channel->GetValue(from, &fromValue);
    channel->GetValue(to, &toValue);
    fromValue.Sub(toValue);
    return fromValue.Magnitude();
}

//=========================================================================
// IsCameraCut
//=========================================================================
// Description: Whether a channel jumps between two consecutive whole frames
//              (a cut between shots) rather than moving smoothly.
//
// Parameters:  channel - the position or look channel
//              frame0 - a whole frame
//              frame1 - the whole frame after it
//
// Return:      true if the step is long in itself and much longer than the
//              steps on either side of it
//=========================================================================
static inline bool IsCameraCut(const tVectorChannel* channel, float frame0, float frame1)
{
    float step = ChannelStep(channel, frame0, frame1);
    if(step <= cameraCutEpsilon)
    {
        return false;
    }

    float stepBefore = ChannelStep(channel, frame0 - 1.0f, frame0);
    float stepAfter  = ChannelStep(channel, frame1, frame1 + 1.0f);
    return step > cameraCutNeighbourRatio * rmt::Max(stepBefore, stepAfter);
}

//=========================================================================
// DetectCameraCut
//=========================================================================
// Description: Snaps the frame to a whole frame when the camera is on a cut,
//              so it is never shown between the two shots.
//
// Parameters:  frame - the frame to evaluate; replaced by the whole frame
//                      before it if that step is a cut
//              pos, look - the camera's position and look channels (either
//                      may be NULL)
//
// Return:      void
//=========================================================================
static inline void DetectCameraCut(float* frame, const tVectorChannel* pos, const tVectorChannel* look)
{
    if(detectCameraCut)
    {
        // integer values to snap to if we are in a cut
        float frame0 = floorf(*frame);
        float frame1 = floorf(*frame + 1.0f);

        if(((pos != NULL) && IsCameraCut(pos, frame0, frame1)) ||
           ((look != NULL) && IsCameraCut(look, frame0, frame1)))
        {
            *frame = frame0;
        }
    }
}

//*********************************************************
// Class tCameraAnimationController
//*********************************************************
tCameraAnimationController::tCameraAnimationController() : 
    tBlendFrameController(),
    mCamera(NULL)
{
    mOffsetMatrix.Identity();
}

//---------------------------------------------------------
tCameraAnimationController::tCameraAnimationController(tCameraAnimationController* c) :
    tBlendFrameController(c),
    mCamera(NULL)
{
    SetOffsetMatrix( c->mOffsetMatrix );
    SetCamera(c->mCamera);
}

//---------------------------------------------------------
tCameraAnimationController::~tCameraAnimationController()
{
    tRefCounted::Release(mCamera);
}

//---------------------------------------------------------
tFrameController* tCameraAnimationController::Clone(void)
{
    return new tCameraAnimationController(this);
}

//---------------------------------------------------------
void tCameraAnimationController::SetCamera(tVectorCamera* camera)
{
    tRefCounted::Assign(mCamera, camera);
}

//---------------------------------------------------------
bool tCameraAnimationController::ValidateAnimation(tAnimation* anim)
{
    return (anim->GetAnimationType()==Pure3DAnimationTypes::CAMERA_CAM);
}

//---------------------------------------------------------
void tCameraAnimationController::UpdateNoBlending()
{
    // If there is no destination, why do the work?
    if (mCamera == NULL) 
        return;

    tAnimation* anim = playInfo[0].GetAnimation();
    float frame = playInfo[0].GetCurrentFrame();


    const tVectorChannel *pos  = NULL;
    const tVectorChannel *look = NULL;
    const tVectorChannel *up   = NULL;
    const tFloat1Channel *fov  = NULL;
    // Added by Bryan Ewert on 22 Feb 2002
    const tFloat1Channel *nclp = NULL;
    const tFloat1Channel *fclp = NULL;

    const tAnimationGroup* animationGroup = anim->GetGroupById(0);
    if(animationGroup)
    {
        pos  = animationGroup->GetVectorChannel(Pure3DAnimationChannels::Camera::TRANSLATION_TRAN);
        look = animationGroup->GetVectorChannel(Pure3DAnimationChannels::Camera::LOOKVECTOR_LOOK);
        up   = animationGroup->GetVectorChannel(Pure3DAnimationChannels::Camera::UPVECTOR_UP);
        fov  = animationGroup->GetFloat1Channel(Pure3DAnimationChannels::Camera::FIELDOFVIEW_FOV);
        // Added by Bryan Ewert on 22 Feb 2002
        nclp = animationGroup->GetFloat1Channel(Pure3DAnimationChannels::Camera::NEARCLIP_NCLP);
        fclp = animationGroup->GetFloat1Channel(Pure3DAnimationChannels::Camera::FARCLIP_FCLP);

        Vector v(0.0f,0.0f,0.0f);

        DetectCameraCut(&frame, pos, look);

        if (pos != NULL)
        {
            pos->GetValue(frame, &v);
            mOffsetMatrix.Transform( v, &v );
            mCamera->SetPosition(v);
        }

        rmt::Matrix rotationMatrix = mOffsetMatrix;
        rotationMatrix.FillTranslate( rmt::Vector( 0.0f, 0.0f, 0.0f ) );
        if (look != NULL)
        {
            look->GetValue(frame, &v);
            rotationMatrix.Transform( v, &v );
            mCamera->SetDirection(v);
        }

        if (up != NULL)
        {
            up->GetValue(frame, &v);
            rotationMatrix.Transform( v, &v );
            mCamera->SetUpVector(v);
        }

        // Set the FOV preserving the aspec ratio
        if (fov != NULL)
        {
            float prevfov, aspect;
            fov->GetValue(frame, &(v.x));
            mCamera->GetFOV(&prevfov, &aspect);
            mCamera->SetFOV(v.x, aspect);
        }

        // Added by Bryan Ewert on 22 Feb 2002
        if (nclp != NULL)
        {
            nclp->GetValue(frame, &(v.x));
            mCamera->SetNearPlane(v.x);
        }

        if (fclp != NULL)
        {
            fclp->GetValue(frame, &(v.x));
            mCamera->SetFarPlane(v.x);
        }

    }
}

//---------------------------------------------------------
void tCameraAnimationController::UpdateWithBlending()
{
    // If there is no destination, why do the work?
    if (mCamera == NULL) return;

    Vector vpos(0.0f, 0.0f, 0.0f);
    Vector vlook(0.0f, 0.0f, 0.0f);
    Vector vup(0.0f, 0.0f, 0.0f);
    float vfov = 0.0f;
    float vnclp = 0.0f;
    float vfclp = 0.0f;

    for (int a=0; a < nAnim; a++)
    {
        tAnimation* anim = playInfo[a].GetAnimation();
        float frame = playInfo[a].GetCurrentFrame();
        float weight = playInfo[a].GetWeight();

        if (a == 0) 
        {
            weight = 1.0F;
        }

        const tVectorChannel *pos  = NULL;
        const tVectorChannel *look = NULL;
        const tVectorChannel *up   = NULL;
        const tFloat1Channel *fov  = NULL;
        // Added by Bryan Ewert on 22 Feb 2002
        const tFloat1Channel *nclp = NULL;
        const tFloat1Channel *fclp = NULL;

        const tAnimationGroup* animationGroup = anim->GetGroupById(0);
        if(animationGroup)
        {
            pos  = animationGroup->GetVectorChannel(Pure3DAnimationChannels::Camera::TRANSLATION_TRAN);
            look = animationGroup->GetVectorChannel(Pure3DAnimationChannels::Camera::LOOKVECTOR_LOOK);
            up   = animationGroup->GetVectorChannel(Pure3DAnimationChannels::Camera::UPVECTOR_UP);
            fov  = animationGroup->GetFloat1Channel(Pure3DAnimationChannels::Camera::FIELDOFVIEW_FOV);
            // Added by Bryan Ewert on 22 Feb 2002
            nclp = animationGroup->GetFloat1Channel(Pure3DAnimationChannels::Camera::NEARCLIP_NCLP);
            fclp = animationGroup->GetFloat1Channel(Pure3DAnimationChannels::Camera::FARCLIP_FCLP);

            Vector v(0.0f,0.0f,0.0f);

            DetectCameraCut(&frame, pos, look);

            if (pos != NULL)
            {
                pos->GetValue(frame, &v);
                vpos.ScaleAdd(weight, v);
            }

            if (look != NULL)
            {
                look->GetValue(frame, &v);
                vlook.ScaleAdd(weight, v);
            }

            if (up != NULL)
            {
                up->GetValue(frame, &v);
                vup.ScaleAdd(weight, v);
            }

            if (fov != NULL)
            {
                fov->GetValue(frame, &(v.x));
                vfov += weight * v.x;
            }

            // Added by Bryan Ewert on 22 Feb 2002
            if (nclp != NULL)
            {
                nclp->GetValue(frame, &(v.x));
                vnclp += weight * v.x;
            }

            if (fclp != NULL)
            {
                fclp->GetValue(frame, &(v.x));
                vfclp += weight * v.x;
            }

        }
    }

    mCamera->SetPosition(vpos);
    mCamera->SetDirection(vlook);
    mCamera->SetUpVector(vup);

    float prevfov, aspect;
    mCamera->GetFOV(&prevfov, &aspect);
    mCamera->SetFOV(vfov, aspect);

    // Added by Bryan Ewert on 22 Feb 2002
    mCamera->SetNearPlane(vnclp);
    mCamera->SetFarPlane(vfclp);

}

void tCameraAnimationController::SetOffsetMatrix( const rmt::Matrix& m )
{
    mOffsetMatrix = m;
}




