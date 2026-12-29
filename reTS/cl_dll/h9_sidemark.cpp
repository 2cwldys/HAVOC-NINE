// H9 Strategy: the side mark on soldiers (h9_sidemark.h).
#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "studio.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "r_studioint.h"
#include "triangleapi.h"

#include <map>
#include <memory>
#include <vector>

#include "h9_sentside.h"
#include "h9_cmdui.h"
#include "h9_sidemark.h"
#include "h9_sidemark_calc.h"
#include "h9_strategy_hud.h"

extern Vector v_origin;
int H9Board_SideOf(int slot); // vgui_ScorePanel.cpp

namespace
{
using namespace h9mark;

const float HEMMED = 200.0f;   // nearer than this the cloth has its hem
const float CLOSE = 400.0f;    // farther a ring stands in for it
const float FAR_AWAY = 9000.0f;
const int XRAY = 64;           // ts_matchmode.sma TSM_RENDERFX_XRAY
const cmdui::Rgb BELT = {222, 214, 200}; // the neutral defenders': their own grey is lost on a grey uniform

cvar_t* s_cvOn;

enum
{
	RING,
	PLAIN,
	HEM,
	LEVELS
};
struct Cloth
{
	Mark mark[KINDS][LEVELS];
	bool made[KINDS] = {};
	int numbones = 0, length = 0;
};
std::map<std::pair<const void*, int>, Cloth> s_cloth;
char s_map[128];

struct Out
{
	float p[3], c[3];
};
std::vector<Out> s_out; // this frame's triangles
int s_outFrame = -1;
bool s_here; // on a Strategy map
int s_done[512], s_nDone; // who has his already (a body may be drawn twice in a frame, for a mirror)
int s_white;
float s_whiteTry;

struct Matrix
{
	float m[3][4];
	V3 Put(V3 v) const { return {m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z + m[0][3], m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z + m[1][3], m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z + m[2][3]}; }
	V3 Turn(V3 v) const { return {m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z, m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z, m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z}; }
};

// A bone's rest: its place and turns about x, y and z, on its parent's
Matrix RestOf(const float* value, const Matrix* parent)
{
	const float sx = sinf(value[3]), cx = cosf(value[3]), sy = sinf(value[4]), cy = cosf(value[4]), sz = sinf(value[5]), cz = cosf(value[5]);
	const Matrix own = {{{cy * cz, sx * sy * cz - cx * sz, cx * sy * cz + sx * sz, value[0]}, {cy * sz, sx * sy * sz + cx * cz, cx * sy * sz - sx * cz, value[1]}, {-sy, sx * cy, cx * cy, value[2]}}};
	if (parent == nullptr)
		return own;
	Matrix r;
	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 4; j++)
			r.m[i][j] = parent->m[i][0] * own.m[0][j] + parent->m[i][1] * own.m[1][j] + parent->m[i][2] * own.m[2][j] + (j == 3 ? parent->m[i][3] : 0);
	return r;
}

