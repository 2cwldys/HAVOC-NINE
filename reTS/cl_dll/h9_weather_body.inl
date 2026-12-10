// H9 weather, what gathers on people and creatures: a part of h9_weather.cpp, inside its namespace.
//
// Snow and wetness on a model are the renderer's (h9_newrenderer with h9_nr_wetmodels, gl_nrground.c). How much of both is on each body is kept here, from what
// this game sees: whether the sky is over it, what falls, how it moves. The amount goes to the renderer in the entity's syncbase, which the engine does not
// use. What falls off, the drops on shoulders and the drips are drawn here. Nobody who is cloaked or drawn translucent has any of it.

const int MAX_BODIES = 96;
const int BODY_TRACES = 4;          // a frame: whether the sky is over somebody
const float BODY_ASK = 0.3f;        // seconds between two questions about one
const float FLECK_DIST = 600.0f;    // of the camera
const int MAX_FLECKS = 128;

struct
{
	cvar_t *on, *renderer;
} s_wetCv; // null in a renderer without them

wxbody::Body s_bodies[MAX_BODIES];
int s_bodyTurn = 0;

struct Fleck
{
	V3 pos, vel;
	float born = -10, life = 0, size = 0;
	bool drip = false;
};
Fleck s_fleck[MAX_FLECKS];
int s_fleckNext = 0;

void FindBodies()
{
	s_wetCv.on = gEngfuncs.pfnGetCvarPointer("h9_nr_wetmodels");
	s_wetCv.renderer = gEngfuncs.pfnGetCvarPointer("h9_newrenderer");
}

void ForgetBodies()
{
	for (auto& b : s_bodies)
		b = wxbody::Body();
	for (auto& f : s_fleck)
		f = Fleck();
}

bool BodiesShown()
{
	return s_have && s_sky && s_gnd.weather != nullptr && s_wetCv.on != nullptr && s_wetCv.on->value > 0 && s_wetCv.renderer != nullptr && s_wetCv.renderer->value >= 1.0f;
}

bool Solid(const cl_entity_t* ent) { return ent->curstate.rendermode == kRenderNormal && (ent->curstate.effects & EF_NODRAW) == 0; }

wxbody::Body* FindBody(int index)
{
	for (auto& b : s_bodies)
		if (b.index == index)
			return &b;
	return nullptr;
}

// The body of this entity; another model in its place begins without any. null: more of them than places.
wxbody::Body* TakeBody(int index, const void* model)
{
	wxbody::Body* b = FindBody(index);
	if (b == nullptr)
	{
		for (auto& o : s_bodies)
			if (o.index == 0 || s_time - o.seen > 60.0f || o.seen > s_time + 1.0f)
			{
				b = &o;
				break;
			}
		if (b == nullptr)
			return nullptr;
		*b = wxbody::Body();
		b->index = index;
	}
	if (model != nullptr)
	{
		if (b->model != nullptr && b->model != model)
			b->Clear();
		b->model = model;
	}
	return b;
}

void MoveBody(wxbody::Body& b, const V3& at)
{
	b.around.snow = s_now.snow;
	b.around.rain = s_now.rain;
	b.around.sand = OthersFall() ? 0.0f : s_now.sand; // the sand that flies (SandFlies)
	b.around.temp = s_now.temp;
	b.Go(at, s_time);
}

float Packed(const wxbody::Body& b) { return b.known ? b.cover.Pack(IsMatch() ? wxbody::MATCH_MOST : 1.0f) : 0.0f; }

// A place on the upper part of the body (`low` false: anywhere on it), from its bones.
bool BonePlace(const studiohdr_t* h, float (*bones)[3][4], const V3& at, bool low, V3& out)
{
	float lo = 1e9f, hi = -1e9f;
	for (int i = 0; i < h->numbones; i++)
	{
		lo = fminf(lo, bones[i][2][3]);
		hi = fmaxf(hi, bones[i][2][3]);
	}
	for (int tries = 0; tries < 8; tries++)
	{
		const int i = gEngfuncs.pfnRandomLong(0, h->numbones - 1);
		out = V3(bones[i][0][3], bones[i][1][3], bones[i][2][3]);
		if ((low || out.z > Lerp(lo, hi, 0.74f)) && (out - at).Len() < 90.0f)
			return true;
	}
	return false;
}

