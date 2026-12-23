// Walks the three rally menus (vgui_H9RallyMenu.cpp itself, with VGUI itself: FWGS's freevgui) with the mouse and the number keys and writes down all that a
// player can see and do: every panel and button that shows, its words, key and place, which button each place of the screen gives the click to, what
// each click and key does (commands to the server, menus opened and closed, messages, the car shown and turned), the money and the bars.
// tests\rallymenu_test.py builds it three times and compares: the file of a commit from before the new look, this one with cl_h9_arp_ui 0 (all of it the
// same, each rectangle and letter VGUI draws too), and this one with cl_h9_arp_ui 1 (all but how it is drawn the same). WebAssembly, run by node.
//   rallymenu_test <0|1: cl_h9_arp_ui> <fonts folder> <W> <H> [folder for pictures]
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <functional>
#include <map>
#include <string>
#include <vector>

#define private public
#define protected public
#include "VGUI_App.h"
#include "VGUI_Font.h"
#include "VGUI_SurfaceBase.h"
#include "VGUI_TextImage.h"
#include RALLY_SRC // vgui_H9RallyMenu.cpp, of this tree or of an older one
#undef private
#undef protected
#include "../h9_carmenu_calc.h"
#include "../h9_cmdui.h"
#include "cmdui_raster.h"

using namespace vgui;

static int W, H, s_newLook;
static int s_bad;

// ---- the engine, the hud and the viewport, as far as the menus need them -------------------------------------------------------------------------------
cl_enginefunc_t gEngfuncs;
TeamFortressViewport* gViewPort;
static std::vector<std::string> s_done; // what the menus did since it was last asked for
static void Did(const char* fmt, ...)
{
	char sz[1024];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(sz, sizeof(sz), fmt, ap);
	va_end(ap);
	s_done.push_back(sz);
}
static CMenuPanel* s_up;
void TeamFortressViewport::HideTopMenu()
{
	Did("HideTopMenu");
	if (s_up)
		s_up->Close();
}
void TeamFortressViewport::ShowVGUIMenu(int iMenu) { Did("ShowVGUIMenu %d", iMenu); }
void TeamFortressViewport::paintBackground() {}
void* TeamFortressViewport::operator new(size_t n) { return calloc(1, n); }
vgui::BitmapTGA* vgui_LoadTGA(const char*) { return nullptr; } // the scroll bars' arrows: no picture here
void TeamFortressViewport::HideCommandMenu() { Did("HideCommandMenu"); }
TeamFortressViewport::TeamFortressViewport(int x, int y, int wide, int tall) : Panel(x, y, wide, tall), m_SchemeManager(wide, tall) {}
CSchemeManager::CSchemeManager(int, int) {}
CSchemeManager::~CSchemeManager() {}
SchemeHandle_t CSchemeManager::getSchemeHandle(const char* n) { return n[0] == 'T' ? 1 : (n[0] == 'P' ? 2 : 3); }
vgui::Font* CSchemeManager::getFont(SchemeHandle_t h)
{
	static vgui::Font* f[4];
	if (!f[h])
		f[h] = new vgui::Font("Verdana", (h == 1 ? 32 : (h == 2 ? 22 : 18)) * H / 1080 + 1, 0, 0, 400, false, false, false, false);
	return f[h];
}
void CSchemeManager::getFgColor(SchemeHandle_t h, int& r, int& g, int& b, int& a) { r = 100 + (int)h, g = 200, b = 50, a = 0; }
void CSchemeManager::getBgColor(SchemeHandle_t h, int& r, int& g, int& b, int& a) { r = g = b = 0, a = 255; }

// ---- h9_carmenu.cpp: the same session, its calls written down ------------------------------------------------------------------------------------------
static carmenu::Session s_session;
static void (*s_listener)();
static int s_spectating;
carmenu::Session& H9CarMenu_Session() { return s_session; }
void H9CarMenu_SetListener(void (*fn)()) { s_listener = fn; }
void H9CarMenu_Touch()
{
	if (s_listener)
		s_listener();
}
void H9CarMenu_SetScreen(int n) { Did("SetScreen %d", n); }
int H9CarMenu_Execute()
{
	char buf[160];
	const int n = s_session.Execute(s_spectating != 0, buf, sizeof(buf));
	Did("Execute \"%s\"", buf);
	H9CarMenu_Touch();
	return n;
}
void H9CarMenu_ShowCar(int cls) { Did("ShowCar %d", cls); }
void H9CarMenu_ClearCar() { Did("ClearCar"); }
void H9CarMenu_DragBegin(int b) { Did("DragBegin %d", b); }
void H9CarMenu_DragMove(int b, int dx, int dy) { Did("DragMove %d %d %d", b, dx, dy); }
void H9CarMenu_DragEnd() { Did("DragEnd"); }

