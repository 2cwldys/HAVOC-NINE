// The chat line's colour follows the panels' (h9_contheme.h), without the game: cl /std:c++17 /EHsc test_contheme.cpp in this folder.
#include "../h9_contheme.h"

#include <string>

using namespace h9theme;

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
	s_checks++;
	if (ok)
		return;
	s_failed++;
	printf("FAILED: %s\n", what);
}

// The engine's con_color with the client's frames run over it.
struct Game
{
	ConsoleColour c;
	std::string con = "190 140 255";
	int r = 138, g = 66, b = 196;
	bool stock = false;
	int sets = 0;

	void Frames(int n = 3)
	{
		for (int i = 0; i < n; i++)
			if (const char* v = c.Next(con.c_str(), stock, r, g, b))
			{
				con = v;
				sets++;
			}
	}
	void Colour(int nr, int ng, int nb)
	{
		r = nr, g = ng, b = nb;
		Frames();
	}
};

static void Hsl(const std::string& s, float& h, float& sat, float& l)
{
	int r = 0, g = 0, b = 0;
	sscanf(s.c_str(), "%d %d %d", &r, &g, &b);
	ToHsl(r, g, b, h, sat, l);
}

int main()
{
	Game g;
	g.Frames();
	Check(g.con == "190 140 255" && g.sets == 0, "the shipped colour sets nothing");

	g.Colour(40, 160, 255);
	const std::string blue = g.con;
	float h, s, l, ph, ps, pl, bh, bs, bl;
	Hsl(blue, h, s, l);
	Hsl("190 140 255", ph, ps, pl);
	ToHsl(40, 160, 255, bh, bs, bl);
	Check(blue != "190 140 255" && fabsf(h - bh) < 12.0f, "blue panels give a blue line");
	Check(fabsf(l - pl) < 0.01f, "as light as the purple, so it reads the same");
	Check(g.sets == 1, "set once, not every frame");

	g.Colour(255, 140, 0);
	Hsl(g.con, h, s, l);
	Check(h > 15.0f && h < 60.0f && g.sets == 2, "from one colour to the next");
	g.Colour(0, 0, 0);
	Hsl(g.con, h, s, l);
	Check(s < 0.01f && l > 0.7f, "black panels give a light grey line, not a black one");
	g.Colour(138, 66, 196);
	Check(g.con == "190 140 255", "default gives the purple back");

	// three commands, a frame between each
	g.Colour(40, 66, 196);
	g.Colour(40, 160, 196);
	g.Colour(40, 160, 255);
	Check(g.con == blue, "three commands end at the same colour");

	// the next start: both are saved, and nothing is remembered
	Game next;
	next.Frames(); // before config.cfg
	next.con = blue;
	next.Colour(40, 160, 255);
	Check(next.con == blue && next.sets == 0, "a saved line's colour stands");
	next.Colour(60, 200, 90);
	Check(next.con != blue && next.sets == 1, "and still follows a new one");
	next.Colour(138, 66, 196);
	Check(next.con == "190 140 255", "and goes back to the purple");

	// a config from before this: the panels' colour is saved, the line is still purple
	Game old;
	old.Colour(40, 160, 255);
	Check(old.con == blue, "a colour chosen before this reaches the line");

	// the player's own
	Game own;
	own.con = "255 255 255";
	own.Colour(40, 160, 255);
	own.Colour(255, 140, 0);
	Check(own.con == "255 255 255" && own.sets == 0, "a player's own con_color stays");
	g.con = "10 200 30";
	g.Frames();
	g.Colour(255, 140, 0);
	Check(g.con == "10 200 30", "also one set after the line was moved");
	g.con = blue;
	g.Frames();
	Check(g.con == blue, "and the old moved colour, named by himself, is then his own");
	g.con = "190 140 255";
	g.Frames();
	Hsl(g.con, h, s, l);
	Check(h > 15.0f && h < 60.0f, "the purple named again follows the panels again");
	own.con = "junk";
	own.Frames();
	own.con = "";
	own.Frames();
	Check(own.con.empty(), "what is no colour is left alone");

	// h9_customvgui 0 and back (h9customvgui::Frame puts the purple back for the engine's own)
	Game st;
	st.Colour(40, 160, 255);
	st.stock = true;
	st.Frames();
	Check(st.con == h9customvgui::CON_STOCK, "h9_customvgui 0: the engine's own colour");
	st.stock = false;
	st.Frames();
	Check(st.con == h9customvgui::CON_STOCK, "which is not taken for H9's");
	st.con = h9customvgui::CON_H9;
	st.Frames();
	Check(st.con == blue, "and back in the player's colour");

	// every colour is a colour the engine reads, set once, and recognised at the next start
	bool good = true, once = true, known = true;
	for (int r = 0; r < 256; r += 15)
		for (int gr = 0; gr < 256; gr += 15)
			for (int b = 0; b < 256; b += 15)
			{
				Game a;
				a.Colour(r, gr, b);
				int v[3];
				char rest;
				good = good && 3 == sscanf(a.con.c_str(), "%d %d %d%c", &v[0], &v[1], &v[2], &rest) && v[0] >= 0 && v[0] < 256 && v[1] >= 0 && v[1] < 256 && v[2] >= 0 && v[2] < 256;
				once = once && a.sets <= 1;
				Game n;
				n.con = a.con;
				n.Colour(r, gr, b);
				n.Colour(138, 66, 196);
				known = known && n.con == "190 140 255";
			}
	Check(good, "always three numbers from 0 to 255");
	Check(once, "never set twice for one colour");
	Check(known, "always known again after a start");

	printf("test_contheme: %d checks, %d failed\n", s_checks, s_failed);
	return s_failed ? 1 : 0;
}
