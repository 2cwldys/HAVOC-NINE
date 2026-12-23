// H9 weather, the sandstorm: a part of h9_weather.cpp, inside its namespace. The numbers are in h9_weather_sand_calc.h.
//
// Where the sky is open (the columns the rain uses): grains that shoot past with the wind, sheets of sand further away, low drifts over the ground, and dust
// the gusts lift off it. The fog's colour and the sky's come with the message; here is only the veil before the sky. Looks and sound alone: nobody is hurt or slowed.

double s_sandX = 0, s_sandY = 0; // how far the sand has been carried

struct Dust
{
	V3 pos;
	float born = -10, life = 0, size = 0;
	int frame = 0;
};
Dust s_dust[wxsand::MAX_DUST];
int s_dustNext = 0;
float s_dustDue = 0;

bool SandFlies() { return s_now.sand > 0.01f && !OthersFall(); }
float SandVeil(float elevation) { return wxsand::Veil(s_now.sand, elevation); }

void ForgetSand()
{
	s_sandX = s_sandY = 0;
	s_dustDue = 0;
	for (Dust& d : s_dust)
		d = Dust();
}

// Once a frame, with the columns round the camera known.
void SandFrame(float dt, EngineTracer& tr)
{
	const float go = wxsand::FASTER * wxsand::Gust(s_time) * dt;
	s_sandX += s_now.windX * go;
	s_sandY += s_now.windY * go;
	const int level = Level();
	if (level <= 0 || !SandFlies())
		return;
	s_dustDue = fminf(s_dustDue + dt * 22.0f * s_now.sand * wxsand::Most(SandHeld(s_msg.flags)) * (level == 1 ? 0.3f : 1.0f), (float)wxsand::DUST_BIRTHS);
	for (; s_dustDue >= 1.0f; s_dustDue -= 1.0f)
	{
		const float ahead = Rnd(60, 520), side = Rnd(-0.8f, 0.8f) * ahead, len = sqrtf(s_fwd.x * s_fwd.x + s_fwd.y * s_fwd.y) + 0.001f;
		const float x = s_eye.x + (s_fwd.x * ahead - s_fwd.y * side) / len, y = s_eye.y + (s_fwd.y * ahead + s_fwd.x * side) / len;
		const Cell* c = s_field.At(x, y);
		if (c == nullptr || !c->open || c->water || fabsf(c->floor - s_eye.z) > 500.0f)
			continue;
		const V3 from(x, y, fminf(c->floor + 96.0f, c->top - 1.0f));
		if (!s_field.Shows(from))
			continue;
		pmtrace_t t;
		tr.Line(from, V3(x, y, c->floor - 96.0f), t);
		if (t.startsolid || t.fraction >= 1.0f || t.plane.normal[2] < 0.6f)
			continue;
		Dust& d = s_dust[s_dustNext++ % wxsand::MAX_DUST];
		d.pos = V3(t.endpos[0], t.endpos[1], t.endpos[2] + 4.0f);
		d.born = s_time;
		d.life = Rnd(0.7f, 1.3f);
		d.size = Rnd(5, 10);
		d.frame = gEngfuncs.pfnRandomLong(0, 2);
	}
}

void SandSounds(float vol, float out, float in, int pitch)
{
	const float loud = OthersFall() ? 0.0f : Smooth(0.0f, 0.9f, s_now.sand) * (0.35f + 0.65f * wxsand::Gust(s_time));
	SetLoop(LOOP_SAND, vol * out * loud * 0.6f, pitch);
	SetLoop(LOOP_SAND_IN, vol * in * loud * 0.5f, pitch);
}

void DrawSandSheets(int level, float amount, const float col[3])
{
	const int n = Count(wxsand::MAX_SHEETS, amount, level);
	const float alpha = wxsand::SHEET_ALPHA * wxsand::Thin(SandHeld(s_msg.flags)) * wxsand::Gust(s_time) * Smooth(0, 0.3f, s_now.sand);
	for (int f = 0; f < 3; f++)
	{
		if (!Bind(SPR_SAND, f))
			return;
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		for (int i = f; i < n; i += 3)
		{
			const Drop d = DropAt(wxsand::SHEETS, s_msg.seed ^ 0x5d, (uint32_t)i, s_snowT, s_sandX * 0.8, s_sandY * 0.8, s_eye);
			const V3 to = d.pos - s_eye;
			const float dist = sqrtf(to.x * to.x + to.y * to.y);
			if (dist < wxsand::SHEET_NEAR || to.Dot(s_fwd) < 0)
				continue;
			const V3 side(-to.y / dist * wxsand::SHEET_WIDE, to.x / dist * wxsand::SHEET_WIDE, 0);
			if (!s_field.Shows(d.pos) || !s_field.Shows(d.pos + side * 0.9f) || !s_field.Shows(d.pos - side * 0.9f))
				continue; // an end of it would stand in a house
			Color(col, alpha * EdgeFade(d.pos, wxsand::SHEETS.half) * Smooth(wxsand::SHEET_NEAR, wxsand::SHEET_NEAR + 180.0f, dist));
			Quad(d.pos, side, V3(0, 0, wxsand::SHEET_HIGH));
		}
		gEngfuncs.pTriAPI->End();
	}
}

