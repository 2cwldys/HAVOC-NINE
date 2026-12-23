// Checks the commander's top-down view's pure parts with no game (h9_commander_calc.h, h9_commander_draw.h): reading the H9StCmd feed and
// refusing what is malformed, the camera held over the map (its middle in the world's box, its distance, its eye under the box's top), the
// pan along the camera's own axes and at the screen's edges, the zoom's steps, the FOV's tangents as the engine widens them, the ray under a
// pixel and the screen place of a point (each the other's inverse), where a ray meets the ground and where a trace for it starts, a
// footprint's corners, the mark slots, what a click does, and the HUD's layout (no part over another, the buttons found under the cursor,
// the minimap's inverse) on five screen sizes. Given a folder it also draws previews there, with the very Painter the game draws with, over
// pictures of Rustwater rendered from the same cameras (bg-<name>.ppm in that folder: `commander_test --cameras` lists them):
//   cmake --build <dir> --target commander_test --config Release
//   commander_test [<folder for the pictures> <h9_st_markers.spr>]
//   commander_test --cameras
#include "../h9_commander_draw.h"
#include "../h9_stfx_draw.h" // the Lance in hand, its strikes on the minimap, the minimap's mark menu

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

using namespace h9cmd;
using h9st::Painter;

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

// ---- a message, as the plugin writes it ---------------------------------------------------------------------------------------------

struct Msg
{
	std::vector<unsigned char> b;
	Msg& Byte(int v)
	{
		b.push_back((unsigned char)(v & 255));
		return *this;
	}
	Msg& Short(int v)
	{
		b.push_back((unsigned char)(v & 255));
		b.push_back((unsigned char)((v >> 8) & 255));
		return *this;
	}
	Msg& Long(int v) { return Short(v & 0xFFFF).Short((v >> 16) & 0xFFFF); }
	Msg& Str(const char* s)
	{
		for (; *s; s++)
			b.push_back((unsigned char)*s);
		b.push_back(0);
		return *this;
	}
	bool To(Model& m) const { return Apply(m, b.data(), (int)b.size()); }
};

static void CheckFeed()
{
	Model m;
	Clear(m);
	CHECK(Msg().Byte(OP_VIEW).Byte(1).Byte(1).Short(-4224).Short(-21632).Short(576).Byte(VIEW_BUILD).To(m));
	CHECK(m.up && m.side == 1 && m.truck[0] == -4224 && m.truck[1] == -21632 && m.truck[2] == 576 && m.flags == VIEW_BUILD && m.entered == 1);
	// the same again is not a new entry; leaving drops the ghost
	CHECK(Msg().Byte(OP_VIEW).Byte(1).Byte(1).Short(0).Short(0).Short(0).Byte(0xFF).To(m));
	CHECK(m.entered == 1 && m.flags == (VIEW_GOD | VIEW_BUILD));
	CHECK(Msg().Byte(OP_GHOST).Byte(4).Byte(0).Short(100).Short(-200).Short(30).Short(90).Short(64).Short(46).Short(200).Str("Armory").Str("It can stand here.").To(m));
	CHECK(m.ghost.kind == 4 && m.ghost.why == 0 && m.ghost.x == 100 && m.ghost.y == -200 && m.ghost.yaw == 90 && m.ghost.hx == 64 && m.ghost.hy == 46);
	CHECK(m.ghost.cost == 200 && 0 == strcmp(m.ghost.name, "Armory") && 0 == strcmp(m.ghost.reason, "It can stand here."));
	CHECK(Msg().Byte(OP_VIEW).Byte(0).Byte(1).Short(0).Short(0).Short(0).Byte(0).To(m));
	CHECK(!m.up && m.ghost.kind == 0);
	CHECK(Msg().Byte(OP_VIEW).Byte(1).Byte(2).Short(0).Short(0).Short(0).Byte(0).To(m));
	CHECK(m.up && m.side == 2 && m.entered == 2);
	// a side that is not one is none
	CHECK(Msg().Byte(OP_VIEW).Byte(1).Byte(7).Short(0).Short(0).Short(0).Byte(0).To(m));
	CHECK(m.side == 0);

	// the state: a long, and a string cut to the client's size
	std::string longName(200, 'X');
	CHECK(Msg().Byte(OP_STATE).Long(123456).Short(-30).Byte(3).Byte(10).Byte(5).Byte(2).Byte(4).Byte(4).Byte(9).Short(150).Byte(2).Byte(250)
			  .Str("Improved Arms")
			  .To(m));
	CHECK(m.st.have && m.st.credits == 123456 && m.st.income == -30 && m.st.refineries == 3 && m.st.nodes == 10 && m.st.standing == 5);
	CHECK(m.st.frames == 2 && m.st.framesMax == 4 && m.st.zonesHeld == 4 && m.st.zones == 9 && m.st.reserve == 150 && m.st.resItem == 2);
	CHECK(m.st.resPct == 100 && 0 == strcmp(m.st.resName, "Improved Arms"));
	Msg big;
	big.Byte(OP_STATE).Long(1).Short(0).Byte(0).Byte(0).Byte(0).Byte(0).Byte(0).Byte(0).Byte(0).Short(0).Byte(0).Byte(0).Str(longName.c_str());
	CHECK(!big.To(m)); // over the message size: refused, the last state kept
	CHECK(m.st.credits == 123456);
	Msg mid;
	mid.Byte(OP_STATE).Long(7).Short(0).Byte(0).Byte(0).Byte(0).Byte(0).Byte(0).Byte(0).Byte(0).Short(0).Byte(1).Byte(5).Str(std::string(100, 'Y').c_str());
	CHECK(mid.To(m) && m.st.credits == 7 && (int)strlen(m.st.resName) == NAME_LEN - 1);

	// cut short: nothing of it is taken
	const int before = m.bad;
	CHECK(!Msg().Byte(OP_GHOST).Byte(4).Byte(0).Short(100).To(m));
	CHECK(m.bad == before + 1 && m.ghost.kind == 0);
	CHECK(!Msg().Byte(OP_STATE).Long(5).To(m));
	CHECK(m.st.credits == 7);
	// a ghost with no ends to its strings is refused
	Msg open;
	open.Byte(OP_GHOST).Byte(2).Byte(3).Short(0).Short(0).Short(0).Short(0).Short(192).Short(128).Short(350);
	open.b.push_back('B');
	CHECK(!open.To(m) && m.ghost.kind == 0);
	// a ghost gone
	CHECK(Msg().Byte(OP_GHOST).Byte(2).Byte(3).Short(0).Short(0).Short(0).Short(0).Short(192).Short(128).Short(350).Str("Barracks").Str("The ground is too steep.").To(m));
	CHECK(m.ghost.kind == 2 && m.ghost.why == 3);
	CHECK(Msg().Byte(OP_GHOST).Byte(0).Byte(0).Short(0).Short(0).Short(0).Short(0).Short(0).Short(0).Short(0).To(m));
	CHECK(m.ghost.kind == 0);
	// unknown op, empty, too long
	CHECK(!Msg().Byte(9).To(m));
	CHECK(!Apply(m, nullptr, 0));
	std::vector<unsigned char> huge(MAX_MSG + 1, 1);
	CHECK(!Apply(m, huge.data(), (int)huge.size()));
	// unprintable characters are left out of a name
	CHECK(Msg().Byte(OP_GHOST).Byte(5).Byte(0).Short(0).Short(0).Short(0).Short(0).Short(1).Short(1).Short(1).Str("A\x01\x7f" "B").Str("").To(m));
	CHECK(0 == strcmp(m.ghost.name, "AB"));
}

static Box RustBox()
{
	Box b = {{-30720, -30720, -1024}, {30720, 30720, 10240}};
	return b;
}