// The model's triangles with the bodyparts it is drawn with
std::unique_ptr<Body> Read(const studiohdr_t* h, int bodyNumber)
{
	std::unique_ptr<Body> out(new Body);
	const byte* base = (const byte*)h;
	const mstudiobone_t* b = (const mstudiobone_t*)(base + h->boneindex);
	std::vector<Matrix> rest;
	for (int i = 0; i < h->numbones; i++)
	{
		const int up = b[i].parent >= 0 && b[i].parent < i ? b[i].parent : -1;
		rest.push_back(RestOf(b[i].value, up >= 0 ? &rest[up] : nullptr));
		Part p = PartOf(b[i].name);
		if (p == P_UNKNOWN)
			p = up >= 0 ? out->bones[up].part : P_NONE;
		out->bones.push_back({p, up, {rest[i].m[0][3], rest[i].m[1][3], rest[i].m[2][3]}, {rest[i].m[0][0], rest[i].m[1][0], rest[i].m[2][0]}, {rest[i].m[0][1], rest[i].m[1][1], rest[i].m[2][1]}, {rest[i].m[0][2], rest[i].m[1][2], rest[i].m[2][2]}});
	}
	const mstudiobodyparts_t* parts = (const mstudiobodyparts_t*)(base + h->bodypartindex);
	for (int i = 0; i < h->numbodyparts; i++)
	{
		if (parts[i].nummodels <= 0 || parts[i].base <= 0)
			continue;
		const mstudiomodel_t* m = (const mstudiomodel_t*)(base + parts[i].modelindex) + (bodyNumber / parts[i].base) % parts[i].nummodels;
		const Vector* vert = (const Vector*)(base + m->vertindex);
		const Vector* norm = (const Vector*)(base + m->normindex);
		const byte *vb = base + m->vertinfoindex, *nb = base + m->norminfoindex;
		std::map<std::pair<int, int>, int> known;
		const mstudiomesh_t* mesh = (const mstudiomesh_t*)(base + m->meshindex);
		for (int k = 0; k < m->nummesh; k++)
		{
			const short* cmd = (const short*)(base + mesh[k].triindex);
			for (int n; (n = *cmd++) != 0;)
			{
				const bool fan = n < 0;
				if (fan)
					n = -n;
				int a = 0, c = 0;
				for (int j = 0; j < n; j++, cmd += 4)
				{
					const int v = cmd[0], q = cmd[1];
					auto at = known.find({v, q});
					if (at == known.end())
					{
						Vert w;
						w.bone = vb[v] < h->numbones ? vb[v] : 0;
						w.local = {vert[v].x, vert[v].y, vert[v].z};
						w.normal = nb[q] == vb[v] ? V3{norm[q].x, norm[q].y, norm[q].z} : V3{0, 0, 0};
						w.rest = rest[w.bone].Put(w.local);
						at = known.insert({{v, q}, (int)out->verts.size()}).first;
						out->verts.push_back(w);
					}
					const int now = at->second;
					if (j >= 2)
					{
						if (fan || (j & 1) == 0)
							out->tris.insert(out->tris.end(), {a, c, now});
						else
							out->tris.insert(out->tris.end(), {c, a, now});
					}
					if (j == 0)
						a = now;
					else if (!fan && j >= 2)
						a = c;
					c = now;
				}
			}
		}
	}
	return out;
}

const Mark& MarkOf(const studiohdr_t* h, int body, int kind, int level)
{
	Cloth& c = s_cloth[{h, body}];
	if (c.numbones != h->numbones || c.length != h->length) // the engine may have put another model where that one was
		c = Cloth(), c.numbones = h->numbones, c.length = h->length;
	if (!c.made[kind])
	{
		const std::unique_ptr<Body> b = Read(h, body);
		c.mark[kind][PLAIN] = Make(*b, kind, false);
		c.mark[kind][HEM] = Make(*b, kind, true);
		c.mark[kind][RING] = Ring(*b, kind, c.mark[kind][PLAIN]);
		c.made[kind] = true;
	}
	return c.mark[kind][level];
}

// A new frame. The map is asked for here and not for every man: the engine's pfnGetLevelName between two bodies slowed the drawing of 64 by 2 ms.
void NewFrame(int frame)
{
	s_out.clear();
	s_nDone = 0;
	s_outFrame = frame;
	s_here = H9Strategy_OnMap();
	const char* map = gEngfuncs.pfnGetLevelName();
	if (map != nullptr && 0 != strncmp(s_map, map, sizeof(s_map) - 1))
	{
		strncpy(s_map, map, sizeof(s_map) - 1);
		s_cloth.clear(); // another map's models
	}
}

bool White()
{
	if (s_white != 0)
		return true;
	const float now = gEngfuncs.GetAbsoluteTime();
	if (now < s_whiteTry && s_whiteTry <= now + 10)
		return false;
	s_whiteTry = now + 10; // a missing one is not asked for every frame
	int len = 0;
	byte* data = gEngfuncs.COM_LoadFile(const_cast<char*>("sprites/h9/wx_white.spr"), 5, &len);
	if (data == nullptr)
		return false;
	gEngfuncs.COM_FreeFile(data);
	s_white = SPR_Load("sprites/h9/wx_white.spr");
	return s_white != 0;
}
} // namespace

void H9SideMark_Init() { s_cvOn = CVAR_CREATE("cl_h9_st_sidemark", "1", FCVAR_ARCHIVE); }

int H9SideMark_OfPlayer(int slot)
{
	if (slot < 1 || slot > MAX_PLAYERS_HUD || g_PlayerExtraInfo[slot].dead)
		return 0;
	return H9Board_SideOf(slot);
}

