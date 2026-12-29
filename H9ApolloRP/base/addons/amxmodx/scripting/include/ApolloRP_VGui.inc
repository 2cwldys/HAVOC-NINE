/*
 * ApolloRP_VGui.inc -- H9: Apollo RP's menus on an H9 player's screen.
 *
 * Apollo RP's menus are AMX Mod X menus, the classic TS text menu. A player whose game draws H9 VGUI
 * (include\h9_vgui.inc, docs\H9_VGUI.txt) gets each of them as a framed panel in H9's purple art, with
 * the same rows, the same number keys and the same handler behind it; every other player, and every
 * server without the H9 client, and a player whose cl_h9_arpvgui is 0 (arpvgui_wanted), gets the text menu exactly as before.
 *
 * Two kinds of menu are in Apollo RP, and each has one call:
 *
 *   A text menu, built with format() and shown with show_menu(): arpvgui_show_menu() takes its place.
 *   It reads the panel's title and rows out of the same text and sends the text menu as well, so the
 *   register_menucmd() handler answers both and nothing else changes.
 *
 *   A menu made with menu_create() and menu_additem(), paged by AMX Mod X: arpvgui_menu_display()
 *   takes the place of menu_display(). For a player without H9 VGUI, or who does not want panels, it IS menu_display(). For an H9
 *   player it pages the same items itself, the way AMX Mod X does (seven to a page, 8 Back, 9 More,
 *   0 Exit), as a text menu with a panel for its twin, and calls the same handler with the same
 *   (id, menu, item): item is the number of the item in the whole menu, or MENU_EXIT. The menu stays
 *   an AMX Mod X menu that the handler reads (menu_item_getinfo) and destroys as ever; it is only not
 *   shown by AMX Mod X. A plugin that uses it defines ARPVGUI_PAGED before it includes this file.
 *
 * A plugin calls arpvgui_precache() in plugin_precache and arpvgui_init("<ns>") in plugin_init. Its
 * panels are "<ns>.<name>": 23 characters at most, a-z 0-9 . _ -.
 *
 * In a paged menu an item named "<name> - $<price>" or "<name> x <count>" is drawn as the name with
 * "$<price>" or "x <count>" after it, in the smaller font; a name is cut to 31 characters on the panel.
 * An item's callback makes its row grey, and there are two, each made once: arpvgui_dim() for a row that still answers its key (what the player cannot
 * have yet: the handler says why), and arpvgui_off() for a row whose key does nothing (a line that is only read). In the text menu the first is a plain
 * row and the second a disabled one. An item's name cannot carry "\d" for it: AMX Mod X takes color codes out of it in this game.
 *
 * A player who is shown the credit sign (ApolloRP_Credits.inc: arp_h9_credits 1 and a game that says _h9vgui 7) gets it in the panel's text, in place of
 * each "$" that a digit, or a minus and a digit, follows, as the single byte 0xA2 that a panel draws; the text menu sent with the panel carries the same text.
 *
 * A menu shown to a player who is at an NPC (a salesman: ARP_Core's NpcUse marked him, and he is still in reach of it) asks for the mouse
 * (h9vgui_menu_mouse), so his game brings its cursor up and a click on a choice picks it; arp_npc_cursor 0 on the server, or cl_h9_npc_cursor 0
 * in his game, keeps it keys-only. So does a menu that he asked for himself (arp_menu_cursor): the key M's, one a plugin called ARP_H9MenuAsked for,
 * and what comes of a choice in such a menu.
 */

#if defined _ApolloRP_VGui_included
	#endinput
#endif

#define _ApolloRP_VGui_included

#include <amxmodx>
#include <fakemeta>
#include <ApolloRP_H9Anim>
#include <h9_vgui>
#include <ApolloRP_Credits>

// H9: whether the player is at an NPC whose menu asks for the mouse (ARP_Core: marked in NpcUse, kept while he is in reach, arp_npc_cursor)
native ARP_H9AtSalesman(id);
// H9: whether the menu that is shown to him now asks for the mouse: at such an NPC, or because he asked for it himself (ARP_Core, arp_menu_cursor)
native ARP_H9MenuMouse(id);
// H9: he asked for the menu that is shown to him next (a key, a thing he used)
native ARP_H9MenuAsked(id);

#if defined ARPVGUI_PAGED

#define ARPVGUI_PER_PAGE 7

stock g_av_menuname[40];                  // the text menu a paged menu is shown as
stock bool:g_av_on[MAX_PLAYERS + 1];      // whether the player has a paged menu of this plugin up
stock g_av_menu[MAX_PLAYERS + 1];         // its AMX Mod X menu
stock g_av_page[MAX_PLAYERS + 1];
stock g_av_panel[MAX_PLAYERS + 1][24];
stock g_av_title[MAX_PLAYERS + 1][40];
stock g_av_handler[MAX_PLAYERS + 1][32];  // the menu's handler, called with (id, menu, item)
stock g_av_dim;                           // the callbacks of the grey rows, made at their first use
stock g_av_off;