void ThrowFleck(const V3& pos, const V3& vel, float life, float size, bool drip)
{
	Fleck& f = s_fleck[s_fleckNext++ % MAX_FLECKS];
	f.pos = pos;
	f.vel = vel;
	f.born = s_time;
	f.life = life;
	f.size = size;
	f.drip = drip;
}

// What comes off it and falls on it, with its bones in the world.
void BodyFlecks(wxbody::Body& b, const studiohdr_t* h, float (*bones)[3][4])
{
	const int level = Level();
	if (level <= 0 || s_wet || h->numbones <= 0 || (b.at - s_eye).Len() > FLECK_DIST)
	{
		b.flakes = b.drops = 0;
		return;
	}
	V3 p;
	for (; b.flakes >= 1.0f; b.flakes -= 1.0f)
		if ((level > 1 || Rnd(0, 1) < 0.33f) && BonePlace(h, bones, b.at, false, p))
			ThrowFleck(p + V3(Rnd(-5, 5), Rnd(-5, 5), Rnd(1, 6)), V3(Rnd(-20, 20) + s_now.windX * 0.2f, Rnd(-20, 20) + s_now.windY * 0.2f, Rnd(0, 28)), Rnd(0.6f, 1.1f), Rnd(0.35f, 0.8f), false);

	const bool hit = b.around.open && s_now.rain > 0.02f && !OthersFall();
	const bool drips = !b.around.open && b.inside < 12.0f && b.cover.water > 0.2f;
	b.drops = hit || drips ? fminf(b.drops + s_dt * g_flClientSlow * (level == 1 ? 0.33f : 1.0f) * (hit ? 16.0f * s_now.rain : 7.0f * b.cover.water), 3.0f) : 0.0f;
	for (; b.drops >= 1.0f; b.drops -= 1.0f)
	{
		if (!BonePlace(h, bones, b.at, drips, p))
			continue;
		if (drips)
		{
			ThrowFleck(p + V3(Rnd(-4, 4), Rnd(-4, 4), -2), V3(0, 0, -20), 0.4f, 0.28f, true);
			continue;
		}
		Splash& s = s_splash[s_splashNext++ % MAX_SPLASHES];
		s = Splash();
		s.pos = p + V3(Rnd(-4, 4), Rnd(-4, 4), 3.5f);
		s.born = s_time;
		s.size = 0.5f;
	}
}

// Somebody the studio renderer is about to draw.
void CoverBody(cl_entity_t* ent, const void* header, float (*bones)[3][4], bool player)
{
	if (ent == nullptr || ent == gEngfuncs.GetViewModel())
		return;
	ent->syncbase = 0;
	if (!BodiesShown() || header == nullptr || ent->index <= 0)
		return;
	if (ent->curstate.movetype == MOVETYPE_FOLLOW) // worn or carried: as its wearer
	{
		const cl_entity_t* on = ent->curstate.aiment > 0 ? gEngfuncs.GetEntityByIndex(ent->curstate.aiment) : nullptr;
		ent->syncbase = on != nullptr && Solid(on) ? on->syncbase : 0.0f;
		return;
	}
	wxbody::Body* b = FindBody(ent->index);
	if (!Solid(ent))
	{
		if (b != nullptr)
			b->Clear();
		return;
	}
	// a creature that died goes on as it was
	if (!player && ent->curstate.movetype != MOVETYPE_STEP && (b == nullptr || b->model != header))
		return;
	b = TakeBody(ent->index, header);
	if (b == nullptr)
		return;
	const bool again = b->drawn == s_time; // a second pass over the same model
	const cl_entity_t* me = gEngfuncs.GetLocalPlayer();
	const bool own = player && me != nullptr && ent->index == me->index;
	if (player && !own)
	{
		const bool dead = ent->curstate.solid == SOLID_NOT;
		if (b->dead && !dead)
			b->Clear();
		b->dead = dead;
	}
	if (!own) // BodiesFrame moves this player
		MoveBody(*b, V3(ent->origin[0], ent->origin[1], ent->origin[2] + (player ? 0.0f : 36.0f)));
	ent->syncbase = Packed(*b);
	if (own && CL_IsThirdPerson() == 0) // nothing in front of his own eyes
		b->flakes = b->drops = 0;
	else if (!again)
		BodyFlecks(*b, (const studiohdr_t*)header, bones);
	b->drawn = s_time;
}

