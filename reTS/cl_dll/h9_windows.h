// ---- H9 windows ------------------------------------------------------------------------------------------------------------------
// Where H9's windows and panels lie: each in its own place, in the nearest free room when another one is there, or where the player has put it. While
// the cursor is up in one of H9's windows (the inventory, the faction, the bank, the menu of the use key) he moves them with the mouse. The places are
// in the archived cvar cl_h9_windows (those of the faction and the bank window in their own two), and h9_windows_reset forgets them all.
// docs\H9_VGUI.txt is what a player sees.
//
// h9_windows_calc.h has the rules (tested without the game, tests\windows_test.cpp), h9_windows.cpp the engine's part. With h9_customvgui 0 every
// window lies in its own place and none is moved.
#pragma once

#include "h9_windows_calc.h"

namespace vgui
{
class Panel;
}

// From H9Vgui_Init, before any window is made: its HUD element is the first of H9's, so its Think runs before theirs.
void H9Win_Init();

// The windows make room for each other and can be moved: h9_customvgui is not 0
bool H9Win_On();

// The number of a window from its name in cl_h9_windows (a-z 0-9 . _ -). grip: h9win::Grip. The windows of one group above 0 belong together.
int H9Win_Add(const char* key, h9win::Kind kind, int grip = h9win::GRIP_ALL, int group = 0);

// In every frame a window is drawn in, with its own place in x and y: where it lies. own: h9win::Desk::Show.
void H9Win_Show(int win, int w, int h, int& x, int& y, int own = -1);

// The window is only this part of what was shown for it: two windows that look for room together
void H9Win_Is(int win, int x, int y, int w, int h);

// The VGUI panel a window is drawn by, a child of the viewport: it goes to the front with the window. Cheap in every frame.
void H9Win_Panel(int win, vgui::Panel* panel, int part = 0);

// A window that is drawn with the HUD's own calls is drawn over the panels when it is in front of them: true when `draw` is called later in this
// frame, false when the caller draws now.
bool H9Win_Layer(int win, void (*draw)(float time), float time);

// A square window: this many pixels at its bottom right corner change its size with the mouse. True while they do, with the width he wants
bool H9Win_Size(int win, int corner, int& side);
// The mouse is free (one of H9's windows is open, a menu asked for it, or h9_mouse or N brought it up), so windows can be moved now
bool H9Win_MouseFree();
// This one goes back to its own place (h9_windows_reset: all of them)
void H9Win_Forget(int win);

// The player has put it where it is
bool H9Win_Placed(int win);
// He is holding it
bool H9Win_Held(int win);
// Two windows lie over each other with no room for both, and he has put neither there
bool H9Win_Crowded(int a, int b);
// The first lies over the second
bool H9Win_Over(int a, int b);

// A window that handles the mouse itself has been moved to here by the player
void H9Win_Put(int win, int x, int y, int w, int h);

// The mouse buttons, from the window that has the mouse, before it looks at them: what is left for it. A press on a panel that the mouse moves is not.
// keep: whatever lies there, this press is the window's.
int H9Win_Mouse(int buttons, bool keep = false);

// What the light of the wrist goes to: the window that is moved, the one in focus, the one in front. False for none.
bool H9Win_Lit(int& id, h9win::Box& box);
// ---- end H9 windows --------------------------------------------------------------------------------------------------------------
