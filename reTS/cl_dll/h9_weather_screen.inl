// H9 weather, what lands on the lens of the view: a part of h9_weather.cpp, inside its namespace. The numbers are in h9_weather_screen_calc.h.
//
// Only while the camera is out under the open sky (its column of the rain's field is open at its height), in first person and in third person or
// a chase camera alike, more when it looks up and into the wind, as much as it falls. Under a roof nothing new lands and what is there dries off
// faster; under water it is washed off.
//
// Water is drawn as water: each bead is a small lens over a copy of the picture behind it (h9_screencopy.cpp), turning it over and bending it, a
// little darker at its edge, with a tiny glint; a wet streak bends the picture along it; acid rain leaves a soft blur where it sat; heavy rain
// blurs the whole view a little. Where no copy can be made (the web build, a framebuffer that cannot be copied) only the edges and glints show.
// Drawn flat over the picture of the world from CHud::Redraw, under every element of the HUD: nothing here touches the view, the view model or
// anything in the world. cl_h9_weather_screen: 0 none, 1 subtle (the default), 2 more.

cvar_t* s_cvScreen; // cl_h9_weather_screen

// the frames of sprites/h9/wx_lens.spr (modelling/make-weather-art.py)
enum LensFrame
{
	LF_LIGHT,    // a glint
	LF_RIM,      // a bead's edge, where no copy of the picture can be made
	LF_CRYSTAL,  // a small snow crystal
	LF_VIGNETTE, // the sand's dust, more towards the edges
	LF_SPECK     // a grain
};

wxscreen::Lens s_lens[wxscreen::MAX_LENS];
int s_lensNext = 0;
float s_lensAt = -1;               // the time it was last drawn
float s_lensOut = 0;               // how far the camera is out in it, eased, 0 to 1
float s_haze = 0;                  // the sand's haze, as alpha
float s_rainDue = 0, s_snowDue = 0, s_gritDue = 0;
float s_fizzAt = -100;             // the last fizz of acid rain
float s_burnAt = -100;             // the last time acid rain burnt this player (his health fell out in it)
int s_lastHealth = 0;
float s_lastYaw = 0, s_lastPitch = 0;
bool s_haveAngles = false;

void ForgetScreen()
{
	for (wxscreen::Lens& l : s_lens)
		l = wxscreen::Lens();
	s_lensNext = 0;
	s_lensAt = -1;
	s_lensOut = 0;
	s_haze = 0;
	s_rainDue = s_snowDue = s_gritDue = 0;
	s_fizzAt = s_burnAt = -100;
	s_haveAngles = false;
}

float ScreenLevel() { return s_cvScreen != nullptr ? Clamp(s_cvScreen->value, 0.0f, 2.0f) : 1.0f; }

// The camera is where the weather lands on it: out under the sky, not under water, not a spectator's map.
bool ScreenOut()
{
	if (ScreenLevel() < 0.5f || Hidden() || FromAbove() || s_wet)
		return false;
	return s_field.Falls(s_eye);
}

wxscreen::Lens& NewLens(int kind, float x, float y)
{
	// a free place first, else the oldest
	wxscreen::Lens* pick = nullptr;
	for (int i = 0; i < wxscreen::MAX_LENS && pick == nullptr; i++)
	{
		wxscreen::Lens& l = s_lens[(s_lensNext + i) % wxscreen::MAX_LENS];
		if (l.life <= 0)
		{
			pick = &l;
			s_lensNext = (s_lensNext + i + 1) % wxscreen::MAX_LENS;
		}
	}
	if (pick == nullptr)
		pick = &s_lens[s_lensNext++ % wxscreen::MAX_LENS];
	*pick = wxscreen::Lens();
	pick->kind = kind;
	pick->x = x;
	pick->y = y;
	pick->born = s_time;
	pick->seed = Rnd(0.0f, 1.0f);
	pick->squash = Rnd(0.82f, 1.15f);
	return *pick;
}