static void CheckCamera()
{
	const Box b = RustBox();
	Camera c = {0, 0, 0, 5000, 60, 90};
	Clamp(c, b);
	CHECK(c.x == 0 && c.y == 0 && c.dist == 5000);
	// held inside the box less the margin
	c.x = 99999;
	c.y = -99999;
	Clamp(c, b);
	CHECK(Near(c.x, 30720 - BOX_MARGIN) && Near(c.y, -30720 + BOX_MARGIN));
	// a box smaller than the margins: its middle
	Box small = {{100, 100, 0}, {300, 300, 4000}};
	c.x = 5;
	c.y = 5;
	Clamp(c, small);
	CHECK(c.x == 200 && c.y == 200);
	// the distance between its ends; the pitch too
	c = {0, 0, 0, 10, 10, 90};
	Clamp(c, b);
	CHECK(c.dist == DIST_MIN && c.pitch == PITCH_MIN);
	c.dist = 1e6f;
	c.pitch = 120;
	Clamp(c, b);
	CHECK(c.pitch == PITCH_MAX && c.dist <= DIST_MAX);
	// the eye under the box's top: straight down from z 0 under a top of 10240, at most 10192 up
	c = {0, 0, 0, 14000, 90, 90};
	Clamp(c, b);
	CHECK(Near(Eye(c).z, 10240 - CEILING_GAP, 0.5f));
	// a ceiling lower than the least distance allows: the least distance still
	Box low = {{-4000, -4000, 0}, {4000, 4000, 600}};
	c = {0, 0, 0, 5000, 60, 90};
	Clamp(c, low);
	CHECK(c.dist == DIST_MIN);
	// the cvars
	CHECK(Pitch(0) == PITCH_DEFAULT && Pitch(10) == PITCH_MIN && Pitch(200) == PITCH_MAX && Pitch(75) == 75);
	CHECK(Dist(0) == DIST_DEFAULT && Dist(100) == DIST_MIN && Dist(1e9f) == DIST_MAX);
	CHECK(SideYaw(1) == 90 && SideYaw(2) == 270 && SideYaw(0) == 90);

	// the eye: behind the middle, along the view
	c = {1000, 2000, 300, 4000, 60, 90};
	V3 e = Eye(c);
	CHECK(Near(e.x, 1000, 0.5f) && Near(e.y, 2000 - 4000 * cosf(60 * 3.14159265f / 180), 0.5f) && Near(e.z, 300 + 4000 * sinf(60 * 3.14159265f / 180), 0.5f));
	// straight down: right over it
	c.pitch = 90;
	e = Eye(c);
	CHECK(Near(e.x, 1000, 0.5f) && Near(e.y, 2000, 0.5f) && Near(e.z, 4300, 0.5f));

	// the pan: ahead is the camera's yaw across the ground, right its right
	c = {0, 0, 0, 1000, 60, 90};
	Pan(c, 0, 1, 1.0f, false);
	CHECK(Near(c.x, 0, 0.5f) && Near(c.y, 1000 * PAN_RATE, 0.5f));
	c = {0, 0, 0, 1000, 60, 90};
	Pan(c, 1, 0, 1.0f, false);
	CHECK(Near(c.x, 1000 * PAN_RATE, 0.5f) && Near(c.y, 0, 0.5f));
	c = {0, 0, 0, 1000, 60, 270}; // the Insurgents look south: their right is west
	Pan(c, 1, 0, 1.0f, false);
	CHECK(Near(c.x, -1000 * PAN_RATE, 0.5f));
	Pan(c, 0, 1, 0.5f, true);
	CHECK(Near(c.y, -500 * PAN_RATE * PAN_FAST, 0.5f));
	// it goes as far as the camera sees: twice the distance, twice the step
	Camera far = {0, 0, 0, 2000, 60, 0};
	Pan(far, 0, 1, 1.0f, false);
	CHECK(Near(far.x, 2000 * PAN_RATE, 0.5f));

	// the zoom
	c = {0, 0, 0, 5000, 60, 90};
	Zoom(c, 1);
	CHECK(Near(c.dist, 4000, 0.5f));
	Zoom(c, -2);
	CHECK(Near(c.dist, 6250, 0.5f));
	Zoom(c, -100);
	CHECK(c.dist == DIST_MAX);
	Zoom(c, 100);
	CHECK(c.dist == DIST_MIN);

	// the edges
	float r, a;
	EdgePan(3, 400, 1280, 720, EDGE_PX, r, a);
	CHECK(r == -1 && a == 0);
	EdgePan(1279, 0, 1280, 720, EDGE_PX, r, a);
	CHECK(r == 1 && a == 1);
	EdgePan(640, 715, 1280, 720, EDGE_PX, r, a);
	CHECK(r == 0 && a == -1);
	EdgePan(640, 360, 1280, 720, EDGE_PX, r, a);
	CHECK(r == 0 && a == 0);
	EdgePan(0, 0, 1280, 720, 0, r, a); // cl_h9_st_cam_edge 0
	CHECK(r == 0 && a == 0);

	// the ground's height followed
	CHECK(FollowGround(0, 500, 0.1f, false) == 500);
	const float z = FollowGround(0, 500, 0.1f, true);
	CHECK(z > 0 && z < 500 && Near(z, 500 * 0.1f * GROUND_RATE, 0.5f));
	CHECK(FollowGround(0, 500, 10.0f, true) == 500);
}

