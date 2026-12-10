/*
 * h9_attachments -- change the attachments of the weapon you hold: say /attachment (or /attachment in team chat), or the
 * console command attachment. Free, in every game mode, limited to what the held weapon can mount.
 *
 * The menu lists the attachments the held weapon can mount (silencer, laser sight, flashlight, scope), each on or off; a number
 * key puts that one on or takes it off, and the menu comes back with the new state. One the weapon ships with is shown as built in
 * and stays. A player whose game draws H9 VGUI (include\h9_vgui.inc) gets the menu as a panel in H9's purple art, every other
 * player the same text menu; both answer the same number keys.
 *
 * The change is made by the game library (H9's mp.dll, dlls\h9_attach.cpp): the server command h9_attach <slot> [mask], which
 * leaves its result in the cvar h9_attach_answer ("ok <type> <can mount> <built in> <has> <switched on> <name>", or off, noplayer,
 * dead, nogun, busy). A game library without it leaves the cvar missing, and the plugin says the server cannot do it.
 *
 * The cvar h9_attachments: 1 (default) on, 0 off. Off, the command and the menu refuse, and so does the game library's h9_attach.
 * ASCII only.
 */
#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <h9_vgui>

#define PLUGIN  "H9 Attachments"
#define VERSION "1.0"
#define AUTHOR  "H9"

#define ATT_MENU   "H9 Attachments"
#define ATT_PANEL  "attach.menu"
#define ATT_COUNT  4                 // silencer 1, laser 2, flashlight 4, scope 8: key 1 to 4

new const g_att_name[ATT_COUNT][] = {"Silencer", "Laser sight", "Flashlight", "Scope"};

new g_cv_on;

public plugin_precache()
{
	h9vgui_precache();
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	g_cv_on = register_cvar("h9_attachments", "1");

	register_clcmd("say /attachment", "cmd_attachment");
	register_clcmd("say_team /attachment", "cmd_attachment");
	register_clcmd("say /attachments", "cmd_attachment");
	register_clcmd("say_team /attachments", "cmd_attachment");
	register_clcmd("say /attach", "cmd_attachment");
	register_clcmd("say_team /attach", "cmd_attachment");
	register_clcmd("attachment", "cmd_attachment");

	register_menucmd(register_menuid(ATT_MENU), 1023, "attach_key");
	h9vgui_init("attach");
}

public cmd_attachment(id)
{
	if (is_user_connected(id) && !is_user_bot(id))
	{
		show_attach_menu(id, true);
	}
	return PLUGIN_HANDLED;
}

/// Runs h9_attach in the game library and reads its answer; mask -1 only asks.
ask_game(id, mask, answer[], len)
{
	if (!cvar_exists("h9_attach_answer"))
	{
		answer[0] = EOS;
		return;
	}
	set_cvar_string("h9_attach_answer", "");
	if (mask < 0)
	{
		server_cmd("h9_attach %d", id);
	}
	else
	{
		server_cmd("h9_attach %d %d", id, mask);
	}
	server_exec();
	get_cvar_string("h9_attach_answer", answer, len);
}

/// Says why nothing can be changed; true when the answer is "ok".
bool:answer_ok(id, const answer[])
{
	if (equal(answer, "ok ", 3))
	{
		return true;
	}
	if (equal(answer, "off"))
	{
		client_print(id, print_chat, "[Attachments] Changing attachments is switched off on this server.");
	}
	else if (equal(answer, "dead") || equal(answer, "noplayer"))
	{
		client_print(id, print_chat, "[Attachments] Only a living player can change attachments.");
	}
	else if (equal(answer, "nogun"))
	{
		client_print(id, print_chat, "[Attachments] Hold a weapon first.");
	}
	else if (equal(answer, "busy"))
	{
		client_print(id, print_chat, "[Attachments] Finish reloading first.");
	}
	else
	{
		client_print(id, print_chat, "[Attachments] This server's game cannot change attachments.");
	}
	return false;
}