void DrawSandDrifts(int level, float amount, const float col[3])
{
	const int n = Count(wxsand::MAX_DRIFTS, amount, level);
	const float alpha = wxsand::DRIFT_ALPHA * wxsand::Thin(SandHeld(s_msg.flags)) * wxsand::Gust(s_time + 2.0) * Smooth(0, 0.2f, s_now.sand);
	for (int f = 0; f < 3; f++)
	{
		if (!Bind(SPR_SAND, f))
			return;
		gEngfuncs.pTriAPI->Begin(TRI_QUADS);
		for (int i = f; i < n; i += 3)
		{
			// the height is the ground's, so the eye's does not count: going up a stair moves none of them
			Drop d = DropAt(wxsand::DRIFTS, s_msg.seed ^ 0x91, (uint32_t)i, 0, s_sandX * 0.6, s_sandY * 0.6, V3(s_eye.x, s_eye.y, 0));
			const Cell* c = s_field.At(d.pos.x, d.pos.y);
			if (c == nullptr || !c->open || c->water)
				continue;
			d.pos.z = c->floor + wxsand::DRIFT_HIGH * 0.7f;
			const V3 to = d.pos - s_eye;
			const float dist = sqrtf(to.x * to.x + to.y * to.y);
			if (dist < 60.0f || to.Dot(s_fwd) < 0)
				continue;
			const V3 side(-to.y / dist * wxsand::DRIFT_WIDE, to.x / dist * wxsand::DRIFT_WIDE, 0);
			const V3 up(0, 0, 4);
			if (!s_field.Shows(d.pos + up) || !s_field.Shows(d.pos + side * 0.9f + up) || !s_field.Shows(d.pos - side * 0.9f + up))
				continue;
			Color(col, alpha * EdgeFade(d.pos, wxsand::DRIFTS.half) * Smooth(60, 160, dist));
			Quad(d.pos, side, V3(0, 0, wxsand::DRIFT_HIGH));
		}
		gEngfuncs.pTriAPI->End();
	}
}

void DrawSandGrains(int level, float amount, const float col[3])
{
	const int n = Count(wxsand::MAX_GRAINS, amount, level);
	if (!Bind(SPR_STREAK, 0))
		return;
	const V3 flight = V3(s_now.windX, s_now.windY, 0) * wxsand::FASTER;
	const float show = wxsand::GRAIN_ALPHA * Smooth(0, 0.2f, s_now.sand);
	gEngfuncs.pTriAPI->Begin(TRI_QUADS);
	for (int i = 0; i < n; i++)
	{
		const Drop d = DropAt(wxsand::GRAINS, s_msg.seed ^ 0x2b, (uint32_t)i, s_snowT, s_sandX, s_sandY, s_eye);
		const V3 to = d.pos - s_eye;
		if (to.Dot(s_fwd) < 8.0f || !s_field.Shows(d.pos))
			continue;
		const V3 half = (flight + V3(0, 0, -d.speed)) * (0.008f + 0.008f * (float)(d.rnd & 255) / 255.0f);
		V3 side(half.y * to.z - half.z * to.y, half.z * to.x - half.x * to.z, half.x * to.y - half.y * to.x);
		const float sl = side.Len(), dist = to.Len();
		if (sl < 0.001f)
			continue;
		side = side * ((0.22f + dist * 0.0009f) / sl);
		Color(col, show * EdgeFade(d.pos, wxsand::GRAINS.half) * Smooth(10, 70, dist));
		Quad(d.pos, side, half * -1.0f);
	}
	gEngfuncs.pTriAPI->End();
}

void DrawSandDust(const float col[3])
{
	for (int f = 0; f < 3; f++)
	{
		bool begun = false;
		for (const Dust& d : s_dust)
		{
			const float t = d.life > 0 ? (s_time - d.born) / d.life : 1.0f;
			if (d.frame != f || t < 0 || t >= 1.0f)
				continue;
			const float size = d.size * (1.0f + 2.2f * t), gone = t * d.life * 0.7f;
			const V3 at = d.pos + V3(s_now.windX * gone, s_now.windY * gone, size * 0.5f);
			if (!s_field.Shows(at))
				continue; // the wind has taken it to a wall
			if (!begun)
			{
				if (!Bind(SPR_BREATH, f))
					return;
				gEngfuncs.pTriAPI->Begin(TRI_QUADS);
				begun = true;
			}
			Color(col, 0.30f * Smooth(0, 0.15f, t) * (1.0f - t));
			Quad(at, s_right * size, V3(0, 0, size * 0.6f));
		}
		if (begun)
			gEngfuncs.pTriAPI->End();
	}
}

void DrawSand(int level)
{
	if (!SandFlies())
		return;
	const float amount = (0.15f + 0.85f * s_now.sand) * wxsand::Most(SandHeld(s_msg.flags)), light = Lum(s_horizon);
	float far_[3], near_[3];
	wxsand::Color(light, 1.0f, far_);
	wxsand::Color(light, 1.18f, near_);
	DrawSandSheets(level, amount, far_);
	DrawSandDrifts(level, amount, far_);
	DrawSandDust(far_);
	DrawSandGrains(level, amount, near_);
}
