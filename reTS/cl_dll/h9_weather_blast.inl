// ---- the ground under a big gun's shot (part of h9_weather.cpp) -----------------------------------------------------------------------------------
// The blast of a tank's or an artillery piece's gun goes over the ground under its muzzle and lifts what lies there: snow in white puffs, a
// puddle in rings and a spray, sand and dry ground in dust; wet ground gives a low spray and no dust. The server (mp.dll h9_vehicle.cpp,
// st_tank_blast) sends H9Blast: the ground's point, the gun's heading and how strong. The ground is asked as a foot asks it (h9_weather_ground.inl).

const int BLAST_RAYS = 12;            // directions it goes out in
const float BLAST_REACH = 210.0f;     // units, at strength 1
int s_blastDust = 0, s_blastSmoke = 0;

void BlastPuff(const V3& at, const V3& vel, int sprite, float scale, float alpha, float life, int r, int g, int b)
{
	float pos[3] = {at.x, at.y, at.z}, dir[3] = {vel.x, vel.y, vel.z};
	TEMPENTITY* t = sprite ? gEngfuncs.pEfxAPI->R_TempSprite(pos, dir, scale, sprite, kRenderTransAlpha, kRenderFxNone, alpha, life, FTENT_FADEOUT) : nullptr;
	if (t == nullptr)
		return;
	t->entity.curstate.rendercolor.r = r;
	t->entity.curstate.rendercolor.g = g;
	t->entity.curstate.rendercolor.b = b;
	t->entity.curstate.framerate = 12;
}

void BlastRing(const V3& at, float size)
{
	Splash& r = s_splash[s_splashNext++ % MAX_SPLASHES];
	r = Splash();
	r.pos = at + V3(0, 0, 0.3f);
	r.born = s_time;
	r.ring = true;
	r.size = size;
}

void BlastDrop(const V3& at, const V3& vel, float size)
{
	Splash& q = s_splash[s_splashNext++ % MAX_SPLASHES];
	q = Splash();
	q.pos = at;
	q.vel = vel;
	q.born = s_time;
	q.drop = true;
	q.size = size;
}

void GroundBlast(const V3& middle, float yaw, float strength)
{
	EngineTracer tr;
	if (!s_blastDust)
	{
		s_blastDust = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/steam1.spr");
		s_blastSmoke = gEngfuncs.pEventAPI->EV_FindModelIndex("sprites/h9/st_smoke.spr");
		if (!s_blastSmoke)
			s_blastSmoke = s_blastDust;
	}
	const float k = Clamp(strength, 0.1f, 2.5f), root = sqrtf(k), reach = BLAST_REACH * root;
	const bool water = SplashesOn();
	for (int i = 0; i < BLAST_RAYS; i++)
	{
		// stronger the way the gun points
		const float a = i * 6.2831853f / BLAST_RAYS + Rnd(-0.2f, 0.2f), ahead = 0.75f + 0.25f * cosf(a - yaw);
		const V3 out(cosf(a), sinf(a), 0);
		for (int step = 0; step < 2; step++)
		{
			const float far = reach * ahead * (step == 0 ? 0.3f : 0.75f);
			const V3 from = middle + out * far + V3(0, 0, 40);
			pmtrace_t t;
			tr.Line(from, from - V3(0, 0, 90), t);
			if (t.startsolid || t.fraction >= 1.0f || t.plane.normal[2] < 0.6f)
				continue;
			const V3 at(t.endpos[0], t.endpos[1], t.endpos[2]);
			const bool open = s_field.Shows(at + V3(0, 0, 4), FOOT_SLACK);
			const int lies = wxground::FootAcross(at.x, at.y, false, at.x, at.y, open, s_lieSnow, s_lieSand, GroundShown() ? s_lieWater : 0.0f, 0);
			const float push = (step == 0 ? 170.0f : 90.0f) * root * ahead;
			if (lies == wxground::FOOT_PUDDLE)
			{
				if (!water)
					continue;
				BlastRing(at, (step == 0 ? 2.6f : 1.8f) * root);
				for (int d = 0; d < 3; d++)
					BlastDrop(at + V3(0, 0, 1), out * (push * Rnd(0.5f, 1.1f)) + V3(0, 0, Rnd(90, 190) * root), Rnd(0.8f, 1.4f));
				continue;
			}
			if (lies == wxground::FOOT_SNOW)
			{
				BlastPuff(at + V3(0, 0, 8), out * push + V3(0, 0, Rnd(18, 46)), s_blastDust, Rnd(0.9f, 1.4f) * root, 0.55f, Rnd(0.9f, 1.5f), 236, 241, 250);
				continue;
			}
			if (open && s_lieWater > 0.25f)
			{
				// wet, with no puddle here: a little spray and no dust
				if (water && step == 0)
					BlastDrop(at + V3(0, 0, 1), out * push + V3(0, 0, Rnd(50, 110)), 0.7f);
				continue;
			}
			const bool sand = lies == wxground::FOOT_SAND;
			BlastPuff(at + V3(0, 0, 8), out * push + V3(0, 0, Rnd(12, 34)), step == 0 ? s_blastSmoke : s_blastDust, Rnd(0.8f, 1.2f) * root, sand ? 0.5f : 0.34f,
				Rnd(1.0f, 1.8f), sand ? 214 : 168, sand ? 186 : 154, sand ? 140 : 134);
		}
	}
}
// ---- end the ground under a big gun's shot ---------------------------------------------------------------------------------------------------------
