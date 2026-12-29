// ---- H9 VGUI: the panels -----------------------------------------------------------------------
// vgui_H9Panel.h says what each class is; docs\H9_VGUI.txt, sections 2c and 4c, the sizes and
// places they are given.

#include "hud.h"
#include "cl_util.h"
#include "vgui_TeamFortressViewport.h"
#include "vgui_H9Panel.h"
#include "h9_cmdui_engine.h" // H9CmdUi_Frame: the UI v2 look
#include "h9_strategy_hud.h" // H9Strategy_OnMap
#include "h9_matchhud_v2.h" // NoticeIcon
#include "h9_matchui.h" // H9MatchUi_On: the match modes' new look
#include "h9_arpinv.h" // H9ArpUi_On
#include "h9_arphud.h" // H9ArpHud_Shown
#include "ms/objpanel.h" // MSObjPanel_CharacterMap
#include <VGUI_SurfaceBase.h> // createNewTextureID
#include "h9_arpinv_icons.h" // IconList::PlainName: an item's name without its grade
#include "h9_theme.h" // the colour the player gives the panels in place of the purple
#include "h9_minimize.h" // the menu's "_" and "^"
#include "h9_vgui_mouse.h" // a menu row and a panel button under the mouse

#include <string.h>
#include <stdio.h>

extern bool g_iVisibleMouse; // inputw32.cpp: the cursor is up

namespace
{
inline int H9Min(int a, int b) { return a < b ? a : b; }
inline int H9Max(int a, int b) { return a > b ? a : b; }
inline int H9Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int H9Round(float f) { return (int)(f + 0.5f); }

// H9's purples. The text itself is the textscheme's Primary Button Text colour (H9TextColour).
const int LIT_R = 182, LIT_G = 145, LIT_B = 234;    // titles, numbers: the rail's lit purple
const int DIM_R = 140, DIM_G = 128, DIM_B = 164;    // a dim row, a footer
const int DET_R = 166, DET_G = 154, DET_B = 192;    // a row's detail
const int RED_R = 236, RED_G = 96, RED_B = 96;      // a red row
const int RAIL_R = 133, RAIL_G = 98, RAIL_B = 178;  // the rail: lines, frames, bars
const int HOT_R = 138, HOT_G = 66, HOT_B = 196;     // a highlighted row's band
const int BOX_R = 16, BOX_G = 10, BOX_B = 24;       // the art's surround: a panel without art

// ---- the arts ----------------------------------------------------------------------------------

struct ArtSlot
{
	const char* name;
	const char* path;
	int insetL, insetT, insetR, insetB, corner; // measured from the frames (docs\H9_VGUI.txt, 2b)
	bool tried;
	bool ok;
	CH9Art art;
};

ArtSlot s_arts[] = {
	{"#panel", "sprites/tsm_panel.spr", 36, 16, 34, 16, 68, false, false, {}},
	{"#banner", "sprites/tsm_banner.spr", 22, 18, 22, 10, 32, false, false, {}},
};

int Int32At(const unsigned char* p)
{
	return (int)((unsigned int)p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24));
}

// An IDSP version 2 sprite's first frame, as the engine reads it: the palette's index 255 is
// transparent in an alpha-test sprite.
bool LoadSprite(const char* path, CH9Art& out)
{
	int len = 0;
	unsigned char* file = gEngfuncs.COM_LoadFile(path, 5, &len);
	if (!file)
		return false;

	bool ok = false;
	if (len > 830 && 0 == memcmp(file, "IDSP", 4) && Int32At(file + 4) == 2 && Int32At(file + 28) >= 1 &&
		(file[40] | (file[41] << 8)) == 256 && Int32At(file + 810) == 0)
	{
		const int format = Int32At(file + 12);
		const int wide = Int32At(file + 822);
		const int tall = Int32At(file + 826);
		if (wide > 0 && tall > 0 && wide <= 1024 && tall <= 1024 && 830 + wide * tall <= len)
		{
			const unsigned char* pal = file + 42;
			const unsigned char* px = file + 830;
			out.rgba = new unsigned char[wide * tall * 4];
			for (int i = 0; i < wide * tall; i++)
			{
				const int v = px[i];
				out.rgba[i * 4] = pal[v * 3];
				out.rgba[i * 4 + 1] = pal[v * 3 + 1];
				out.rgba[i * 4 + 2] = pal[v * 3 + 2];
				out.rgba[i * 4 + 3] = (format == 3 && v == 255) ? 0 : 255;
			}
			out.wide = wide;
			out.tall = tall;
			ok = true;
		}
	}
	gEngfuncs.COM_FreeFile(file);
	return ok;
}

// Each art is cut into nine pieces once, and every panel of any size stretches those: VGUI1 frees no texture, so a picture for each size of a
// panel (as it was until 2026-12-14, 64 of them at most) ran out in a long game, and every new size was drawn as a see-through box after that.
// The pieces are made in the colour the player has given the panels (h9_theme.h). A new colour makes them again, and the old ones stay with the
// engine, so no more than MAX_RECOLOURS colours do that in one game: past it the art keeps the colour it has until the game is restarted.
const int MAX_RECOLOURS = 12;
int s_bitmapColour = -1;      // h9theme::Generation() the pieces were made in, -1 before the first
int s_numRecoloured = 0;      // times a new colour has made them again
bool s_bRecolourFull = false;

float UserScale()
{
	float f = CVAR_GET_FLOAT("cl_h9_vgui_scale");
	if (f <= 0.0f)
		f = 1.0f;
	if (f < 0.5f)
		f = 0.5f;
	if (f > 2.0f)
		f = 2.0f;
	return f;
}

// The art scales at cl_h9_vgui_scale 1, of the screen height / 480: a menu's and a panel's on the
// tsm_panel art, and a notice's and a banner panel's on the tsm_banner art.
const float H9_MENU_SCALE = 0.51f;
const float H9_BANNER_SCALE = 0.45f;

// The scale of an art on this screen: base x (screen height / 480) x cl_h9_vgui_scale.
float ArtScale(float base)
{
	return ((float)ScreenHeight / 480.0f) * base * UserScale();
}

void H9TextColour(int& r, int& g, int& b)
{
	r = 223;
	g = 213;
	b = 245;
	if (h9customvgui::PanelText(r, g, b))
		return; // H9: h9_customvgui 0, white text on TS 3.0's grey-blue (h9_customvgui.h)
	if (gViewPort)
	{
		CSchemeManager* sm = gViewPort->GetSchemeManager();
		int a = 0;
		sm->getFgColor(sm->getSchemeHandle("Primary Button Text"), r, g, b, a);
	}
}

// Moves a rect into the safe area, and, for a passive panel, off the crosshair box.
void Place(int& x, int& y, int wide, int tall)
{
	int sx0, sy0, sx1, sy1;
	H9Vgui_SafeArea(sx0, sy0, sx1, sy1);
	x = (wide >= sx1 - sx0) ? sx0 : H9Clamp(x, sx0, sx1 - wide);
	y = (tall >= sy1 - sy0) ? sy0 : H9Clamp(y, sy0, sy1 - tall);

	const int cx0 = ScreenWidth / 2 - ScreenWidth * 12 / 100, cx1 = ScreenWidth / 2 + ScreenWidth * 12 / 100;
	const int cy0 = ScreenHeight / 2 - ScreenHeight * 6 / 100, cy1 = ScreenHeight / 2 + ScreenHeight * 6 / 100;
	if (x < cx1 && x + wide > cx0 && y < cy1 && y + tall > cy0)
	{
		if (cy0 - 4 - tall >= sy0)
			y = cy0 - 4 - tall;
		else if (cy1 + 4 + tall <= sy1)
			y = cy1 + 4;
	}
}

// A built-in art's name ("#panel", "#banner") from a control's text: nothing else is loaded.
const CH9Art* BuiltinArt(const char* name)
{
	if (!name || name[0] != '#')
		return nullptr;
	return CH9Art::Find(name);
}

// ---- the pictures of items: the sheet (sprites/h9_arpicons.spr), its names (sprites/h9_arpicons.txt) and the bitmaps made of its frames

const int PICTURE_PX = 32;          // the side of a frame of the sheet
const int MAX_PICTURE_NAMES = 256;  // as many as the inventory window reads (h9_arpinv.cpp)
const int MAX_PICTURE_BITMAPS = 160;