static void CheckPicture()
{
	// 4:3 at 90: both tangents those of 45 and 36.87 degrees; 16:9 is wider, its height's the same; 5:4 keeps the width's
	float tx, ty;
	FovTangents(90, 1024, 768, tx, ty);
	CHECK(Near(tx, 1.0f, 0.001f) && Near(ty, 0.75f, 0.001f));
	FovTangents(90, 1920, 1080, tx, ty);
	CHECK(Near(ty, 0.75f, 0.001f) && Near(tx, 0.75f * 16 / 9, 0.001f));
	FovTangents(90, 1280, 1024, tx, ty);
	CHECK(Near(tx, 1.0f, 0.001f) && Near(ty, 0.8f, 0.001f));
	FovTangents(0, 1280, 720, tx, ty); // held to sane angles
	CHECK(tx > 0 && ty > 0);
	CHECK(TangentsFromScreen(0.5f, 1.0f / 0.75f, tx, ty) && Near(tx, 2.0f) && Near(ty, 0.75f));
	CHECK(!TangentsFromScreen(0.0f, 1.0f, tx, ty) && !TangentsFromScreen(1.0f, 99.0f, tx, ty));

	// the ray and the projection: each the other's inverse, on every screen size and angle
	const int sizes[][2] = {{640, 480}, {1280, 720}, {1280, 1024}, {1920, 1080}, {2560, 1080}};
	const float pitches[] = {35, 60, 75, 90};
	int roundTrips = 0;
	for (auto& s : sizes)
		for (float p : pitches)
			for (float yaw = 0; yaw < 360; yaw += 45)
			{
				Camera c = {-4224, -21632, 576, 4000, p, yaw};
				FovTangents(90, s[0], s[1], tx, ty);
				for (int k = 0; k < 9; k++)
				{
					const float mx = s[0] * (0.1f + 0.4f * (k % 3)), my = s[1] * (0.1f + 0.4f * (k / 3));
					const V3 d = ScreenRay(c, tx, ty, s[0], s[1], mx, my);
					V3 at;
					if (!RayToZ(Eye(c), d, 576, at))
						continue;
					float sx, sy;
					CHECK(Project(c, tx, ty, s[0], s[1], at, sx, sy));
					CHECK(Near(sx, mx, 0.05f) && Near(sy, my, 0.05f));
					roundTrips++;
				}
				// the middle of the screen looks at the camera's middle
				const V3 d = ScreenRay(c, tx, ty, s[0], s[1], s[0] * 0.5f, s[1] * 0.5f);
				V3 at;
				CHECK(RayToZ(Eye(c), d, 576, at) && Near(at.x, c.x, 0.5f) && Near(at.y, c.y, 0.5f));
			}
	CHECK(roundTrips > 1000);
	// a point behind the eye has no place
	Camera c = {0, 0, 0, 4000, 60, 90};
	float sx, sy;
	CHECK(!Project(c, 1, 0.75f, 1024, 768, V3{0, -50000, 0}, sx, sy));
	// a ray running level or up meets no ground
	V3 at;
	CHECK(!RayToZ(V3{0, 0, 100}, V3{1, 0, 0}, 0, at));
	CHECK(!RayToZ(V3{0, 0, 100}, V3{1, 0, 0.5f}, 0, at));
	CHECK(RayToZ(V3{0, 0, 100}, V3{1, 0, -1}, 0, at) && Near(at.x, 100) && Near(at.z, 0));

	// the trace's start: the eye inside the box, else where the ray comes under its top
	const Box b = RustBox();
	V3 st;
	CHECK(TraceStart(V3{0, 0, 5000}, V3{0, 1, -1}, b, st) && st.z == 5000);
	CHECK(TraceStart(V3{0, 0, 20000}, V3{0, 1, -1}, b, st) && Near(st.z, 10232) && Near(st.y, 20000 - 10232, 0.5f));
	CHECK(!TraceStart(V3{0, 0, 20000}, V3{0, 1, 0.2f}, b, st));
	const V3 end = TraceEnd(V3{0, 0, 0}, V3{0, 3, -4}, 100);
	CHECK(Near(end.y, 60) && Near(end.z, -80));

	// a footprint's corners, as st_build turns them: yaw 0, then 90
	float q[4][2];
	Corners(100, 200, 0, 64, 46, q);
	CHECK(Near(q[0][0], 164) && Near(q[0][1], 246) && Near(q[2][0], 36) && Near(q[2][1], 154));
	Corners(0, 0, 90, 64, 46, q);
	CHECK(Near(q[0][0], -46, 0.01f) && Near(q[0][1], 64, 0.01f));
	// the camera's patch of ground: four corners round the middle, the far ones farther apart (it is angled)
	c = {0, 0, 0, 4000, 60, 90};
	FovTangents(90, 1280, 720, tx, ty);
	float g[4][2];
	GroundQuad(c, tx, ty, 1280, 720, 0, g);
	CHECK(g[0][1] > 0 && g[2][1] < 0 && (g[1][0] - g[0][0]) > (g[2][0] - g[3][0]));
	// straight down it is a rectangle round the middle
	c.pitch = 90;
	GroundQuad(c, tx, ty, 1280, 720, 0, g);
	CHECK(Near(g[0][0], -g[1][0], 1) && Near(g[0][1], -g[3][1], 1) && Near(g[1][0], 4000 * tx, 1));
}

static void CheckMarks()
{
	int kinds[MARK_SLOTS] = {0}, order[MARK_SLOTS] = {0};
	// the first empty slot, one after another
	for (int i = 0; i < MARK_SLOTS; i++)
	{
		const int s = MarkSlot(kinds, order, MARK_SLOTS, h9st::MARK_ATTACK, -1);
		CHECK(s == i);
		kinds[s] = h9st::MARK_ATTACK;
		order[s] = 10 + i;
	}
	// full: the oldest
	order[5] = 3;
	CHECK(MarkSlot(kinds, order, MARK_SLOTS, h9st::MARK_MOVE, -1) == 5);
	// one of its kind near it: that one moves
	CHECK(MarkSlot(kinds, order, MARK_SLOTS, h9st::MARK_ATTACK, 2) == 2);
	// near but of another kind: not merged
	kinds[6] = h9st::MARK_DEFEND;
	CHECK(MarkSlot(kinds, order, MARK_SLOTS, h9st::MARK_ATTACK, 6) == 5);
	// an empty slot wins over the oldest
	kinds[3] = 0;
	CHECK(MarkSlot(kinds, order, MARK_SLOTS, h9st::MARK_RALLY, -1) == 3);
	CHECK(MarkSlot(kinds, order, 0, 1, -1) == -1 && MarkSlot(kinds, order, MARK_SLOTS, 0, -1) == -1);
	CHECK(MarkSlot(kinds, order, MARK_SLOTS, h9st::MARK_ATTACK, 99) == 3); // a slot out of range is not trusted

	// the nearest mark and building of the feed
	h9st::Model m;
	h9st::Clear(m);
	m.nMarks = 3;
	m.marks[0] = {1, h9st::MARK_ATTACK, 0, 0, 0};
	m.marks[1] = {2, h9st::MARK_ORDER, 100, 0, 0};
	m.marks[2] = {3, h9st::MARK_DEFEND, 300, 0, 0};
	CHECK(NearestMark(m, 90, 0, 400) == 0);   // the order is not his to take
	CHECK(NearestMark(m, 250, 0, 400) == 2);
	CHECK(NearestMark(m, 5000, 0, 400) == -1);
	m.nBuildings = 2;
	m.buildings[0] = {1, 1, 1, 1, 1000, 1000};
	m.buildings[1] = {2, 2, 2, 1, -1000, 1000};
	CHECK(NearestBuilding(m, 900, 1000, 300) == 0 && NearestBuilding(m, 0, 0, 300) == -1);
	CHECK(0 == strcmp(BuildingName(1), "BARRACKS") && 0 == strcmp(BuildingName(99), "BUILDING"));
	CHECK(0 == strcmp(MarkName(h9st::MARK_RALLY), "RALLY"));
	// the feed's marks: rally is read as rally now; a kind past it as a move mark
	h9st::Model f;
	h9st::Clear(f);
	const unsigned char hello[] = {h9st::OP_HELLO, h9st::VERSION, 7, 1, 5};
	CHECK(h9st::Apply(f, hello, sizeof(hello), 0));
	const unsigned char marks[] = {h9st::OP_MARKS, 2, 1, h9st::MARK_RALLY, 0, 0, 0, 0, 0, 0, 2, 9, 0, 0, 0, 0, 0, 0};
	CHECK(h9st::Apply(f, marks, sizeof(marks), 0) && f.nMarks == 2 && f.marks[0].kind == h9st::MARK_RALLY && f.marks[1].kind == h9st::MARK_MOVE);
	// every kind has its own colour
	CHECK(h9st::MarkColour(h9st::MARK_ATTACK).r > 200 && h9st::MarkColour(h9st::MARK_MOVE).g > 200 && h9st::MarkColour(h9st::MARK_DEFEND).b > 200);
}

