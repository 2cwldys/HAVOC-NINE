// ---- H9 Command UI in the game (h9_cmdui_engine.h) -------------------------------------------------------------------------------------
#include "hud.h"
#include "cl_util.h"
#include "triangleapi.h"
#include "ts_hud.h"
#include "h9_cmdui_engine.h"
#include "h9_matchui.h" // H9MatchUi_On: the match modes' new look
#include "vgui_H9Panel.h"
#include "vgui_SchemeManager.h"
#include "h9_theme.h"

#include <memory>

int H9Render_MakeUiTexture(const char* name, int width, int height, const void* rgba); // h9_hands.cpp
bool H9Render_Ready();
bool H9Render_Bind(int texture);
void H9Render_FreeIfStill(int texture, const char* name);

namespace
{
cvar_t* s_cvOn = nullptr;
cvar_t* s_cvScale = nullptr;
cvar_t* s_cvSolid = nullptr; // cl_h9_ui_opacity

struct EngineGfx : cmdui::Gfx
{
	int white = 0; // a small white texture: the untextured triangles draw with it
	bool tried = false;
	int gen = 0;   // bumped by Reset: the textures of the last level are gone
	bool themed = false; // the Roleplay windows: H9's purples in the player's colour (H9CmdUi_ArpFrame)
	bool exact = false;
	void Exact(bool on) override { exact = on; }
	H9CmdUiKeep* rec = nullptr; // what is drawn is written here, to be drawn at the end and again in the next frames

	int Width() override { return ScreenWidth; }
	int Height() override { return ScreenHeight; }
	bool Plain() override { return !H9Render_Ready() || !gEngfuncs.pTriAPI || !gEngfuncs.pTriAPI->Color4fRendermode; }

	int White()
	{
		if (!white && !tried)
		{
			tried = true;
			uint8_t px[4 * 4 * 4];
			memset(px, 255, sizeof(px));
			char name[32];
			snprintf(name, sizeof(name), "h9ui_white_%d", gen);
			white = H9Render_MakeUiTexture(name, 4, 4, px);
		}
		return white;
	}
	int Upload(const char* name, int w, int h, const uint8_t* rgba) override
	{
		char n[64];
		snprintf(n, sizeof(n), "%s_g%d", name, gen);
		return H9Render_MakeUiTexture(n, w, h, rgba);
	}
	void Free(int tex, const char* name) override
	{
		char n[64];
		snprintf(n, sizeof(n), "%s_g%d", name, gen);
		H9Render_FreeIfStill(tex, n);
	}
	bool LoadFile(const char* file, std::vector<uint8_t>& out) override
	{
		int len = 0;
		byte* data = gEngfuncs.COM_LoadFile((char*)file, 5, &len);
		if (!data || len <= 0)
			return false;
		out.assign(data, data + len);
		gEngfuncs.COM_FreeFile(data);
		return true;
	}
	void Tris(int tex, const cmdui::Vtx* v, int n, bool add) override
	{
		if (rec)
		{
			if (n < 3)
				return;
			n -= n % 3;
			H9CmdUiKeep::List l = {tex, add, exact, (int)rec->v.size(), n, v->x, v->y, v->x, v->y};
			for (int i = 1; i < n; i++)
				l.x0 = fminf(l.x0, v[i].x), l.y0 = fminf(l.y0, v[i].y), l.x1 = fmaxf(l.x1, v[i].x), l.y1 = fmaxf(l.y1, v[i].y);
			rec->v.insert(rec->v.end(), v, v + n);
			rec->lists.push_back(l);
			return;
		}
		const int t = tex ? tex : White();
		if (n < 3 || !t || !H9Render_Bind(t))
			return;
		triangleapi_s* tri = gEngfuncs.pTriAPI;
		const int mode = add ? kRenderTransAdd : kRenderTransAlpha;
		tri->RenderMode(mode);
		tri->CullFace(TRI_NONE);
		// A whole HUD is some 20000 corners a frame, and each call for one costs: a list of nothing but quads (text, bars, strokes) goes as quads,
		// four corners for six, and a corner's colour and texture place are told only where they change.
		bool quads = n % 6 == 0;
		for (int i = 0; quads && i < n; i += 6)
			quads = 0 == memcmp(&v[i], &v[i + 3], sizeof(cmdui::Vtx)) && 0 == memcmp(&v[i + 2], &v[i + 4], sizeof(cmdui::Vtx));
		tri->Begin(quads ? TRI_QUADS : TRI_TRIANGLES);
		const bool move = themed && !exact && !h9theme::Held().shift.identity;
		int r = 0, g = 0, b = 0, last = -1, lastA = -1;
		float pu = 0.0f, pv = 0.0f;
		for (int i = 0; i < n - n % 3; i++)
		{
			if (quads && (i % 6 == 3 || i % 6 == 4))
				continue; // the first and the third corner again
			const cmdui::Vtx& p = v[i];
			const int key = p.r << 16 | p.g << 8 | p.b;
			if (key != last) // most of a shape's corners have one colour
			{
				r = p.r, g = p.g, b = p.b;
				if (move)
					h9theme::TintHeld(r, g, b);
			}
			if (key != last || p.a != lastA)
				tri->Color4fRendermode(r / 255.0f, g / 255.0f, b / 255.0f, p.a / 255.0f, mode);
			last = key, lastA = p.a;
			if (i == 0 || p.u != pu || p.v != pv)
				tri->TexCoord2f(p.u, p.v);
			pu = p.u, pv = p.v;
			tri->Vertex3f(p.x, p.y, 0.0f);
		}
		tri->End();
		tri->RenderMode(kRenderNormal);
		tri->CullFace(TRI_FRONT);
	}
	void PlainRect(int x, int y, int w, int h, cmdui::Rgb c, int a) override
	{
		if (gEngfuncs.pfnFillRGBABlend)
			gEngfuncs.pfnFillRGBABlend(x, y, w, h, c.r, c.g, c.b, a);
		else
			FillRGBA(x, y, w, h, c.r, c.g, c.b, a);
	}
	int PlainText(int x, int y, int maxX, const char* s, cmdui::Rgb c) override { return TSHud_DrawString(x, y, maxX, s, c.r, c.g, c.b); }
	int PlainTextW(const char* s) override { return TSHud_StringWidth(s); }
	int PlainCharH() override { return gHUD.m_scrinfo.iCharHeight > 0 ? gHUD.m_scrinfo.iCharHeight : 12; }
};

EngineGfx s_gfx;
std::unique_ptr<cmdui::Ui> s_ui;
} // namespace

