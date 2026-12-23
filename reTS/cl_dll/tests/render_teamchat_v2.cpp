// Strategy's chat in the UI v2 look (h9_teamchat_v2.h), drawn by the game's own painter over a CPU stand-in for TriAPI (cmdui_raster.h): the
// reading lines and the typing console of the approved mockups (ui_v2\14_chat_reading, 15_chat_typing), each over each backdrop given.
// A stand-in for the vitals panel shows the room the chat leaves under it. Each picture is a 1920x1080 PPM.
//   cl /std:c++17 /EHsc /I.. render_teamchat_v2.cpp ..\h9_cmdui.cpp && render_teamchat_v2.exe <fonts folder> <out folder> [backdrop.ppm ...]
#include "cmdui_raster.h"
#include "../h9_teamchat_v2.h"

#include <string>
#include <vector>

using namespace h9chat;

struct Say
{
	float clock;
	int chan, side;
	const char* name;
	const char* msg;
	bool cmdr, dead;
};

static void Fill(History& h, const std::vector<Say>& says, float now, float spacing)
{
	h.Clear();
	for (size_t i = 0; i < says.size(); i++)
	{
		Line l;
		memset(&l, 0, sizeof(l));
		l.chan = says[i].chan, l.side = says[i].side, l.cmdr = says[i].cmdr, l.dead = says[i].dead;
		l.clock = says[i].clock;
		l.at = now - (says.size() - 1 - i) * spacing;
		snprintf(l.name, sizeof(l.name), "%s", says[i].name);
		snprintf(l.msg, sizeof(l.msg), "%s", says[i].msg);
		h.Add(l);
	}
}

// the vitals' place (h9 HUD v2 mockup): 30,948 428x104, drawn plainly
static void Vitals(cmdui::Ui& ui)
{
	cmdui::Kit k(ui);
	const float H = (float)ui.G().Height();
	k.Panel(ui.S(30), H - ui.S(132), ui.S(428), ui.S(104), 10, 200, false, false, false);
	ui.Rect(ui.S(30), H - ui.S(132), ui.S(3), ui.S(104), cmdui::SIDE1, 255);
	ui.Text(ui.S(52), H - ui.S(110), "VITALS", cmdui::F_DISPLAY, 13, cmdui::MUTED, 200, cmdui::AL_LEFT, 2.0f, true, false);
}