struct PictureName
{
	char name[40];
	int frame;
};
PictureName s_pictureNames[MAX_PICTURE_NAMES];
int s_numPictureNames = 0;
bool s_bPicturesTried = false;
unsigned char* s_pictureSheet = nullptr; // the sprite file, kept for the life of the client: a frame is read from it when it is wanted
int s_pictureSheetLen = 0;
int s_pictureFrames = 0;

// The names and the sheet, read once. A sheet that is not a version 2 sprite of 256 colours, or a name list without it, is none.
void LoadPictures()
{
	if (s_bPicturesTried)
		return;
	s_bPicturesTried = true;

	int len = 0;
	unsigned char* file = gEngfuncs.COM_LoadFile("sprites/h9_arpicons.spr", 5, &len);
	if (!file)
		return;
	if (len > 830 && 0 == memcmp(file, "IDSP", 4) && Int32At(file + 4) == 2 && (file[40] | (file[41] << 8)) == 256 && Int32At(file + 28) >= 1)
	{
		s_pictureSheet = new unsigned char[len];
		memcpy(s_pictureSheet, file, len);
		s_pictureSheetLen = len;
		s_pictureFrames = Int32At(file + 28);
	}
	gEngfuncs.COM_FreeFile(file);
	if (!s_pictureSheet)
		return;

	unsigned char* txt = gEngfuncs.COM_LoadFile("sprites/h9_arpicons.txt", 5, &len);
	if (!txt)
		return;
	const int total = H9Min(len, 65536);
	for (int p = 0; p < total && s_numPictureNames < MAX_PICTURE_NAMES;)
	{
		char line[96];
		int l = 0;
		while (p < total && txt[p] != '\n' && txt[p] != '\r')
		{
			if (l < (int)sizeof(line) - 1)
				line[l++] = (char)txt[p];
			p++;
		}
		line[l] = 0;
		while (p < total && (txt[p] == '\n' || txt[p] == '\r'))
			p++;
		char* bar = strchr(line, '|');
		if (!bar || line[0] == '/' || line[0] == '#')
			continue;
		*bar = 0;
		PictureName& n = s_pictureNames[s_numPictureNames];
		strncpy(n.name, line, sizeof(n.name) - 1);
		n.name[sizeof(n.name) - 1] = 0;
		n.frame = atoi(bar + 1);
		s_numPictureNames++;
	}
	gEngfuncs.COM_FreeFile(txt);
}

// A frame of the sheet as RGBA, PICTURE_PX square: the palette's index 255 is transparent in an alpha-test sprite. False for a frame that is
// not there or not of that size.
bool PictureFrameRGBA(int frame, unsigned char* out)
{
	if (!s_pictureSheet || frame < 0 || frame >= s_pictureFrames)
		return false;
	const unsigned char* file = s_pictureSheet;
	const int format = Int32At(file + 12);
	const unsigned char* pal = file + 42;
	int off = 810;
	for (int f = 0; f <= frame; f++)
	{
		if (off + 20 > s_pictureSheetLen || Int32At(file + off) != 0)
			return false;
		const int w = Int32At(file + off + 12), h = Int32At(file + off + 16);
		if (w != PICTURE_PX || h != PICTURE_PX || off + 20 + w * h > s_pictureSheetLen)
			return false;
		if (f == frame)
		{
			const unsigned char* px = file + off + 20;
			for (int i = 0; i < w * h; i++)
			{
				const int v = px[i];
				out[i * 4] = pal[v * 3];
				out[i * 4 + 1] = pal[v * 3 + 1];
				out[i * 4 + 2] = pal[v * 3 + 2];
				out[i * 4 + 3] = (format == 3 && v == 255) ? 0 : 255;
			}
			return true;
		}
		off += 20 + w * h;
	}
	return false;
}

// A frame at a whole number of times its size, nearest neighbour (it is pixel art).
class CH9PictureBitmap : public vgui::Bitmap
{
public:
	CH9PictureBitmap(const unsigned char* rgba, int times)
	{
		const int side = PICTURE_PX * times;
		setSize(side, side);
		setColor(vgui::Color(255, 255, 255, 0));
		for (int y = 0; y < side; y++)
		{
			for (int x = 0; x < side; x++)
			{
				const unsigned char* p = rgba + ((y / times) * PICTURE_PX + (x / times)) * 4;
				setRGBA(x, y, p[0], p[1], p[2], p[3]);
			}
		}
	}
	void SetAlpha(int alpha) { setColor(vgui::Color(255, 255, 255, 255 - H9Clamp(alpha, 0, 255))); }
};

// Each bitmap is kept for the life of the client, as the art's are: VGUI1 frees no texture.
struct PictureSlot
{
	int frame, times;
	CH9PictureBitmap* bitmap;
};
PictureSlot s_pictureBitmaps[MAX_PICTURE_BITMAPS];
int s_numPictureBitmaps = 0;

CH9PictureBitmap* PictureBitmap(int frame, int times)
{
	for (int i = 0; i < s_numPictureBitmaps; i++)
	{
		if (s_pictureBitmaps[i].frame == frame && s_pictureBitmaps[i].times == times)
			return s_pictureBitmaps[i].bitmap;
	}
	unsigned char rgba[PICTURE_PX * PICTURE_PX * 4];
	if (s_numPictureBitmaps >= MAX_PICTURE_BITMAPS || !PictureFrameRGBA(frame, rgba))
		return nullptr;
	PictureSlot& slot = s_pictureBitmaps[s_numPictureBitmaps++];
	slot.frame = frame;
	slot.times = times;
	slot.bitmap = new CH9PictureBitmap(rgba, times);
	return slot.bitmap;
}
} // namespace

float H9PanelV2_UserScale() { return UserScale(); }

// ---- the new look on Roleplay and Adventure -----------------------------------------------------

bool H9PanelV2_Arp()
{
	return H9ArpUi_On() && !H9Strategy_OnMap() && (MSObjPanel_CharacterMap() || H9ArpHud_Shown());
}

cmdui::Ui& H9PanelV2_ArpFrame()
{
	cmdui::Ui& ui = H9CmdUi_ArpFrame();
	ui.ScaleTo(ui.Scale() * UserScale() * H9Scheme_TextStep(ScreenWidth, ScreenHeight));
	return ui;
}

cmdui::Ui& H9PanelV2_Frame()
{
	return H9PanelV2_Arp() ? H9PanelV2_ArpFrame() : H9CmdUi_Frame();
}

// ---- CH9Art -----------------------------------------------------------------------------------

const CH9Art* CH9Art::Find(const char* name)
{
	if (!name)
		return nullptr;
	for (ArtSlot& a : s_arts)
	{
		if (0 != strcmp(name, a.name))
			continue;
		if (!a.tried)
		{
			a.tried = true;
			a.ok = LoadSprite(a.path, a.art);
			if (a.ok)
			{
				a.art.insetL = a.insetL;
				a.art.insetT = a.insetT;
				a.art.insetR = a.insetR;
				a.art.insetB = a.insetB;
				a.art.corner = a.corner;
			}
			else
			{
				gEngfuncs.Con_DPrintf("H9 VGUI: %s could not be read; panels draw without it\n", a.path);
			}
		}
		return a.ok ? &a.art : nullptr;
	}
	return nullptr;
}

// ---- CH9ArtBitmap -----------------------------------------------------------------------------

// The pieces' pixels are doubled, so the engine's smooth filter leaves the pixel art its edges when it stretches them
const int PIECE_ZOOM = 2;

CH9ArtBitmap::CH9ArtBitmap(const CH9Art* art) : m_pArt(art), m_bMade(false), m_iDcx(1), m_iDcy(1)
{
	memset(m_iIds, 0, sizeof(m_iIds));
	setColor(vgui::Color(255, 255, 255, 0));
}

void CH9ArtBitmap::Fit(int wide, int tall, float scale)
{
	const int c = Corner();
	setSize(wide, tall);
	m_iDcx = H9Clamp(H9Round(c * scale), 1, H9Max(1, wide / 2));
	m_iDcy = H9Clamp(H9Round(c * scale), 1, H9Max(1, tall / 2));
}

// The art's own corner, which leaves a middle of a pixel at least
int CH9ArtBitmap::Corner() const
{
	return H9Max(1, H9Min(m_pArt->corner, (H9Min(m_pArt->wide, m_pArt->tall) - 1) / 2));
}