static void CheckUnits()
{
	Units u;
	Clear(u);
	// a set in two parts: taken whole when the last comes
	Msg a;
	a.Byte(UNITS_OP).Byte(1).Byte(3).Byte(2);
	a.Short(5).Byte(AI_BOT | 4 | (3 << 3)).Byte(ORDER_MOVE).Short(-7000).Short(-10500);
	a.Short(300).Byte(AI_SOLDIER).Byte(0).Short(-7100).Short(-10400);
	CHECK(ApplyUnits(u, a.b.data(), (int)a.b.size()) && u.n == 0 && u.building);
	Msg b;
	b.Byte(UNITS_OP).Byte(2).Byte(3).Byte(1).Short(301).Byte(AI_SOLDIER | 4).Byte(5).Short(-7200).Short(-10300);
	CHECK(ApplyUnits(u, b.b.data(), (int)b.b.size()) && u.n == 3 && u.group == 3 && !u.building);
	CHECK(u.units[0].ent == 5 && u.units[0].kind == AI_BOT && u.units[0].selected && u.units[0].group == 3 && u.units[0].order == ORDER_MOVE);
	CHECK(u.units[0].x == -7000 && u.units[0].y == -10500);
	CHECK(u.units[1].ent == 300 && !u.units[1].selected && u.units[1].group == 0 && u.units[2].selected);
	CHECK(SelectedCount(u) == 2);
	// a part whose first was lost: refused, the set kept
	CHECK(!ApplyUnits(u, b.b.data(), (int)b.b.size()) && u.n == 3);
	// one part, first and last: an empty set clears it
	Msg none;
	none.Byte(UNITS_OP).Byte(3).Byte(0).Byte(0);
	CHECK(ApplyUnits(u, none.b.data(), (int)none.b.size()) && u.n == 0 && SelectedCount(u) == 0);
	// cut short, another op, too long
	Msg cut;
	cut.Byte(UNITS_OP).Byte(3).Byte(0).Byte(2).Short(5).Byte(1);
	CHECK(!ApplyUnits(u, cut.b.data(), (int)cut.b.size()) && u.n == 0);
	Msg other;
	other.Byte(2).Byte(3).Byte(0).Byte(0);
	CHECK(!ApplyUnits(u, other.b.data(), (int)other.b.size()));
	std::vector<unsigned char> huge(MAX_MSG + 1, 1);
	CHECK(!ApplyUnits(u, huge.data(), (int)huge.size()));
	// a group number out of range is held to 0-9
	Msg big;
	big.Byte(UNITS_OP).Byte(3).Byte(77).Byte(1).Short(9).Byte(0xFF).Byte(1).Short(0).Short(0);
	CHECK(ApplyUnits(u, big.b.data(), (int)big.b.size()) && u.group == 9 && u.units[0].group == 9 && u.units[0].kind == 3);
}

static void CheckClicks()
{
	CHECK(LeftClick(TOOL_MARK, true) == CLICK_MARK);
	CHECK(LeftClick(TOOL_RAZE, false) == CLICK_RAZE);
	CHECK(LeftClick(TOOL_NONE, true) == CLICK_PLACE);
	CHECK(LeftClick(TOOL_NONE, false) == CLICK_SELECT);
	CHECK(RightClick(TOOL_MARK, true, true, true) == RCLICK_DROP_TOOL);
	CHECK(RightClick(TOOL_NONE, true, true, true) == RCLICK_CANCEL_GHOST);
	CHECK(RightClick(TOOL_NONE, false, true, true) == RCLICK_ORDER);
	CHECK(RightClick(TOOL_NONE, false, false, true) == RCLICK_UNMARK);
	CHECK(RightClick(TOOL_NONE, false, false, false) == RCLICK_DESELECT);
	CHECK(SelMode(false, false) == 0 && SelMode(true, false) == 1 && SelMode(false, true) == 2 && SelMode(true, true) == 2);
	CHECK(OrderFor(true, true) == ORDER_ATTACK && OrderFor(false, true) == ORDER_ATTACKMOVE && OrderFor(false, false) == ORDER_MOVE);
	CHECK(strcmp(OrderQueue(true), "+") == 0 && OrderQueue(false)[0] == 0); // Shift + right click queues the order (item 300)
	CHECK(!IsDrag(100, 100, 104, 95) && IsDrag(100, 100, 110, 100) && IsDrag(100, 100, 100, 90));
	const float quad[4][2] = {{-100, 300}, {500, 300}, {200, -50}, {0, -50}};
	float x0, y0, x1, y1;
	GroundRect(quad, x0, y0, x1, y1);
	CHECK(x0 == -100 && x1 == 500 && y0 == -50 && y1 == 300);
	CHECK(ButtonMark(BTN_ATTACK) == h9st::MARK_ATTACK && ButtonMark(BTN_RALLY) == h9st::MARK_RALLY && ButtonMark(BTN_BUILD) == 0);
	CHECK(Unit(1e9f) == 32767 && Unit(-1e9f) == -32767 && Unit(12.6f) == 13);
}

// ---- canvases -----------------------------------------------------------------------------------------------------------------------

struct Bounds : h9st::Canvas
{
	int w, h, x0 = 1 << 30, y0 = 1 << 30, x1 = -(1 << 30), y1 = -(1 << 30), fills = 0;
	Bounds(int W, int H) : w(W), h(H) {}
	void Fill(int x, int y, int fw, int fh, int, int, int, int) override
	{
		fills++;
		x0 = x < x0 ? x : x0;
		y0 = y < y0 ? y : y0;
		x1 = x + fw > x1 ? x + fw : x1;
		y1 = y + fh > y1 ? y + fh : y1;
	}
	void Icon(int, int, int, int, int, int, int, int) override {}
	int Width() override { return w; }
	int Height() override { return h; }
};

