// H9: a copy of the picture drawn so far, as a texture (h9_screencopy.h).
#include "h9_screencopy.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define H9GL_API __stdcall
#elif !defined(__EMSCRIPTEN__)
#include <dlfcn.h>
#define H9GL_API
#endif

#include <string.h>

#if defined(_WIN32) || !defined(__EMSCRIPTEN__)

namespace
{

typedef unsigned int GLenum_;
typedef unsigned int GLuint_;
typedef int GLint_;
typedef int GLsizei_;

const GLenum_ K_TEXTURE_2D = 0x0DE1, K_TEXTURE_BINDING_2D = 0x8069, K_VIEWPORT = 0x0BA2, K_RGBA = 0x1908, K_UNSIGNED_BYTE = 0x1401, K_LINEAR = 0x2601,
			  K_TEXTURE_MIN_FILTER = 0x2801, K_TEXTURE_MAG_FILTER = 0x2800, K_TEXTURE_WRAP_S = 0x2802, K_TEXTURE_WRAP_T = 0x2803, K_CLAMP_TO_EDGE = 0x812F,
			  K_VERSION = 0x1F02, K_NO_ERROR = 0;

void(H9GL_API* p_GenTextures)(GLsizei_, GLuint_*);
void(H9GL_API* p_DeleteTextures)(GLsizei_, const GLuint_*);
void(H9GL_API* p_BindTexture)(GLenum_, GLuint_);
void(H9GL_API* p_TexImage2D)(GLenum_, GLint_, GLint_, GLsizei_, GLsizei_, GLint_, GLenum_, GLenum_, const void*);
void(H9GL_API* p_TexParameteri)(GLenum_, GLenum_, GLint_);
void(H9GL_API* p_CopyTexSubImage2D)(GLenum_, GLint_, GLint_, GLint_, GLint_, GLint_, GLsizei_, GLsizei_);
void(H9GL_API* p_GetIntegerv)(GLenum_, GLint_*);
const unsigned char*(H9GL_API* p_GetString)(GLenum_);
GLenum_(H9GL_API* p_GetError)();

int s_state = 0; // 0 not looked at, 1 usable, -1 not here
GLuint_ s_tex = 0;
int s_w = 0, s_h = 0;
GLint_ s_was = 0;
bool s_bound = false;

void* Find(const char* name)
{
#if defined(_WIN32)
	HMODULE gl = GetModuleHandleA("opengl32.dll");
	return gl != nullptr ? (void*)GetProcAddress(gl, name) : nullptr;
#else
	return dlsym(RTLD_DEFAULT, name);
#endif
}

bool Load()
{
	if (s_state != 0)
		return s_state > 0;
	s_state = -1;
	*(void**)&p_GenTextures = Find("glGenTextures");
	*(void**)&p_DeleteTextures = Find("glDeleteTextures");
	*(void**)&p_BindTexture = Find("glBindTexture");
	*(void**)&p_TexImage2D = Find("glTexImage2D");
	*(void**)&p_TexParameteri = Find("glTexParameteri");
	*(void**)&p_CopyTexSubImage2D = Find("glCopyTexSubImage2D");
	*(void**)&p_GetIntegerv = Find("glGetIntegerv");
	*(void**)&p_GetString = Find("glGetString");
	*(void**)&p_GetError = Find("glGetError");
	if (!p_GenTextures || !p_DeleteTextures || !p_BindTexture || !p_TexImage2D || !p_TexParameteri || !p_CopyTexSubImage2D || !p_GetIntegerv || !p_GetString ||
		!p_GetError)
		return false;
	const unsigned char* v = p_GetString(K_VERSION);
	if (v == nullptr || strstr((const char*)v, "OpenGL ES") != nullptr)
		return false; // an ES context goes through the engine's own layer: nothing here
	s_state = 1;
	return true;
}

} // namespace

bool H9ScreenCopy_Grab()
{
	if (!Load())
		return false;
	GLint_ vp[4] = {0, 0, 0, 0};
	p_GetIntegerv(K_VIEWPORT, vp);
	if (vp[2] <= 0 || vp[3] <= 0)
		return false;
	while (p_GetError() != K_NO_ERROR)
	{
	}
	GLint_ was = 0;
	p_GetIntegerv(K_TEXTURE_BINDING_2D, &was);
	if (s_tex == 0)
		p_GenTextures(1, &s_tex);
	p_BindTexture(K_TEXTURE_2D, s_tex);
	if (s_w != vp[2] || s_h != vp[3])
	{
		s_w = vp[2];
		s_h = vp[3];
		p_TexParameteri(K_TEXTURE_2D, K_TEXTURE_MIN_FILTER, K_LINEAR);
		p_TexParameteri(K_TEXTURE_2D, K_TEXTURE_MAG_FILTER, K_LINEAR);
		p_TexParameteri(K_TEXTURE_2D, K_TEXTURE_WRAP_S, K_CLAMP_TO_EDGE);
		p_TexParameteri(K_TEXTURE_2D, K_TEXTURE_WRAP_T, K_CLAMP_TO_EDGE);
		p_TexImage2D(K_TEXTURE_2D, 0, K_RGBA, s_w, s_h, 0, K_RGBA, K_UNSIGNED_BYTE, nullptr);
	}
	p_CopyTexSubImage2D(K_TEXTURE_2D, 0, 0, 0, vp[0], vp[1], s_w, s_h);
	const bool ok = p_GetError() == K_NO_ERROR;
	p_BindTexture(K_TEXTURE_2D, (GLuint_)was);
	if (!ok)
	{
		// a framebuffer that cannot be copied (many samples to a pixel, say): from now on the lens is drawn without it
		p_DeleteTextures(1, &s_tex);
		s_tex = 0;
		s_w = s_h = 0;
		s_state = -1;
	}
	return ok;
}

bool H9ScreenCopy_Bind()
{
	if (s_state <= 0 || s_tex == 0)
		return false;
	p_GetIntegerv(K_TEXTURE_BINDING_2D, &s_was);
	p_BindTexture(K_TEXTURE_2D, s_tex);
	s_bound = true;
	return true;
}

void H9ScreenCopy_Unbind()
{
	if (!s_bound)
		return;
	p_BindTexture(K_TEXTURE_2D, (GLuint_)s_was);
	s_bound = false;
}

void H9ScreenCopy_Reset()
{
	// deleted, not only dropped: the same window lives on over a map change; in a new one the old name is nothing and deleting it does no harm
	if (s_state > 0 && s_tex != 0)
		p_DeleteTextures(1, &s_tex);
	s_tex = 0;
	s_w = s_h = 0;
	if (s_state < 0)
		s_state = 0; // a new window may copy where the old one could not
}

#else

bool H9ScreenCopy_Grab() { return false; }
bool H9ScreenCopy_Bind() { return false; }
void H9ScreenCopy_Unbind() {}
void H9ScreenCopy_Reset() {}

#endif