// The nine pieces as textures of the engine's, in the player's colour (h9_theme.h). The art has a few colours, so the last few moved are kept
// in a small table.
bool CH9ArtBitmap::Make(vgui::Panel* panel)
{
	vgui::SurfaceBase* surface = panel->getSurfaceBase();
	if (!surface)
		return false;

	int seen[32];
	unsigned char moved[32][3];
	for (int i = 0; i < 32; i++)
		seen[i] = -1;
	const int c = Corner();
	const int xs[4] = {0, c, m_pArt->wide - c, m_pArt->wide};
	const int ys[4] = {0, c, m_pArt->tall - c, m_pArt->tall};
	for (int n = 0; n < 9; n++)
	{
		const int x0 = xs[n % 3], y0 = ys[n / 3];
		const int w = (xs[n % 3 + 1] - x0) * PIECE_ZOOM, h = (ys[n / 3 + 1] - y0) * PIECE_ZOOM;
		unsigned char* rgba = new unsigned char[w * h * 4];
		for (int y = 0; y < h; y++)
		{
			for (int x = 0; x < w; x++)
			{
				const unsigned char* p = m_pArt->rgba + ((y0 + y / PIECE_ZOOM) * m_pArt->wide + x0 + x / PIECE_ZOOM) * 4;
				unsigned char* out = rgba + (y * w + x) * 4;
				int r = p[0], g = p[1], b = p[2];
				if (p[3] != 0)
				{
					const int key = (r << 16) | (g << 8) | b;
					const int slot = (r * 7 + g * 13 + b * 29) & 31;
					if (seen[slot] != key)
					{
						int mr = r, mg = g, mb = b;
						h9theme::TintHeld(mr, mg, mb);
						seen[slot] = key;
						moved[slot][0] = (unsigned char)mr;
						moved[slot][1] = (unsigned char)mg;
						moved[slot][2] = (unsigned char)mb;
					}
					r = moved[slot][0];
					g = moved[slot][1];
					b = moved[slot][2];
				}
				out[0] = (unsigned char)r;
				out[1] = (unsigned char)g;
				out[2] = (unsigned char)b;
				out[3] = p[3];
			}
		}
		m_iIds[n] = surface->createNewTextureID();
		drawSetTextureRGBA(m_iIds[n], (const char*)rgba, w, h);
		delete[] rgba;
	}
	m_bMade = true;
	return true;
}

void CH9ArtBitmap::paint(vgui::Panel* panel)
{
	if (!m_bMade && !Make(panel))
		return;

	int x, y, wide, tall;
	getPos(x, y);
	getSize(wide, tall);
	vgui::Color colour;
	getColor(colour);
	int r, g, b, a;
	colour.getColor(r, g, b, a);

	const int xs[4] = {x, x + m_iDcx, x + wide - m_iDcx, x + wide};
	const int ys[4] = {y, y + m_iDcy, y + tall - m_iDcy, y + tall};
	for (int n = 0; n < 9; n++)
	{
		const int x0 = xs[n % 3], x1 = xs[n % 3 + 1], y0 = ys[n / 3], y1 = ys[n / 3 + 1];
		if (x1 <= x0 || y1 <= y0)
			continue; // a panel of two corners' width has no middle
		drawSetTexture(m_iIds[n]);
		drawSetColor(r, g, b, a);
		drawTexturedRect(x0, y0, x1, y1);
	}
}

void CH9ArtBitmap::SetAlpha(int alpha)
{
	setColor(vgui::Color(255, 255, 255, 255 - H9Clamp(alpha, 0, 255)));
}

CH9ArtBitmap* H9ArtBitmap(const CH9Art* art, int wide, int tall, float scale)
{
	if (!art || wide < 4 || tall < 4 || wide > 4096 || tall > 4096)
		return nullptr;

	static CH9ArtBitmap* s_bitmaps[sizeof(s_arts) / sizeof(s_arts[0])];

	// A new colour for the panels makes the pieces again (the old ones stay with the engine).
	const int colour = h9theme::Generation();
	if (colour != s_bitmapColour)
	{
		const bool first = s_bitmapColour < 0;
		s_bitmapColour = colour;
		if (!first)
		{
			if (s_numRecoloured >= MAX_RECOLOURS)
			{
				if (!s_bRecolourFull)
				{
					s_bRecolourFull = true;
					gEngfuncs.Con_Printf("H9 VGUI: the panels' art has been made again in a new colour %d times; it keeps the colour it has until the game is restarted\n",
						MAX_RECOLOURS);
				}
			}
			else
			{
				s_numRecoloured++;
				for (CH9ArtBitmap* b : s_bitmaps)
				{
					if (b)
						b->Remake();
				}
			}
		}
	}

	for (unsigned int i = 0; i < sizeof(s_arts) / sizeof(s_arts[0]); i++)
	{
		if (&s_arts[i].art != art)
			continue;
		if (!s_bitmaps[i])
			s_bitmaps[i] = new CH9ArtBitmap(art);
		s_bitmaps[i]->Fit(wide, tall, scale);
		return s_bitmaps[i];
	}
	return nullptr;
}

// ---- fonts ------------------------------------------------------------------------------------

vgui::Font* H9Font(int which, int step)
{
	// The H9 panels' own ladders, four steps each, in textscheme\*_textscheme.txt: three quarters of the size of the scheme
	// the stock ladder (the second table of each pair) takes at the same step. A scheme file without them (a game folder
	// that has not been updated) gets the stock schemes at the same steps.
	static const char* const kText[] = {"H9 Text 1", "H9 Text 2", "H9 Text 3", "H9 Text 4"};
	static const char* const kDetail[] = {"H9 Detail 1", "H9 Detail 2", "H9 Detail 3", "H9 Detail 4"};
	static const char* const kFlash[] = {"H9 Flash 1", "H9 Flash 2", "H9 Flash 3", "H9 Flash 4"};
	static const char* const kTextStock[] = {"Primary Button Text", "CommandMenu Text", "Scoreboard Text", "Scoreboard Small Text"};
	static const char* const kDetailStock[] = {"Briefing Text", "Scoreboard Text", "Scoreboard Small Text", "Scoreboard Small Text"};
	static const char* const kFlashStock[] = {"Title Font", "Primary Button Text", "CommandMenu Text", "Scoreboard Text"};
	if (!gViewPort)
		return nullptr;
	step = H9Clamp(step, 0, 3);
	const char* name = (which == H9V_FONT_DETAIL) ? kDetail[step] : (which == H9V_FONT_FLASH) ? kFlash[step] : kText[step];
	const char* stock = (which == H9V_FONT_DETAIL) ? kDetailStock[step] : (which == H9V_FONT_FLASH) ? kFlashStock[step] : kTextStock[step];
	CSchemeManager* sm = gViewPort->GetSchemeManager();
	SchemeHandle_t handle = sm->getSchemeHandle(name);
	if (handle == 0) // not in this scheme file (the lookup answers the first scheme for a name it does not know)
		handle = sm->getSchemeHandle(stock);
	return sm->getFont(handle);
}

int H9FontTall(vgui::Font* font)
{
	return font ? H9Max(1, font->getTall()) : 12;
}

// A text's width in the font. The VGUI font measures a byte above 127 (the credit sign Apollo RP shows for money, the title's
// guillemets, in a Latin-1 view) as nothing, reading it as a negative character, though the surface draws it, so each is
// counted as the width of an "o". A text with none is measured whole, as before.
int H9TextWide(vgui::Font* font, const char* text)
{
	if (!font || !text || !text[0])
		return 0;
	char run[256];
	int n = 0, wide = 0, tall = 0, high = -1;
	for (const char* p = text;; p++)
	{
		const unsigned char c = (unsigned char)*p;
		if (c >= 128 || c == 0 || n == (int)sizeof(run) - 1)
		{
			if (n > 0)
			{
				int w = 0;
				run[n] = 0;
				font->getTextSize(run, w, tall);
				wide += w;
				n = 0;
			}
			if (c == 0)
				break;
			if (c >= 128)
			{
				if (high < 0)
				{
					int w = 0;
					font->getTextSize("o", w, tall);
					high = w;
				}
				wide += high;
				continue;
			}
		}
		run[n++] = (char)c;
	}
	return wide;
}

// ---- CH9Surface -------------------------------------------------------------------------------

bool CH9Surface::s_bV2 = false;