// ---- the new look's switch and painter -------------------------------------------------------------------------------------------------------------------
static cmdui::Ui* s_ui;
static std::vector<std::string> s_words; // every text drawn in the new look since it was last asked for
bool H9ArpUi_On() { return s_newLook != 0; }
cmdui::Ui& H9CmdUi_ArpFrame() { return *s_ui; }
extern "C" int __real__ZN5cmdui2Ui4TextEffPKcifNS_3RgbEiifbbf(cmdui::Ui*, float, float, const char*, int, float, cmdui::Rgb*, int, int, float, bool, bool, float);
extern "C" int __wrap__ZN5cmdui2Ui4TextEffPKcifNS_3RgbEiifbbf(cmdui::Ui* u, float x, float y, const char* s, int face, float px, cmdui::Rgb* c, int a, int al, float tr, bool vc, bool halo, float mw)
{
	s_words.push_back(s);
	return __real__ZN5cmdui2Ui4TextEffPKcifNS_3RgbEiifbbf(u, x, y, s, face, px, c, a, al, tr, vc, halo, mw);
}

// ---- VGUI's surface: writes down what is drawn, and where the clip is not looked at --------------------------------------------------------------------
class TestSurface : public SurfaceBase
{
public:
	TestSurface(Panel* p) : SurfaceBase(p) {}
	int mx = 0, my = 0;
	std::string drawn;
	int seen = 0; // drawn and not wholly see-through (VGUI's alpha 255)
	int ox = 0, oy = 0, col[4], tcol[4], tx = 0, ty = 0;
	void Add(const char* fmt, ...)
	{
		char sz[512];
		va_list ap;
		va_start(ap, fmt);
		vsnprintf(sz, sizeof(sz), fmt, ap);
		va_end(ap);
		drawn += sz;
	}
	void setTitle(const char*) override {}
	bool setFullscreenMode(int, int, int) override { return false; }
	void setWindowedMode() override {}
	void setAsTopMost(bool) override {}
	void createPopup(Panel*) override {}
	bool hasFocus() override { return true; }
	bool isWithin(int, int) override { return true; }
	int createNewTextureID() override { return 1; }
	void GetMousePos(int& x, int& y) override { x = mx, y = my; }
	void drawSetColor(int r, int g, int b, int a) override { col[0] = r, col[1] = g, col[2] = b, col[3] = a; }
	void drawFilledRect(int a, int b, int c, int d) override { seen += col[3] < 255; Add("^ fill %d %d %d %d  %d %d %d %d\n", ox + a, oy + b, ox + c, oy + d, col[0], col[1], col[2], col[3]); }
	void drawOutlinedRect(int a, int b, int c, int d) override { seen += col[3] < 255; Add("^ line %d %d %d %d  %d %d %d %d\n", ox + a, oy + b, ox + c, oy + d, col[0], col[1], col[2], col[3]); }
	void drawSetTextFont(vgui::Font* f) override { Add("^ font %d\n", f ? f->getId() : -1); }
	void drawSetTextColor(int r, int g, int b, int a) override { tcol[0] = r, tcol[1] = g, tcol[2] = b, tcol[3] = a; }
	void drawSetTextPos(int x, int y) override { tx = x, ty = y; }
	void drawPrintText(const char* t, int n) override { seen += tcol[3] < 255; Add("^ text %d %d %d %d %d %d \"%.*s\"\n", ox + tx, oy + ty, tcol[0], tcol[1], tcol[2], tcol[3], n, t); }
	void drawSetTextureRGBA(int, const char*, int, int) override {}
	void drawSetTexture(int) override {}
	void drawTexturedRect(int a, int b, int c, int d) override { seen++; Add("^ tex %d %d %d %d\n", ox + a, oy + b, ox + c, oy + d); }
	void invalidate(Panel*) override {}
	void enableMouseCapture(bool) override {}
	void setCursor(vgui::Cursor*) override {}
	void swapBuffers() override {}
	void pushMakeCurrent(Panel* p, bool useInsets) override
	{
		int l = 0, t = 0, r, b;
		if (useInsets)
			p->getInset(l, t, r, b);
		ox = l, oy = t;
		p->localToScreen(ox, oy);
	}
	void popMakeCurrent(Panel*) override {}
	void applyChanges() override {}
};
class TestApp : public App
{
public:
	TestApp() : App(true) {}
	void main(int, char**) override {}
};
static TestApp* s_app;
static TestSurface* s_surf;
static Panel* s_root;
static bool s_draw; // this state is wanted as a picture
struct TestGfx : RasterGfx
{
	using RasterGfx::RasterGfx;
	void Tris(int tex, const cmdui::Vtx* v, int n, bool add) override
	{
		if (s_draw)
			RasterGfx::Tris(tex, v, n, add);
	}
};
static RasterGfx* s_gfx;
static std::string s_pics;
static int s_pic;