int main(int argc, char** argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "render_teamchat_v2 <fonts> <out folder> [backdrop.ppm ...]\n");
		return 2;
	}
	const std::string out = argv[2];
	const int T = h9st::CHAT_TEAM, A = h9st::CHAT_ALL;
	// the scrollback: older chatter, then the mockup's lines
	std::vector<Say> says = {
		{700, A, 2, "Rustgate", "anyone else lagging?", false, false},
		{702, T, 1, "Hale", "Need a medic at the refinery", false, false},
		{705, T, 1, "Kane", "Truck is packed, moving it to B", false, false},
		{709, A, 1, "Ortega", "nope, fine here", false, false},
		{712, T, 1, "Voss", "Lab first, then the factory.", true, false},
		{716, A, 2, "Insurgent 3", "lol", false, true},
		{720, T, 1, "Hale", "On my way", false, false},
		{724, T, 1, "Kane", "Tower at C is down", false, false},
		{730, T, 1, "Voss", "Rebuild it, credits are there.", true, false},
		{736, A, 2, "Slag King", "gl hf", false, false},
		{740, T, 1, "Ortega", "Heli spawning at the pad", false, false},
		{742, T, 1, "Hale", "I'll take the buggy", false, false},
		{745, A, 1, "Kane", "ez", false, false},
		{748, T, 1, "Ortega", "Mortar on the ridge, careful", false, false},
		{751, A, 2, "Wasteland Defender", "gg last round, rematch?", false, false},
		{755, T, 1, "Voss", "Push C with the APC, I'll drop the tower.", true, false},
		{756, T, 1, "Kane", "On my way. Heli is up.", false, false},
		{757, A, 2, "Insurgent 8", "your artillery is cute", false, true},
		{758, T, 1, "Ortega", "Medic at D, come to me.", false, false},
		{759, T, 1, "Voss", "Artillery: hit the mark on E.", true, false},
	};
	// a long line, to show the wrap
	std::vector<Say> wrap = says;
	wrap.push_back({760, T, 1, "Hale",
		"Two tanks coming up the east road past the slag heaps, one of them is burning, the APC is behind them with at least four on it", false,
		false});

	std::vector<std::string> backs;
	for (int i = 3; i < argc; i++)
		backs.push_back(argv[i]);
	if (backs.empty())
		backs.push_back("");
	struct Scene
	{
		const char* name;
		bool typing, longLine;
		int chan, scroll;
		const char* typed;
	};
	const Scene scenes[] = {
		{"reading", false, false, T, 0, ""},
		{"typing", true, false, T, 0, "On it, laying on E now"},
		{"typing_all_scrolled", true, true, A, 6, "gg, one more?"},
		{"reading_wrap", false, true, T, 0, ""},
	};
	int fails = 0;
	for (size_t b = 0; b < backs.size(); b++)
	{
		std::string tag = backs[b].empty() ? "plain" : backs[b];
		const size_t sl = tag.find_last_of("/\\");
		if (sl != std::string::npos)
			tag = tag.substr(sl + 1);
		const size_t dot = tag.find_last_of('.');
		if (dot != std::string::npos)
			tag = tag.substr(0, dot);
		for (const Scene& sc : scenes)
		{
			RasterGfx g(1920, 1080, argv[1]);
			if (!backs[b].empty())
				g.LoadPpm(backs[b].c_str());
			cmdui::Ui ui(g);
			const float now = 100.0f;
			ui.Begin(1.0f, 0.25f);
			History h;
			// reading: the newest four, 2.5 s apart, so the oldest is fading
			Fill(h, sc.longLine ? wrap : says, now, 2.5f);
			Painter p(ui);
			Vitals(ui);
			Box box;
			if (sc.typing)
			{
				Console c;
				c.chan = sc.chan;
				c.scroll = sc.scroll;
				c.typed = sc.typed;
				c.side = 1;
				c.sideName = "Middle Sea Republic";
				c.online = sc.chan == T ? 9 : 18;
				box = p.Typing(h, c);
			}
			else
				box = p.Reading(h, now);
			if (!box.have)
			{
				fprintf(stderr, "%s: nothing drawn\n", sc.name);
				fails++;
			}
			// the room under it: the vitals' top (948 at 1080p) stays clear
			if (box.have && box.y + box.h > 1080 - 132 + 1)
			{
				fprintf(stderr, "%s: the chat reaches %g, into the vitals at %d\n", sc.name, box.y + box.h, 1080 - 132);
				fails++;
			}
			const std::string f = out + "/chat_v2_" + sc.name + "_" + tag + ".ppm";
			if (!g.SavePpm(f.c_str()))
				fails++;
			printf("%s  box %g,%g %gx%g\n", f.c_str(), box.x, box.y, box.w, box.h);
		}
	}
	// the history keeps HISTORY lines, the newest; a line again right after itself is counted
	{
		History h;
		Line l;
		memset(&l, 0, sizeof(l));
		l.chan = T;
		for (int i = 0; i < HISTORY + 10; i++)
		{
			snprintf(l.msg, sizeof(l.msg), "line %d", i);
			h.Add(l);
		}
		h.Add(l);
		if (h.n != HISTORY || strcmp(h.l[0].msg, "line 10") || h.l[HISTORY - 1].count != 2)
		{
			fprintf(stderr, "history: n %d first %s count %d\n", h.n, h.l[0].msg, h.l[HISTORY - 1].count);
			fails++;
		}
		if (ClampScroll(1000, h) != HISTORY - 1 || ClampScroll(-3, h) != 0)
			fails++, fprintf(stderr, "scroll clamp\n");
		h9st::ChatLine c = h9st::ParseSay("\x02(TEAM) Voss: Push C: now\n", 3, "Voss", 1);
		Line o;
		if (!FromSay(c, true, false, 1, 61, o) || strcmp(o.name, "Voss") || strcmp(o.msg, "Push C: now") || o.chan != T || o.side != 1)
			fails++, fprintf(stderr, "FromSay: '%s' '%s'\n", o.name, o.msg);
		char st[16];
		Stamp(61.9f, st, sizeof(st));
		if (strcmp(st, "1:01"))
			fails++, fprintf(stderr, "stamp %s\n", st);
	}
	printf(fails ? "FAILED %d\n" : "ok\n", fails);
	return fails ? 1 : 0;
}