CH9Surface::CH9Surface() : vgui::Panel(0, 0, 64, 64), m_pArt(nullptr), m_flScale(1.0f), m_iAlpha(255), m_bPlainBox(true)
{
	setPaintBorderEnabled(false);
	setPaintBackgroundEnabled(true);
	setPaintEnabled(true);
	setVisible(false);
}

void CH9Surface::SetArt(const CH9Art* art, float scale)
{
	m_pArt = art;
	m_flScale = scale;
}

void CH9Surface::SetAlpha(int alpha)
{
	m_iAlpha = H9Clamp(alpha, 0, 255);
}

void CH9Surface::ContentBox(int& x0, int& y0, int& x1, int& y1)
{
	int wide, tall;
	getSize(wide, tall);
	if (s_bV2)
	{
		x0 = m_iInX;
		y0 = m_iInY;
		x1 = wide - m_iInX;
		y1 = tall - m_iInY;
	}
	else if (m_pArt)
	{
		x0 = H9Round(m_pArt->insetL * m_flScale);
		y0 = H9Round(m_pArt->insetT * m_flScale);
		x1 = wide - H9Round(m_pArt->insetR * m_flScale);
		y1 = tall - H9Round(m_pArt->insetB * m_flScale);
	}
	else
	{
		x0 = 8;
		y0 = 6;
		x1 = wide - 8;
		y1 = tall - 6;
	}
}

vgui::Panel* CH9Surface::isWithinTraverse(int x, int y)
{
	return nullptr;
}

void CH9Surface::paintBackground()
{
	if (s_bV2)
		return; // drawn from the HUD
	int wide, tall;
	getSize(wide, tall);
	if (m_pArt)
	{
		CH9ArtBitmap* bitmap = H9ArtBitmap(m_pArt, wide, tall, m_flScale);
		if (bitmap)
		{
			bitmap->SetAlpha(m_iAlpha);
			bitmap->setPos(0, 0);
			bitmap->doPaint(this);
			return;
		}
	}
	if (m_bPlainBox)
		Box(0, 0, wide, tall, BOX_R, BOX_G, BOX_B, 210);
}

void CH9Surface::Text(vgui::Font* font, int x, int y, const char* text, int r, int g, int b)
{
	if (!font || !text || !text[0])
		return;
	h9theme::Tint(r, g, b); // every colour of the panels is taken in the player's colour (h9_theme.h)
	drawSetTextFont(font);
	drawSetTextColor(r, g, b, 255 - m_iAlpha);
	drawSetTextPos(x, y);
	drawPrintText(text, (int)strlen(text));
}

void CH9Surface::Box(int x0, int y0, int x1, int y1, int r, int g, int b, int alpha)
{
	const int a = alpha * m_iAlpha / 255;
	h9theme::Tint(r, g, b);
	drawSetColor(r, g, b, 255 - H9Clamp(a, 0, 255));
	drawFilledRect(x0, y0, x1, y1);
}

void CH9Surface::Frame(int x0, int y0, int x1, int y1, int r, int g, int b, int alpha)
{
	const int a = alpha * m_iAlpha / 255;
	h9theme::Tint(r, g, b);
	drawSetColor(r, g, b, 255 - H9Clamp(a, 0, 255));
	drawOutlinedRect(x0, y0, x1, y1);
}

// ---- the boxes of a title's row ---------------------------------------------------------------------

void CH9Surface::SetTitleBoxes(int boxes, int rowTall, bool rolled, bool window)
{
	m_iTb = H9Min_On() ? boxes : 0;
	m_iTbRow = H9Max(10, rowTall);
	m_bTbRolled = rolled;
	m_bTbWindow = window;
	if (!m_iTb)
		m_iTbHot = 0;
}

bool CH9Surface::TitleBoxAt(int box, int& x0, int& y0, int& x1, int& y1)
{
	if (!(m_iTb & box))
		return false;
	int cx0, cy0, cx1, cy1, at = 0;
	ContentBox(cx0, cy0, cx1, cy1);
	for (int b = TB_CLOSE; b < box; b <<= 1) // the ones right of it
		if (m_iTb & b)
			at++;
	const int side = H9Max(8, m_iTbRow - 2);
	const h9min::Rect r = h9min::ChromeBox({cx1 - side, cy0 + (m_iTbRow - side) / 2, side, side}, at, H9Max(2, side / 4));
	x0 = r.x;
	y0 = r.y;
	x1 = r.x + r.w;
	y1 = r.y + r.h;
	return true;
}

int CH9Surface::TitleBoxesWide() const
{
	const int side = H9Max(8, m_iTbRow - 2);
	int n = 0;
	for (int b = TB_CLOSE; b <= TB_ROLL; b <<= 1)
		if (m_iTb & b)
			n++;
	return n ? m_iTbRow / 2 + n * side + (n - 1) * H9Max(2, side / 4) : 0;
}

int CH9Surface::TitleBoxHit(int mx, int my)
{
	int px = 0, py = 0, x0, y0, x1, y1;
	if (!m_iTb || !isVisible())
		return 0;
	getPos(px, py);
	for (int b = TB_CLOSE; b <= TB_ROLL; b <<= 1)
		if (TitleBoxAt(b, x0, y0, x1, y1) && mx >= px + x0 && mx < px + x1 && my >= py + y0 && my < py + y1)
			return b;
	return 0;
}

// Framed as the windows' X is, brighter under the mouse. The fonts have no caret: the "^" is a triangle. On a window its point is up while a press
// rolls it up, as on an ARP menu; on a HUD panel it shows how the panel is, as on Apollo RP's (h9_arphud.cpp).
void CH9Surface::PaintTitleBoxes()
{
	const int line = H9Max(1, m_iTbRow / 14);
	int tr, tg, tb;
	H9TextColour(tr, tg, tb);
	for (int b = TB_CLOSE; b <= TB_ROLL; b <<= 1)
	{
		int x0, y0, x1, y1;
		if (!TitleBoxAt(b, x0, y0, x1, y1))
			continue;
		Box(x0, y0, x1, y1, RAIL_R, RAIL_G, RAIL_B, m_iTbHot == b ? 110 : 40);
		Box(x0, y0, x1, y0 + line, LIT_R, LIT_G, LIT_B, 220);
		Box(x0, y1 - line, x1, y1, LIT_R, LIT_G, LIT_B, 220);
		Box(x0, y0, x0 + line, y1, LIT_R, LIT_G, LIT_B, 220);
		Box(x1 - line, y0, x1, y1, LIT_R, LIT_G, LIT_B, 220);
		const int side = x1 - x0, arm = H9Max(3, side / 2);
		if (b == TB_CLOSE)
		{
			const int dot = H9Max(1, side / 10), ax = (x0 + x1 - arm) / 2, ay = (y0 + y1 - arm) / 2;
			for (int k = 0; k < arm; k++)
			{
				Box(ax + k, ay + k, ax + k + dot + 1, ay + k + dot + 1, tr, tg, tb, 255);
				Box(ax + arm - 1 - k - dot, ay + k, ax + arm - k, ay + k + dot + 1, tr, tg, tb, 255);
			}
		}
		else if (b == TB_MIN)
		{
			const int bar = H9Max(2, side / 7), pad = side / 4;
			Box(x0 + pad, y1 - pad - bar, x1 - pad, y1 - pad, tr, tg, tb, 255);
		}
		else
		{
			const int th = arm / 2 + 1, cx = (x0 + x1) / 2, top = (y0 + y1 - th) / 2;
			const bool up = m_bTbWindow ? !m_bTbRolled : m_bTbRolled;
			for (int row = 0; row < th; row++)
			{
				const int k = up ? row : th - 1 - row, half = (arm / 2) * (k + 1) / th;
				Box(cx - half, top + row, cx + half + 1, top + row + 1, tr, tg, tb, 255);
			}
		}
	}
}

// ---- the pictures of items --------------------------------------------------------------------

int H9ItemPicture(const char* itemName)
{
	LoadPictures();
	if (!itemName || !itemName[0])
		return -1;
	char plain[64];
	const bool graded = arpinv::IconList::PlainName(itemName, plain, sizeof(plain));
	for (int i = 0; i < s_numPictureNames; i++)
	{
		if (0 == strcmp(s_pictureNames[i].name, itemName) || (graded && 0 == strcmp(s_pictureNames[i].name, plain)))
			return s_pictureNames[i].frame;
	}
	return -1;
}

