// ---- H9 Strategy: the flash at a vehicle gun's muzzle --------------------------------------------------------------------------------------
// h9_vehflash.h is the outline, h9_vehflash_calc.h the sizes and the arithmetic. The fire is st_muzzle.spr, additive and near white at its
// heart: it shows on sand, snow and a bright sky, where TS's brown muzzle1.spr, drawn there before, could not be seen. The smoke is
// st_smoke.spr, blended and dimmed by the light where it hangs (h9_vehdust.h).

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "dlight.h"
#include "parsemsg.h"
#include "r_efx.h"
#include "triangleapi.h"

#include "h9_farfire.h"
#include "h9_vehdust.h"
#include "h9_vehflash.h"
#include "h9_vehflash_calc.h"
#include "h9_vehicle_view.h"

#include <string.h>

extern Vector v_origin; // view.cpp: the eye of the last frame

namespace
{
using namespace h9flash;

cvar_t* s_cv;

struct Shot
{
	int ent = 0, kind = 0, on = 0, turn = 0;
	float at[3], yaw = 0, pitch = 0; // the muzzle at rest in the model's space; a seat's own gun's way in the hull's frame
	float born = -1;
	bool smoked = false;
};
const int SHOTS = 24;
Shot s_shot[SHOTS];
int s_next = 0;
HSPRITE s_hFire = 0;
struct model_s* s_pFire = nullptr;
float s_retry = 0;

int MsgFire(const char*, int size, void* buf)
{
	BEGIN_READ(buf, size);
	Shot s;
	s.ent = READ_SHORT();
	const int b = READ_BYTE();
	s.kind = b & 15, s.on = b >> 4;
	for (float& c : s.at)
		c = READ_COORD();
	s.yaw = READ_SHORT() / 90.0f, s.pitch = READ_SHORT() / 90.0f;
	H9Far_Vehicle(s.ent, s.kind);
	if (!s_cv || s_cv->value == 0 || s.kind >= KINDS)
		return 1;
	s.born = gEngfuncs.GetClientTime();
	s.turn = gEngfuncs.pfnRandomLong(0, 359);
	s_shot[s_next++ % SHOTS] = s;
	return 1;
}

bool Sprite(float now)
{
	if (s_pFire)
		return true;
	if (now < s_retry && now > s_retry - 6.0f)
		return false;
	if (!s_hFire)
		s_hFire = SPR_Load("sprites/h9/st_muzzle.spr");
	s_pFire = s_hFire ? (struct model_s*)gEngfuncs.GetSpritePointer(s_hFire) : nullptr;
	s_retry = now + 5.0f;
	return s_pFire != nullptr;
}

void Quad(int frame, const float c[4][3], float bright)
{
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	if (!tri->SpriteTexture(s_pFire, frame))
		return;
	static const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
	tri->Color4f(bright, bright, bright, 1);
	tri->Brightness(1);
	tri->Begin(TRI_QUADS);
	for (int i = 0; i < 4; i++)
	{
		tri->TexCoord2f(uv[i][0], uv[i][1]);
		tri->Vertex3f(c[i][0], c[i][1], c[i][2]);
	}
	tri->End();
}

// A square that faces the eye, turned by `turn` degrees.
void Facing(int frame, const float at[3], const float toEye[3], float half, float turn, float bright)
{
	const float n = sqrtf(toEye[0] * toEye[0] + toEye[1] * toEye[1] + toEye[2] * toEye[2]);
	if (n < 1)
		return;
	const float f[3] = {toEye[0] / n, toEye[1] / n, toEye[2] / n};
	float r[3], u[3];
	RightOf(f, r);
	u[0] = r[1] * f[2] - r[2] * f[1], u[1] = r[2] * f[0] - r[0] * f[2], u[2] = r[0] * f[1] - r[1] * f[0];
	const float s = sinf(turn * 0.01745329f) * half, c = cosf(turn * 0.01745329f) * half;
	float q[4][3];
	static const float k[4][2] = {{-1, 1}, {1, 1}, {1, -1}, {-1, -1}};
	for (int i = 0; i < 4; i++)
		for (int a = 0; a < 3; a++)
			q[i][a] = at[a] + r[a] * (k[i][0] * c - k[i][1] * s) + u[a] * (k[i][0] * s + k[i][1] * c);
	Quad(frame, q, bright);
}

void Tongue(int frame, const float at[3], const float way[3], const float toEye[3], float length, float half, float bright)
{
	float w[3];
	if (!Across(way, toEye, half, w))
		return;
	float q[4][3];
	for (int a = 0; a < 3; a++)
	{
		q[0][a] = at[a] + w[a];
		q[1][a] = at[a] + way[a] * length + w[a];
		q[2][a] = at[a] + way[a] * length - w[a];
		q[3][a] = at[a] - w[a];
	}
	Quad(frame, q, bright);
}

void Light(const float at[3], const float dir[3], const Size& z, float now)
{
	if (z.light <= 0)
		return;
	dlight_t* d = gEngfuncs.pEfxAPI->CL_AllocDlight(0);
	if (!d)
		return;
	for (int i = 0; i < 3; i++)
		d->origin[i] = at[i] + dir[i] * 24.0f;
	d->color.r = 255, d->color.g = 196, d->color.b = 112;
	d->radius = z.light;
	d->die = now + 0.12f;
	d->decay = z.light / 0.16f;
}
} // namespace