int H9SideMark_OfSoldier(const cl_entity_t* ent) { return h9sentside::Soldier(ent->curstate.colormap); }

void H9SideMark_Note(const cl_entity_t* ent, const void* studiohdr, int body, const float (*bones)[3][4], const alight_t* light, int kind, int frame)
{
	if (kind <= NONE || kind >= KINDS || s_cvOn == nullptr || s_cvOn->value == 0 || studiohdr == nullptr)
		return;
	if (frame != s_outFrame)
		NewFrame(frame);
	if (!s_here || !Whole(ent->curstate.rendermode, ent->curstate.renderamt, ent->curstate.renderfx, XRAY))
		return;
	if (ent->index > 0)
	{
		for (int i = 0; i < s_nDone; i++)
			if (s_done[i] == ent->index)
				return;
		if (s_nDone < (int)(sizeof(s_done) / sizeof(s_done[0])))
			s_done[s_nDone++] = ent->index;
	}
	const V3 eye = {v_origin.x, v_origin.y, v_origin.z};
	const float dist = Length(V3{bones[0][0][3], bones[0][1][3], bones[0][2][3]} - eye);
	if (dist > FAR_AWAY)
		return;
	const Mark& m = MarkOf((const studiohdr_t*)studiohdr, body, kind, dist < HEMMED ? HEM : dist < CLOSE ? PLAIN : RING);
	if (m.Empty())
		return;
	static std::vector<V3> at, corner;
	at.resize(m.verts.size());
	corner.resize(m.corners.size());
	const float lift = Lift(dist, dist >= CLOSE), dye = Dye(dist);
	for (size_t i = 0; i < m.verts.size(); i++)
	{
		const Matrix& b = *(const Matrix*)bones[m.verts[i].bone];
		at[i] = b.Put(m.verts[i].local) + b.Turn(m.verts[i].normal) * lift;
	}
	for (size_t i = 0; i < m.corners.size(); i++)
	{
		const Corner& q = m.corners[i];
		corner[i] = q.w[0] == 1 ? at[q.v[0]] : at[q.v[0]] * q.w[0] + at[q.v[1]] * q.w[1] + at[q.v[2]] * q.w[2];
	}
	const cmdui::Rgb c = kind == NEUTRAL ? BELT : cmdui::SideCol(kind);
	const V3 colour = {c.r / 255.0f * light->color.x * dye, c.g / 255.0f * light->color.y * dye, c.b / 255.0f * light->color.z * dye};
	const V3 way = {light->plightvec[0], light->plightvec[1], light->plightvec[2]};
	for (size_t t = 0; t + 2 < m.tris.size(); t += 3)
	{
		const V3 p[3] = {corner[m.tris[t]], corner[m.tris[t + 1]], corner[m.tris[t + 2]]};
		const V3 n = Cross(p[2] - p[0], p[1] - p[0]); // out of the body: the models' triangles go clockwise
		const float len = Length(n);
		if (len <= 0 || Dot(n, eye - p[0]) <= 0)
			continue;
		const float lit = Lit((float)light->ambientlight, (float)light->shadelight, -Dot(n, way) / len) * (m.edge[t / 3] ? 0.35f : 1.0f);
		for (const V3& v : p)
			s_out.push_back({{v.x, v.y, v.z}, {colour.x * lit, colour.y * lit, colour.z * lit}});
	}
}

void H9SideMark_Draw()
{
	if (s_out.empty())
		return;
	if (White())
	{
		triangleapi_t* tri = gEngfuncs.pTriAPI;
		model_t* m = (model_t*)gEngfuncs.GetSpritePointer(s_white);
		if (m != nullptr && 0 != tri->SpriteTexture(m, 0))
		{
			tri->RenderMode(kRenderNormal);
			tri->CullFace(TRI_NONE);
			tri->Begin(TRI_TRIANGLES);
			tri->TexCoord2f(0.5f, 0.5f);
			for (size_t i = 0; i < s_out.size(); i++)
			{
				if (i % 3 == 0)
					tri->Color4f(s_out[i].c[0], s_out[i].c[1], s_out[i].c[2], 1.0f);
				tri->Vertex3f(s_out[i].p[0], s_out[i].p[1], s_out[i].p[2]);
			}
			tri->End();
			tri->CullFace(TRI_FRONT);
		}
	}
	s_out.clear();
}