// A place for something to land: at random, seldom near the middle of the view (`edges`: grit, near the edges). False: this one does not land.
bool LandAt(float aspect, bool edges, float& x, float& y)
{
	x = Rnd(0.0f, aspect);
	y = Rnd(-0.02f, 1.0f);
	return Rnd(0.0f, 1.0f) < wxscreen::Keep(x, y, aspect, edges);
}

// How far the view faces into the wind (-1 to 1) times the wind's share of a gale, and which way across the screen the wind blows (screen heights a second).
void WindOnScreen(float& into, float& across)
{
	const float speed = sqrtf(s_now.windX * s_now.windX + s_now.windY * s_now.windY);
	if (speed < 1.0f)
	{
		into = across = 0;
		return;
	}
	const float wx_ = s_now.windX / speed, wy = s_now.windY / speed, strong = Smooth(20.0f, 260.0f, speed);
	const float fl = sqrtf(s_fwd.x * s_fwd.x + s_fwd.y * s_fwd.y) + 0.001f;
	into = -(wx_ * s_fwd.x + wy * s_fwd.y) / fl * strong;
	across = (wx_ * s_right.x + wy * s_right.y) * (0.6f + 1.6f * strong);
}

// A bead lands; on one already there it merges.
void LandBead(float x, float y, float r, bool acid, float life)
{
	wxscreen::Lens n;
	n.x = x;
	n.y = y;
	n.r = r;
	n.acid = acid;
	for (wxscreen::Lens& o : s_lens)
		if (o.life > 0 && o.kind == wxscreen::BEAD && !o.running && wxscreen::Touch(o, n))
		{
			wxscreen::Merge(o, n);
			o.life = fmaxf(o.life, (s_time - o.born) + life * 0.6f);
			return;
		}
	wxscreen::Lens& l = NewLens(wxscreen::BEAD, x, y);
	l.r = r;
	l.acid = acid;
	l.life = life;
}

void Etch(float x, float y, float r, float life)
{
	wxscreen::Lens& e = NewLens(wxscreen::ETCH, x, y);
	e.r = r;
	e.life = life;
}

void Fizz(float vol)
{
	if (s_time - s_fizzAt < 0.9f || s_cvVolume == nullptr || s_cvVolume->value <= 0)
		return;
	s_fizzAt = s_time;
	float at[3] = {s_eye.x, s_eye.y, s_eye.z};
	gEngfuncs.pEventAPI->EV_PlaySound(0, at, CHAN_STATIC, "h9/weather/acid_hiss.wav", vol * Clamp(s_cvVolume->value, 0.0f, 1.0f), 0, 0, gEngfuncs.pfnRandomLong(120, 150));
}

