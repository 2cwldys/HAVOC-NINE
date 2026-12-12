// H9: a copy of the picture drawn so far, as a texture, for what sits on the lens and bends what is behind it (h9_weather_screen.inl).
// OpenGL 1.1 alone, the functions taken from the library the engine has loaded (opengl32.dll on Windows, the process's GL elsewhere); none on
// the web build, nor where the renderer is not OpenGL. The copy stays on the graphics card: one glCopyTexSubImage2D of the viewport a frame,
// and only when asked.
#pragma once

// Copies what is drawn in the current viewport. False: no copy can be made here (the caller draws without it).
bool H9ScreenCopy_Grab();
// Binds the copy on the texture unit in use, keeping what was bound; Unbind gives that back. Coordinates: 0 to 1 over the viewport, v up.
bool H9ScreenCopy_Bind();
void H9ScreenCopy_Unbind();
// Forgets the texture (a new map, a new window): it is made again at the next Grab.
void H9ScreenCopy_Reset();
