// st_smoke.inc -- a ground vehicle's own smoke (STRATEGY.txt 8.9.11, 14.6b) hides from the guns that aim by themselves: the MG Tower and
// the Anti-Tank Gun (st_build) and the sentry (st_sentry). The cloud is ST_SMOKE_ROUND about the vehicle, as long as mp.dll says it is in it
// (pev vuser2.y): what stands in it and what is behind it is no target, nor is anything to a gun that stands in it itself. The clouds are
// looked for a few times a second at the most, however many guns ask. A helicopter's flares are the same bit and hide nothing. A player
// who has the gun may shoot where he likes: only a gun's own choice of target asks here.
// For a plugin with st_api.inc (st_vehicle_list); without st_vehicles there are no clouds.
#if defined _st_smoke_included
	#endinput
#endif
#define _st_smoke_included

#define ST_SMOKE_ROUND  210.0   // units about the vehicle's middle
#define ST_SMOKE_BIT    32      // pev vuser2.y: in its own smoke, or its flares (mp.dll)
#define ST_SMOKE_LOOK   0.25    // seconds between two looks for clouds
#define ST_SMOKE_MIDDLE 50.0    // a vehicle's middle over its origin
#define ST_SMOKE_MAX    16      // clouds at once

/// Whether the line from a to b comes within round of the point c.
stock bool:St_SmokeBetween(const Float:a[3], const Float:b[3], const Float:c[3], Float:round)
{
	new Float:d[3], Float:m[3], Float:len2 = 0.0, Float:along = 0.0, Float:gap2 = 0.0;
	for (new k = 0; k < 3; k++)
	{
		d[k] = b[k] - a[k];
		m[k] = c[k] - a[k];
		len2 += d[k] * d[k];
		along += d[k] * m[k];
	}
	along = (len2 > 0.001) ? floatclamp(along / len2, 0.0, 1.0) : 0.0;
	for (new k = 0; k < 3; k++)
	{
		gap2 += (m[k] - d[k] * along) * (m[k] - d[k] * along);
	}
	return gap2 < round * round;
}

#if defined ST_VEH_MAX
stock Float:g_smoke_at[ST_SMOKE_MAX][3];
stock g_smoke_n;
stock Float:g_smoke_next;

/// Whether a ground vehicle's smoke stands between two points, or about either.
stock bool:St_SmokeHides(const Float:a[3], const Float:b[3])
{
	new Float:now = get_gametime();
	if (now >= g_smoke_next || g_smoke_next > now + ST_SMOKE_LOOK)
	{
		g_smoke_next = now + ST_SMOKE_LOOK;
		g_smoke_n = 0;
		new list[ST_VEH_MAX], Float:v[3], n = st_vehicle_list(0, list, sizeof list);
		for (new i = 0; i < n && g_smoke_n < ST_SMOKE_MAX; i++)
		{
			new type = pev(list[i], pev_iuser1);
			if (type == ST_VEH_HELI || type == ST_VEH_GUNSHIP || type == ST_VEH_VTOL || type == ST_VEH_WALKER)
			{
				continue;
			}
			pev(list[i], pev_vuser2, v);
			if (floatround(v[1]) & ST_SMOKE_BIT)
			{
				pev(list[i], pev_origin, v);
				v[2] += ST_SMOKE_MIDDLE;
				g_smoke_at[g_smoke_n++] = v;
			}
		}
	}
	for (new i = 0; i < g_smoke_n; i++)
	{
		if (St_SmokeBetween(a, b, g_smoke_at[i], ST_SMOKE_ROUND))
		{
			return true;
		}
	}
	return false;
}
#endif
