#pragma once
namespace Ams {
bool active();
void enter();
void paint();
#ifdef HOSYOND
void beginGesture(int x,int y);
void cancelGesture();
void drag(int axis,int dx,int dy);
void release(int direction,bool moved,int x,int y);
#endif
void touch(int x,int y);
void tick();
bool background();
}
bool inventoryWorkerRunning();