void H9CmdUi_Init()
{
	s_cvOn = CVAR_CREATE("cl_h9_st_ui", "1", FCVAR_ARCHIVE);
	s_cvScale = CVAR_CREATE("cl_h9_st_uiscale", "1", FCVAR_ARCHIVE);
	s_cvSolid = CVAR_CREATE("cl_h9_ui_opacity", "1", FCVAR_ARCHIVE);
}

bool H9CmdUi_On()
{
	return s_cvOn == nullptr || s_cvOn->value != 0.0f;
}

void H9CmdUi_Flat(const cmdui::Vtx* v, int n)
{
	const bool was = s_gfx.exact;
	s_gfx.exact = true;
	s_gfx.Tris(0, v, n, false);
	s_gfx.exact = was;
}

namespace
{
// Fewer draws for the same picture: a list goes into an earlier one of its texture and mode when it touches nothing drawn between the two.
void Join(H9CmdUiKeep& k)
{
	static std::vector<H9CmdUiKeep::List> out;
	static std::vector<int> into;
	static std::vector<cmdui::Vtx> v;
	out.clear(), into.clear();
	for (const H9CmdUiKeep::List& l : k.lists)
	{
		int at = -1;
		for (int i = (int)out.size() - 1; i >= 0; i--)
		{
			const H9CmdUiKeep::List& o = out[i];
			if (o.tex == l.tex && o.add == l.add && o.exact == l.exact)
			{
				at = i;
				break;
			}
			if (!(o.add && l.add) && o.x0 < l.x1 && l.x0 < o.x1 && o.y0 < l.y1 && l.y0 < o.y1) // two that only add light may change places
				break;
		}
		if (at < 0)
			at = (int)out.size(), out.push_back(l);
		else
		{
			H9CmdUiKeep::List& o = out[at];
			o.n += l.n, o.x0 = fminf(o.x0, l.x0), o.y0 = fminf(o.y0, l.y0), o.x1 = fmaxf(o.x1, l.x1), o.y1 = fmaxf(o.y1, l.y1);
		}
		into.push_back(at);
	}
	if (out.size() == k.lists.size())
		return;
	int from = 0;
	for (H9CmdUiKeep::List& o : out)
		o.from = from, from += o.n, o.n = 0;
	v.resize(k.v.size());
	for (size_t i = 0; i < k.lists.size(); i++)
	{
		const H9CmdUiKeep::List& l = k.lists[i];
		H9CmdUiKeep::List& o = out[into[i]];
		memcpy(&v[o.from + o.n], &k.v[l.from], l.n * sizeof(cmdui::Vtx));
		o.n += l.n;
	}
	k.v.swap(v), k.lists.swap(out);
}
H9CmdUiKeep s_batch;
} // namespace

