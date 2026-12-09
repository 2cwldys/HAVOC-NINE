// H9 weather, panes of glass: a part of h9_weather.cpp, inside its namespace. The sums are in h9_weather_glass_calc.h.
//
// A pane is any solid brush that is drawn translucent. It is a roof like every other brush: the columns and the splashes end on it. What lies on it is the
// renderer's (gl_newrender.c, NR_DrawPane); how much is kept here for each and goes over in the entity's syncbase. When a pane is gone in plain view, or is there but
// no longer solid, it is broken: what lay on it falls down, and it rains, snows or blows in through the hole until the pane is back.

const int MAX_PANES = 128;
const float PANE_SCAN = 0.1f;       // seconds between two looks at all of them
const float PANE_DIST = 2500.0f;    // of the camera
const float HOLE_DIST = 1000.0f;
const int MAX_FALLEN = 160;
const float FALLEN_LIES = 25.0f;    // seconds a clump is seen on the floor

wxglass::Pane s_pane[MAX_PANES];
float s_paneNext = 0, s_paneLast = 0, s_holeDue = 0;
int s_paneTurn = 0, s_holeTurn = 0;

enum
{
	FALL_SNOW,
	FALL_SAND,
	FALL_DROP
};
struct Fallen
{
	V3 pos;
	float speed = 0, floor = 0, born = -100, down = 0, size = 0; // down: the time it reached the floor, 0 in the air
	int kind = FALL_SNOW;
	bool live = false;
};
Fallen s_fallen[MAX_FALLEN];
int s_fallenNext = 0;

void ForgetGlass()
{
	for (auto& p : s_pane)
		p = wxglass::Pane();
	for (auto& f : s_fallen)
		f = Fallen();
	s_paneNext = s_paneLast = s_holeDue = 0;
}

bool GlassBrush(const cl_entity_t* e)
{
	return e != nullptr && e->model != nullptr && e->model->type == mod_brush && e->curstate.solid == SOLID_BSP && (e->curstate.effects & EF_NODRAW) == 0 && e->curstate.renderamt >= 16 &&
		(e->curstate.rendermode == kRenderTransTexture || e->curstate.rendermode == kRenderTransAdd);
}

wxglass::Pane* FindPane(const cl_entity_t* e)
{
	wxglass::Pane* free_ = nullptr;
	for (auto& p : s_pane)
	{
		if (p.index == e->index && p.model == e->model)
			return &p;
		if (free_ == nullptr && (p.index == 0 || p.index == e->index || (!p.broken && s_time - p.seen > 30.0f)))
			free_ = &p;
	}
	if (free_ == nullptr)
		return nullptr;
	*free_ = wxglass::Pane();
	free_->index = e->index;
	free_->model = e->model;
	return free_;
}

void PaneBreaks(wxglass::Pane& p, bool watched, EngineTracer& tr)
{
	s_field.Ask(p.lo, p.hi);
	const V3 m = p.Middle();
	pmtrace_t t;
	tr.Line(V3(m.x, m.y, p.lo.z - 1.0f), V3(m.x, m.y, p.lo.z - Field::REACH), t);
	p.floor = t.startsolid ? p.lo.z : t.endpos[2];
	if (!watched || Level() <= 0 || (m - s_eye).Len() > HOLE_DIST)
		return;
	const float lying[3] = {s_lieSnow, s_lieSand, s_lieWater};
	for (int kind = FALL_SNOW; kind <= FALL_DROP; kind++)
		for (int n = p.Pieces(lying[kind]) / (Level() == 1 ? 3 : 1); n > 0; n--)
		{
			Fallen f;
			f.pos = V3(Rnd(p.lo.x, p.hi.x), Rnd(p.lo.y, p.hi.y), p.Lies() ? p.lo.z - 1.0f : Rnd(p.lo.z, p.lo.z + 4.0f));
			tr.Line(f.pos, f.pos - V3(0, 0, Field::REACH), t);
			if (t.startsolid || t.fraction >= 1.0f)
				continue;
			f.floor = t.endpos[2] + 0.3f;
			f.kind = kind;
			f.size = kind == FALL_SNOW ? Rnd(1.6f, 5.0f) : kind == FALL_SAND ? Rnd(2.5f, 6.0f) : 0.4f;
			f.born = s_time + Rnd(0.0f, 0.4f);
			f.live = true;
			s_fallen[s_fallenNext++ % MAX_FALLEN] = f;
		}
}

