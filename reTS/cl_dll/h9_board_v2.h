// ---- H9: the scoreboard in the UI v2 look (cl_h9_st_ui 1) ----------------------------------------------------------------------------------
// Two sides beside each other, each in as many columns as its players need (previews ui_v2\20 to 20e; 1080p reference): 128 players at 1080p in
// four columns of 34 rows, nothing hidden. A row: picture with its link sign, class, career level, name, tags, score, kills, deaths, assists, ping.
// Where the rows would get too small to read (720p) the lists scroll together, and the player's own row stays on the last line. It knows nothing of
// a mode: what a mode adds (zones, reinforcements, who commands) is passed in. vgui_ScorePanel.cpp fills the model and takes the clicks.
// Three or four sides stand beside each other with their totals in two lines, or two over two where a side would get too narrow (1024 x 768).
// Roleplay and Adventure (Model::groups): a block for each team and each player-made faction, as many as there are, whole in the shortest column
// while they fit so, else one after the other through the columns, else scrolled together.
//
// Pure, as h9_cmdui.h: tests\render_board_v2.cpp draws it over the CPU rasteriser and checks the layout.
#pragma once

#include "h9_cmdui.h"
#include "h9_cmdui_kit.h"

#include <vector>

namespace h9board
{
enum TagKind
{
	TAG_NONE = 0,
	TAG_DEAD, // the row is dim
	TAG_GOOD, // a streak: 3K, 6K, SPEC, UNSTOP, ONE
	TAG_WAIT
};
struct Row
{
	int slot = 0;
	char name[64] = {};
	int score = 0, kills = 0, deaths = 0, assists = 0, ping = 0;
	int lives = -1, livesMax = 0; // left of the class's own; livesMax 0: none counted, lives -1 no end
	int cls = 0;                  // Strategy's class, 0 not known
	int level = -1;               // the career level proven, -1 none (always for a bot)
	int link = 0;                 // the picture's sign (vgui_ScorePanel's LinkIconFor), 0 none
	bool bot = false, dead = false, me = false, commander = false, killer = false, talking = false, muted = false;
	char tag[12] = {};
	TagKind tagKind = TAG_NONE;
};
struct Side
{
	char tag[24] = {}, name[48] = {};
	char emblem[24] = {};       // its emblem picture, by name; "" none. Shown where three or four play
	int team = 1;               // whose colour
	bool ownCol = false;        // col is its colour, not the side's
	cmdui::Rgb col = {};
	int zones = -1;             // -1 left out
	int pool = -1, poolMax = 0; // reinforcements, only where the match is played with them; -1 left out
	std::vector<Row> rows;      // in their order
};
struct Model
{
	int sides = 2; // how many play, 2 to 4; 1: nobody plays in teams, side[0] is everybody (team 0)
	Side side[4];
	std::vector<Side> groups; // Roleplay's teams and factions, any number of them: where there are any they stand in place of side[]
	char where[160] = {}; // the server, the map, how many play
	std::vector<Row> watchers; // who watches: the foot has their names and career badges
	bool kills = true, assists = true, lives = false; // the columns the server feeds
	const char* deathCap = "D";		// "LOST" on a Duel map
	const char* scoreCap = "SCORE"; // "K" where the frags are kills and nothing else is counted
	const char* title = "SCOREBOARD";
	bool pick = false; // a click chooses somebody (h9_duel_pick)
	bool close = false;                               // a box to close it with (a spectator's board stays up)
	int hover = 0;                                    // the slot under the mouse
	float scroll = 0; // rows
	float end = 0; // something lies over the screen from here down: the board ends above it; 0: nothing does
};

enum ImageKind
{
	IMG_PICTURE = 0, // id: the slot; 0 when he has none (a letter stands there)
	IMG_LEVEL,       // id: the level
	IMG_LINK,        // id: the link sign
	IMG_BOT,
	IMG_CLASS,       // id: Row::cls
	IMG_EMBLEM       // id: the side's place in Model::side; white, for the side's colour
};
// A picture's texture made for size x size pixels, or 0. ctx is the caller's.
typedef int (*ImageFn)(void* ctx, int kind, int id, int size);

// A picture brought to size x size: each pixel the mean of what it covers, weighed by its alpha.
constexpr cmdui::Rgb BOT_BACK = {186, 174, 204}; // under a bot's helmet
constexpr cmdui::Rgb BOT_WORD = {206, 190, 218}; // "BOT" where a player's ping is

inline void Shrink(const unsigned char* src, int w, int h, int size, std::vector<unsigned char>& out)
{
	out.assign((size_t)size * size * 4, 0);
	const float sx = (float)w / size, sy = (float)h / size;
	for (int y = 0; y < size; y++)
		for (int x = 0; x < size; x++)
		{
			const float x0 = x * sx, x1 = (x + 1) * sx, y0 = y * sy, y1 = (y + 1) * sy;
			float r = 0, g = 0, b = 0, a = 0, area = 0;
			for (int v = (int)y0; v < h && v < y1; v++)
				for (int u = (int)x0; u < w && u < x1; u++)
				{
					const float k = (fminf(x1, u + 1.0f) - fmaxf(x0, (float)u)) * (fminf(y1, v + 1.0f) - fmaxf(y0, (float)v));
					const unsigned char* p = src + (v * w + u) * 4;
					r += p[0] * p[3] * k, g += p[1] * p[3] * k, b += p[2] * p[3] * k, a += p[3] * k, area += k;
				}
			unsigned char* o = &out[((size_t)y * size + x) * 4];
			if (a > 0 && area > 0)
				o[0] = (unsigned char)(r / a + 0.5f), o[1] = (unsigned char)(g / a + 0.5f), o[2] = (unsigned char)(b / a + 0.5f), o[3] = (unsigned char)(a / area + 0.5f);
		}
}

struct Hit
{
	float x, y, w, h, picture; // picture: how far in from x a click is on the picture
	int slot;
};

// One line of a column of groups: a player's row, or a part of a group's head. A head is two lines.
enum { LINE_HEAD = -1, LINE_HEAD2 = -2, LINE_CONT = -3 };
struct Line
{
	int group, row; // row: the player in the group, or LINE_
};

struct Layout
{
	std::vector<Line> flow[8]; // the groups' columns; across says how many
	float X = 0, Y = 0, W = 0, H = 0; // the slab
	float top = 0, headH = 0, capY = 0, y0 = 0, foot = 0;
	float k = 1; // the rows' own scale: the screen's, but never under what can be read
	float rowH = 24;
	int rowsShown = 1;
	int cols[2] = {1, 1}, perCol[2] = {0, 0}; // columns a side, players a column
	float colW = 0, gap = 0, colGap = 0;
	int scrollMax = 0;
	// three or four sides: how many stand beside each other, the bands they make and how far one is from the next, a side's columns and width
	int across = 0, bands = 1, each = 1;
	float bandStep = 0, sideW = 0;
	int per[4] = {0, 0, 0, 0}; // players a column, by side
	float closeX = 0, closeY = 0, closeW = 0;
	bool OnClose(float x, float y) const { return closeW > 0 && x >= closeX && x < closeX + closeW && y >= closeY && y < closeY + closeW; }
};

// Columns a side for na and nb players when a column holds rows and maxCols fit beside each other. True when all are shown.
inline bool Columns(int na, int nb, int rows, int maxCols, int& ca, int& cb)
{
	auto need = [rows](int n) { return n <= rows ? 1 : (n + rows - 1) / rows; };
	ca = need(na), cb = need(nb);
	if (ca + cb <= maxCols)
		return true;
	// not all fit: the columns are shared so that the longer list a column is as short as it can be
	int best = 1 << 30;
	const int total = maxCols < 2 ? 2 : maxCols;
	for (int a = 1; a < total; a++)
	{
		const int b = total - a, la = (na + a - 1) / a, lb = (nb + b - 1) / b, m = la > lb ? la : lb;
		if (m < best)
			best = m, ca = a, cb = b;
	}
	return false;
}

// The rest of the layout for three or four sides: the slab, the scale and the gaps are Build's.
// One list has as many columns as it needs, and a slab no wider than one of them where one is enough.
inline void BuildMany(const Model& m, Layout& L)
{
	if (m.sides == 1)
	{
		const float one = 900 * L.k;
		const int fit = (int)((L.foot - 4 * L.k - L.y0) / floorf(24 * L.k));
		if (L.W > one && (int)m.side[0].rows.size() <= fit)
			L.X = floorf(L.X + (L.W - one) / 2), L.W = one, L.closeX = L.X + L.W - L.closeW - floorf(12 * L.k);
	}
	const float k = L.k, inner = L.W - 28 * k, narrow = 340 * k;
	const int N = m.sides;
	auto wide = [&](int across) { return (inner - (across - 1) * L.gap) / across; };
	L.across = N == 1 || wide(N) >= narrow ? N : 2;
	L.bands = (N + L.across - 1) / L.across;
	L.sideW = wide(L.across);
	L.headH = (L.across > 2 ? 84 : 50) * k; // where they stand close the totals have a line of their own
	L.capY = L.top + L.headH + 11 * k, L.y0 = floorf(L.capY + 10 * k);
	const float between = 8 * k, bandH = (L.foot - 4 * k - L.top - (L.bands - 1) * between) / L.bands, room = bandH - (L.y0 - L.top);
	L.bandStep = bandH + between;
	int longest = 1;
	for (int s = 0; s < N; s++)
		longest = (int)m.side[s].rows.size() > longest ? (int)m.side[s].rows.size() : longest;
	const float least = floorf(24 * k), most = floorf(32 * k);
	const int rows = room > least ? (int)(room / least) : 1;
	auto column = [&](int n) { return (L.sideW - (n - 1) * L.colGap) / n; };
	L.each = 1;
	while (longest > rows * L.each && L.each < 8 && column(L.each + 1) >= narrow)
		L.each++;
	L.colW = column(L.each);
	const bool fits = longest <= rows * L.each;
	int shown = 1;
	for (int s = 0; s < N; s++)
	{
		const int n = (int)m.side[s].rows.size();
		L.per[s] = fits ? (L.each > 1 ? rows : n) : (n + L.each - 1) / L.each;
		shown = L.per[s] > shown ? L.per[s] : shown;
	}
	L.rowH = fits && shown < rows ? fminf(most, floorf(room / shown)) : least;
	L.rowsShown = fits ? shown : rows;
	L.scrollMax = shown > L.rowsShown ? shown - L.rowsShown : 0;
}

// Every group whole, each in the column that is shortest when its turn comes. The lines of the longest column.
inline int FlowWhole(const std::vector<Side>& g, int cols, std::vector<Line>* out)
{
	int tall = 0;
	for (int c = 0; c < cols; c++)
		out[c].clear();
	for (int i = 0; i < (int)g.size(); i++)
	{
		int to = 0;
		for (int c = 1; c < cols; c++)
			to = out[c].size() < out[to].size() ? c : to;
		out[to].push_back({i, LINE_HEAD});
		out[to].push_back({i, LINE_HEAD2});
		for (int r = 0; r < (int)g[i].rows.size(); r++)
			out[to].push_back({i, r});
		tall = (int)out[to].size() > tall ? (int)out[to].size() : tall;
	}
	return tall;
}

// One group after the other, down each column of `lines` lines and on at the top of the next, under a line that says whose the rows are. No head
// stands at a column's end without a player under it. False when the columns do not hold them all.
inline bool FlowOn(const std::vector<Side>& g, int cols, int lines, std::vector<Line>* out)
{
	for (int c = 0; c < cols; c++)
		out[c].clear();
	int c = 0;
	for (int i = 0; i < (int)g.size(); i++)
	{
		if (!out[c].empty() && (int)out[c].size() + 3 > lines && ++c >= cols)
			return false;
		out[c].push_back({i, LINE_HEAD});
		out[c].push_back({i, LINE_HEAD2});
		for (int r = 0; r < (int)g[i].rows.size(); r++)
		{
			if ((int)out[c].size() >= lines)
			{
				if (++c >= cols)
					return false;
				out[c].push_back({i, LINE_CONT});
			}
			out[c].push_back({i, r});
		}
	}
	return true;
}

// The rest of the layout for groups: the slab, the scale and the gaps are Build's.
inline void BuildGroups(const Model& m, Layout& L)
{
	const float k = L.k, narrow = 340 * k, least = floorf(24 * k), most = floorf(32 * k);
	const int G = (int)m.groups.size();
	L.headH = 0, L.y0 = floorf(L.top + 2 * k);
	const float room = L.foot - 4 * k - L.y0;
	const int lines = room > least * 4 ? (int)(room / least) : 4;
	auto wide = [&](int n) { return (L.W - 28 * k - (n - 1) * L.gap) / n; };
	int all = 1;
	while (all < 8 && wide(all + 1) >= narrow)
		all++;
	L.across = G < all ? G : all;
	int tall = FlowWhole(m.groups, L.across, L.flow);
	if (tall > lines)
	{
		// the fewest columns that hold them, and in those the shortest: the rows are as tall as they can be
		const int from = L.across;
		bool fits = false;
		for (int c = from; c <= all && !fits; c++)
			for (int h = 4; h <= lines && !fits; h++)
				if (FlowOn(m.groups, c, h, L.flow))
					fits = true, L.across = c, tall = h;
		if (!fits)
			for (L.across = all, tall = lines + 1; !FlowOn(m.groups, all, tall, L.flow);)
				tall++;
	}
	if (L.across == 1 && L.W > 900 * k)
	{
		const float one = 900 * k;
		L.X = floorf(L.X + (L.W - one) / 2), L.W = one;
		if (L.closeW > 0)
			L.closeX = L.X + L.W - L.closeW - floorf(12 * k);
	}
	L.colW = L.sideW = wide(L.across);
	L.rowsShown = tall < lines ? (tall > 0 ? tall : 1) : lines;
	L.rowH = tall <= lines ? fminf(most, floorf(room / L.rowsShown)) : least;
	L.scrollMax = tall > lines ? tall - lines : 0;
}

inline Layout Build(cmdui::Ui& ui, const Model& m, float topY)
{
	Layout L;
	const float SW = (float)ui.G().Width(), SH = (float)ui.G().Height(), s = ui.Scale();
	L.k = s < 0.79f ? 0.79f : s;
	const float k = L.k;
	L.X = floorf(30 * s * (SW / SH < 1.5f ? 0.4f : 1.0f)), L.Y = floorf(topY);
	L.W = SW - 2 * L.X, L.H = (m.end > SH / 2 ? m.end : SH) - L.Y - floorf(16 * s);
	if (m.close)
		L.closeW = floorf(24 * k), L.closeX = L.X + L.W - L.closeW - floorf(12 * k), L.closeY = L.Y + floorf(8 * k);
	L.top = L.Y + 38 * k, L.headH = 50 * k;
	L.capY = L.top + L.headH + 11 * k, L.y0 = floorf(L.capY + 10 * k), L.foot = floorf(L.Y + L.H - 34 * k);
	const float room = L.foot - 4 * k - L.y0, inner = L.W - 28 * k;
	L.gap = 14 * k, L.colGap = 8 * k;
	if (!m.groups.empty())
	{
		BuildGroups(m, L);
		return L;
	}
	if (m.sides != 2)
	{
		BuildMany(m, L);
		return L;
	}
	const int na = (int)m.side[0].rows.size(), nb = (int)m.side[1].rows.size();
	const float least = floorf(24 * k), most = floorf(32 * k);
	const int rows = room > least ? (int)(room / least) : 1;
	int maxCols = 2;
	while (maxCols < 8 && (inner - L.gap - (maxCols + 1 - 2) * L.colGap) / (maxCols + 1) >= 340 * k)
		maxCols++;
	const bool fits = Columns(na, nb, rows, maxCols, L.cols[0], L.cols[1]);
	int longest = 1;
	for (int i = 0; i < 2; i++)
	{
		const int n = i ? nb : na, c = L.cols[i];
		// all shown: a column is filled before the next; scrolled: the list is shared evenly
		L.perCol[i] = fits ? (c > 1 ? rows : n) : (n + c - 1) / c;
		longest = L.perCol[i] > longest ? L.perCol[i] : longest;
	}
	L.rowH = fits && longest < rows ? fminf(most, floorf(room / longest)) : least;
	L.rowsShown = fits ? longest : rows;
	L.scrollMax = fits ? 0 : (longest > rows ? longest - rows : 0);
	const int cols = L.cols[0] + L.cols[1];
	L.colW = (inner - L.gap - (cols - 2) * L.colGap) / cols;
	return L;
}

struct Painter
{
	cmdui::Ui& ui;
	cmdui::Kit kit;
	ImageFn image;
	void* ctx;
	std::vector<Hit>* hits;
	float k = 1;
	Painter(cmdui::Ui& u, ImageFn fn, void* c, std::vector<Hit>* h) : ui(u), kit(u), image(fn), ctx(c), hits(h) {}