CH9PicturePanel::CH9PicturePanel() : m_iFrame(-1), m_iTimes(1), m_iSide(PICTURE_PX)
{
	m_bPlainBox = false;
	setSize(m_iSide, m_iSide);
}

bool CH9PicturePanel::SetPicture(int frame, int times)
{
	times = H9Clamp(times, 1, 6);
	if (!PictureBitmap(frame, times))
		return false;
	m_iFrame = frame;
	m_iTimes = times;
	m_iSide = PICTURE_PX * times;
	setSize(m_iSide, m_iSide);
	return true;
}

void CH9PicturePanel::paint()
{
	CH9PictureBitmap* bitmap = PictureBitmap(m_iFrame, m_iTimes);
	if (!bitmap)
		return;
	bitmap->SetAlpha(m_iAlpha);
	bitmap->setPos(0, 0);
	bitmap->doPaint(this);
}

// ---- CH9MenuPanel -----------------------------------------------------------------------------

CH9MenuPanel::CH9MenuPanel() : m_pFont(nullptr), m_pDetail(nullptr), m_iRowTall(16), m_iDetailTall(12), m_iNumberWide(16), m_bFooter(false)
{
	memset(&m_Def, 0, sizeof(m_Def));
}

void CH9MenuPanel::SetMenu(const H9MenuDef& def)
{
	m_Def = def;
	Layout();
}

void CH9MenuPanel::StandAt(int wide, int tall)
{
	int sx0, sy0, sx1, sy1;
	H9Vgui_SafeArea(sx0, sy0, sx1, sy1);
	setSize(wide, tall);

	// The left column, as the AMX text menus are: 16 px in, the top at 0.34 of the height.
	int x = 16;
	int y = H9Max(sy0, ScreenHeight * 34 / 100);
	if (y + tall > sy1)
		y = H9Max(sy0, sy1 - tall);
	Place(x, y, wide, tall);
	setPos(x, y);
	m_iFullTall = tall;
	if (m_bRolled)
		setSize(wide, RolledTall());
}

void CH9MenuPanel::Layout()
{
	if (V2())
	{
		int ax0, ay0, ax1, ay1;
		H9Vgui_SafeArea(ax0, ay0, ax1, ay1);
		m_Fit = h9panel::FitMenu(H9PanelV2_Frame(), m_Def, H9Max(64, ScreenWidth * 38 / 100 - 24), ay1 - ay0, H9Min_On());
		m_iInX = m_Fit.padX;
		m_iInY = m_Fit.padY;
		m_iRowTall = m_Fit.rowTall;
		StandAt(m_Fit.w, m_Fit.h);
		return;
	}
	const CH9Art* art = nullptr;
	if (m_Def.style != H9V_STYLE_PLAIN)
		art = CH9Art::Find(m_Def.style == H9V_STYLE_BANNER ? "#banner" : "#panel");
	const float s = ArtScale(H9_MENU_SCALE);
	SetArt(art, s);

	int wide = H9Round((art ? art->wide : 256) * s);
	int tall = H9Round((art ? art->tall : 256) * s);
	const int inL = art ? H9Round(art->insetL * s) : 8, inT = art ? H9Round(art->insetT * s) : 6;
	const int inR = art ? H9Round(art->insetR * s) : 8, inB = art ? H9Round(art->insetB * s) : 6;

	int sx0, sy0, sx1, sy1;
	H9Vgui_SafeArea(sx0, sy0, sx1, sy1);
	const int maxWide = H9Max(64, ScreenWidth * 38 / 100 - 24); // short of the crosshair box

	// The rows' height with a given pair of fonts: title, rows (a gap row is half more), footer.
	auto height = [&](vgui::Font* font, vgui::Font* detail, bool footer) -> int {
		const int row = H9FontTall(font) + H9FontTall(font) / 5;
		int h = 0;
		if (m_Def.title[0])
			h += row + row / 3;
		for (int i = 0; i < m_Def.numRows; i++)
			h += row + ((m_Def.rows[i].flags & H9V_ROW_GAP) ? row / 2 : 0);
		if (footer)
			h += H9FontTall(detail) + row / 3;
		return h;
	};

	// The first fonts the rows fit in; the footer goes before the fonts get smaller.
	bool footer = m_Def.footer[0] != 0;
	int step = 0;
	for (; step < 3; step++)
	{
		vgui::Font* f = H9Font(H9V_FONT_TEXT, step);
		vgui::Font* d = H9Font(H9V_FONT_DETAIL, step);
		if (height(f, d, footer) <= tall - inT - inB)
			break;
		if (footer && height(f, d, false) <= tall - inT - inB)
		{
			footer = false;
			break;
		}
	}
	if (step == 3)
	{
		step = 2;
		footer = false;
	}
	m_pFont = H9Font(H9V_FONT_TEXT, step);
	m_pDetail = H9Font(H9V_FONT_DETAIL, step);
	m_bFooter = footer;
	m_iRowTall = H9FontTall(m_pFont) + H9FontTall(m_pFont) / 5;
	m_iDetailTall = H9FontTall(m_pDetail);
	m_iNumberWide = H9TextWide(m_pFont, "0. ") + 2;

	// Taller only when the smallest fonts still do not fit: inside the safe area when it has the
	// room, else on down over the chat band (a phone's screen), so no row is ever cut off.
	const int need = height(m_pFont, m_pDetail, m_bFooter);
	if (need > tall - inT - inB)
		tall = H9Max(tall, H9Min(ScreenHeight - sy0, need + inT + inB));

	// Wider when a row needs it: text is never squeezed. In steps of 8 px, so a menu whose counts
	// change makes few sizes of art.
	int widest = H9TextWide(m_pFont, m_Def.title) + (H9Min_On() ? 2 * m_iRowTall + m_iRowTall / 2 : 0); // the "^" and the "_" beside the title
	for (int i = 0; i < m_Def.numRows; i++)
	{
		const H9MenuRow& r = m_Def.rows[i];
		int w = (r.key ? m_iNumberWide : 0) + H9TextWide(m_pFont, r.label);
		if (r.detail[0])
			w += m_iNumberWide / 2 + H9TextWide(m_pDetail, r.detail);
		widest = H9Max(widest, w);
	}
	if (m_bFooter)
		widest = H9Max(widest, H9TextWide(m_pDetail, m_Def.footer));
	if (widest > wide - inL - inR)
		wide = H9Min(maxWide, (widest + inL + inR + 7) / 8 * 8);

	StandAt(wide, tall);
}

int CH9MenuPanel::RolledTall()
{
	// the insets of the art above and below the content, and the title's row between them
	int wide, tall, cx0, cy0, cx1, cy1;
	getSize(wide, tall);
	ContentBox(cx0, cy0, cx1, cy1);
	return h9min::RolledTall(m_iFullTall, cy0 + m_iRowTall + (tall - cy1));
}

void CH9MenuPanel::SetRolled(bool rolled)
{
	if (rolled == m_bRolled)
		return;
	int wide, tall;
	getSize(wide, tall);
	if (rolled)
		m_iFullTall = tall;
	m_bRolled = rolled;
	setSize(wide, rolled ? RolledTall() : (m_iFullTall > 0 ? m_iFullTall : tall));
}

bool CH9MenuPanel::MinBox(int& x0, int& y0, int& x1, int& y1)
{
	if (!H9Min_On())
		return false;
	int cx0, cy0, cx1, cy1;
	ContentBox(cx0, cy0, cx1, cy1);
	const int side = H9Max(8, m_iRowTall - 2);
	x1 = cx1;
	x0 = x1 - side;
	y0 = cy0 + (m_iRowTall - side) / 2;
	y1 = y0 + side;
	return true;
}

bool CH9MenuPanel::RollBox(int& x0, int& y0, int& x1, int& y1)
{
	int mx0, my0, mx1, my1;
	if (!MinBox(mx0, my0, mx1, my1))
		return false;
	const h9min::Rect r = h9min::ChromeBox({mx0, my0, mx1 - mx0, my1 - my0}, 1, H9Max(2, (mx1 - mx0) / 4));
	x0 = r.x;
	y0 = r.y;
	x1 = r.x + r.w;
	y1 = r.y + r.h;
	return true;
}