// All the panes the server tells of now, and those it does not any more.
void LookAtPanes(EngineTracer& tr)
{
	const float dt = Clamp(s_time - s_paneLast, 0.0f, 1.0f), falls = fmaxf(fmaxf(s_now.snow, s_now.rain), s_now.sand);
	s_paneLast = s_time;
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	int newest = me != nullptr ? me->curstate.messagenum : 0;
	for (int i = 1; i < 1024; i++) // 0 is the map
	{
		const physent_t* pe = gEngfuncs.pEventAPI->EV_GetPhysent(i);
		if (pe == nullptr)
			break;
		cl_entity_t* e = pe->info > 0 ? gEngfuncs.GetEntityByIndex(pe->info) : nullptr;
		if (e == nullptr)
			continue;
		newest = e->curstate.messagenum > newest ? e->curstate.messagenum : newest;
		if (!GlassBrush(e))
			continue;
		const V3 o(e->origin[0], e->origin[1], e->origin[2]);
		const V3 lo = o + V3(e->model->mins[0], e->model->mins[1], e->model->mins[2]), hi = o + V3(e->model->maxs[0], e->model->maxs[1], e->model->maxs[2]);
		if ((V3(Clamp(s_eye.x, lo.x, hi.x), Clamp(s_eye.y, lo.y, hi.y), Clamp(s_eye.z, lo.z, hi.z)) - s_eye).Len() > PANE_DIST)
			continue;
		wxglass::Pane* p = FindPane(e);
		if (p == nullptr)
			continue;
		p->lo = lo;
		p->hi = hi;
		if (p->Here(s_time, dt, falls))
			s_field.Ask(lo, hi);
		e->syncbase = p->Pack(s_lieSnow, s_lieWater, s_lieSand);
	}
	for (auto& p : s_pane)
	{
		if (p.index == 0 || p.broken || p.seen == s_time)
			continue;
		const cl_entity_t* e = gEngfuncs.GetEntityByIndex(p.index);
		const bool told = s_time - p.told < 2.0f;
		// still sent, but not solid or not drawn; or not sent though it stands where this player sees. From a camera behind him more is seen than is sent
		const bool changed = e != nullptr && e->model == p.model && newest - e->curstate.messagenum < 2 && !GlassBrush(e);
		const bool dropped = e == nullptr || newest - e->curstate.messagenum >= 2;
		Vector lo(p.lo.x, p.lo.y, p.lo.z), hi(p.hi.x, p.hi.y, p.hi.z);
		if (!changed && !(dropped && (told || (CL_IsThirdPerson() == 0 && 0 != gEngfuncs.pTriAPI->BoxInPVS((float*)&lo, (float*)&hi)))))
			continue;
		const bool watched = s_time - p.seen < 1.0f;
		if (p.Missing(s_time, dt))
			PaneBreaks(p, watched, tr);
	}
}

