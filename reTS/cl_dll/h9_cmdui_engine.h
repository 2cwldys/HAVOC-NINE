// ---- H9 Command UI in the game: the Gfx that draws Strategy's screens ----------------------------------------------------------------------
// h9_cmdui.h draws triangles; this gives it the engine's: TriAPI triangles with a colour and alpha at each corner (Color4fRendermode with
// kRenderTransAlpha, so the alpha is real, in both renderers), and the render interface's textures for the glyph atlases (h9_hands.cpp).
// Without the render interface (the web client, an older engine) it is "plain": pfnFillRGBABlend boxes and the HUD font.
//
// cl_h9_st_ui 1 (default): Strategy's screens in the new look; 0: their old look (the painters each ask H9CmdUi_On()).
// cl_h9_st_uiscale 1 (0.75 - 1.5): the size of the new look over the 1080p reference, which already follows the screen's height.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"

// From CHud::Init: the cvars.
void H9CmdUi_Init();
// True while Strategy's screens draw in the new look.
bool H9CmdUi_On();
// The painter for this frame's drawing, scaled for the screen (call it from a HUD draw).
cmdui::Ui& H9CmdUi_Frame();
// Untextured triangles in the colours given, in one draw (where H9CmdUi_Can): for a painter that keeps a frame's shapes in its own list.
void H9CmdUi_Flat(const cmdui::Vtx* v, int n);
// A drawing kept between frames: what the painters draw between KeepDraw's false and KeepEnd is written down, drawn, and drawn again as it is while the
// key is the same and it is younger than life seconds. Only what goes through Gfx::Tris is kept: a painter that calls the engine itself (a sprite) stays out.
//   if (!H9CmdUi_KeepDraw(s_keep, key, 0.05f)) { painter...; H9CmdUi_KeepEnd(s_keep); }
struct H9CmdUiKeep
{
	struct List { int tex; bool add, exact; int from, n; float x0, y0, x1, y1; }; // the box its corners are in
	std::vector<List> lists;
	std::vector<cmdui::Vtx> v;
	unsigned key = 0;
	float at = 0.0f;
	bool have = false;
};
bool H9CmdUi_KeepDraw(H9CmdUiKeep& k, unsigned key, float life);
void H9CmdUi_KeepEnd(H9CmdUiKeep& k);
// What is drawn while one of these stands goes to the screen as it goes, in as few draws as its overlaps allow (the same is done for a kept drawing).
struct H9CmdUiBatch
{
	H9CmdUiBatch();
	~H9CmdUiBatch();
	H9CmdUiBatch(const H9CmdUiBatch&) = delete;
	void operator=(const H9CmdUiBatch&) = delete;
private:
	bool own;
};
// Before a painter calls the engine itself (a sprite) inside a batch: what was drawn so far goes to the screen first, so the sprite is over it.
void H9CmdUi_Break();
// The same for the Roleplay and Adventure windows (cl_h9_arp_ui, H9ArpUi_On() in h9_arpinv.h): H9's purples are drawn in the colour the player gives the
// panels (cl_h9_vgui_r, _g, _b; h9_theme.h), as those windows always were.
cmdui::Ui& H9CmdUi_ArpFrame();
// The new look can be drawn here at all: the engine has the triangles and the textures (the web client has not).
bool H9CmdUi_Can();
// From VidInit: the atlases go (the textures go with the level); they are baked again when first drawn.
void H9CmdUi_Reset();
// Counts the levels: a texture made with H9Render_MakeUiTexture under another number is gone.
int H9CmdUi_Generation();
