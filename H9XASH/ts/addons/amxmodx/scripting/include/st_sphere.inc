// st_sphere.inc -- the one way the Strategy plugins walk the entities near a point:
//
//   new ent = 0
//   while ((ent = st_sphere_next(ent, at, reach)) > 0) { ... }
//
// Never loop on EngFunc_FindEntityInSphere itself. The engine also finds entities without private data (any the game library
// did not make a class for), and AMXX turns such an entity's number, given back as "search after this one", into no entity:
// the search starts at the first entity again and the loop never ends (an MG tower froze the server so). The same goes for an
// entity the loop's own body has removed. This walk only goes up: each round goes at least one entity on, whatever is there,
// so it ends after at most as many rounds as there are entities. Entities without private data are passed over, not the end.
//
// tools\strategy\st_sphere.test.mjs runs this file with a mocked engine.
//
// GPLv3, as the rest of the plugins (LICENSE.md).

#if defined _st_sphere_included
	#endinput
#endif
#define _st_sphere_included

#if !defined _fakemeta_included
	#include <fakemeta>
#endif

// the next entity after `last` (0: from the start) whose box comes within r of the point; 0 when there is none
stock st_sphere_next(last, const Float:at[3], Float:r)
{
	new top = global_get(glb_maxEntities);
	new ent = (last < 0) ? 0 : last;
	new next;
	for (new i = 0; i < top; i++)
	{
		if (ent > 0 && !pev_valid(ent))
		{
			// the engine cannot search after this one: one on by hand
			if (++ent >= top)
			{
				return 0;
			}
			if (pev_valid(ent) && st_sphere_touches(ent, at, r))
			{
				return ent;
			}
			continue;
		}
		next = engfunc(EngFunc_FindEntityInSphere, ent, at, r);
		if (next <= ent)
		{
			return 0;
		}
		ent = next;
		if (pev_valid(ent))
		{
			return ent;
		}
	}
	return 0;
}

// the engine's own test: the entity's box is nearer than r (a player's only once in the game)
stock bool:st_sphere_touches(ent, const Float:at[3], Float:r)
{
	if (ent <= global_get(glb_maxClients) && !is_user_connected(ent))
	{
		return false;
	}
	new Float:lo[3], Float:hi[3], Float:d, Float:sum;
	pev(ent, pev_absmin, lo);
	pev(ent, pev_absmax, hi);
	for (new i = 0; i < 3; i++)
	{
		d = 0.0;
		if (at[i] < lo[i])
		{
			d = lo[i] - at[i];
		}
		else if (at[i] > hi[i])
		{
			d = at[i] - hi[i];
		}
		sum += d * d;
	}
	return sum < r * r;
}