// Whether the sky is over a pane, or on one side of an upright one: one pane a frame.
void AskPane(EngineTracer& tr)
{
	wxglass::Pane* p = nullptr;
	for (auto& o : s_pane)
		if (o.index != 0 && !o.known && !o.broken && s_time - o.seen < 1.0f)
		{
			p = &o;
			break;
		}
	if (p == nullptr)
	{
		s_paneTurn = (s_paneTurn + 1) % MAX_PANES;
		p = &s_pane[s_paneTurn];
		if (p->index == 0 || p->broken || s_time - p->seen > 1.0f)
			return;
	}
	const V3 m = p->Middle();
	const float x = (p->hi.x - p->lo.x) * 0.5f, y = (p->hi.y - p->lo.y) * 0.5f;
	V3 from[2] = {V3(m.x, m.y, p->hi.z + 1.0f), V3()};
	int n = 1;
	if (!p->known)
		for (int i = 0; i < 4; i++)
		{
			const V3 a(m.x + (i & 1 ? 0.45f : -0.45f) * x, m.y + (i & 2 ? 0.45f : -0.45f) * y, p->hi.z + 1.0f);
			pmtrace_t t;
			tr.Line(a, V3(a.x, a.y, p->lo.z - 1.0f), t);
			const physent_t* pe = t.fraction < 1.0f && !t.startsolid ? gEngfuncs.pEventAPI->EV_GetPhysent(t.ent) : nullptr;
			if (pe != nullptr && pe->info == p->index && t.plane.normal[2] > 0.3f)
				p->flat += 0.25f;
		}
	if (!p->Lies()) // before it and behind it
	{
		const V3 side = x < y ? V3(x + 24.0f, 0, 0) : V3(0, y + 24.0f, 0);
		from[0] = m + side;
		from[1] = m - side;
		n = 2;
	}
	p->known = true;
	p->open = false;
	for (int i = 0; i < n && !p->open; i++)
	{
		V3 hit;
		bool sky = false, inside = false;
		p->open = tr.Trace(from[i], from[i] + V3(0, 0, Field::REACH), hit, sky, inside) && sky && !inside;
	}
}

bool HoleIn(const wxglass::Pane& p) { return p.index != 0 && p.broken && p.open && p.Lies() && (p.Middle() - s_eye).Len() < HOLE_DIST; }

// Once a frame, with the columns round the camera known.
void GlassFrame(EngineTracer& tr)
{
	if (s_time >= s_paneNext || s_paneNext > s_time + 1.0f)
	{
		s_paneNext = s_time + PANE_SCAN;
		LookAtPanes(tr);
	}
	AskPane(tr);

	const float dt = s_dt * g_flClientSlow;
	for (Fallen& f : s_fallen)
	{
		if (!f.live || s_time < f.born)
			continue;
		if (f.down > 0)
		{
			f.live = s_time - f.down < FALLEN_LIES;
			continue;
		}
		f.speed = fminf(f.speed + 800.0f * dt, f.kind == FALL_DROP ? 900.0f : f.kind == FALL_SNOW ? 420.0f : 330.0f);
		f.pos.z -= f.speed * dt;
		if (f.pos.z > f.floor)
			continue;
		f.pos.z = f.floor;
		f.down = s_time;
		if (f.kind != FALL_DROP)
			continue;
		f.live = false;
		Splash& s = s_splash[s_splashNext++ % MAX_SPLASHES];
		s = Splash();
		s.pos = f.pos;
		s.born = s_time;
	}

	// the rain that comes in through a hole splashes on the floor there
	if (Level() <= 0 || s_now.rain <= 0.02f || OthersFall())
		return;
	s_holeDue = fminf(s_holeDue + dt * 24.0f * s_now.rain, 1.0f);
	for (int i = 0; i < MAX_PANES && s_holeDue >= 1.0f; i++)
	{
		s_holeTurn = (s_holeTurn + 1) % MAX_PANES;
		const wxglass::Pane& p = s_pane[s_holeTurn];
		if (!HoleIn(p))
			continue;
		s_holeDue -= 1.0f;
		const V3 from(Rnd(p.lo.x, p.hi.x), Rnd(p.lo.y, p.hi.y), p.lo.z - 1.0f);
		pmtrace_t t;
		tr.Line(from, from - V3(0, 0, Field::REACH), t);
		if (t.startsolid || t.fraction >= 1.0f || t.plane.normal[2] < 0.6f)
			continue;
		Splash& s = s_splash[s_splashNext++ % MAX_SPLASHES];
		s = Splash();
		s.pos = V3(t.endpos[0], t.endpos[1], t.endpos[2] + 0.5f);
		s.born = s_time;
	}
}

