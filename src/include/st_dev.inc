// st_dev.inc -- who may use Strategy's test commands (amx_st_vehicle, amx_st_credits ...): st_dev_h9admin 1: havoc9.org's own admins alone, by the
// account their game proved (h9_presence), and the server's console; the person who hosts the game from the menu is asked for it too.
// 0: the server's own admins (users.ini), as every other amx_ command. ts_strategy.sma answers it. docs\strategy\STRATEGY_ADMIN.txt.
#if defined _st_dev_included
	#endinput
#endif
#define _st_dev_included

/** 1: he may (a havoc9.org admin, or the server's console); 0: he may not; 2: the server's own admins may, ask cmd_access. */
native st_dev_access(id);

/// cmd_access for a test command: tells him when he may not, or how it is typed when words are missing.
stock bool:St_DevAccess(id, level, cid, num)
{
	switch (st_dev_access(id))
	{
		case 1:
		{
			return cmd_access(id, ADMIN_ALL, cid, num) != 0;
		}
		case 2:
		{
			return cmd_access(id, level, cid, num) != 0;
		}
	}
	console_print(id, "[ST] Only havoc9.org admins may use this command, signed in with their account.");
	return false;
}
