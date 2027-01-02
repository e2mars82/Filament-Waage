#pragma once
namespace Ams {
bool active();
bool restartBusy();
void enter(bool firstPrinter=false);
void paint();
void beginGesture(int x,int y);
void cancelGesture();
void drag(int axis,int dx,int dy);
void release(int direction,bool moved,int x,int y);
void touch(int x,int y);
void tick();
#ifdef HOSYOND
void beginScaleGesture();
void finishScaleGesture(bool commit);
bool scaleGestureActive();
#endif
bool background();
}
bool inventoryWorkerRunning();

#ifdef HOSYOND
// Draw only the normal scale monitor into the sprite, without a panel flush.
void renderScalePreview();
#endif
