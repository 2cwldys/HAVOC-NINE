/***
*  h9_spotlight.cpp — hands the frame's flashlight cones to ref_gl.dll (engine-h9-flashlight.patch).
*
*  The renderer exports two functions by name, H9_SpotLightsBegin and H9_AddSpotLight; client.dll looks
*  them up in the loaded ref_gl.dll each frame (a renderer can be swapped while the game runs). Where they
*  are missing (an older ref_gl.dll, another renderer, the web client) or answer 0 (h9_newrenderer 0,
*  h9_nr_flashlights 0), H9Spot_Begin is false and client.dll draws the flashlights as before: a dot of
*  light where they point, and the engine's own EF_DIMLIGHT light.
***/
#include "h9_spotlight.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__linux__)
#include <dlfcn.h>
#endif

typedef int (*H9SpotBeginFn)(void);
typedef int (*H9SpotAddFn)(int key, const float* origin, const float* dir, float cone, float range, const float* colour, int owner);

static H9SpotAddFn s_add;

static void* FindRendererFunction(const char* name)
{
#if defined(_WIN32)
	HMODULE ref = GetModuleHandleA("ref_gl.dll");
	return ref != nullptr ? (void*)GetProcAddress(ref, name) : nullptr;
#elif defined(__linux__)
	void* ref = dlopen("libref_gl.so", RTLD_LAZY | RTLD_NOLOAD);
	void* fn = ref != nullptr ? dlsym(ref, name) : nullptr;
	if (ref != nullptr)
		dlclose(ref); // RTLD_NOLOAD took a reference of its own
	return fn;
#else
	(void)name;
	return nullptr;
#endif
}

// True when the renderer takes this frame's cones; then H9Spot_Add for each.
bool H9Spot_Begin()
{
	H9SpotBeginFn begin = (H9SpotBeginFn)FindRendererFunction("H9_SpotLightsBegin");
	s_add = (H9SpotAddFn)FindRendererFunction("H9_AddSpotLight");
	if (begin == nullptr || s_add == nullptr)
	{
		s_add = nullptr;
		return false;
	}
	return begin() != 0;
}

bool H9Spot_Add(const h9spot::Spot& s)
{
	return s_add != nullptr && s_add(s.key, s.origin, s.dir, s.cone, s.range, s.colour, s.owner) != 0;
}