// ---- writing down ------------------------------------------------------------------------------------------------------------------------------------------
static void Flush()
{
	for (const auto& s : s_done)
		printf("  ! %s\n", s.c_str());
	s_done.clear();
}
static std::vector<CommandButton*> Buttons(Panel* p)
{
	std::vector<CommandButton*> out;
	for (int i = 0; i < p->getChildCount(); i++)
	{
		Panel* c = p->getChild(i);
		if (auto b = dynamic_cast<CommandButton*>(c))
			if (b->isVisibleUp())
				out.push_back(b);
		for (auto b : Buttons(c))
			out.push_back(b);
	}
	return out;
}
static std::string Upper(std::string s)
{
	for (char& c : s)
		if (c >= 'a' && c <= 'z')
			c -= 32;
	return s;
}
static bool WordsHave(const std::string& t)
{
	for (const auto& w : s_words)
		if (Upper(w) == Upper(t))
			return true;
	return false;
}
// A text that shows with today's look is drawn with the new one, too (in capitals maybe)
static void Need(const std::string& t)
{
	if (!s_newLook || t.empty() || WordsHave(t))
		return;
	printf("NOT DRAWN in the new look: \"%s\"\n", t.c_str());
	s_bad++;
}
static void Tree(Panel* p, int depth, bool scrolled)
{
	for (int i = 0; i < p->getChildCount(); i++)
	{
		Panel* c = p->getChild(i);
		if (!c->isVisible())
			continue;
		int x = 0, y = 0;
		c->localToScreen(x, y);
		const char* kind = "panel";
		std::string words;
		char more[64] = "";
		if (auto b = dynamic_cast<CommandButton*>(c))
		{
			kind = "button", words = b->m_sMainText;
			snprintf(more, sizeof(more), " key %d armed %d on %d", b->getBoundKey(), b->isArmed(), b->isEnabled());
			if (!scrolled)
				Need(words);
		}
		else if (auto l = dynamic_cast<Label*>(c))
			kind = "label", words = l->_textImage->_text, Need(words);
		else if (auto t = dynamic_cast<TextPanel*>(c))
		{
			kind = "text", words = t->_textImage->_text;
			// line by line: the new look breaks lines at other words
			std::string all;
			for (const auto& w : s_words)
				all += w + " ";
			for (size_t at = 0; s_newLook && t->isVisibleUp() && at < words.size();)
			{
				while (at < words.size() && strchr(" \n\r\t", words[at]))
					at++;
				size_t e = at;
				while (e < words.size() && !strchr(" \n\r\t", words[e]))
					e++;
				// (the MOTD's last lines may lie below what shows)
				if (e > at && !scrolled && all.find(words.substr(at, e - at)) == std::string::npos)
				{
					printf("NOT DRAWN in the new look: \"%s\"\n", words.substr(at, e - at).c_str());
					s_bad++;
				}
				at = e;
			}
		}
		else if (dynamic_cast<ScrollPanel*>(c))
			kind = "scroll";
		for (char& ch : words)
			if (ch == '\n')
				ch = '|';
		// what lies in a scroll panel is as big as its text, which the two looks break into other lines: a line with "~" is compared between today's looks only
		printf("%s%*s%s %d %d %d %d \"%s\"%s\n", scrolled ? "~" : "", depth * 2 + 2, "", kind, x, y, c->getWide(), c->getTall(), words.c_str(), more);
		if (scrolled && !words.empty())
			printf("  words of the scrolled %s: \"%s\"\n", kind, words.c_str());
		Tree(c, depth + 1, scrolled || dynamic_cast<ScrollPanel*>(c) != nullptr);
	}
}
// All that shows, and which button a click at each place would press
static void Dump(CMenuPanel* m, const char* name, bool picture = false)
{
	printf("== %s\n", name);
	Flush();
	s_surf->drawn.clear();
	s_surf->seen = 0;
	s_draw = picture && !s_pics.empty();
	s_words.clear();
	if (s_newLook && picture)
		std::fill(s_gfx->px.begin(), s_gfx->px.end(), 40.0f);
	s_root->repaintAll();
	s_root->solveTraverse();
	s_root->paintTraverse();
	Tree(m, 0, false);
	const auto btn = Buttons(m);
	std::map<int, int> area;
	uint32_t hash = 2166136261u;
	const int step = 3;
	for (int y = 0; y < H; y += step)
		for (int x = 0; x < W; x += step)
		{
			Panel* p = s_root->isWithinTraverse(x, y);
			int who = -1;
			for (size_t i = 0; i < btn.size(); i++)
				if (btn[i] == p)
					who = (int)i;
			// the scroll bar of a text comes when the text is longer than its window: not the menu's
			if (who >= 0 && dynamic_cast<ScrollBar*>(p->getParent()))
				who = -1;
			if (who < 0 && p->_inputSignalDar.getCount() && !dynamic_cast<Slider*>(p))
				who = 1000; // the car's window
			area[who]++;
			hash = (hash ^ (uint32_t)(who + 2)) * 16777619u;
		}
	for (const auto& a : area)
		printf("  clicks: %s has %d places\n", a.first == 1000 ? "the car's window" : (a.first < 0 ? "nothing" : btn[a.first]->m_sMainText), a.second);
	printf("  clicks: map %08x\n", hash);
	const carmenu::Session& s = s_session;
	int st[3], to[3];
	s.Bars(st, to);
	printf("  money %d car %d queue %d bars %d %d %d / %d %d %d\n", s.ShownMoney(), s.PickedCar(), s.nev, st[0], st[1], st[2], to[0], to[1], to[2]);
	printf("%s", s_surf->drawn.c_str());
	if (s_newLook)
	{
		// VGUI itself draws nothing that is seen in the new look
		if (s_surf->seen)
		{
			printf("DRAWN BY VGUI in the new look:\n%s", s_surf->drawn.c_str());
			s_bad++;
		}
#ifdef H9_NEWLOOK
		// where a button is drawn, that button takes the click; or one that is drawn after it, on top
		for (size_t i = 0; i < btn.size(); i++)
			if (auto r = dynamic_cast<CRallyButton*>(btn[i]))
			{
				int x = 0, y = 0;
				r->localToScreen(x, y);
				const int w = PX(r->m_drawn.w), h = PY(r->m_drawn.h);
				int own = 0, lost = 0;
				for (int yy = y; yy < y + h; yy += 2)
					for (int xx = x; xx < x + w; xx += 2)
					{
						Panel* p = s_root->isWithinTraverse(xx, yy);
						bool later = false;
						for (size_t k = i + 1; k < btn.size(); k++)
							later = later || btn[k] == p;
						if (p == r)
							own++;
						else if (!later)
							lost++;
					}
				if (lost || !own)
				{
					printf("DRAWN WHERE IT TAKES NO CLICK: %s (%d of %d)\n", r->m_words, lost, own + lost);
					s_bad++;
				}
			}
#endif
		if (picture && !s_pics.empty())
			s_gfx->SavePpm((s_pics + "/rm_" + std::to_string(++s_pic) + ".ppm").c_str());
	}
}
static void Move(int x, int y)
{
	s_surf->mx = x, s_surf->my = y;
	s_app->internalCursorMoved(x, y, s_surf);
}
static void Click(int x, int y, MouseCode c = MOUSE_LEFT)
{
	Move(x, y);
	s_app->internalMousePressed(c, s_surf);
	s_app->internalMouseReleased(c, s_surf);
}
// The middle of the places where this button takes the click
static bool Spot(CommandButton* b, int& x, int& y)
{
	int bx = 0, by = 0, n = 0;
	b->localToScreen(bx, by);
	std::vector<std::pair<int, int>> at;
	for (int yy = by; yy < by + b->getTall(); yy += 4)
		for (int xx = bx; xx < bx + b->getWide(); xx += 4)
			if (s_root->isWithinTraverse(xx, yy) == b)
				at.push_back({xx, yy}), n++;
	if (!n)
		return false;
	x = at[n / 2].first, y = at[n / 2].second;
	return true;
}
static void Open(CMenuPanel* m)
{
	if (s_up && s_up->isVisible())
		s_up->Close();
	Move(W - 1, H - 1); // where nothing is
	s_up = m;
	m->Open();
}
static void Key(CMenuPanel* m, int n)
{
	const bool took = m->SlotInput(n);
	printf("  key %d: %s\n", n, took ? "taken" : "not taken");
	Flush();
}
static std::string BtnName(CommandButton* b) { return b->m_sMainText; }
static CommandButton* Find(CMenuPanel* m, const std::string& name)
{
	for (auto b : Buttons(m))
		if (BtnName(b) == name)
			return b;
	return nullptr;
}
static void Begin(int car, int money, unsigned parts)
{
	s_session.Reset();
	s_session.SetCar(car);
	s_session.SetMoney(money);
	s_session.SetParts(parts);
}
static void Queue()
{
	for (int i = 0; i < s_session.nev; i++)
		printf("  queued: %s %d\n", s_session.ev[i].kind == carmenu::EV_CAR ? "changecar" : "buy", s_session.ev[i].arg);
}

