#include <amxmodx>
#include <ApolloRP>
#include <ApolloRP_H9Siege>
#include <ApolloRP_Zone>
#include <h9_vgui>
#include <h9_vgui_lines>

// H9: ARP_SiegeAlarm -- the siege mode's own siren and banner for as long as any town is in siege, and the TSRP roam citizens raised as insurgents for the same time (docs\ARP_SIEGE.txt).
// ARP_Siege keeps the sieges; this plugin asks it through the natives of include\ApolloRP_H9Siege.inc and listens to its forward ARP_H9_SiegeChanged.
//
// ONE DECISION EACH, LEVEL-TRIGGERED: alarm_sync() (the siren and the banner: arp_h9_siege_alarm is not 0 and ARP_H9_SiegeAny() is above 0) and bots_sync() (the citizens, below). Both run
// at the forward ARP_H9_SiegeChanged and again every second, so a cvar changed live or a lost call is set right within a second.
//
// THE SIREN is ts_matchmode's siege alarm: sound\bloblarm.wav, played by every human's game as its own local sound (client_cmd playvol, at arp_h9_siege_alarm_vol), once at the start and
// then once a beat. The beat is the wav's own length, measured from its header when the map starts, less 0.05 s (6.7266 s for the shipped wav), so the plays join with no gap; ONE task
// for the whole server, whatever the number of towns in siege. A wav that cannot be measured means no siren and a text-only beat every 2.0 s. arp_h9_siege_alarm_scope 0: every human
// hears it wherever he stands; 1: only the players whose zone (ARP_Zones, the HUD's Location) is the name of a town in siege. When the alarm stops (the last town leaves siege, or
// arp_h9_siege_alarm 0), each player who heard it gets one stopsound, and nobody else does. A player who comes in during a siege hears it from the next beat.
//
// THE BANNER: arp_h9_siege_alarm_msg with a row at each "|" and, in place of a row holding {town}, one row for each town in siege (siege.ini's order) with the town's name in capitals
// in place of {town}; a town whose siege has a time limit (arp_h9_siege_start with minutes) has its time left after its name, " - m:ss". An H9 game that draws a status (protocol 2
// or later) gets it as the status "siege.alarm": one banner box under the top band that STAYS for as long as a town is in siege, the rows of the message in arp_h9_siege_alarm_rgb and
// the {town} rows in arp_h9_siege_alarm_town_rgb, sent again whenever its text changes (the time left, once a second) and to a player who comes in during a siege, and cleared when the
// last town leaves siege. Any other game gets it as before: it pops at the first beat and then on the first beat after arp_h9_siege_alarm_every seconds (0: every beat), an older H9
// game in the notice slot "siege.alarm" held 5.0 s and faded over 1.5 s (with every 0: the beat plus 0.4 s, faded over 1.0 s), any other game a centre print of the same rows. Every
// "%" is taken out of the text first. An empty message shows no banner, and the siren runs on.
//
// THE CITIZENS: while arp_h9_siege_bots is not 0, a town is in siege, Apollo RP's team play runs (arp_teamplay_on) and tsrp_roambots has citizens out (tsrp_roambots_active), the
// citizens are raised for the two sides of the siege, the attacker's and the holder's (ARP_H9_SiegeAttacker, ARP_H9_TownHolder; tsrp_roambots deals them out), with
// tsrp_roambots' server command tsrp_roambots_insurgency_set 2 siege, and put down with ... 0 siege when that stops. Only an insurgency the
// siege raised is put down: one that was on before (an admin's .insurgency) is left as it is. An admin's .civilians during a siege wins: the citizens stay civilians until the next
// siege. When the map ends with the insurgency the siege raised, tsrp_roambots_insurgency is set back to 0.
//
// Without ARP_Siege the plugin idles: one line in the log, no siren, no banner, no citizens raised.

#define SA_TASK_TICK 73541                      // the one-second look
#define SA_TASK_BEAT 73542                      // the beat of the alarm