static bool Overlap(const Rect& a, const Rect& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

static void CheckLayout()
{
	const int sizes[][2] = {{640, 480}, {1024, 768}, {1280, 720}, {1920, 1080}, {2560, 1440}};
	for (auto& s : sizes)
	{
		const int W = s[0], H = s[1];
		const Layout l = Lay(W, H);
		const Rect screen = {0, 0, W, H};
		// everything on the screen, nothing over anything else
		CHECK(l.top.x >= 0 && l.top.w == W && l.top.h < H / 8);
		CHECK(l.miniBox.x >= 0 && l.miniBox.y + l.miniBox.h <= H && l.miniBox.y > l.top.h);
		CHECK(l.info.x + l.info.w <= W && l.info.y + l.info.h <= H && l.info.y > l.top.h);
		CHECK(!Overlap(l.miniBox, l.info) && !Overlap(l.miniBox, l.bar) && !Overlap(l.bar, l.info));
		for (int b = 0; b < BTN_COUNT; b++)
		{
			CHECK(Overlap(l.buttons[b], screen) && l.buttons[b].x >= l.bar.x && l.buttons[b].x + l.buttons[b].w <= l.bar.x + l.bar.w + 1);
			CHECK(!Overlap(l.buttons[b], l.miniBox) && !Overlap(l.buttons[b], l.info));
			for (int c = b + 1; c < BTN_COUNT; c++)
				CHECK(!Overlap(l.buttons[b], l.buttons[c]));
			// found under the cursor, and the cursor there is on the HUD
			const int mx = l.buttons[b].x + l.buttons[b].w / 2, my = l.buttons[b].y + l.buttons[b].h / 2;
			CHECK(ButtonAt(l, mx, my) == b && OnHud(l, mx, my));
		}
		CHECK(ButtonAt(l, W / 2, H / 2) == -1 && !OnHud(l, W / 2, H / 2));
		CHECK(OnHud(l, l.mini.cx, l.mini.cy) && OnHud(l, W / 2, 2));
		// the middle of the screen is free of the HUD by a good margin
		CHECK(!OnHud(l, W / 2, H / 3) && !OnHud(l, W / 3, H * 2 / 3));

		// the HUD drawn: inside the screen
		Bounds bd(W, H);
		Painter pt(bd, h9st::Look());
		Hud hud(pt, l);
		Model m;
		Clear(m);
		m.up = true;
		m.side = 1;
		m.st.have = true;
		m.st.credits = 2450;
		m.st.framesMax = 4;
		h9st::Model radar;
		h9st::Clear(radar);
		hud.Top(m, radar);
		hud.Buttons(2, BTN_ATTACK, true);
		Units none;
		Clear(none);
		InfoRows rows = InfoFor(m, radar, none, TOOL_NONE, 0, -1, pt.look.text, pt.look.det);
		hud.Info(rows.ptrs, rows.colours, rows.n);
		CHECK(bd.x0 >= 0 && bd.y0 >= 0 && bd.x1 <= W && bd.y1 <= H && bd.fills > 100);
		if (!(bd.x0 >= 0 && bd.y0 >= 0 && bd.x1 <= W && bd.y1 <= H))
			printf("  %dx%d: drawn %d %d to %d %d\n", W, H, bd.x0, bd.y0, bd.x1, bd.y1);
	}
	// the minimap's inverse
	h9st::Model m;
	h9st::Clear(m);
	m.zones[1] = {true, 'A', -4224, -21632, 576, 2304};
	m.zones[2] = {true, 'I', 4224, 21632, 576, 2304};
	const Box b = RustBox();
	const h9st::View v = MiniView(m, b, nullptr);
	CHECK(v.minimap && !v.rotate && v.ox == 0 && v.oy == 0);
	const float farZone = sqrtf(4224.0f * 4224 + 21632.0f * 21632);
	CHECK(v.range > farZone && v.range < 30720 * 1.42f);
	const Layout l = Lay(1280, 720);
	float px, py, wx, wy;
	CHECK(h9st::ToRadar(v, l.mini, 4224, 21632, px, py));
	MiniToWorld(v, l.mini, px, py, wx, wy);
	CHECK(Near(wx, 4224, 1) && Near(wy, 21632, 1));
	CHECK(py < l.mini.cy); // north up: the Insurgents' base above the middle
	// with nothing in the feed: the box's half
	h9st::Model none;
	h9st::Clear(none);
	CHECK(Near(MiniView(none, b, nullptr).range, 30720, 1));
	// the info box's words: the ghost's verdict first, then the tool, then the selection
	Model cm;
	Clear(cm);
	cm.ghost.kind = 2;
	cm.ghost.why = 3;
	snprintf(cm.ghost.name, sizeof(cm.ghost.name), "Barracks");
	snprintf(cm.ghost.reason, sizeof(cm.ghost.reason), "The ground is too steep.");
	Units nu;
	Clear(nu);
	InfoRows r = InfoFor(cm, m, nu, TOOL_MARK, 1, -1, h9st::SELF, h9st::NEUTRAL);
	CHECK(r.n >= 3 && 0 == strcmp(r.rows[0], "PLACE: BARRACKS") && 0 == strcmp(r.rows[2], "THE GROUND IS TOO STEEP.") && r.colours[2].r == BAD_RED.r);
	cm.ghost.kind = 0;
	r = InfoFor(cm, m, nu, TOOL_MARK, h9st::MARK_DEFEND, -1, h9st::SELF, h9st::NEUTRAL);
	CHECK(0 == strcmp(r.rows[0], "DEFEND MARK"));
	nu.n = 2;
	nu.units[0].selected = nu.units[1].selected = true;
	nu.units[0].kind = AI_BOT;
	r = InfoFor(cm, m, nu, TOOL_NONE, 0, -1, h9st::SELF, h9st::NEUTRAL);
	CHECK(0 == strcmp(r.rows[0], "2 UNITS SELECTED") && 0 == strcmp(r.rows[1], "1 BOTS, 1 SOLDIERS"));
}

// ---- the previews ---------------------------------------------------------------------------------------------------------------------

struct Sprite
{
	int w = 0, h = 0;
	std::vector<std::vector<unsigned char>> frames;
	unsigned char pal[256][3];
	bool Load(const char* path)
	{
		FILE* f = fopen(path, "rb");
		if (!f)
			return false;
		std::vector<unsigned char> d;
		unsigned char buf[4096];
		size_t n;
		while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
			d.insert(d.end(), buf, buf + n);
		fclose(f);
		auto i32 = [&](size_t at) { return (int)(d[at] | (d[at + 1] << 8) | (d[at + 2] << 16) | (d[at + 3] << 24)); };
		if (d.size() < 40 || memcmp(d.data(), "IDSP", 4) != 0)
			return false;
		const int count = i32(28);
		size_t at = 40;
		const int colours = d[at] | (d[at + 1] << 8);
		at += 2;
		memcpy(pal, &d[at], (size_t)colours * 3);
		at += (size_t)colours * 3;
		for (int k = 0; k < count; k++)
		{
			at += 4 + 8;
			w = i32(at);
			h = i32(at + 4);
			at += 8;
			if (at + (size_t)w * h > d.size())
				return false;
			frames.emplace_back(d.begin() + at, d.begin() + at + (size_t)w * h);
			at += (size_t)w * h;
		}
		return !frames.empty();
	}
};

struct Picture : h9st::Canvas
{
	int w, h;
	std::vector<unsigned char> rgb;
	const Sprite* spr;
	Picture(int W, int H, const Sprite* s) : w(W), h(H), rgb((size_t)W * H * 3), spr(s) {}
	unsigned char* At(int x, int y) { return &rgb[((size_t)y * w + x) * 3]; }
	void Fill(int x, int y, int fw, int fh, int r, int g, int b, int a) override
	{
		for (int yy = y < 0 ? 0 : y; yy < y + fh && yy < h; yy++)
			for (int xx = x < 0 ? 0 : x; xx < x + fw && xx < w; xx++)
			{
				unsigned char* p = At(xx, yy);
				p[0] = (unsigned char)((p[0] * (255 - a) + r * a) / 255);
				p[1] = (unsigned char)((p[1] * (255 - a) + g * a) / 255);
				p[2] = (unsigned char)((p[2] * (255 - a) + b * a) / 255);
			}
	}
	void Add(int x, int y, float r, float g, float b)
	{
		if (x < 0 || y < 0 || x >= w || y >= h)
			return;
		unsigned char* p = At(x, y);
		const float add[3] = {r, g, b};
		for (int k = 0; k < 3; k++)
		{
			const float v = p[k] + add[k];
			p[k] = (unsigned char)(v > 255 ? 255 : v);
		}
	}
	void Icon(int frame, int cx, int cy, int side, int r, int g, int b, int a) override
	{
		if (!spr || frame < 0 || frame >= (int)spr->frames.size() || side <= 0)
			return;
		const std::vector<unsigned char>& f = spr->frames[frame];
		for (int y = 0; y < side; y++)
			for (int x = 0; x < side; x++)
			{
				const int sx = (int)((x + 0.5f) / side * spr->w), sy = (int)((y + 0.5f) / side * spr->h);
				if (sx >= spr->w || sy >= spr->h)
					continue;
				const float lum = spr->pal[f[sy * spr->w + sx]][0] / 255.0f * a / 255.0f;
				Add(cx - side / 2 + x, cy - side / 2 + y, r * lum, g * lum, b * lum);
			}
	}
	int Width() override { return w; }
	int Height() override { return h; }
	// A picture of the map rendered from the same camera (P6 PPM of the same size): false when there is none.
	bool Background(const std::string& path)
	{
		FILE* f = fopen(path.c_str(), "rb");
		if (!f)
			return false;
		int W = 0, H = 0, most = 0;
		const bool ok = fscanf(f, "P6 %d %d %d", &W, &H, &most) == 3 && W == w && H == h && most == 255 && fgetc(f) != EOF &&
						fread(rgb.data(), 1, rgb.size(), f) == rgb.size();
		fclose(f);
		return ok;
	}
	// with no picture: a dusty ground with a grid every 1000 units under the camera
	void Ground(const Camera& c, float tx, float ty)
	{
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				V3 at;
				unsigned char* p = At(x, y);
				if (!RayToZ(Eye(c), ScreenRay(c, tx, ty, w, h, (float)x, (float)y), c.z, at))
				{
					p[0] = 120, p[1] = 130, p[2] = 145;
					continue;
				}
				const bool line = fmodf(fabsf(at.x), 1000.0f) < 20.0f || fmodf(fabsf(at.y), 1000.0f) < 20.0f;
				p[0] = (unsigned char)(line ? 92 : 108);
				p[1] = (unsigned char)(line ? 80 : 94);
				p[2] = (unsigned char)(line ? 70 : 78);
			}
	}
};