int CH9MenuPanel::RowAt(int mx, int my)
{
	if (!isVisible())
		return 0;
	int px = 0, py = 0, cx0, cy0, cx1, cy1;
	getPos(px, py);
	ContentBox(cx0, cy0, cx1, cy1);
	h9vmouse::Row rows[H9V_MAX_ROWS];
	for (int i = 0; i < m_Def.numRows && i < H9V_MAX_ROWS; i++)
		rows[i] = {m_Def.rows[i].key, m_Def.rows[i].flags};
	const h9vmouse::Layout l = {cx0, cy0, cx1, m_iRowTall, m_Def.title[0] != 0, m_bRolled, m_Def.keys, rows, H9Min(m_Def.numRows, H9V_MAX_ROWS)};
	return h9vmouse::RowAt(l, mx - px, my - py);
}

void CH9MenuPanel::DrawV2(cmdui::Ui& ui)
{
	int px, py, wide, tall, x0, y0, x1, y1;
	getPos(px, py);
	getSize(wide, tall);
	h9panel::Painter p(ui);
	p.live = g_iVisibleMouse;
	const bool roll = RollBox(x0, y0, x1, y1);
	p.Menu(m_Def, m_Fit, px, py, wide, tall, m_iRowHot, m_iRowMarked, m_bRolled, roll ? px + x0 : px + wide - m_Fit.padX);
	if (roll)
		p.TitleBox({px + x0, py + y0, px + x1, py + y1}, h9panel::BOX_ROLL, m_bRollHot, !m_bRolled);
	if (MinBox(x0, y0, x1, y1))
		p.TitleBox({px + x0, py + y0, px + x1, py + y1}, h9panel::BOX_MIN, m_bMinHot);
}

void CH9MenuPanel::paint()
{
	if (V2())
		return;
	int x0, y0, x1, y1;
	ContentBox(x0, y0, x1, y1);
	int tr, tg, tb;
	H9TextColour(tr, tg, tb);
	const int fontTall = H9FontTall(m_pFont);
	const int line = H9Max(1, m_iRowTall / 14);

	// the "_" at the right of the title's row and the "^" left of it: framed as the windows' X is, brighter under the mouse
	auto frame = [&](int bx0, int by0, int bx1, int by1, bool hot) {
		Box(bx0, by0, bx1, by1, RAIL_R, RAIL_G, RAIL_B, hot ? 110 : 40);
		Box(bx0, by0, bx1, by0 + line, LIT_R, LIT_G, LIT_B, 220);
		Box(bx0, by1 - line, bx1, by1, LIT_R, LIT_G, LIT_B, 220);
		Box(bx0, by0, bx0 + line, by1, LIT_R, LIT_G, LIT_B, 220);
		Box(bx1 - line, by0, bx1, by1, LIT_R, LIT_G, LIT_B, 220);
	};
	int mx0, my0, mx1, my1;
	if (MinBox(mx0, my0, mx1, my1))
	{
		frame(mx0, my0, mx1, my1, m_bMinHot);
		const int bar = H9Max(2, (my1 - my0) / 7), pad = (mx1 - mx0) / 4;
		Box(mx0 + pad, my1 - pad - bar, mx1 - pad, my1 - pad, tr, tg, tb, 255);
	}
	if (RollBox(mx0, my0, mx1, my1))
	{
		frame(mx0, my0, mx1, my1, m_bRollHot);
		// a triangle, its point up (rolls it up) or down (rolls it down): the menu font has no caret
		const int side = H9Min(mx1 - mx0, my1 - my0), tw = H9Max(3, side / 2), th = tw / 2 + 1;
		const int cx = (mx0 + mx1) / 2, top = (my0 + my1 - th) / 2;
		for (int row = 0; row < th; row++)
		{
			const int k = m_bRolled ? th - 1 - row : row, half = (tw / 2) * (k + 1) / th;
			Box(cx - half, top + row, cx + half + 1, top + row + 1, tr, tg, tb, 255);
		}
	}

	// rolled up: the title's row alone
	if (m_bRolled)
	{
		Text(m_pFont, x0, y0 + (m_iRowTall - fontTall) / 2, m_Def.title[0] ? m_Def.title : "MENU", LIT_R, LIT_G, LIT_B);
		return;
	}

	int y = y0;
	if (m_Def.title[0])
	{
		Text(m_pFont, x0, y + (m_iRowTall - fontTall) / 2, m_Def.title, LIT_R, LIT_G, LIT_B);
		y += m_iRowTall;
		Box(x0, y + m_iRowTall / 8, x1, y + m_iRowTall / 8 + line, RAIL_R, RAIL_G, RAIL_B, 255);
		y += m_iRowTall / 3;
	}

	for (int i = 0; i < m_Def.numRows; i++)
	{
		const H9MenuRow& r = m_Def.rows[i];
		if (r.flags & H9V_ROW_GAP)
			y += m_iRowTall / 2;

		const bool keyed = r.key >= 1 && r.key <= 10;
		const bool pressable = keyed && (m_Def.keys & (1 << (r.key - 1))) != 0 && (r.flags & H9V_ROW_OFF) == 0;
		const bool dim = !pressable || (r.flags & H9V_ROW_DIM) != 0;

		if (r.flags & H9V_ROW_HOT)
			Box(x0 - 4, y, x1 + 4, y + m_iRowTall, HOT_R, HOT_G, HOT_B, 96);
		// H9: the row under the mouse, and the one a first click marked (h9_vgui_mouse.h)
		if (pressable && r.key == m_iRowMarked)
			Box(x0 - 4, y, x1 + 4, y + m_iRowTall, HOT_R, HOT_G, HOT_B, 128);
		else if (pressable && r.key == m_iRowHot)
			Box(x0 - 4, y, x1 + 4, y + m_iRowTall, RAIL_R, RAIL_G, RAIL_B, 70);

		const int ty = y + (m_iRowTall - fontTall) / 2;
		int lx = x0;
		if (keyed)
		{
			char number[4];
			snprintf(number, sizeof(number), "%d.", r.key % 10);
			if (dim)
				Text(m_pFont, x0, ty, number, DIM_R, DIM_G, DIM_B);
			else
				Text(m_pFont, x0, ty, number, LIT_R, LIT_G, LIT_B);
			lx = x0 + m_iNumberWide;
		}

		if (r.flags & H9V_ROW_RED)
			Text(m_pFont, lx, ty, r.label, RED_R, RED_G, RED_B);
		else if (dim)
			Text(m_pFont, lx, ty, r.label, DIM_R, DIM_G, DIM_B);
		else
			Text(m_pFont, lx, ty, r.label, tr, tg, tb);

		if (r.detail[0])
		{
			const int dx = lx + H9TextWide(m_pFont, r.label) + m_iNumberWide / 2;
			const int dy = y + (m_iRowTall - m_iDetailTall) / 2;
			if (dim)
				Text(m_pDetail, dx, dy, r.detail, DIM_R, DIM_G, DIM_B);
			else
				Text(m_pDetail, dx, dy, r.detail, DET_R, DET_G, DET_B);
		}
		y += m_iRowTall;
	}

	if (m_bFooter)
		Text(m_pDetail, x0, y1 - m_iDetailTall, m_Def.footer, DIM_R, DIM_G, DIM_B);
}

// ---- CH9NoticePanel ---------------------------------------------------------------------------

CH9NoticePanel::CH9NoticePanel() : m_pFont(nullptr), m_iLineTall(16), m_iLines(0)
{
	m_bPlainBox = false;
	memset(&m_Def, 0, sizeof(m_Def));
	memset(m_szLines, 0, sizeof(m_szLines));
	memset(m_iLineOf, 0, sizeof(m_iLineOf));
}

void CH9NoticePanel::SetNotice(const H9NoticeDef& def)
{
	m_Def = def;
	h9noticelines::Split(m_Def.text, m_szLines, m_iLineOf, 6, m_iLines, [](const char*) { return true; });
}