void H9VehFlash_Init()
{
	s_cv = CVAR_CREATE("cl_h9_veh_flash", "1", FCVAR_ARCHIVE); // Strategy's vehicles: 1 the flash and the smoke at the muzzle of their guns, 0 none
	gEngfuncs.pfnHookUserMsg("H9VehFire", MsgFire);
}

void H9VehFlash_VidInit()
{
	for (Shot& s : s_shot)
		s = Shot();
	s_hFire = 0;
	s_pFire = nullptr;
	s_retry = 0;
}

void H9VehFlash_Draw()
{
	const float now = gEngfuncs.GetClientTime();
	bool begun = false;
	for (Shot& s : s_shot)
	{
		if (s.born < 0)
			continue;
		const Size& z = SizeOf(s.kind);
		const float u = (now - s.born) / z.life;
		float at[3], dir[3];
		if (u < 0 || (u >= 1 && s.smoked) || !H9Veh_GunAt(s.ent, s.on, s.at, s.yaw, s.pitch, at, dir))
		{
			s.born = -1;
			continue;
		}
		if (!s.smoked)
		{
			s.smoked = true;
			Light(at, dir, z, now);
			if (z.puffs > 0)
				H9VehDust_Muzzle(at, dir, z.puffs, z.puff, z.side > 0);
		}
		const float bright = Bright(u);
		if (bright <= 0 || !Sprite(now))
			continue; // (a slow frame: its smoke at least)
		triangleapi_t* tri = gEngfuncs.pTriAPI;
		if (!begun)
		{
			begun = true;
			tri->RenderMode(kRenderTransAdd);
			tri->CullFace(TRI_NONE);
		}
		const float g = Grown(u);
		const float toEye[3] = {v_origin[0] - at[0], v_origin[1] - at[1], v_origin[2] - at[2]};
		float ball[3], root[3], right[3];
		RightOf(dir, right);
		for (int i = 0; i < 3; i++)
			ball[i] = at[i] + dir[i] * z.ball * 0.35f, root[i] = at[i] - dir[i] * 4.0f;
		Facing(FRAME_GLOW, ball, toEye, z.glow, 0, bright * 0.8f);
		Tongue(FRAME_TONGUE + s.turn % TONGUES, root, dir, toEye, z.jet * g, z.jetWide * g, bright);
		if (z.side > 0)
			for (int k = 0; k < 2; k++)
			{
				float way[3];
				SideWay(dir, right, k ? 1.0f : -1.0f, way);
				Tongue(FRAME_TONGUE + (s.turn + 1 + k) % TONGUES, root, way, toEye, z.side * g, z.sideWide * g, bright);
			}
		Facing(FRAME_BALL + s.turn % BALLS, ball, toEye, z.ball * g, (float)s.turn, bright);
	}
	if (begun)
		gEngfuncs.pTriAPI->RenderMode(kRenderNormal);
}
// ---- end H9 Strategy: the flash at a vehicle gun's muzzle -----------------------------------------------------------------------------------