static unsigned int Crc(const unsigned char* data, size_t n, unsigned int crc)
{
	static unsigned int table[256];
	static bool made = false;
	if (!made)
	{
		for (unsigned int i = 0; i < 256; i++)
		{
			unsigned int c = i;
			for (int k = 0; k < 8; k++)
				c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			table[i] = c;
		}
		made = true;
	}
	crc = ~crc;
	for (size_t i = 0; i < n; i++)
		crc = table[(crc ^ data[i]) & 255] ^ (crc >> 8);
	return ~crc;
}

static void Put32(std::vector<unsigned char>& out, unsigned int v)
{
	for (int s = 24; s >= 0; s -= 8)
		out.push_back((unsigned char)(v >> s));
}

static void Chunk(std::vector<unsigned char>& out, const char* type, const std::vector<unsigned char>& data)
{
	Put32(out, (unsigned int)data.size());
	std::vector<unsigned char> body(type, type + 4);
	body.insert(body.end(), data.begin(), data.end());
	out.insert(out.end(), body.begin(), body.end());
	Put32(out, Crc(body.data(), body.size(), 0));
}

static bool WritePng(const std::string& path, const Picture& pic)
{
	std::vector<unsigned char> raw;
	for (int y = 0; y < pic.h; y++)
	{
		raw.push_back(0);
		raw.insert(raw.end(), pic.rgb.begin() + (size_t)y * pic.w * 3, pic.rgb.begin() + (size_t)(y + 1) * pic.w * 3);
	}
	std::vector<unsigned char> z = {0x78, 0x01};
	unsigned int a = 1, b = 0;
	for (size_t at = 0; at < raw.size();)
	{
		const size_t n = raw.size() - at < 65535 ? raw.size() - at : 65535;
		z.push_back(at + n >= raw.size() ? 1 : 0);
		z.push_back((unsigned char)(n & 255));
		z.push_back((unsigned char)(n >> 8));
		z.push_back((unsigned char)(~n & 255));
		z.push_back((unsigned char)((~n >> 8) & 255));
		for (size_t i = 0; i < n; i++)
		{
			a = (a + raw[at + i]) % 65521;
			b = (b + a) % 65521;
			z.push_back(raw[at + i]);
		}
		at += n;
	}
	Put32(z, (b << 16) | a);
	std::vector<unsigned char> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
	std::vector<unsigned char> ihdr;
	Put32(ihdr, (unsigned int)pic.w);
	Put32(ihdr, (unsigned int)pic.h);
	ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
	Chunk(png, "IHDR", ihdr);
	Chunk(png, "IDAT", z);
	Chunk(png, "IEND", {});
	FILE* f = fopen(path.c_str(), "wb");
	if (!f)
		return false;
	fwrite(png.data(), 1, png.size(), f);
	fclose(f);
	return true;
}

// Rustwater as the feed would give it (export-map\h9_st_rustwater\plan.mjs): its nine zones and ten nodes, a match some minutes in.
static void Rustwater(h9st::Model& m)
{
	h9st::Clear(m);
	m.on = true;
	m.flags = 7;
	m.side = 1;
	struct Z
	{
		char l;
		float x, y, z, r;
		int owner, taker, prog, def;
	};
	const Z zones[] = {{'A', -4224, -21632, 576, 2304, 1, 0, -1, 0}, {'B', -11727, 545, -64, 1408, 0, 1, 40, 0}, {'C', -18818, 6273, 288, 1408, 0, 0, -1, 3},
		{'D', -7364, -10909, -12, 1408, 1, 0, -1, 0}, {'E', 0, 0, -192, 1920, 0, 0, -1, 5}, {'F', 7364, 10909, -12, 1408, 2, 0, -1, 0},
		{'G', 18818, -6273, 288, 1408, 0, 0, -1, 2}, {'H', 11727, -545, -64, 1408, 0, 2, 25, 0}, {'I', 4224, 21632, 576, 2304, 2, 0, -1, 0}};
	int i = 1;
	for (const Z& z : zones)
	{
		h9st::Zone& Z = m.zones[i++];
		Z.have = true;
		Z.letter = z.l;
		Z.x = z.x, Z.y = z.y, Z.z = z.z, Z.radius = z.r;
		Z.owner = z.owner, Z.taker = z.taker, Z.progress = z.prog;
		Z.defended = z.def > 0, Z.defenders = z.def;
	}
	const float nodes[][4] = {{-5388, -20576, 576, 1}, {-10955, 436, -96, 0}, {-19443, 6551, 350, 0}, {-7891, -11417, 32, 1}, {637, -945, -128, 0},
		{-637, 945, -128, 0}, {7891, 11417, 32, 2}, {19443, -6551, 350, 0}, {10955, -436, -96, 0}, {5388, 20576, 576, 2}};
	i = 1;
	for (auto& n : nodes)
	{
		h9st::Node& N = m.nodes[i++];
		N.have = true;
		N.x = n[0], N.y = n[1], N.z = n[2];
		N.owner = (int)n[3];
		N.state = i == 5 ? h9st::NODE_FRAME : h9st::NODE_STANDING;
	}
	// the MSR base: the free barracks, a refinery on the home node, an armory going up; a refinery at D; the enemy's barracks seen
	const h9st::Building bs[] = {{1, 1, 1, h9st::BLD_STANDING, -3200, -21760}, {2, 2, 1, h9st::BLD_STANDING, -5388, -20576},
		{3, 3, 1, h9st::BLD_STANDING | h9st::BLD_FRAME, -4700, -22700}, {4, 2, 1, h9st::BLD_STANDING, -7891, -11417},
		{5, 9, 1, h9st::BLD_STANDING, -6900, -12100}, {6, 1, 2, h9st::BLD_STANDING | h9st::BLD_SEEN, 3200, 21760}};
	for (const h9st::Building& b : bs)
		m.buildings[m.nBuildings++] = b;
	// the side's truck and players, a few spotted enemies
	const h9st::Unit us[] = {{0, h9st::UNIT_TRUCK, 1, 0, -4224, -21632, 90}, {3, h9st::UNIT_COMMANDER, 1, 0, -4300, -21500, 90},
		{4, h9st::UNIT_MATE, 1, 0, -7200, -10500, 60}, {5, h9st::UNIT_MATE, 1, 0, -7600, -10200, 80}, {6, h9st::UNIT_MATE, 1, 0, -10900, -1200, 100},
		{7, h9st::UNIT_MATE, 1, 0, -11400, -800, 95}, {9, h9st::UNIT_ENEMY, 2, 1, -900, 1500, 270}, {10, h9st::UNIT_ENEMY, 2, 3, 600, 2100, 250}};
	for (const h9st::Unit& u : us)
		m.units[m.nUnits++] = u;
	m.unitsAt = 100.0f;
	// the commander's marks: attack Furnace Nine, defend D, move to B, rally by D
	const h9st::Mark ks[] = {{1, h9st::MARK_ATTACK, 0, -300, -192}, {2, h9st::MARK_DEFEND, -7364, -10909, -12}, {3, h9st::MARK_MOVE, -11200, -400, -64},
		{4, h9st::MARK_RALLY, -6200, -13200, 0}};
	for (const h9st::Mark& k : ks)
		m.marks[m.nMarks++] = k;
}

static void Commander(Model& m)
{
	Clear(m);
	m.up = true;
	m.side = 1;
	m.truck[0] = -4224, m.truck[1] = -21632, m.truck[2] = 576;
	m.flags = VIEW_BUILD;
	m.entered = 1;
	State& s = m.st;
	s.have = true;
	s.credits = 1840, s.income = 312, s.refineries = 2, s.nodes = 10, s.standing = 4, s.frames = 1, s.framesMax = 4;
	s.zonesHeld = 2, s.zones = 9, s.reserve = 150, s.resItem = 1, s.resPct = 45;
	snprintf(s.resName, sizeof(s.resName), "Field Armour");
}