#define SA_WAV "bloblarm.wav"                   // the siege mode's siren
#define SA_EARLY 0.05                           // the beat fires this much before the wav runs out: the plays join with no gap and never two at once
#define SA_TEXT_BEAT 2.0                        // the beat of an alarm with no siren
#define SA_SHOW 5.0                             // an H9 game's banner stays this long when it pops
#define SA_FADE 1.5                             // and fades away over this
#define SA_ROWS 8                               // rows of a banner: the colours one notice carries
#define SA_NAME 64
#define SA_SHOWN(%1) ((%1) + 0.005)            // a length as the log shows it to the hundredth: AMX Mod X's %.2f cuts the rest off, this rounds it

new p_Alarm
new p_Vol
new p_Every
new p_Msg
new p_Scope
new p_Rgb
new p_TownRgb
new p_Bots

new g_NoSiege                                   // ARP_Siege is not loaded
new g_NoSiegeSaid
new g_Max

new Float:g_WavLen                              // the siren's measured length, 0.0 when it has none
new bool:g_AlarmOn
new bool:g_PopDue                               // the next beat pops the banner
new Float:g_PopAt                               // when it last popped
new g_Heard[MAX_PLAYERS + 1]                    // the player has been sent the siren since the alarm started
new g_StatusSent[MAX_PLAYERS + 1][192]          // the banner's text as the player's status was last sent, empty when he has none

new bool:g_BotsMine                             // the siege raised the citizens
new bool:g_BotsHold                             // an admin put them down during this siege: not raised again until the next
new bool:g_BotsSaid                             // the line "cannot raise" has been said for this siege

// ---------------------------------------------------------------------------------------------------------------------- start

public plugin_natives()
	set_native_filter("alarm_NativeFilter")

// The plugin loads without ARP_Siege: a native of it that is not there is noted when the plugin loads, and answers 0 when it is called.
public alarm_NativeFilter(const name[],index,trap)
{
	#pragma unused index

	if(equal(name,"ARP_H9_",7))
	{
		g_NoSiege = 1

		if(trap)
			alarm_say_nosiege()

		return PLUGIN_HANDLED
	}

	return trap ? PLUGIN_CONTINUE : PLUGIN_HANDLED
}

alarm_say_nosiege()
{
	if(g_NoSiegeSaid)
		return

	g_NoSiegeSaid = 1
	log_amx("[SIEGE] ARP_Siege is not loaded: ARP_SiegeAlarm idles")
}

public plugin_precache()
{
	h9vgui_precache()

	if(g_NoSiege)
		return

	g_WavLen = alarm_wav_seconds(SA_WAV)

	if(g_WavLen > 0.1)
	{
		precache_sound(SA_WAV)
		log_amx("[SIEGE] siren measured at %.2f s (sound/%s): the alarm beats every %.4f s",SA_SHOWN(g_WavLen),SA_WAV,g_WavLen - SA_EARLY + 0.00005)
	}
	else
	{
		g_WavLen = 0.0
		log_amx("[SIEGE] sound/%s cannot be measured: the alarm has no siren, a text-only beat every %.1f s",SA_WAV,SA_TEXT_BEAT)
	}
}

public plugin_init()
{
	h9vgui_init("siegealarm")

	// arp_h9_siege_alarm 1: the siren and the banner while a town is in siege (0 is stock Apollo RP: none); _vol the siren's volume (0.0 to 1.0); _every the seconds between two pops of
	// the banner (0: every beat); _msg the banner (rows by "|", {town} the towns in siege, one to a row; empty: no banner); _scope 0 every human hears the siren, 1 only those inside a
	// town in siege; _rgb the colour of the message's rows, _town_rgb of the {town} rows ("r g b"); arp_h9_siege_bots 1: the roam citizens rise as insurgents while a town is in siege
	p_Alarm = register_cvar("arp_h9_siege_alarm","0")
	p_Vol = register_cvar("arp_h9_siege_alarm_vol","0.3")
	p_Every = register_cvar("arp_h9_siege_alarm_every","20")
	p_Msg = register_cvar("arp_h9_siege_alarm_msg","SIEGE ENABLED|{town}")
	p_Scope = register_cvar("arp_h9_siege_alarm_scope","0")
	p_Rgb = register_cvar("arp_h9_siege_alarm_rgb","0 170 255")
	p_TownRgb = register_cvar("arp_h9_siege_alarm_town_rgb","255 255 255")
	p_Bots = register_cvar("arp_h9_siege_bots","0")
	// 1: the bots of both sides are brought to the town in siege (0: they stay where they go without a siege). tsrp_roambots reads it and does it
	register_cvar("arp_h9_siege_places","0")

	g_Max = min(get_maxplayers(),MAX_PLAYERS)

	if(!g_NoSiege)
		set_task(1.0,"alarm_Tick",SA_TASK_TICK,_,_,"b")
}

