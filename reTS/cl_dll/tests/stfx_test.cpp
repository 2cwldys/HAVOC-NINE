// Checks the Orbital Lance's and the map's pings' pure parts with no game (h9_stfx_calc.h, h9_stfx_draw.h) and the map's click transform
// (h9_strategy_calc.h MapDisc, MapPoint): reading H9StLance and H9StPing and refusing what is malformed, a strike's warning and its end, a
// beam's shape over its life, the flash, the shock ring and the embers, who stands in a ring, the cooldown as the game counts it, a ping's
// life and its slots, the mark menu (who gets one, its items, where it stands, what is under the cursor, the commands it sends), a click on
// the map back to the world (each pixel the inverse of ToRadar, nothing outside the disc), and the radar's drawing of it all.
//   cmake --build <dir> --target stfx_test --config Release, then run stfx_test
#include "../h9_stfx_draw.h"

#include <stdio.h>
#include <string.h>
#include <vector>

using namespace h9fx;

static int g_failed = 0, g_checked = 0;
#define CHECK(what) \
	do \
	{ \
		g_checked++; \
		if (!(what)) \
		{ \
			g_failed++; \
			printf("FAILED line %d: %s\n", __LINE__, #what); \
		} \
	} while (0)

static bool Near(float a, float b, float eps = 0.01f) { return fabsf(a - b) <= eps; }

struct Bytes
{
	std::vector<unsigned char> b;
	Bytes& Byte(int v)
	{
		b.push_back((unsigned char)(v & 255));
		return *this;
	}
	Bytes& Short(int v)
	{
		b.push_back((unsigned char)(v & 255));
		b.push_back((unsigned char)((v >> 8) & 255));
		return *this;
	}
};

static Bytes StrikeMsg(int id, int side, int x, int y, int z, int ring, int warn, int beams, int spread)
{
	Bytes m;
	m.Byte(OP_STRIKE).Byte(id).Byte(side).Short(x).Short(y).Short(z).Short(ring).Byte(warn).Byte(beams).Byte(spread);
	return m;
}
static Bytes BeamMsg(int id, int n, int x, int y, int z, int top, int blast)
{
	Bytes m;
	m.Byte(OP_BEAM).Byte(id).Byte(n).Short(x).Short(y).Short(z).Short(top).Short(blast);
	return m;
}
static bool Lance(Fx& f, const Bytes& m, float now) { return ApplyLance(f, m.b.data(), (int)m.b.size(), now); }

static void TestMessages()
{
	Fx f;
	Clear(f);
	// a strike: 6 s of warning, 7 beams over 3 s, at a point below the origin
	CHECK(Lance(f, StrikeMsg(1, 2, -5600, -8200, -12, 592, 60, 7, 30), 10.0f));
	const Strike& s = f.strikes[0];
	CHECK(s.have && s.id == 1 && s.side == 2 && Near(s.x, -5600) && Near(s.y, -8200) && Near(s.z, -12) && Near(s.ring, 592));
	CHECK(Near(s.warn, 6.0f) && Near(s.fireAt, 16.0f) && s.beams == 7 && Near(s.spread, 3.0f));
	CHECK(Warning(s, 12.0f) && !Warning(s, 16.5f));
	CHECK(Near(WarnLeft(s, 13.5f), 2.5f) && Near(WarnLeft(s, 20.0f), 0.0f));
	// the same id again takes its slot, not a new one
	CHECK(Lance(f, StrikeMsg(1, 2, 0, 0, 0, 500, 30, 5, 20), 11.0f));
	int held = 0;
	for (const Strike& t : f.strikes)
		held += t.have ? 1 : 0;
	CHECK(held == 1 && Near(f.strikes[0].ring, 500));
	// refusals: an id out of range, no ring, no warning, too many beams, cut short, an unknown op, nothing, too long
	const int bad = f.bad;
	CHECK(!Lance(f, StrikeMsg(0, 1, 0, 0, 0, 500, 30, 5, 20), 11.0f));
	CHECK(!Lance(f, StrikeMsg(9, 1, 0, 0, 0, 500, 30, 5, 20), 11.0f));
	CHECK(!Lance(f, StrikeMsg(2, 1, 0, 0, 0, 0, 30, 5, 20), 11.0f));
	CHECK(!Lance(f, StrikeMsg(2, 1, 0, 0, 0, 500, 0, 5, 20), 11.0f));
	CHECK(!Lance(f, StrikeMsg(2, 1, 0, 0, 0, 500, 30, 17, 20), 11.0f));
	Bytes cut = StrikeMsg(2, 1, 0, 0, 0, 500, 30, 5, 20);
	cut.b.pop_back();
	CHECK(!Lance(f, cut, 11.0f));
	Bytes odd;
	odd.Byte(77).Byte(1);
	CHECK(!Lance(f, odd, 11.0f));
	CHECK(!ApplyLance(f, odd.b.data(), 0, 11.0f));
	std::vector<unsigned char> big(MAX_MSG + 1, 1);
	CHECK(!ApplyLance(f, big.data(), (int)big.size(), 11.0f));
	CHECK(f.bad == bad + 9);

	// a beam ends the warning wherever the client had it; END closes the strike; it lingers, then goes
	Clear(f);
	CHECK(Lance(f, StrikeMsg(2, 1, 100, 200, 0, 592, 60, 7, 30), 0.0f));
	CHECK(Lance(f, BeamMsg(2, 0, 400, 200, 8, 6000, 192), 5.8f));
	const Strike& s2 = f.strikes[0];
	CHECK(Near(s2.fireAt, 5.8f) && s2.landed == 1 && !Warning(s2, 5.9f));
	const Beam& b = f.beams[0];
	CHECK(b.have && b.strike == 2 && Near(b.x, 400) && Near(b.z, 8) && Near(b.top, 6000) && Near(b.blast, 192) && Near(b.at, 5.8f));
	// a top under the ground is lifted over it
	CHECK(Lance(f, BeamMsg(2, 1, 0, 0, 100, 50, 192), 6.0f));
	CHECK(f.beams[1].top >= f.beams[1].z + 64.0f);
	CHECK(!Lance(f, BeamMsg(2, 1, 0, 0, 100, 50, 0), 6.0f)); // no blast
	Bytes end;
	end.Byte(OP_END).Byte(2);
	CHECK(Lance(f, end, 10.0f));
	CHECK(f.strikes[0].ended && Near(f.strikes[0].endedAt, 10.0f));
	CHECK(!InRing(f.strikes[0], 100, 200, 0)); // over: nobody is in danger
	Expire(f, 5.8f + EMBER_LIFE - 0.1f);
	CHECK(f.beams[0].have);
	Expire(f, 5.8f + EMBER_LIFE + 0.1f);
	CHECK(!f.beams[0].have);
	Expire(f, 10.5f);
	CHECK(f.strikes[0].have);
	Expire(f, 11.2f);
	CHECK(!f.strikes[0].have);
	// an END that never comes: the strike goes long after its beams
	CHECK(Lance(f, StrikeMsg(3, 1, 0, 0, 0, 592, 60, 7, 30), 100.0f));
	Expire(f, 120.0f);
	CHECK(FindStrike(f, 3) != nullptr);
	Expire(f, 140.0f);
	CHECK(FindStrike(f, 3) == nullptr);
	// the beams' ring: the oldest gives way
	Clear(f);
	for (int i = 0; i < MAX_BEAMS + 5; i++)
		CHECK(Lance(f, BeamMsg(1, i % 16, i, 0, 0, 5000, 192), 1.0f + i * 0.01f));
	CHECK(f.nextBeam == 5 && Near(f.beams[0].x, (float)MAX_BEAMS));

	// STATE
	Clear(f);
	Bytes st;
	st.Byte(OP_STATE).Byte(F_RESEARCHED | F_COMMANDER).Short(134).Short(600).Short(592);
	CHECK(Lance(f, st, 50.0f));
	CHECK(f.st.have && f.st.cost == 600 && f.st.ring == 592 && Researched(f.st));
	CHECK(CooldownLeft(f.st, 50.0f) == 134 && CooldownLeft(f.st, 183.5f) == 1 && CooldownLeft(f.st, 184.0f) == 0);
	CHECK(!Ready(f.st, 60.0f));
	char word[12];
	StateWord(f.st, 50.0f, word, sizeof(word));
	CHECK(0 == strcmp(word, "2:14"));
	Bytes ready;
	ready.Byte(OP_STATE).Byte(F_RESEARCHED | F_READY).Short(0).Short(600).Short(592);
	CHECK(Lance(f, ready, 200.0f));
	CHECK(Ready(f.st, 200.0f));
	StateWord(f.st, 200.0f, word, sizeof(word));
	CHECK(0 == strcmp(word, "READY"));
	Bytes firing;
	firing.Byte(OP_STATE).Byte(F_RESEARCHED | F_FIRING).Short(240).Short(600).Short(592);
	CHECK(Lance(f, firing, 300.0f));
	CHECK(!Ready(f.st, 300.0f));
	StateWord(f.st, 300.0f, word, sizeof(word));
	CHECK(0 == strcmp(word, "FIRING"));
	Bytes locked;
	locked.Byte(OP_STATE).Byte(0).Short(0).Short(600).Short(592);
	CHECK(Lance(f, locked, 300.0f));
	StateWord(f.st, 300.0f, word, sizeof(word));
	CHECK(word[0] == 0 && !Ready(f.st, 300.0f));
	Bytes negative;
	negative.Byte(OP_STATE).Byte(1).Short(-5).Short(600).Short(592);
	CHECK(!Lance(f, negative, 300.0f));
}

static void TestShapes()
{
	// the beam: falls in BEAM_FALL, full until BEAM_FULL, gone at BEAM_LIFE; never wider than full, never negative
	CHECK(Near(BeamAt(0.0f).head, 0.0f) && Near(BeamAt(BEAM_FALL).head, 1.0f) && Near(BeamAt(0.06f).head, 0.5f));
	CHECK(Near(BeamAt(0.2f).alpha, 1.0f) && Near(BeamAt(0.2f).width, 1.0f));
	CHECK(BeamAt(0.6f).alpha > 0.0f && BeamAt(0.6f).alpha < 1.0f && BeamAt(0.6f).width < 1.0f);
	CHECK(Near(BeamAt(BEAM_LIFE).alpha, 0.0f) && Near(BeamAt(-0.1f).alpha, 0.0f));
	float last = 2.0f;
	for (float t = BEAM_FULL; t < BEAM_LIFE; t += 0.01f)
	{
		const BeamShape b = BeamAt(t);
		CHECK(b.alpha <= last + 1e-5f && b.alpha >= 0.0f && b.width >= 0.55f - 1e-5f);
		last = b.alpha;
	}
	// the flash and the shock ring wait for the head to land; the shock runs out to SHOCK_REACH blasts
	CHECK(Near(FlashAlpha(0.05f), 0.0f) && Near(FlashAlpha(BEAM_FALL), 1.0f) && Near(FlashAlpha(BEAM_FALL + FLASH_LIFE), 0.0f));
	CHECK(Near(ShockRadius(BEAM_FALL, 192), 0.0f) && Near(ShockRadius(BEAM_FALL + SHOCK_LIFE, 192), 192 * SHOCK_REACH) &&
		Near(ShockRadius(5.0f, 192), 192 * SHOCK_REACH));
	CHECK(ShockAlpha(BEAM_FALL + 0.01f) > 0.7f && Near(ShockAlpha(2.0f), 0.0f));
	CHECK(EmberAlpha(1.0f) > 0.0f && Near(EmberAlpha(EMBER_LIFE), 0.0f));
	CHECK(LightRadius(BEAM_FALL + 0.01f) > 600.0f && Near(LightRadius(2.0f), 0.0f));

	// the warning: the closing ring from 1.9 rings to the ring; the pulse within its bounds; the dashes turn
	Fx f;
	Clear(f);
	Bytes m = StrikeMsg(1, 1, 0, 0, 0, 600, 60, 7, 30);
	CHECK(ApplyLance(f, m.b.data(), (int)m.b.size(), 0.0f));
	const Strike& s = f.strikes[0];
	CHECK(Near(ClosingRadius(s, 0.0f), 600 * (1 + CLOSE_FROM)) && Near(ClosingRadius(s, 3.0f), 600 * (1 + CLOSE_FROM * 0.5f)) &&
		Near(ClosingRadius(s, 6.0f), 600.0f) && Near(ClosingRadius(s, 9.0f), 600.0f));
	for (float t = 0.0f; t < 6.0f; t += 0.05f)
	{
		const float a = RingAlpha(s, t);
		CHECK(a >= 0.65f - 1e-4f && a <= 1.0f + 1e-4f);
	}
	CHECK(DashTurn(s, 1.0f) > DashTurn(s, 0.5f) && SweepAngle(s, 0.75f) > 170.0f && SweepAngle(s, 0.75f) < 190.0f);

	// who is in danger: inside the ring and a margin, only while it warns
	float left = 0.0f;
	CHECK(DangerAt(f, 0, 0, 1.0f, 48, left) == 0 && Near(left, 5.0f));
	CHECK(DangerAt(f, 640, 0, 1.0f, 48, left) == 0);
	CHECK(DangerAt(f, 660, 0, 1.0f, 48, left) == -1);
	CHECK(DangerAt(f, 0, 0, 6.5f, 48, left) == -1); // the beams came
	// of two rings, the one striking soonest
	Bytes m2 = StrikeMsg(2, 2, 100, 0, 0, 600, 30, 7, 30);
	CHECK(ApplyLance(f, m2.b.data(), (int)m2.b.size(), 0.5f));
	CHECK(DangerAt(f, 50, 0, 1.0f, 48, left) == 1 && Near(left, 2.5f));

	// pings: three pulses in the first 1.5 s, then still, then fading to nothing at PING_LIFE
	float pa = 0.0f;
	CHECK(Near(PingPulse(0.0f, pa), 0.0f) && Near(pa, 1.0f));
	CHECK(Near(PingPulse(0.25f, pa), 0.5f) && Near(pa, 0.5f));
	PingPulse(2.0f, pa);
	CHECK(Near(pa, 0.0f));
	CHECK(Near(PingAlpha(1.0f), 1.0f) && PingAlpha(PING_LIFE - 0.5f) < 0.5f && Near(PingAlpha(PING_LIFE), 0.0f) && Near(PingAlpha(-1.0f), 0.0f));
}

static void TestPings()
{
	Fx f;
	Clear(f);
	Bytes p;
	p.Byte(OP_PING).Byte(5).Byte(0).Short(-1000).Short(2000).Short(64);
	CHECK(ApplyPing(f, p.b.data(), (int)p.b.size(), 1.0f));
	CHECK(f.pings[0].have && f.pings[0].player == 5 && Near(f.pings[0].x, -1000) && Near(f.pings[0].y, 2000) && Near(f.pings[0].z, 64));
	// the same player's next ping takes the place of his last
	Bytes p2;
	p2.Byte(OP_PING).Byte(5).Byte(0).Short(300).Short(300).Short(0);
	CHECK(ApplyPing(f, p2.b.data(), (int)p2.b.size(), 2.0f));
	int n = 0;
	for (const Ping& q : f.pings)
		n += q.have ? 1 : 0;
	CHECK(n == 1 && Near(f.pings[0].x, 300));
	// others fill the slots, then the oldest gives way
	for (int i = 0; i < MAX_PINGS + 3; i++)
	{
		Bytes q;
		q.Byte(OP_PING).Byte(10 + i).Byte(0).Short(i).Short(0).Short(0);
		CHECK(ApplyPing(f, q.b.data(), (int)q.b.size(), 3.0f + i));
	}
	n = 0;
	for (const Ping& q : f.pings)
		n += q.have ? 1 : 0;
	CHECK(n == MAX_PINGS);
	// refused: a wrong op, cut short
	Bytes bad;
	bad.Byte(2).Byte(5).Byte(0).Short(0).Short(0).Short(0);
	CHECK(!ApplyPing(f, bad.b.data(), (int)bad.b.size(), 1.0f));
	Bytes cut;
	cut.Byte(OP_PING).Byte(5).Byte(0).Short(0).Short(0);
	CHECK(!ApplyPing(f, cut.b.data(), (int)cut.b.size(), 1.0f));
	Expire(f, 100.0f);
	n = 0;
	for (const Ping& q : f.pings)
		n += q.have ? 1 : 0;
	CHECK(n == 0);
}

static void TestMenu()
{
	LanceState st;
	memset(&st, 0, sizeof(st));
	MarkMenu m;
	// anyone but the commander gets no menu: his click pings
	MenuOpen(m, 400, 300, 100, 200, 0, false, false, st, 0, false, 0, 0, 1280, 720, 180, 20);
	CHECK(!m.open && m.n == 0);
	char cmd[64];
	MenuPing(100.4f, -200.6f, 0, false, cmd, sizeof(cmd));
	CHECK(0 == strcmp(cmd, "st_map_ping 100 -201"));
	MenuPing(1, 2, 3, true, cmd, sizeof(cmd));
	CHECK(0 == strcmp(cmd, "st_map_ping 1 2 3"));
	// the commander, no Lance researched, on foot: the four marks and the ping
	MenuOpen(m, 400, 300, 1234.6f, -2000, 64, true, true, st, 0, false, 0, 0, 1280, 720, 180, 20);
	CHECK(m.open && m.n == 5 && m.items[0] == MM_ATTACK && m.items[3] == MM_RALLY && m.items[4] == MM_PING);
	for (int i = 0; i < m.n; i++)
		CHECK(m.enabled[i]);
	// it stands right of and below the click, inside the screen
	CHECK(m.x == 406 && m.y == 306 && m.H() == 20 + 5 * 20);
	CHECK(MenuItemAt(m, 410, 310) == -1);          // the heading
	CHECK(MenuItemAt(m, 410, 306 + 20 + 1) == 0);  // ATTACK
	CHECK(MenuItemAt(m, 410, 306 + 20 + 4 * 20 + 19) == 4);
	CHECK(MenuItemAt(m, 405, 330) == -1 && MenuItemAt(m, 600, 330) == -1);
	CHECK(MenuHas(m, 410, 310) && !MenuHas(m, 300, 300));
	MenuCommand(m, MM_ATTACK, cmd, sizeof(cmd));
	CHECK(0 == strcmp(cmd, "st_map_mark 1 1235 -2000 64"));
	MenuCommand(m, MM_RALLY, cmd, sizeof(cmd));
	CHECK(0 == strcmp(cmd, "st_map_mark 5 1235 -2000 64"));
	MenuCommand(m, MM_PING, cmd, sizeof(cmd));
	CHECK(0 == strcmp(cmd, "st_map_ping 1235 -2000 64"));
	MenuCommand(m, MM_CAMERA, cmd, sizeof(cmd));
	CHECK(cmd[0] == 0);
	// the Lance researched and cooling, in the top-down view: greyed with its cooldown, and the camera row
	st.have = true;
	st.flags = F_RESEARCHED;
	st.coolUntil = 100.0f;
	MenuOpen(m, 1250, 700, 0, 0, 0, false, true, st, 10.0f, true, 0, 0, 1280, 720, 180, 20);
	CHECK(m.n == 7 && m.items[4] == MM_LANCE && !m.enabled[4] && 0 == strcmp(m.note[4], "1:30") && m.items[5] == MM_CAMERA);
	// moved in from the screen's corner: left of and above the click
	CHECK(m.x == 1250 - 6 - 180 && m.y == 700 - 6 - m.H());
	CHECK(m.x + m.w <= 1280 && m.y >= 0);
	// ready: the Lance is chosen, and sends kind 9 with no height (the server finds the floor)
	st.flags = F_RESEARCHED | F_READY;
	st.coolUntil = 0.0f;
	MenuOpen(m, 50, 50, -32768.0f, 40000.0f, 0, false, true, st, 10.0f, false, 0, 0, 1280, 720, 180, 20);
	CHECK(m.items[4] == MM_LANCE && m.enabled[4] && 0 == strcmp(m.note[4], "L"));
	MenuCommand(m, MM_LANCE, cmd, sizeof(cmd));
	CHECK(0 == strcmp(cmd, "st_map_mark 9 -32767 32767")); // held to what a short carries
	CHECK(MenuMarkKind(MM_MOVE) == 2 && MenuMarkKind(MM_DEFEND) == 3 && MenuMarkKind(MM_CAMERA) == 0);
	// a box taller than the screen stays inside it at its top
	MenuOpen(m, 10, 10, 0, 0, 0, false, true, st, 10.0f, true, 0, 0, 200, 60, 180, 20);
	CHECK(m.x >= 0 && m.y >= 0);
}

static void TestMapTransform()
{
	using namespace h9st;
	// the map tab's disc: the box's shorter side less a margin, in its middle
	RadarBox b = MapDisc(100, 50, 700, 500);
	CHECK(b.cx == 450 && b.cy == 300 && b.radius == 244);
	CHECK(MapDisc(0, 0, 4, 4).radius >= 1);
	// with an overview: north up round the origin out to its edge; every pixel in the disc back to the world and on again
	Model empty;
	Clear(empty);
	Overview o;
	o.have = true;
	o.edge = 27904.0f;
	View v = MapView(empty, o);
	float wx = 0, wy = 0;
	CHECK(MapPoint(v, b, 450, 300, wx, wy) && Near(wx, 0) && Near(wy, 0));
	CHECK(MapPoint(v, b, 450, 300 - 244, wx, wy) && Near(wx, 0, 1) && Near(wy, 27904.0f, 1)); // the top of the disc is north
	CHECK(MapPoint(v, b, 450 + 244, 300, wx, wy) && Near(wx, 27904.0f, 1) && Near(wy, 0, 1)); // its right is east
	CHECK(!MapPoint(v, b, 450 + 245, 300 + 10, wx, wy));                                        // outside the disc
	CHECK(!MapPoint(v, b, 100, 50, wx, wy));                                                    // the box's corner
	int bad = 0;
	for (int py = b.cy - b.radius; py <= b.cy + b.radius; py += 7)
		for (int px = b.cx - b.radius; px <= b.cx + b.radius; px += 7)
		{
			if (!MapPoint(v, b, (float)px, (float)py, wx, wy))
				continue;
			float qx, qy;
			ToRadar(v, b, wx, wy, qx, qy);
			if (!Near(qx, (float)px, 0.05f) || !Near(qy, (float)py, 0.05f))
				bad++;
		}
	CHECK(bad == 0);
	// a pixel's world size: the edge over the radius
	float ax, ay, bx, by;
	MapPoint(v, b, 450, 300, ax, ay);
	MapPoint(v, b, 451, 300, bx, by);
	CHECK(Near(bx - ax, 27904.0f / 244, 0.5f));
	// with no overview: round the zones' middle; the inverse still holds
	Model m;
	Clear(m);
	m.zones[1].have = true;
	m.zones[1].x = 4000;
	m.zones[1].y = -2000;
	m.zones[1].radius = 1000;
	m.zones[2].have = true;
	m.zones[2].x = -4000;
	m.zones[2].y = 6000;
	m.zones[2].radius = 1000;
	Overview none;
	View v2 = MapView(m, none);
	CHECK(MapPoint(v2, b, 450, 300, wx, wy) && Near(wx, 0, 1) && Near(wy, 2000, 1));
	float zx, zy;
	ToRadar(v2, b, 4000, -2000, zx, zy);
	CHECK(MapPoint(v2, b, zx, zy, wx, wy) && Near(wx, 4000, 1) && Near(wy, -2000, 1));
}

// A canvas that counts its fills and holds them inside the screen.
struct CountCanvas : h9st::Canvas
{
	int fills = 0, outside = 0, W = 1280, H = 720;
	int minX = 1 << 30, minY = 1 << 30, maxX = -1, maxY = -1;
	void Fill(int x, int y, int w, int h, int, int, int, int) override
	{
		fills++;
		if (x < -64 || y < -64 || x + w > W + 64 || y + h > H + 64)
			outside++;
		minX = x < minX ? x : minX;
		minY = y < minY ? y : minY;
		maxX = x + w > maxX ? x + w : maxX;
		maxY = y + h > maxY ? y + h : maxY;
	}
	void Icon(int, int, int, int, int, int, int, int) override {}
	int Width() override { return W; }
	int Height() override { return H; }
};

static void TestDraw()
{
	Fx f;
	Clear(f);
	Bytes m = StrikeMsg(1, 1, 2000, 1000, 0, 592, 60, 7, 30);
	ApplyLance(f, m.b.data(), (int)m.b.size(), 0.0f);
	Bytes bm = BeamMsg(1, 0, 2100, 1000, 0, 6000, 192);
	ApplyLance(f, bm.b.data(), (int)bm.b.size(), 6.0f);
	Bytes p;
	p.Byte(OP_PING).Byte(3).Byte(0).Short(-50000 / 2).Short(0).Short(0);
	ApplyPing(f, p.b.data(), (int)p.b.size(), 6.0f);
	h9st::RadarBox b;
	b.cx = 1100;
	b.cy = 160;
	b.radius = 150;
	h9st::View v;
	v.ox = 0;
	v.oy = 0;
	v.yaw = 90;
	v.range = 4000;
	v.rotate = false;
	CountCanvas cv;
	h9st::Painter pt(cv, h9st::Look());
	DrawOnRadar(pt, f, v, b, 3.0f); // the warning
	CHECK(cv.fills > 50 && cv.outside == 0);
	CHECK(cv.minX >= b.cx - b.radius - 2 && cv.maxX <= b.cx + b.radius + 2 && cv.minY >= b.cy - b.radius - 2 && cv.maxY <= b.cy + b.radius + 2);
	CHECK(pt.clipR == 0); // the painter's clip is given back
	CountCanvas cv2;
	h9st::Painter pt2(cv2, h9st::Look());
	DrawOnRadar(pt2, f, v, b, 6.2f); // a beam's flash, the ping at the rim
	CHECK(cv2.fills > 20);
	// the mark menu in the dot font stays in its box
	LanceState st;
	memset(&st, 0, sizeof(st));
	st.have = true;
	st.flags = F_RESEARCHED | F_READY;
	MarkMenu mm;
	MenuOpen(mm, 300, 300, 0, 0, 0, false, true, st, 0, true, 0, 0, 1280, 720, 200, 24);
	mm.hover = 4;
	CountCanvas cv3;
	h9st::Painter pt3(cv3, h9st::Look());
	DrawMenuDots(pt3, mm, 2);
	CHECK(cv3.fills > 50 && cv3.minX >= mm.x - 1 && cv3.maxX <= mm.x + mm.w + 1 && cv3.minY >= mm.y - 1 && cv3.maxY <= mm.y + mm.H() + 1);
}

int main()
{
	TestMessages();
	TestShapes();
	TestPings();
	TestMenu();
	TestMapTransform();
	TestDraw();
	printf("stfx_test: %d checks, %d failed\n", g_checked, g_failed);
	return g_failed ? 1 : 0;
}