void CH9NoticePanel::Layout(int maxTall)
{
	if (V2())
	{
		cmdui::Ui& ui = H9PanelV2_Frame();
		m_Fit.icon = H9MatchUi_On() && m_Def.style != H9V_NOTICE_FLASH ? h9match::NoticeIcon(m_Def.slot) : "";
		m_Fit.iconW = m_Fit.icon[0] ? ui.Si(28) : 0;
		h9panel::FitNotice(ui, m_Def, ScreenWidth / 2 - m_Fit.iconW, maxTall, m_Fit);
		m_Fit.w += m_Fit.iconW;
		setSize(H9Max(8, m_Fit.w), H9Max(8, m_Fit.h));
		return;
	}
	const bool hasArt = m_Def.style == H9V_NOTICE_BANNER || m_Def.style == H9V_NOTICE_BAR;
	const CH9Art* art = hasArt ? CH9Art::Find("#banner") : nullptr;
	const int which = (m_Def.style == H9V_NOTICE_FLASH) ? H9V_FONT_FLASH : H9V_FONT_TEXT;
	const bool bar = m_Def.style == H9V_NOTICE_BAR && m_Def.value >= 0;
	const float s0 = ArtScale(H9_BANNER_SCALE);
	float s = s0;

	int wide = 0, tall = 0;
	for (int pass = 0; pass < 2; pass++)
	{
		SetArt(art, s);
		int inL = 8, inT = 4, inR = 8, inB = 4;
		if (art)
		{
			inL = H9Round(art->insetL * s);
			inT = H9Round(art->insetT * s);
			inR = H9Round(art->insetR * s);
			inB = H9Round(art->insetB * s);
			wide = H9Round(art->wide * s);
			tall = H9Round(art->tall * s);
		}

		// The first font the lines fit in; then the panel grows to them. A line wider than half the screen goes on in the next row.
		const int availW = H9Max(40, ScreenWidth / 2 - inL - inR - 2);
		int step = 0, need = 0;
		for (; step < 4; step++)
		{
			m_pFont = H9Font(which, step);
			const bool whole = h9noticelines::Split(m_Def.text, m_szLines, m_iLineOf, 6, m_iLines,
				[&](const char* row) { return H9TextWide(m_pFont, row) <= availW; });
			m_iLineTall = H9FontTall(m_pFont) + H9FontTall(m_pFont) / 8;
			need = m_iLines * m_iLineTall + (bar ? H9Max(4, m_iLineTall / 3) + 4 : 0);
			if (whole && (!art || need <= tall - inT - inB))
				break;
		}
		if (step == 4)
			step = 3;
		int widest = 0;
		for (int i = 0; i < m_iLines; i++)
			widest = H9Max(widest, H9TextWide(m_pFont, m_szLines[i]));
		if (art)
		{
			// In steps of 16 px of width, so notices of every length make few sizes of art. A
			// single line is no taller than its text and the art's corners: a slim banner, so
			// several stack above the crosshair. So is one that goes on in more rows.
			if (m_iLineOf[m_iLines - 1] == 0)
				tall = H9Max(need + inT + inB, H9Round(2 * art->corner * s));
			else
				tall = H9Max(tall, need + inT + inB);
			wide = H9Max(wide, (widest + inL + inR + 15) / 16 * 16);
		}
		else
		{
			tall = need + inT + inB;
			wide = widest + inL + inR + 2;
		}
		wide = H9Min(wide, ScreenWidth / 2);

		// The banner keeps above the line it was given, at half its art's size at most.
		if (pass == 0 && art && maxTall > 0 && tall > maxTall && s > s0 * 0.5f)
		{
			s = s0 * (float)maxTall / (float)tall;
			if (s < s0 * 0.5f)
				s = s0 * 0.5f;
			continue;
		}
		break;
	}
	setSize(H9Max(8, wide), H9Max(8, tall));
}

void CH9NoticePanel::DrawV2(cmdui::Ui& ui)
{
	int px, py;
	getPos(px, py);
	ui.Fade(m_iAlpha / 255.0f);
	h9panel::Painter(ui).Notice(m_Def, m_Fit, px, py);
	ui.Fade(1.0f);
}

void CH9NoticePanel::paint()
{
	if (V2())
		return;
	int x0, y0, x1, y1;
	ContentBox(x0, y0, x1, y1);
	int r = m_Def.r, g = m_Def.g, b = m_Def.b;
	if (r == 0 && g == 0 && b == 0)
		H9TextColour(r, g, b);

	const bool bar = m_Def.style == H9V_NOTICE_BAR && m_Def.value >= 0;
	const int barTall = bar ? H9Max(4, m_iLineTall / 3) : 0;
	const int block = m_iLines * m_iLineTall + (bar ? barTall + 4 : 0);
	int y = y0 + H9Max(0, (y1 - y0 - block) / 2);
	const int fontTall = H9FontTall(m_pFont);
	for (int i = 0; i < m_iLines; i++)
	{
		const int w = H9TextWide(m_pFont, m_szLines[i]);
		const int x = x0 + H9Max(0, (x1 - x0 - w) / 2);
		const int ty = y + (m_iLineTall - fontTall) / 2;
		if (!m_pArt)
			Text(m_pFont, x + 1, ty + 1, m_szLines[i], 0, 0, 0); // a shadow, for text over the world
		// The line's own colour when the notice carries one (h9_notice_lines.h), with 0 0 0 the text colour as for the notice's
		int lr = r, lg = g, lb = b;
		if (h9noticelines::Colour(m_Def.lines, m_iLineOf[i], lr, lg, lb) && lr == 0 && lg == 0 && lb == 0)
			H9TextColour(lr, lg, lb);
		Text(m_pFont, x, ty, m_szLines[i], lr, lg, lb);
		y += m_iLineTall;
	}
	if (bar)
	{
		y += 4;
		Box(x0, y, x1, y + barTall, 0, 0, 0, 160);
		const int fill = x0 + (x1 - x0) * H9Clamp(m_Def.value, 0, 1000) / 1000;
		if (fill > x0)
			Box(x0, y, fill, y + barTall, r, g, b, 255);
		Frame(x0, y, x1, y + barTall, RAIL_R, RAIL_G, RAIL_B, 255);
	}
}

// ---- CH9ServerPanel ---------------------------------------------------------------------------

CH9ServerPanel::CH9ServerPanel() : m_flUnit(1.0f)
{
	memset(&m_Def, 0, sizeof(m_Def));
}

void CH9ServerPanel::SetDef(const H9PanelDef& def)
{
	m_Def = def;
	Layout();
}

void CH9ServerPanel::Layout()
{
	const CH9Art* art = BuiltinArt(m_Def.art);
	const bool banner = art && 0 == strcmp(m_Def.art, "#banner");
	const float s = ArtScale(banner ? H9_BANNER_SCALE : H9_MENU_SCALE);
	SetArt(art, s);
	if (V2())
		h9panel::PanelInsets(H9PanelV2_Frame(), m_iInX, m_iInY);
	m_flUnit = ((float)ScreenHeight / 480.0f) * UserScale();

	int wide = m_Def.w > 0 ? H9Round(m_Def.w * m_flUnit) : (art ? H9Round(art->wide * s) : H9Round(200 * m_flUnit));
	int tall = m_Def.h > 0 ? H9Round(m_Def.h * m_flUnit) : (art ? H9Round(art->tall * s) : H9Round(100 * m_flUnit));
	wide = H9Clamp(wide, 16, ScreenWidth * 45 / 100);
	tall = H9Clamp(tall, 16, ScreenHeight * 55 / 100);

	int sx0, sy0, sx1, sy1;
	H9Vgui_SafeArea(sx0, sy0, sx1, sy1);
	const int anchor = H9Clamp(m_Def.anchor, 0, 8);
	int x, y;
	switch (anchor % 3)
	{
	case 0:
		x = sx0 + 16;
		break;
	case 1:
		x = (sx0 + sx1 - wide) / 2;
		break;
	default:
		x = sx1 - 16 - wide;
		break;
	}
	switch (anchor / 3)
	{
	case 0:
		y = sy0;
		break;
	case 1:
		y = (sy0 + sy1 - tall) / 2;
		break;
	default:
		y = sy1 - tall;
		break;
	}
	x += H9Round(m_Def.x * m_flUnit);
	y += H9Round(m_Def.y * m_flUnit);
	setSize(wide, tall);
	Place(x, y, wide, tall);
	setPos(x, y);

	const H9CtrlDef* title = TitleCtrl();
	const int row = title ? H9Round(title->h * m_flUnit) : 0;
	SetTitleBoxes(title ? m_iBoxes : 0, row, m_bRolled, true);
	if (m_bRolled && title)
	{
		int cx0, cy0, cx1, cy1;
		ContentBox(cx0, cy0, cx1, cy1);
		setSize(wide, h9min::RolledTall(tall, cy0 + row + (tall - cy1)));
	}
}

const H9CtrlDef* CH9ServerPanel::TitleCtrl() const
{
	for (int i = 1; i <= H9V_MAX_CTRLS; i++)
	{
		const H9CtrlDef& c = m_Def.ctrls[i];
		if (c.used && c.type == H9V_CTRL_LABEL && c.font == H9V_FONT_TITLE && c.y == 0 && c.anchor <= 2)
			return &c;
	}
	return nullptr;
}

