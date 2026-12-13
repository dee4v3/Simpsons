//=============================================================================
// Copyright (c) 2002 Radical Games Ltd.  All rights reserved.
//=============================================================================


#ifndef _PURE3D_HPP
#define _PURE3D_HPP
#ifdef RAD_PS2
//
// Inlcuding p3d.hpp makes our build dependancies really really big.  Please
// include only the files that you actually need
//
    #error DON'T INCLUDE THIS!!! It's a huge pain if you do
#endif
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\array.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\bmp.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\camera.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\context.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\directionallight.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\drawable.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\entity.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\entitytable.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\file.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\font.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\gameattr.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\geometry.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\image.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\imageconverter.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\imagefactory.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\imagefont.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\inventory.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\light.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\loadmanager.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\locator.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\matrixstack.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\memheap.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\mipmapfilter.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\p3dtypes.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\png.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\pointcamera.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\pointlight.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\texturefont.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\primgroup.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\refcounted.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\safecast.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\shader.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\sprite.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\billboardobject.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\targa.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\textstring.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\texture.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\unicode.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\utility.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\vectorcamera.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\vertexlist.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\view.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/animate.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/billboardobjectanimation.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/cameraanimation.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/channel.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/drawablepose.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/event.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/eventanimation.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/expression.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/expressionanimation.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/lightanimation.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/multicontroller.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/polyskin.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/pose.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/poseanimation.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/sequencer.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/skeleton.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/textureanimation.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/vertexoffsetexpression.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\anim/visibilityanimation.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\effects/effect.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\effects/optic.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\effects/opticcorona.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\effects/opticlensflare.hpp>
#include <C:\ipworkingmain\Simpsons\game\libs\pure3d\p3d\effects/particlesystem.hpp>
#endif