struct Shot
{
	const char* name;
	int W, H;
	Camera cam;
	int tool, markKind;  // the tool in hand
	int ghostKind, why;  // the ghost (0 none) and its verdict
	float gx, gy, gz, gyaw;
	int sel;             // the selected building of the feed, -1 none
	bool firstPerson;    // a teammate's own view (the dots of the marks and the radar), not the commander's
};

// The previews' cameras. MSR's commander looks north from his side of the valley; the ghosts stand on his plateau (Firebase Halcyon,
// floor at 576); a soldier at D looks up the valley at Furnace Nine.
static const Shot SHOTS[] = {
	{"overview", 1920, 1080, {-6400, -13500, 0, 11000, 60, 90}, TOOL_NONE, 0, 0, 0, 0, 0, 0, 0, -1, false},
	{"ghost-valid", 1280, 720, {-4500, -21100, 576, 2200, 60, 90}, TOOL_NONE, 0, 4, 0, -4700, -20650, 576, 270, -1, false},
	{"ghost-invalid", 1280, 720, {-5200, -20900, 576, 2200, 60, 90}, TOOL_NONE, 0, 2, 3, -5950, -20450, 576, 270, -1, false},
	{"marks", 1280, 720, {-3800, -5200, -100, 7000, 55, 90}, TOOL_MARK, h9st::MARK_ATTACK, 0, 0, 0, 0, 0, 0, -1, false},
	{"straight-down", 1920, 1080, {-4300, -21200, 576, 5200, 90, 90}, TOOL_NONE, 0, 0, 0, 0, 0, 0, 0, 0, false}, // the barracks selected
	{"units", 1280, 720, {-7300, -12400, -12, 3200, 60, 90}, TOOL_NONE, 0, 0, 0, 0, 0, 0, 0, -1, false},
	{"lance", 1280, 720, {-3800, -5200, -100, 7000, 55, 90}, TOOL_LANCE, 0, 0, 0, 0, 0, 0, 0, -1, false},
	{"team-dots", 1280, 720, {-7000, -10500, -12 + 64, 0, 0, 0}, TOOL_NONE, 0, 0, 0, 0, 0, 0, 0, -1, true},
};

// A soldier's own view: from his eye toward Furnace Nine (the camera's middle is his eye: dist 0).
static Camera FirstPerson(const Shot& s)
{
	Camera c = s.cam;
	const float dx = 0 - c.x, dy = -300 - c.y, dz = -100 - c.z;
	c.yaw = atan2f(dy, dx) * 180.0f / 3.14159265f;
	c.pitch = -atan2f(dz, sqrtf(dx * dx + dy * dy)) * 180.0f / 3.14159265f;
	c.dist = 0;
	return c;
}

// For the renderer: each preview's eye, the point it looks at, the FOV across, the size.
static void ListCameras()
{
	for (const Shot& s : SHOTS)
	{
		Camera c = s.firstPerson ? FirstPerson(s) : s.cam;
		float tx, ty;
		FovTangents(90, s.W, s.H, tx, ty);
		V3 f, r, u;
		Basis(c.pitch, c.yaw, f, r, u);
		const V3 eye = Eye(c), to = Add(eye, Scale(f, 1000));
		printf("%s %.1f %.1f %.1f %.1f %.1f %.1f %.3f %d %d\n", s.name, eye.x, eye.y, eye.z, to.x, to.y, to.z, 2 * atanf(tx) * 180 / 3.14159265f, s.W, s.H);
	}
}

