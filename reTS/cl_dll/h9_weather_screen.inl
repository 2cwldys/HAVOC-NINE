// H9 weather, what lands on the player's own screen: a part of h9_weather.cpp, inside its namespace. The numbers are in h9_weather_screen_calc.h.
//
// Only while the eye is out under the open sky (its column of the rain's field is open at the eye's height), more when it looks up and into the wind,
// none indoors, under water, in third person or from a spectator's chase camera. What has landed stays and fades after the player goes in. Drawn flat over
// the picture of the world from CHud::Redraw, under every element of the HUD: nothing here touches the view, the view model or anything in the world.
// cl_h9_weather_screen 0 turns it off.

cvar_t* s_cvScreen; // cl_h9_weather_screen

wxscreen::Lens s_lens[wxscreen::MAX_LENS];
int s_lensNext = 0;
float s_lensAt = -1;               // the time it was last drawn
float s_lensOut = 0;               // how far the eye is out in it, eased, 0 to 1
float s_rainDue = 0, s_snowDue = 0, s_gritDue = 0;
float s_fizzAt = -100;             // the last fizz of acid rain

void ForgetScreen()
{
	for (wxscreen::Lens& l : s_lens)
		l = wxscreen::Lens();
	s_lensNext = 0;
	s_lensAt = -1;
	s_lensOut = 0;
	s_rainDue = s_snowDue = s_gritDue = 0;
	s_fizzAt = -100;
}

// The eye is where the weather lands on it: out under the sky, in first person or a free or in-eye camera, not under water.
bool ScreenOut()
{
	if (s_cvScreen == nullptr || s_cvScreen->value < 0.5f || Hidden() || s_wet || CL_IsThirdPerson() != 0 || g_iUser1 == 1 || g_iUser1 == 2)
		return false;
	return s_field.Falls(s_eye);
}