void ScreenFrame(float dt, float aspect)
{
	const bool out = ScreenOut();
	s_lensOut += ((out ? 1.0f : 0.0f) - s_lensOut) * Clamp(dt * 3.0f, 0.0f, 1.0f);
	if (s_wet || ScreenLevel() < 0.5f)
	{
		ForgetScreen(); // under water it is washed off; turned off, gone
		return;
	}
	const float level = ScreenLevel(), slow = dt * g_flClientSlow, most = (IsMatch() ? 0.6f : 1.0f) * level;
	float into, across;
	WindOnScreen(into, across);
	const bool acid = s_now.acid > 0.5f;

	// acid rain has just burnt him: a few more drops land, and the hiss is his own
	const int health = gHUD.m_Health.m_iHealth;
	if (acid && out && s_lastHealth > 0 && health > 0 && health < s_lastHealth)
	{
		s_burnAt = s_time;
		for (int i = 0; i < 3; i++)
		{
			float x, y;
			if (LandAt(aspect, false, x, y))
				LandBead(x, y, wxscreen::BeadRadius(1.0f, Rnd(0.6f, 1.0f)), true, Rnd(4.0f, 7.0f));
		}
	}
	s_lastHealth = health;

	if (out)
	{
		s_rainDue = fminf(s_rainDue + slow * wxscreen::RainRate(s_now.rain, s_fwd.z, into) * most, 8.0f);
		s_snowDue = fminf(s_snowDue + slow * wxscreen::SnowRate(s_now.snow, s_fwd.z, into) * most, 6.0f);
		s_gritDue = fminf(s_gritDue + slow * wxscreen::GritRate(s_now.sand, into) * most, 8.0f);
	}
	else
		s_rainDue = s_snowDue = s_gritDue = 0;
	s_haze = wxscreen::HazeStep(s_haze, wxscreen::HazeTarget(s_now.sand, s_lensOut) * (IsMatch() ? 0.5f : 1.0f) * Clamp(level, 0.0f, 1.5f), dt);

	for (; s_rainDue >= 1.0f; s_rainDue -= 1.0f)
	{
		float x, y;
		if (!LandAt(aspect, false, x, y))
			continue;
		const float r = wxscreen::BeadRadius(s_now.rain, Rnd(0.0f, 1.0f));
		LandBead(x, y, r, acid, Rnd(6.0f, 12.0f));
		if (s_now.rain > 0.6f && r > 0.004f && Rnd(0.0f, 1.0f) < 0.3f) // a hard drop bursts: a few droplets round it
			for (int k = 0; k < 3; k++)
				LandBead(x + Rnd(-3.5f, 3.5f) * r, y + Rnd(-3.5f, 3.5f) * r, r * Rnd(0.15f, 0.35f), acid, Rnd(3.0f, 7.0f));
		if (acid && r > 0.003f)
			Fizz(0.05f);
	}
	for (; s_snowDue >= 1.0f; s_snowDue -= 1.0f)
	{
		float x, y;
		if (!LandAt(aspect, false, x, y))
			continue;
		wxscreen::Lens& l = NewLens(wxscreen::FLAKE, x, y);
		l.r = Rnd(0.003f, 0.0085f) * (0.8f + 0.4f * s_now.snow);
		l.life = Rnd(2.0f, 4.0f) * (s_now.temp < -5.0f ? 1.5f : 1.0f);
	}
	for (; s_gritDue >= 1.0f; s_gritDue -= 1.0f)
	{
		float x, y;
		if (!LandAt(aspect, true, x, y))
			continue;
		wxscreen::Lens& l = NewLens(wxscreen::GRIT, x, y);
		l.r = Rnd(0.0007f, 0.0018f);
		const bool sticks = Rnd(0.0f, 1.0f) < 0.45f;
		l.life = sticks ? Rnd(2.0f, 6.0f) : Rnd(0.12f, 0.35f);
		l.vx = sticks ? 0.0f : across * Rnd(0.8f, 1.4f) + Rnd(-0.1f, 0.1f);
		l.vy = sticks ? 0.0f : Rnd(-0.04f, 0.15f);
	}

	// gravity across the lens, and the view's turn pushing what is heavy the other way
	float gx, gy;
	wxscreen::Gravity(s_right.z, s_up.z, gx, gy);
	const float yaw = atan2f(s_fwd.y, s_fwd.x), pitch = asinf(Clamp(s_fwd.z, -1.0f, 1.0f));
	float swayX = 0, swayY = 0;
	if (s_haveAngles && dt > 0.0005f)
	{
		float dyaw = yaw - s_lastYaw;
		dyaw -= 6.2831853f * floorf((dyaw + 3.1415927f) / 6.2831853f);
		swayX = Clamp(dyaw / dt, -8.0f, 8.0f) * 0.03f;                 // turning right, the beads lag to the left
		swayY = Clamp((pitch - s_lastPitch) / dt, -8.0f, 8.0f) * 0.03f; // looking up, they lag down
	}
	s_lastYaw = yaw;
	s_lastPitch = pitch;
	s_haveAngles = true;

	// under a roof what is there dries off faster
	const float dry = (1.0f - s_lensOut) * 1.5f * slow;
	for (wxscreen::Lens& l : s_lens)
	{
		if (l.life <= 0)
			continue;
		if (l.kind != wxscreen::ETCH)
			l.born -= dry;
		if (wxscreen::Gone(l, s_time, aspect))
		{
			if (l.acid && l.kind == wxscreen::BEAD && l.r > 0.0025f && s_time - l.born >= l.life)
				Etch(l.x, l.y, l.r * 1.2f, wxscreen::ETCH_LIFE * Rnd(0.7f, 1.1f)); // acid rain's mark, where it dried
			l.life = 0;
			continue;
		}
		const float px = l.x, py = l.y, pr = l.r;
		const int said = wxscreen::Step(l, s_time, slow, gx, gy, swayX, swayY);
		if (said == 2)
		{
			LandBead(px, py, pr * Rnd(0.25f, 0.4f), l.acid, Rnd(3.0f, 6.0f)); // a droplet left behind
			if (l.acid)
				Etch(px, py, pr * 0.8f, wxscreen::ETCH_LIFE * Rnd(0.5f, 0.8f));
		}
		if (said == 1 && l.acid)
			Fizz(0.05f);
		if (l.running) // a running bead takes up the still ones in its way
			for (wxscreen::Lens& o : s_lens)
				if (&o != &l && o.life > 0 && o.kind == wxscreen::BEAD && !o.running && wxscreen::Touch(l, o))
				{
					wxscreen::Merge(l, o);
					o.life = 0;
				}
	}
	// a flake half melted: its water stays as a bead under what is left of it
	for (wxscreen::Lens& l : s_lens)
		if (l.life > 0 && l.kind == wxscreen::FLAKE && l.hold < 0 && s_time - l.born >= l.life * 0.6f)
		{
			l.hold = 1;
			const float x = l.x, y = l.y, r = l.r * 0.55f;
			LandBead(x, y, r, false, Rnd(4.0f, 7.0f));
		}
}