// ---- the walks ---------------------------------------------------------------------------------------------------------------------------------------------
static void WalkMain()
{
	CMenuPanel* m = H9RallyMenu_Get(MENU_INTRO);
	static const struct
	{
		int car, money, spec;
		unsigned parts;
	} with[] = {{0, 0, 0, 0}, {3, 1240, 0, 0}, {3, 1240, 1, 5}, {10, 99999, 0, 0xffff}, {1, 7, 0, 1}};
	for (const auto& c : with)
	{
		s_spectating = c.spec;
		char name[96];
		snprintf(name, sizeof(name), "main menu, car %d money %d parts %x spectator %d", c.car, c.money, c.parts, c.spec);
		Begin(c.car, c.money, c.parts);
		Open(m);
		Dump(m, name, true);
		const size_t n = Buttons(m).size();
		for (size_t i = 0; i < n; i++)
			for (int hover = 0; hover < 2; hover++)
			{
				Begin(c.car, c.money, c.parts);
				s_session.Pick(c.car ? 2 : 0);
				s_session.Buy(0);
				Open(m);
				s_done.clear();
				const auto b = Buttons(m);
				int x, y;
				if (i >= b.size() || dynamic_cast<ScrollBar*>(b[i]->getParent()) || !Spot(b[i], x, y))
					continue;
				if (hover)
				{
					Move(x, y);
					Dump(m, ("the mouse on " + BtnName(b[i])).c_str(), true);
				}
				else
				{
					printf("click on %s\n", BtnName(b[i]).c_str());
					Click(x, y);
					Flush();
					Queue();
				}
			}
		for (int k = 0; k <= 10; k++)
		{
			Begin(c.car, c.money, c.parts);
			Open(m);
			s_done.clear();
			Key(m, k);
		}
	}
	// the MOTD's bar: a press on its arrow down, then a text that is longer
	s_spectating = 0;
	m->Close();
}
static void WalkCar()
{
	CMenuPanel* m = H9RallyMenu_Get(MENU_TEAM);
	const int rows = carmenu::ModelSlots();
	Begin(0, 500, 0);
	Open(m);
	Dump(m, "car menu", true);
	const int makes = carmenu::NumMakes();
	for (int mk = 0; mk < makes; mk++)
	{
		int x, y, cls[H9R_NUM_CARS];
		const int n = carmenu::ModelsOfMake(mk, cls, H9R_NUM_CARS);
		for (int byKey = 0; byKey < 2; byKey++)
			for (int i = -1; i < n; i++)
			{
				Begin(0, 500, 0);
				Open(m);
				s_done.clear();
				if (byKey)
					Key(m, mk + 1);
				else
				{
					CommandButton* b = Find(m, carmenu::MakeName(mk));
					if (!b || !Spot(b, x, y))
					{
						printf("NO BUTTON for the make %d\n", mk);
						s_bad++;
						continue;
					}
					printf("click on the make %s\n", carmenu::MakeName(mk));
					Click(x, y);
				}
				if (i < 0)
				{
					Dump(m, "a make chosen", true);
					continue;
				}
				const std::string model = g_h9RallyCarShow[cls[i] - 1].model;
				if (byKey)
				{
					Key(m, i + 1);
					Dump(m, ("the key on " + model).c_str());
					Key(m, i + 1);
				}
				else
				{
					CommandButton* b = Find(m, model);
					if (!b || !Spot(b, x, y))
					{
						printf("NO BUTTON for %s\n", model.c_str());
						s_bad++;
						continue;
					}
					Move(x, y);
					Dump(m, ("the mouse on " + model).c_str(), i == 1);
					printf("click on %s\n", model.c_str());
					Click(x, y);
				}
				Flush();
				Queue();
			}
	}
	// Cancel and Spectate, by the mouse with and without a make, and by their keys; every number from every state
	for (int mk = 0; mk <= makes; mk++)
		for (const char* what : {"Cancel", "Spectate"})
		{
			Begin(4, 500, 0);
			Open(m);
			if (mk)
				m->SlotInput(mk);
			s_done.clear();
			CommandButton* b = Find(m, what);
			int x, y;
			const bool there = b && Spot(b, x, y);
			printf("click on %s: %s\n", what, there ? "there" : "not there");
			if (there)
				Click(x, y);
			Flush();
		}
	for (int a = 0; a <= makes + 2; a++)
		for (int b = 0; b <= rows + 2; b++)
		{
			Begin(4, 500, 0);
			Open(m);
			s_done.clear();
			printf("keys\n");
			Key(m, a);
			Key(m, b);
			Key(m, 2);
		}
	// the car turns with the mouse: each button, from the window's middle and from beside Spectate, and stops outside it
	for (MouseCode c : {MOUSE_LEFT, MOUSE_RIGHT, MOUSE_MIDDLE})
		for (int from = 0; from < 2; from++)
		{
			Begin(4, 500, 0);
			Open(m);
			s_done.clear();
			const int x = PX(from ? 300 : 360), y = PY(from ? 260 : 370);
			printf("the mouse turns the car\n");
			Move(x, y);
			s_app->internalMousePressed(c, s_surf);
			Move(x + 30, y + 4);
			Move(x + 50, y + 1);
			s_app->internalMouseReleased(c, s_surf);
			Move(x, y);
			s_app->internalMousePressed(c, s_surf);
			Move(PX(20), PY(300));
			s_app->internalMouseReleased(c, s_surf);
			Flush();
		}
	m->Close();
}
static void WalkCustom()
{
	CMenuPanel* m = H9RallyMenu_Get(MENU_CLASS);
	for (int money : {0, 60, 400, 100000})
		for (unsigned owned : {0u, 3u, 0xffffffu})
			for (int pc = -1; pc < H9R_NUM_PART_CLASSES; pc++)
				for (int byKey = 0; byKey < 2; byKey++)
				{
					Begin(5, money, owned);
					Open(m);
					if (pc < 0)
					{
						Dump(m, "customise", true);
						CommandButton* b = Find(m, "Cancel");
						int x, y;
						if (b && Spot(b, x, y))
							Click(x, y);
						Flush();
						continue;
					}
					int parts[carmenu::kCustChoiceRows];
					const int n = carmenu::PartsOfClass(pc, parts, carmenu::kCustChoiceRows);
					printf("the kind %s has %d parts, all of them %d\n", carmenu::PartClassName(pc), n, carmenu::PartsOfClass(pc, std::vector<int>(H9R_NUM_PARTS).data(), H9R_NUM_PARTS));
					for (int i = -1; i < n; i++)
					{
						int x, y;
						Begin(5, money, owned);
						Open(m);
						s_done.clear();
						if (byKey)
							Key(m, pc + 1);
						else
						{
							CommandButton* b = Find(m, carmenu::PartClassName(pc));
							if (!b || !Spot(b, x, y))
							{
								printf("NO BUTTON for a kind of part\n");
								s_bad++;
								continue;
							}
							Click(x, y);
						}
						if (i < 0)
						{
							Dump(m, "a kind chosen", money == 400 && !owned);
							continue;
						}
						const std::string part = g_h9RallyParts[parts[i]].name;
						for (int twice = 0; twice < 2; twice++) // twice: the same part again, with what is left
						{
							if (byKey)
							{
								Key(m, i + 1);
								Dump(m, ("the key on " + part).c_str());
								Key(m, i + 1);
							}
							else
							{
								CommandButton* b = nullptr;
								for (auto k : Buttons(m))
									if (BtnName(k) == std::string(part).substr(0, MAX_BUTTON_SIZE - 1) && k->getParent() != m)
										b = k;
								if (!b || !Spot(b, x, y))
								{
									printf("NO BUTTON for %s\n", part.c_str());
									s_bad++;
									continue;
								}
								Move(x, y);
								Dump(m, ("the mouse on " + part).c_str(), money == 400 && !owned);
								printf("click on %s\n", part.c_str());
								Click(x, y);
							}
							Flush();
							Queue();
							if (!twice)
							{
								Open(m);
								s_done.clear();
								m->SlotInput(pc + 1);
							}
						}
					}
				}
	// every number after every number
	for (int a = 0; a <= 6; a++)
		for (int b = 0; b <= 6; b++)
		{
			Begin(5, 100000, 0);
			Open(m);
			s_done.clear();
			printf("keys\n");
			Key(m, a);
			Key(m, b);
			Key(m, b);
			Queue();
		}
	m->Close();
}