// The core runs this from its plugin_precache, before this plugin's plugin_init.
public ARP_Init()
{
	ARP_RegisterPlugin("SiegeAlarm",ARP_VERSION,"H9","The siren and the banner while a town is in siege, and the roam citizens risen as insurgents for that time")

	if(g_NoSiege)
		alarm_say_nosiege()
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(SA_TASK_TICK)
	remove_task(SA_TASK_BEAT)

	pause("d")
}

public plugin_end()
{
	remove_task(SA_TASK_TICK)
	remove_task(SA_TASK_BEAT)

	// a cvar outlives the map, and tsrp_roambots sets it back only on a roleplay map; a server_cmd may not run any more
	if(g_BotsMine)
	{
		g_BotsMine = false
		set_cvar_num("tsrp_roambots_insurgency",0)
		log_amx("[SIEGE] the map ends: the insurgency the siege raised is set back to 0")
	}
}

public client_putinserver(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
	{
		g_Heard[id] = 0
		g_StatusSent[id][0] = 0
	}
}

public client_disconnected(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
	{
		g_Heard[id] = 0
		g_StatusSent[id][0] = 0
	}
}

public ARP_H9_SiegeChanged(const town[],on,const why[])
{
	#pragma unused town,on,why

	alarm_sync()
	bots_sync()
}

public alarm_Tick()
{
	alarm_sync()
	bots_sync()

	if(g_AlarmOn)
		alarm_status()
}

// ---------------------------------------------------------------------------------------------------------------------- the alarm

// The wav's own length in seconds, read from its header (ts_matchmode's sound_seconds): "RIFF" <bytes that follow> "WAVE", then the chunks up to "fmt ", whose bytes 8 to 11 are the
// byte rate. 0.0 for a file that is not there or not a wav.
Float:alarm_wav_seconds(const snd[])
{
	new path[40]
	formatex(path,charsmax(path),"sound/%s",snd)

	new f = fopen(path,"rb")
	if(!f)
		f = fopen(path,"rb",true)
	if(!f)
		return 0.0

	if(fgetc(f) != 'R' || fgetc(f) != 'I' || fgetc(f) != 'F' || fgetc(f) != 'F')
	{
		fclose(f)
		return 0.0
	}

	new riff = fgetc(f) | (fgetc(f) << 8) | (fgetc(f) << 16) | (fgetc(f) << 24)

	if(fgetc(f) != 'W' || fgetc(f) != 'A' || fgetc(f) != 'V' || fgetc(f) != 'E')
	{
		fclose(f)
		return 0.0
	}

	// every chunk before "fmt " is stepped over whole; sixteen is past any wav
	new rate,id[4]

	for(new chunk;chunk < 16 && !feof(f);chunk++)
	{
		id[0] = fgetc(f)
		id[1] = fgetc(f)
		id[2] = fgetc(f)
		id[3] = fgetc(f)

		new size = fgetc(f) | (fgetc(f) << 8) | (fgetc(f) << 16) | (fgetc(f) << 24)

		if(size <= 0 || feof(f))
			break

		if(id[0] == 'f' && id[1] == 'm' && id[2] == 't' && size >= 16)
		{
			for(new i;i < 8;i++)
				fgetc(f)

			rate = fgetc(f) | (fgetc(f) << 8) | (fgetc(f) << 16) | (fgetc(f) << 24)
			break
		}

		fseek(f,size,SEEK_CUR)
	}

	fclose(f)

	if(rate <= 0 || riff <= 16)
		return 0.0

	// the RIFF word does not count its own eight bytes
	return float(riff + 8) / float(rate)
}