	static cmdui::Rgb ColOf(const Side& d) { return d.ownCol ? d.col : (d.team ? cmdui::SideCol(d.team) : cmdui::PURPLE); }
	float P(float v) const { return v * k; }                 // the rows' pixels
	float F(float px) const { return px * k / ui.Scale(); } // and their type's size, as the Ui wants it

	void Picture(int tex, float x, float y, float w, float h, int a = 255, cmdui::Rgb c = cmdui::WHITE)
	{
		if (!tex)
			return;
		cmdui::Vtx v[6];
		const float q[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
		for (int i = 0; i < 6; i++)
			v[i] = {x + q[i][0] * w, y + q[i][1] * h, q[i][0], q[i][1], c.r, c.g, c.b, (uint8_t)a};
		ui.G().Tris(tex, v, 6, false);
	}

	// the figures' columns from the right end: their right edges, 0 for one the server does not feed
	enum
	{
		C_SCORE = 0,
		C_KILLS,
		C_DEATHS,
		C_ASSISTS,
		C_LIVES,
		C_PING,
		C_COUNT
	};
	void Figures(const Model& m, float right, float* edge, float& left)
	{
		static const float w[C_COUNT] = {38, 24, 24, 24, 44, 36};
		const bool on[C_COUNT] = {true, m.kills, true, m.assists, m.lives, true};
		float r = right;
		for (int i = C_COUNT - 1; i >= 0; i--)
		{
			edge[i] = on[i] ? r : 0;
			if (on[i])
				r -= P(i == C_DEATHS && m.deathCap[1] != 0 ? 36.0f : w[i]); // "LOST" is wider than "D"
		}
		left = r;
	}

	void Head(const Side& d, float x, float y, float w, float h, bool kills, bool name = true, const char* scoreCap = "SCORE", const char* deathCap = "D")
	{
		const cmdui::Rgb col = ColOf(d);
		kit.Slab(x, y, w, h, 9, cmdui::SURFACE, 235, &col, 200);
		ui.Grad(x + P(9), y + 1, w - P(18), h - 2, col, 60, col, 0, true);
		ui.Rect(x, y + P(9), fmaxf(2, P(4)), h - P(9), col, 255);
		int score = 0, kill = 0, deaths = 0, ping = 0, people = 0;
		for (const Row& r : d.rows)
		{
			score += r.score, kill += r.kills, deaths += r.deaths;
			if (!r.bot)
				ping += r.ping, people++;
		}
		struct Tot
		{
			const char* cap;
			char v[24];
			bool must;
		} tot[7];
		int n = 0;
		auto add = [&](const char* cap, bool must, const char* fmt, int a, int b = 0) {
			tot[n].cap = cap, tot[n].must = must;
			snprintf(tot[n].v, sizeof(tot[n].v), fmt, a, b);
			n++;
		};
		add("PLAYERS", true, "%d", (int)d.rows.size());
		if (d.zones >= 0)
			add("ZONES", true, "%d", d.zones);
		if (d.pool >= 0)
			add("REINFORCEMENTS", true, d.poolMax > 0 ? "%d / %d" : "%d", d.pool, d.poolMax);
		add(scoreCap, true, "%d", score);
		if (kills)
			add("K", false, "%d", kill);
		add(deathCap, false, "%d", deaths);
		if (people > 0)
			add("PING", false, "%d", ping / people);
		const float tagW = (float)ui.TextW(d.tag, cmdui::F_DISPLAY, F(22), 2), mid = y + h / 2;
		ui.Text(x + P(16), mid, d.tag, cmdui::F_DISPLAY, F(22), col, 255, cmdui::AL_LEFT, 2, true);
		float all = 0, tw[7];
		for (int i = 0; i < n; i++)
		{
			tw[i] = fmaxf((float)ui.TextW(tot[i].cap, cmdui::F_DISPLAY, F(9), 1), (float)ui.TextW(tot[i].v, cmdui::F_MONO, F(21))) + P(20);
			all += tw[i];
		}
		const bool few = all > w - tagW - P(16 + 14);
		float tx = x + w - P(14);
		for (int i = n - 1; i >= 0; i--)
		{
			if (few && !tot[i].must)
				continue;
			const float c = tx - (tw[i] - P(20)) / 2;
			ui.Text(c, y + P(14), tot[i].cap, cmdui::F_DISPLAY, F(9), cmdui::MUTED, 255, cmdui::AL_CENTRE, 1, true, false);
			ui.Text(c, y + h - P(17), tot[i].v, cmdui::F_MONO, F(21), cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true);
			tx -= tw[i];
		}
		const float nx = x + P(16) + tagW + P(12), room = tx - nx;
		if (name && room >= P(90))
		{
			char fit[64];
			ui.Fit(fit, sizeof(fit), d.name, cmdui::F_BODY_BOLD, F(20), room);
			ui.Text(nx, mid, fit, cmdui::F_BODY_BOLD, F(20), cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
		}
	}

	// The same head where a side has a quarter of the screen: the emblem, the tag and the name, and every total on a line of its own under them.
	void HeadTall(const Side& d, int at, float x, float y, float w, float h, bool kills, const char* scoreCap = "SCORE", const char* deathCap = "D")
	{
		const cmdui::Rgb col = ColOf(d);
		kit.Slab(x, y, w, h, 9, cmdui::SURFACE, 235, &col, 200);
		ui.Grad(x + P(9), y + 1, w - P(18), h - 2, col, 60, col, 0, true);
		ui.Rect(x, y + P(9), fmaxf(2, P(4)), h - P(9), col, 255);
		const float es = floorf(P(30));
		const int tex = d.emblem[0] && image ? image(ctx, IMG_EMBLEM, at, (int)es) : 0;
		Picture(tex, floorf(x + P(14)), floorf(y + P(7)), es, es, 255, col);
		const float tx = x + P(tex ? 52.0f : 16.0f), end = x + w - P(12);
		char fit[64];
		ui.Fit(fit, sizeof(fit), d.tag, cmdui::F_DISPLAY, F(22), end - tx, 2);
		const float tw = (float)ui.TextW(fit, cmdui::F_DISPLAY, F(22), 2);
		ui.Text(tx, y + P(22), fit, cmdui::F_DISPLAY, F(22), col, 255, cmdui::AL_LEFT, 2, true);
		const float nx = tx + tw + P(12);
		if (end - nx >= P(40))
		{
			ui.Fit(fit, sizeof(fit), d.name, cmdui::F_BODY_BOLD, F(20), end - nx);
			ui.Text(nx, y + P(22), fit, cmdui::F_BODY_BOLD, F(20), cmdui::TEXT, 255, cmdui::AL_LEFT, 0, true);
		}
		int score = 0, kill = 0, deaths = 0, ping = 0, people = 0;
		for (const Row& r : d.rows)
		{
			score += r.score, kill += r.kills, deaths += r.deaths;
			if (!r.bot)
				ping += r.ping, people++;
		}
		const char* cap[7];
		char v[7][24];
		float ww[7];
		int n = 0;
		auto add = [&](const char* c, int a) {
			cap[n] = c;
			snprintf(v[n++], sizeof(v[0]), "%d", a);
		};
		add("PLAYERS", (int)d.rows.size());
		if (d.zones >= 0)
			add("ZONES", d.zones);
		const int pool = d.pool >= 0 ? n : -1;
		if (d.pool >= 0)
			add("REINFORCEMENTS", d.pool);
		add(scoreCap, score);
		if (kills)
			add("K", kill);
		add(deathCap, deaths);
		add("PING", people ? ping / people : 0);
		// as large as they stand beside each other: first the line's own size, then a smaller one
		float gap = 0, cs = 9, vs = 21, sp = 1;
		for (int tight = 0; tight < 2; tight++)
		{
			cs = tight ? 8.0f : 9.0f, vs = tight ? 18.0f : 21.0f, sp = tight ? 0.5f : 1.0f;
			if (pool >= 0 && d.poolMax > 0)
				snprintf(v[pool], sizeof(v[0]), tight ? "%d/%d" : "%d / %d", d.pool, d.poolMax);
			float all = 0;
			for (int i = 0; i < n; i++)
				all += ww[i] = fmaxf((float)ui.TextW(cap[i], cmdui::F_DISPLAY, F(cs), sp), (float)ui.TextW(v[i], cmdui::F_MONO, F(vs)));
			gap = (w - P(30) - all) / (n - 1);
			if (gap >= P(9))
				break;
			if (tight && gap < P(4) && pool >= 0) // five figures a side: the long word gives way
			{
				cap[pool] = "REINF.";
				all -= ww[pool];
				ww[pool] = fmaxf((float)ui.TextW(cap[pool], cmdui::F_DISPLAY, F(cs), sp), (float)ui.TextW(v[pool], cmdui::F_MONO, F(vs)));
				gap = (w - P(30) - all - ww[pool]) / (n - 1);
			}
		}
		gap = fminf(P(34), gap);
		float px = x + P(16);
		for (int i = 0; i < n; i++)
		{
			ui.Text(px + ww[i] / 2, y + P(48), cap[i], cmdui::F_DISPLAY, F(cs), cmdui::MUTED, 255, cmdui::AL_CENTRE, sp, true, false);
			ui.Text(px + ww[i] / 2, y + h - P(15), v[i], cmdui::F_MONO, F(vs), cmdui::TEXT, 255, cmdui::AL_CENTRE, 0, true);
			px += ww[i] + gap;
		}
	}

	static const char* ClassIcon(int cls) { return cls == 2 ? "build" : (cls == 6 ? "medic" : (cls == 7 ? "units" : (cls == 3 ? "attack" : "soldier"))); }

	// A filled badge with dark letters that ends at lim, in what the name leaves free: nothing (false) when it does not fit after from.
	bool Tag(float& lim, float from, float mid, const char* t, cmdui::Rgb c)
	{
		const float w = ui.TextW(t, cmdui::F_DISPLAY, F(9), 0.5f) + P(8);
		if (lim - w < from)
			return false;
		kit.Slab(lim - w, mid - P(7.5f), w, P(15), 3, c, 235);
		ui.Text(lim - w / 2, mid, t, cmdui::F_DISPLAY, F(9), cmdui::ON_ORANGE, 255, cmdui::AL_CENTRE, 0.5f, true, false);
		lim -= w + P(3);
		return true;
	}

	// The same badge as a sign in the class icon's place, where the name needs the row: it costs him nothing.
	void Sign(float x, float mid, const char* icon, cmdui::Rgb c)
	{
		const float a = floorf(P(18));
		kit.Slab(x, mid - a / 2, a, a, 3, c, 255);
		ui.Icon(icon, x + P(2), mid - a / 2 + P(2), a - P(4), cmdui::ON_ORANGE);
	}

	void DrawRow(const Model& m, const Row& r, cmdui::Rgb col, float x, float y, float w, float h, float right, bool odd)
	{
		const cmdui::Rgb ink = r.dead ? cmdui::MUTED : cmdui::TEXT;
		const float mid = y + h / 2;
		if (r.me)
		{
			ui.Rect(x, y, w, h - 1, cmdui::PURPLE_DEEP, 235);
			const cmdui::Pt p[4] = {{x, y}, {x + w, y}, {x + w, y + h - 1}, {x, y + h - 1}};
			ui.Outline(p, 4, 1, cmdui::ORANGE, 255);
			ui.Rect(x, y, fmaxf(2, P(3)), h - 1, cmdui::ORANGE, 255);
		}
		else if (r.killer)
			ui.Rect(x, y, w, h - 1, cmdui::BAD, 90);
		else
			ui.Rect(x, y, w, h - 1, cmdui::SURFACE, ui.Ground(odd ? 110 : 190));
		if (r.slot && r.slot == m.hover && !r.me)
			ui.Rect(x, y, w, h - 1, cmdui::ORANGE, 60);
		// the picture and its sign
		const float av = floorf(h) - 4, ax = floorf(x + P(6)), ay = floorf(y) + 1; // whole pixels: the pictures are made at this size
		int tex = image ? image(ctx, r.bot ? IMG_BOT : IMG_PICTURE, r.slot, (int)av) : 0;
		if (r.bot)
			ui.Rect(ax, ay, av, av, BOT_BACK, r.dead ? 170 : 255); // the helmet is a dark drawing: it stands on a light plate, as a picture does
		if (tex)
			Picture(tex, ax, ay, av, av, r.dead ? (r.bot ? 200 : 130) : 255);
		else if (!r.bot)
		{
			ui.Rect(ax, ay, av, av, cmdui::Mix(col, cmdui::BG, 0.6f), 255);
			char l[2] = {r.name[0], 0};
			if (l[0] >= 'a' && l[0] <= 'z')
				l[0] -= 32;
			ui.Text(ax + av / 2, mid, l, cmdui::F_DISPLAY, F(12), ink, 255, cmdui::AL_CENTRE, 0, true, false);
		}
		if (!r.bot && r.link && image)
		{
			const float li = floorf(P(12));
			Picture(image(ctx, IMG_LINK, r.link, (int)li), ax + av - li + 1, ay + av - li + 1, li, li);
		}
		// the figures' left end, then the name's own place: whatever a badge does, the name is measured first and keeps its room
		float edge[C_COUNT], left;
		Figures(m, right, edge, left);
		const float ci = floorf(P(18)), clsX = floorf(ax + av + P(4));
		float nx = clsX;
		if (r.cls > 0)
			nx = clsX + ci + P(3);
		const float bx = floorf(nx), lv = fminf(floorf(h) - 1, floorf(P(28))); // the career badge: the row's whole height, so that its number can be read
		if (r.level >= 0)
			nx = bx + lv + P(3);
		const float want = (float)ui.TextW(r.name, cmdui::F_BODY_BOLD, F(19));
		float lim = left - P(2);
		const float from = nx + want + P(5);
		const char* sign = nullptr;
		cmdui::Rgb signCol = cmdui::ORANGE;
		if (r.commander && !Tag(lim, from, mid, "CMDR", cmdui::ORANGE))
			sign = "chev";
		if (r.tag[0])
		{
			const cmdui::Rgb tc = r.tagKind == TAG_DEAD ? cmdui::BAD : (r.tagKind == TAG_GOOD ? cmdui::GOOD : cmdui::WARN);
			if (!Tag(lim, from, mid, r.tag, tc) && !sign)
				sign = r.tagKind == TAG_DEAD ? "skull" : (r.tagKind == TAG_GOOD ? "attack" : "clock"), signCol = tc;
		}
		if (r.muted)
		{
			if (!Tag(lim, from, mid, "MUTED", cmdui::BAD))
				ui.Line(ax, ay + av, ax + av, ay, fmaxf(2, P(2.5f)), cmdui::BAD, 255); // his picture struck through
		}
		else if (r.talking && lim - P(16) >= from)
		{
			lim -= P(16);
			const cmdui::Pt p[4] = {{lim, mid - P(3)}, {lim + P(7), mid - P(7)}, {lim + P(7), mid + P(7)}, {lim, mid + P(3)}};
			ui.Poly(p, 4, cmdui::GOOD, 255);
			ui.Arc(lim + P(7), mid, P(5), -50, 50, fmaxf(1.5f, P(2)), cmdui::GOOD, 255);
			lim -= P(3);
		}
		else if (r.talking)
		{
			const cmdui::Pt p[4] = {{ax, ay}, {ax + av, ay}, {ax + av, ay + av}, {ax, ay + av}};
			ui.Outline(p, 4, fmaxf(2, P(2)), cmdui::GOOD, 255);
		}
		if (sign && r.cls > 0)
			Sign(clsX, mid, sign, signCol);
		else if (r.cls > 0)
		{
			tex = image ? image(ctx, IMG_CLASS, r.cls, (int)ci) : 0;
			if (tex)
				Picture(tex, clsX, floorf(mid - ci / 2), ci, ci, r.dead ? 110 : 255);
			else if (!image)
				ui.Icon(ClassIcon(r.cls), clsX + 1, mid - P(8), P(16), r.dead ? cmdui::FAINT : col);
		}
		if (r.level >= 0)
			Badge(r, bx, y + h / 2, lv, r.dead ? 190 : 255);
		// the figures
		char t[24];
		const int v[C_COUNT] = {r.score, r.kills, r.deaths, r.assists, 0, r.ping};
		for (int i = 0; i < C_COUNT; i++)
		{
			if (edge[i] <= 0 || (i == C_LIVES && r.livesMax <= 0))
				continue;
			cmdui::Rgb c = ink;
			float px = 17;
			snprintf(t, sizeof(t), "%d", v[i]);
			if (i == C_LIVES && r.lives < 0)
				snprintf(t, sizeof(t), "-");
			else if (i == C_LIVES)
				snprintf(t, sizeof(t), "%d/%d", r.lives, r.livesMax);
			else if (i == C_PING && r.bot)
				snprintf(t, sizeof(t), "BOT"), c = r.dead ? cmdui::MUTED : BOT_WORD, px = 14;
			else if (i == C_PING && !r.me)
				c = r.ping < 60 ? cmdui::GOOD : (r.ping < 160 ? cmdui::WARN : cmdui::BAD);
			ui.Text(edge[i], mid, t, cmdui::F_MONO, F(px), c, 255, cmdui::AL_RIGHT, 0, true, false);
		}
		char fit[72];
		ui.Fit(fit, sizeof(fit), r.name, cmdui::F_BODY_BOLD, F(19), lim - nx);
		ui.Text(nx, mid, fit, cmdui::F_BODY_BOLD, F(19), r.commander && !r.me ? cmdui::ORANGE : ink, 255, cmdui::AL_LEFT, 0, true, false);
		if (hits)
			hits->push_back({x, y, w, h, ax + av - x, r.slot});
	}

	// Three or four sides. Each list stops at its own end; a row of the player's own that is scrolled out of sight stands on the first or the last
	// line, on the side it went out at.
	void DrawMany(const Model& m, const Layout& L, int scroll)
	{
		for (int s = 0; s < m.sides && s < 4; s++)
		{
			const Side& d = m.side[s];
			const int n = (int)d.rows.size(), per = L.per[s] > 0 ? L.per[s] : 1, most = per > L.rowsShown ? per - L.rowsShown : 0, first = scroll < most ? scroll : most;
			const float x = L.X + P(14) + (s % L.across) * (L.sideW + L.gap), down = (s / L.across) * L.bandStep, y0 = floorf(L.y0 + down), capY = L.capY + down;
			if (L.across > 2)
				HeadTall(d, s, x, L.top + down, L.sideW, L.headH, m.kills, m.scoreCap, m.deathCap);
			else
			{
				Head(d, x, L.top + down, L.sideW, L.headH, m.kills, false, m.scoreCap, m.deathCap);
				char fit[64];
				ui.Fit(fit, sizeof(fit), d.name, cmdui::F_BODY_BOLD, F(16), L.colW - P(210)); // under the head: the totals leave it no room there
				ui.Text(x + P(6), capY, fit, cmdui::F_BODY_BOLD, F(16), cmdui::Mix(cmdui::SideCol(d.team), cmdui::TEXT, 0.55f), 255, cmdui::AL_LEFT, 0, true, false);
			}
			int me = -1;
			for (int i = 0; i < n; i++)
				me = d.rows[i].me ? i : me;
			for (int c = 0; c < L.each; c++)
			{
				const float cx = x + c * (L.colW + L.colGap), right = cx + L.colW - P(6) - (most && c == L.each - 1 ? P(6) : 0);
				float edge[C_COUNT], left;
				Figures(m, right, edge, left);
				const char* const cap[C_COUNT] = {m.scoreCap, "K", m.deathCap, "A", "LIVES", "PING"};
				if (c * per < n || c == 0)
					for (int i = 0; i < C_COUNT; i++)
						if (edge[i] > 0)
							ui.Text(edge[i], capY, cap[i], cmdui::F_DISPLAY, F(8), cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true, false);
				const bool mine = me >= 0 && me / per == c;
				const int above = mine && me % per < first ? 0 : -1, below = mine && me % per >= first + L.rowsShown ? L.rowsShown - 1 : -1;
				for (int i = 0; i < L.rowsShown; i++)
				{
					const bool pin = i == above || i == below;
					const int at = pin ? me : c * per + first + i;
					if (!pin && (first + i >= per || at >= n))
						continue;
					const float y = y0 + i * L.rowH;
					DrawRow(m, d.rows[at], ColOf(d), cx, y, L.colW, L.rowH, right, (i & 1) != 0);
					if (pin)
						ui.Rect(cx, i == above ? y + L.rowH - 1 : y - 1, L.colW, 1, cmdui::ORANGE, 255);
				}
			}
			if (most)
			{
				const float bx = x + L.sideW - P(4), hh = L.rowsShown * L.rowH;
				ui.Rect(bx, y0, P(3), hh, cmdui::EDGE, 120);
				ui.Rect(bx, y0 + hh * first / per, P(3), hh * L.rowsShown / per, cmdui::ORANGE, 255);
			}
		}
	}

	void GroupName(const Side& d, float x, float mid, float room)
	{
		char fit[64];
		float px = 20;
		while (px > 15 && ui.TextW(d.name, cmdui::F_BODY_BOLD, F(px)) > room)
			px -= 1;
		ui.Fit(fit, sizeof(fit), d.name, cmdui::F_BODY_BOLD, F(px), room);
		ui.Text(x, mid, fit, cmdui::F_BODY_BOLD, F(px), ColOf(d), 255, cmdui::AL_LEFT, 0, true);
	}

	// A group's head, two lines tall: its name and how many they are, and its totals over the columns of its players' figures.
	void GroupHead(const Model& m, const Side& d, float x, float y, float w, float h, float right)
	{
		const cmdui::Rgb col = ColOf(d);
		const float sy = floorf(y + P(5)), sh = floorf(h - P(7)), up = sy + sh * 0.31f, low = sy + sh * 0.71f;
		kit.Slab(x, sy, w, sh, 7, cmdui::SURFACE, 235, &col, 200);
		ui.Grad(x + P(7), sy + 1, w - P(14), sh - 2, col, 60, col, 0, true);
		ui.Rect(x, sy + P(7), fmaxf(2, P(4)), sh - P(7), col, 255);
		int sum[C_COUNT] = {}, people = 0;
		for (const Row& r : d.rows)
		{
			sum[C_SCORE] += r.score, sum[C_KILLS] += r.kills, sum[C_DEATHS] += r.deaths, sum[C_ASSISTS] += r.assists;
			if (!r.bot)
				sum[C_PING] += r.ping, people++;
		}
		sum[C_PING] = people ? sum[C_PING] / people : 0;
		float edge[C_COUNT], left;
		Figures(m, right, edge, left);
		Captions(m, edge, up);
		char t[32];
		float free = right; // a long total moves the ones before it along
		for (int i = C_COUNT - 1; i >= 0; i--)
		{
			if (edge[i] <= 0 || i == C_LIVES || (i == C_PING && !people))
				continue;
			snprintf(t, sizeof(t), "%d", sum[i]);
			const float to = fminf(edge[i], free);
			free = to - (float)ui.TextW(t, cmdui::F_MONO, F(17)) - P(7);
			ui.Text(to, low, t, cmdui::F_MONO, F(17), cmdui::TEXT, 255, cmdui::AL_RIGHT, 0, true, false);
		}
		GroupName(d, x + P(14), up, left - P(6) - x - P(14));
		snprintf(t, sizeof(t), "%d %s", (int)d.rows.size(), d.rows.size() == 1 ? "PLAYER" : "PLAYERS");
		ui.Text(x + P(14), low, t, cmdui::F_DISPLAY, F(9), cmdui::MUTED, 255, cmdui::AL_LEFT, 1, true, false);
	}

	// One line for a group that goes on from the column before, or whose head is scrolled out of sight.
	void GroupGoesOn(const Model& m, const Side& d, float x, float y, float w, float h, float right)
	{
		const cmdui::Rgb col = ColOf(d);
		const float mid = y + h / 2;
		ui.Rect(x, y, w, h - 1, cmdui::SURFACE, 255);
		ui.Grad(x, y, w, h - 1, col, 70, col, 0, true);
		ui.Rect(x, y, fmaxf(2, P(4)), h - 1, col, 255);
		float edge[C_COUNT], left;
		Figures(m, right, edge, left);
		Captions(m, edge, mid);
		const float word = (float)ui.TextW("(cont.)", cmdui::F_BODY, F(16)), nx = x + P(14), room = left - P(6) - nx - word - P(6);
		GroupName(d, nx, mid, room);
		ui.Text(left - P(6), mid, "(cont.)", cmdui::F_BODY, F(16), cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true, false);
	}

	void Captions(const Model& m, const float* edge, float mid)
	{
		const char* const cap[C_COUNT] = {m.scoreCap, "K", m.deathCap, "A", "LIVES", "PING"};
		for (int i = 0; i < C_COUNT; i++)
			if (edge[i] > 0)
				ui.Text(edge[i], mid, cap[i], cmdui::F_DISPLAY, F(8), cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true, false);
	}

	// Roleplay's teams and factions. Each column stops at its own end. While it is scrolled its first line says whose the rows under it are, and the
	// player's own row, scrolled out of sight, stands right under that line or on the last one, on the side it went out at.
	void DrawGroups(const Model& m, const Layout& L, int scroll)
	{
		for (int c = 0; c < L.across && c < 8; c++)
		{
			const std::vector<Line>& flow = L.flow[c];
			const int n = (int)flow.size(), shown = L.rowsShown, most = n > shown ? n - shown : 0, first = scroll < most ? scroll : most;
			const float x = L.X + P(14) + c * (L.colW + L.gap), w = L.colW - (most ? P(7) : 0), right = x + w - P(6);
			int me = -1;
			for (int i = 0; i < n; i++)
				me = flow[i].row >= 0 && m.groups[flow[i].group].rows[flow[i].row].me ? i : me;
			const bool runs = first > 0 && flow[first].row != LINE_HEAD; // the first line is not a head of its own
			const int pin = me < 0 ? -1 : (me < first + (runs ? 1 : 0) ? 1 : (me >= first + shown ? shown - 1 : -1));
			int whole = -1; // the last head that stands in its two lines
			for (int i = 0; i < shown && first + i < n; i++)
			{
				const float y = L.y0 + i * L.rowH;
				const int at = i == pin ? me : first + i;
				const Line& line = flow[at];
				const Side& d = m.groups[line.group];
				if (i == 0 && runs)
					GroupGoesOn(m, d, x, y, w, L.rowH, right);
				else if (line.row >= 0)
				{
					DrawRow(m, d.rows[line.row], ColOf(d), x, y, w, L.rowH, right, (i & 1) != 0);
					if (i == pin)
						ui.Rect(x, i == 1 ? y + L.rowH - 1 : y - 1, w, 1, cmdui::ORANGE, 255);
				}
				else if (line.row == LINE_HEAD && i + 1 < shown && i + 1 != pin)
					GroupHead(m, d, x, y, w, L.rowH * 2, right), whole = line.group;
				else if (line.row != LINE_HEAD2 || (whole != line.group && i > 0 && i - 1 == pin)) // no room for both lines, or his row lies on the first
					GroupGoesOn(m, d, x, y, w, L.rowH, right);
			}
			if (most)
			{
				const float bx = x + w + P(3), hh = shown * L.rowH;
				ui.Rect(bx, L.y0, P(3), hh, cmdui::EDGE, 120);
				ui.Rect(bx, L.y0 + hh * first / n, P(3), hh * shown / n, cmdui::ORANGE, 255);
			}
		}
	}

	void Draw(const Model& m, const Layout& L)
	{
		k = L.k;
		if (hits)
			hits->clear();
		kit.Panel(L.X, L.Y, L.W, L.H, 16);
		ui.Text(L.X + P(20), L.Y + P(20), m.title, cmdui::F_DISPLAY, F(18), cmdui::TEXT, 255, cmdui::AL_LEFT, 3, true);
		char line[256];
		const float wx = m.close ? L.closeX - P(10) : L.X + L.W - P(20);
		if (m.close)
		{
			kit.Slab(L.closeX, L.closeY, L.closeW, L.closeW, 4, cmdui::RAISED, 230, &cmdui::EDGE, 255);
			const float q = L.closeW * 0.28f;
			ui.Line(L.closeX + q, L.closeY + q, L.closeX + L.closeW - q, L.closeY + L.closeW - q, fmaxf(1.5f, P(2)), cmdui::TEXT, 255);
			ui.Line(L.closeX + q, L.closeY + L.closeW - q, L.closeX + L.closeW - q, L.closeY + q, fmaxf(1.5f, P(2)), cmdui::TEXT, 255);
		}
		ui.Fit(line, sizeof(line), m.where, cmdui::F_BODY, F(18), L.W - P(260));
		ui.Text(wx, L.Y + P(20), line, cmdui::F_BODY, F(18), cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true);
		int scroll = (int)(m.scroll + 0.5f);
		scroll = scroll < 0 ? 0 : (scroll > L.scrollMax ? L.scrollMax : scroll);
		float x = L.X + P(14);
		if (!m.groups.empty())
			DrawGroups(m, L, scroll);
		else if (m.sides != 2)
			DrawMany(m, L, scroll);
		for (int s = 0; s < 2 && m.sides == 2 && m.groups.empty(); s++)
		{
			const Side& d = m.side[s];
			const int nc = L.cols[s], n = (int)d.rows.size(), per = L.perCol[s] > 0 ? L.perCol[s] : 1;
			const float w = nc * L.colW + (nc - 1) * L.colGap;
			Head(d, x, L.top, w, L.headH, m.kills, true, m.scoreCap, m.deathCap);
			int me = -1;
			for (int i = 0; i < n; i++)
				me = d.rows[i].me ? i : me;
			// the last line of the last column keeps his own row while the lists are scrolled past it
			const bool bar = L.scrollMax > 0 && s == 1;
			const bool seen = me < 0 || L.scrollMax == 0 || (me % per >= scroll && me % per < scroll + L.rowsShown);
			for (int c = 0; c < nc; c++)
			{
				const float cx = x + c * (L.colW + L.colGap), right = cx + L.colW - P(6) - (bar && c == nc - 1 ? P(6) : 0);
				float edge[C_COUNT], left;
				Figures(m, right, edge, left);
				const char* const cap[C_COUNT] = {m.scoreCap, "K", m.deathCap, "A", "LIVES", "PING"};
				if (c * per < n || c == 0)
					for (int i = 0; i < C_COUNT; i++)
						if (edge[i] > 0)
							ui.Text(edge[i], L.capY, cap[i], cmdui::F_DISPLAY, F(8), cmdui::MUTED, 255, cmdui::AL_RIGHT, 0, true, false);
				for (int i = 0; i < L.rowsShown; i++)
				{
					const bool pin = !seen && c == nc - 1 && i == L.rowsShown - 1;
					const int at = pin ? me : c * per + scroll + i;
					if (!pin && (scroll + i >= per || at >= n))
						continue;
					const float y = L.y0 + i * L.rowH;
					DrawRow(m, d.rows[at], ColOf(d), cx, y, L.colW, L.rowH, right, (i & 1) != 0);
					if (pin)
						ui.Rect(cx, y - 1, L.colW, 1, cmdui::ORANGE, 255);
				}
			}
			if (bar)
			{
				const float bx = x + w - P(4), hh = L.rowsShown * L.rowH, all = (float)(L.rowsShown + L.scrollMax);
				ui.Rect(bx, L.y0, P(3), hh, cmdui::EDGE, 120);
				ui.Rect(bx, L.y0 + hh * scroll / all, P(3), hh * L.rowsShown / all, cmdui::ORANGE, 255);
			}
			x += w + L.gap;
		}
		// the foot: who watches, and what the mouse does
		const float fm = L.foot + P(17);
		ui.Rect(L.X + 1, L.foot, L.W - 2, 1, cmdui::LINE, 255);
		const char* const hint[3][2] = {{"WHEEL", "scroll"}, {"CLICK", m.pick ? "a name: duel them, or watch their duel" : "mute a player"}, {"2x CLICK", "a picture: open the profile"}};
		float hx = L.X + L.W - P(20);
		for (int i = m.pick ? 1 : 2; i >= (L.scrollMax > 0 ? 0 : 1); i--)
		{
			const float tw = (float)ui.TextW(hint[i][1], cmdui::F_BODY, F(17)), kw = ui.TextW(hint[i][0], cmdui::F_MONO, F(12)) + ui.S(12);
			ui.Text(hx - tw, fm, hint[i][1], cmdui::F_BODY, F(17), cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
			kit.Keycap(hx - tw - P(7) - kw, fm - P(10), hint[i][0], F(20), cmdui::ST_NORMAL, F(12));
			hx -= tw + P(7) + kw + P(18);
		}
		if (!m.watchers.empty())
			DrawWatchers(m, L, fm, hx - P(10));
	}

	// The watchers from the left end of the foot to right: each with his career badge, as in a row, and under the mouse like one. "+N" for those with no room.
	void DrawWatchers(const Model& m, const Layout& L, float mid, float right)
	{
		char t[96];
		const int all = (int)m.watchers.size();
		snprintf(t, sizeof(t), "SPECTATORS (%d)", all);
		float x = (float)ui.Text(L.X + P(20), mid, t, cmdui::F_DISPLAY, F(10), cmdui::MUTED, 255, cmdui::AL_LEFT, 1.5f, true) + P(14);
		const float lv = floorf(P(28)), tall = P(34), more = (float)ui.TextW("+128", cmdui::F_BODY, F(18)) + P(12);
		for (int i = 0; i < all; i++)
		{
			const Row& r = m.watchers[i];
			const float badge = r.level >= 0 ? lv + P(3) : 0;
			const int font = r.me ? cmdui::F_BODY_BOLD : cmdui::F_BODY;
			const float room = right - x - badge - (i + 1 < all ? more : 0);
			const float want = (float)ui.TextW(r.name, font, F(18));
			if (want > room && (i > 0 || room < P(40)))
			{
				snprintf(t, sizeof(t), "+%d", all - i);
				if (x + ui.TextW(t, cmdui::F_BODY, F(18)) <= right)
					ui.Text(x, mid, t, cmdui::F_BODY, F(18), cmdui::MUTED, 255, cmdui::AL_LEFT, 0, true);
				return;
			}
			ui.Fit(t, sizeof(t), r.name, font, F(18), room);
			if (badge > 0)
				Badge(r, x, mid, lv, 255);
			const cmdui::Rgb c = r.muted ? cmdui::BAD : (r.talking ? cmdui::GOOD : (m.hover == r.slot ? cmdui::ORANGE : cmdui::TEXT));
			const float to = (float)ui.Text(x + badge, mid, t, font, F(18), c, 255, cmdui::AL_LEFT, 0, true);
			if (hits)
				hits->push_back({x, mid - tall / 2, to - x, tall, badge, r.slot});
			x = to + P(16);
		}
	}

	// a career badge, lv x lv, on the line mid; its number where the picture is missing
	void Badge(const Row& r, float x, float mid, float lv, int a)
	{
		const int tex = image ? image(ctx, IMG_LEVEL, r.level, (int)lv) : 0;
		if (tex)
		{
			Picture(tex, x, floorf(mid - lv / 2), lv, lv, a);
			return;
		}
		char l[8];
		snprintf(l, sizeof(l), "%d", r.level);
		ui.Text(x + lv / 2, mid, l, cmdui::F_MONO, F(14), r.me ? cmdui::TEXT : cmdui::PURPLE, 255, cmdui::AL_CENTRE, 0, true, false);
	}
};
} // namespace h9board