static const char MOTD[] = "Welcome to HAVOC 9 -- The Specialists 3.0, heavily modified.\n\nProgressive siege, team elimination and roleplay, on the H9XASH client.\n\nhttps://havoc9.org/";
static const char INFO[] = "Rally 01\nDesert stage, 3 laps\nBy: H9";
int main(int argc, char** argv)
{
	s_newLook = atoi(argv[1]);
	W = atoi(argv[3]), H = atoi(argv[4]);
	if (argc > 5)
		s_pics = argv[5];
	gHUD.m_scrinfo.iWidth = W, gHUD.m_scrinfo.iHeight = H;
	gEngfuncs.pfnGetLevelName = []() -> const char* { return "maps/rally_01.bsp"; };
	gEngfuncs.COM_LoadFile = [](const char* path, int, int*) -> byte* { return strstr(path, "mapinfo") ? (byte*)strdup(INFO) : nullptr; };
	gEngfuncs.COM_FreeFile = [](void* p) { free(p); };
	gEngfuncs.pfnClientCmd = [](const char* s) -> int { Did("ClientCmd \"%s\"", s); return 0; };
	gEngfuncs.pfnCenterPrint = [](const char* s) { Did("CenterPrint \"%s\"", s); };
	s_app = new TestApp();
	s_app->reset();
	s_root = new Panel(0, 0, W, H);
	s_root->setPaintBackgroundEnabled(false);
	s_surf = new TestSurface(s_root);
	gViewPort = new TeamFortressViewport(0, 0, W, H);
	gViewPort->setParent(s_root);
	gViewPort->setPaintBackgroundEnabled(false);
	snprintf(gViewPort->m_szMOTD, sizeof(gViewPort->m_szMOTD), "%s", MOTD);
	TestGfx gfx(W, H, argv[2]);
	s_gfx = &gfx;
	cmdui::Ui ui(gfx);
	ui.Begin(1.0f);
	s_ui = &ui;
	WalkMain();
	WalkCar();
	WalkCustom();
	printf("faults %d\n", s_bad);
	return s_bad ? 1 : 0;
}