/// "ok <type> <can mount> <built in> <has> <switched on> <name>": the four masks and the name (which may hold spaces).
read_answer(const answer[], &supported, &builtin, &attach, name[], len)
{
	new word[5][12];
	new at = 3;
	for (new w = 0; w < 5; w++)
	{
		new n = 0;
		while (answer[at] == ' ')
		{
			at++;
		}
		while (answer[at] != ' ' && answer[at] != EOS)
		{
			if (n < charsmax(word[]))
			{
				word[w][n++] = answer[at];
			}
			at++;
		}
		word[w][n] = EOS;
	}
	while (answer[at] == ' ')
	{
		at++;
	}
	supported = str_to_num(word[1]);
	builtin = str_to_num(word[2]);
	attach = str_to_num(word[3]);
	copy(name, len, answer[at]);
}

show_attach_menu(id, bool:fresh)
{
	if (!get_pcvar_num(g_cv_on))
	{
		if (fresh)
		{
			client_print(id, print_chat, "[Attachments] Changing attachments is switched off on this server.");
		}
		return;
	}
	new answer[160];
	ask_game(id, -1, answer, charsmax(answer));
	if (!answer_ok(id, answer))
	{
		return;
	}
	new supported, builtin, attach, name[64];
	read_answer(answer, supported, builtin, attach, name, charsmax(name));

	new text[512], pos, keys = (1 << 9);
	if (!name[0])
	{
		copy(name, charsmax(name), "your weapon");
	}
	pos = formatex(text, charsmax(text), "\yAttachments: %s^n^n", name);
	new rows = 0;
	for (new i = 0; i < ATT_COUNT; i++)
	{
		new bit = 1 << i;
		if (!(supported & bit) && !(builtin & bit))
		{
			continue;
		}
		rows++;
		if (builtin & bit)
		{
			pos += formatex(text[pos], charsmax(text) - pos, "\d   %s  built in^n", g_att_name[i]);
		}
		else if (attach & bit)
		{
			pos += formatex(text[pos], charsmax(text) - pos, "\y%d. \w%s  \yon^n", i + 1, g_att_name[i]);
			keys |= (1 << i);
		}
		else
		{
			pos += formatex(text[pos], charsmax(text) - pos, "\y%d. \w%s  \doff^n", i + 1, g_att_name[i]);
			keys |= (1 << i);
		}
	}
	if (!rows)
	{
		pos += formatex(text[pos], charsmax(text) - pos, "\dThis weapon takes no attachments.^n");
	}
	formatex(text[pos], charsmax(text) - pos, "^n\y0. \wExit");
	h9vgui_show_menu(id, keys, text, -1, ATT_MENU, ATT_PANEL);
}

/// A key of the menu, 0-based: 0-3 the attachments, 9 exit.
public attach_key(id, key)
{
	if (key >= ATT_COUNT || !is_user_connected(id))
	{
		return PLUGIN_HANDLED;
	}
	if (!get_pcvar_num(g_cv_on))
	{
		client_print(id, print_chat, "[Attachments] Changing attachments is switched off on this server.");
		return PLUGIN_HANDLED;
	}
	// asked again: the player may have changed weapons while the menu was up
	new answer[160];
	ask_game(id, -1, answer, charsmax(answer));
	if (!answer_ok(id, answer))
	{
		return PLUGIN_HANDLED;
	}
	new supported, builtin, attach, name[64];
	read_answer(answer, supported, builtin, attach, name, charsmax(name));
	new bit = 1 << key;
	if ((supported & bit) && !(builtin & bit))
	{
		ask_game(id, attach ^ bit, answer, charsmax(answer));
		if (!answer_ok(id, answer))
		{
			if (equal(answer, "busy"))
			{
				show_attach_menu(id, false);
			}
			return PLUGIN_HANDLED;
		}
	}
	show_attach_menu(id, false);
	return PLUGIN_HANDLED;
}