static void DrawShot(const char* folder, const Sprite& spr, const Shot& s)
{
	const int W = s.W, H = s.H;
	Picture pic(W, H, &spr);
	const Camera c = s.firstPerson ? FirstPerson(s) : s.cam;
	float tx, ty;
	FovTangents(90, W, H, tx, ty);
	const bool bg = pic.Background(std::string(folder) + "/bg-" + s.name + ".ppm");
	if (!bg)
		pic.Ground(c, tx, ty);
	h9st::Model radar;
	Rustwater(radar);
	Model m;
	Commander(m);
	const float now = 100.4f;
	Painter pt(pic, h9st::Look());
	const V3 eye = Eye(c);

	// the zones' and nodes' icons, as every player sees them, sized and faded by the distance from the eye
	for (int i = 1; i <= h9st::MAX_NODES; i++)
	{
		const h9st::Node& n = radar.nodes[i];
		float sx, sy;
		if (!n.have || !Project(c, tx, ty, W, H, V3{n.x, n.y, n.z + h9st::NODE_LIFT}, sx, sy))
			continue;
		float d = sqrtf((n.x - eye.x) * (n.x - eye.x) + (n.y - eye.y) * (n.y - eye.y) + (n.z - eye.z) * (n.z - eye.z));
		if (!s.firstPerson)
			d = ViewMarkerDist(d);
		pt.NodeMarker(n, RoundI(sx), RoundI(sy), h9st::MarkerPixels(d, H, true), h9st::MarkerAlpha(d), now);
	}
	for (int i = 1; i <= h9st::MAX_ZONES; i++)
	{
		const h9st::Zone& z = radar.zones[i];
		float sx, sy;
		if (!z.have || !Project(c, tx, ty, W, H, V3{z.x, z.y, z.z + h9st::ZONE_LIFT}, sx, sy))
			continue;
		float d = sqrtf((z.x - eye.x) * (z.x - eye.x) + (z.y - eye.y) * (z.y - eye.y) + (z.z - eye.z) * (z.z - eye.z));
		if (!s.firstPerson)
			d = ViewMarkerDist(d);
		pt.ZoneMarker(z, RoundI(sx), RoundI(sy), h9st::MarkerPixels(d, H, false), h9st::MarkerAlpha(d), now);
	}
	// the marks as dots, with the distance from the eye (in the commander's view: from his body at the truck)
	for (int i = 0; i < radar.nMarks; i++)
	{
		const h9st::Mark& k = radar.marks[i];
		float sx, sy;
		if (!Project(c, tx, ty, W, H, V3{k.x, k.y, k.z + MARK_LIFT}, sx, sy))
			continue;
		const float ox = s.firstPerson ? eye.x : m.truck[0], oy = s.firstPerson ? eye.y : m.truck[1];
		const int d = RoundI(sqrtf((k.x - ox) * (k.x - ox) + (k.y - oy) * (k.y - oy)));
		pt.MarkDot(k.kind, RoundI(sx), RoundI(sy), MarkDotPixels(H), d, 1.0f);
	}

	if (s.firstPerson)
	{
		const h9st::RadarBox b = h9st::PlaceRadar(W, H, h9st::RADAR_SIZE_DEFAULT);
		h9st::View v = {eye.x, eye.y, c.yaw, 8000, true};
		pt.Radar(radar, v, b, now);
	}
	else
	{
		const Layout l = Lay(W, H);
		Hud hud(pt, l);
		// the ghost, the cursor on it
		int mx = W / 2, my = H / 2;
		if (s.ghostKind)
		{
			Ghost& g = m.ghost;
			g.kind = s.ghostKind;
			g.why = s.why;
			g.x = s.gx, g.y = s.gy, g.z = s.gz, g.yaw = s.gyaw;
			g.hx = s.ghostKind == 2 ? 192.0f : 64.0f;
			g.hy = s.ghostKind == 2 ? 128.0f : 46.0f;
			g.cost = s.ghostKind == 2 ? 350 : 200;
			snprintf(g.name, sizeof(g.name), "%s", s.ghostKind == 2 ? "Barracks" : "Armory");
			snprintf(g.reason, sizeof(g.reason), "%s", s.why ? "The ground is too steep." : "It can stand here.");
			float q[4][2], scr[4][2];
			Corners(g.x, g.y, g.yaw, g.hx, g.hy, q);
			bool all = true;
			for (int i = 0; i < 4; i++)
				all = Project(c, tx, ty, W, H, V3{q[i][0], q[i][1], g.z + 2}, scr[i][0], scr[i][1]) && all;
			if (all)
				hud.Footprint(scr, g.why == 0);
			float sx, sy;
			if (Project(c, tx, ty, W, H, V3{g.x, g.y, g.z}, sx, sy))
				mx = RoundI(sx), my = RoundI(sy);
		}
		else if (s.tool == TOOL_MARK)
		{
			float sx, sy;
			if (Project(c, tx, ty, W, H, V3{1800, 600, -192}, sx, sy))
				mx = RoundI(sx), my = RoundI(sy);
		}
		else if (s.tool == TOOL_LANCE)
		{
			// the Lance in hand: its ring (592) on the ground under the cursor, the Lance's red, dashed, as the world's pass lays it
			float sx, sy;
			if (Project(c, tx, ty, W, H, V3{1800, 600, -192}, sx, sy))
				mx = RoundI(sx), my = RoundI(sy);
			for (int k = 0; k < 32; k++)
			{
				const float a0 = k * 6.2831853f / 32, a1 = a0 + 6.2831853f / 32 * 0.6f;
				float x0, y0, x1, y1;
				if (Project(c, tx, ty, W, H, V3{1800 + cosf(a0) * 592, 600 + sinf(a0) * 592, -188}, x0, y0) &&
					Project(c, tx, ty, W, H, V3{1800 + cosf(a1) * 592, 600 + sinf(a1) * 592, -188}, x1, y1))
				{
					pt.Line(x0, y0, x1, y1, 5.0f, pt.look.dark, 120);
					pt.Line(x0, y0, x1, y1, 2.0f, h9st::Rgb{255, 32, 24}, 200);
				}
			}
		}
		if (s.sel >= 0 && s.sel < radar.nBuildings)
		{
			const h9st::Building& b = radar.buildings[s.sel];
			float sx, sy;
			if (Project(c, tx, ty, W, H, V3{b.x, b.y, 576}, sx, sy))
				hud.Selected(sx, sy, 22.0f * l.scale);
		}
		// the side's AI round D: in "units" six are selected (group 2) and a box is being drawn round two more
		Units units;
		Clear(units);
		if (0 == strcmp(s.name, "units"))
		{
			const float ux[] = {-7600, -7450, -7300, -7700, -7500, -7350, -6600, -6450, -8400};
			const float uy[] = {-11300, -11250, -11350, -11500, -11550, -11450, -10900, -10950, -12100};
			for (int i = 0; i < 9; i++)
			{
				AiUnit& a = units.units[units.n++];
				a.ent = 40 + i;
				a.kind = i % 3 == 0 ? AI_BOT : AI_SOLDIER;
				a.selected = i < 6;
				a.group = i < 6 ? 2 : 0;
				a.x = ux[i];
				a.y = uy[i];
			}
			units.group = 2;
			for (int i = 0; i < units.n; i++)
			{
				float sx, sy;
				if (Project(c, tx, ty, W, H, V3{units.units[i].x, units.units[i].y, -12}, sx, sy))
					hud.AiDot(units.units[i], sx, sy);
			}
			float a0, b0, a1, b1;
			if (Project(c, tx, ty, W, H, V3{-6800, -10800, -12}, a0, b0) && Project(c, tx, ty, W, H, V3{-6300, -11100, -12}, a1, b1))
			{
				hud.SelBox(RoundI(a0), RoundI(b0), RoundI(a1), RoundI(b1));
				mx = RoundI(a1), my = RoundI(b1);
			}
		}
		hud.Top(m, radar);
		const h9st::View v = MiniView(radar, RustBox(), m.truck);
		float quad[4][2];
		GroundQuad(c, tx, ty, W, H, c.z, quad);
		hud.Minimap(radar, v, quad, now);
		h9fx::Fx fx;
		h9fx::Clear(fx);
		if (s.tool == TOOL_LANCE)
		{
			// an enemy strike warning at Railhead on the minimap
			const unsigned char strike[] = {h9fx::OP_STRIKE, 2, 2, 0xC4, 0x1C, 0x9D, 0x2A, 0, 0, 0x50, 0x02, 60, 7, 30};
			h9fx::ApplyLance(fx, strike, sizeof(strike), now - 2.0f);
			h9fx::DrawOnRadar(pt, fx, v, l.mini, now);
		}
		hud.MinimapUnits(units, v);
		const int active = s.tool == TOOL_MARK ? (s.markKind == h9st::MARK_ATTACK ? BTN_ATTACK : BTN_MOVE) : (s.tool == TOOL_LANCE ? BTN_LANCE : -1);
		if (s.tool == TOOL_LANCE)
			hud.Buttons(-1, active, true, "[L]", true);
		else
			hud.Buttons(-1, active, true, "1:52", false);
		InfoRows rows = InfoFor(m, radar, units, s.tool, s.markKind, s.sel, pt.look.text, pt.look.det);
		hud.Info(rows.ptrs, rows.colours, rows.n);
		if (m.ghost.kind)
			hud.CursorTag(mx, my, m.ghost.why ? m.ghost.reason : "PLACE", m.ghost.why ? BAD_RED : OK_GREEN);
		else if (s.tool == TOOL_MARK)
			hud.CursorTag(mx, my, MarkName(s.markKind), h9st::MarkColour(s.markKind));
		else if (s.tool == TOOL_LANCE)
			hud.CursorTag(mx, my, "ORBITAL LANCE", h9fx::RING_HOT);
		if (s.tool == TOOL_LANCE)
		{
			// the minimap's mark menu, opened by a right click on it (shown here beside the Lance in hand)
			h9fx::LanceState st = {true, h9fx::F_RESEARCHED | h9fx::F_READY, 0.0f, 600, 592};
			h9fx::MarkMenu mm;
			const int sc = l.scale, rowH = 7 * sc + 5 * sc;
			const int w = racehud::TextW("ORBITAL LANCE", sc) + racehud::TextW("0:00", sc > 1 ? sc - 1 : 1) + 12 * sc;
			h9fx::MenuOpen(mm, l.mini.cx + l.mini.radius / 3, l.mini.cy - l.mini.radius / 2, 0, 0, 0, false, true, st, now, true, 0, 0, W, H, w, rowH);
			mm.hover = 4;
			h9fx::DrawMenuDots(pt, mm, sc);
		}
		// the cursor: an arrow
		pt.Tri((float)mx, (float)my, mx + 0.0f, my + 18.0f, mx + 12.0f, my + 13.0f, pt.look.dark, 255);
		pt.Tri(mx + 1.5f, my + 3.0f, mx + 1.5f, my + 14.0f, mx + 9.0f, my + 11.5f, h9st::SELF, 255);
	}
	char name[512];
	snprintf(name, sizeof(name), "%s/rts-%s.png", folder, s.name);
	if (WritePng(name, pic))
		printf("wrote %s%s\n", name, bg ? "" : " (no map picture: a plain ground)");
	else
	{
		printf("FAILED to write %s\n", name);
		g_failed++;
	}
}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	if (argc >= 2 && 0 == strcmp(argv[1], "--cameras"))
	{
		ListCameras();
		return 0;
	}
	CheckFeed();
	CheckCamera();
	CheckPicture();
	CheckMarks();
	CheckUnits();
	CheckClicks();
	CheckLayout();
	if (argc >= 3)
	{
		Sprite spr;
		if (!spr.Load(argv[2]))
		{
			printf("FAILED to read %s\n", argv[2]);
			g_failed++;
		}
		else
			for (const Shot& s : SHOTS)
				DrawShot(argv[1], spr, s);
	}
	printf("%d checks, %d failed\n", g_checked, g_failed);
	return g_failed ? 1 : 0;
}
