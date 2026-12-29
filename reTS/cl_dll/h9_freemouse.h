// ---- H9 free the mouse (h9_freemouse.cpp) ------------------------------------------------------------------------------------------------
// The command h9_mouse brings the cursor up while nothing else has it, and takes it away again: with it the "_", "^" and "X" of the windows, the
// tabs of the minimized ones and the menus' rows can be clicked. In Roleplay and Adventure the key N does it while nothing is bound to N (in
// Strategy N is the full-screen map's, h9_fullmap.cpp). Escape, a death, the end of the map and a new map take it away.
#pragma once

void H9FreeMouse_Init();
// UpdateCursorState asks: the cursor is up by h9_mouse
bool H9FreeMouse_On();
// the unbound N, and Escape while it is up; true when the key was used up
bool H9FreeMouse_KeyInput(bool down, int keynum, const char* binding);
// The key that frees the mouse, in capitals; false when there is none on this map
bool H9FreeMouse_Key(char* out, int size);
