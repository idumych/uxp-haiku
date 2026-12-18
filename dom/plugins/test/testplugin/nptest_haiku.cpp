/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/*
 * The test plugin on Haiku: windowless only (see NPEvent in npapi.h). The
 * browser hands it a pixel buffer to draw into, and mouse, keyboard and
 * focus events, all through NPP_HandleEvent.
 *
 * It draws a solid colour (drawmode="solid"), or by default a grey box with a
 * black frame, a blue frame inside it while it has the keyboard focus, a red
 * square where the mouse was last pressed and one 4-pixel bar per key typed,
 * so a screenshot shows which events arrived. Scripts read the same state
 * through getLastMouseX/Y, getMouseUpEventCount, getLastKeyText,
 * getFocusState and getPaintCount.
 */

#include "nptest_platform.h"
#include "npapi.h"

#include <string.h>

#include <interface/GraphicsDefs.h>

using namespace std;

struct _PlatformData {
  int32_t downX;     // last mouse-down position, or -1
  int32_t downY;
  int32_t keyCount;  // key-down events seen
};

bool
pluginSupportsWindowMode()
{
  return false;
}

bool
pluginSupportsWindowlessMode()
{
  return true;
}

NPError
pluginInstanceInit(InstanceData* instanceData)
{
  NPNToolkitType toolkit = (NPNToolkitType)0;
  if (NPN_GetValue(instanceData->npp, NPNVToolkit, &toolkit) != NPERR_NO_ERROR ||
      toolkit != NPNVHaiku) {
    return NPERR_INCOMPATIBLE_VERSION_ERROR;
  }

  instanceData->platformData =
    static_cast<PlatformData*>(NPN_MemAlloc(sizeof(PlatformData)));
  if (!instanceData->platformData)
    return NPERR_OUT_OF_MEMORY_ERROR;
  instanceData->platformData->downX = -1;
  instanceData->platformData->downY = -1;
  instanceData->platformData->keyCount = 0;
  return NPERR_NO_ERROR;
}

void
pluginInstanceShutdown(InstanceData* instanceData)
{
  NPN_MemFree(instanceData->platformData);
  instanceData->platformData = 0;
}

void
pluginDoSetWindow(InstanceData* instanceData, NPWindow* newWindow)
{
  instanceData->window = *newWindow;
}

void
pluginWidgetInit(InstanceData* instanceData, void* oldWindow)
{
  // Windowless only: never called.
}

// A colour (0xAARRGGBB) as a pixel of the drawable's colour space.
static uint32_t
toPixel(uint32_t argb, uint32_t colorSpace)
{
  uint32_t a = argb >> 24;
  if (colorSpace != B_RGBA32) {
    return argb | 0xFF000000;
  }
  // B_RGBA32 here is premultiplied.
  uint32_t r = ((argb >> 16) & 0xFF) * a / 255;
  uint32_t g = ((argb >> 8) & 0xFF) * a / 255;
  uint32_t b = (argb & 0xFF) * a / 255;
  return (a << 24) | (r << 16) | (g << 8) | b;
}

// Fills the rectangle (right/bottom exclusive), clipped to clip.
static void
fillRect(const NPHaikuDrawable* d, const NPRect& clip,
         int32_t left, int32_t top, int32_t right, int32_t bottom,
         uint32_t argb)
{
  if (left < clip.left) left = clip.left;
  if (top < clip.top) top = clip.top;
  if (right > clip.right) right = clip.right;
  if (bottom > clip.bottom) bottom = clip.bottom;
  if (left < 0) left = 0;
  if (top < 0) top = 0;
  if (right > d->width) right = d->width;
  if (bottom > d->height) bottom = d->height;
  if (left >= right || top >= bottom)
    return;

  uint32_t pixel = toPixel(argb, d->colorSpace);
  for (int32_t y = top; y < bottom; y++) {
    uint32_t* row = reinterpret_cast<uint32_t*>(
      static_cast<uint8_t*>(d->bits) + y * d->bytesPerRow);
    for (int32_t x = left; x < right; x++)
      row[x] = pixel;
  }
}

static void
strokeRect(const NPHaikuDrawable* d, const NPRect& clip,
           int32_t left, int32_t top, int32_t right, int32_t bottom,
           int32_t thickness, uint32_t argb)
{
  fillRect(d, clip, left, top, right, top + thickness, argb);
  fillRect(d, clip, left, bottom - thickness, right, bottom, argb);
  fillRect(d, clip, left, top, left + thickness, bottom, argb);
  fillRect(d, clip, right - thickness, top, right, bottom, argb);
}