// Once a frame: this player, whatever the camera shows, and the questions about the sky.
void BodiesFrame(const struct ref_params_s* pparams, EngineTracer& tr)
{
	cl_entity_t *me = gEngfuncs.GetLocalPlayer(), *hands = gEngfuncs.GetViewModel();
	if (hands != nullptr)
		hands->syncbase = 0;
	if (!BodiesShown())
		return;
	if (me != nullptr && me->index > 0 && g_iUser1 == 0)
	{
		wxbody::Body* b = TakeBody(me->index, nullptr);
		me->syncbase = 0;
		if (b != nullptr && !Solid(me))
			b->Clear();
		else if (b != nullptr)
		{
			const bool dead = pparams->health <= 0;
			if (b->dead && !dead)
				b->Clear();
			b->dead = dead;
			MoveBody(*b, V3(pparams->simorg[0], pparams->simorg[1], pparams->simorg[2]));
			me->syncbase = Packed(*b);
			if (hands != nullptr) // wet, never white: the hands are in front of the eyes
			{
				wxbody::Cover wet;
				wet.water = b->known ? b->cover.water : 0.0f;
				hands->syncbase = wet.Pack(1.0f);
			}
		}
	}

	int left = BODY_TRACES;
	for (int i = 0; i < MAX_BODIES && left > 0; i++)
	{
		wxbody::Body& b = s_bodies[(s_bodyTurn + i) % MAX_BODIES];
		if (b.index == 0 || s_time - b.seen > 1.0f || (s_time >= b.asked && s_time - b.asked < BODY_ASK))
			continue;
		V3 hit;
		bool sky = false, inside = false;
		const bool met = tr.Trace(b.at + V3(0, 0, 8), b.at + V3(0, 0, 8 + Field::REACH), hit, sky, inside);
		b.Answer(met && sky && !inside, s_time);
		left--;
	}
	s_bodyTurn = (s_bodyTurn + 7) % MAX_BODIES;

	const float dt = s_dt * g_flClientSlow, drag = expf(-2.5f * dt);
	for (Fleck& f : s_fleck)
	{
		if (s_time - f.born > f.life || s_time < f.born)
			continue;
		if (f.drip)
			f.vel.z -= 500.0f * dt;
		else
			f.vel = f.vel * drag + V3(s_now.windX * 0.4f, s_now.windY * 0.4f, -55) * (1.0f - drag);
		f.pos = f.pos + f.vel * dt;
	}
}

void DrawFlecks()
{
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	float col[3];
	for (int kind = 0; kind < 5; kind++) // the four flakes, the drip
	{
		bool begun = false;
		for (int i = 0; i < MAX_FLECKS; i++)
		{
			const Fleck& f = s_fleck[i];
			const float t = f.life > 0 ? (s_time - f.born) / f.life : 1.0f;
			if (t < 0 || t >= 1.0f || (f.drip ? 4 : i & 3) != kind)
				continue;
			if (!begun)
			{
				if (!Bind(f.drip ? SPR_STREAK : SPR_FLAKE, f.drip ? 0 : kind))
					return;
				AirColor(col, f.drip ? 1.1f : 1.5f);
				tri->Begin(TRI_QUADS);
				begun = true;
			}
			Color(col, (f.drip ? 0.5f : 0.85f) * (1.0f - Smooth(0.6f, 1.0f, t)));
			Quad(f.pos, s_right * f.size, f.drip ? V3(0, 0, 1.6f) : s_up * f.size);
		}
		if (begun)
			tri->End();
	}
}

// A blow at this place: whoever stands there loses a part of his snow.
void HitBody(const V3& at)
{
	wxbody::Body* near_ = nullptr;
	float best = 1e9f;
	for (auto& b : s_bodies)
	{
		const V3 d = b.at - at;
		const float side = d.x * d.x + d.y * d.y;
		if (b.index != 0 && s_time - b.seen < 0.5f && side < 40.0f * 40.0f && fabsf(d.z) < 60.0f && side < best)
		{
			best = side;
			near_ = &b;
		}
	}
	if (near_ != nullptr)
		near_->flakes = fminf(near_->flakes + near_->cover.Jolt(0.35f) * 70.0f, 24.0f);
}
