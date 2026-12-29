/*
 * st_botwork.inc -- STRATEGY: a bot whose stroke of work counted (st_build_work, st_vehicle_repair, st_sentry_torch) is seen at it with the Sapper's
 * Torch in its hands. The game library does that (reTS dlls\h9_bottorch.cpp, its cvar h9_bot_torch); one without the cvar is not asked.
 * ASCII only, explicit braces, no warnings. GPLv3 (src\LICENSE-GPLV3.txt).
 */
#if defined _st_botwork_included
	#endinput
#endif
#define _st_botwork_included

stock St_BotWork(id, ent)
{
	static cvar, Float:next[129];
	if (id < 1 || id > 128 || !is_user_bot(id) || (!cvar && !(cvar = get_cvar_pointer("h9_bot_torch"))) || !get_pcvar_num(cvar))
	{
		return;
	}
	new Float:now = get_gametime();
	if (now >= next[id] || next[id] > now + 1.0)   // more: a new map's clock
	{
		next[id] = now + 0.4;
		server_cmd("h9_bot_work %d %d", id, ent);
	}
}