// THE decision of the siren and the banner
alarm_sync()
{
	new bool:want = !g_NoSiege && get_pcvar_num(p_Alarm) != 0 && ARP_H9_SiegeAny() > 0

	if(want == g_AlarmOn)
		return

	if(want)
		alarm_start()
	else
		alarm_stop()
}

alarm_start()
{
	g_AlarmOn = true
	g_PopDue = true

	if(g_WavLen > 0.0)
	{
		alarm_emit()
		set_task(g_WavLen - SA_EARLY,"alarm_Beat",SA_TASK_BEAT,_,_,"b")
	}
	else
		set_task(SA_TEXT_BEAT,"alarm_Beat",SA_TASK_BEAT,_,_,"b")

	alarm_draw()
	alarm_status()

	new names[192]
	ARP_H9_SiegeNames(names,charsmax(names))

	if(g_WavLen > 0.0)
		log_amx("[SIEGE] alarm on: siren %.2f s a loop, scope %d, towns %s",SA_SHOWN(g_WavLen),get_pcvar_num(p_Scope),names)
	else
		log_amx("[SIEGE] alarm on: no siren, a text-only beat every %.1f s, scope %d, towns %s",SA_TEXT_BEAT,get_pcvar_num(p_Scope),names)
}

alarm_stop()
{
	new told

	remove_task(SA_TASK_BEAT)
	g_AlarmOn = false
	alarm_status_clear()

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!g_Heard[id])
			continue

		g_Heard[id] = 0

		if(is_user_connected(id))
		{
			client_cmd(id,"stopsound")
			told++
		}
	}

	log_amx("[SIEGE] alarm off: stopsound to the %d players who heard it",told)
}

// one beat: the siren again and the banner when it pops; the beat stops the alarm itself when no town is in siege or the cvar is 0
public alarm_Beat()
{
	if(!g_AlarmOn || g_NoSiege || get_pcvar_num(p_Alarm) == 0 || ARP_H9_SiegeAny() <= 0)
	{
		if(g_AlarmOn)
			alarm_stop()
		else
			remove_task(SA_TASK_BEAT)

		return
	}

	if(g_WavLen > 0.0)
		alarm_emit()

	alarm_draw()
}

// the display names of the towns in siege, in siege.ini's order; returns how many
alarm_towns(names[][SA_NAME],most)
{
	new n,key[16],count = ARP_H9_TownCount()

	for(new i;i < count && n < most;i++)
	{
		if(!ARP_H9_TownKey(i,key,charsmax(key)) || !ARP_H9_SiegeOn(key))
			continue

		if(ARP_H9_TownName(key,names[n],SA_NAME - 1))
			n++
	}

	return n
}

// the same towns with their time left: " - m:ss" after a name whose siege has a time limit (the banner's rows)
alarm_towns_timed(names[][SA_NAME],most)
{
	new n,key[16],left,count = ARP_H9_TownCount()

	for(new i;i < count && n < most;i++)
	{
		if(!ARP_H9_TownKey(i,key,charsmax(key)) || !ARP_H9_SiegeOn(key))
			continue

		if(!ARP_H9_TownName(key,names[n],SA_NAME - 1))
			continue

		left = ARP_H9_SiegeLeft(key)
		if(left > 0)
			format(names[n],SA_NAME - 1,"%s - %d:%02d",names[n],left / 60,left % 60)

		n++
	}

	return n
}