static void
pluginDraw(InstanceData* instanceData, const NPEvent* event)
{
  const NPHaikuDrawable* d = event->drawable;
  if (!d || !d->bits)
    return;

  notifyDidPaint(instanceData);

  const NPRect& clip = event->updateRect;
  int32_t width = instanceData->window.width;
  int32_t height = instanceData->window.height;

  if (instanceData->scriptableObject->drawMode == DM_SOLID_COLOR) {
    // Drawing a solid colour, for reftests.
    fillRect(d, clip, 0, 0, width, height,
             instanceData->scriptableObject->drawColor);
    return;
  }

  // A grey box with a 3-pixel black frame, as the GTK test plugin draws.
  fillRect(d, clip, 0, 0, width, height, 0xFF808080);
  strokeRect(d, clip, 0, 0, width, height, 3, 0xFF000000);

  if (instanceData->focusState == ACTIVATION_STATE_ACTIVATED)
    strokeRect(d, clip, 5, 5, width - 5, height - 5, 3, 0xFF0000FF);

  PlatformData* pd = instanceData->platformData;
  if (pd->downX >= 0) {
    fillRect(d, clip, pd->downX - 5, pd->downY - 5, pd->downX + 5,
             pd->downY + 5, 0xFFFF0000);
  }
  for (int32_t i = 0; i < pd->keyCount && i < 40; i++) {
    int32_t x = 12 + i * 6;
    fillRect(d, clip, x, height - 20, x + 4, height - 12, 0xFF00A000);
  }
}

static void
invalidateAll(InstanceData* instanceData)
{
  NPRect r;
  r.left = 0;
  r.top = 0;
  r.right = instanceData->window.width;
  r.bottom = instanceData->window.height;
  NPN_InvalidateRect(instanceData->npp, &r);
}

int16_t
pluginHandleEvent(InstanceData* instanceData, void* event)
{
  const NPEvent* ev = static_cast<const NPEvent*>(event);
  PlatformData* pd = instanceData->platformData;

  switch (ev->type) {
    case NPHaikuDrawEvent:
      pluginDraw(instanceData, ev);
      return 1;

    case NPHaikuMouseMovedEvent:
      instanceData->lastMouseX = ev->x;
      instanceData->lastMouseY = ev->y;
      return 0;

    case NPHaikuMouseDownEvent:
    case NPHaikuMouseUpEvent:
      instanceData->lastMouseX = ev->x;
      instanceData->lastMouseY = ev->y;
      if (ev->type == NPHaikuMouseUpEvent) {
        instanceData->mouseUpEventCount++;
      } else {
        pd->downX = ev->x;
        pd->downY = ev->y;
        invalidateAll(instanceData);
      }
      return 1;

    case NPHaikuKeyDownEvent:
      // Printable characters are kept for getLastKeyText(), as on Windows.
      if ((unsigned char)ev->bytes[0] >= 0x20 && ev->bytes[0] != 0x7f /* B_DELETE */) {
        instanceData->lastKeyText.assign(ev->bytes,
                                         strnlen(ev->bytes, sizeof(ev->bytes)));
      }
      pd->keyCount++;
      invalidateAll(instanceData);
      return 1;

    case NPHaikuKeyUpEvent:
      return 1;

    case NPHaikuFocusInEvent:
    case NPHaikuFocusOutEvent:
      instanceData->focusState = ev->type == NPHaikuFocusInEvent ?
        ACTIVATION_STATE_ACTIVATED : ACTIVATION_STATE_DEACTIVATED;
      instanceData->focusEventCount++;
      invalidateAll(instanceData);
      return 1;

    default:
      return 0;
  }
}

int32_t pluginGetEdge(InstanceData* instanceData, RectEdge edge)
{
  // Window-mode plugins only.
  return NPTEST_INT32_ERROR;
}

int32_t pluginGetClipRegionRectCount(InstanceData* instanceData)
{
  // Window-mode plugins only.
  return NPTEST_INT32_ERROR;
}

int32_t pluginGetClipRegionRectEdge(InstanceData* instanceData,
    int32_t rectIndex, RectEdge edge)
{
  // Window-mode plugins only.
  return NPTEST_INT32_ERROR;
}

void pluginDoInternalConsistencyCheck(InstanceData* instanceData, string& error)
{
}
