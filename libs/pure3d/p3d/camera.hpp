//=============================================================================
// Copyright (c) 2002 Radical Games Ltd.  All rights reserved.
//=============================================================================


#ifndef __CAMERA_HPP__
#define __CAMERA_HPP__

#include <p3d/entity.hpp>
#include <p3d/loadmanager.hpp>

// This is the basic camera, it can be used as is as a 
// or extended to support other means of position 
// specification (see tPointCamera and tVectorCamera)
class tCamera: public tEntity
{
public:
    enum ClipCode { CLIP_NEAR = 0x1,  CLIP_FAR = 0x2, 
                         CLIP_TOP = 0x4,   CLIP_BOTTOM = 0x8, 
                         CLIP_LEFT = 0x10, CLIP_RIGHT = 0x20};

    tCamera();
    tCamera(tCamera*);

    // field of view
    //
    // fov is the HORIZONTAL field of view in radians and aspect is the width
    // divided by the height of the view (the projection uses
    // halfWidth = tan(fov/2) * near and halfHeight = halfWidth / aspect).
    // These are the AUTHORED values, as the view was designed for a 4:3
    // display. GetFOV, GetFieldOfView and GetAspectRatio always return them
    // unchanged, so code that reads them back and sets them again stays
    // stable whether or not Hor+ (below) is enabled.
    virtual void  SetFOV (float  fov, float aspect);   
    virtual void  GetFOV (float* fov, float* aspect);  
    float GetFieldOfView(void) { return fov; }
    float GetAspectRatio(void) { return aspect; }

    // Hor+ widescreen (opt-in, off by default)
    //
    // When enabled, the camera keeps the authored VERTICAL field of view and
    // widens the horizontal one to fill a display that is wider than 4:3,
    // instead of stretching the 4:3 image sideways. With
    //     k = (displayWidth / displayHeight) / (4 / 3)
    // the EFFECTIVE values are
    //     effectiveAspect = aspect * k
    //     effectiveFov    = 2 * atan(k * tan(fov / 2))
    // so tan(effectiveFov / 2) / effectiveAspect == tan(fov / 2) / aspect,
    // i.e. the vertical field of view is unchanged. Example: the 78 degree
    // gameplay camera becomes about 94.4 degrees wide at 16:9, 88.4 at 16:10
    // and 110.4 at 2560x1080 (21:9), while staying about 62.5 degrees tall.
    // A display narrower than 4:3 (5:4, k = 0.9375) keeps the same vertical
    // view and is about 74.4 degrees across, instead of a squashed image.
    //
    // The effective values are used only for the projection (SetState), the
    // clip planes, PointClipCode, SphereVisibleCamera and the camera <-> view
    // conversions. k is taken from the current display on every SetFOV and
    // SetState, so a resolution change applies on the next frame. With Hor+
    // disabled, or on a 4:3 display (k == 1), the effective values are
    // exactly the authored ones and every result is unchanged.
    //
    // Enable it only for cameras whose view fills the screen width and was
    // authored for a 4:3 screen (the world gameplay and cut-scene cameras),
    // not for cameras that draw into a fixed-shape window such as the HUD map.
    void  EnableHorPlus(bool enable);
    bool  IsHorPlusEnabled(void) { return horPlusEnabled; }
    float GetEffectiveFOV(void) { return effectiveFov; }
    float GetEffectiveAspectRatio(void) { return effectiveAspect; }

    // near and far clipping planes
    virtual void SetNearPlane(float);
    virtual float GetNearPlane(void);
    
    virtual void SetFarPlane(float);
    virtual float GetFarPlane(void);

    virtual void GetCameraSpaceClipPlane(ClipCode which, rmt::Plane* plane);
    virtual void GetWorldSpaceClipPlane(ClipCode which, rmt::Plane* plane);

    // utility functions to retrieve information about transformations
    virtual const rmt::Matrix& GetWorldToCameraMatrix(void);
    virtual const rmt::Matrix& GetCameraToWorldMatrix(void);

    virtual void CameraToWorld(const rmt::Vector& cam, rmt::Vector* world);
    virtual void WorldToCamera(const rmt::Vector& world, rmt::Vector* camera);

    virtual bool CameraToView(const rmt::Vector& cam, rmt::Vector* view);
    virtual bool WorldToView(const rmt::Vector& world, rmt::Vector* view);

    void ViewToCamera(const rmt::Vector& view, rmt::Vector* line1, rmt::Vector* line2);
    void ViewToWorld(const rmt::Vector& view, rmt::Vector* line1, rmt::Vector* line2);

    virtual bool PointVisibleCamera(const rmt::Vector& cameraSpacePoint);
    virtual bool SphereVisibleCamera(const rmt::Vector& cameraSpaceCentre, float radius);

    virtual bool PointVisible(const rmt::Vector& worldSpacePoint);
    virtual bool SphereVisible(const rmt::Vector& worldSpaceCentre, float radius);

    virtual unsigned PointClipCode(const rmt::Vector& cameraSpacePoint);

    virtual void GetWorldLookAtDirection(rmt::Vector *v);
    virtual void GetWorldPosition(rmt::Vector *pos);  
  
    // Sets a matrix to be used as the camera transformation matrix. 
    // This can interfere with the operation of derived classes, be cautious
    // if using it in conjunction with them (you might want to overrride it)
    virtual void SetCameraMatrix(rmt::Matrix* CameraMatrix);

    // copy this camera's state into pddi
    virtual void SetState(void);

protected:
    virtual ~tCamera();
    virtual void Update(void);

    // Recomputes the effective field of view and aspect from the authored
    // ones and the current display, then the projection scale and clip
    // planes that depend on them.
    void UpdateEffectiveFOV(void);

    float fov;      // authored horizontal field of view (radians)
    float aspect;   // authored width / height

    float nearPlane, farPlane;

    // derived from the EFFECTIVE field of view and aspect
    float fovScaleX,fovScaleY;
    float leftPlaneX, leftPlaneZ;
    float rightPlaneX, rightPlaneZ;
    float upPlaneY, upPlaneZ;
    float downPlaneY, downPlaneZ;

    rmt::Matrix worldToCamera;
    rmt::Matrix cameraToWorld;

    bool updated;

    // Hor+ widescreen state (see EnableHorPlus)
    bool  horPlusEnabled;   // opt-in flag, false by default
    float horPlusScale;     // the display scale k the effective values were computed with
    float effectiveFov;     // horizontal field of view used for projection and culling
    float effectiveAspect;  // width / height used for projection and culling
};

class tCameraLoader : public tSimpleChunkHandler
{
public:
    tCameraLoader();

protected:
    ~tCameraLoader() {}
    tEntity* LoadObject(tChunkFile*, tEntityStore*);
};

#endif