// one play of the siren on every human's game the scope lets hear it
alarm_emit()
{
	new Float:vol = floatclamp(get_pcvar_float(p_Vol),0.0,1.0),scope = get_pcvar_num(p_Scope),towns[SA_ROWS][SA_NAME],n,zone[SA_NAME],bool:inside

	if(scope == 1)
		n = alarm_towns(towns,SA_ROWS)

	for(new id = 1;id <= g_Max;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id))
			continue

		if(scope == 1)
		{
			ARP_GetUserZone(id,zone,charsmax(zone))

			inside = false
			for(new t;t < n && !inside;t++)
				if(equali(zone,towns[t]))
					inside = true

			if(!inside)
				continue
		}

		client_cmd(id,"playvol %s %f",SA_WAV,vol)
		g_Heard[id] = 1
	}
}

// "r g b" of a cvar, each 0 to 255
alarm_rgb(cvar,&r,&g,&b)
{
	new s[32],a[8],c[8],d[8]

	get_pcvar_string(cvar,s,charsmax(s))
	parse(s,a,charsmax(a),c,charsmax(c),d,charsmax(d))

	r = clamp(str_to_num(a),0,255)
	g = clamp(str_to_num(c),0,255)
	b = clamp(str_to_num(d),0,255)
}

// every "%" out of a text that goes to a client (the TS client takes a centre print for a printf format)
alarm_no_percent(s[])
{
	new o

	for(new i;s[i];i++)
		if(s[i] != '%')
			s[o++] = s[i]

	s[o] = 0
}

// The banner's text: a row at each "|" of msg, a row holding {town} once for each town in siege (in capitals in place of {town}). rgb[] gets each row's colour: the rows of the
// message r g b, the {town} rows tr tg tb. Returns the number of rows (SA_ROWS at most).
alarm_text(const msg[],text[],len,rgb[][3],r,g,b,tr,tg,tb)
{
	new towns[SA_ROWS][SA_NAME],n = alarm_towns_timed(towns,SA_ROWS),src[192],row[192],line[192],rows,at,i

	for(new t;t < n;t++)
	{
		strtoupper(towns[t])
		alarm_no_percent(towns[t])
	}

	copy(src,charsmax(src),msg)
	alarm_no_percent(src)
	text[0] = 0

	for(;;)
	{
		i = 0
		while(src[at] && src[at] != '|')
		{
			if(i < charsmax(row))
				row[i++] = src[at]
			at++
		}
		row[i] = 0

		if(contain(row,"{town}") >= 0)
		{
			for(new t;t < n && rows < SA_ROWS;t++)
			{
				copy(line,charsmax(line),row)
				replace_string(line,charsmax(line),"{town}",towns[t])
				rows = alarm_row(text,len,line,rgb,rows,tr,tg,tb)
			}
		}
		else if(rows < SA_ROWS)
			rows = alarm_row(text,len,row,rgb,rows,r,g,b)

		if(!src[at])
			break

		at++
	}

	return rows
}

alarm_row(text[],len,const line[],rgb[][3],rows,r,g,b)
{
	if(rows)
		add(text,len,"^n")

	add(text,len,line)

	rgb[rows][0] = r
	rgb[rows][1] = g
	rgb[rows][2] = b

	return rows + 1
}

// the banner, on a beat that pops: an H9 game's notice, every other game's centre print
alarm_draw()
{
	new msg[192]
	get_pcvar_string(p_Msg,msg,charsmax(msg))

	if(!msg[0])
		return

	new Float:every = get_pcvar_float(p_Every),Float:now = get_gametime()

	if(!g_PopDue && every > 0.0 && now - g_PopAt < every)
		return

	g_PopDue = false
	g_PopAt = now

	new text[192],rgb[SA_ROWS][3],rows,r,g,b,tr,tg,tb

	alarm_rgb(p_Rgb,r,g,b)
	alarm_rgb(p_TownRgb,tr,tg,tb)

	rows = alarm_text(msg,text,charsmax(text),rgb,r,g,b,tr,tg,tb)
	if(!rows)
		return

	new Float:hold = SA_SHOW,Float:fade = SA_FADE

	if(every <= 0.0)
	{
		hold = (g_WavLen > SA_TEXT_BEAT ? g_WavLen : SA_TEXT_BEAT) + 0.4
		fade = 1.0
	}

	for(new id = 1;id <= g_Max;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id))
			continue

		// a game that draws a status keeps the banner there (alarm_status)
		if(h9vgui_protocol(id) >= H9VGUI_STATUS_PROTOCOL)
			continue

		if(h9vgui_supported(id))
			h9vgui_notice_lines(id,"siege.alarm",H9V_NOTICE_BANNER,text,hold,fade,r,g,b,rgb,rows)
		else
			client_print(id,print_center,"%s",text)
	}
}