H9CmdUiBatch::H9CmdUiBatch() : own(!s_gfx.rec && !s_gfx.Plain())
{
	if (own)
		s_batch.v.clear(), s_batch.lists.clear(), s_gfx.rec = &s_batch;
}
H9CmdUiBatch::~H9CmdUiBatch()
{
	if (own)
		H9CmdUi_KeepEnd(s_batch);
}

void H9CmdUi_Break()
{
	if (s_gfx.rec != &s_batch)
		return;
	H9CmdUi_KeepEnd(s_batch);
	s_batch.v.clear(), s_batch.lists.clear(), s_gfx.rec = &s_batch;
}

// Longest a drawing is kept: Ui::AtlasFor gives a font picture nobody asked for in 2 seconds (h9_cmdui.cpp, ATLAS_REST) to another size, and a kept
// drawing does not ask for its own.
const float KEEP_MOST = 1.0f;

bool H9CmdUi_KeepDraw(H9CmdUiKeep& k, unsigned key, float life)
{
	if (s_gfx.Plain() || s_gfx.rec)
		return false;
	cmdui::Ui& ui = H9CmdUi_Frame();
	const int own[] = {(int)key, s_gfx.gen, ScreenWidth, ScreenHeight, (int)(ui.Scale() * 1000.0f), ui.Ground(1000)};
	unsigned h = 2166136261u;
	for (int i : own)
		h = (h ^ (unsigned)i) * 16777619u;
	const float age = gHUD.m_flTime - k.at;
	life = fminf(life, KEEP_MOST);
	if (k.have && k.key == h && age >= 0.0f && age < life)
	{
		const bool was = s_gfx.exact;
		for (const H9CmdUiKeep::List& l : k.lists)
			s_gfx.exact = l.exact, s_gfx.Tris(l.tex, k.v.data() + l.from, l.n, l.add);
		s_gfx.exact = was;
		return true;
	}
	k.key = h, k.at = gHUD.m_flTime, k.have = false;
	k.v.clear(), k.lists.clear();
	s_gfx.rec = &k;
	return false;
}

void H9CmdUi_KeepEnd(H9CmdUiKeep& k)
{
	if (s_gfx.rec != &k)
		return;
	s_gfx.rec = nullptr;
	k.have = true;
	Join(k);
	const bool was = s_gfx.exact;
	for (const H9CmdUiKeep::List& l : k.lists)
		s_gfx.exact = l.exact, s_gfx.Tris(l.tex, k.v.data() + l.from, l.n, l.add);
	s_gfx.exact = was;
}

cmdui::Ui& H9CmdUi_Frame()
{
	if (!s_ui)
		s_ui.reset(new cmdui::Ui(s_gfx));
	s_ui->Begin(s_cvScale ? s_cvScale->value : 1.0f, gHUD.m_flTime);
	s_ui->Solid(s_cvSolid ? s_cvSolid->value : 1.0f);
	s_gfx.exact = false;
	h9theme::Generation(); // every mode, Strategy too: in the player's colour of the panels (cl_h9_vgui_r, _g, _b), or TS 3.0's with h9_customvgui 0
	s_gfx.themed = true;
	if (H9MatchUi_On()) // the match modes: in the player's size of the panels too, as Roleplay's windows
	{
		s_ui->ScaleTo(s_ui->Scale() * H9PanelV2_UserScale() * H9Scheme_TextStep(ScreenWidth, ScreenHeight));
	}
	return *s_ui;
}

cmdui::Ui& H9CmdUi_ArpFrame()
{
	cmdui::Ui& u = H9CmdUi_Frame();
	h9theme::Generation(); // reads the player's colour
	s_gfx.themed = true;
	return u;
}

bool H9CmdUi_Can()
{
	return !s_gfx.Plain();
}

int H9CmdUi_Generation()
{
	return s_gfx.gen;
}

void H9CmdUi_Reset()
{
	if (s_ui)
		s_ui->Drop(); // the letters' textures, under the names of the level that ended
	s_gfx.white = 0;
	s_gfx.tried = false;
	s_gfx.gen++;
	s_ui.reset(); // its atlases name textures of the level that ended
}
