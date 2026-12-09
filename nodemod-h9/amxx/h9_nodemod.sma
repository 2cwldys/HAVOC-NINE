/*
 * h9_nodemod.sma -- tells NodeMod scripts what h9_presence knows about each player
 *
 * NodeMod (a Metamod plugin that runs Node.js scripts) cannot call AMX Mod X natives, so this
 * plugin relays h9_presence's answers to NodeMod's nodemod-h9 package (TSM\nodemod-h9) through a
 * server command that package registers. docs\NODEMOD_H9_IDENTITY.txt is the guide.
 *
 * THE EXCHANGE. nodemod-h9 makes a token of 32 random hex characters for each map and sends
 *     h9nm_hello <token>
 * (a server command this plugin registers). This plugin keeps the token and answers with
 *     h9nm_relay <token> ready <version> <presence 0|1>
 *     h9nm_relay <token> srv <ready 0|1> <server hex|-> <server id hex|-> <api hex|->
 *     h9nm_relay <token> acct <slot> <userid> <account> <name hex|-> <roles hex|->   (each human in game)
 * then sends an acct line whenever h9p_account_changed fires and a srv line whenever h9p_ready,
 * h9p_server, h9p_server_id or h9p_api changes (checked every 2 seconds). Nothing goes out before
 * a hello, so a server without NodeMod hears nothing from this plugin.
 *
 * WHAT NEVER LEAVES. The server's key: this plugin does not call h9p_sign and relays no signing.
 * It sends only what h9_presence's natives give any plugin: the account number, the username, the
 * roles, and the server's address, public id and API address.
 *
 * WHY HEX. A username is h9web's word and may hold any character; written as hex it cannot close
 * the command or start another one in the server's command buffer. The token is taken only as 32
 * lowercase hex characters for the same reason. The userid lets nodemod-h9 drop a line about a
 * player who has left the slot by the time the line runs (server commands run a frame later).
 *
 * h9_nodemod_bridge 0 stops it: it answers no hello and sends nothing, and every account reads 0
 * in NodeMod. It goes in plugins.ini below h9_presence.amxx. Without h9_presence it still loads
 * (its natives go unbound) and says presence 0, and NodeMod sees no accounts.
 *
 * Written to the same rules as ts_matchmode.sma, for a strict compiler: explicit tags, braces on
 * every block, and no backslash escapes in strings.
 */

#include <amxmodx>
#define H9C_CORE
#include <h9_community>
#include <h9_presence>

#define PLUGIN  "H9 NodeMod Bridge"
#define VERSION "1.0"
#define AUTHOR  "H9"

#define TASK_SRV  61400
#define SRV_EVERY 2.0

new bool:g_have_presence = true;   // false once a call to an h9p_ native found it unbound
new g_token[33];                   // nodemod-h9's token on this map ("": no hello yet)
new g_srv_last[640];               // the srv line sent last, to send only a change
new g_max;
new g_cv_on;

new const HEX[] = "0123456789abcdef";

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);
	g_cv_on = register_cvar("h9_nodemod_bridge", "1");
	register_srvcmd("h9nm_hello", "cmd_hello");
	g_max = get_maxplayers();
	if (g_max > MAX_PLAYERS)
	{
		g_max = MAX_PLAYERS;
	}
	set_task(SRV_EVERY, "task_srv", TASK_SRV, _, _, "b");
}

public plugin_natives()
{
	set_native_filter("native_filter");
}

// h9_presence may be missing: its natives go unbound, and a call to one marks it gone and answers 0.
public native_filter(const name[], index, trap)
{
	if (!equal(name, "h9p_", 4))
	{
		return PLUGIN_CONTINUE;
	}
	if (trap)
	{
		g_have_presence = false;
	}
	return PLUGIN_HANDLED;
}

bool:presence()
{
	return g_have_presence && LibraryExists("h9_presence", LibType_Library);
}

bool:bridge_on()
{
	return get_pcvar_num(g_cv_on) != 0;
}

/** h9nm_hello <token>: nodemod-h9 asks for everything, on each map and after a reload. */
public cmd_hello()
{
	if (!bridge_on())
	{
		return PLUGIN_HANDLED;
	}
	new t[40];
	read_argv(1, t, charsmax(t));
	if (strlen(t) != 32 || !lower_hex(t))
	{
		return PLUGIN_HANDLED;
	}
	copy(g_token, charsmax(g_token), t);
	server_cmd("h9nm_relay %s ready %s %d", g_token, VERSION, presence() ? 1 : 0);
	g_srv_last[0] = 0;
	send_srv();
	for (new id = 1; id <= g_max; id++)
	{
		if (is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id))
		{
			send_acct(id, presence() ? h9p_account(id) : 0);
		}
	}
	return PLUGIN_HANDLED;
}

public h9p_account_changed(id, account)
{
	if (!g_token[0] || !bridge_on() || id < 1 || id > g_max || !is_user_connected(id))
	{
		return;
	}
	send_acct(id, account);
}

public task_srv()
{
	if (g_token[0] && bridge_on())
	{
		send_srv();
	}
}

/** One slot's account, username and roles (account 0: none, and both ""). */
send_acct(id, account)
{
	new name[64], roles[96], hname[130], hroles[194];
	name[0] = 0;
	roles[0] = 0;
	if (account < 0)
	{
		account = 0;
	}
	if (account > 0 && presence())
	{
		h9p_account_name(id, name, charsmax(name));
		h9p_roles(id, roles, charsmax(roles));
	}
	to_hex(name, hname, charsmax(hname));
	to_hex(roles, hroles, charsmax(hroles));
	server_cmd("h9nm_relay %s acct %d %d %d %s %s", g_token, id, get_user_userid(id), account, hname, hroles);
}

/** The server's state, when it is not what was sent last. */
send_srv()
{
	new ready = 0, server[64], sid[32], api[200];
	server[0] = 0;
	sid[0] = 0;
	api[0] = 0;
	if (presence())
	{
		ready = h9p_ready() ? 1 : 0;
		h9p_server(server, charsmax(server));
		h9p_server_id(sid, charsmax(sid));
		h9p_api(api, charsmax(api));
	}
	new hs[130], hi[66], ha[402], line[640];
	to_hex(server, hs, charsmax(hs));
	to_hex(sid, hi, charsmax(hi));
	to_hex(api, ha, charsmax(ha));
	formatex(line, charsmax(line), "h9nm_relay %s srv %d %s %s %s", g_token, ready, hs, hi, ha);
	if (equal(line, g_srv_last))
	{
		return;
	}
	copy(g_srv_last, charsmax(g_srv_last), line);
	server_cmd("%s", line);
}

/** s as lowercase hex, one byte (the cell's low 8 bits) to two characters; "-" for "". */
to_hex(const s[], out[], len)
{
	new n = 0;
	for (new i = 0; s[i] && n + 2 <= len; i++)
	{
		new b = s[i] & 0xFF;
		out[n++] = HEX[b >> 4];
		out[n++] = HEX[b & 15];
	}
	if (n == 0 && len >= 1)
	{
		out[n++] = '-';
	}
	out[n] = 0;
}

bool:lower_hex(const s[])
{
	for (new i = 0; s[i]; i++)
	{
		if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f')))
		{
			return false;
		}
	}
	return true;
}
