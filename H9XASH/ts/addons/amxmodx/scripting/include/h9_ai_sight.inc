/* h9_ai_sight.inc -- how far the AI may see through haze and weather: what a player could make out, and no farther.
 *
 * h9_weather.sma works out ONE number once a second and publishes it as the cvar h9_ai_sight (units; 0 no limit): how far a player can
 * make out a man right now, out under the open sky, through the map's own haze (ts_fog), the weather's fog or sandstorm as it stands at
 * this moment, its rolling in and out included, and the view distance (sv_zmax). It is 0 while h9_ai_fog is 0. Whoever lets an AI shoot
 * asks the stocks at the top; the C++ side (msscript's soldiers, RCBot, the vehicles' gunners) reads the cvar and does the same sum.
 *
 * The stocks below them are the client's own arithmetic (reTS cl_dll h9_weather_calc.h WeatherFog and Both, h9_viewdist_calc.h Apply, and
 * the renderer's engine-h9-fogplayers.patch): change them together. tools\strategy\h9_ai_sight.test.mjs holds them to those files.
 *
 * Kept plain for that test: divisions by a bracket or a word, no strings, no ternaries.
 */
#if defined _h9_ai_sight_included
	#endinput
#endif
#define _h9_ai_sight_included

#define H9SIGHT_NEAR    0.6     // from this share of the sight on, an AI is slower and wilder, up to twice at the limit

// the client's fog (h9_weather_calc.h)
#define H9FOG_NEAR      0.30
#define H9FOG_SPAN      1300.0
#define H9FOG_NEAREST   1200.0
#define H9FOG_M_START   200.0
#define H9FOG_M_SPAN    6000.0
#define H9FOG_M_STORM   1800.0
// the renderer: the most fog on a man at the fog's end, and how many times that distance away he is gone (engine-h9-fogplayers.patch)
#define H9FOG_MOST      0.8
#define H9FOG_FAR       1.75
// the view distance (h9_viewdist_calc.h)
#define H9VD_CLIP       1.73
#define H9VD_START      0.6
#define H9VD_NEW        0.4
#define H9VD_STRETCH    16000.0

/* ---- for whoever lets an AI shoot ------------------------------------------------------------------------------------------------- */

/// How far the AI may see right now, in units; 0 no limit (also when h9_weather does not run, or is older).
stock Float:H9_SightOf()
{
	static cv;
	if (!cv)
	{
		cv = get_cvar_pointer("h9_ai_sight");
	}
	if (!cv)
	{
		return 0.0;
	}
	return get_pcvar_float(cv);
}

/// Whether something this far away can be made out, `sight` from H9_SightOf.
stock bool:H9_SightReach(Float:sight, Float:dist)
{
	if (sight <= 0.0)
	{
		return true;
	}
	return dist <= sight;
}

/// How much slower and wilder an AI shoots at something this far away: 1.0 up to H9SIGHT_NEAR of the sight, 2.0 at the limit.
stock Float:H9_SightBlur(Float:sight, Float:dist)
{
	if (sight <= 0.0)
	{
		return 1.0;
	}
	new Float:from = sight * H9SIGHT_NEAR;
	new Float:span = sight - from;
	new Float:k = (dist - from) / span;
	if (k < 0.0)
	{
		return 1.0;
	}
	if (k > 1.0)
	{
		return 2.0;
	}
	return 1.0 + k;
}

/* ---- for h9_weather.sma ------------------------------------------------------------------------------------------------------------ */

/// How much of the weather's fog a map gets by the share of its places under the sky (FogShare): none where it is mostly indoors.
stock Float:AiSight_Share(Float:open)
{
	new Float:t = (open - 0.06) / (0.12);
	if (t <= 0.0)
	{
		return 0.0;
	}
	if (t >= 1.0)
	{
		return 1.0;
	}
	return t * t * (3.0 - 2.0 * t);
}

/// The weather's fog (WeatherFog): where it begins and where it is all fog. amount and sand 0 to 1. False: none.
stock bool:AiSight_Weather(Float:amount, bool:match, Float:sand, bool:stormy, &Float:start, &Float:end)
{
	new Float:thick = amount;
	if (thick > 1.0)
	{
		thick = 1.0;
	}
	if (!match)
	{
		thick = thick * (1.0 + 0.1 * sand);
	}
	if (thick < 0.02)
	{
		return false;
	}
	if (match)
	{
		new Float:span = (H9FOG_M_SPAN) / thick;
		if (stormy)
		{
			span = span + (H9FOG_M_STORM - span) * sand;
		}
		start = H9FOG_M_START;
		end = start + span;
		return true;
	}
	new Float:slope = thick / (H9FOG_SPAN);
	new Float:most = 1.0 / (H9FOG_NEAREST);
	if (slope > most)
	{
		slope = most;
	}
	new Float:near = thick;
	if (near > 1.0)
	{
		near = 1.0;
	}
	near = near * H9FOG_NEAR;
	start = 0.0 - (near) / slope;
	end = start + (1.0) / slope;
	return true;
}

/// Two fogs in one (Both): the second, b, is put into the first, a.
stock AiSight_Both(&Float:start, &Float:end, Float:bstart, Float:bend)
{
	if (end <= start)
	{
		start = bstart;
		end = bend;
		return;
	}
	if (bend <= bstart)
	{
		return;
	}
	new Float:da = 1.0 / (end - start);
	new Float:db = 1.0 / (bend - bstart);
	new Float:sum = da + db;
	new Float:k = (db) / sum;
	start = start + (bstart - start) * k;
	end = start + (1.0) / sum;
}

/// The view distance (Apply): `limit` 1.73 times sv_zmax, 0 none. Only a Strategy map brings a haze where there is none, or stretches one.
stock AiSight_ViewDist(Float:limit, bool:strategy, &Float:start, &Float:end)
{
	if (limit <= 0.0)
	{
		return;
	}
	if (end > start)
	{
		if (strategy && end < limit && end >= H9VD_STRETCH)
		{
			start = start * ((limit) / end);
			end = limit;
			return;
		}
		if (end <= limit)
		{
			return;
		}
		end = limit;
		if (start > end * H9VD_START)
		{
			start = end * H9VD_START;
		}
		return;
	}
	if (strategy)
	{
		start = limit * H9VD_NEW;
		end = limit;
	}
}

/// How far a man can be made out in the fog from `start` to `end`: where `faded` of him (0 to 1) is the fog's colour, as the renderer
/// draws a player or a creature. 0: there is no fog.
stock Float:AiSight_Man(Float:start, Float:end, Float:faded)
{
	if (end <= start)
	{
		return 0.0;
	}
	new Float:dist;
	if (faded <= H9FOG_MOST)
	{
		dist = start + (end - start) * faded;
	}
	else
	{
		dist = end + end * (H9FOG_FAR - 1.0) * ((faded - H9FOG_MOST) / (1.0 - H9FOG_MOST));
	}
	if (dist < 1.0)
	{
		return 1.0;
	}
	return dist;
}