wxscreen::Lens& NewLens(int kind, float aspect)
{
	wxscreen::Lens& l = s_lens[s_lensNext++ % wxscreen::MAX_LENS];
	l = wxscreen::Lens();
	l.kind = kind;
	l.x = Rnd(0.0f, aspect);
	l.y = Rnd(0.0f, 1.0f);
	l.born = s_time;
	l.seed = Rnd(0.0f, 1.0f);
	return l;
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

void ScreenFrame(float dt, float aspect)
{
	const bool out = ScreenOut();
	s_lensOut += ((out ? 1.0f : 0.0f) - s_lensOut) * Clamp(dt * 4.0f, 0.0f, 1.0f);
	if (s_wet || s_cvScreen == nullptr || s_cvScreen->value < 0.5f)
	{
		ForgetScreen(); // under water it is washed off; turned off, gone
		return;
	}
	float into, across;
	WindOnScreen(into, across);
	const float slow = dt * g_flClientSlow;
	if (out)
	{
		const float most = IsMatch() ? 0.6f : 1.0f;
		s_rainDue = fminf(s_rainDue + slow * wxscreen::RainRate(s_now.rain, s_fwd.z, into) * most, 6.0f);
		s_snowDue = fminf(s_snowDue + slow * wxscreen::SnowRate(s_now.snow, s_fwd.z, into) * most, 6.0f);
		s_gritDue = fminf(s_gritDue + slow * wxscreen::GritRate(s_now.sand, into) * most, 12.0f);
	}
	else
		s_rainDue = s_snowDue = s_gritDue = 0;
	const bool acid = s_now.acid > 0.5f;
	for (; s_rainDue >= 1.0f; s_rainDue -= 1.0f)
	{
		wxscreen::Lens& l = NewLens(wxscreen::DROP, aspect);
		l.r = wxscreen::DropRadius(s_now.rain, Rnd(0.0f, 1.0f));
		l.hold = wxscreen::HoldFor(l.r, Rnd(0.0f, 1.0f));
		l.life = Rnd(2.5f, 6.0f);
		l.acid = acid;
	}
	for (; s_snowDue >= 1.0f; s_snowDue -= 1.0f)
	{
		wxscreen::Lens& l = NewLens(wxscreen::FLAKE, aspect);
		l.r = Rnd(0.010f, 0.024f);
		l.life = Rnd(1.8f, 3.6f) * (s_now.temp < -5.0f ? 1.4f : 1.0f);
	}
	for (; s_gritDue >= 1.0f; s_gritDue -= 1.0f)
	{
		wxscreen::Lens& l = NewLens(wxscreen::GRIT, aspect);
		l.r = Rnd(0.004f, 0.011f);
		l.life = Rnd(0.15f, 0.45f);
		l.vx = across * Rnd(0.7f, 1.3f) + Rnd(-0.15f, 0.15f);
		l.vy = Rnd(-0.05f, 0.25f);
	}
	bool fizz = false;
	for (wxscreen::Lens& l : s_lens)
	{
		if (wxscreen::Gone(l, s_time, aspect))
		{
			l.life = 0;
			continue;
		}
		if (wxscreen::Step(l, s_time, slow) && l.acid)
			fizz = true;
	}
	// acid rain fizzes faintly as a drop begins to run, at most every second and a half
	if (fizz && s_time - s_fizzAt > 1.5f && s_cvVolume != nullptr && s_cvVolume->value > 0)
	{
		s_fizzAt = s_time;
		float at[3] = {s_eye.x, s_eye.y, s_eye.z};
		gEngfuncs.pEventAPI->EV_PlaySound(0, at, CHAN_STATIC, "h9/weather/acid_hiss.wav", 0.12f * Clamp(s_cvVolume->value, 0.0f, 1.0f), 0, 0,
			gEngfuncs.pfnRandomLong(125, 150));
	}
}

// A quad on the screen, in pixels, from a picture's frame.
void ScreenQuad(float cx, float cy, float hw, float hh)
{
	triangleapi_t* tri = gEngfuncs.pTriAPI;
	tri->TexCoord2f(0, 0);
	tri->Vertex3f(cx - hw, cy - hh, 0);
	tri->TexCoord2f(1, 0);
	tri->Vertex3f(cx + hw, cy - hh, 0);
	tri->TexCoord2f(1, 1);
	tri->Vertex3f(cx + hw, cy + hh, 0);
	tri->TexCoord2f(0, 1);
	tri->Vertex3f(cx - hw, cy + hh, 0);
}

// One frame of SPR_LENS for every piece of one kind, with a colour and alpha of its own each.
template <typename F>
void ScreenPass(int frame, F each)
{
	if (!Bind(SPR_LENS, frame))
		return;
	gEngfuncs.pTriAPI->Begin(TRI_QUADS);
	for (const wxscreen::Lens& l : s_lens)
		if (l.life > 0)
			each(l);
	gEngfuncs.pTriAPI->End();
}

void DrawScreen()
{
	const float now = gEngfuncs.GetClientTime();
	const float H = (float)ScreenHeight, aspect = (float)ScreenWidth / fmaxf(H, 1.0f);
	if (s_lensAt < 0 || now < s_lensAt || !s_have)
		ForgetScreen();
	const float dt = s_lensAt < 0 ? 0.0f : Clamp(now - s_lensAt, 0.0f, 0.1f);
	s_lensAt = now;
	if (!s_have || !s_sky || Hidden())
		return;
	ScreenFrame(dt, aspect);

	triangleapi_t* tri = gEngfuncs.pTriAPI;
	float light[3], acid[3], sand[3];
	AirColor(light, 1.7f);
	const float green[3] = {0.55f, 0.95f, 0.32f};
	for (int k = 0; k < 3; k++)
		acid[k] = Lerp(light[k], green[k], 0.6f);
	wxsand::Color(Lum(s_horizon), 1.1f, sand);

	// the dust that hangs in the air between the eye and everything
	const float haze = wxscreen::Haze(s_now.sand, s_lensOut) * (IsMatch() ? 0.5f : 1.0f);
	if (haze > 0.004f && gEngfuncs.pfnFillRGBABlend != nullptr)
		gEngfuncs.pfnFillRGBABlend(0, 0, ScreenWidth, ScreenHeight, (int)(sand[0] * 255), (int)(sand[1] * 255), (int)(sand[2] * 255), (int)(haze * 255));

	tri->RenderMode(kRenderTransAlpha);
	tri->CullFace(TRI_NONE);
	// rain: the trail a running drop leaves, its dark rim, its body, the light in it
	ScreenPass(2, [&](const wxscreen::Lens& l) {
		if (l.kind != wxscreen::DROP || l.vy <= 0 || l.y - l.trail < 0.004f)
			return;
		const float a = wxscreen::Alpha(l, now) * 0.3f;
		Color(l.acid ? acid : light, a);
		ScreenQuad(l.x * H, (l.trail + l.y) * 0.5f * H, l.r * 0.55f * H, (l.y - l.trail) * 0.5f * H + l.r * 0.3f * H);
	});
	ScreenPass(0, [&](const wxscreen::Lens& l) {
		if (l.kind == wxscreen::GRIT)
			return;
		const float melt = wxscreen::Melt(l, now), a = wxscreen::Alpha(l, now) * (l.kind == wxscreen::FLAKE ? melt : 1.0f);
		const float r = l.r * (l.kind == wxscreen::FLAKE ? 0.55f : 1.0f) * H;
		const float dark[3] = {0.03f, 0.035f, 0.04f};
		Color(dark, 0.28f * a);
		ScreenQuad(l.x * H, l.y * H + r * 0.18f, r * 1.05f, r * 1.12f);
		Color(l.acid ? acid : light, 0.5f * a);
		ScreenQuad(l.x * H, l.y * H, r, r * (l.vy > 0 ? 1.15f : 1.0f));
	});
	ScreenPass(1, [&](const wxscreen::Lens& l) {
		if (l.kind == wxscreen::GRIT)
			return;
		const float a = wxscreen::Alpha(l, now) * (l.kind == wxscreen::FLAKE ? wxscreen::Melt(l, now) : 1.0f);
		const float r = l.r * (l.kind == wxscreen::FLAKE ? 0.55f : 1.0f) * H;
		const float white[3] = {1.0f, 1.0f, 1.0f};
		Color(white, 0.55f * a);
		ScreenQuad(l.x * H - r * 0.3f, l.y * H - r * 0.32f, r * 0.42f, r * 0.42f);
	});
	// snow: the flake itself, fading as it melts
	for (int f = 0; f < 4; f++)
	{
		if (!Bind(SPR_FLAKE, f))
			break;
		tri->Begin(TRI_QUADS);
		for (const wxscreen::Lens& l : s_lens)
		{
			if (l.life <= 0 || l.kind != wxscreen::FLAKE || (int)(l.seed * 4.0f) != f)
				continue;
			const float melt = wxscreen::Melt(l, now), r = l.r * (1.0f - 0.45f * melt) * H;
			Color(light, 0.85f * wxscreen::Alpha(l, now) * (1.0f - melt));
			ScreenQuad(l.x * H, l.y * H, r, r);
		}
		tri->End();
	}
	// sand: grit streaked along its flight
	ScreenPass(3, [&](const wxscreen::Lens& l) {
		if (l.kind != wxscreen::GRIT)
			return;
		Color(sand, 0.65f * wxscreen::Alpha(l, now));
		ScreenQuad(l.x * H, l.y * H, l.r * H * (1.0f + 2.5f * Clamp(fabsf(l.vx), 0.0f, 1.0f)), l.r * H);
	});
	tri->Color4f(1, 1, 1, 1);
	tri->CullFace(TRI_FRONT);
	tri->RenderMode(kRenderNormal);
}