// the banner as a status, to every game that draws one, when its text is not what that game was last sent
alarm_status()
{
	new msg[192]
	get_pcvar_string(p_Msg,msg,charsmax(msg))

	new text[192],rgb[SA_ROWS][3],rows,r,g,b,tr,tg,tb

	if(msg[0])
	{
		alarm_rgb(p_Rgb,r,g,b)
		alarm_rgb(p_TownRgb,tr,tg,tb)
		rows = alarm_text(msg,text,charsmax(text),rgb,r,g,b,tr,tg,tb)
	}

	if(!rows)
	{
		alarm_status_clear()
		return
	}

	for(new id = 1;id <= g_Max;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id) || h9vgui_protocol(id) < H9VGUI_STATUS_PROTOCOL)
			continue

		if(equal(text,g_StatusSent[id]))
			continue

		if(h9vgui_status_lines(id,"siege.alarm",H9V_NOTICE_BANNER,text,r,g,b,rgb,rows))
			copy(g_StatusSent[id],charsmax(g_StatusSent[]),text)
	}
}

// the banner's status taken off every game that has it
alarm_status_clear()
{
	for(new id = 1;id <= g_Max;id++)
	{
		if(!g_StatusSent[id][0])
			continue

		g_StatusSent[id][0] = 0

		if(is_user_connected(id))
			h9vgui_status(id,"siege.alarm","",0,0,0)
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the citizens

// THE decision of the citizens: raised while the siege wants them and nobody else holds the insurgency; put down when the siege no longer wants them, only if the siege raised them
bots_sync()
{
	new bool:on = !g_NoSiege && get_pcvar_num(p_Bots) != 0 && ARP_H9_SiegeAny() > 0
	new bool:want = on && get_cvar_num("arp_teamplay_on") > 0 && get_cvar_num("tsrp_roambots_active") > 0
	new bool:raised = get_cvar_num("tsrp_roambots_insurgency") > 0

	if(on && !want)
	{
		if(!g_BotsSaid)
		{
			g_BotsSaid = true
			log_amx("[SIEGE] the citizens are not raised: they need team play (arp_teamplay_on %d) and citizens out (tsrp_roambots_active %d)",get_cvar_num("arp_teamplay_on"),get_cvar_num("tsrp_roambots_active"))
		}
	}
	else
		g_BotsSaid = false

	if(g_BotsMine && !raised)
	{
		g_BotsMine = false
		g_BotsHold = true
		log_amx("[SIEGE] the insurgency was ended by hand: the bots stay civilians until the next siege")
	}

	if(!want)
	{
		g_BotsHold = false

		if(g_BotsMine)
			bots_put_down()

		return
	}

	if(g_BotsHold || raised)
		return

	bots_raise()
}

bots_raise()
{
	server_cmd("tsrp_roambots_insurgency_set 2 siege")
	server_exec()

	g_BotsMine = get_cvar_num("tsrp_roambots_insurgency") > 0

	// a tsrp_roambots that did not take it is not asked again every second
	if(!g_BotsMine)
	{
		g_BotsHold = true
		log_amx("[SIEGE] tsrp_roambots_insurgency_set did not raise the citizens: they stay civilians for this siege")
	}
}

bots_put_down()
{
	server_cmd("tsrp_roambots_insurgency_set 0 siege")
	server_exec()

	g_BotsMine = false
}
