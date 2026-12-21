// H9: the view distance (client.dll item 340), its arithmetic alone, without a game (tests/viewdist_test.cpp).
//
// How far a player sees is held two ways, and the nearer wins:
//   - the server's: sv_zmax, which every client has in its movevars. The renderer stops drawing at 1.73 times it (ref_gl's far clip,
//     gl_rmain.c R_GetFarClip), so that is the server's view distance; a map sets it with its worldspawn's MaxRange (reTS world.cpp)
//     or its mapconfig with sv_zmax (h9_st_rustwater.cfg).
//   - the player's own: cl_h9_viewdist, 0 none (the server's alone), else so many units (no nearer than MIN_OWN).
// The fog is pulled in to end there, so where the renderer stops (it leaves out the world and the models past a linear fog's end,
// engine-h9-viewdist.patch) is all fog already and no edge shows. A fog the view distance shortened is given as the engine's bOn 3:
// drawn whatever gl_fog says, with the sky in it, so the cut is hidden for everyone alike. Where the map has no fog of its own, the
// player's own distance brings one, in the colour of the sky's horizon (h9_weather's, or a grey), and so does a Strategy map's
// (ts_strategy's st_viewdist, docs/STRATEGY.txt 20.4); another map's far clip alone never does: past it nothing was ever drawn,
// and a map without fog keeps its look.
#pragma once

namespace h9vd
{
// the renderer's far clip as a multiple of sv_zmax (ref_gl gl_rmain.c R_GetFarClip)
const float FAR_CLIP = 1.73f;
// the nearest a player's own view distance may be
const float MIN_OWN = 2048.0f;
// a fog the view distance shortens or brings starts no later than this share of its end, so it thickens over a good stretch
const float START_SHARE = 0.6f;
// a fog the player's own distance brings starts at this share of it
const float NEW_START = 0.4f;
// the engine's TriFog kinds: 1 a map's fog (gl_fog switches it, the sky in it), 2 the game's (always, the sky not in it), 3 the view
// distance's (always, the sky in it)
const int FOG_VIEWDIST = 3;

// The distance the player is held to, in units: 0 when nothing holds him (no sv_zmax and no cl_h9_viewdist). topdown: the commander's
// view from above, whose fog is `scale` times as far (h9st::TOPDOWN_FOG), and so is the distance.
inline float Limit(float zmax, float own, float scale = 1.0f)
{
	float cap = zmax > 0.0f ? zmax * FAR_CLIP : 0.0f;
	if (own > 0.0f)
	{
		if (own < MIN_OWN)
			own = MIN_OWN;
		if (cap <= 0.0f || own < cap)
			cap = own;
	}
	return cap * (scale > 0.0f ? scale : 1.0f);
}

// True when the player's own distance is what holds him (it may bring a fog where the map has none).
inline bool OwnHolds(float zmax, float own)
{
	if (own <= 0.0f)
		return false;
	if (own < MIN_OWN)
		own = MIN_OWN;
	return zmax <= 0.0f || own < zmax * FAR_CLIP;
}

// The frame's fog with the view distance: `how` is the fog as the map and the weather give it (0 none, else the TriFog kind), and the
// colour, start and end are changed in place. `bring`: where there is no fog, the limit brings one (the player's own distance holds,
// or a Strategy map), in `sky`'s colour (0 to 255). Returns the kind to give TriFog (0: no fog).
// the shortest fog end a Strategy map's haze is pushed out from (`stretch`); a weather's fog is shorter and keeps its own
const float STRETCH_MIN = 16000.0f;

// `stretch`: a Strategy map's haze, with the server's limit holding (not the player's own), is pushed OUT to the limit as well
inline int Apply(float limit, bool bring, int how, float color[3], float& start, float& end, const float sky[3], bool stretch = false)
{
	if (limit <= 0.0f)
		return how;
	if (how != 0 && end > start)
	{
		if (end < limit && stretch && end >= STRETCH_MIN)
		{
			// a Strategy map's haze follows st_viewdist both ways (owner, 2026-12-21: 45k was too close): pushed out to the view
			// distance, its start in the same proportion. A weather's fog (a storm's ends at 6,200) is never pushed out
			start *= limit / end;
			end = limit;
			return FOG_VIEWDIST;
		}
		if (end <= limit)
			return how; // the fog is all fog before the view distance: nothing to pull in
		end = limit;
		if (start > end * START_SHARE)
			start = end * START_SHARE;
		return FOG_VIEWDIST;
	}
	if (!bring)
		return how;
	for (int k = 0; k < 3; k++)
		color[k] = sky[k];
	start = limit * NEW_START;
	end = limit;
	return FOG_VIEWDIST;
}
} // namespace h9vd