void DrawFallen()
{
	float col[3];
	for (int kind = FALL_SNOW; kind <= FALL_DROP; kind++)
	{
		bool begun = false;
		for (const Fallen& f : s_fallen)
		{
			if (!f.live || f.kind != kind || s_time < f.born)
				continue;
			if (!begun)
			{
				if (!Bind(kind == FALL_DROP ? SPR_STREAK : SPR_BREATH, 0))
					break;
				if (kind == FALL_SAND)
					wxsand::Color(Lum(s_horizon), 1.0f, col);
				else
					AirColor(col, kind == FALL_SNOW ? 1.4f : 1.1f);
				gEngfuncs.pTriAPI->Begin(TRI_QUADS);
				begun = true;
			}
			if (f.down > 0)
			{
				const float r = f.size * 1.7f;
				Color(col, 0.75f * (1.0f - Smooth(0.5f, 1.0f, (s_time - f.down) / FALLEN_LIES)));
				Quad(f.pos + V3(0, 0, (f.pos - s_eye).Len() * 0.0012f), V3(r, 0, 0), V3(0, r, 0));
			}
			else if (kind == FALL_DROP)
			{
				Color(col, 0.55f);
				Quad(f.pos, s_right * f.size, V3(0, 0, 4));
			}
			else
			{
				Color(col, kind == FALL_SNOW ? 0.95f : 0.7f);
				Quad(f.pos, s_right * f.size, V3(0, 0, kind == FALL_SNOW ? f.size : f.size * 2.2f));
			}
		}
		if (begun)
			gEngfuncs.pTriAPI->End();
	}
}

// One sort of weather through every hole, where the rain's own columns do not show it already.
void DrawInHoles(int spr, float thick, float amount, double t, float speed, const float col[3], float alpha, float wide, float high)
{
	if (amount <= 0.02f || !Bind(spr, 0))
		return;
	gEngfuncs.pTriAPI->Begin(TRI_QUADS);
	for (const auto& p : s_pane)
	{
		if (!HoleIn(p))
			continue;
		const int n = wxglass::InHole(p, thick, amount * (Level() == 1 ? 0.33f : 1.0f));
		for (int i = 0; i < n; i++)
		{
			const V3 at = wxglass::DropInHole(p, i, t, speed, s_msg.seed ^ (uint32_t)spr);
			if (s_field.Shows(at))
				continue;
			Color(col, alpha);
			Quad(at, s_right * wide, V3(0, 0, high));
		}
	}
	gEngfuncs.pTriAPI->End();
}

void DrawHoles()
{
	float air[3], sand[3];
	AirColor(air, 1.2f);
	wxsand::Color(Lum(s_horizon), 1.1f, sand);
	DrawInHoles(SPR_STREAK, wxglass::RAIN_THICK, s_now.rain, s_rainT, wxglass::RAIN_SPEED, air, 0.4f, 0.35f, 13);
	DrawInHoles(SPR_FLAKE, wxglass::SNOW_THICK, s_now.snow, s_snowT, wxglass::SNOW_SPEED, air, 0.85f, 0.9f, 0.9f);
	DrawInHoles(SPR_STREAK, wxglass::SAND_THICK, s_now.sand, s_rainT, wxglass::SAND_SPEED, sand, 0.5f, 0.4f, 3);
}

// The game's own message: glass shattered here.
void GlassShatters(const V3& middle)
{
	for (auto& p : s_pane)
		if (p.index != 0 && !p.broken && (p.Middle() - middle).Len() < 12.0f)
			p.told = s_time;
}