// ---- drawing --------------------------------------------------------------------------------------------------------------------------------------

float s_sw = 1, s_sh = 1; // the screen, in the pixels the HUD draws in

// A quad on the screen from a picture's frame, in pixels, turned by `turn` radians.
void ScreenQuad(float cx, float cy, float hw, float hh, float turn = 0)
{
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	const float c = cosf(turn), s = sinf(turn);
	const float qx[4] = {-hw, hw, hw, -hw}, qy[4] = {-hh, -hh, hh, hh}, u[4] = {0, 1, 1, 0}, v[4] = {0, 0, 1, 1};
	for (int k = 0; k < 4; k++)
	{
		tri->TexCoord2f(u[k], v[k]);
		tri->Vertex3f(cx + qx[k] * c - qy[k] * s, cy + qx[k] * s + qy[k] * c, 0);
	}
}

// A streak from (x0, y0) to (x1, y1), in pixels, `w` wide.
void ScreenStreak(float x0, float y0, float x1, float y1, float w)
{
	const float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
	if (len < 0.5f)
		return;
	ScreenQuad((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, w, len * 0.5f + w * 0.5f, atan2f(dx, -dy) + 3.1415927f);
}

// A point of the screen and the point of the copied picture shown there.
void LensVertex(float x, float y, float sx, float sy, float shade, float a, const float tint[3])
{
	gEngfuncs.pTriAPI->Color4f(Clamp(shade * tint[0], 0, 1), Clamp(shade * tint[1], 0, 1), Clamp(shade * tint[2], 0, 1), Clamp(a, 0, 1));
	gEngfuncs.pTriAPI->TexCoord2f(Clamp(sx / s_sw, 0.0f, 1.0f), Clamp(1.0f - sy / s_sh, 0.0f, 1.0f));
	gEngfuncs.pTriAPI->Vertex3f(x, y, 0);
}

// A bead as a small lens: the picture behind it turned over and bent, a little darker at its edge. In pixels.
void DrawBead(const wxscreen::Lens& l, float a, float H, const float tint[3])
{
	const float R = l.r * H;
	if (R < 0.7f || a <= 0.004f)
		return;
	const float cx = l.x * H, cy = l.y * H, speed = sqrtf(l.vx * l.vx + l.vy * l.vy);
	// the way it is drawn out: down while it sits, along its way while it runs
	float ax = 0, ay = 1;
	if (l.running && speed > 0.001f)
	{
		ax = l.vx / speed;
		ay = l.vy / speed;
	}
	const float px = ay, py = -ax; // across it
	const float along = 1.0f + Clamp(speed / 0.25f, 0.0f, 1.0f) * 0.4f, across = l.squash;
	const int n = R < 2.5f ? 7 : R < 7.0f ? 12 : 18;
	const float rings[3] = {0.0f, 0.6f, 1.0f}, shade[3] = {1.0f, 0.96f, R < 2.5f ? 0.82f : 0.68f}, alpha[3] = {0.93f, 0.93f, 0.85f};
	auto point = [&](int ring, int k, bool lower) {
		const float ang = (float)k / n * 6.2831853f, c = cosf(ang), s = sinf(ang), rho = rings[ring];
		// a little more of it below its middle where the water hangs
		const float sag = lower && s > 0 ? 1.08f : 1.0f;
		const float lx = c * rho * R * across, ly = s * rho * R * along * sag;
		const float bend = wxscreen::Bend(rho) * R * 1.6f;
		const float bx = c * bend * across, by = s * bend * along;
		LensVertex(cx + lx * px + ly * ax, cy + lx * py + ly * ay, cx + bx * px + by * ax, cy + bx * py + by * ay, shade[ring], alpha[ring] * a, tint);
	};
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	tri->Begin(TRI_TRIANGLE_FAN);
	point(0, 0, false);
	for (int k = 0; k <= n; k++)
		point(1, k % n, true);
	tri->End();
	tri->Begin(TRI_QUAD_STRIP);
	for (int k = 0; k <= n; k++)
	{
		point(1, k % n, true);
		point(2, k % n, true);
	}
	tri->End();
}

// A wet streak where a bead has run: the picture along it shifted a little, as a thin film of water does.
void DrawTrail(const wxscreen::Lens& l, float now, float a, float H, const float tint[3])
{
	if (l.tn <= 0)
		return;
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	float x0 = l.x * H, y0 = l.y * H;
	const float w0 = l.r * H * 0.42f;
	tri->Begin(TRI_QUADS);
	for (int i = 0; i < l.tn; i++)
	{
		const float wet = wxscreen::TrailAt(now - l.tt[i]);
		if (wet <= 0.02f)
			break;
		const float x1 = l.tx[i] * H, y1 = l.ty[i] * H, dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
		if (len > 0.5f)
		{
			const float nx = -dy / len, ny = dx / len, w = w0 * (0.5f + 0.5f * wet), sh = w * 0.9f; // the film shows the other side of itself
			const float al = 0.55f * a * wet;
			LensVertex(x0 + nx * w, y0 + ny * w, x0 - nx * sh, y0 - ny * sh, 0.94f, al, tint);
			LensVertex(x1 + nx * w, y1 + ny * w, x1 - nx * sh, y1 - ny * sh, 0.94f, al, tint);
			LensVertex(x1 - nx * w, y1 - ny * w, x1 + nx * sh, y1 + ny * sh, 0.94f, al, tint);
			LensVertex(x0 - nx * w, y0 - ny * w, x0 + nx * sh, y0 + ny * sh, 0.94f, al, tint);
		}
		x0 = x1;
		y0 = y1;
	}
	tri->End();
}

// A soft blur of the picture over a round place, from a few shifted copies of it, fading to its edge. In pixels; `spread` how far they are shifted.
void DrawBlurSpot(float cx, float cy, float R, float spread, float a, const float tint[3])
{
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	const float off[4][2] = {{1, 0.6f}, {-1, -0.6f}, {0.6f, -1}, {-0.6f, 1}};
	for (const auto& o : off)
	{
		tri->Begin(TRI_TRIANGLE_FAN);
		LensVertex(cx, cy, cx + o[0] * spread, cy + o[1] * spread, 1.0f, a, tint);
		for (int k = 0; k <= 10; k++)
		{
			const float ang = (float)(k % 10) / 10 * 6.2831853f, x = cx + cosf(ang) * R, y = cy + sinf(ang) * R;
			LensVertex(x, y, x + o[0] * spread, y + o[1] * spread, 1.0f, 0.0f, tint);
		}
		tri->End();
	}
}

void DrawScreen()
{
	const float now = gEngfuncs.GetClientTime();
	const float H = (float)ScreenHeight, aspect = (float)ScreenWidth / fmaxf(H, 1.0f);
	s_sw = fmaxf((float)ScreenWidth, 1.0f);
	s_sh = fmaxf(H, 1.0f);
	if (s_lensAt < 0 || now < s_lensAt || !s_have)
		ForgetScreen();
	const float dt = s_lensAt < 0 ? 0.0f : Clamp(now - s_lensAt, 0.0f, 0.1f);
	s_lensAt = now;
	if (!s_have || !s_sky || Hidden())
		return;
	ScreenFrame(dt, aspect);

	bool any = false, water = false;
	for (const wxscreen::Lens& l : s_lens)
		if (l.life > 0)
		{
			any = true;
			water = water || l.kind == wxscreen::BEAD || l.kind == wxscreen::ETCH;
		}
	const float blur = wxscreen::Blur(s_now.rain, s_lensOut) * Clamp(ScreenLevel(), 0.0f, 1.5f) * (IsMatch() ? 0.5f : 1.0f);
	if (!any && s_haze <= 0.004f && blur <= 0.004f)
		return;

	triangleapi_t* tri = gEngfuncs.pTriAPI;
	float sand[3], light[3];
	wxsand::Color(Lum(s_horizon), 1.0f, sand);
	AirColor(light, 1.4f);
	const float clear[3] = {1.0f, 1.0f, 1.0f}, green[3] = {0.9f, 1.0f, 0.84f}, etched[3] = {0.97f, 1.0f, 0.95f};

	// sand: a warm haze that dulls the picture, before the copy is taken so that the water on the lens shows it too
	if (s_haze > 0.004f && gEngfuncs.pfnFillRGBABlend != nullptr)
		gEngfuncs.pfnFillRGBABlend(0, 0, ScreenWidth, ScreenHeight, (int)(sand[0] * 255), (int)(sand[1] * 255), (int)(sand[2] * 255), (int)(s_haze * 255));
	// acid rain's burn: a faint green pulse
	const float burnt = 1.0f - Smooth(0.0f, 0.45f, s_time - s_burnAt);
	if (burnt > 0 && gEngfuncs.pfnFillRGBABlend != nullptr)
		gEngfuncs.pfnFillRGBABlend(0, 0, ScreenWidth, ScreenHeight, 120, 210, 60, (int)(24 * burnt));

	tri->RenderMode(kRenderTransAlpha);
	tri->CullFace(TRI_NONE);
	const bool copied = (water || blur > 0.004f) && H9ScreenCopy_Grab();
	if (copied && H9ScreenCopy_Bind())
	{
		// heavy rain: the whole view a little blurred
		if (blur > 0.004f)
		{
			const float off[4][2] = {{1.6f, 0.8f}, {-1.6f, -0.8f}, {0.8f, -1.6f}, {-0.8f, 1.6f}};
			for (const auto& o : off)
			{
				tri->Begin(TRI_QUADS);
				LensVertex(0, 0, o[0], o[1], 1.0f, blur * 0.3f, clear);
				LensVertex(s_sw, 0, s_sw + o[0], o[1], 1.0f, blur * 0.3f, clear);
				LensVertex(s_sw, s_sh, s_sw + o[0], s_sh + o[1], 1.0f, blur * 0.3f, clear);
				LensVertex(0, s_sh, o[0], s_sh + o[1], 1.0f, blur * 0.3f, clear);
				tri->End();
			}
		}
		for (const wxscreen::Lens& l : s_lens) // acid rain's etched blur where a bead sat
			if (l.life > 0 && l.kind == wxscreen::ETCH)
				DrawBlurSpot(l.x * H, l.y * H, l.r * H * 1.2f, 1.8f, 0.3f * wxscreen::Alpha(l, now), etched);
		for (const wxscreen::Lens& l : s_lens) // wet streaks
			if (l.life > 0 && l.kind == wxscreen::BEAD)
				DrawTrail(l, now, wxscreen::Alpha(l, now), H, l.acid ? green : clear);
		for (const wxscreen::Lens& l : s_lens) // the beads
			if (l.life > 0 && l.kind == wxscreen::BEAD)
				DrawBead(l, wxscreen::Alpha(l, now), H, l.acid ? green : clear);
		H9ScreenCopy_Unbind();
	}
	else if (water && Bind(SPR_LENS, LF_RIM))
	{
		// no copy of the picture: the beads' edges alone, faint
		const float dark[3] = {light[0] * 0.25f, light[1] * 0.25f, light[2] * 0.25f};
		tri->Begin(TRI_QUADS);
		for (const wxscreen::Lens& l : s_lens)
		{
			if (l.life <= 0 || l.kind != wxscreen::BEAD || l.r * H < 1.5f)
				continue;
			Color(dark, 0.3f * wxscreen::Alpha(l, now));
			ScreenQuad(l.x * H, l.y * H, l.r * H * l.squash, l.r * H);
		}
		tri->End();
	}
	// the glint of light in a bead
	if (water && Bind(SPR_LENS, LF_LIGHT))
	{
		tri->Begin(TRI_QUADS);
		const float white[3] = {Clamp(light[0] * 1.3f, 0, 1), Clamp(light[1] * 1.3f, 0, 1), Clamp(light[2] * 1.3f, 0, 1)};
		for (const wxscreen::Lens& l : s_lens)
		{
			const float R = l.r * H;
			if (l.life <= 0 || l.kind != wxscreen::BEAD || R < 2.5f)
				continue;
			Color(white, 0.5f * wxscreen::Alpha(l, now));
			ScreenQuad(l.x * H - R * 0.3f * l.squash, l.y * H - R * 0.34f, R * 0.16f, R * 0.16f);
		}
		tri->End();
	}
	// snow: small soft flakes, fading as they melt into the bead under them
	for (int f = 0; f < 5; f++)
	{
		if (!(f < 4 ? Bind(SPR_FLAKE, f) : Bind(SPR_LENS, LF_CRYSTAL)))
			continue;
		tri->Begin(TRI_QUADS);
		for (const wxscreen::Lens& l : s_lens)
		{
			if (l.life <= 0 || l.kind != wxscreen::FLAKE || (int)(l.seed * 5.0f) != f)
				continue;
			const float melt = wxscreen::Melt(l, now), R = l.r * H * (1.0f - 0.45f * melt);
			Color(light, 0.55f * wxscreen::Alpha(l, now) * (1.0f - melt));
			ScreenQuad(l.x * H, l.y * H, R, R, l.seed * 9.0f);
		}
		tri->End();
	}
	// sand: the dust settles towards the edges, and a few fine grains
	if (s_haze > 0.004f && Bind(SPR_LENS, LF_VIGNETTE))
	{
		tri->Begin(TRI_QUADS);
		Color(sand, s_haze * 1.3f);
		ScreenQuad(s_sw * 0.5f, s_sh * 0.5f, s_sw * 0.5f, s_sh * 0.5f);
		tri->End();
	}
	if (Bind(SPR_LENS, LF_SPECK))
	{
		tri->Begin(TRI_QUADS);
		const float dark[3] = {sand[0] * 0.5f, sand[1] * 0.45f, sand[2] * 0.4f};
		for (const wxscreen::Lens& l : s_lens)
		{
			if (l.life <= 0 || l.kind != wxscreen::GRIT)
				continue;
			const float speed = sqrtf(l.vx * l.vx + l.vy * l.vy), R = fmaxf(l.r * H, 0.8f);
			const float* c = speed > 0.05f ? sand : dark;
			Color(c, 0.5f * wxscreen::Alpha(l, now));
			if (speed > 0.05f)
				ScreenStreak(l.x * H, l.y * H, (l.x - l.vx * 0.04f) * H, (l.y - l.vy * 0.04f) * H, R);
			else
				ScreenQuad(l.x * H, l.y * H, R, R, l.seed * 6.0f);
		}
		tri->End();
	}
	tri->Color4f(1, 1, 1, 1);
	tri->CullFace(TRI_FRONT);
	tri->RenderMode(kRenderNormal);
}