#endif

stock g_av_cvar;                          // arp_h9_vgui: 0 gives every player the classic AMX Mod X text menu

/// In plugin_precache: registers H9Vgui, so every game learns it at connect.
stock arpvgui_precache()
{
	h9vgui_precache();
}

/// In plugin_init: this plugin's panels are "<ns>.*".
stock arpvgui_init(const ns[])
{
	h9vgui_init(ns);
	g_av_cvar = get_cvar_pointer("arp_h9_vgui");
	if (!g_av_cvar)
	{
		g_av_cvar = register_cvar("arp_h9_vgui", "1");
	}
#if defined ARPVGUI_PAGED
	formatex(g_av_menuname, charsmax(g_av_menuname), "ARP_Paged_%s", ns);
	register_menucmd(register_menuid(g_av_menuname), 1023, "__arpvgui_paged_key");
#endif
}

/// Whether the player is given Apollo RP's menus as panels: the server's arp_h9_vgui must be 1, and his game's cl_h9_arpvgui,
/// which it keeps in the private userinfo key _h9arpvgui ("0" off, "1" on, "2" on and in the new look), must not be 0. A game without the key (an older
/// client) wants them. With arp_h9_vgui 0 nobody does: every menu is the classic text menu.
stock bool:arpvgui_wanted(id)
{
	if (g_av_cvar && !get_pcvar_num(g_av_cvar))
	{
		return false;
	}
	if (id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
	{
		return true;
	}
	new v[4];
	get_user_info(id, "_h9arpvgui", v, charsmax(v));
	return v[0] == EOS || str_to_num(v) != 0;
}

/// In place of show_menu(): the same text menu to everyone, and to an H9 player who wants panels the panel drawn from it.
stock arpvgui_show_menu(id, keys, const text[], time, const amx[], const panel[], const title[] = "")
{
	if (arpvgui_wanted(id))
	{
		static shown[1024];
		new bool:credit = arp_credit_panel_text(id, text, shown, sizeof shown) != 0;
		if (h9vgui_supported(id))
		{
			h9vgui_menu_from_text(credit ? shown : text, panel, title);
			h9vgui_menu_mouse(ARP_H9MenuMouse(id) != 0);
		}
		h9vgui_menu_send(id, keys, credit ? shown : text, time, amx);
	}
	else
	{
		show_menu(id, keys, text, time, amx);
	}
}

#if defined ARPVGUI_PAGED

/// In place of menu_display(id, menu, page): `handler` is the name of the menu's handler (the one menu_create() was given).
stock arpvgui_menu_display(id, menu, const panel[], const title[], const handler[], page = 0)
{
	if (!g_av_menuname[0] || !h9vgui_supported(id) || !arpvgui_wanted(id))
	{
		return menu_display(id, menu, page);
	}
	g_av_on[id] = true;
	g_av_menu[id] = menu;
	g_av_page[id] = page;
	copy(g_av_panel[id], charsmax(g_av_panel[]), panel);
	copy(g_av_title[id], charsmax(g_av_title[]), title);
	copy(g_av_handler[id], charsmax(g_av_handler[]), handler);
	__arpvgui_page(id);
	return 1;
}

/// menu_additem()'s callback of a grey row that can still be pressed.
stock arpvgui_dim()
{
	if (!g_av_dim)
	{
		g_av_dim = menu_makecallback("__arpvgui_row_dim");
	}
	return g_av_dim;
}

/// menu_additem()'s callback of a grey row that cannot be pressed.
stock arpvgui_off()
{
	if (!g_av_off)
	{
		g_av_off = menu_makecallback("__arpvgui_row_off");
	}
	return g_av_off;
}

public __arpvgui_row_dim(id, menu, item)
{
	return ITEM_ENABLED;
}

public __arpvgui_row_off(id, menu, item)
{
	return ITEM_DISABLED;
}

/// A menu item's name as the panel's row: the name, and "$<price>" or "x <count>" as its detail.
stock __arpvgui_split(const name[], label[], labellen, detail[], detaillen)
{
	new cut = -1, skip = 0;
	for (new i = strlen(name) - 4; i > 0; i--)
	{
		if (name[i] != ' ')
		{
			continue;
		}
		if (name[i + 1] == '-' && name[i + 2] == ' ' && (name[i + 3] == '$' || (name[i + 3] & 0xFF) == ARP_CREDIT_BYTE))
		{
			cut = i;
			skip = 3;
			break;
		}
		if (name[i + 1] == 'x' && name[i + 2] == ' ' && name[i + 3] >= '0' && name[i + 3] <= '9')
		{
			cut = i;
			skip = 1;
			break;
		}
	}
	if (cut > 0)
	{
		copy(label, min(labellen, cut), name);
		copy(detail, detaillen, name[cut + skip]);
	}
	else
	{
		copy(label, labellen, name);
		detail[0] = EOS;
	}
	trim(label);
	trim(detail);
}

/// The player's current page of his paged menu: its panel's rows and the text menu that stands for them.
stock __arpvgui_page(id)
{
	new menu = g_av_menu[id];
	new count = menu_items(menu);
	new pages = max(1, (count + ARPVGUI_PER_PAGE - 1) / ARPVGUI_PER_PAGE);
	g_av_page[id] = clamp(g_av_page[id], 0, pages - 1);
	new page = g_av_page[id];
	new first = page * ARPVGUI_PER_PAGE;

	new title[56];
	if (pages > 1)
	{
		formatex(title, charsmax(title), "%s %d/%d", g_av_title[id], page + 1, pages);
	}
	else
	{
		copy(title, charsmax(title), g_av_title[id]);
	}

	h9vgui_menu_begin(g_av_panel[id], title);
	new bool:credit = arp_credit_sign(id);
	new text[640];
	new pos = formatex(text, charsmax(text), "\y%s^n^n", title);
	new keys = MENU_KEY_0;
	for (new k = 0; k < ARPVGUI_PER_PAGE && first + k < count; k++)
	{
		new access, callback, info[2], name[64], label[32], detail[32];
		menu_item_getinfo(menu, first + k, access, info, charsmax(info), name, charsmax(name), callback);
		new bool:dim = g_av_dim && callback == g_av_dim;
		new bool:off = !dim && (callback != -1 || (name[0] == '\' && name[1] == 'd'));
		__arpvgui_split(name[name[0] == '\' && name[1] == 'd' ? 2 : 0], label, charsmax(label), detail, charsmax(detail));
		if (credit)
		{
			arp_credit_convert(detail, sizeof detail, false);
		}
		h9vgui_menu_row(k + 1, off ? H9V_OFF : (dim ? H9V_DIM : 0), label, detail);
		if (off)
		{
			pos += formatex(text[pos], charsmax(text) - pos, "\d%d. %s  %s^n", k + 1, label, detail);
			continue;
		}
		if (detail[0])
		{
			pos += formatex(text[pos], charsmax(text) - pos, "\y%d. \w%s  \d%s^n", k + 1, label, detail);
		}
		else
		{
			pos += formatex(text[pos], charsmax(text) - pos, "\y%d. \w%s^n", k + 1, label);
		}
		keys |= (1 << k);
	}
	new flags = H9V_GAP;
	pos += formatex(text[pos], charsmax(text) - pos, "^n");
	if (page > 0)
	{
		h9vgui_menu_row(8, flags, "Back");
		flags = 0;
		pos += formatex(text[pos], charsmax(text) - pos, "\y8. \wBack^n");
		keys |= MENU_KEY_8;
	}
	if (page < pages - 1)
	{
		h9vgui_menu_row(9, flags, "More");
		flags = 0;
		pos += formatex(text[pos], charsmax(text) - pos, "\y9. \wMore^n");
		keys |= MENU_KEY_9;
	}
	h9vgui_menu_row(10, flags, "Exit");
	formatex(text[pos], charsmax(text) - pos, "\y0. \wExit");
	h9vgui_menu_mouse(ARP_H9MenuMouse(id) != 0);
	h9vgui_menu_send(id, keys, text, -1, g_av_menuname);
}

/// A key of a paged menu, 0-based: 0-6 the page's items, 7 back, 8 more, 9 exit.
public __arpvgui_paged_key(id, key)
{
	if (id < 1 || id > MAX_PLAYERS || !g_av_on[id])
	{
		return PLUGIN_HANDLED;
	}
	new count = menu_items(g_av_menu[id]);
	new pages = max(1, (count + ARPVGUI_PER_PAGE - 1) / ARPVGUI_PER_PAGE);
	new page = g_av_page[id];
	if (key == 9)
	{
		__arpvgui_pick(id, MENU_EXIT);
	}
	else if (key == 7 && page > 0)
	{
		g_av_page[id] = page - 1;
		__arpvgui_page(id);
	}
	else if (key == 8 && page < pages - 1)
	{
		g_av_page[id] = page + 1;
		__arpvgui_page(id);
	}
	else if (key < ARPVGUI_PER_PAGE && page * ARPVGUI_PER_PAGE + key < count)
	{
		__arpvgui_pick(id, page * ARPVGUI_PER_PAGE + key);
	}
	return PLUGIN_HANDLED;
}

/// The menu's handler, as AMX Mod X calls it: (id, menu, item) with item the menu's item, or MENU_EXIT.
stock __arpvgui_pick(id, item)
{
	new menu = g_av_menu[id];
	new handler[32];
	copy(handler, charsmax(handler), g_av_handler[id]);
	g_av_on[id] = false;
	if (callfunc_begin(handler) == 1)
	{
		callfunc_push_int(id);
		callfunc_push_int(menu);
		callfunc_push_int(item);
		callfunc_end();
	}
}

#endif