void CH9ServerPanel::SetChrome(int boxes, bool rolled)
{
	if (boxes == m_iBoxes && rolled == m_bRolled)
		return;
	m_iBoxes = boxes;
	m_bRolled = rolled;
	Layout();
}

void CH9ServerPanel::CtrlRect(const H9CtrlDef& c, int& x0, int& y0, int& x1, int& y1)
{
	int bx0, by0, bx1, by1;
	ContentBox(bx0, by0, bx1, by1);
	const int w = H9Clamp(H9Round(c.w * m_flUnit), 1, H9Max(1, bx1 - bx0));
	const int h = H9Clamp(H9Round(c.h * m_flUnit), 1, H9Max(1, by1 - by0));
	int x, y;
	switch (H9Clamp(c.anchor, 0, 8) % 3)
	{
	case 0:
		x = bx0;
		break;
	case 1:
		x = (bx0 + bx1 - w) / 2;
		break;
	default:
		x = bx1 - w;
		break;
	}
	switch (H9Clamp(c.anchor, 0, 8) / 3)
	{
	case 0:
		y = by0;
		break;
	case 1:
		y = (by0 + by1 - h) / 2;
		break;
	default:
		y = by1 - h;
		break;
	}
	x0 = x + H9Round(c.x * m_flUnit);
	y0 = y + H9Round(c.y * m_flUnit);
	x1 = x0 + w;
	y1 = y0 + h;
}

int CH9ServerPanel::ButtonAt(int mx, int my)
{
	if (!isVisible() || m_bRolled)
		return 0;
	int px = 0, py = 0;
	getPos(px, py);
	for (int i = 1; i <= H9V_MAX_CTRLS; i++)
	{
		const H9CtrlDef& c = m_Def.ctrls[i];
		if (!c.used || c.type != H9V_CTRL_BUTTON || (c.flags & 3) != 0)
			continue;
		int x0, y0, x1, y1;
		CtrlRect(c, x0, y0, x1, y1);
		if (mx >= px + x0 && mx < px + x1 && my >= py + y0 && my < py + y1)
			return i;
	}
	return 0;
}

void CH9ServerPanel::DrawV2(cmdui::Ui& ui)
{
	int px, py, wide, tall;
	getPos(px, py);
	getSize(wide, tall);
	const H9CtrlDef* title = TitleCtrl();
	h9panel::Painter p(ui);
	p.PanelBack(px, py, wide, tall, m_bRolled);
	for (int i = 1; i <= H9V_MAX_CTRLS; i++)
	{
		const H9CtrlDef& c = m_Def.ctrls[i];
		if (!c.used || (c.flags & 1) || (m_bRolled && title && &c != title))
			continue;
		h9panel::Rect r;
		CtrlRect(c, r.x0, r.y0, r.x1, r.y1);
		r = {px + r.x0, py + r.y0, px + r.x1, py + r.y1};
		if (&c == title)
			r.x1 = H9Max(r.x0 + 1, r.x1 - TitleBoxesWide());
		p.Control(c, r, &c == title && !m_bRolled, i == m_iBtnHot, i == m_iBtnMarked);
	}
	DrawTitleBoxesV2(p);
}

void CH9Surface::DrawTitleBoxesV2(h9panel::Painter& p)
{
	p.live = g_iVisibleMouse;
	int px, py, x0, y0, x1, y1;
	getPos(px, py);
	for (int b = TB_CLOSE; b <= TB_ROLL; b <<= 1)
		if (TitleBoxAt(b, x0, y0, x1, y1))
			p.TitleBox({px + x0, py + y0, px + x1, py + y1}, b == TB_CLOSE ? h9panel::BOX_CLOSE : (b == TB_MIN ? h9panel::BOX_MIN : h9panel::BOX_ROLL), m_iTbHot == b,
				!m_bTbRolled);
}

void CH9ServerPanel::paint()
{
	if (V2())
		return;
	int tr, tg, tb;
	H9TextColour(tr, tg, tb);
	const H9CtrlDef* title = TitleCtrl();
	PaintTitleBoxes();
	for (int i = 1; i <= H9V_MAX_CTRLS; i++)
	{
		const H9CtrlDef& c = m_Def.ctrls[i];
		if (!c.used || (c.flags & 1) || (m_bRolled && title && &c != title))
			continue;
		const bool disabled = (c.flags & 2) != 0;
		int x0, y0, x1, y1;
		CtrlRect(c, x0, y0, x1, y1);

		int r = tr, g = tg, b = tb;
		if (c.a > 0)
		{
			r = c.r;
			g = c.g;
			b = c.b;
		}
		else if (c.font == H9V_FONT_TITLE)
		{
			r = LIT_R;
			g = LIT_G;
			b = LIT_B;
		}
		if (disabled)
		{
			r = DIM_R;
			g = DIM_G;
			b = DIM_B;
		}

		switch (c.type)
		{
		case H9V_CTRL_LABEL:
		case H9V_CTRL_BUTTON:
		{
			char text[H9V_CTRL_TEXT + 8];
			if (c.type == H9V_CTRL_BUTTON && c.key >= 1 && c.key <= 10)
				snprintf(text, sizeof(text), "%d. %s", c.key % 10, c.text);
			else
				snprintf(text, sizeof(text), "%s", c.text);
			if (c.type == H9V_CTRL_BUTTON)
			{
				Box(x0, y0, x1, y1, BOX_R, BOX_G, BOX_B, 150);
				// H9: under the mouse, or marked by a first click (h9_vgui_mouse.h)
				if (!disabled && i == m_iBtnMarked)
					Box(x0, y0, x1, y1, HOT_R, HOT_G, HOT_B, 128);
				else if (!disabled && i == m_iBtnHot)
					Box(x0, y0, x1, y1, RAIL_R, RAIL_G, RAIL_B, 70);
				Frame(x0, y0, x1, y1, RAIL_R, RAIL_G, RAIL_B, disabled ? 120 : 255);
			}
			vgui::Font* font = H9Font(c.font == H9V_FONT_TITLE ? H9V_FONT_TEXT : c.font, 0);
			if (&c == title && TitleBoxesWide() > 0)
			{
				// the title ends where its boxes begin
				const int room = x1 - x0 - TitleBoxesWide();
				int n = (int)strlen(text);
				if (H9TextWide(font, text) > room)
					while (n > 1)
					{
						text[--n] = 0;
						char cut[H9V_CTRL_TEXT + 12];
						snprintf(cut, sizeof(cut), "%s...", text);
						if (H9TextWide(font, cut) <= room)
						{
							snprintf(text, sizeof(text), "%s", cut);
							break;
						}
					}
			}
			const int w = H9TextWide(font, text);
			const int th = H9FontTall(font);
			int x = x0 + (c.type == H9V_CTRL_BUTTON ? 4 : 0);
			if (c.align == 1 || c.type == H9V_CTRL_BUTTON)
				x = x0 + H9Max(0, (x1 - x0 - w) / 2);
			else if (c.align == 2)
				x = x1 - w;
			Text(font, x, y0 + (y1 - y0 - th) / 2, text, r, g, b);
			break;
		}
		case H9V_CTRL_PROGRESS:
		{
			Box(x0, y0, x1, y1, 0, 0, 0, 160);
			const int fill = x0 + (x1 - x0) * H9Clamp(c.value, 0, 1000) / 1000;
			if (fill > x0)
			{
				if (c.a > 0)
					Box(x0, y0, fill, y1, c.r, c.g, c.b, 255);
				else
					Box(x0, y0, fill, y1, LIT_R, LIT_G, LIT_B, 255);
			}
			Frame(x0, y0, x1, y1, RAIL_R, RAIL_G, RAIL_B, 255);
			break;
		}
		case H9V_CTRL_IMAGE:
		{
			const CH9Art* art = BuiltinArt(c.text);
			CH9ArtBitmap* bitmap = H9ArtBitmap(art, x1 - x0, y1 - y0, m_flScale);
			if (bitmap)
			{
				bitmap->SetAlpha(m_iAlpha);
				bitmap->setPos(x0, y0);
				bitmap->doPaint(this);
			}
			break;
		}
		default:
			break;
		}
	}
}
// ---- end H9 VGUI ------------------------------------------------------------------------------
