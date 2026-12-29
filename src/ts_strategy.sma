/*
 * ts_strategy.sma -- STRATEGY, a mode for ts_matchmode (milestone M1: the core).
 *
 * Two sides on a large map, each with a COMMANDER its players vote for, a CREDIT POOL its refineries fill and only the
 * commander spends and its respawns are paid from, buildings the commander places, and four goals to win, each behind a cvar. The rules sheet is docs\STRATEGY.txt (the section numbers below are its); every number here is a cvar
 * (configs\ts_strategy.cfg), a placeholder until the owner approves the sheet.
 *
 * WHICH MAPS. A map named h9_st_<name>. st_enabled 0 turns the mode off everywhere; a map's mapconfig may set it for itself.
 * The claim is ts_matchmode's (tsm_mode_claim "strategy"): no round clock (st_timelimit is the mode's own, 0 none), no sudden
 * death, one round is the match, late joiners come in. What a respawn costs is st_respawn_mode, read at the claim: "credits"
 * (the default: st_respawn_cost credits times the class's weight from the side's pool, and an empty pool respawns nobody; nobody is ever counted out by
 * ts_matchmode, TSM_MODE_ENDLESS), "tickets" (one pool of TICKETS a side, ts_matchmode's TSM_MODE_LIFE_POOL: a death draws its
 * class's st_class_cost) or "free".
 *
 * THE PHASES (st_phase, st_phase_changed in include\st_api.inc):
 *   LOBBY      ts_matchmode's warmup: the teams fill and players stand for commander (.volunteer, .unvolunteer). ts_matchmode's
 *              ready-up never starts a Strategy match: this plugin holds tsm_live_gate at 1 for the map (its gate-off start never
 *              runs) and st_loadout refuses .ready in the lobby. This plugin begins the match (amx_match_start, ts_matchmode's own
 *              forced start) once st_lobby_time is up, each side has st_lobby_min_side players (its bots counting as fill) and a
 *              human is on a side (include\st_rules.inc St_LobbyWait); amx_st_start begins it at once. The warmup bar (ts_matchmode's
 *              "tsm.bar" status) says what it waits for: lobby_bar writes the lobby's line there each second.
 *   VOTE       a match has begun: each side votes for one of its volunteers from a menu (.vote). The most votes win at
 *              st_vote_time, a tie going to the earlier volunteer; volunteers but no votes, the earliest volunteer; no
 *              volunteers, a DRAFT of every human of the side for st_vote_draft_time more seconds; no votes in the draft, an
 *              EMPTY CHAIR, which any human may take with .command. A candidate with more than st_vote_majority of his side's
 *              humans wins at once. Bots never vote and never stand.
 *   COUNTDOWN  both sides decided: st_countdown seconds. The credit pools (st_start_credits) and, in the tickets mode, the
 *              tickets (st_tickets_base plus st_tickets_perplayer a player) are set as it starts.
 *   PLAY       income comes in (below) and the win is checked every second.
 *   END        decided: the win is shown and held st_end_time seconds (buildings take no damage, no income, no respawn waves),
 *              then the winner goes to ts_matchmode (tsm_end_round), which ends the match and goes back to warmup. If ts_matchmode
 *              ends the round itself in the meantime (a forfeit, the sides emptied, amx_match_cancel), its end stands.
 *
 * THE COMMANDER (3). Only he spends the pool (st_pool_spend refuses anyone else, and everyone while the chair is empty), so
 * only he places or razes buildings (st_build). .resign steps down. A commander who leaves or changes side, steps down or is
 * voted out is replaced by a REPLACEMENT VOTE: volunteers stand for st_revote_volunteer seconds, then the side votes for
 * st_revote_time, with the same rules.
 *
 * THE AI COMMANDER (3.8). A side's chair may be held by the AI (st_aicmdr.amxx plays it): g_ai, a flag beside g_commander, which stays 0,
 * so st_commander(side) never hands anybody an id that is no player; st_commander_present says whether anybody commands (the pool is
 * frozen only when not) and st_commander_name what to call either. The AI is a candidate in every vote (ST_VOTE_AI) while st_ai_commander is
 * not 0; with 1 it also takes the chair of a side where nobody stood and nobody voted, and of a side with no humans. .aicommander brings
 * it into an empty chair; .command (or .volunteer) while it commands takes over, at once by a side's only human, else by a replacement
 * vote during which it goes on commanding; .mutiny votes it out, and it cannot stand in the vote that follows.
 *
 * MUTINY (3.6). A human of the side, not the commander, types .mutiny: every human of the side but the commander gets a Yes/No
 * menu for st_mutiny_time seconds, the starter's vote a Yes. It passes once the Yes votes are more than st_mutiny_ratio of the
 * side's humans without the commander (one who does not vote counts against it) and fails at the time or once it can no longer
 * pass. Not in the first st_mutiny_grace seconds of a term, not within st_mutiny_cooldown of a failed one on the side or
 * st_mutiny_player_cooldown of the starter's last, not with fewer than st_mutiny_min_humans humans. A removed commander cannot
 * stand in the next vote (st_mutiny_bar 1) nor take an empty chair this match.
 *
 * INCOME (4). Every st_refinery_tick seconds each node with a finished refinery of a side pays st_refinery_amount times its
 * richness, while its zone is the side's or neutral and no enemy is taking it; a deployed command truck pays st_truck_income.
 * In the tickets mode, every st_refinery_ticket_tick seconds each such refinery adds st_refinery_tickets tickets, and every
 * st_zone_ticket_tick seconds each zone a side holds adds st_zone_tickets. The pool stops at st_credit_cap, the tickets at
 * st_tickets_cap.
 *
 * WINNING BY TICKETS (13.0, st_win_mode 1, which ts_strategy.cfg sets). Both sides begin with the same match tickets (st_match_tickets
 * and more for each player); every death takes st_match_death, and a side that holds fewer zones than the other bleeds st_match_bleed a
 * minute for each zone it is behind. A side at 0 has lost. A side whose BASE is destroyed has lost at once: its command truck gone (it can
 * build nothing) and no finished barracks left (nobody comes back). After st_match_time minutes the side with more tickets wins. These
 * tickets only go down and are a score of their own: credits, refineries and st_respawn_mode go on as they are. score_tick, score_*.
 *
 * WINNING BY TOTAL VICTORY (13.1, st_win_mode 0, include\st_rules.inc). The owner's rule: a side wins when it meets EVERY goal switched on, at once, and keeps
 * them all met for st_win_hold seconds: st_win_nodes (every node refined by the side and paying), st_win_truck (the enemy's
 * truck destroyed), st_win_zones (every zone held), st_win_buildings (every enemy building and frame destroyed). A goal switched
 * off is skipped; with none on, only the time limit, a forfeit or an admin ends the match. st_win_wipe (the tickets mode only)
 * is a win of its own: the enemy has no tickets and nobody alive. Both sides in the same second is a draw. st_timelimit minutes
 * (0 none): more goals met, then more zones, then more paying refineries, then more value standing, else a draw.
 *
 * THE MAP'S OBJECTS. The zones, the resource nodes and the bases are the map's (info_st_zone, info_st_node, info_st_base, read
 * from the BSP at the claim, and configs/strategy/<map>.ini over them: load_map_objects). Who holds a zone, whose refinery
 * stands on a node, the buildings, the trucks and the spawn points are reported by st_build and the plugins after it
 * (include\st_api.inc), which may also register zones and nodes of their own. This plugin makes no entity.
 *
 * RESPAWNS (11). A side respawns only while it has a standing, finished barracks (a ready ST_SPAWN_BARRACKS point) and, in
 * the credits mode, credits for a respawn: without them its timed waves are off (tsm_wave_seconds -1) and its dead wait. Each
 * respawn in play takes st_respawn_cost times the class's weight (st_class_cost) from the pool as the player is armed. The
 * commander's own purchases (st_pool_spend) cannot take the pool below st_respawn_reserve: those credits are the respawns'. Radios and APCs take players
 * only while a barracks stands. A player respawns at the spawn point he chose (.spawn, st_spawn_choose; automatic: the side's
 * first ready barracks): ts_matchmode places the wave as it always does and this plugin moves him on as he is armed
 * (tsm_armed). One armed where his side has no usable point or cannot pay (a forced wave, the Officer's reinforcements) is
 * taken out again without a death on his score. With st_base_respawn 1 a side respawns at its own base, free, before the match
 * is in play.
 *
 * NEUTRAL DEFENDERS. Each field zone (not a base zone) that starts neutral is held by st_neutral_defenders defenders of no side
 * (msscript's guard posts of side 99, ST_DEF_EACH a post, and its monsters at a point, sent as the countdown starts), who fight both
 * teams. While any of them is alive inside the zone it cannot be taken (st_zone_can_take, st_zone_defenders). Once they are all
 * dead, or a team takes the zone, their posts are called off and their mutants sent away; with st_neutral_respawn above 0 a
 * neutral zone gets its full set back once no player has been inside it for that many seconds, and never once a side has captured it.
 * st_neutral_kind (or the zone's own kind key, and its defenders key for the count) says who they are: soldiers, mutants or
 * mixed (half and half, rounded towards soldiers). The mutants are msscript_monster_at ST_DEF_MUTANT, tagged with the zone's
 * number and leashed to its radius plus ST_DEF_LEASH; msscript_monster_at_end sends them off. The soldiers wear st_neutral_model
 * (the green soldier, models/player/soldier), and fight both teams' players and soldiers from the foes line. Each post carries
 * one rifle of st_neutral_gun, the posts taking them in turn; the map's guards.ini must name every one of TS's (gun <name>), not H9's own.
 *
 * ROAMING MUTANTS (16). st_mutants 1: msscript's match mutants, st_mutant_max alive at once (at most 32), one about every
 * st_mutant_every seconds; this map's values are put back as it ends (roaming_mutants).
 *
 * SANDSTORMS. The first sandstorm blows st_sandstorm_first minutes after the map begins, then one every st_sandstorm_every minutes,
 * each for st_sandstorm_for minutes (h9_weather_set; storm_tick); h9_weather rolls each in and out over h9_weather_stormramp seconds.
 * Acid rain now and then, out of the sandstorms' way: every st_acidrain_every minutes (0: never) for st_acidrain_for (acid_tick).
 *
 * THE VIEW DISTANCE (docs/STRATEGY.txt 20.4). Every Strategy map is seen to st_viewdist units at most (0: the map's own far clip):
 * when the mode claims the map, sv_zmax is brought down to st_viewdist / 1.73 if the map's own (its MaxRange) is farther, and the
 * renderer stops drawing at 1.73 x sv_zmax. client.dll pulls the map's haze in to end there, or brings one in the colour of the
 * sky's horizon where the map has none (client.dll item 340), so the cut is all haze; a player's cl_h9_viewdist can only shorten it.
 * A mapconfig may set st_viewdist for its map (a shorter one; the next map's MaxRange puts sv_zmax back).
 *
 * THE TEAMS' NAMES AND MODELS are the match mode's, changed where its are (configs\ts_matchmode.cfg and a map's
 * ts\mapconfigs\<map>.cfg): tsm_team1_name_h9 / tsm_team2_name_h9 name the sides in the HUD and the end text (side_name), and
 * the class models are tsm_classN's. Strategy has no names or models of its own.
 *
 * THE AI SOLDIERS. While the mode runs it publishes arp_h9_guard_foes, "1:<ids>;2:<ids>;99:<ids>", from each living player's team
 * (pev->team, else his match side): msscript's soldiers of side 1 shoot side 2's players and bots and the other way round, the
 * neutral defenders (99) shoot both, and
 * RCBot reads the same line. Apollo RP's ARP_H9Guards publishes it on roleplay maps; ARP_Core pauses it everywhere else.
 *
 * Written to the same rules as ts_matchmode.sma, for a strict compiler and a strict log: ASCII only, explicit braces, no
 * warnings. GPLv3, as the other plugins (src\LICENSE-GPLV3.txt). Nothing in it is taken from another game's code.
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <tsm_api>
#define ST_CORE
#include <st_api>
#include <st_side>
#include <h9_presence>   // whose havoc9.org account is an admin's (st_dev_access)
#include <st_dev>
#include <st_home>   // who is sent to his own side's base, and when
#include <st_menu>
#include <st_party>   // the Strategy window's Team tab (st_menu.amxx, docs\STRATEGY.txt 15.8)
#include <h9_uinfo> // the one-flag userinfo keys, one by one or packed in _h9f (h9_uinfo_get)
#include <h9_vgui>  // the warmup bar's status slot, "tsm.bar" (lobby_bar)

#define PLUGIN  "TS Strategy"
#define VERSION "0.1"
#define AUTHOR  "tsm"

// Printed by amx_st_status, so there is never any doubt which build is loaded.
#define ST_BUILD "0.1-m1core"

#define ST_SLOTS          129       // player ids 1..128
#define ST_TASK_CLAIM     72401
#define ST_TASK_TICK      72402
#define ST_TASK_FOES      72403
#define ST_TASK_VOTEOPEN  72404
#define ST_TASK_ENDHOLD   72405
#define ST_TASK_VIEWDIST  72406   // st_viewdist changed: applied (apply_view_distance)
#define ST_EMPTY_SECONDS  10.0    // a running match with nobody on either side this long is cancelled (empty_watch)
#define ST_FOES_LEN       2048
#define ST_VOTE_ITEMS     64        // most candidates a vote counts
#define ST_CLASSES        16        // most classes st_class_cost names
#define ST_KV_MAX         24        // most keys an info_st_* entity is read with
#define ST_DEF_POSTS      64        // msscript's guard posts (GD_POSTS); ARP_H9Guards, which uses them on roleplay maps, is paused here
#define ST_DEF_EACH       4         // soldiers at one post (msscript's GD_EACH)
#define ST_NEUTRAL        99        // the side of a post of no faction (Apollo RP's side neutral, msscript's GD_SIDE_NEUTRAL)
#define ST_DEF_MUTANT     "mutant"  // the neutral mutant defenders' monster, as msscript_monster_at names it (the adventure's Mutant)
#define ST_DEF_LEASH      256.0     // how far past its zone's edge a mutant defender chases (12.5)
#define ST_DEF_GUNS "ripsaw halcyon jackal kestrel"   // st_neutral_gun: the defenders' rifles, H9's own
#define ST_DEF_AT_MAX     48        // msscript's AT_MAX: monsters at a point alive at once (place.cpp)
#define ST_LURK_MAX       32        // msscript's LURK_MAX: roaming mutants alive at once (lurkers.cpp)
#define DK_SOLDIERS       0
#define DK_MUTANTS        1
#define DK_MIXED          2

#pragma dynamic 32768                // cells of stack and heap: the foes line and the map's lines are long

// The stages of a side's commander vote (g_vote_stage).
#define VS_NONE           0
#define VS_VOLUNTEER      1         // a replacement vote's first seconds: volunteers stand, nobody votes yet
#define VS_VOTE           2         // the side votes for its volunteers
#define VS_DRAFT          3         // nobody volunteered: the side votes for any of its humans

// The AI commander (3.8).
#define ST_VOTE_AI        9999      // the AI as a candidate, where a player's id would stand (g_vote_for)
#define ST_AI_NAME        "AI Commander"

new g_cv_vote_alone;
new g_cv_enabled, g_cv_desc, g_cv_vote_time, g_cv_draft_time, g_cv_vote_major, g_cv_countdown, g_cv_revote_vol, g_cv_revote_time;
new g_cv_mutiny, g_cv_mut_grace, g_cv_mut_time, g_cv_mut_ratio, g_cv_mut_cool, g_cv_mut_pcool, g_cv_mut_min, g_cv_mut_bar;
new g_cv_start_credits, g_cv_ref_amount, g_cv_ref_tick, g_cv_ref_tickets, g_cv_ref_ticket_tick, g_cv_truck_income, g_cv_credit_cap;
new g_cv_tk_base, g_cv_tk_perplayer, g_cv_tk_cap, g_cv_zone_tickets, g_cv_zone_ticket_tick, g_cv_class_cost;
new g_cv_win_nodes, g_cv_win_truck, g_cv_win_zones, g_cv_win_bld, g_cv_win_wipe, g_cv_win_hold, g_cv_timelimit;
new g_cv_win_mode, g_cv_sc_base, g_cv_sc_per, g_cv_sc_death, g_cv_sc_bleed, g_cv_sc_after, g_cv_sc_time, g_cv_key, g_cv_key_w, g_cv_sum;   // the tickets rules (13.0)
new g_cv_resp_wave, g_cv_resp_mode, g_cv_resp_cost, g_cv_base_respawn, g_cv_zone_spawns, g_cv_zone_people, g_cv_foes, g_cv_hud;
new g_cv_def_count, g_cv_def_kind, g_cv_def_respawn, g_cv_def_model, g_cv_storm_every, g_cv_storm_for, g_cv_storm_first;
new g_cv_def_gun;                               // st_neutral_gun
new g_cv_infolines; // st_info_lines: AMXX's timed information line on Strategy maps too
new g_cv_viewdist; // st_viewdist: the farthest a Strategy map is seen (apply_view_distance)
new Float:g_map_zmax;      // the map's own sv_zmax before st_viewdist (apply_view_distance)
new Float:g_viewdist_was;  // the st_viewdist last applied
new g_cv_acid_every, g_cv_acid_for;
new Float:g_storm_next, Float:g_storm_end;
new Float:g_acid_next;            // the next acid rain (st_acidrain_every); it and a sandstorm share g_storm_end: one at a time
new g_acid_every_was = -1;        // st_acidrain_every as acid_tick last saw it
new g_cv_mutants, g_cv_mutant_max, g_cv_mutant_every;
new g_cv_lobby_time, g_cv_lobby_soon, g_cv_lobby_min, g_cv_end_time;
new Float:g_lobby_end;   // when st_lobby_time is up (2.1), set as the lobby starts
new g_end_winner;        // the decided winner, handed to ts_matchmode after st_end_time (2.5)
new g_end_reasons;       // and why (ST_WIN_*), for the end's line on the match bar
new Float:g_end_at;      // when that hand-off is due
new g_teamspec_was = -1;   // mp_teamchange_spectate as it was before this map cleared it (see claim)
new g_livegate_was = -1;   // tsm_live_gate as it was before this map held it at 1 (see claim)
new Float:g_empty_since;   // a running match with nobody on either side, since (empty_watch)
new g_mut_was_max = -1, g_mut_was_every = -1;   // msscript's roaming-mutant cvars as they were before this map set them   // the sandstorm timer: the next storm, and the end of the one blowing (0: none)
new g_cv_foes_out;   // arp_h9_guard_foes

new bool:g_have_core = true;   // cleared by the native filter when ts_matchmode is not loaded
new bool:g_active = false;     // this map is claimed for Strategy
new g_mapname[32];
new g_phase = ST_PHASE_OFF;
new g_resp_mode = ST_RESPAWN_CREDITS;   // st_respawn_mode as the claim read it

// The commanders and the credit pools, by side (1, 2).
new g_commander[ST_SIDES + 1];
new bool:g_ai[ST_SIDES + 1];              // the AI holds the chair (g_commander is 0 then)
new bool:g_ai_barred[ST_SIDES + 1];       // voted out by a mutiny: no candidate in the side's next vote
new g_cv_ai, g_fw_ai = -1;
new g_ai_brain = -1;                 // whether st_aicmdr.amxx is loaded (-1: not looked up yet)
new Float:g_term_start[ST_SIDES + 1];
new g_pool[ST_SIDES + 1];

// The commander vote, by side, and each player's part in it.
new g_vote_stage[ST_SIDES + 1];
new Float:g_vote_end[ST_SIDES + 1], Float:g_vote_told[ST_SIDES + 1];   // told: the vote whose "nobody is running" was said
new g_vote_for[ST_SLOTS];      // whom this player voted for (a player id), 0 none
new g_volunteer[ST_SLOTS];     // the order in which he volunteered (1 the first), 0 not
new g_vol_seq;
new g_line[ST_SLOTS];          // his place in line: the order he came on the server
new g_line_seq;
new bool:g_barred[ST_SLOTS];   // mutinied out: not a candidate in his side's next vote (st_mutiny_bar)
new bool:g_mutinied[ST_SLOTS]; // mutinied out this match: cannot take an empty chair

// The mutiny, by side.
new bool:g_mut_open[ST_SIDES + 1];
new Float:g_mut_end[ST_SIDES + 1];
new Float:g_mut_next[ST_SIDES + 1];       // no new mutiny on this side before then
new g_mut_vote[ST_SLOTS];      // 0 none, 1 yes, 2 no
new Float:g_mut_pnext[ST_SLOTS];

// The countdown and the play.
new Float:g_count_end;
new Float:g_play_start;
new g_hold[ST_SIDES + 1];                 // seconds each side has met every goal switched on without a break
new g_ref_left, g_reftk_left, g_zonetk_left;

// The tickets rules (13.0, st_win_mode 1): the match's own score, by side.
new g_rules = ST_RULES_TOTAL;             // the rules of this match, read as its countdown starts
new g_score[ST_SIDES + 1];                // match tickets left
new g_score_start;                        // what both began with
new g_score_was[ST_SIDES + 1];            // as the last tick left them (score_news)
new g_score_debt[ST_SIDES + 1];           // the bleeding not yet taken, in sixtieths of a ticket
new g_score_rate[ST_SIDES + 1];           // tickets a minute it bleeds now
new bool:g_out[ST_SIDES + 1];             // it has lost: no tickets, or no base
new bool:g_key_told;                      // the players were told of the key zone
new g_key_zone;                           // the key zone (st_key_zone), 0 none: it counts st_key_zone_weight zones for the bleeding
// The match's summary (13.4): counted while it is played, sent as it ends.
new g_sum_kills[ST_SLOTS], g_sum_deaths[ST_SLOTS], g_sum_zones[ST_SLOTS];
new g_back_n[ST_SIDES + 1][4];   // how a side's people came back in this match (back_log)
new g_sum_skills[ST_SIDES + 1], g_sum_blds[ST_SIDES + 1], g_sum_vehs[ST_SIDES + 1];   // a side's kills, and its buildings and vehicles lost
new bool:g_sum_sent;
new g_score_total, g_score_left;          // seconds: st_match_time, and what is left of it (-1 no limit)
new Float:g_line_next;                    // when the match bar's line is said again (score_line)
new g_score_lead, Float:g_lead_told;      // who leads, and when that was last said
new bool:g_bled[ST_SIDES + 1], Float:g_bled_told[ST_SIDES + 1], g_bled_for[ST_SIDES + 1];   // the bleeding last said to the side; how long it has been otherwise
new bool:g_had_barracks[ST_SIDES + 1];    // it has had one in this match
new g_edge[ST_SIDES + 1], g_edge_for[ST_SIDES + 1];   // how near its base is to the end, as last said (score_edge)
new Float:g_edge_told[ST_SIDES + 1];
#define ST_SCORE_JOINS     90              // seconds of play in which players who come raise both sides' tickets (score_joins)
#define NOTE_OP_SUMMARY   22              // H9StNote: the match's summary (13.4, client h9_stsum_v2.h)
#define ST_BLEED_SETTLES  4               // seconds a change of the bleeding lasts before it is said: a zone in the balance goes to and fro
#define ST_BLEED_AGAIN    60.0            // seconds between two such lines to a side
#define ST_LEAD_AGAIN     60.0            // seconds between two changes of the lead that are said
#define ST_EDGE_AGAIN     45.0            // seconds between two warnings that enemies stand at the last thing that keeps a base alive
#define ST_EDGE_REACH     1800.0          // and how near they are then

// The map's objects, as their plugins registered and reported them.
new g_zone_n;
new Float:g_zone_org[ST_MAX_ZONES + 1][3];
new Float:g_zone_rad[ST_MAX_ZONES + 1];
new g_zone_owner[ST_MAX_ZONES + 1];
new g_zone_taker[ST_MAX_ZONES + 1];
new Float:g_zone_since[ST_MAX_ZONES + 1];      // when its owner last changed (st_zone_spawns)
new g_zone_prog[ST_MAX_ZONES + 1];             // how far its taker is, 0 to 100 (st_zones reports it); -1 unknown or nobody
new g_zone_letter[ST_MAX_ZONES + 1];          // 'A' ... from the map; 0 for a zone a plugin registered
new g_zone_name[ST_MAX_ZONES + 1][32];
new Float:g_zone_height[ST_MAX_ZONES + 1];
new g_zone_linkstr[ST_MAX_ZONES + 1][32];
new g_zone_links[ST_MAX_ZONES + 1];            // the linked zones, as St_ZoneBit bits
new g_zone_base[ST_MAX_ZONES + 1];
new g_zone_start[ST_MAX_ZONES + 1];
new g_zone_def[ST_MAX_ZONES + 1];              // its neutral defenders alive inside it, counted each second
new bool:g_zone_def_on[ST_MAX_ZONES + 1];      // its guard posts are sent to msscript
new Float:g_zone_def_back[ST_MAX_ZONES + 1];   // st_neutral_respawn: when they come back (0: not due)
new bool:g_zone_def_done[ST_MAX_ZONES + 1];    // a side has captured it once: its defenders are gone for the rest of the match
new g_zone_def_sent[ST_MAX_ZONES + 1];         // how many were sent to it, for the log
new g_def_held;                                // times a killed one was held back because somebody was near or looked
new Float:g_def_from, g_def_told;              // the log: when the first were sent, and how many of its four looks are done
new bool:g_zone_def_seen[ST_MAX_ZONES + 1];    // some of its posted defenders have been seen alive (so none alive means cleared)
new bool:g_zone_def_mutants[ST_MAX_ZONES + 1]; // mutants were placed for it (msscript_monster_at, tagged with its number)
new g_zone_mut_sent[ST_MAX_ZONES + 1];         // how many
new g_zone_defn[ST_MAX_ZONES + 1];             // its "defenders" key; -1: st_neutral_defenders
new g_zone_kind[ST_MAX_ZONES + 1];             // its "kind" key (DK_*); -1: st_neutral_kind
new g_post_zone[ST_DEF_POSTS + 1];             // the zone each msscript guard post of ours guards (0: none)
new g_node_n;
new Float:g_node_org[ST_MAX_NODES + 1][3];
new Float:g_node_rich[ST_MAX_NODES + 1];
new g_node_zone[ST_MAX_NODES + 1];
new g_node_owner[ST_MAX_NODES + 1];
new g_node_frame[ST_MAX_NODES + 1];            // the side whose refinery frame stands on it (0 none; a finished one is g_node_owner)
new g_node_tname[ST_MAX_NODES + 1][32];
new g_node_name[ST_MAX_NODES + 1][32];
new g_node_zletter[ST_MAX_NODES + 1];
new g_node_home[ST_MAX_NODES + 1];

new g_cv_sides, g_cv_sides_play;   // st_sides (the server's choice) and st_sides_play (what this map plays)
new g_sides_asked;                 // st_sides as this map started
new g_sides_short[128];            // why fewer sides play than st_sides asks, told to admins; "" when nothing is short
// the class models of sides 3 and 4, from their faction files: precached as the map loads, given to ts_matchmode after the claim
#define ST_FMODELS 24
#define ST_TASK_SHORT     91500    // + player: the line about missing bases to an admin who joins
new g_fmodel_side[ST_FMODELS], g_fmodel_class[ST_FMODELS][32], g_fmodel[ST_FMODELS][ST_MODEL_NAME + 1], g_fmodel_n;
new g_bases_mask;                  // bit side: the map has a base for it, sides 1 to ST_SIDES_MAX

// The bases (info_st_base), by side.
new bool:g_base_have[ST_SIDES + 1];
new Float:g_base_org[ST_SIDES + 1][3];
new Float:g_base_yaw[ST_SIDES + 1];
new Float:g_base_barracks[ST_SIDES + 1][4];
new bool:g_base_has_barracks[ST_SIDES + 1];
new Float:g_base_radius[ST_SIDES + 1];

// The keys of the info_st_* entity being read.
new g_kk[ST_KV_MAX][32];
new g_kv[ST_KV_MAX][128];
new g_kn;
new g_bld_n;
new g_bld_side[ST_MAX_BUILDINGS + 1];
new g_bld_ent[ST_MAX_BUILDINGS + 1];
new g_bld_kind[ST_MAX_BUILDINGS + 1];
new bool:g_bld_alive[ST_MAX_BUILDINGS + 1];
new g_bld_cost[ST_MAX_BUILDINGS + 1];
new bool:g_bld_ready[ST_MAX_BUILDINGS + 1];   // finished (st_building_ready); false: a frame
new bool:g_truck_placed[ST_SIDES + 1];
new bool:g_truck_alive[ST_SIDES + 1];
new bool:g_truck_deployed[ST_SIDES + 1];
new g_truck_ent[ST_SIDES + 1];

// Spawn points and respawning.
new bool:g_sp_used[ST_MAX_SPAWNS + 1];
new g_sp_side[ST_MAX_SPAWNS + 1];
new g_sp_kind[ST_MAX_SPAWNS + 1];
new bool:g_sp_ready[ST_MAX_SPAWNS + 1];
new Float:g_sp_org[ST_MAX_SPAWNS + 1][3];
new Float:g_sp_yaw[ST_MAX_SPAWNS + 1];
new g_sp_ent[ST_MAX_SPAWNS + 1];
new g_sp_stock[ST_MAX_SPAWNS + 1];       // st_supply's: respawns left there; -1 no limit (the default)
new bool:g_sp_free[ST_MAX_SPAWNS + 1];   // st_supply's: a respawn there costs no credits
new g_fw_supply;
new g_spawn_choice[ST_SLOTS];
// A side's own base: the map's info_player_team1 / 2 (home_load), and the side each player was last found or put right for (home_update).
#define ST_HOME_SPOTS 64
new Float:g_home_at[ST_SIDES + 1][ST_HOME_SPOTS][3];
new Float:g_home_yaw[ST_SIDES + 1][ST_HOME_SPOTS];
new g_home_n[ST_SIDES + 1];
new g_home[ST_SLOTS];
new bool:g_resp_open[ST_SIDES + 1];
new Float:g_wave_next[ST_SIDES + 1];                    // when the side's next timed wave comes, for the status panel; 0 not known
new Float:g_free_until[ST_SLOTS];            // armed by then: a forced wave st_forcewave has paid for, no respawn price
new bool:g_was_dead[ST_SLOTS]; // died since the match began: his next arming is a respawn
new g_sides_sig[ST_SLOTS];     // what the team select window was told last
new Float:g_sides_at[ST_SLOTS]; // and when it is told again
new g_played[ST_SLOTS];        // seconds of play this match on a side (ranking: st_play_time)

// The forwards.
new g_fw_phase = -1, g_fw_commander = -1, g_fw_pool = -1, g_fw_won = -1, g_fw_resp = -1, g_fw_mutiny = -1, g_fw_start = -1;

// The commander's marks (3.2, 15.5; M2): ST_MARK_SLOTS a side, the kind (ST_MARK_*, 0 empty), the place, when and in what order each
// was put down, and by whom. st_mark_set / st_mark_clear / st_mark_info; st_mark_placed and st_mark_removed are sent.
new g_mark_kind[ST_SIDES + 1][ST_MARK_SLOTS];
new Float:g_mark_org[ST_SIDES + 1][ST_MARK_SLOTS][3];
new Float:g_mark_at[ST_SIDES + 1][ST_MARK_SLOTS];
new g_mark_order[ST_SIDES + 1][ST_MARK_SLOTS];
new g_mark_by[ST_SIDES + 1][ST_MARK_SLOTS];
new g_mark_count;
new g_fw_mark_placed = -1, g_fw_mark_removed = -1;
new g_cv_mark_life, g_cv_mark_merge, g_cv_dev_h9;

new g_hud_sync;
new g_vote_menu[ST_SLOTS];
new Float:g_vote_tab_for[ST_SLOTS]; // the vote (by its end time) this player's Team tab was opened for, so a refresh does not open it again       // the commander vote's menu up on this player's screen (vote_menu), 0 none
new g_msg_note;     // H9StNote: the notices, the status panel and the live bars (STRATEGY.txt 15.10)
new g_msg_cash;                  // the game's TSCash (cash_tick), 0 until found
new g_class_w[ST_CLASSES + 1];   // st_class_cost: each class's weight for a respawn (1 where it says nothing)

/*
 * Lets every tsm_* native be missing instead of refusing to load (the pattern of the other mode plugins). A missing native
 * called at run time returns 0, which every caller below reads as "no core". The st_* natives are this plugin's own.
 */
public plugin_natives()
{
	set_native_filter("native_filter");
	register_library("st_api");

	register_native("st_active",            "nat_active");
	register_native("st_side",              "nat_side");
	register_native("st_dev_access",        "nat_dev_access");
	register_native("st_play_time",         "nat_play_time");
	register_native("st_is_bot",            "nat_is_bot");
	register_native("st_phase",             "nat_phase");
	register_native("st_end",               "nat_end");
	register_native("st_play_seconds",      "nat_play_seconds");
	register_native("st_commander",         "nat_commander");
	register_native("st_is_commander",      "nat_is_commander");
	register_native("st_commander_set",     "nat_commander_set");
	register_native("st_commander_present", "nat_commander_present");
	register_native("st_commander_name",    "nat_commander_name");
	register_native("st_ai_commander",      "nat_ai_commander");
	register_native("st_ai_commander_set",  "nat_ai_commander_set");
	register_native("st_ai_spend",          "nat_ai_spend");
	register_native("st_vote_candidate",    "nat_vote_candidate");
	register_native("st_pool_get",          "nat_pool_get");
	register_native("st_pool_add",          "nat_pool_add");
	register_native("st_pool_spend",        "nat_pool_spend");
	register_native("st_tickets_get",       "nat_tickets_get");
	register_native("st_tickets_add",       "nat_tickets_add");
	register_native("st_win_rules",         "nat_win_rules");
	register_native("st_score",             "nat_score");
	register_native("st_score_bleed",       "nat_score_bleed");
	register_native("st_score_left",        "nat_score_left");
	register_native("st_base_barracks",     "nat_base_barracks");
	register_native("st_base_edge",         "nat_base_edge");
	register_native("st_key_zone",          "nat_key_zone");
	register_native("st_zone_register",     "nat_zone_register");
	register_native("st_zone_report",       "nat_zone_report");
	register_native("st_zone_owner",        "nat_zone_owner");
	register_native("st_zone_count",        "nat_zone_count");
	register_native("st_zone_find",         "nat_zone_find");
	register_native("st_zone_info",         "nat_zone_info");
	register_native("st_zone_links",        "nat_zone_links");
	register_native("st_zone_can_take",     "nat_zone_can_take");
	register_native("st_zone_defenders",    "nat_zone_defenders");
	register_native("st_node_info",         "nat_node_info");
	register_native("st_base_info",         "nat_base_info");
	register_native("st_node_register",     "nat_node_register");
	register_native("st_node_report",       "nat_node_report");
	register_native("st_node_owner",        "nat_node_owner");
	register_native("st_node_count",        "nat_node_count");
	register_native("st_node_free_near",    "nat_node_free_near");
	register_native("st_building_register", "nat_building_register");
	register_native("st_building_report",   "nat_building_report");
	register_native("st_building_count",    "nat_building_count");
	register_native("st_building_max",      "nat_building_max");
	register_native("st_building_info",     "nat_building_info");
	register_native("st_building_ready",    "nat_building_ready");
	register_native("st_zone_taker",        "nat_zone_taker");
	register_native("st_zone_opens",        "nat_zone_opens");
	register_native("st_zone_spawn_why",    "nat_zone_spawn_why");
	register_native("st_zone_progress",     "nat_zone_progress");
	register_native("st_node_state",        "nat_node_state");
	register_native("st_truck_ent",         "nat_truck_ent");
	register_native("st_mark_info",         "nat_mark_info");
	register_native("st_mark_set",          "nat_mark_set");
	register_native("st_mark_clear",        "nat_mark_clear");
	register_native("st_truck_register",    "nat_truck_register");
	register_native("st_truck_report",      "nat_truck_report");
	register_native("st_truck_alive",       "nat_truck_alive");
	register_native("st_spawn_add",         "nat_spawn_add");
	register_native("st_spawn_supply",      "nat_spawn_supply");
	register_native("st_spawn_ent",         "nat_spawn_ent");
	register_native("st_spawn_remove",      "nat_spawn_remove");
	register_native("st_spawn_report",      "nat_spawn_report");
	register_native("st_spawn_list",        "nat_spawn_list");
	register_native("st_spawn_info",        "nat_spawn_info");
	register_native("st_can_respawn",       "nat_can_respawn");
	register_native("st_wave_forced",       "nat_wave_forced");
	register_native("st_respawn_mode",      "nat_respawn_mode");
	register_native("st_spawn_choice",      "nat_spawn_choice");
	register_native("st_spawn_choose",      "nat_spawn_choose");
	register_native("st_notify",            "nat_notify");
	register_native("st_notify_progress",   "nat_notify_progress");
	register_native("st_notify_has",        "nat_notify_has");
}

// st_vehicles' and st_command's (st_api.inc keeps them from the core): asked by stuck_update only, 0 where the plugin is not loaded
native st_vehicle_seat(id, &seat = 0);
native st_vehicle_board(id, ent, seat = 0);
native bool:st_in_command_view(id);
// st_aicmdr's: the held zone a dead bot is wanted at (st_zone_spawns), 0 where the plugin is not loaded
native st_ai_zone(id);
native rtv_vote_running();   // ts_rtv: the map vote is up or about to be; 0 without it

public native_filter(const name[], index, trap)
{
	if (!trap || equal(name, "rtv_", 4) || equal(name, "st_menu_", 8) || equal(name, "st_vehicle_", 11) || equal(name, "st_party_", 9) || equal(name, "st_in_command_view") || equal(name, "st_ai_zone"))
	{
		return PLUGIN_HANDLED;   // st_menu missing: the vote and mutiny menus stand (every call is behind st_menu_live); the others: nobody sits, looks down or comes back at a zone
	}
	if (equal(name, "h9p_", 4))
	{
		return PLUGIN_HANDLED;   // no h9_presence: nobody's account is known here, so nobody is havoc9.org's admin
	}
	if (equal(name, "tsm_", 4))
	{
		g_have_core = false;
		return PLUGIN_HANDLED;
	}
	return PLUGIN_CONTINUE;
}

/// What is wrong with a faction file a playing side names, told once a map in the log. A side that does not fight is not looked at.
public task_faction_check()
{
	for (new side = 3; side <= ST_SIDES_MAX; side++)
	{
		new path[160];
		if (!St_IsSide(side) || !st_faction_path(side, path, charsmax(path)))
		{
			continue;
		}
		new f = fopen(path, "rt");
		if (!f)
		{
			log_amx("st_faction%d: there is no %s", side, path);
			continue;
		}
		static line[512];
		new word[16], value[128];
		new const known[][] = { "name", "tag", "color", "emblem", "voice", "hands", "soldier", "mech", "pilot", "class" };
		while (!feof(f))
		{
			fgets(f, line, charsmax(line));
			trim(line);
			if (!line[0] || (line[0] == '/' && line[1] == '/'))
			{
				continue;
			}
			value[0] = EOS;
			parse(line, word, charsmax(word), value, charsmax(value));
			new k = 0;
			while (k < sizeof(known) && !equali(word, known[k]))
			{
				k++;
			}
			if (k >= sizeof(known))
			{
				log_amx("%s: unknown key ^"%s^"", path, word);
			}
			else if (value[0] && (equali(word, "soldier") || equali(word, "mech") || equali(word, "pilot")))
			{
				new mdl[160];
				formatex(mdl, charsmax(mdl), "models/player/%s/%s.mdl", value, value);
				if (strlen(value) > ST_MODEL_NAME || !file_exists(mdl, true))
				{
					log_amx("%s: %s ^"%s^" is left out (more than %d letters, or not installed)", path, word, value, ST_MODEL_NAME);
				}
			}
		}
		fclose(f);
	}
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR);

	// docs\STRATEGY.txt 18 names these and gives their first guesses; configs\ts_strategy.cfg explains each.
	g_cv_enabled        = register_cvar("st_enabled",                "1");
	g_cv_desc           = register_cvar("st_gamedesc",               "Strategy");
	g_cv_vote_time      = register_cvar("st_vote_time",              "30");
	g_cv_vote_alone     = register_cvar("st_vote_alone",             "12");    // the most of it on a side where only the AI stands; 0 the whole of it
	g_cv_draft_time     = register_cvar("st_vote_draft_time",        "15");
	g_cv_vote_major     = register_cvar("st_vote_majority",          "0.5");
	g_cv_countdown      = register_cvar("st_countdown",              "10");
	g_cv_revote_vol     = register_cvar("st_revote_volunteer",       "10");
	g_cv_revote_time    = register_cvar("st_revote_time",            "20");
	g_cv_mutiny         = register_cvar("st_mutiny",                 "1");
	g_cv_mut_grace      = register_cvar("st_mutiny_grace",           "120");
	g_cv_mut_time       = register_cvar("st_mutiny_time",            "30");
	g_cv_mut_ratio      = register_cvar("st_mutiny_ratio",           "0.5");
	g_cv_mut_cool       = register_cvar("st_mutiny_cooldown",        "180");
	g_cv_mut_pcool      = register_cvar("st_mutiny_player_cooldown", "300");
	g_cv_mut_min        = register_cvar("st_mutiny_min_humans",      "2");
	g_cv_mut_bar        = register_cvar("st_mutiny_bar",             "1");
	g_cv_ai             = register_cvar("st_ai_commander",           "1");
	g_cv_start_credits  = register_cvar("st_start_credits",          "1500");
	register_cvar("st_respawn_reserve",        "150");
	g_cv_ref_amount     = register_cvar("st_refinery_amount",        "25");
	g_cv_ref_tick       = register_cvar("st_refinery_tick",          "10");
	g_cv_ref_tickets    = register_cvar("st_refinery_tickets",       "1");
	g_cv_ref_ticket_tick = register_cvar("st_refinery_ticket_tick",  "20");
	g_cv_truck_income   = register_cvar("st_truck_income",           "5");
	g_cv_mark_life      = register_cvar("st_mark_life",              "0");     // seconds a commander's mark stays (0: until taken away)
	g_cv_mark_merge     = register_cvar("st_mark_merge",             "512");   // a new mark this near one of its kind moves that one
	g_cv_credit_cap     = register_cvar("st_credit_cap",             "20000");
	g_cv_tk_base        = register_cvar("st_tickets_base",           "300");
	g_cv_tk_perplayer   = register_cvar("st_tickets_perplayer",      "5");
	g_cv_tk_cap         = register_cvar("st_tickets_cap",            "2000");
	g_cv_zone_tickets   = register_cvar("st_zone_tickets",           "1");
	g_cv_zone_ticket_tick = register_cvar("st_zone_ticket_tick",     "30");
	g_cv_class_cost     = register_cvar("st_class_cost",             "1,1,1,2,1,1,2,1");
	g_cv_win_nodes      = register_cvar("st_win_nodes",              "1");
	g_cv_win_truck      = register_cvar("st_win_truck",              "1");
	g_cv_win_zones      = register_cvar("st_win_zones",              "1");
	g_cv_win_bld        = register_cvar("st_win_buildings",          "1");
	g_cv_win_wipe       = register_cvar("st_win_wipe",               "0");
	g_cv_win_hold       = register_cvar("st_win_hold",               "60");
	g_cv_timelimit      = register_cvar("st_timelimit",              "0");
	g_cv_win_mode       = register_cvar("st_win_mode",               "0");     // 1: match tickets, the base and a time limit (13.0); 0: total victory
	g_cv_sc_base        = register_cvar("st_match_tickets",          "60");
	g_cv_sc_per         = register_cvar("st_match_tickets_perplayer", "4");
	g_cv_sc_death       = register_cvar("st_match_death",            "1");
	g_cv_sc_bleed       = register_cvar("st_match_bleed",            "2");
	g_cv_sc_after       = register_cvar("st_match_bleed_after",      "180");
	g_cv_sc_time        = register_cvar("st_match_time",             "30");
	g_cv_key            = register_cvar("st_key_zone",               "");      // the letter of the zone that counts more for the bleeding, "" none
	g_cv_key_w          = register_cvar("st_key_zone_weight",        "2");     // how many zones it counts for
	g_cv_sum            = register_cvar("st_summary",                "1");     // 1: the match's summary on every H9 screen as it ends (13.4)
	g_cv_resp_wave      = register_cvar("st_respawn_wave",           "25");
	g_cv_resp_mode      = register_cvar("st_respawn_mode",           "credits");
	g_cv_resp_cost      = register_cvar("st_respawn_cost",           "10");
	g_cv_zone_people    = register_cvar("st_zone_spawns_people",     "1");   // 1: people may pick such a zone themselves (needs st_zone_spawns 1)
	g_cv_zone_spawns    = register_cvar("st_zone_spawns",            "1");   // 1: bots led by an AI commander may come back at a zone their side holds
	g_cv_base_respawn   = register_cvar("st_base_respawn",           "1");
	g_cv_foes           = register_cvar("st_foes",                   "1");
	g_cv_hud            = register_cvar("st_hud",                    "1");
	g_cv_def_count      = register_cvar("st_neutral_defenders",      "6");
	g_cv_def_gun        = register_cvar("st_neutral_gun",            ST_DEF_GUNS);
	g_cv_def_kind       = register_cvar("st_neutral_kind",           "soldiers");
	g_cv_def_respawn    = register_cvar("st_neutral_respawn",        "0");
	g_cv_def_model      = register_cvar("st_neutral_model",          "soldier");
	register_srvcmd("st_neutral_killed", "srv_neutral_killed");
	register_srvcmd("st_neutral_held", "srv_neutral_held");
	// what the sides are called and wear (st_side.inc): tags are the short form of a name, the models dress the squads' and the barracks'
	// soldiers ("" msscript's own list of the side); the names themselves are the match mode's tsm_team1_name_h9 / tsm_team2_name_h9
	register_cvar("tsm_team1_tag_h9", "");   // side 1's short tag for tight places; blank: the capitals of its name (MSR)
	register_cvar("tsm_team2_tag_h9", "");   // side 2's short tag; blank: the capitals of its name, or its first four letters
	register_cvar("st_side1_model", "");     // the player model of side 1's squad and barracks soldiers (folder of models/player or a .mdl path); blank: msscript's list
	register_cvar("st_side2_model", "");     // the player model of side 2's squad and barracks soldiers; blank: msscript's list
	// the same for sides 3 and 4, placeholders a host replaces (ST_SIDES_MAX; nothing shows them while two sides fight)
	register_cvar("tsm_team3_name", "");
	register_cvar("tsm_team3_name_h9", ST_SIDE3_NAME);
	register_cvar("tsm_team3_tag_h9", ST_SIDE3_TAG);
	register_cvar("st_side3_model", "");
	register_cvar("st_side3_color", ST_SIDE3_COLOR);   // yellow: "red green blue"
	register_cvar("tsm_team4_name", "");
	register_cvar("tsm_team4_name_h9", ST_SIDE4_NAME);
	register_cvar("tsm_team4_tag_h9", ST_SIDE4_TAG);
	register_cvar("st_side4_model", "");
	register_cvar("st_side4_color", ST_SIDE4_COLOR);   // green: "red green blue"
	register_cvar("st_faction3", "");   // side 3's faction file (configs/strategy/factions/<this>.ini); "": none
	register_cvar("st_faction4", "");
	set_task(8.0, "task_faction_check");   // after the map's config
	g_cv_storm_every    = register_cvar("st_sandstorm_every",        "20");
	g_cv_storm_for      = register_cvar("st_sandstorm_for",          "4");
	g_cv_storm_first    = register_cvar("st_sandstorm_first",        "3");
	g_cv_viewdist       = register_cvar("st_viewdist",               "60000"); // units; 0: the map's own far clip (apply_view_distance)
	g_cv_infolines      = register_cvar("st_info_lines",             "0");     // 1: AMXX's timed information line (amx_imessage) also on Strategy maps
	g_cv_acid_every     = register_cvar("st_acidrain_every",         "0");
	g_cv_acid_for       = register_cvar("st_acidrain_for",           "3");
	g_cv_mutants        = register_cvar("st_mutants",                "1");
	g_cv_mutant_max     = register_cvar("st_mutant_max",             "12");
	g_cv_mutant_every   = register_cvar("st_mutant_every",           "20");
	g_cv_lobby_time     = register_cvar("st_lobby_time",             "90");    // seconds of lobby before the match (2.1)
	g_cv_lobby_soon     = register_cvar("st_lobby_soon",             "20");    // the most of it left once every human here has a side; 0 never cut
	g_cv_lobby_min      = register_cvar("st_lobby_min_side",         "1");     // players each side needs, bots counting as fill
	g_cv_end_time       = register_cvar("st_end_time",               "15");    // seconds a decided match is held before it is handed back

	register_clcmd("say .volunteer",      "cmd_volunteer");
	register_clcmd("say_team .volunteer", "cmd_volunteer");
	register_clcmd("st_volunteer",        "cmd_volunteer", 0, "- stand for your side's commander");
	register_clcmd("say .unvolunteer",    "cmd_unvolunteer");
	register_clcmd("say_team .unvolunteer", "cmd_unvolunteer");
	register_clcmd("st_unvolunteer",      "cmd_unvolunteer", 0, "- no longer stand for commander");
	register_clcmd("say .command",        "cmd_command");
	register_clcmd("say_team .command",   "cmd_command");
	register_clcmd("st_command",          "cmd_command", 0, "- take your side's empty commander's chair");
	register_clcmd("say .aicommander",    "cmd_aicommander");
	register_clcmd("say_team .aicommander", "cmd_aicommander");
	register_clcmd("st_aicommander",      "cmd_aicommander", 0, "- give your side's empty commander's chair to the AI commander");
	register_clcmd("say .vote",           "cmd_vote");
	register_clcmd("say_team .vote",      "cmd_vote");
	register_clcmd("st_vote",             "cmd_vote", 0, "- the menu of the vote open on your side");
	register_clcmd("st_vote_for",         "cmd_vote_for", 0, "<user id> - your vote for that candidate (0 the AI commander)");
	register_clcmd("st_mutiny_say",       "cmd_mutiny_say", 0, "<1|2> - yes or no to the mutiny open on your side");
	register_clcmd("say .mutiny",         "cmd_mutiny");
	register_clcmd("say_team .mutiny",    "cmd_mutiny");
	register_clcmd("st_mutiny_vote",      "cmd_mutiny", 0, "- start a vote to remove your side's commander, or vote in it");
	register_clcmd("say .resign",         "cmd_resign");
	register_clcmd("say_team .resign",    "cmd_resign");
	register_clcmd("st_resign",           "cmd_resign", 0, "- step down as commander");
	register_clcmd("say .spawn",          "cmd_spawn");
	register_clcmd("say_team .spawn",     "cmd_spawn");
	register_clcmd("st_spawn",            "cmd_spawn", 0, "[n] - where you respawn: a menu, or spawn point n (0 automatic)");

	g_cv_dev_h9 = register_cvar("st_dev_h9admin", "1", FCVAR_PROTECTED);   // 1: the test commands are for havoc9.org's admins alone (st_dev.inc)
	register_concmd("amx_st_status",    "cmd_status",   ADMIN_CFG, " - the Strategy mode's whole state");
	register_concmd("amx_st_commander", "cmd_set_cmdr", ADMIN_CFG, " <player|0|ai> [1|2] - make a player the commander of the player's side (0 and a side: empty that chair; ai and a side: the AI commander)");
	register_concmd("amx_st_credits",   "cmd_credits",  ADMIN_CFG, " <1|2> <amount> - add credits to a side's pool (negative takes away)");
	RegisterHam(Ham_TakeDamage, "player", "fw_end_damage", 0);
	register_concmd("amx_st_end",       "cmd_end",      ADMIN_CFG, " <0|1|2> - end the match: that side wins, 0 a draw");
	register_concmd("amx_st_score",     "cmd_score",    ADMIN_CFG, " <1|2> <amount> - add match tickets to a side (negative takes away; st_win_mode 1)");
	register_concmd("amx_st_start",     "cmd_start",    ADMIN_CFG, " - cut the lobby short: the match begins now");

	register_event("DeathMsg", "ev_death", "a");

	g_fw_phase     = CreateMultiForward("st_phase_changed",     ET_IGNORE, FP_CELL, FP_CELL);
	g_fw_commander = CreateMultiForward("st_commander_changed", ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	g_fw_pool      = CreateMultiForward("st_pool_changed",      ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	g_fw_ai        = CreateMultiForward("st_ai_commander_changed", ET_IGNORE, FP_CELL, FP_CELL);
	g_fw_won       = CreateMultiForward("st_match_won",         ET_IGNORE, FP_CELL, FP_CELL);
	g_fw_resp      = CreateMultiForward("st_respawn_state",     ET_IGNORE, FP_CELL, FP_CELL);
	g_fw_mutiny    = CreateMultiForward("st_mutiny",            ET_IGNORE, FP_CELL, FP_CELL, FP_CELL);
	g_fw_start     = CreateMultiForward("st_match_start",       ET_IGNORE);
	g_fw_supply    = CreateMultiForward("st_supply_spent",      ET_IGNORE, FP_CELL);
	g_fw_mark_placed  = CreateMultiForward("st_mark_placed",  ET_IGNORE, FP_CELL, FP_CELL, FP_CELL, FP_ARRAY);
	g_fw_mark_removed = CreateMultiForward("st_mark_removed", ET_IGNORE, FP_CELL, FP_CELL);

	h9vgui_init("stlobby");
	g_hud_sync = CreateHudSyncObj();
	// a plugin's own message: begun with EngFunc_MessageBegin, never message_begin (docs\PITFALLS.txt 2)
	g_msg_note = engfunc(EngFunc_RegUserMsg, "H9StNote", -1);
}

public plugin_precache()
{
	h9vgui_precache();
	// Made here, not in plugin_init: mp.dll and rcbot read st_sides_play as the map's entities spawn (docs\BOT_OBJECTIVES.txt 2.5.1).
	g_cv_sides = register_cvar("st_sides", "2");
	g_cv_sides_play = register_cvar("st_sides_play", "2");
	sides_at_start();
	precache_faction_models();
}

/// The text a config file's last line for a cvar gives into out; false when the file or the line is not there.
bool:cfg_text(const path[], bool:game_fs, const cvar[], out[], len)
{
	new f = fopen(path, "rt", game_fs);
	if (!f)
	{
		return false;
	}
	new line[160], key[48], value[64], bool:found = false;
	while (!feof(f))
	{
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || (line[0] == '/' && line[1] == '/'))
		{
			continue;
		}
		value[0] = 0;
		parse(line, key, charsmax(key), value, charsmax(value));
		if (equali(key, cvar))
		{
			copy(out, len, value);
			found = true;
		}
	}
	fclose(f);
	return found;
}

/// Three or four sides: the class models of their faction files. Nothing at all while two sides play.
precache_faction_models()
{
	new play = get_pcvar_num(g_cv_sides_play);
	if (play <= 2)
	{
		return;
	}
	new map[64], dir[64], mapcfg[96], maincfg[160];
	get_mapname(map, charsmax(map));
	formatex(mapcfg, charsmax(mapcfg), "mapconfigs/%s.cfg", map);
	get_configsdir(dir, charsmax(dir));
	formatex(maincfg, charsmax(maincfg), "%s/ts_strategy.cfg", dir);
	for (new s = 3; s <= play && s <= ST_SIDES_MAX; s++)
	{
		new key[16], code[32];
		formatex(key, charsmax(key), "st_faction%d", s);
		register_cvar(key, "");
		// as st_sides: the configs run later than this, so their lines are read here
		if (cfg_text(mapcfg, true, key, code, charsmax(code)) || cfg_text(maincfg, false, key, code, charsmax(code)))
		{
			set_cvar_string(key, code);
		}
		new path[160];
		if (!st_faction_path(s, path, charsmax(path)))
		{
			continue;
		}
		new f = fopen(path, "rt");
		if (!f)
		{
			continue;
		}
		static line[512];
		while (!feof(f) && g_fmodel_n < ST_FMODELS)
		{
			fgets(f, line, charsmax(line));
			trim(line);
			if (!equali(line, "class ", 6))
			{
				continue;
			}
			// class <name, spaces allowed> "model,model,...": the first model
			new quote = contain(line, "^"");
			if (quote <= 6)
			{
				continue;
			}
			new name[32], model[64];
			copy(name, min(quote - 6, charsmax(name)), line[6]);
			trim(name);
			copy(model, charsmax(model), line[quote + 1]);
			new end = contain(model, ",");
			if (end < 0)
			{
				end = contain(model, "^"");
			}
			if (end >= 0)
			{
				model[end] = EOS;
			}
			trim(model);
			new mdl[160];
			formatex(mdl, charsmax(mdl), "models/player/%s/%s.mdl", model, model);
			if (!model[0] || strlen(model) > ST_MODEL_NAME || !file_exists(mdl, true))
			{
				continue;
			}
			precache_model(mdl);
			g_fmodel_side[g_fmodel_n] = s;
			copy(g_fmodel_class[g_fmodel_n], charsmax(g_fmodel_class[]), name);
			copy(g_fmodel[g_fmodel_n], charsmax(g_fmodel[]), model);
			g_fmodel_n++;
		}
		fclose(f);
	}
}

/// After the claim: ts_matchmode is told of sides 3 and 4 (names, class models), then how many play.
apply_sides()
{
	new play = St_Sides();
	if (play <= 2)
	{
		return;
	}
	for (new s = 3; s <= play; s++)
	{
		new name[32], tag[8];
		st_side_name(s, name, charsmax(name));
		replace_all(name, charsmax(name), ";", " ");
		st_side_tag(s, tag, charsmax(tag));
		tsm_set_side_name(s, name, name, tag);
	}
	for (new i = 0; i < g_fmodel_n; i++)
	{
		tsm_set_side_class_model(g_fmodel_side[i], g_fmodel_class[i], g_fmodel[i]);
	}
	tsm_set_sides(play);
}

/// The line about a match with fewer sides than asked, to an admin.
tell_short(id)
{
	if (g_sides_short[0] && is_human(id) && (get_user_flags(id) & ADMIN_CFG))
	{
		note_one(id, ST_NK_MATCH, ST_NL_WARN | ST_NF_PERSONAL, 0, "Fewer sides", "", g_sides_short);
		console_print(id, "[STRATEGY] %s", g_sides_short);
	}
}

public task_sides_short(taskid)
{
	tell_short(taskid - ST_TASK_SHORT);
}

/// st_sides and st_sides_play before the map's entities spawn: the configs run later, so their st_sides lines are read here.
sides_at_start()
{
	new map[64], dir[64], path[160];
	get_mapname(map, charsmax(map));
	formatex(path, charsmax(path), "mapconfigs/%s.cfg", map);
	new mapcfg = cfg_value(path, true, "st_sides");
	get_configsdir(dir, charsmax(dir));
	formatex(path, charsmax(path), "%s/ts_strategy.cfg", dir);
	g_sides_asked = St_SidesSet(mapcfg, cfg_value(path, false, "st_sides"), get_pcvar_num(g_cv_sides));
	set_pcvar_num(g_cv_sides, g_sides_asked);
	new play = St_SidesPlay(g_sides_asked, bsp_bases(map));
	set_pcvar_num(g_cv_sides_play, play);
}

/// The number a config file's last line for a cvar gives; -1 when the file or the line is not there.
cfg_value(const path[], bool:game_fs, const cvar[])
{
	new f = fopen(path, "rt", game_fs);
	if (!f)
	{
		return -1;
	}
	new line[160], key[48], value[32], found = -1;
	while (!feof(f))
	{
		fgets(f, line, charsmax(line));
		trim(line);
		if (!line[0] || (line[0] == '/' && line[1] == '/'))
		{
			continue;
		}
		value[0] = 0;
		parse(line, key, charsmax(key), value, charsmax(value));
		if (equali(key, cvar) && value[0])
		{
			found = max(str_to_num(value), 0);
		}
	}
	fclose(f);
	return found;
}

/// The sides the map's info_st_base entities are for, bit side. (The claim reads them again, with the map's .ini.)
bsp_bases(const map[])
{
	new path[96], mask = 0;
	formatex(path, charsmax(path), "maps/%s.bsp", map);
	new f = fopen(path, "rb");
	if (!f)
	{
		return 0;
	}
	new at, len;
	fseek(f, 4, SEEK_SET);
	fread(f, at, BLOCK_INT);
	fread(f, len, BLOCK_INT);
	if (at > 0 && len > 0 && !fseek(f, at, SEEK_SET))
	{
		new line[256], key[32], value[64], bool:base, team;
		while (ftell(f) < at + len && fgets(f, line, charsmax(line)))
		{
			trim(line);
			if (line[0] == '{')
			{
				base = false;
				team = 0;
			}
			else if (line[0] == '}')
			{
				if (base && team >= 1 && team <= ST_SIDES_MAX)
				{
					mask |= 1 << team;
				}
			}
			else if (line[0] == '"')
			{
				parse(line, key, charsmax(key), value, charsmax(value));
				if (equal(key, "classname"))
				{
					base = equal(value, "info_st_base") != 0;
				}
				else if (equal(key, "team"))
				{
					team = str_to_num(value);
				}
			}
		}
	}
	fclose(f);
	return mask;
}

/// st_sides_play for this map, once its bases are read (the configs and the mapconfig have run by then).
set_sides_play()
{
	new asked = g_sides_asked, play = St_SidesPlay(asked, g_bases_mask);   // what was asked as the map started
	if (asked != St_SidesAsked(asked))
	{
		log_amx("[STRATEGY] st_sides %d is not 2 to 4: taken as %d.", asked, St_SidesAsked(asked));
	}
	// never more than the map started with: its entities and bases were read for that many (a base only maps\<map>.ini adds)
	play = min(play, St_Sides());
	g_sides_short[0] = EOS;
	if (play < St_SidesAsked(asked))
	{
		formatex(g_sides_short, charsmax(g_sides_short), "st_sides %d, but this map has bases for %d sides only: this match has %d.", St_SidesAsked(asked), max(St_BasesInOrder(g_bases_mask), 2), play);
		log_amx("[STRATEGY] %s", g_sides_short);
		new maxp = get_maxplayers();
		for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
		{
			tell_short(id);
		}
	}
	set_pcvar_num(g_cv_sides_play, play);
}

public plugin_cfg()
{
	get_mapname(g_mapname, charsmax(g_mapname));

	new dir[64], file[160];
	get_configsdir(dir, charsmax(dir));
	formatex(file, charsmax(file), "%s/ts_strategy.cfg", dir);
	if (file_exists(file))
	{
		server_cmd("exec %s", file);
		server_exec();
	}

	// The claim waits a moment, as Assault's does: h9_autoconfig has run ts/mapconfigs/<map>.cfg by then, which may set
	// st_enabled for this map alone.
	set_task(2.0, "task_claim", ST_TASK_CLAIM);
}

/* ---- the claim -------------------------------------------------------------------------- */

public task_claim()
{
	if (g_active || !g_have_core || !get_pcvar_num(g_cv_enabled) || !get_cvar_num("tsm_enabled"))
	{
		if (!g_active)
		{
			set_pcvar_num(g_cv_sides_play, 2);   // no Strategy match on this map: nothing else may read more sides
		}
		return;
	}
	// THE ONE "IS STRATEGY" RULE: a map named h9_st_, or one whose mapconfig sets st_enabled 2. Everywhere else g_active stays
	// false and every part of this plugin is inert: its commands pass the line on, its natives answer 0 (st_active), it sends
	// nothing to msscript and publishes nothing.
	if (!equali(g_mapname, "h9_st_", 6) && get_pcvar_num(g_cv_enabled) != 2)
	{
		set_pcvar_num(g_cv_sides_play, 2);
		return;
	}
	load_map_objects();
	new desc[64];
	get_pcvar_string(g_cv_desc, desc, charsmax(desc));
	if (!desc[0])
	{
		copy(desc, charsmax(desc), "Strategy");
	}
	g_resp_mode = read_respawn_mode();
	new lives = (g_resp_mode == ST_RESPAWN_TICKETS) ? TSM_MODE_LIFE_POOL : TSM_MODE_ENDLESS;
	// TSM_MODE_NO_REINFORCE: the wave's countdown and the list of who waits are for the dead who wait for it (11.3), not a "NEXT WAVE IN"
	// banner and an Officer's waiting list over every living player's screen (the first in-game pictures had both in every frame).
	// Classes are picked in the Strategy window's Loadout tab (st_loadout keeps ts_matchmode's siege class menu shut, 10.1), and the
	// lobby's own gate begins the match (2.1, lobby_tick; tsm_live_gate is held at 1 below)
	if (!tsm_mode_claim("strategy", desc, lives | TSM_MODE_NO_CLOCK | TSM_MODE_NO_SUDDEN | TSM_MODE_ONE_ROUND | TSM_MODE_LATE_JOIN | TSM_MODE_NO_REINFORCE))
	{
		log_amx("[STRATEGY] %s is named for Strategy but the claim was refused (siege objectives, another mode, or no ts_matchmode).", g_mapname);
		set_pcvar_num(g_cv_sides_play, 2);
		return;
	}
	g_active = true;
	apply_sides();
	/*
	 * A team change that does not kill. The game library puts a player who changes team into the observer (a silent death, no death
	 * message, and a 5 s respawn gate) unless mp_teamchange_spectate is 0. A player's userinfo on this server is full (the client's
	 * keys leave no room for TS's own "team" key), so TS cannot remember his team and every spawn re-derives it as the team with the
	 * fewest players, often the spectators'. ts_matchmode's drift check then sends jointeam to put him back, which on a living
	 * player was this silent kill, over and over. With the cvar at 0 that jointeam corrects the team and leaves him alive.
	 */
	new pts = get_cvar_pointer("mp_teamchange_spectate");
	if (pts)
	{
		g_teamspec_was = get_pcvar_num(pts);
		set_pcvar_num(pts, 0);
	}
	// ts_matchmode's live gate off (tsm_live_gate 0) starts a match by itself after tsm_live_wait: the lobby begins it here instead
	new plg = get_cvar_pointer("tsm_live_gate");
	if (plg && get_pcvar_num(plg) == 0)
	{
		g_livegate_was = 0;
		set_pcvar_num(plg, 1);
	}
	register_clcmd("respawn", "cmd_respawn_click");
	if (!get_pcvar_num(g_cv_infolines))
	{
		// AMXX's timed line ("Welcome to ...", amx_imessage in amxx.cfg) came up in the middle of the battle. The next map loads it again.
		pause("ac", "imessage.amxx");
	}
	apply_view_distance();
	// arp_h9_guard_foes is Apollo RP's (ARP_H9Guards, paused here): made only on a Strategy map, and only when it is not there
	g_cv_foes_out = get_cvar_pointer("arp_h9_guard_foes");
	if (!g_cv_foes_out)
	{
		g_cv_foes_out = register_cvar("arp_h9_guard_foes", "", FCVAR_SPONLY);
	}
	apply_class_costs();
	tsm_spawn_open_clear(0);   // the mode decides where waves land: the base (tier 0) until a barracks takes them (tsm_armed)
	home_load();
	set_phase(ST_PHASE_LOBBY);
	set_task(1.0, "task_tick", ST_TASK_TICK, "", 0, "b");
	set_task(0.5, "task_foes", ST_TASK_FOES, "", 0, "b");
	set_task(2.0, "task_viewdist", ST_TASK_VIEWDIST, "", 0, "b");
	log_amx("[STRATEGY] %s is a Strategy map (build %s), respawns: %s.", g_mapname, ST_BUILD, g_resp_mode == ST_RESPAWN_TICKETS ? "tickets" : (g_resp_mode == ST_RESPAWN_FREE ? "free" : "credits"));
}

/// THE VIEW DISTANCE: sv_zmax down to st_viewdist / 1.73 (the renderer's far clip is 1.73 x sv_zmax) when the map's own is farther.
/// Every client has sv_zmax in its movevars; client.dll ends the haze there (client.dll item 340, h9_viewdist_calc.h).
apply_view_distance()
{
	new Float:vd = get_pcvar_float(g_cv_viewdist);
	new Float:now = get_cvar_float("sv_zmax");
	if (g_map_zmax <= 0.0)
	{
		g_map_zmax = now;   // the map's own far clip (its MaxRange), kept so a farther st_viewdist can give it back
	}
	g_viewdist_was = vd;
	new Float:zmax = g_map_zmax;
	if (vd > 0.0 && (zmax <= 0.0 || vd / 1.73 < zmax))
	{
		zmax = vd / 1.73;
	}
	if (zmax > 0.0 && zmax != now)
	{
		set_cvar_float("sv_zmax", zmax);
	}
	log_amx("[STRATEGY] the view distance: %.0f (sv_zmax %.0f, the map's %.0f).", vd, get_cvar_float("sv_zmax"), g_map_zmax);
}

/// st_viewdist changed during the match (an admin, a vote, a test): applied at once, nearer or farther (never past the map's own).
public task_viewdist()
{
	if (g_active && get_pcvar_float(g_cv_viewdist) != g_viewdist_was)
	{
		apply_view_distance();
	}
}

/// st_respawn_mode: credits (also anything it does not know), tickets or free.
read_respawn_mode()
{
	new m[16];
	get_pcvar_string(g_cv_resp_mode, m, charsmax(m));
	trim(m);
	if (equali(m, "tickets"))
	{
		return ST_RESPAWN_TICKETS;
	}
	if (equali(m, "free"))
	{
		return ST_RESPAWN_FREE;
	}
	if (m[0] && !equali(m, "credits"))
	{
		log_amx("[STRATEGY] st_respawn_mode ^"%s^" is not credits, tickets or free: credits.", m);
	}
	return ST_RESPAWN_CREDITS;
}

/// The cheapest respawn's price in credits now (weight 1): what a side must have for its waves to run. 0 outside the credits mode.
respawn_cost()
{
	return St_RespawnPrice(g_resp_mode, get_pcvar_num(g_cv_resp_cost), 1);
}

/// A player's respawn price in credits: st_respawn_cost times his class's weight (11.4). 0 outside the credits mode.
respawn_price(id)
{
	new c = tsm_class_of(id);
	new w = (c >= 1 && c <= ST_CLASSES) ? g_class_w[c] : 1;
	return St_RespawnPrice(g_resp_mode, get_pcvar_num(g_cv_resp_cost), w);
}

/// st_class_cost, "1,1,1,2,..." in tsm_classN order: each class's weight for a respawn (11.4): its tickets in the tickets mode
/// (ts_matchmode draws them), st_respawn_cost times it in the credits mode.
apply_class_costs()
{
	for (new c = 0; c <= ST_CLASSES; c++)
	{
		g_class_w[c] = 1;
	}
	new list[96], part[8];
	get_pcvar_string(g_cv_class_cost, list, charsmax(list));
	new pos = 0, cls = 1, len = strlen(list);
	while (pos < len && cls <= ST_CLASSES)
	{
		new n = 0;
		while (pos < len && list[pos] != ',' && n < charsmax(part))
		{
			part[n++] = list[pos++];
		}
		part[n] = 0;
		pos++;
		trim(part);
		if (part[0])
		{
			g_class_w[cls] = max(str_to_num(part), 0);
			if (g_resp_mode == ST_RESPAWN_TICKETS)
			{
				tsm_class_cost(cls, g_class_w[cls]);
			}
		}
		cls++;
	}
}

set_phase(phase)
{
	if (phase == g_phase)
	{
		return;
	}
	new old = g_phase;
	g_phase = phase;
	if (phase == ST_PHASE_LOBBY)
	{
		g_lobby_end = get_gametime() + float(max(get_pcvar_num(g_cv_lobby_time), 0));   // st_lobby_time is read as the lobby starts
	}
	if (old == ST_PHASE_PLAY)
	{
		back_log();
	}
	if (phase != ST_PHASE_END)
	{
		remove_task(ST_TASK_ENDHOLD);
	}
	if (old == ST_PHASE_END)
	{
		sum_over();
	}
	if (phase == ST_PHASE_VOTE || phase <= ST_PHASE_LOBBY)
	{
		for (new s = 1; s <= St_Sides(); s++)
		{
			marks_clear(s, -1);   // a new match (or none): no marks
		}
	}
	if (g_fw_phase != -1)
	{
		new ret;
		ExecuteForward(g_fw_phase, ret, old, phase);
	}
	refresh_line();
}

/* ---- the map's own objects (STRATEGY.txt 20.2) ------------------------------------------------ */

/*
 * The map's info_st_base, info_st_node and info_st_zone, read from the BSP's entity lump (TS's game library has no class for
 * them, so they never become entities and their keys are not kept), then configs/strategy/<map>.ini, whose lines win over the
 * map's: [base], [node] and [zone] sections, one line per entity of the same "key" "value" pairs as the map's, matched to the
 * map's by team (a base), targetname (a node) or letter (a zone); a line that matches none adds one. [nobuild] is st_build's.
 *
 *   info_st_base   origin, team (1 or 2), angles (the truck's facing), barracks ("x y z yaw" of the start barracks), radius
 *   info_st_node   origin, targetname, netname (or name), richness (0.5 to 2.0, default 1.0), zone (its zone's letter), home (0, 1, 2)
 *   info_st_zone   origin, targetname, letter, name, radius (default st_zone_radius, else 512), height (default 192),
 *                  links ("B,D": letters, both ways), base (0, 1, 2), start (the holder at the countdown; a base zone: its side)
 *
 * A bad value is reported in the AMX log and the map still loads.
 */
load_map_objects()
{
	new path[96];
	formatex(path, charsmax(path), "maps/%s.bsp", g_mapname);
	new f = fopen(path, "rb");
	if (f)
	{
		new at, len;
		fseek(f, 4, SEEK_SET);   // the version (or BSP2's mark), then the entity lump's place: the same in both formats
		fread(f, at, BLOCK_INT);
		fread(f, len, BLOCK_INT);
		if (at > 0 && len > 0 && !fseek(f, at, SEEK_SET))
		{
			new line[256], key[32], value[128], cls[24];
			while (ftell(f) < at + len && fgets(f, line, charsmax(line)))
			{
				trim(line);
				if (line[0] == '{')
				{
					g_kn = 0;
					cls[0] = 0;
				}
				else if (line[0] == '}')
				{
					if (cls[0])
					{
						apply_entity(cls, false);
					}
				}
				else if (line[0] == '"')
				{
					parse(line, key, charsmax(key), value, charsmax(value));
					if (equal(key, "classname"))
					{
						cls[0] = 0;
						if (equal(value, "info_st_base") || equal(value, "info_st_node") || equal(value, "info_st_zone"))
						{
							copy(cls, charsmax(cls), value);
						}
					}
					else if (g_kn < ST_KV_MAX)
					{
						copy(g_kk[g_kn], charsmax(g_kk[]), key);
						copy(g_kv[g_kn], charsmax(g_kv[]), value);
						g_kn++;
					}
				}
			}
		}
		fclose(f);
	}
	else
	{
		log_amx("[STRATEGY] %s: could not read %s for its info_st_* entities.", g_mapname, path);
	}

	new dir[64];
	get_configsdir(dir, charsmax(dir));
	formatex(path, charsmax(path), "%s/strategy/%s.ini", dir, g_mapname);
	f = fopen(path, "rt");
	if (f)
	{
		new line[512], cls[24], word[128], pos, k;
		while (fgets(f, line, charsmax(line)))
		{
			trim(line);
			if (!line[0] || line[0] == ';' || (line[0] == '/' && line[1] == '/'))
			{
				continue;
			}
			if (line[0] == '[')
			{
				cls[0] = 0;
				if (equali(line, "[base]"))
				{
					copy(cls, charsmax(cls), "info_st_base");
				}
				else if (equali(line, "[node]"))
				{
					copy(cls, charsmax(cls), "info_st_node");
				}
				else if (equali(line, "[zone]"))
				{
					copy(cls, charsmax(cls), "info_st_zone");
				}
				continue;
			}
			if (!cls[0])
			{
				continue;
			}
			g_kn = 0;
			k = 0;
			pos = 0;
			while ((pos = argparse(line, pos, word, charsmax(word))) != -1 && g_kn < ST_KV_MAX)
			{
				if (k == 0)
				{
					copy(g_kk[g_kn], charsmax(g_kk[]), word);
					k = 1;
				}
				else
				{
					copy(g_kv[g_kn], charsmax(g_kv[]), word);
					g_kn++;
					k = 0;
				}
			}
			apply_entity(cls, true);
		}
		fclose(f);
		log_amx("[STRATEGY] %s: read %s over the map's entities.", g_mapname, path);
	}
	resolve_map_objects();
}

/// One info_st_* entity, its keys in g_kk / g_kv, from the map (from_ini false) or a line of the map's .ini (true, which changes a matching one).
apply_entity(const cls[], bool:from_ini)
{
	if (equal(cls, "info_st_base"))
	{
		new side = 0;
		for (new i = 0; i < g_kn; i++)
		{
			if (equal(g_kk[i], "team"))
			{
				side = str_to_num(g_kv[i]);
			}
		}
		if (side >= 1 && side <= ST_SIDES_MAX)
		{
			g_bases_mask |= 1 << side;
		}
		if (!St_IsSide(side))
		{
			log_amx("[STRATEGY] %s: an info_st_base without team 1 or 2 is left out.", g_mapname);
			return;
		}
		g_base_have[side] = true;
		for (new i = 0; i < g_kn; i++)
		{
			if (equal(g_kk[i], "origin"))
			{
				str_vec(g_kv[i], g_base_org[side], 3);
			}
			else if (equal(g_kk[i], "angles"))
			{
				new Float:ang[3];
				str_vec(g_kv[i], ang, 3);
				g_base_yaw[side] = ang[1];
			}
			else if (equal(g_kk[i], "barracks"))
			{
				if (str_vec(g_kv[i], g_base_barracks[side], 4) < 3)
				{
					log_amx("[STRATEGY] %s: base %d's barracks ^"%s^" is not ^"x y z yaw^".", g_mapname, side, g_kv[i]);
				}
				else
				{
					g_base_has_barracks[side] = true;
				}
			}
			else if (equal(g_kk[i], "radius"))
			{
				g_base_radius[side] = str_to_float(g_kv[i]);
			}
		}
		return;
	}
	if (equal(cls, "info_st_node"))
	{
		new id[32];
		for (new i = 0; i < g_kn; i++)
		{
			if (equal(g_kk[i], "targetname"))
			{
				copy(id, charsmax(id), g_kv[i]);
			}
		}
		new h = 0;
		for (new j = 1; j <= g_node_n && from_ini && id[0]; j++)
		{
			if (equal(g_node_tname[j], id))
			{
				h = j;
			}
		}
		if (!h)
		{
			if (g_node_n >= ST_MAX_NODES)
			{
				log_amx("[STRATEGY] %s: more than %d nodes; the rest are left out.", g_mapname, ST_MAX_NODES);
				return;
			}
			h = ++g_node_n;
			g_node_rich[h] = 1.0;
			g_node_zone[h] = 0;
			g_node_zletter[h] = 0;
			g_node_home[h] = 0;
			g_node_owner[h] = 0;
			g_node_name[h][0] = 0;
			copy(g_node_tname[h], charsmax(g_node_tname[]), id);
		}
		for (new i = 0; i < g_kn; i++)
		{
			if (equal(g_kk[i], "origin"))
			{
				str_vec(g_kv[i], g_node_org[h], 3);
			}
			else if (equal(g_kk[i], "netname") || equal(g_kk[i], "name"))
			{
				copy(g_node_name[h], charsmax(g_node_name[]), g_kv[i]);
			}
			else if (equal(g_kk[i], "richness"))
			{
				new Float:r = str_to_float(g_kv[i]);
				if (r < 0.5 || r > 2.0)
				{
					log_amx("[STRATEGY] %s: node %s's richness %s is not 0.5 to 2.0; kept within them.", g_mapname, g_node_tname[h], g_kv[i]);
					r = floatclamp(r, 0.5, 2.0);
				}
				g_node_rich[h] = r;
			}
			else if (equal(g_kk[i], "zone"))
			{
				g_node_zletter[h] = toupper(g_kv[i][0]);
			}
			else if (equal(g_kk[i], "home"))
			{
				g_node_home[h] = clamp(str_to_num(g_kv[i]), 0, ST_SIDES_MAX);   // a side that does not play: left out (drop_absent)
			}
		}
		return;
	}
	if (equal(cls, "info_st_zone"))
	{
		new letter = 0;
		for (new i = 0; i < g_kn; i++)
		{
			if (equal(g_kk[i], "letter"))
			{
				letter = toupper(g_kv[i][0]);
			}
		}
		if (letter < 'A' || letter > 'Z')
		{
			log_amx("[STRATEGY] %s: an info_st_zone without a letter A to Z is left out.", g_mapname);
			return;
		}
		new z = zone_by_letter(letter);
		if (z && !from_ini)
		{
			log_amx("[STRATEGY] %s: two zones are lettered %c; the second is left out.", g_mapname, letter);
			return;
		}
		if (!z)
		{
			if (g_zone_n >= ST_MAX_ZONES)
			{
				log_amx("[STRATEGY] %s: more than %d zones; the rest are left out.", g_mapname, ST_MAX_ZONES);
				return;
			}
			z = ++g_zone_n;
			g_zone_letter[z] = letter;
			new cv = get_cvar_pointer("st_zone_radius");
			g_zone_rad[z] = cv ? get_pcvar_float(cv) : 512.0;
			g_zone_height[z] = 192.0;
			g_zone_name[z][0] = 0;
			g_zone_linkstr[z][0] = 0;
			g_zone_base[z] = 0;
			g_zone_start[z] = -1;
			g_zone_owner[z] = 0;
			g_zone_taker[z] = 0;
			g_zone_since[z] = 0.0;
			g_zone_defn[z] = -1;
			g_zone_kind[z] = -1;
			g_zone_prog[z] = -1;
		}
		for (new i = 0; i < g_kn; i++)
		{
			if (equal(g_kk[i], "origin"))
			{
				str_vec(g_kv[i], g_zone_org[z], 3);
			}
			else if (equal(g_kk[i], "name"))
			{
				copy(g_zone_name[z], charsmax(g_zone_name[]), g_kv[i]);
			}
			else if (equal(g_kk[i], "radius"))
			{
				g_zone_rad[z] = floatmax(str_to_float(g_kv[i]), 32.0);
			}
			else if (equal(g_kk[i], "height"))
			{
				g_zone_height[z] = floatmax(str_to_float(g_kv[i]), 16.0);
			}
			else if (equal(g_kk[i], "links"))
			{
				copy(g_zone_linkstr[z], charsmax(g_zone_linkstr[]), g_kv[i]);
			}
			else if (equal(g_kk[i], "base"))
			{
				g_zone_base[z] = clamp(str_to_num(g_kv[i]), 0, ST_SIDES_MAX);
			}
			else if (equal(g_kk[i], "start"))
			{
				g_zone_start[z] = clamp(str_to_num(g_kv[i]), 0, ST_SIDES_MAX);
			}
			else if (equal(g_kk[i], "defenders"))
			{
				g_zone_defn[z] = max(str_to_num(g_kv[i]), 0);
			}
			else if (equal(g_kk[i], "kind"))
			{
				if (!equali(g_kv[i], "soldiers") && !equali(g_kv[i], "mutants") && !equali(g_kv[i], "mixed"))
				{
					log_amx("[STRATEGY] %s: zone %c's kind ^"%s^" is not soldiers, mutants or mixed: mixed.", g_mapname, letter, g_kv[i]);
				}
				g_zone_kind[z] = kind_word(g_kv[i]);
			}
		}
	}
}

/// After loading: each zone's links as a mask (both ways), each node's zone handle; anything that does not resolve is reported.
/// The zones and nodes of a side that does not play leave the lists before anything reads them: not capturable, counted, drawn or
/// built on. A node in such a zone goes with it. Returns the letters that left, bit 0 for A.
drop_absent()
{
	new play = get_pcvar_num(g_cv_sides_play), gone = 0, zones = g_zone_n, nodes = g_node_n;
	new side[ST_MAX_ZONES + ST_MAX_NODES + 1], keep[ST_MAX_ZONES + ST_MAX_NODES + 1];
	for (new z = 1; z <= g_zone_n; z++)
	{
		side[z] = g_zone_base[z];
		if (side[z] > play)
		{
			gone |= 1 << (g_zone_letter[z] - 'A');
		}
	}
	new n = St_KeepInPlay(g_zone_n, side, play, keep);
	for (new z = 1; z <= n; z++)
	{
		new o = keep[z];
		if (o == z)
		{
			continue;
		}
		for (new a = 0; a < 3; a++)
		{
			g_zone_org[z][a] = g_zone_org[o][a];
		}
		g_zone_rad[z] = g_zone_rad[o];
		g_zone_height[z] = g_zone_height[o];
		g_zone_owner[z] = g_zone_owner[o];
		g_zone_taker[z] = g_zone_taker[o];
		g_zone_prog[z] = g_zone_prog[o];
		g_zone_letter[z] = g_zone_letter[o];
		copy(g_zone_name[z], charsmax(g_zone_name[]), g_zone_name[o]);
		copy(g_zone_linkstr[z], charsmax(g_zone_linkstr[]), g_zone_linkstr[o]);
		g_zone_base[z] = g_zone_base[o];
		g_zone_start[z] = g_zone_start[o];
		g_zone_defn[z] = g_zone_defn[o];
		g_zone_kind[z] = g_zone_kind[o];
	}
	g_zone_n = n;
	for (new z = 1; z <= g_zone_n; z++)
	{
		if (g_zone_start[z] > play)
		{
			g_zone_start[z] = 0;
		}
	}
	for (new h = 1; h <= g_node_n; h++)
	{
		new letter = g_node_zletter[h];
		side[h] = (letter >= 'A' && letter <= 'Z' && (gone & (1 << (letter - 'A')))) ? ST_SIDES_MAX + 1 : g_node_home[h];
	}
	n = St_KeepInPlay(g_node_n, side, play, keep);
	for (new h = 1; h <= n; h++)
	{
		new o = keep[h];
		if (o == h)
		{
			continue;
		}
		for (new a = 0; a < 3; a++)
		{
			g_node_org[h][a] = g_node_org[o][a];
		}
		g_node_rich[h] = g_node_rich[o];
		g_node_zone[h] = g_node_zone[o];
		g_node_owner[h] = g_node_owner[o];
		g_node_zletter[h] = g_node_zletter[o];
		g_node_home[h] = g_node_home[o];
		copy(g_node_tname[h], charsmax(g_node_tname[]), g_node_tname[o]);
		copy(g_node_name[h], charsmax(g_node_name[]), g_node_name[o]);
	}
	g_node_n = n;
	if (zones != g_zone_n || nodes != g_node_n)
	{
		log_amx("[STRATEGY] %s: %d zone(s) and %d node(s) of sides that do not play are out of this match.", g_mapname, zones - g_zone_n, nodes - g_node_n);
	}
	return gone;
}

resolve_map_objects()
{
	set_sides_play();
	new gone = drop_absent();
	for (new z = 1; z <= g_zone_n; z++)
	{
		g_zone_links[z] = 0;
	}
	for (new z = 1; z <= g_zone_n; z++)
	{
		new len = strlen(g_zone_linkstr[z]);
		for (new i = 0; i < len; i++)
		{
			new c = toupper(g_zone_linkstr[z][i]);
			if (c < 'A' || c > 'Z')
			{
				continue;
			}
			new o = zone_by_letter(c);
			if (!o && (gone & (1 << (c - 'A'))))
			{
				continue;   // a link to a zone that is out of this match
			}
			if (!o || o == z)
			{
				log_amx("[STRATEGY] %s: zone %c links to %c, which is no other zone of the map.", g_mapname, g_zone_letter[z], c);
				continue;
			}
			g_zone_links[z] |= St_ZoneBit(o);
			g_zone_links[o] |= St_ZoneBit(z);
		}
		if (g_zone_start[z] < 0)
		{
			g_zone_start[z] = g_zone_base[z];
		}
	}
	for (new h = 1; h <= g_node_n; h++)
	{
		if (!g_node_zletter[h])
		{
			continue;
		}
		g_node_zone[h] = zone_by_letter(g_node_zletter[h]);
		if (!g_node_zone[h])
		{
			log_amx("[STRATEGY] %s: node %s lies in zone %c, which the map does not have.", g_mapname, g_node_tname[h], g_node_zletter[h]);
		}
	}
	log_amx("[STRATEGY] %s: %d zone(s), %d node(s), bases %d and %d.", g_mapname, g_zone_n, g_node_n, g_base_have[1], g_base_have[2]);
	for (new s = 3; s <= St_Sides(); s++)
	{
		log_amx("[STRATEGY] %s: side %d base %d.", g_mapname, s, g_base_have[s]);
	}
}

zone_by_letter(letter)
{
	for (new z = 1; z <= g_zone_n; z++)
	{
		if (g_zone_letter[z] == letter)
		{
			return z;
		}
	}
	return 0;
}

/// "x y z [w]" into out (at most count numbers); returns how many it read.
str_vec(const text[], Float:out[], count)
{
	new word[32], pos = 0, n = 0;
	while (n < count && (pos = argparse(text, pos, word, charsmax(word))) != -1)
	{
		out[n++] = str_to_float(word);
	}
	return n;
}

/// The zones a side holds, as a mask (St_ZoneBit).
held_mask(side)
{
	new m = 0;
	for (new z = 1; z <= g_zone_n; z++)
	{
		if (g_zone_owner[z] == side)
		{
			m |= St_ZoneBit(z);
		}
	}
	return m;
}

/* ---- the match's start and end, from ts_matchmode ------------------------------------------ */

public tsm_round_start(round)
{
	#pragma unused round
	if (!g_active)
	{
		return;
	}
	apply_class_costs();
	begin_match();
}

public tsm_round_end(winner)
{
	if (!g_active)
	{
		return;
	}
	if (g_phase == ST_PHASE_END)
	{
		// the round is over (our own hand-off, or ts_matchmode ended it itself during the hold): its end stands
		remove_task(ST_TASK_ENDHOLD);
		tsm_hud_count("", 0);
		return;
	}
	if (g_phase >= ST_PHASE_VOTE && g_phase <= ST_PHASE_PLAY)
	{
		// Ended by ts_matchmode itself: a side wiped out (no tickets, nobody alive) or forfeited.
		new reasons = 0;
		if (St_IsSide(winner) && g_resp_mode == ST_RESPAWN_TICKETS)
		{
			new bool:wiped = true;
			for (new foe = St_NextFoe(winner, 0); foe; foe = St_NextFoe(winner, foe))
			{
				if (tsm_pool_get(foe) > 0 || tsm_side_alive(foe) > 0)
				{
					wiped = false;
				}
			}
			if (wiped)
			{
				reasons = ST_WIN_WIPE;
			}
		}
		close_votes();
		set_phase(ST_PHASE_END);
		if (g_fw_won != -1)
		{
			new ret;
			ExecuteForward(g_fw_won, ret, winner, reasons);
		}
		sum_send(winner, reasons & ST_WIN_WIPE ? "the other side has nobody left" : winner ? "the other side gave up" : "the match was stopped");
	}
}

public tsm_match_complete(winner)
{
	#pragma unused winner
	back_to_lobby();
}

public tsm_match_forfeit(winner)
{
	if (g_active && g_phase == ST_PHASE_PLAY)
	{
		sum_send(winner, winner ? "the other side gave up" : "the match was stopped");
	}
	back_to_lobby();
}

/// The lobby again: no commander, no vote, no defenders; a new lobby takes new volunteers.
back_to_lobby()
{
	if (!g_active)
	{
		return;
	}
	close_votes();
	defenders_all_off();
	for (new s = 1; s <= St_Sides(); s++)
	{
		set_commander(s, 0);
		set_ai(s, false);
		g_ai_barred[s] = false;
	}
	for (new id = 1; id < ST_SLOTS; id++)
	{
		g_volunteer[id] = 0;
		g_mutinied[id] = false;
		g_barred[id] = false;
	}
	g_vol_seq = 0;
	set_phase(ST_PHASE_LOBBY);
}

/// A new match: no commander, the objects' state cleared (their plugins register them again on the phase change), the vote opened.
/// The lobby's volunteers stand in it.
begin_match()
{
	close_votes();
	defenders_all_off();
	for (new s = 1; s <= St_Sides(); s++)
	{
		set_commander(s, 0);
		set_ai(s, false);
		g_ai_barred[s] = false;
		g_mut_next[s] = 0.0;
		g_hold[s] = 0;
		g_truck_placed[s] = false;
		g_truck_alive[s] = false;
		g_truck_deployed[s] = false;
		g_truck_ent[s] = 0;
		g_resp_open[s] = true;
		tsm_wave_seconds(s, get_pcvar_float(g_cv_resp_wave));
		g_wave_next[s] = 0.0;
	}
	for (new z = 1; z <= g_zone_n; z++)
	{
		g_zone_owner[z] = 0;
		g_zone_taker[z] = 0;
	}
	for (new n = 1; n <= g_node_n; n++)
	{
		g_node_owner[n] = 0;
		g_node_frame[n] = 0;
	}
	for (new z = 1; z <= g_zone_n; z++)
	{
		g_zone_prog[z] = -1;
	}
	g_bld_n = 0;
	score_begin();   // nobody is out any more; done again at the countdown, once the sides are settled
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		g_sp_used[h] = false;
	}
	for (new id = 1; id < ST_SLOTS; id++)
	{
		g_vote_for[id] = 0;
		g_mut_vote[id] = 0;
		g_mut_pnext[id] = 0.0;
		g_spawn_choice[id] = 0;
		g_was_dead[id] = false;
		g_played[id] = 0;
	}
	set_phase(ST_PHASE_VOTE);
	// The vote opens once the sides are settled in the freeze.
	remove_task(ST_TASK_VOTEOPEN);
	set_task(1.0, "task_vote_open", ST_TASK_VOTEOPEN);
}

public task_vote_open()
{
	if (g_phase != ST_PHASE_VOTE)
	{
		return;
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		open_vote(s, false);
		if (ai_mode() != 1 || human_stands(s))   // else vote_check says that the AI commands: one line, not two
		{
			note(ST_TO_SIDE(s), ST_NK_VOTE, ST_NL_WARN, s, "Commander vote", "", "Vote with .vote, or stand with .volunteer");
		}
	}
}

/// The countdown: the pools are set as it starts (4.3, 4.4).
start_countdown()
{
	g_count_end = get_gametime() + float(max(get_pcvar_num(g_cv_countdown), 0));
	// Each zone's holder at the countdown: its start key (a base zone: its side); a neutral field zone gets its defenders.
	for (new z = 1; z <= g_zone_n; z++)
	{
		g_zone_owner[z] = (g_zone_start[z] > 0) ? g_zone_start[z] : 0;
		g_zone_taker[z] = 0;
		g_zone_def_back[z] = 0.0;
		if (g_zone_owner[z] == 0 && g_zone_base[z] == 0)
		{
			defenders_on(z);
		}
	}
	new start = max(get_pcvar_num(g_cv_start_credits), 0);
	for (new s = 1; s <= St_Sides(); s++)
	{
		pool_change(s, start - g_pool[s]);
		if (g_resp_mode == ST_RESPAWN_TICKETS)
		{
			tsm_pool_set(s, St_TicketsStart(get_pcvar_num(g_cv_tk_base), get_pcvar_num(g_cv_tk_perplayer), side_players(s), get_pcvar_num(g_cv_tk_cap)));
		}
	}
	score_begin();
	set_phase(ST_PHASE_COUNTDOWN);
	if (g_rules == ST_RULES_SCORE)
	{
		note(ST_TO_ALL, ST_NK_MATCH, ST_NL_INFO, 0, "Tickets", "", "Each death costs your side %d; the side with fewer zones keeps losing more.", max(get_pcvar_num(g_cv_sc_death), 0));
	}
}

start_play()
{
	tsm_hud_count("", 0);
	g_play_start = get_gametime();
	for (new s = 1; s <= St_Sides(); s++)
	{
		g_hold[s] = 0;
	}
	g_ref_left = max(get_pcvar_num(g_cv_ref_tick), 1);
	g_reftk_left = max(get_pcvar_num(g_cv_ref_ticket_tick), 1);
	g_zonetk_left = max(get_pcvar_num(g_cv_zone_ticket_tick), 1);
	set_phase(ST_PHASE_PLAY);
	if (g_fw_start != -1)
	{
		new ret;
		ExecuteForward(g_fw_start, ret);
	}
	if (g_rules == ST_RULES_SCORE)
	{
		note(ST_TO_ALL, ST_NK_MATCH, ST_NL_WARN | ST_NF_GOOD, 0, "How to win", "", "Run them out of tickets, or destroy their command truck and every barracks.");
		log_amx("[STRATEGY] the match is on, by tickets: %d a side, %d s.", g_score_start, g_score_total);
	}
	else
	{
		note(ST_TO_ALL, ST_NK_MATCH, ST_NF_GOOD, 0, "Match on", "", "The match is on.");
	}
}

/* ---- sides and players --------------------------------------------------------------------- */

/// A player's side: the match's (tsm_side_of), else his team; 0 for none.
side_of(id)
{
	if (id < 1 || id >= ST_SLOTS || !is_user_connected(id))
	{
		return 0;
	}
	new s = tsm_side_of(id);
	if (St_IsSide(s))
	{
		return s;
	}
	s = pev(id, pev_team);
	if (St_IsSide(s))
	{
		return s;
	}
	return 0;
}

/// The team the AI soldiers read a player by: pev->team, else his match side.
foe_team(id)
{
	new t = pev(id, pev_team);
	if (St_IsSide(t))
	{
		return t;
	}
	return side_of(id);
}

bool:is_human(id)
{
	return is_user_connected(id) && !is_user_bot(id) && !is_user_hltv(id);
}

/// How many humans a side has, leaving out one player (skip, 0 none).
side_humans(side, skip = 0)
{
	new n = 0;
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (id != skip && is_human(id) && side_of(id) == side)
		{
			n++;
		}
	}
	return n;
}

/// How many players, bots included, a side has.
side_players(side)
{
	new n = 0;
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (is_user_connected(id) && !is_user_hltv(id) && side_of(id) == side)
		{
			n++;
		}
	}
	return n;
}

/// How many of a side's players are alive.
side_living(side)
{
	new n = 0;
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (is_user_alive(id) && side_of(id) == side)
		{
			n++;
		}
	}
	return n;
}

/*
 * A side's name, as the match mode names it (no names of Strategy's own: the teams are changed where the match mode's are, in
 * configs\ts_matchmode.cfg and a map's ts\mapconfigs\<map>.cfg): tsm_team1_name_h9 / tsm_team2_name_h9 ("Middle Sea Republic",
 * "Insurrectionists"), else tsm_team1_name / tsm_team2_name, else "Side 1" / "Side 2".
 */
side_name(side, out[], len)
{
	st_side_name(side, out, len);
}

/// A share cvar (0.5) as a percent (50).
pct_of(cv)
{
	return floatround(get_pcvar_float(cv) * 100.0);
}

public client_putinserver(id)
{
	if (id > 0 && id < ST_SLOTS)
	{
		g_line[id] = ++g_line_seq;
		if (g_sides_short[0] && !is_user_bot(id))
		{
			remove_task(ST_TASK_SHORT + id);
			set_task(15.0, "task_sides_short", ST_TASK_SHORT + id);
		}
		g_home[id] = 0;
		g_sides_at[id] = 0.0;
		g_vote_for[id] = 0;
		g_volunteer[id] = 0;
		g_barred[id] = false;
		g_mutinied[id] = false;
		g_mut_vote[id] = 0;
		g_mut_pnext[id] = 0.0;
		g_spawn_choice[id] = 0;
		g_was_dead[id] = false;
		g_played[id] = 0;
	}
}

public client_disconnected(id)
{
	if (id > 0 && id < ST_SLOTS)
	{
		g_vote_menu[id] = 0;
	}
	if (id < 1 || id >= ST_SLOTS)
	{
		return;
	}
	g_line[id] = 0;
	g_sum_kills[id] = g_sum_deaths[id] = g_sum_zones[id] = 0;
	g_volunteer[id] = 0;
	g_mut_vote[id] = 0;
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (g_commander[s] == id)
		{
			commander_lost(s, "left the server", false);
		}
	}
	// Votes cast for him are void.
	for (new v = 1; v < ST_SLOTS; v++)
	{
		if (g_vote_for[v] == id)
		{
			g_vote_for[v] = 0;
		}
	}
}

/* ---- the commander --------------------------------------------------------------------------- */

set_commander(side, id)
{
	if (!St_IsSide(side))
	{
		return;
	}
	if (id)
	{
		set_ai(side, false);   // a human takes over from the AI
	}
	new old = g_commander[side];
	if (old == id)
	{
		return;
	}
	g_commander[side] = id;
	g_term_start[side] = get_gametime();
	g_mut_open[side] = false;   // a mutiny is about one commander: it ends with him
	if (g_fw_commander != -1)
	{
		new ret;
		ExecuteForward(g_fw_commander, ret, side, id, old);
	}
}

/// st_ai_commander, but 0 while st_aicmdr.amxx is not loaded: an AI in the chair that nothing plays would only block it.
ai_mode()
{
	if (g_ai_brain == -1)
	{
		g_ai_brain = is_plugin_loaded("st_aicmdr.amxx", true) != -1 ? 1 : 0;
	}
	return g_ai_brain ? get_pcvar_num(g_cv_ai) : 0;
}

/// The AI takes a side's chair (on; a human in it is out of it), or leaves it. st_ai_commander_changed is sent.
set_ai(side, bool:on)
{
	if (!St_IsSide(side) || g_ai[side] == on)
	{
		return;
	}
	if (on)
	{
		set_commander(side, 0);
		g_term_start[side] = get_gametime();
	}
	g_ai[side] = on;
	g_mut_open[side] = false;
	if (g_fw_ai != -1)
	{
		new ret;
		ExecuteForward(g_fw_ai, ret, side, on ? 1 : 0);
	}
}

/// The AI takes the chair and the sides are told (how: why, said after "The AI commander").
ai_takes_chair(side, const how[])
{
	set_ai(side, true);
	note(ST_TO_SIDE(side), ST_NK_COMMAND, ST_NF_GOOD, side, ST_AI_NAME, "", "The AI commander %s: it builds, researches and leads. .command takes over.", how);
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		note(ST_TO_SIDE(foe), ST_NK_COMMAND, ST_NL_INFO, side, "Enemy commander", "", "The enemy's commander: %s.", ST_AI_NAME);
	}
	log_amx("[STRATEGY] side %d commander: the AI (%s).", side, how);
}

/// A side's commander for the game's own panels: his player number, 255 for the AI commander, 0 for an empty chair.
side_chair(side)
{
	return g_ai[side] ? 255 : g_commander[side];
}

/// Whether anybody commands a side: a human or the AI.
bool:has_commander(side)
{
	return St_IsSide(side) && (g_commander[side] != 0 || g_ai[side]);
}

/// What to call a side's commander: the player's name, the AI's, "" for an empty chair.
commander_name(side, out[], len)
{
	out[0] = 0;
	if (g_commander[side])
	{
		get_user_name(g_commander[side], out, len);
	}
	else if (g_ai[side])
	{
		copy(out, len, ST_AI_NAME);
	}
}

/// A candidate's name: a player's, or the AI's.
cand_name(who, out[], len)
{
	if (who == ST_VOTE_AI)
	{
		copy(out, len, ST_AI_NAME);
		return;
	}
	get_user_name(who, out, len);
}

/// Whether the AI may be voted for on a side.
bool:ai_candidate(side)
{
	return ai_mode() != 0 && !g_ai_barred[side];
}

/// A side lost its commander (left, changed side, stepped down, voted out): a replacement vote while the match runs.
commander_lost(side, const why[], bool:bar)
{
	new old = g_commander[side];
	if (!old)
	{
		return;
	}
	new name[32];
	get_user_name(old, name, charsmax(name));
	set_commander(side, 0);
	if (bar)
	{
		g_mutinied[old] = true;
		g_barred[old] = get_pcvar_num(g_cv_mut_bar) != 0;
		g_volunteer[old] = 0;
	}
	if (g_phase == ST_PHASE_VOTE || g_phase == ST_PHASE_COUNTDOWN || g_phase == ST_PHASE_PLAY)
	{
		note(ST_TO_SIDE(side), ST_NK_COMMAND, ST_NL_WARN, side, "Commander gone", "", "Your commander %s %s. Stand for it with .volunteer.%s", name, why,
			ai_mode() == 1 ? " If nobody runs, the AI commander takes over." : "");
		open_vote(side, true);
	}
}

/* ---- the commander vote ----------------------------------------------------------------------- */

/// Opens a side's vote: the match's first (straight to the voting) or a replacement (volunteers first, st_revote_volunteer).
open_vote(side, bool:revote)
{
	new Float:now = get_gametime();
	new vol = get_pcvar_num(g_cv_revote_vol);
	if (revote && vol > 0)
	{
		g_vote_stage[side] = VS_VOLUNTEER;
		g_vote_end[side] = now + float(vol);
	}
	else
	{
		g_vote_stage[side] = VS_VOTE;
		new secs = max(get_pcvar_num(revote ? g_cv_revote_time : g_cv_vote_time), 1);
		new alone = get_pcvar_num(g_cv_vote_alone);
		if (!revote && alone > 0 && secs > alone && ai_mode() == 1 && ai_candidate(side) && !human_stands(side))
		{
			secs = alone;   // nothing to choose between: a short time to stand oneself, and the match goes on
		}
		g_vote_end[side] = now + float(secs);
	}
	clear_votes(side);
	show_vote_menus(side);
}

/// Whether a person of the side stands for its chair.
bool:human_stands(side)
{
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (g_volunteer[id] && !g_barred[id] && is_human(id) && side_of(id) == side)
		{
			return true;
		}
	}
	return false;
}

show_vote_menus(side)
{
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (is_human(id) && side_of(id) == side)
		{
			vote_menu(id);
		}
	}
}

clear_votes(side)
{
	for (new id = 1; id < ST_SLOTS; id++)
	{
		if (side_of(id) == side)
		{
			g_vote_for[id] = 0;
		}
	}
}

close_votes()
{
	for (new s = 1; s <= St_Sides(); s++)
	{
		g_vote_stage[s] = VS_NONE;
		g_mut_open[s] = false;
		vote_menus_close(s);
	}
}

/*
 * A side's vote is over: its menu comes off every screen that still shows it. AMX Mod X's menu with a time only stops answering when
 * the time is up; the client keeps drawing it, and it kept the number keys, so a player who never answered the draft had "Draft a
 * commander -- 15 second(s) left" on his screen for the whole match and could not pick a weapon by its number (the third after-run).
 */
vote_menus_close(side)
{
	vote_send_side(side);   // the strip goes with it
	for (new id = 1; id < ST_SLOTS; id++)
	{
		if (!g_vote_menu[id] || (side && side_of(id) != side))
		{
			continue;
		}
		vote_menu_clear(id);
	}
}

/// This player's vote menu off his screen, if it is the one up (any other menu he has open since is his, and is left alone).
vote_menu_clear(id)
{
	new menu = g_vote_menu[id];
	g_vote_menu[id] = 0;
	if (!menu || !is_user_connected(id))
	{
		return;
	}
	new oldmenu, newmenu;
	if (player_menu_info(id, oldmenu, newmenu) && newmenu == menu)
	{
		menu_cancel(id);
		show_menu(id, 0, "^n", 1);
	}
}

/// Who may be voted for in a side's vote: a human of the side, not barred; in the vote proper, a volunteer.
bool:candidate_ok(id, side, stage)
{
	if (!is_human(id) || side_of(id) != side || g_barred[id])
	{
		return false;
	}
	return stage == VS_DRAFT || g_volunteer[id] > 0;
}

/// The side's candidates into ids[], with their votes, volunteer order and place in line; returns how many.
candidates(side, ids[], votes[], vol[], line[])
{
	new n = 0;
	new stage = g_vote_stage[side];
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS && n < ST_VOTE_ITEMS; id++)
	{
		if (!candidate_ok(id, side, stage))
		{
			continue;
		}
		ids[n] = id;
		votes[n] = 0;
		vol[n] = g_volunteer[id];
		line[n] = g_line[id];
		n++;
	}
	if (ai_candidate(side) && n < ST_VOTE_ITEMS)
	{
		ids[n] = ST_VOTE_AI;   // stands in every vote, and every human goes before it at a tie
		votes[n] = 0;
		vol[n] = 0;
		line[n] = 0x7FFFFFFF;
		n++;
	}
	for (new v = 1; v <= maxp && v < ST_SLOTS; v++)
	{
		if (!g_vote_for[v] || !is_human(v) || side_of(v) != side)
		{
			continue;
		}
		for (new i = 0; i < n; i++)
		{
			if (ids[i] == g_vote_for[v])
			{
				votes[i]++;
				break;
			}
		}
	}
	return n;
}

/// Moves a side's vote on: the volunteers' seconds to the voting, a majority or the time to a result, the vote to the draft.
vote_check(side, bool:final)
{
	new stage = g_vote_stage[side];
	if (stage == VS_NONE)
	{
		return;
	}
	if (side_humans(side) == 0 && ai_mode())
	{
		// nobody to vote: the AI at once
		g_ai_barred[side] = false;
		vote_ends_ai(side, "commands a side with no human");
		return;
	}
	if (stage == VS_VOLUNTEER)
	{
		if (final)
		{
			g_vote_stage[side] = VS_VOTE;
			g_vote_end[side] = get_gametime() + float(max(get_pcvar_num(g_cv_revote_time), 1));
			clear_votes(side);
			show_vote_menus(side);
		}
		return;
	}
	new ids[ST_VOTE_ITEMS], votes[ST_VOTE_ITEMS], vol[ST_VOTE_ITEMS], line[ST_VOTE_ITEMS];
	new n = candidates(side, ids, votes, vol, line);
	if (!final && stage == VS_VOTE && ai_mode() == 1 && g_vote_told[side] != g_vote_end[side])
	{
		g_vote_told[side] = g_vote_end[side];   // once a vote
		new bool:runs = false;
		for (new i = 0; i < n && !runs; i++)
		{
			runs = ids[i] != ST_VOTE_AI;
		}
		if (!runs)
		{
			note(ST_TO_SIDE(side), ST_NK_VOTE, ST_NL_WARN, side, "Commander vote", "", "The AI commands. Rather you? Type .volunteer");
		}
	}
	new pick = St_VotePick(votes, vol, line, n, side_humans(side), pct_of(g_cv_vote_major), final);
	if (pick < 0)
	{
		if (!final)
		{
			return;
		}
		if (g_ai[side] || (ai_mode() == 1 && ai_candidate(side)))
		{
			vote_ends_ai(side, "commands: nobody stood for it");   // nobody stood and nobody voted
			return;
		}
		if (stage == VS_VOTE && get_pcvar_num(g_cv_draft_time) > 0 && side_humans(side) > 0)
		{
			// Nobody volunteered (or nobody who can stand): the draft lists every human of the side.
			g_vote_stage[side] = VS_DRAFT;
			g_vote_end[side] = get_gametime() + float(get_pcvar_num(g_cv_draft_time));
			clear_votes(side);
			note(ST_TO_SIDE(side), ST_NK_VOTE, ST_NL_WARN, side, "Commander vote", "", "Nobody stood for commander: vote for anyone of your side (.vote).");
			show_vote_menus(side);
			return;
		}
		if (ai_mode() == 1)
		{
			// voted out, and then nobody else was chosen: it comes back, or the side would have nobody
			g_ai_barred[side] = false;
			vote_ends_ai(side, "is back: nobody else was chosen");
			return;
		}
		g_vote_stage[side] = VS_NONE;
		vote_menus_close(side);
		g_ai_barred[side] = false;
		note(ST_TO_SIDE(side), ST_NK_COMMAND, ST_NL_WARN, side, "Chair empty", "", "Nobody was chosen: the chair is empty. Any of you can take it with .command.");
		if (ai_mode())
		{
			note(ST_TO_SIDE(side), ST_NK_COMMAND, ST_NL_INFO, side, ST_AI_NAME, "", "Or give the chair to the AI commander: .aicommander");
		}
		log_amx("[STRATEGY] side %d: the commander's chair is empty.", side);
		after_vote();
		return;
	}
	new who = ids[pick];
	if (who == ST_VOTE_AI)
	{
		vote_ends_ai(side, "was voted in");
		return;
	}
	g_vote_stage[side] = VS_NONE;
	vote_menus_close(side);
	set_commander(side, who);
	g_ai_barred[side] = false;
	// st_mutiny_bar lasts one vote.
	for (new id = 1; id < ST_SLOTS; id++)
	{
		if (side_of(id) == side)
		{
			g_barred[id] = false;
		}
	}
	new name[32];
	get_user_name(who, name, charsmax(name));
	note(ST_TO_SIDE(side), ST_NK_COMMAND, ST_NF_GOOD, side, "Commander elected", "", "Commander: %s (%d vote(s)).", name, votes[pick]);
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		note(ST_TO_SIDE(foe), ST_NK_COMMAND, ST_NL_INFO, side, "Enemy commander", "", "The enemy's commander: %s.", name);
	}
	log_amx("[STRATEGY] side %d commander: %s (%d vote(s) of %d human(s)).", side, name, votes[pick], side_humans(side));
	after_vote();
}

/// A side's vote ends with the AI in the chair.
vote_ends_ai(side, const how[])
{
	g_vote_stage[side] = VS_NONE;
	vote_menus_close(side);
	for (new id = 1; id < ST_SLOTS; id++)
	{
		if (side_of(id) == side)
		{
			g_barred[id] = false;
			g_volunteer[id] = 0;   // who stood and lost asks again with .command
		}
	}
	if (g_ai[side])
	{
		note(ST_TO_SIDE(side), ST_NK_COMMAND, ST_NL_INFO, side, ST_AI_NAME, "", "The AI commander stays.");
	}
	else
	{
		ai_takes_chair(side, how);
	}
	after_vote();
}

/// Both sides decided in the match's first vote: the countdown.
after_vote()
{
	if (g_phase != ST_PHASE_VOTE)
	{
		return;
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (g_vote_stage[s] != VS_NONE)
		{
			return;
		}
	}
	start_countdown();
}

vote_menu(id)
{
	new side = side_of(id);
	if (side < 1 || g_vote_stage[side] == VS_NONE)
	{
		return;
	}
	if (vote_has(id))
	{
		vote_menu_clear(id);
		vote_send(id);   // the strip: no window opens
		return;
	}
	// the vote is a row of the Strategy window's Team tab where the game draws the window: the tab, never the old menu as well
	if (st_menu_live() && st_menu_has(id))
	{
		vote_menu_clear(id);
		if (g_vote_tab_for[id] != g_vote_end[side])
		{
			g_vote_tab_for[id] = g_vote_end[side];   // once a stage: a volunteer's refresh leaves the window where he has it
			st_menu_open(id, ST_TAB_TEAM);
		}
		return;
	}
	new stage = g_vote_stage[side];
	new left = max(floatround(g_vote_end[side] - get_gametime()), 1);
	new title[128];
	if (stage == VS_VOLUNTEER)
	{
		formatex(title, charsmax(title), "\yA new commander^n\wStand now: the vote opens in %d second(s)", left);
	}
	else
	{
		formatex(title, charsmax(title), "\y%s^n\w%d second(s) left", stage == VS_DRAFT ? "Draft a commander" : "Your side's commander", left);
	}
	new menu = menu_create(title, "vote_menu_pick");
	if (!g_volunteer[id] && !g_barred[id] && stage != VS_DRAFT)
	{
		menu_additem(menu, "\yStand for commander myself", "v");
	}
	if (stage != VS_VOLUNTEER)
	{
		new ids[ST_VOTE_ITEMS], votes[ST_VOTE_ITEMS], vol[ST_VOTE_ITEMS], line[ST_VOTE_ITEMS];
		new n = candidates(side, ids, votes, vol, line);
		new text[64], info[8], name[32];
		for (new i = 0; i < n; i++)
		{
			cand_name(ids[i], name, charsmax(name));
			formatex(text, charsmax(text), "%s%s \d(%d)", name, g_vote_for[id] == ids[i] ? " \y<" : "", votes[i]);
			num_to_str(ids[i] == ST_VOTE_AI ? 0 : get_user_userid(ids[i]), info, charsmax(info));
			menu_additem(menu, text, info);
		}
	}
	if (menu_items(menu) == 0)
	{
		menu_destroy(menu);
		return;
	}
	vote_menu_clear(id);   // the one before it, if still up
	g_vote_menu[id] = menu;
	menu_display(id, menu, 0, left);
}

public vote_menu_pick(id, menu, item)
{
	if (g_vote_menu[id] == menu)
	{
		g_vote_menu[id] = 0;
	}
	if (item < 0)
	{
		// timed out: the client still draws it, and it still takes the number keys
		if (item == MENU_TIMEOUT && is_user_connected(id))
		{
			show_menu(id, 0, "^n", 1);
		}
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	new info[8], name[2], access, cb;
	menu_item_getinfo(menu, item, access, info, charsmax(info), name, charsmax(name), cb);
	menu_destroy(menu);
	new side = side_of(id);
	if (side < 1 || g_vote_stage[side] == VS_NONE)
	{
		return PLUGIN_HANDLED;
	}
	if (info[0] == 'v')
	{
		volunteer(id);
		return PLUGIN_HANDLED;
	}
	new who = vote_pick_of(side, str_to_num(info));
	if (!who)
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Vote", "", "That player can no longer command your side.");
		vote_menu(id);
		return PLUGIN_HANDLED;
	}
	g_vote_for[id] = who;
	new wn[32];
	cand_name(who, wn, charsmax(wn));
	note(id, ST_NK_VOTE, ST_NF_PERSONAL, 0, "Vote cast", "", "Your vote: %s.", wn);
	vote_check(side, false);
	return PLUGIN_HANDLED;
}

/// The candidate a vote names by user id (0: the AI); 0 when that player may not be voted for now.
vote_pick_of(side, userid)
{
	if (g_vote_stage[side] != VS_VOTE && g_vote_stage[side] != VS_DRAFT)
	{
		return 0;
	}
	if (userid == 0)
	{
		return ai_candidate(side) ? ST_VOTE_AI : 0;
	}
	new who = find_player("k", userid);
	return (who && candidate_ok(who, side, g_vote_stage[side])) ? who : 0;
}

/// A human asks for the chair the AI holds: at once when alone among the side's humans, else a replacement vote, the AI commanding meanwhile.
ai_takeover(id)
{
	new side = side_of(id);
	if (g_mutinied[id])
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Cannot command", "", "You were voted out this match: you cannot take the chair.");
		return;
	}
	new name[32];
	get_user_name(id, name, charsmax(name));
	if (side_humans(side) <= 1)
	{
		g_vote_stage[side] = VS_NONE;
		vote_menus_close(side);
		set_commander(side, id);
		note(ST_TO_SIDE(side), ST_NK_COMMAND, ST_NF_GOOD, side, "New commander", "", "%s takes over from the AI commander.", name);
		log_amx("[STRATEGY] side %d commander: %s, over from the AI.", side, name);
		after_vote();
		return;
	}
	if (g_vote_stage[side] == VS_NONE)
	{
		if (!g_volunteer[id])
		{
			g_volunteer[id] = ++g_vol_seq;
		}
		note(ST_TO_SIDE(side), ST_NK_VOTE, ST_NL_WARN, side, "Commander vote", "", "%s wants to take over from the AI commander: vote with .vote. It commands until then.", name);
		open_vote(side, true);
	}
}

volunteer(id)
{
	new side = side_of(id);
	if (!g_active || !is_human(id))
	{
		return;
	}
	if (g_barred[id])
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Cannot stand", "", "You were voted out: you cannot stand in this vote.");
		return;
	}
	if (side > 0 && g_ai[side] && g_vote_stage[side] == VS_NONE && g_phase >= ST_PHASE_VOTE && g_phase <= ST_PHASE_PLAY)
	{
		ai_takeover(id);
		return;
	}
	if (!g_volunteer[id])
	{
		g_volunteer[id] = ++g_vol_seq;
		new name[32];
		get_user_name(id, name, charsmax(name));
		if (side > 0)
		{
			note(ST_TO_SIDE(side), ST_NK_VOTE, ST_NL_INFO, side, "Volunteer", "# stand for commander", "%s stands for commander.", name);
			if (g_vote_stage[side] == VS_VOTE)
			{
				g_vote_end[side] = floatmax(g_vote_end[side], get_gametime() + 15.0);   // now there is a choice: time to make it
				g_vote_told[side] = g_vote_end[side];
			}
		}
	}
	else
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Volunteer", "", "You already stand for commander (.unvolunteer takes it back).");
	}
	if (side > 0 && g_vote_stage[side] != VS_NONE)
	{
		show_vote_menus(side);
	}
}

public cmd_volunteer(id)
{
	if (!g_active)
	{
		return PLUGIN_CONTINUE;   // not a Strategy map: the line or the command is anyone else's, as before
	}
	volunteer(id);
	return PLUGIN_HANDLED;
}

public cmd_unvolunteer(id)
{
	if (!g_active)
	{
		return PLUGIN_CONTINUE;   // not a Strategy map: the line or the command is anyone else's, as before
	}
	if (g_active && g_volunteer[id])
	{
		g_volunteer[id] = 0;
		note(id, ST_NK_VOTE, ST_NF_PERSONAL, 0, "Volunteer", "", "You no longer stand for commander.");
		for (new v = 1; v < ST_SLOTS; v++)
		{
			if (g_vote_for[v] == id)
			{
				g_vote_for[v] = 0;
			}
		}
	}
	return PLUGIN_HANDLED;
}

/// .command: an empty chair to the first human who asks, once his side's vote is over, unless he was voted out this match.
public cmd_command(id)
{
	if (!g_active)
	{
		return PLUGIN_CONTINUE;   // not a Strategy map: the line or the command is anyone else's, as before
	}
	new side = side_of(id);
	if (!g_active || side < 1 || !is_human(id))
	{
		return PLUGIN_HANDLED;
	}
	if (g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Not now", "", "In the lobby, stand for commander with .volunteer.");
		return PLUGIN_HANDLED;
	}
	if (g_ai[side] && (g_vote_stage[side] == VS_NONE || side_humans(side) <= 1))
	{
		ai_takeover(id);
		return PLUGIN_HANDLED;
	}
	if (g_commander[side] || g_vote_stage[side] != VS_NONE)
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Chair taken", "", "Your side's chair is not empty (a vote decides it: .vote).");
		return PLUGIN_HANDLED;
	}
	if (g_mutinied[id])
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Cannot command", "", "You were voted out this match: you cannot take the chair.");
		return PLUGIN_HANDLED;
	}
	set_commander(side, id);
	new name[32];
	get_user_name(id, name, charsmax(name));
	note(ST_TO_SIDE(side), ST_NK_COMMAND, ST_NF_GOOD, side, "New commander", "", "%s takes the empty chair. Commander: %s.", name, name);
	return PLUGIN_HANDLED;
}

/// .aicommander: the empty chair to the AI, once the side's vote is over (st_ai_commander 0: never).
public cmd_aicommander(id)
{
	if (!g_active)
	{
		return PLUGIN_CONTINUE;
	}
	new side = side_of(id);
	if (side < 1 || !is_human(id))
	{
		return PLUGIN_HANDLED;
	}
	if (!ai_mode())
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, ST_AI_NAME, "", "The AI commander is off on this server.");
	}
	else if (g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Not now", "", "The match has not begun.");
	}
	else if (g_vote_stage[side] != VS_NONE)
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Vote open", "", "A commander vote is open: vote for the AI commander there (.vote).");
	}
	else if (has_commander(side))
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Chair taken", "", "Your side has a commander. Resigning (.resign) opens a vote, where the AI commander stands too.");
	}
	else
	{
		new name[32];
		get_user_name(id, name, charsmax(name));
		if (side_humans(side) > 1)
		{
			// the others have a say: a vote at once, the AI and whoever stands in it, with this player's vote for the AI
			log_amx("[STRATEGY] side %d: %s asks for the AI commander: a vote.", side, name);
			g_ai_barred[side] = false;
			g_vote_stage[side] = VS_VOTE;
			g_vote_end[side] = get_gametime() + float(max(get_pcvar_num(g_cv_revote_time), 1));
			clear_votes(side);
			g_vote_for[id] = ST_VOTE_AI;
			show_vote_menus(side);
			note(ST_TO_SIDE(side), ST_NK_VOTE, ST_NL_WARN, side, "Commander vote", "", "%s wants the AI commander for the empty chair: vote with .vote, or stand with .volunteer.", name);
			vote_check(side, false);
			return PLUGIN_HANDLED;
		}
		log_amx("[STRATEGY] side %d: %s gives the empty chair to the AI.", side, name);
		ai_takes_chair(side, "takes the empty chair");
	}
	return PLUGIN_HANDLED;
}

public cmd_vote(id)
{
	if (!g_active)
	{
		return PLUGIN_CONTINUE;   // not a Strategy map: the line or the command is anyone else's, as before
	}
	new side = side_of(id);
	if (!g_active || side < 1)
	{
		return PLUGIN_HANDLED;
	}
	if (st_menu_live() && st_menu_open(id, ST_TAB_TEAM))
	{
		return PLUGIN_HANDLED;   // the Strategy window's Team tab, where the vote and the mutiny are rows
	}
	if (g_mut_open[side])
	{
		mutiny_menu(id);
	}
	else if (g_vote_stage[side] != VS_NONE)
	{
		vote_menu(id);
	}
	else
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "No vote", "", "No vote is open on your side.");
	}
	return PLUGIN_HANDLED;
}

public cmd_resign(id)
{
	if (!g_active)
	{
		return PLUGIN_CONTINUE;   // not a Strategy map: the line or the command is anyone else's, as before
	}
	new side = side_of(id);
	if (!g_active || side < 1 || g_commander[side] != id)
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Not commander", "", "You do not command your side.");
		return PLUGIN_HANDLED;
	}
	g_volunteer[id] = 0;
	commander_lost(side, "stepped down", false);
	return PLUGIN_HANDLED;
}

/* ---- the mutiny (3.6) ------------------------------------------------------------------------- */

public cmd_mutiny(id)
{
	if (!g_active)
	{
		return PLUGIN_CONTINUE;   // not a Strategy map: the line or the command is anyone else's, as before
	}
	new side = side_of(id);
	if (!g_active || side < 1 || !is_human(id))
	{
		return PLUGIN_HANDLED;
	}
	if (g_mut_open[side])
	{
		mutiny_menu(id);
		return PLUGIN_HANDLED;
	}
	new cmdr = g_commander[side];
	if (g_phase < ST_PHASE_COUNTDOWN || g_phase > ST_PHASE_PLAY || !has_commander(side))
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Mutiny", "", "Your side has no commander to vote out.");
		return PLUGIN_HANDLED;
	}
	if (cmdr == id)
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Mutiny", "", "You are the commander: .resign steps down.");
		return PLUGIN_HANDLED;
	}
	new Float:now = get_gametime();
	new term = floatround(now - g_term_start[side], floatround_floor);
	// the AI needs no grace, and one human is enough to vote it out
	new why = St_MutinyMayStart(get_pcvar_num(g_cv_mutiny) != 0, term, g_ai[side] ? 0 : get_pcvar_num(g_cv_mut_grace),
		floatround(g_mut_next[side] - now, floatround_ceil), floatround(g_mut_pnext[id] - now, floatround_ceil),
		side_humans(side), g_ai[side] ? 1 : get_pcvar_num(g_cv_mut_min));
	switch (why)
	{
		case ST_MUTINY_OFF:
		{
			note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Mutiny", "", "Mutiny votes are off on this server.");
		}
		case ST_MUTINY_FEW:
		{
			note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Mutiny", "", "Your side has too few people for a mutiny vote.");
		}
		case ST_MUTINY_GRACE:
		{
			note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Mutiny", "", "The commander has just taken over: a mutiny can start in %d second(s).", max(get_pcvar_num(g_cv_mut_grace) - term, 1));
		}
		case ST_MUTINY_SIDE:
		{
			note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Mutiny", "", "The last mutiny failed: another can start in %d second(s).", floatround(g_mut_next[side] - now, floatround_ceil));
		}
		case ST_MUTINY_PLAYER:
		{
			note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Mutiny", "", "You started a mutiny not long ago: again in %d second(s).", floatround(g_mut_pnext[id] - now, floatround_ceil));
		}
	}
	if (why != ST_MUTINY_OK)
	{
		return PLUGIN_HANDLED;
	}
	g_mut_open[side] = true;
	g_mut_end[side] = now + float(max(get_pcvar_num(g_cv_mut_time), 1));
	g_mut_pnext[id] = now + float(max(get_pcvar_num(g_cv_mut_pcool), 0));
	new maxp = get_maxplayers();
	for (new v = 1; v <= maxp && v < ST_SLOTS; v++)
	{
		if (side_of(v) == side)
		{
			g_mut_vote[v] = 0;
		}
	}
	g_mut_vote[id] = 1;
	if (g_fw_mutiny != -1)
	{
		new ret;
		ExecuteForward(g_fw_mutiny, ret, side, id, 0);
	}
	new name[32], cname[32];
	get_user_name(id, name, charsmax(name));
	commander_name(side, cname, charsmax(cname));
	note(ST_TO_SIDE(side), ST_NK_VOTE, ST_NL_ALERT, side, "Mutiny vote", "", "%s starts a mutiny: vote %s out? (.vote)", name, cname);
	if (mutiny_check(side, false))
	{
		return PLUGIN_HANDLED;
	}
	for (new v = 1; v <= maxp && v < ST_SLOTS; v++)
	{
		if (v != id && v != cmdr && is_human(v) && side_of(v) == side)
		{
			mutiny_menu(v);
		}
	}
	return PLUGIN_HANDLED;
}

mutiny_menu(id)
{
	new side = side_of(id);
	if (side < 1 || !g_mut_open[side] || !has_commander(side) || g_commander[side] == id)
	{
		return;
	}
	new cname[32], title[128];
	new left = max(floatround(g_mut_end[side] - get_gametime()), 1);
	commander_name(side, cname, charsmax(cname));
	if (vote_has(id))
	{
		vote_send(id);
		return;
	}
	// the mutiny is a row of the Team tab where the game draws the window: the tab, never the old menu as well
	if (st_menu_live() && st_menu_has(id))
	{
		st_menu_open(id, ST_TAB_TEAM);
		return;
	}
	formatex(title, charsmax(title), "\yMutiny: vote %s out?^n\w%d second(s) left", cname, left);
	new menu = menu_create(title, "mutiny_menu_pick");
	menu_additem(menu, g_mut_vote[id] == 1 ? "Yes, remove him \y<" : "Yes, remove him", "1");
	menu_additem(menu, g_mut_vote[id] == 2 ? "No, keep him \y<" : "No, keep him", "2");
	menu_display(id, menu, 0, left);
}

public mutiny_menu_pick(id, menu, item)
{
	if (item < 0)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	new info[4], name[2], access, cb;
	menu_item_getinfo(menu, item, access, info, charsmax(info), name, charsmax(name), cb);
	menu_destroy(menu);
	new side = side_of(id);
	if (side < 1 || !g_mut_open[side] || !is_human(id) || g_commander[side] == id)
	{
		return PLUGIN_HANDLED;
	}
	g_mut_vote[id] = str_to_num(info);
	mutiny_check(side, false);
	return PLUGIN_HANDLED;
}

/// Counts a side's mutiny; acts once it is decided. Returns true once it is over.
bool:mutiny_check(side, bool:final)
{
	if (!g_mut_open[side])
	{
		return true;
	}
	new cmdr = g_commander[side];
	if (!has_commander(side))
	{
		g_mut_open[side] = false;
		return true;
	}
	new yes = 0, no = 0;
	new maxp = get_maxplayers();
	for (new v = 1; v <= maxp && v < ST_SLOTS; v++)
	{
		if (v == cmdr || !is_human(v) || side_of(v) != side)
		{
			continue;
		}
		if (g_mut_vote[v] == 1)
		{
			yes++;
		}
		else if (g_mut_vote[v] == 2)
		{
			no++;
		}
	}
	new voters = side_humans(side, cmdr);
	new r = St_MutinyResult(yes, no, voters, pct_of(g_cv_mut_ratio), final);
	if (r == 0)
	{
		return false;
	}
	g_mut_open[side] = false;
	new cname[32];
	commander_name(side, cname, charsmax(cname));
	if (g_fw_mutiny != -1)
	{
		new ret;
		ExecuteForward(g_fw_mutiny, ret, side, 0, r);
	}
	if (r > 0)
	{
		log_amx("[STRATEGY] side %d's mutiny removed %s (%d yes, %d no, of %d).", side, cname, yes, no, voters);
		if (g_ai[side])
		{
			set_ai(side, false);
			g_ai_barred[side] = get_pcvar_num(g_cv_mut_bar) != 0;
			note(ST_TO_SIDE(side), ST_NK_COMMAND, ST_NL_WARN, side, "Commander gone", "", "The AI commander was voted out. Stand for commander with .volunteer.");
			open_vote(side, true);
		}
		else
		{
			commander_lost(side, "was voted out", true);
		}
	}
	else
	{
		g_mut_next[side] = get_gametime() + float(max(get_pcvar_num(g_cv_mut_cool), 0));
		note_to(ST_TO_SIDE(side), ST_NK_VOTE, ST_NL_INFO, side, "Mutiny failed", "", "The mutiny failed.", cmdr);
		if (cmdr)
		{
			note(cmdr, ST_NK_VOTE, ST_NF_GOOD | ST_NF_PERSONAL, 0, "Mutiny failed", "", "A mutiny against you failed: %d yes, %d no, of %d.", yes, no, voters);
		}
	}
	return true;
}

/* ---- the pools ----------------------------------------------------------------------------------- */

/// Adds amount to a side's credit pool within its bounds; sends st_pool_changed when it moved. Returns the pool now.
pool_change(side, amount)
{
	if (!St_IsSide(side))
	{
		return 0;
	}
	new was = g_pool[side];
	g_pool[side] = St_PoolAfter(was, amount, get_pcvar_num(g_cv_credit_cap));
	if (g_pool[side] != was && g_fw_pool != -1)
	{
		new ret;
		ExecuteForward(g_fw_pool, ret, side, g_pool[side], g_pool[side] - was);
	}
	return g_pool[side];
}

/// Adds tickets to a side, never above st_tickets_cap. Returns the tickets now.
tickets_change(side, amount)
{
	if (!St_IsSide(side) || g_resp_mode != ST_RESPAWN_TICKETS)
	{
		return 0;
	}
	new was = tsm_pool_get(side);
	new now = St_PoolAfter(was, amount, get_pcvar_num(g_cv_tk_cap));
	if (now != was)
	{
		tsm_pool_add(side, now - was);
	}
	return tsm_pool_get(side);
}

/// Nodes with a finished refinery of a side.
nodes_of(side)
{
	new n = 0;
	for (new i = 1; i <= g_node_n; i++)
	{
		if (g_node_owner[i] == side)
		{
			n++;
		}
	}
	return n;
}

/// Whether node i's refinery pays its side now (4.2): its zone is the side's or neutral, and no enemy is taking it.
bool:node_pays(i)
{
	new side = g_node_owner[i];
	if (side < 1)
	{
		return false;
	}
	new z = g_node_zone[i];
	if (z < 1 || z > g_zone_n)
	{
		return true;
	}
	return St_RefineryPays(side, g_zone_owner[z], g_zone_taker[z]);
}

/// Nodes with a finished refinery of a side that is paying (the nodes goal: refined and held, 13.1).
nodes_paying(side)
{
	new n = 0;
	for (new i = 1; i <= g_node_n; i++)
	{
		if (g_node_owner[i] == side && node_pays(i))
		{
			n++;
		}
	}
	return n;
}

/// The cost of a side's buildings still standing: the time limit's last tie-break (13.2).
buildings_value(side)
{
	new v = 0;
	for (new i = 1; i <= g_bld_n; i++)
	{
		if (g_bld_side[i] == side && g_bld_alive[i])
		{
			v += g_bld_cost[i];
		}
	}
	return v;
}

zones_of(side)
{
	new n = 0;
	for (new i = 1; i <= g_zone_n; i++)
	{
		if (g_zone_owner[i] == side)
		{
			n++;
		}
	}
	return n;
}

buildings_placed(side)
{
	new n = 0;
	for (new i = 1; i <= g_bld_n; i++)
	{
		if (g_bld_side[i] == side && St_WinKind(g_bld_kind[i]))
		{
			n++;
		}
	}
	return n;
}

buildings_alive(side)
{
	new n = 0;
	for (new i = 1; i <= g_bld_n; i++)
	{
		if (g_bld_side[i] == side && g_bld_alive[i] && St_WinKind(g_bld_kind[i]))
		{
			n++;
		}
	}
	return n;
}

/* ---- the second's work ------------------------------------------------------------------------- */

public task_tick()
{
	if (!g_active)
	{
		return;
	}
	// A match cancelled or emptied: back to the lobby.
	if (g_phase >= ST_PHASE_VOTE && !tsm_match_running())
	{
		back_to_lobby();
	}
	new Float:now = get_gametime();
	empty_watch(now);

	for (new s = 1; s <= St_Sides(); s++)
	{
		// A commander who changed side, or went to the spectators, is no longer this side's.
		if (g_commander[s] && side_of(g_commander[s]) != s)
		{
			commander_lost(s, "left the side", false);
		}
		if (g_vote_stage[s] != VS_NONE)
		{
			vote_check(s, now >= g_vote_end[s]);
		}
		if (g_mut_open[s])
		{
			mutiny_check(s, now >= g_mut_end[s]);
		}
		if (g_vote_stage[s] != VS_NONE || g_mut_open[s])
		{
			vote_send_side(s);
		}
		// an empty chair whose side has no human left to fill it
		if (g_vote_stage[s] == VS_NONE && !has_commander(s) && (g_phase == ST_PHASE_COUNTDOWN || g_phase == ST_PHASE_PLAY)
			&& ai_mode() && side_humans(s) == 0)
		{
			ai_takes_chair(s, "commands a side with no human");
		}
	}

	if (g_phase == ST_PHASE_LOBBY)
	{
		lobby_tick(now);
	}
	else if (g_phase == ST_PHASE_END && task_exists(ST_TASK_ENDHOLD))
	{
		end_count(now);
	}
	else if (g_phase == ST_PHASE_COUNTDOWN)
	{
		new left = floatround(g_count_end - now, floatround_ceil);
		tsm_hud_count("STRATEGY STARTS IN {s}", max(left, 0));
		if (left <= 0)
		{
			start_play();
		}
	}
	else if (g_phase == ST_PHASE_PLAY)
	{
		played_tick();
		income_tick();
		if (g_rules == ST_RULES_SCORE)
		{
			score_tick(now);
		}
		else
		{
			win_tick(now);
		}
	}
	marks_lapse(now);

	if (g_phase >= ST_PHASE_VOTE && g_phase <= ST_PHASE_PLAY)
	{
		for (new s = 1; s <= St_Sides(); s++)
		{
			respawn_update(s);
		}
	}
	defenders_tick(now);
	storm_tick(now);
	roaming_mutants();
	publish_progress();
	if (g_phase == ST_PHASE_PLAY && g_rules == ST_RULES_SCORE && now >= g_line_next)
	{
		g_line_next = now + 5.0;
		score_line();
	}
	cash_tick();
	hud_tick(now);
	sides_tick(now);
}

/// The credits box of the game's own HUD (bottom left, TS's cash) shows the side's pool in Strategy: nobody has cash of his own here, and
/// a box saying "0 Credits" beside the pool's thousands read as the commander's money being gone. The game's message TSCash (a short,
/// so held to 32767) every second, to every human on a side; an H9 game labels it "team credits" (reTS cl_dll\ts_status.cpp).
cash_tick()
{
	if (g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		return;
	}
	if (!g_msg_cash)
	{
		g_msg_cash = get_user_msgid("TSCash");
		if (!g_msg_cash)
		{
			return;
		}
	}
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (!is_human(id))
		{
			continue;
		}
		new s = side_of(id);
		if (s < 1)
		{
			continue;
		}
		message_begin(MSG_ONE, g_msg_cash, _, id);
		write_short(clamp(g_pool[s], 0, 32767));
		message_end();
	}
}

/// A second of play for everyone on a side (ranking reads it: st_play_time).
played_tick()
{
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (side_of(id))
		{
			g_played[id]++;
		}
	}
}

/// The income of one second of play (4.2 to 4.4).
income_tick()
{
	if (--g_ref_left <= 0)
	{
		g_ref_left = max(get_pcvar_num(g_cv_ref_tick), 1);
		new Float:amount = get_pcvar_float(g_cv_ref_amount);
		for (new s = 1; s <= St_Sides(); s++)
		{
			new Float:sum = 0.0;
			for (new i = 1; i <= g_node_n; i++)
			{
				if (g_node_owner[i] == s && node_pays(i))
				{
					sum += amount * g_node_rich[i];
				}
			}
			new credits = floatround(sum);
			if (g_truck_placed[s] && g_truck_alive[s] && g_truck_deployed[s])
			{
				credits += max(get_pcvar_num(g_cv_truck_income), 0);
			}
			if (credits > 0)
			{
				pool_change(s, credits);
			}
		}
	}
	if (--g_reftk_left <= 0)
	{
		g_reftk_left = max(get_pcvar_num(g_cv_ref_ticket_tick), 1);
		new each = get_pcvar_num(g_cv_ref_tickets);
		for (new s = 1; s <= St_Sides() && each > 0; s++)
		{
			new n = 0;
			for (new i = 1; i <= g_node_n; i++)
			{
				if (g_node_owner[i] == s && node_pays(i))
				{
					n++;
				}
			}
			if (n > 0)
			{
				tickets_change(s, n * each);
			}
		}
	}
	if (--g_zonetk_left <= 0)
	{
		g_zonetk_left = max(get_pcvar_num(g_cv_zone_ticket_tick), 1);
		new each = get_pcvar_num(g_cv_zone_tickets);
		for (new s = 1; s <= St_Sides() && each > 0; s++)
		{
			new n = zones_of(s);
			if (n > 0)
			{
				tickets_change(s, n * each);
			}
		}
	}
}

win_flags()
{
	new f = 0;
	if (get_pcvar_num(g_cv_win_nodes))
	{
		f |= ST_WIN_NODES;
	}
	if (get_pcvar_num(g_cv_win_truck))
	{
		f |= ST_WIN_TRUCK;
	}
	if (get_pcvar_num(g_cv_win_zones))
	{
		f |= ST_WIN_ZONES;
	}
	if (get_pcvar_num(g_cv_win_bld))
	{
		f |= ST_WIN_BUILDINGS;
	}
	if (get_pcvar_num(g_cv_win_wipe) && g_resp_mode == ST_RESPAWN_TICKETS)
	{
		f |= ST_WIN_WIPE;   // the tickets mode only
	}
	return f;
}

/// The win check, once a second of play (13): every goal switched on, held together st_win_hold seconds; the wipe (tickets).
win_tick(Float:now)
{
	new flags = win_flags();
	new hold = max(get_pcvar_num(g_cv_win_hold), 0);
	new wins[ST_SIDES + 1], mask[ST_SIDES + 1];
	for (new s = 1; s <= St_Sides(); s++)
	{
		if (St_Sides() == 2)
		{
			new e = 3 - s;
			mask[s] = St_WinMask(flags, nodes_paying(s), g_node_n, g_truck_placed[e], g_truck_alive[e], zones_of(s), g_zone_n,
				buildings_placed(e), buildings_alive(e), tsm_pool_get(e), side_living(e));
		}
		else
		{
			mask[s] = many_mask(s, flags);
		}
		g_hold[s] = St_HoldStep(g_hold[s], St_GoalsMet(mask[s], flags));
		wins[s] = St_Wins(mask[s], flags, g_hold[s], hold);
	}
	new w = St_WinDecide(wins[1], wins[2]);
	new all = wins[1] | wins[2];
	if (St_Sides() > 2)
	{
		// one side alone with its goals held wins; two or more at once: a draw
		w = 0;
		all = 0;
		for (new s = 1; s <= St_Sides(); s++)
		{
			if (wins[s])
			{
				w = w ? -1 : s;
				all |= wins[s];
			}
		}
	}
	if (w == -1)
	{
		finish(0, all);
		return;
	}
	if (w > 0)
	{
		finish(w, wins[w]);
		return;
	}
	new limit = get_pcvar_num(g_cv_timelimit);
	if (limit > 0 && now - g_play_start >= float(limit) * 60.0)
	{
		if (St_Sides() == 2)
		{
			finish(St_TimeWinner(St_GoalsCount(mask[1], flags), St_GoalsCount(mask[2], flags), zones_of(1), zones_of(2),
				nodes_paying(1), nodes_paying(2), buildings_value(1), buildings_value(2)), ST_WIN_TIME);
			return;
		}
		// the same order of merit, the best so far against each of the others
		new best = 1;
		new bool:tied = false;
		for (new s = 2; s <= St_Sides(); s++)
		{
			new r = St_TimeWinner(St_GoalsCount(mask[best], flags), St_GoalsCount(mask[s], flags), zones_of(best), zones_of(s),
				nodes_paying(best), nodes_paying(s), buildings_value(best), buildings_value(s));
			if (r == 2)
			{
				best = s;
				tied = false;
			}
			else if (r == 0)
			{
				tied = true;
			}
		}
		finish(tied ? 0 : best, ST_WIN_TIME);
	}
}

/// A side's goals with three or four sides: "the enemy's" is every other side that has anyone on it.
many_mask(s, flags)
{
	new bool:placed = true, bool:alive = false, any = 0;
	new bld = 0, standing = 0, tickets = 0, living = 0;
	for (new e = St_NextFoe(s, 0); e; e = St_NextFoe(s, e))
	{
		if (!side_players(e))
		{
			continue;
		}
		new b = buildings_placed(e);
		bld = any ? min(bld, b) : b;   // each of them has built something
		any++;
		placed = placed && g_truck_placed[e];
		alive = alive || g_truck_alive[e];
		standing += buildings_alive(e);
		tickets += max(tsm_pool_get(e), 0);
		living += side_living(e);
	}
	if (!any)
	{
		placed = false;
		tickets = 1;   // nobody to beat: no wipe
	}
	return St_WinMask(flags, nodes_paying(s), g_node_n, placed, alive, zones_of(s), g_zone_n, bld, standing, tickets, living);
}

/* ---- the tickets rules (13.0, st_win_mode 1) ---------------------------------------------------------------------------------- */

/// The countdown: which rules this match has, and the tickets of both sides.
score_begin()
{
	g_rules = get_pcvar_num(g_cv_win_mode) == ST_RULES_SCORE ? ST_RULES_SCORE : ST_RULES_TOTAL;
	new players = 0;
	for (new s = 1; s <= St_Sides(); s++)
	{
		players = max(players, side_players(s));
	}
	g_score_start = St_ScoreStart(get_pcvar_num(g_cv_sc_base), get_pcvar_num(g_cv_sc_per), players);
	g_score_total = max(get_pcvar_num(g_cv_sc_time), 0) * 60;
	g_score_left = g_score_total > 0 ? g_score_total : -1;
	new key[4];
	get_pcvar_string(g_cv_key, key, charsmax(key));
	g_key_zone = (g_rules == ST_RULES_SCORE && key[0] && get_pcvar_num(g_cv_key_w) > 1) ? zone_by_letter(toupper(key[0])) : 0;
	sum_begin();
	g_score_lead = 0;
	g_lead_told = 0.0;
	for (new s = 0; s <= ST_SIDES; s++)
	{
		g_score[s] = g_score_was[s] = g_score_start;
		g_score_debt[s] = g_score_rate[s] = 0;
		g_out[s] = false;
		g_bled[s] = false;
		g_had_barracks[s] = false;
		g_bled_told[s] = g_edge_told[s] = 0.0;
		g_bled_for[s] = g_edge[s] = g_edge_for[s] = 0;
	}
}

/// The first seconds of play: people and bots still come in. Both sides get what they would have begun with, the same for each.
score_joins()
{
	new players = 0;
	for (new s = 1; s <= St_Sides(); s++)
	{
		players = max(players, side_players(s));
	}
	new more = St_ScoreStart(get_pcvar_num(g_cv_sc_base), get_pcvar_num(g_cv_sc_per), players) - g_score_start;
	if (more <= 0)
	{
		return;
	}
	g_score_start += more;
	for (new s = 1; s <= St_Sides(); s++)
	{
		g_score[s] += g_out[s] ? 0 : more;
		g_score_was[s] = g_score[s];
	}
}

/// A side's zones as the bleeding counts them.
zones_worth(side)
{
	return St_ZoneWeight(zones_of(side), g_key_zone > 0 && g_zone_owner[g_key_zone] == side, get_pcvar_num(g_cv_key_w));
}

/// Takes tickets from a side (negative: gives), never below 0.
score_take(side, amount)
{
	if (g_rules == ST_RULES_SCORE && g_phase == ST_PHASE_PLAY && St_IsSide(side))
	{
		g_score[side] = St_PoolAfter(g_score[side], -amount, 0);
	}
}

/// A side's finished barracks that stand (what St_BaseLost counts).
barracks_up(side)
{
	new n = 0;
	for (new b = 1; b <= g_bld_n; b++)
	{
		if (g_bld_side[b] == side && g_bld_alive[b] && g_bld_ready[b] && g_bld_kind[b] == ST_BLD_BARRACKS)
		{
			n++;
		}
	}
	return n;
}

/// The best side by the time limit's order (more tickets, zones, value standing), 0 when the best two are even.
score_best()
{
	new best = 1;
	new bool:tied = false;
	for (new s = 2; s <= St_Sides(); s++)
	{
		new r = St_ScoreBetter(g_score[best], g_score[s], zones_of(best), zones_of(s), buildings_value(best), buildings_value(s));
		if (r == 2)
		{
			best = s;
		}
		tied = r == 0 || (tied && r == 1);
	}
	return tied ? 0 : best;
}

/// The win check of the tickets rules, once a second of play: the bleeding, who is out, the clock.
score_tick(Float:now)
{
	new sides = St_Sides(), secs = floatround(now - g_play_start, floatround_floor), most = 0, reasons = 0, fell = 0;
	if (secs <= ST_SCORE_JOINS)
	{
		score_joins();
		if (secs == ST_SCORE_JOINS)
		{
			log_amx("[STRATEGY] score: %d tickets a side to begin with, %d and %d players.", g_score_start, side_players(1), side_players(2));
		}
	}
	for (new s = 1; s <= sides; s++)
	{
		most = g_out[s] ? most : max(most, zones_worth(s));
	}
	new holder = g_key_zone > 0 ? g_zone_owner[g_key_zone] : 0, leaders = 0;
	for (new s = 1; s <= sides; s++)
	{
		leaders += (!g_out[s] && zones_worth(s) == most) ? 1 : 0;
	}
	holder = (holder > 0 && holder <= sides && !g_out[holder] && get_pcvar_num(g_cv_key_w) > 1) ? holder : 0;
	new against = St_KeyTips(most, holder ? zones_worth(holder) : -1, leaders);
	for (new s = 1; s <= sides; s++)
	{
		g_score_rate[s] = g_out[s] ? 0 : St_BleedRate(secs, get_pcvar_num(g_cv_sc_after), zones_worth(s), s == holder ? most : against, get_pcvar_num(g_cv_sc_bleed));
		g_score_debt[s] += g_score_rate[s];
		new due = St_BleedDue(g_score_debt[s]);
		g_score_debt[s] -= due * 60;
		score_take(s, due);
	}
	new was = g_score_left;
	g_score_left = g_score_total > 0 ? max(g_score_total - secs, 0) : -1;
	for (new s = 1; s <= sides; s++)
	{
		if (g_out[s])
		{
			continue;
		}
		new why = 0, n = barracks_up(s);
		g_had_barracks[s] = g_had_barracks[s] || n > 0;
		if (St_BaseLost(g_truck_placed[s], g_truck_alive[s], n))
		{
			why = ST_WIN_BASE;
		}
		else if (g_score[s] <= 0)
		{
			why = ST_WIN_SCORE;
		}
		else if (sides > 2 && !side_players(s))
		{
			g_out[s] = true;   // of three or four: nobody plays it
		}
		if (why)
		{
			g_out[s] = true;
			reasons |= why;
			fell |= 1 << s;
			log_amx("[STRATEGY] side %d is out: %s, %d s into play (tickets %d, zones %d).", s, why == ST_WIN_BASE ? "its base is destroyed" : "no tickets", secs, g_score[s], zones_of(s));
		}
	}
	new w = St_LastIn(g_out, sides);
	if (w)
	{
		finish(w > 0 ? w : score_best(), reasons);
		return;
	}
	for (new s = 1; s <= sides && fell; s++)
	{
		if (fell & (1 << s))
		{
			new who[48];   // of three or four sides: the others fight on
			side_name(s, who, charsmax(who));
			note(ST_TO_ALL, ST_NK_MATCH, ST_NL_WARN, s, "Out of the match", "", "%s has lost: nobody of it respawns.", who);
		}
	}
	if (g_score_left == 0)
	{
		finish(score_best(), ST_WIN_TIME);
		return;
	}
	score_news(now, was);
}

/// What the sides are told of the score: each thing once, and nothing that goes to and fro more than once a minute.
score_news(Float:now, was_left)
{
	new sides = St_Sides(), mark;
	if (g_key_zone && !g_key_told && now - g_play_start >= 20.0)
	{
		g_key_told = true;
		note(ST_TO_ALL, ST_NK_ZONE, ST_NL_WARN | ST_NF_GOOD, 0, "Key zone", "", "%s (%c) counts as %d zones: who holds it makes the other side lose tickets.", g_zone_name[g_key_zone], g_zone_letter[g_key_zone],
			get_pcvar_num(g_cv_key_w));
	}
	for (new s = 1; s <= sides; s++)
	{
		if (g_out[s])
		{
			continue;
		}
		mark = St_LowMark(g_score_was[s], g_score[s], g_score_start);
		g_score_was[s] = g_score[s];
		if (mark)
		{
			note(ST_TO_SIDE(s), ST_NK_MATCH, mark > 50 ? ST_NL_WARN : ST_NL_ALERT, s, "Tickets low", "", "%d tickets left. At 0 we lose the match: hold zones, stay alive.", g_score[s]);
			score_to_foes(s, "Enemy tickets low", "They have %d tickets left. At 0 they lose the match.", g_score[s]);
			log_amx("[STRATEGY] score: side %d is down to %d tickets, %d s left.", s, g_score[s], g_score_left);
		}
		score_bleeding(s, now);
		score_edge(s, now);
	}
	if (sides == 2)
	{
		new lead = St_ScoreLeader(g_score_lead, g_score[1], g_score[2], max(g_score_start / 20, 5));
		if (lead != g_score_lead && (!g_score_lead || now - g_lead_told >= ST_LEAD_AGAIN))
		{
			if (g_score_lead)
			{
				note(ST_TO_SIDE(lead), ST_NK_MATCH, ST_NL_INFO | ST_NF_GOOD, lead, "We lead", "", "We lead now, %d tickets to %d.", g_score[lead], g_score[3 - lead]);
				note(ST_TO_SIDE(3 - lead), ST_NK_MATCH, ST_NL_WARN, lead, "Lead lost", "", "They lead now, %d tickets to our %d.", g_score[lead], g_score[3 - lead]);
				log_amx("[STRATEGY] score: side %d leads now, %d to %d.", lead, g_score[1], g_score[2]);
			}
			g_score_lead = lead;
			g_lead_told = now;
		}
	}
	mark = g_score_total > 0 ? St_TimeMark(was_left, g_score_left, g_score_total) : 0;
	for (new s = 1; s <= sides && mark; s++)
	{
		new foe = foe_of(s);
		note(ST_TO_SIDE(s), ST_NK_MATCH, ST_NL_WARN, 0, mark == 1 ? "One minute left" : (mark == 5 ? "Five minutes left" : "Ten minutes left"), "",
			"We have %d tickets, they have %d. When time runs out the side with more wins.", g_score[s], g_score[foe]);
	}
}

/// A line to each side that fights this one. fmt has one number.
score_to_foes(side, const title[], const fmt[], number)
{
	new line[128];
	formatex(line, charsmax(line), fmt, number);
	for (new foe = St_NextFoe(side, 0); foe; foe = St_NextFoe(side, foe))
	{
		note_to(ST_TO_SIDE(foe), ST_NK_MATCH, ST_NL_INFO | ST_NF_GOOD, side, title, "", line);
	}
}

/// The bleeding begins or ends: said once it has lasted a few seconds, at most once a minute to a side.
score_bleeding(side, Float:now)
{
	new bool:on = g_score_rate[side] > 0;
	if (on == g_bled[side])
	{
		g_bled_for[side] = 0;
		return;
	}
	if (++g_bled_for[side] < ST_BLEED_SETTLES || (g_bled_told[side] > 0.0 && now - g_bled_told[side] < ST_BLEED_AGAIN))
	{
		return;
	}
	g_bled[side] = on;
	g_bled_for[side] = 0;
	g_bled_told[side] = now;
	if (on)
	{
		new foe = foe_of(side);
		if (g_key_zone && g_zone_owner[g_key_zone] == foe && zones_of(foe) <= zones_of(side))
		{
			note(ST_TO_SIDE(side), ST_NK_ZONE, ST_NL_WARN, side, "Losing tickets", "", "They hold the key zone, %s (%c): we lose %d tickets a minute. Take it.", g_zone_name[g_key_zone],
				g_zone_letter[g_key_zone], g_score_rate[side]);
			return;
		}
		note(ST_TO_SIDE(side), ST_NK_ZONE, ST_NL_WARN, side, "Losing tickets", "", "They hold more zones (%d to our %d): we lose %d tickets a minute. Take one.",
			zones_of(foe_of(side)), zones_of(side), g_score_rate[side]);
	}
	else
	{
		note(ST_TO_SIDE(side), ST_NK_ZONE, ST_NL_INFO | ST_NF_GOOD, side, "Tickets hold", "", "Our zones count as much as theirs: our tickets no longer run down.");
	}
}

/// A side's base one step from the end: the truck gone, or no barracks. Said to both sides as it comes to that, and to the side again while enemies stand there.
score_edge(side, Float:now)
{
	new n = barracks_up(side), how = St_BaseEdge(g_truck_placed[side], g_truck_alive[side], n, g_had_barracks[side]);
	new edge = how == 1 ? 100 + n : how * 100;   // 100 and the barracks left, or 200
	if (edge != g_edge[side])
	{
		if (edge && ++g_edge_for[side] < 3)
		{
			return;   // after the news of the loss itself
		}
		new bool:worse = !g_edge[side] || edge < g_edge[side] || edge == 200;
		g_edge[side] = edge;
		g_edge_for[side] = 0;
		if (!edge || !worse)
		{
			return;
		}
		g_edge_told[side] = now;
		log_amx("[STRATEGY] score: side %d's base is near its end: truck %d, barracks %d.", side, g_truck_alive[side], n);
		if (how == 2)
		{
			note(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_ALERT, side, "Guard the truck", "", "No barracks stands. If our command truck falls too, we lose the match.");
			score_to_foes(side, "Their truck is left", "They have %d barracks: destroy their command truck and we win.", n);
		}
		else if (n == 1)
		{
			note(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_ALERT, side, "Last barracks", "", "Our truck is gone. If our last barracks falls too, we lose the match.");
			score_to_foes(side, "One barracks left", "Their truck is gone. Destroy their last barracks (%d) and we win.", n);
		}
		else
		{
			note(ST_TO_SIDE(side), ST_NK_TRUCK, ST_NL_ALERT, side, "Guard the barracks", "", "Our truck is gone. If our %d barracks fall too, we lose the match.", n);
			score_to_foes(side, "Now their barracks", "Their truck is gone. Destroy their %d barracks and we win.", n);
		}
		return;
	}
	g_edge_for[side] = 0;
	if ((edge != 101 && edge != 200) || now - g_edge_told[side] < ST_EDGE_AGAIN)
	{
		return;
	}
	new ent = edge == 200 ? g_truck_ent[side] : 0;
	for (new b = 1; b <= g_bld_n && !ent; b++)
	{
		if (g_bld_side[b] == side && g_bld_alive[b] && g_bld_ready[b] && g_bld_kind[b] == ST_BLD_BARRACKS)
		{
			ent = g_bld_ent[b];
		}
	}
	if (ent <= 0 || !pev_valid(ent))
	{
		return;
	}
	new Float:at[3], Float:o[3], foes = 0, maxp = get_maxplayers();
	pev(ent, pev_origin, at);
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (is_user_alive(id) && St_IsFoe(side, side_of(id)))
		{
			pev(id, pev_origin, o);
			foes += get_distance_f(at, o) <= ST_EDGE_REACH ? 1 : 0;
		}
	}
	if (foes)
	{
		g_edge_told[side] = now;
		note(ST_TO_SIDE(side), ST_NK_ATTACK, ST_NL_ALERT, side, "Defend or lose", "", "Enemies at our %s (%d): if it falls, we lose the match.", edge == 200 ? "command truck" : "last barracks", foes);
	}
}

/// Why a match by tickets ended, for the last line; the numbers are the winner's tickets first (side 1's in a draw).
score_why(winner, reasons, out[], len)
{
	new a = winner ? winner : 1, b = foe_of(a);
	if (reasons & ST_WIN_BASE)
	{
		formatex(out, len, "the other side's base is destroyed (tickets %d to %d)", g_score[a], g_score[b]);
	}
	else if (reasons & ST_WIN_SCORE)
	{
		formatex(out, len, "the other side ran out of tickets (%d to %d)", g_score[a], g_score[b]);
	}
	else if (reasons & ST_WIN_TIME)
	{
		formatex(out, len, "time is up, %d tickets to %d", g_score[a], g_score[b]);
	}
	else
	{
		copy(out, len, "the match was ended by the server");
	}
}

/// amx_st_score <side> <amount>: match tickets given or taken by hand.
public cmd_score(id, level, cid)
{
	if (!cmd_access(id, level, cid, 3))
	{
		return PLUGIN_HANDLED;
	}
	new arg[16];
	read_argv(1, arg, charsmax(arg));
	new side = str_to_num(arg);
	read_argv(2, arg, charsmax(arg));
	if (!St_IsSide(side) || !g_active || g_rules != ST_RULES_SCORE || g_phase != ST_PHASE_PLAY)
	{
		console_print(id, "[STRATEGY] The side is 1 or 2, in a match by tickets (st_win_mode 1).");
		return PLUGIN_HANDLED;
	}
	score_take(side, -str_to_num(arg));
	console_print(id, "[STRATEGY] Side %d has %d match ticket(s).", side, g_score[side]);
	return PLUGIN_HANDLED;
}

/* ---- the match's summary (13.4) ------------------------------------------------------------------------------------------------- */

/// Where a side's people came back in the match (log): at a point of the side, a held zone, beside the squad's leader, beside a bot of the squad.
back_log()
{
	for (new s = 1; s <= ST_SIDES; s++)
	{
		if (g_back_n[s][0] + g_back_n[s][1] + g_back_n[s][2] + g_back_n[s][3])
		{
			log_amx("[STRATEGY] side %d, its people came back: %d at a point, %d at a zone, %d beside their squad's leader, %d beside a bot of their squad.",
				s, g_back_n[s][0], g_back_n[s][1], g_back_n[s][2], g_back_n[s][3]);
		}
		arrayset(g_back_n[s], 0, 4);
	}
}

sum_begin()
{
	g_sum_sent = g_key_told = false;
	arrayset(g_sum_kills, 0, ST_SLOTS);
	arrayset(g_sum_deaths, 0, ST_SLOTS);
	arrayset(g_sum_zones, 0, ST_SLOTS);
	for (new s = 0; s <= ST_SIDES; s++)
	{
		g_sum_skills[s] = g_sum_blds[s] = g_sum_vehs[s] = 0;
	}
}

sum_death(victim, killer)
{
	g_sum_deaths[victim]++;
	if (killer > 0 && killer < ST_SLOTS && killer != victim && is_user_connected(killer) && St_IsFoe(side_of(killer), side_of(victim)))
	{
		g_sum_kills[killer]++;
		g_sum_skills[side_of(killer)]++;
	}
}

/// A zone was taken: everybody of the side who stands in it took it.
sum_zone(z, side)
{
	new maxp = get_maxplayers(), Float:o[3];
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (!is_user_alive(id) || side_of(id) != side)
		{
			continue;
		}
		pev(id, pev_origin, o);
		o[2] = g_zone_org[z][2];
		g_sum_zones[id] += get_distance_f(o, g_zone_org[z]) <= g_zone_rad[z] ? 1 : 0;
	}
}

public st_vehicle_destroyed(ent, type, side, killer)
{
	#pragma unused ent, type, killer
	if (g_active && g_phase == ST_PHASE_PLAY && St_IsSide(side))
	{
		g_sum_vehs[side]++;
	}
}

/// How many of his side stand before him, plus one.
sum_rank(id)
{
	new mine = St_SummaryPoints(g_sum_kills[id], g_sum_zones[id]), side = side_of(id), rank = 1, maxp = get_maxplayers();
	for (new p = 1; p <= maxp && p < ST_SLOTS; p++)
	{
		if (p == id || !is_user_connected(p) || side_of(p) != side)
		{
			continue;
		}
		new his = St_SummaryPoints(g_sum_kills[p], g_sum_zones[p]);
		rank += (his > mine || (his == mine && (g_sum_deaths[p] < g_sum_deaths[id] || (g_sum_deaths[p] == g_sum_deaths[id] && p < id)))) ? 1 : 0;
	}
	return rank;
}

/// The match's end is over: a summary still up goes (its head with no seconds and no sides).
sum_over()
{
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp; id++)
	{
		if (!note_has(id))
		{
			continue;
		}
		engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_note, Float:{0.0, 0.0, 0.0}, id);
		write_byte(NOTE_OP_SUMMARY);
		write_byte(0);
		write_byte(0);
		write_byte(0);
		write_byte(g_rules);
		write_byte(0);
		w_note_short(0);
		write_byte(0);
		message_end();
	}
}

/// To every H9 screen, once a match: who won and why, each side's numbers, his own, and the best three of each side.
sum_send(winner, const why[])
{
	if (g_sum_sent || get_pcvar_num(g_cv_sum) < 1)
	{
		return;
	}
	g_sum_sent = true;
	new sides = St_Sides(), maxp = min(get_maxplayers(), ST_SLOTS - 1), top[ST_SIDES + 1][3];
	new secs = clamp(floatround(get_gametime() - g_play_start), 0, 32767), hold = clamp(St_EndHold(get_pcvar_num(g_cv_end_time)), 12, 60);
	new line[96];
	copy(line, charsmax(line), why);
	for (new id = 1; id <= maxp; id++)
	{
		new s = is_user_connected(id) ? side_of(id) : 0;
		new r = St_IsSide(s) ? sum_rank(id) : 99;
		if (r <= 3)
		{
			top[s][r - 1] = id;
		}
	}
	for (new s = 1; s <= sides; s++)
	{
		log_amx("[STRATEGY] summary: side %d tickets %d, zones %d, kills %d, buildings lost %d, vehicles lost %d; best %d %d %d.", s, g_score[s], zones_of(s), g_sum_skills[s], g_sum_blds[s], g_sum_vehs[s],
			top[s][0], top[s][1], top[s][2]);
	}
	for (new id = 1; id <= maxp; id++)
	{
		if (!note_has(id))
		{
			continue;
		}
		new own = side_of(id);
		engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_note, Float:{0.0, 0.0, 0.0}, id);
		write_byte(NOTE_OP_SUMMARY);
		write_byte(0);                    // the head
		write_byte(St_IsSide(winner) ? winner : 0);
		write_byte(St_IsSide(own) ? own : 0);
		write_byte(g_rules);
		write_byte(hold);
		w_note_short(secs);
		write_byte(sides);
		for (new s = 1; s <= sides; s++)
		{
			w_note_short(clamp(g_score[s], 0, 32767));
			write_byte(clamp(zones_of(s), 0, 255));
			w_note_short(clamp(g_sum_skills[s], 0, 32767));
			write_byte(clamp(g_sum_blds[s], 0, 255));
			write_byte(clamp(g_sum_vehs[s], 0, 255));
		}
		write_byte(clamp(g_sum_kills[id], 0, 255));
		write_byte(clamp(g_sum_deaths[id], 0, 255));
		write_byte(clamp(g_sum_zones[id], 0, 255));
		write_byte(St_IsSide(own) ? clamp(sum_rank(id), 1, 255) : 0);
		write_byte(St_IsSide(own) ? clamp(side_players(own), 0, 255) : 0);
		write_string(line);
		message_end();
		for (new s = 1; s <= sides; s++)
		{
			engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_note, Float:{0.0, 0.0, 0.0}, id);
			write_byte(NOTE_OP_SUMMARY);
			write_byte(s);                // that side's best
			new n = 0;
			while (n < 3 && top[s][n])
			{
				n++;
			}
			write_byte(n);
			for (new i = 0; i < n; i++)
			{
				new p = top[s][i], who[32];
				get_user_name(p, who, charsmax(who));
				write_byte(clamp(g_sum_kills[p], 0, 255));
				write_byte(clamp(g_sum_deaths[p], 0, 255));
				write_byte(clamp(g_sum_zones[p], 0, 255));
				write_byte(p == id ? 1 : 0);
				write_string(who);
			}
			message_end();
		}
	}
}

/// The match is decided: the forward, the word, and the winner to ts_matchmode.
finish(winner, reasons)
{
	if (g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		return;
	}
	close_votes();
	set_phase(ST_PHASE_END);
	if (g_fw_won != -1)
	{
		new ret;
		ExecuteForward(g_fw_won, ret, winner, reasons);
	}
	new why[128];
	g_end_reasons = reasons;
	if (g_rules == ST_RULES_SCORE)
	{
		score_why(winner, reasons, why, charsmax(why));
	}
	else
	{
		reasons_text(reasons, why, charsmax(why));
	}
	if (winner)
	{
		new who[48];
		side_name(winner, who, charsmax(who));
		strtoupper(who);
		// each side its own news: the winners' victory, the losers' defeat; anyone else the line
		new line[192];
		formatex(line, charsmax(line), g_rules == ST_RULES_SCORE ? "%s %s: %s." : "%s %s THE WASTELAND: %s.", who,
			g_rules == ST_RULES_SCORE ? (plural_name(who) ? "WIN" : "WINS") : (plural_name(who) ? "HOLD" : "HOLDS"), why);
		new maxp = get_maxplayers();
		for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
		{
			if (!is_human(id))
			{
				continue;
			}
			new s = side_of(id);
			if (s == winner)
			{
				note_one(id, ST_NK_MATCH, ST_NL_ALERT | ST_NF_GOOD, winner, "Victory", "", line);
			}
			else if (St_IsFoe(winner, s))
			{
				note_one(id, ST_NK_MATCH, ST_NL_ALERT, winner, "Defeat", "", line);
			}
			else
			{
				note_one(id, ST_NK_MATCH, ST_NL_WARN, winner, "Match over", "", line);
			}
		}
	}
	else
	{
		note(ST_TO_ALL, ST_NK_MATCH, ST_NL_WARN, 0, "Draw", "", "A draw: %s.", why);
	}
	log_amx("[STRATEGY] match over on %s: winner %d (%s).", g_mapname, winner, why);
	sum_send(winner, why);
	// 2.5: the win is held st_end_time seconds before ts_matchmode takes the match back. Nothing is built, earned or damaged outside
	// play already; the respawn waves stop here, so the dead wait for the lobby.
	new hold = St_EndHold(get_pcvar_num(g_cv_end_time));
	g_end_winner = winner;
	if (hold <= 0)
	{
		tsm_end_round(winner);
		return;
	}
	for (new s = 1; s <= St_Sides(); s++)
	{
		tsm_wave_seconds(s, -1.0);
	}
	g_end_at = get_gametime() + float(hold);
	remove_task(ST_TASK_ENDHOLD);
	set_task(float(hold), "task_end_hold", ST_TASK_ENDHOLD);
	end_count(get_gametime());
}

/// st_end_time is over: the decided winner goes to ts_matchmode, unless it ended the round itself meanwhile (tsm_round_end took the task).
public task_end_hold()
{
	tsm_hud_count("", 0);
	if (g_active && g_phase == ST_PHASE_END && tsm_state() == TSM_ST_LIVE)
	{
		tsm_end_round(g_end_winner);
	}
}

/// Whether a side's name is a plural (Insurrectionists WIN, MSR WINS): it ends in a single s.
bool:plural_name(const who[])
{
	new n = strlen(who);
	return n > 2 && (who[n - 1] == 'S' || who[n - 1] == 's') && who[n - 2] != 'S' && who[n - 2] != 's';
}

/// Nobody is hurt any more once the match is decided: the panel covers the screen, and the round itself runs on for st_end_time.
public fw_end_damage(id)
{
	return (g_active && g_phase == ST_PHASE_END) ? HAM_SUPERCEDE : HAM_IGNORED;
}

/// The hold's count on the match bar: who won, and when the match ends.
end_count(Float:now)
{
	new text[64];
	if (St_IsSide(g_end_winner))
	{
		new who[40];
		side_name(g_end_winner, who, charsmax(who));
		strtoupper(who);
		new how[24];
		if (g_rules == ST_RULES_SCORE)
		{
			copy(how, charsmax(how), (g_end_reasons & ST_WIN_BASE) ? " BY THEIR BASE" : ((g_end_reasons & ST_WIN_SCORE) ? " ON TICKETS" : ((g_end_reasons & ST_WIN_TIME) ? " ON TIME" : "")));
		}
		if (strlen(who) + strlen(how) > 36)
		{
			how[0] = EOS;   // the bar's line is 63 characters, and it ends with the seconds
		}
		formatex(text, charsmax(text), "%s %s%s -- MATCH ENDS IN {s}", who, plural_name(who) ? "WIN" : "WINS", how);
	}
	else
	{
		copy(text, charsmax(text), "DRAW -- MATCH ENDS IN {s}");
	}
	tsm_hud_count(text, max(floatround(g_end_at - now, floatround_ceil), 1));
}

/* ---- the lobby (2.1) ------------------------------------------------------------------------------------------------------------ */

/// Each second of the lobby: the match begins once St_LobbyWait says nothing is missing; the warmup bar says what it waits for.
lobby_tick(Float:now)
{
	new humans[ST_SIDES + 1], bots[ST_SIDES + 1];
	new maxp = get_maxplayers(), decided = 0, undecided = 0;
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id))
		{
			undecided += (is_user_connecting(id) && !is_user_bot(id)) ? 1 : 0;
			continue;
		}
		new s = side_of(id);
		if (St_IsSide(s))
		{
			if (is_user_bot(id))
			{
				bots[s]++;
			}
			else
			{
				humans[s]++;
				decided++;
			}
		}
		else if (!is_user_bot(id))
		{
			undecided++;
		}
	}
	new min = get_pcvar_num(g_cv_lobby_min);
	new left = floatround(g_lobby_end - now, floatround_ceil);
	new soon = St_LobbyLeft(left, get_pcvar_num(g_cv_lobby_soon), decided, undecided);
	if (soon < left)
	{
		left = soon;
		g_lobby_end = now + float(soon);   // who comes in later finds it as short
	}
	// the vote for the next map comes first: its menu stood over the commander vote and the first minute of a match that then changed map
	new bool:voting = rtv_vote_running() != 0;
	if (voting && left < 5)
	{
		left = 5;
		g_lobby_end = now + 5.0;
	}
	new wait = St_LobbyWait(left, humans[1], bots[1], humans[2], bots[2], min);
	new short_side = wait == ST_LOBBY_SIDE1 ? 1 : 2;
	if (St_Sides() > 2)
	{
		// the same order: the clock, then anybody at all, then the first side that is short
		new people = 0;
		for (new s = 1; s <= St_Sides(); s++)
		{
			people += humans[s];
		}
		wait = left > 0 ? ST_LOBBY_TIME : (people < 1 ? ST_LOBBY_HUMAN : ST_LOBBY_GO);
		for (new s = 1; wait == ST_LOBBY_GO && s <= St_Sides(); s++)
		{
			if (!St_LobbySideOk(humans[s], bots[s], min))
			{
				wait = ST_LOBBY_SIDE1;
				short_side = s;
			}
		}
	}
	new line[48], who[32];
	switch (wait)
	{
		case ST_LOBBY_GO:
		{
			copy(line, charsmax(line), "THE MATCH BEGINS");
		}
		case ST_LOBBY_TIME:
		{
			if (voting)
			{
				copy(line, charsmax(line), "VOTE FOR THE NEXT MAP FIRST");
			}
			else
			{
				formatex(line, charsmax(line), "THE MATCH BEGINS IN %d s", left);
			}
		}
		case ST_LOBBY_HUMAN:
		{
			copy(line, charsmax(line), "WAITING FOR SOMEBODY TO PICK A SIDE");
		}
		default:
		{
			side_name(short_side, who, charsmax(who));
			strtoupper(who);
			formatex(line, charsmax(line), "%d MORE ON %s", max(min, 1) - (humans[short_side] + bots[short_side]), who);
		}
	}
	tsm_hud_line(line);
	lobby_bar(line);
	if (wait == ST_LOBBY_GO)
	{
		begin_from_lobby(0);
	}
}

/*
 * The warmup bar in the lobby: the lobby's line where ts_matchmode's bar (its "tsm.bar" status) would say what its own ready-up waits
 * for, which never begins a Strategy match. Sent each second of the lobby to every game that draws the bar: ts_matchmode sends its
 * own text only when it changes, so the lobby's stays up, and comes back within the second when it does.
 */
lobby_bar(const line[])
{
	new text[96];
	formatex(text, charsmax(text), "STRATEGY LOBBY^n%s", line);
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (is_user_connected(id) && !is_user_bot(id))
		{
			h9vgui_status(id, "tsm.bar", text, 186, 116, 255, -1);
		}
	}
}

/*
 * A running match with nobody on either side, bots included (a server left empty, a match forced live with none), for
 * ST_EMPTY_SECONDS: ts_matchmode's own match is cancelled (amx_match_cancel: back to warmup, the map kept, no map vote), and the next
 * tick takes Strategy back to its lobby. ts_matchmode would end such a run as lost after tsm_end_watchdog seconds, a match end.
 */
empty_watch(Float:now)
{
	new st = tsm_state();
	if (g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY || (st != TSM_ST_FREEZE && st != TSM_ST_LIVE))
	{
		g_empty_since = 0.0;
		return;
	}
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp; id++)
	{
		if (is_user_connected(id))
		{
			new s = tsm_side_of(id);
			if (St_IsSide(s))
			{
				g_empty_since = 0.0;
				return;
			}
		}
	}
	if (g_empty_since <= 0.0)
	{
		g_empty_since = now;
		return;
	}
	if (now - g_empty_since >= ST_EMPTY_SECONDS)
	{
		g_empty_since = 0.0;
		log_amx("[STRATEGY] nobody on either side on %s: the match is cancelled, back to the lobby.", g_mapname);
		server_cmd("amx_match_cancel");
		server_exec();
	}
}

/*
 * The lobby is over: ts_matchmode begins the match as an admin's amx_match_start would (its round start opens the vote,
 * tsm_round_start). Only from its warmup or ready-up with no match halted there (that one resumes by itself). by: the admin who cut
 * it short.
 */
bool:begin_from_lobby(by)
{
	new st = tsm_state();
	if ((st != TSM_ST_WARMUP && st != TSM_ST_READYUP) || tsm_match_running())
	{
		return false;
	}
	server_cmd("amx_match_start");
	server_exec();
	if (tsm_state() != TSM_ST_FREEZE && tsm_state() != TSM_ST_LIVE)
	{
		return false;
	}
	log_amx("[STRATEGY] the lobby is over on %s%s.", g_mapname, by ? " (amx_st_start)" : "");
	return true;
}

reasons_text(reasons, out[], len)
{
	out[0] = 0;
	if (reasons & ST_WIN_NODES)
	{
		add(out, len, "every node refined, ");
	}
	if (reasons & ST_WIN_TRUCK)
	{
		add(out, len, "the command truck destroyed, ");
	}
	if (reasons & ST_WIN_ZONES)
	{
		add(out, len, "every zone held, ");
	}
	if (reasons & ST_WIN_BUILDINGS)
	{
		add(out, len, "every building destroyed, ");
	}
	if (reasons & ST_WIN_WIPE)
	{
		add(out, len, "the enemy wiped out, ");
	}
	if (reasons & ST_WIN_TIME)
	{
		add(out, len, "the time limit, ");
	}
	new n = strlen(out);
	if (n >= 2)
	{
		out[n - 2] = 0;
	}
	else
	{
		copy(out, len, "the match was ended by the server");
	}
}

/* ---- respawning (11) ------------------------------------------------------------------------------ */

barracks_ready(side)
{
	new n = 0;
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		if (g_sp_used[h] && g_sp_side[h] == side && g_sp_kind[h] == ST_SPAWN_BARRACKS && g_sp_ready[h])
		{
			n++;
		}
	}
	return n;
}

bool:can_respawn(side)
{
	if (!St_IsSide(side) || g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		return false;
	}
	if (get_pcvar_num(g_cv_base_respawn) != 0 && g_phase < ST_PHASE_PLAY)
	{
		return true;   // before play: the base, free
	}
	if (g_rules == ST_RULES_SCORE && g_out[side])
	{
		return false;   // of three or four sides: this one has lost
	}
	return St_RespawnOpen(g_resp_mode, St_CanRespawn(barracks_supplied(side), false), g_pool[side], respawn_least(side));
}

bool:spawn_usable(h, side)
{
	if (h < 1 || h > ST_MAX_SPAWNS || !g_sp_used[h] || g_sp_side[h] != side || g_sp_stock[h] == 0)
	{
		return false;
	}
	return St_SpawnUsable(g_sp_kind[h], g_sp_ready[h], barracks_ready(side));
}

/// A zone's letter for a line of text; a zone a plugin registered has none.
zone_let(z)
{
	return g_zone_letter[z] ? g_zone_letter[z] : '?';
}

/// The zone a spawn choice stands for, 0 when it is a spawn point (or nothing).
choice_zone(c)
{
	return (c > ST_SPAWN_ZONES && c <= ST_SPAWN_ZONES + ST_MAX_ZONES) ? c - ST_SPAWN_ZONES : 0;
}

/// Whether a person of a side may pick handle h now: a usable spawn point, or a zone that is open.
bool:pick_usable(id, h, side)
{
	if (h == ST_SPAWN_LEADER)
	{
		new lead;
		return st_party_back(id, lead) == ST_PBK_OPEN;
	}
	new z = choice_zone(h);
	return z ? (zone_why(z, side) == ST_ZSW_OPEN) : spawn_usable(h, side);
}

/// The ready barracks with supplies nearest a place: it pays for who comes back there, and takes him when the place cannot. 0 none.
barracks_near(const Float:at[3], side)
{
	new best = 0, Float:near = 0.0;
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		if (!g_sp_used[h] || g_sp_side[h] != side || g_sp_kind[h] != ST_SPAWN_BARRACKS || !g_sp_ready[h] || g_sp_stock[h] == 0)
		{
			continue;
		}
		new Float:d = get_distance_f(g_sp_org[h], at);
		if (!best || d < near)
		{
			best = h;
			near = d;
		}
	}
	return best;
}

/// Where a player of a side respawns: his choice while it is usable, else the side's first ready barracks; 0 nowhere. A zone: the barracks that pays.
spawn_for(id, side)
{
	new c = g_spawn_choice[id];
	if (choice_zone(c))
	{
		return barracks_near(g_zone_org[choice_zone(c)], side);
	}
	new lead;
	if (c == ST_SPAWN_LEADER && st_party_back(id, lead) == ST_PBK_OPEN)
	{
		new Float:at[3];
		pev(lead, pev_origin, at);
		return barracks_near(at, side);
	}
	if (c && spawn_usable(c, side))
	{
		return c;
	}
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		if (g_sp_used[h] && g_sp_side[h] == side && g_sp_kind[h] == ST_SPAWN_BARRACKS && g_sp_ready[h] && g_sp_stock[h] != 0)
		{
			return h;
		}
	}
	return 0;
}

/// A side's waves on or off as its barracks stand or fall: tsm_wave_seconds -1 stops its timer, its dead wait.
respawn_update(side)
{
	if (!St_IsSide(side) || g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		return;
	}
	new bool:open = can_respawn(side);
	if (open == g_resp_open[side])
	{
		return;
	}
	g_resp_open[side] = open;
	tsm_wave_seconds(side, open ? get_pcvar_float(g_cv_resp_wave) : -1.0);
	g_wave_next[side] = 0.0;
	if (g_fw_resp != -1)
	{
		new ret;
		ExecuteForward(g_fw_resp, ret, side, open);
	}
	if (open)
	{
		note(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NF_GOOD, side, "Respawns back", "", "Your side respawns again.");
	}
	else if (g_rules == ST_RULES_SCORE && g_out[side])
	{
		note(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "No respawns", "", "Your side has lost: nobody respawns until the match ends.");
	}
	else if (!barracks_ready(side))
	{
		note(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "No respawns", "", "Your side has no barracks: nobody respawns until one is built.");
	}
	else if (!barracks_supplied(side))
	{
		note(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "No respawns", "", "Your barracks have no supplies: nobody respawns until a truck brings some.");
	}
	else
	{
		note(ST_TO_SIDE(side), ST_NK_RESPAWN, ST_NL_ALERT, side, "No respawns", "", "Your side cannot pay for a respawn (%d credits): nobody respawns until money comes in.", respawn_cost());
	}
}

public ev_death()
{
	new victim = read_data(2);
	if (g_active && victim > 0 && victim < ST_SLOTS && g_phase >= ST_PHASE_VOTE)
	{
		g_was_dead[victim] = true;
		if (g_phase == ST_PHASE_PLAY)
		{
			score_take(side_of(victim), max(get_pcvar_num(g_cv_sc_death), 0));
			sum_death(victim, read_data(1));
		}
	}
}

/*
 * A player armed by ts_matchmode: at the round going live (left where the core put him) or after a wave (moved to his spawn
 * point). The core placed the wave on its own spawn tiers a moment before; this is the last word.
 */
public tsm_armed(id)
{
	if (!g_active || id < 1 || id >= ST_SLOTS || g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		return;
	}
	if (!g_was_dead[id])
	{
		return;
	}
	g_was_dead[id] = false;
	new side = side_of(id);
	if (side < 1 || (g_phase < ST_PHASE_PLAY && get_pcvar_num(g_cv_base_respawn)))
	{
		return;   // before play: the base, where ts_matchmode put him
	}
	new h = spawn_for(id, side);
	new cost = (get_gametime() < g_free_until[id] || (h && g_sp_free[h])) ? 0 : respawn_price(id);
	g_free_until[id] = 0.0;
	if (!h || (cost > 0 && g_pool[side] < cost))
	{
		if (!h)
		{
			if (barracks_ready(side))
			{
				note(id, ST_NK_RESPAWN, ST_NL_WARN | ST_NF_PERSONAL, 0, "Waiting", "", "Your barracks have no supplies: you wait until a truck brings some.");
			}
			else
			{
				note(id, ST_NK_RESPAWN, ST_NL_WARN | ST_NF_PERSONAL, 0, "Waiting", "", "Your side has no barracks: you wait until one is built.");
			}
		}
		else
		{
			note(id, ST_NK_RESPAWN, ST_NL_WARN | ST_NF_PERSONAL, 0, "Waiting", "", "Your side cannot pay for your respawn (%d credits): you wait.", cost);
		}
		// Not killed again: that silent kill (no death message) looped a player who had been revived anyway. He stays where the
		// core put him; the side's waves are off while it cannot respawn anyone (respawn_update).
		g_was_dead[id] = true;
		respawn_update(side);
		return;
	}
	if (cost > 0)
	{
		pool_change(side, -cost);
	}
	new lead = 0, bool:beside = !is_user_bot(id) && g_spawn_choice[id] == ST_SPAWN_LEADER;
	if (beside && !(st_party_back(id, lead) == ST_PBK_OPEN && place_at_leader(id, lead)))
	{
		beside = false;
		note(id, ST_NK_RESPAWN, ST_NL_WARN | ST_NF_PERSONAL, 0, "Not at your squad", "", "It could not take you just now: you are at the barracks.");
	}
	new bool:bot = bool:is_user_bot(id), z = bot ? st_ai_zone(id) : choice_zone(g_spawn_choice[id]);
	new way = beside ? (is_user_bot(lead) ? 3 : 2) : (z ? 1 : 0);
	if (!beside && (!z || !(bot ? zone_opens(z, side) : (zone_why(z, side) == ST_ZSW_OPEN)) || !place_at_zone(id, z)))
	{
		place_player(id, h);
		way = 0;
		if (z && !bot)
		{
			note(id, ST_NK_RESPAWN, ST_NL_WARN | ST_NF_PERSONAL, 0, "Zone closed", "", "Zone %c could not take you: you are at the barracks nearest it.", zone_let(z));
		}
	}
	if (!bot && St_IsSide(side))
	{
		g_back_n[side][way]++;
	}
	g_home[id] = side;   // where the wave puts him is his place: home_update has no say in it
	if (g_sp_stock[h] > 0)
	{
		g_sp_stock[h]--;   // at once, so that a whole wave cannot take more than is there
		new ret;
		ExecuteForward(g_fw_supply, ret, h);
		if (!g_sp_stock[h])
		{
			respawn_update(side);
		}
	}
}

/**
 * A free place to stand for a player at a point or near it: the point itself, then rings round it (56 units each, 9 of them), each place
 * taken on its own floor (uneven ground is no reason to refuse it), with no wall or building between it and the point, and not on top of
 * anybody.
 * out: his origin there. false: none, out is left alone.
 */
bool:stand_near(id, const Float:from[3], Float:out[3], rings = 9, first = 0)
{
	if (!first && hull_free(id, from))
	{
		out[0] = from[0];
		out[1] = from[1];
		out[2] = from[2];
		return true;
	}
	new Float:a[3], Float:b[3], Float:eye[3], tr = create_tr2(), bool:ok = false;
	eye[0] = from[0];
	eye[1] = from[1];
	eye[2] = from[2] + 24.0;
	for (new ring = first; ring <= rings && !ok; ring++)
	{
		new n = ring ? min(ring * 8, 28) : 1;
		for (new k = 0; k < n && !ok; k++)
		{
			new Float:turn = 360.0 / float(n) * float(k) + float(id * 47 % 360);   // not everybody the same way round
			a[0] = from[0] + floatcos(turn, degrees) * 56.0 * float(ring);
			a[1] = from[1] + floatsin(turn, degrees) * 56.0 * float(ring);
			a[2] = from[2] + 44.0;
			b[0] = a[0];
			b[1] = a[1];
			b[2] = from[2] - 160.0;
			engfunc(EngFunc_TraceHull, a, b, DONT_IGNORE_MONSTERS, HULL_HUMAN, id, tr);
			new Float:frac, Float:up[3], hit = get_tr2(tr, TR_pHit);
			get_tr2(tr, TR_flFraction, frac);
			get_tr2(tr, TR_vecPlaneNormal, up);
			if (get_tr2(tr, TR_StartSolid) || get_tr2(tr, TR_AllSolid) || frac >= 1.0 || up[2] < 0.7)
			{
				continue;
			}
			if (hit > 0 && pev_valid(hit) && pev(hit, pev_solid) != SOLID_BSP)
			{
				continue;   // a man's head or a vehicle's roof
			}
			get_tr2(tr, TR_vecEndPos, a);
			a[2] += 1.0;
			if ((ring == 0 || way_clear(id, eye, a)) && hull_free(id, a))
			{
				out[0] = a[0];
				out[1] = a[1];
				out[2] = a[2];
				ok = true;
			}
		}
	}
	free_tr2(tr);
	return ok;
}

/// Whether nothing that keeps people out stands between two points: no world, door or building. Other players and vehicles do not count.
bool:way_clear(id, const Float:from[3], const Float:to[3])
{
	new Float:a[3], tr = create_tr2(), bool:ok = false, skip = id;
	a[0] = from[0];
	a[1] = from[1];
	a[2] = from[2];
	engfunc(EngFunc_TraceLine, a, to, IGNORE_MONSTERS, id, tr);
	new Float:frac;
	get_tr2(tr, TR_flFraction, frac);
	if (frac >= 1.0 && !get_tr2(tr, TR_StartSolid) && !get_tr2(tr, TR_AllSolid))
	{
		ok = true;
		for (new i = 0; i < 6; i++)   // through at most six people and vehicles
		{
			engfunc(EngFunc_TraceLine, a, to, DONT_IGNORE_MONSTERS, skip, tr);
			new hit = get_tr2(tr, TR_pHit);
			if (hit <= 0 || !pev_valid(hit))
			{
				break;
			}
			new cls[16];
			pev(hit, pev_classname, cls, charsmax(cls));
			if (equal(cls, "st_building") || equal(cls, "turret"))
			{
				ok = false;
				break;
			}
			get_tr2(tr, TR_vecEndPos, a);
			skip = hit;
		}
	}
	free_tr2(tr);
	return ok;
}

/// The way a player looks as he comes in: the spawn's own, unless a wall, a building or somebody stands right before his eyes there: then the
/// nearest turn from it with room in front, or the one with the most.
Float:open_yaw(id, const Float:pos[3], Float:yaw)
{
	new const turn[] = { 0, 45, -45, 90, -90, 135, -135, 180 };
	new Float:eye[3], Float:to[3], Float:frac, Float:most = -1.0, Float:best = yaw, tr = create_tr2();
	eye[0] = pos[0];
	eye[1] = pos[1];
	eye[2] = to[2] = pos[2] + 17.0;
	for (new i = 0; i < sizeof(turn); i++)
	{
		new Float:a = yaw + float(turn[i]);
		to[0] = eye[0] + floatcos(a, degrees) * 400.0;
		to[1] = eye[1] + floatsin(a, degrees) * 400.0;
		engfunc(EngFunc_TraceLine, eye, to, DONT_IGNORE_MONSTERS, id, tr);
		get_tr2(tr, TR_flFraction, frac);
		if (frac > most)
		{
			most = frac;
			best = a;
		}
		if (frac >= 0.75)
		{
			break;
		}
	}
	free_tr2(tr);
	return best;
}

/// Whether men of a side may come back at a zone now: St_ZoneSpawn, by where its enemies really stand.
bool:zone_opens(z, side)
{
	return zone_state(z, side) == ST_ZSW_OPEN;
}

/// The same for a person's pick, with the reason: ST_ZSW_*.
zone_why(z, side)
{
	return get_pcvar_num(g_cv_zone_people) < 1 ? ST_ZSW_NOT : zone_state(z, side);
}

zone_state(z, side)
{
	if (z < 1 || z > g_zone_n || !St_IsSide(side) || g_zone_owner[z] != side || g_zone_base[z] || get_pcvar_num(g_cv_zone_spawns) < 1)
	{
		return ST_ZSW_NOT;
	}
	new near = -1;
	for (new i = 1; i <= MaxClients; i++)
	{
		if (!is_user_alive(i) || !St_IsFoe(side, side_of(i)))
		{
			continue;
		}
		new Float:o[3];
		pev(i, pev_origin, o);
		new d = floatround(get_distance_f(o, g_zone_org[z]));
		if (near < 0 || d < near)
		{
			near = d;
		}
	}
	return St_ZoneSpawnWhy(true, g_zone_base[z] != 0, floatround(get_gametime() - g_zone_since[z]), g_zone_taker[z] != 0, near);
}

/// A man comes back at a zone: in the rings round its middle (stand_near). false: no room there.
bool:place_at_zone(id, z)
{
	new Float:pos[3];
	pos[0] = g_zone_org[z][0];
	pos[1] = g_zone_org[z][1];
	pos[2] = g_zone_org[z][2];
	if (!stand_near(id, pos, pos, 9, 2))
	{
		return false;
	}
	engfunc(EngFunc_SetOrigin, id, pos);
	new Float:still[3];
	set_pev(id, pev_velocity, still);
	if (!is_user_bot(id))
	{
		new Float:ang[3];
		pev(id, pev_v_angle, ang);
		ang[0] = 0.0;
		ang[1] = open_yaw(id, pos, ang[1]);   // not with a wall before his eyes
		set_pev(id, pev_angles, ang);
		set_pev(id, pev_v_angle, ang);
		set_pev(id, pev_fixangle, 1);
	}
	return true;
}

/// A man comes back at his squad's leader: a free seat of his vehicle, else in the rings round him, looking where he looks. false: no room there.
bool:place_at_leader(id, lead)
{
	new seat, veh = st_vehicle_seat(lead, seat), Float:at[3], Float:pos[3], Float:ang[3], Float:still[3];
	if (veh)
	{
		new was = pev(id, pev_owner);
		return st_vehicle_board(id, veh) && pev(id, pev_owner) != was;
	}
	pev(lead, pev_origin, at);
	if (!stand_near(id, at, pos, 5, 2))
	{
		return false;
	}
	engfunc(EngFunc_SetOrigin, id, pos);
	set_pev(id, pev_velocity, still);
	pev(lead, pev_v_angle, ang);
	ang[0] = 0.0;
	ang[1] = open_yaw(id, pos, ang[1]);
	ang[2] = 0.0;
	set_pev(id, pev_angles, ang);
	set_pev(id, pev_v_angle, ang);
	set_pev(id, pev_fixangle, 1);
	return true;
}

/// Puts a player on a spawn point or beside it (stand_near); with no room there on a free spot of his side's base.
place_player(id, h)
{
	new Float:pos[3];
	pos[0] = g_sp_org[h][0];
	pos[1] = g_sp_org[h][1];
	pos[2] = g_sp_org[h][2];
	if (!stand_near(id, pos, pos))
	{
		new side = side_of(id);
		if (St_IsSide(side) && home_near(id, side) >= 0)
		{
			home_send(id, side);
			return;
		}
	}
	engfunc(EngFunc_SetOrigin, id, pos);
	new Float:ang[3];
	ang[1] = open_yaw(id, pos, g_sp_yaw[h]);
	set_pev(id, pev_angles, ang);
	set_pev(id, pev_v_angle, ang);
	set_pev(id, pev_fixangle, 1);
	new Float:still[3];
	set_pev(id, pev_velocity, still);
}

bool:hull_free(id, const Float:pos[3])
{
	new tr = create_tr2();
	engfunc(EngFunc_TraceHull, pos, pos, DONT_IGNORE_MONSTERS, HULL_HUMAN, id, tr);
	new bool:ok = !get_tr2(tr, TR_StartSolid) && !get_tr2(tr, TR_AllSolid) && get_tr2(tr, TR_InOpen);
	free_tr2(tr);
	return ok;
}

/// .spawn / st_spawn [n]: where a player respawns. The spawn screen (st_loadout) takes this over later through st_spawn_choose.
public cmd_spawn(id)
{
	if (!g_active)
	{
		return PLUGIN_CONTINUE;   // not a Strategy map: the line or the command is anyone else's, as before
	}
	new side = side_of(id);
	if (!g_active || side < 1)
	{
		return PLUGIN_HANDLED;
	}
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	if (arg[0] && isdigit(arg[0]))
	{
		choose_spawn(id, str_to_num(arg));
		return PLUGIN_HANDLED;
	}
	if (st_menu_live() && st_menu_open(id, ST_TAB_SPAWN))
	{
		return PLUGIN_HANDLED;   // the Strategy window's Spawn tab where the game draws it
	}
	new menu = menu_create("\yWhere you respawn", "spawn_menu_pick");
	menu_additem(menu, g_spawn_choice[id] ? "Automatic (the first barracks)" : "Automatic (the first barracks) \y<", "0");
	new text[64], info[8], kind[16];
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		if (!spawn_usable(h, side))
		{
			continue;
		}
		spawn_kind_name(g_sp_kind[h], kind, charsmax(kind));
		formatex(text, charsmax(text), "%s %d%s", kind, h, g_spawn_choice[id] == h ? " \y<" : "");
		num_to_str(h, info, charsmax(info));
		menu_additem(menu, text, info);
	}
	for (new z = 1; z <= g_zone_n; z++)
	{
		if (zone_why(z, side) != ST_ZSW_OPEN)
		{
			continue;
		}
		formatex(text, charsmax(text), "Zone %c%s", zone_let(z), choice_zone(g_spawn_choice[id]) == z ? " \y<" : "");
		num_to_str(ST_SPAWN_ZONES + z, info, charsmax(info));
		menu_additem(menu, text, info);
	}
	new lead;
	if (st_party_back(id, lead) == ST_PBK_OPEN)
	{
		formatex(text, charsmax(text), "%s%s", is_user_bot(lead) ? "Your squad" : "Your squad's leader", g_spawn_choice[id] == ST_SPAWN_LEADER ? " \y<" : "");
		num_to_str(ST_SPAWN_LEADER, info, charsmax(info));
		menu_additem(menu, text, info);
	}
	menu_display(id, menu, 0);
	return PLUGIN_HANDLED;
}

public spawn_menu_pick(id, menu, item)
{
	if (item < 0)
	{
		menu_destroy(menu);
		return PLUGIN_HANDLED;
	}
	new info[8], name[2], access, cb;
	menu_item_getinfo(menu, item, access, info, charsmax(info), name, charsmax(name), cb);
	menu_destroy(menu);
	choose_spawn(id, str_to_num(info));
	return PLUGIN_HANDLED;
}

bool:choose_spawn(id, h)
{
	new side = side_of(id);
	if (h == 0)
	{
		g_spawn_choice[id] = 0;
		note(id, ST_NK_RESPAWN, ST_NF_PERSONAL, 0, "Respawn point", "", "You respawn at your side's first barracks.");
		return true;
	}
	if (!pick_usable(id, h, side))
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Respawn point", "", "Spawn point %d is not one of your side's, or cannot take anybody now.", h);
		return false;
	}
	g_spawn_choice[id] = h;
	if (h == ST_SPAWN_LEADER)
	{
		note(id, ST_NK_RESPAWN, ST_NF_PERSONAL, 0, "Respawn point", "", "You respawn at your squad while it is quiet about it.");
		return true;
	}
	if (choice_zone(h))
	{
		note(id, ST_NK_RESPAWN, ST_NF_PERSONAL, 0, "Respawn point", "", "You respawn at zone %c while it is quiet.", zone_let(choice_zone(h)));
		return true;
	}
	new kind[16];
	spawn_kind_name(g_sp_kind[h], kind, charsmax(kind));
	note(id, ST_NK_RESPAWN, ST_NF_PERSONAL, 0, "Respawn point", "", "You respawn at the %s %d.", kind, h);
	return true;
}

spawn_kind_name(kind, out[], len)
{
	switch (kind)
	{
		case ST_SPAWN_BARRACKS:
		{
			copy(out, len, "Barracks");
		}
		case ST_SPAWN_RADIO:
		{
			copy(out, len, "Radio");
		}
		case ST_SPAWN_APC:
		{
			copy(out, len, "APC");
		}
		default:
		{
			copy(out, len, "Spawn");
		}
	}
}

/* ---- the roaming mutants ----------------------------------------------------------------------------- */

/*
 * The neutral mutants that roam and attack anyone (STRATEGY.txt 16) are msscript's match mutants (lurkers.cpp): on a Strategy map
 * this sets msscript_mutants_match to st_mutant_max (at most ST_LURK_MAX, msscript's own cap; 0 with st_mutants 0) and
 * msscript_mutants_match_every to st_mutant_every, and puts both back as they were when the map ends (plugin_end), so no other
 * map's mutants change. They are a pool apart from the zones' placed defenders (ST_DEF_AT_MAX). Where they come is msscript's: away
 * from the players' start spots, 450 to 4,000 units from the player they come for; the map's mutants file (darkspots) decides the
 * spots, so it is there that the bases and the field zones are left out.
 */
roaming_mutants()
{
	new want = get_pcvar_num(g_cv_mutants) ? clamp(get_pcvar_num(g_cv_mutant_max), 0, ST_LURK_MAX) : 0;
	new every = max(get_pcvar_num(g_cv_mutant_every), 1);
	new pmax = get_cvar_pointer("msscript_mutants_match"), pevery = get_cvar_pointer("msscript_mutants_match_every");
	if (!pmax || !pevery)
	{
		return;   // no msscript on this server
	}
	if (g_mut_was_max < 0)
	{
		g_mut_was_max = get_pcvar_num(pmax);
		g_mut_was_every = get_pcvar_num(pevery);
	}
	if (get_pcvar_num(pmax) != want)
	{
		set_pcvar_num(pmax, want);
	}
	if (get_pcvar_num(pevery) != every)
	{
		set_pcvar_num(pevery, every);
	}
}

/*
 * The client's own respawn command (the fire button while dead). ts_matchmode lets it respawn a dead player at once, which in
 * Strategy skipped the wave and its price. In a running match a dead player of a side waits for his side's wave; before it, or
 * for someone with no side yet (a late joiner), the core's rule stands.
 */
public cmd_respawn_click(id)
{
	if (!g_active || g_phase != ST_PHASE_PLAY || is_user_alive(id) || is_user_bot(id) || side_of(id) < 1)
	{
		return PLUGIN_CONTINUE;
	}
	static Float:last[ST_SLOTS];
	new Float:now = get_gametime();
	if (now - last[id] > 4.0)
	{
		last[id] = now;
		note(id, ST_NK_RESPAWN, ST_NL_WARN | ST_NF_PERSONAL, 0, "Waiting", "", "You respawn with your side's next wave.");
	}
	return PLUGIN_HANDLED;
}

public plugin_end()
{
	back_log();
	if (g_livegate_was >= 0)
	{
		new plg = get_cvar_pointer("tsm_live_gate");
		if (plg)
		{
			set_pcvar_num(plg, g_livegate_was);
		}
	}
	if (g_teamspec_was >= 0)
	{
		new pts = get_cvar_pointer("mp_teamchange_spectate");
		if (pts)
		{
			set_pcvar_num(pts, g_teamspec_was);
		}
	}
	if (g_mut_was_max >= 0)
	{
		set_cvar_num("msscript_mutants_match", g_mut_was_max);
		set_cvar_num("msscript_mutants_match_every", g_mut_was_every);
	}
}

/* ---- the sandstorm timer --------------------------------------------------------------------------- */

/*
 * A Strategy map asks for sandstorms (h9_weather "sandstorm" in its mapconfig), but h9_weather follows the server's season, so in
 * winter they hardly come. The first st_sandstorm_first minutes after the map begins (so a match of any length sees one; 0: the
 * first after st_sandstorm_every), then every st_sandstorm_every minutes (0: the weather is left alone), this sends h9_weather_set
 * sandstorm for st_sandstorm_for minutes, then h9_weather_set auto. Only on a Strategy map (this tick runs only there).
 * Acid rain the same way, now and then (acid_tick): every st_acidrain_every minutes (0, the default: never) for st_acidrain_for,
 * never during a sandstorm nor in the minute before one; it burns those out under the open sky (h9_weather_acid_damage).
 */
storm_tick(Float:now)
{
	new every = get_pcvar_num(g_cv_storm_every);
	if (g_storm_end > 0.0 && now >= g_storm_end)
	{
		g_storm_end = 0.0;
		server_cmd("h9_weather_set auto");
	}
	acid_tick(now);
	if (every <= 0)
	{
		g_storm_next = 0.0;
		return;
	}
	if (g_storm_next <= 0.0)
	{
		new first = get_pcvar_num(g_cv_storm_first);
		g_storm_next = now + float(first > 0 ? first : every) * 60.0;
		return;
	}
	if (now >= g_storm_next && g_storm_end <= 0.0)
	{
		new mins = max(get_pcvar_num(g_cv_storm_for), 1);
		server_cmd("h9_weather_set sandstorm %d", mins);
		g_storm_end = now + float(mins) * 60.0;
		g_storm_next = now + float(every) * 60.0;
	}
}

/// Acid rain on its own timer (st_acidrain_every, st_acidrain_for), out of the sandstorms' way.
acid_tick(Float:now)
{
	new every = get_pcvar_num(g_cv_acid_every);
	if (every != g_acid_every_was)
	{
		g_acid_every_was = every;
		g_acid_next = 0.0;   // a changed st_acidrain_every (an admin, a mapconfig after the map began) starts its count again
	}
	if (every <= 0)
	{
		g_acid_next = 0.0;
		return;
	}
	if (g_acid_next <= 0.0)
	{
		g_acid_next = now + float(every) * 60.0;
		return;
	}
	if (now < g_acid_next || g_storm_end > 0.0)
	{
		return;
	}
	new mins = max(get_pcvar_num(g_cv_acid_for), 1);
	if (g_storm_next > now && g_storm_next - now < float(mins + 1) * 60.0)
	{
		// a sandstorm is due before it would end: after that storm instead
		g_acid_next = g_storm_next + float(max(get_pcvar_num(g_cv_storm_for), 1) + 2) * 60.0;
		return;
	}
	server_cmd("h9_weather_set acidrain %d", mins);
	g_storm_end = now + float(mins) * 60.0;
	g_acid_next = now + float(every) * 60.0;
}

/* ---- the neutral defenders ------------------------------------------------------------------------ */

/// A zone's defender kind: its own "kind" key, else st_neutral_kind. DK_SOLDIERS, DK_MUTANTS or DK_MIXED.
zone_def_kind(z)
{
	if (g_zone_kind[z] >= 0)
	{
		return g_zone_kind[z];
	}
	new word[16];
	get_pcvar_string(g_cv_def_kind, word, charsmax(word));
	return kind_word(word);
}

kind_word(const word[])
{
	if (equali(word, "soldiers"))
	{
		return DK_SOLDIERS;
	}
	if (equali(word, "mutants"))
	{
		return DK_MUTANTS;
	}
	return DK_MIXED;
}

/*
 * A zone's defenders sent to msscript (12.5): its "defenders" key, else st_neutral_defenders, of its kind; mixed is half and half,
 * rounded towards soldiers. The soldiers are guard posts of side 99, ST_DEF_EACH a post, on a ring about its middle; the mutants
 * are msscript_monster_at ST_DEF_MUTANT, tagged with the zone's number and leashed to its radius plus ST_DEF_LEASH.
 */
defenders_on(z)
{
	new want = (g_zone_defn[z] >= 0) ? g_zone_defn[z] : get_pcvar_num(g_cv_def_count);
	if (want <= 0 || g_zone_def_on[z] || g_zone_def_done[z])
	{
		return;
	}
	new kind = zone_def_kind(z);
	new soldiers = want;
	if (kind == DK_MUTANTS)
	{
		soldiers = 0;
	}
	else if (kind == DK_MIXED)
	{
		soldiers = (want + 1) / 2;
	}
	new mutants = want - soldiers;
	// msscript holds at most ST_DEF_AT_MAX monsters at a point alive at once (its AT_MAX, a pool apart from the roaming mutants'):
	// what would pass it comes as soldiers (12.5)
	new room = ST_DEF_AT_MAX - mutants_placed();
	if (mutants > room)
	{
		soldiers += mutants - max(room, 0);
		mutants = max(room, 0);
	}
	new sent = 0;

	new posts = (soldiers + ST_DEF_EACH - 1) / ST_DEF_EACH;
	new left = soldiers;
	new model[96];
	neutral_model(model, charsmax(model));
	for (new k = 0; k < posts; k++)
	{
		new post = free_post();
		if (!post)
		{
			log_amx("[STRATEGY] zone %c: no msscript guard post is free for its defenders.", g_zone_letter[z] ? g_zone_letter[z] : '?');
			break;
		}
		new Float:at[3];
		new Float:yaw = float(k) * 360.0 / float(posts);
		ring_point(z, yaw, (posts > 1) ? 0.35 : 0.0, at);
		new count = min((left + posts - k - 1) / (posts - k), ST_DEF_EACH);   // shared out: six stand as three and three
		left -= count;
		g_post_zone[post] = z;
		new gun[16];
		neutral_gun(z + k, gun, charsmax(gun));
		server_cmd("msscript_guard_post %d %.0f %.0f %.0f %.0f %d %s %d %s ^"Wasteland Defender^"", post, at[0], at[1], at[2], yaw + 180.0, ST_NEUTRAL, model, count, gun);
		sent += count;
	}

	new Float:leash = g_zone_rad[z] + ST_DEF_LEASH;
	for (new k = 0; k < mutants; k++)
	{
		new Float:at[3];
		ring_point(z, float(k) * 360.0 / float(mutants) + 22.5, 0.5, at);
		server_cmd("msscript_monster_at %s %.0f %.0f %.0f %d %.0f", ST_DEF_MUTANT, at[0], at[1], at[2], z, leash);
		sent++;
	}
	g_zone_def_mutants[z] = mutants > 0;
	g_zone_mut_sent[z] = mutants;
	g_zone_def_on[z] = sent > 0;
	g_zone_def_sent[z] = sent;
	if (g_def_from <= 0.0)
	{
		g_def_from = get_gametime();
		g_def_told = 0;
		g_def_held = 0;
	}
	g_zone_def_seen[z] = false;
}

/// The mutant defenders sent to the zones whose defenders are out now.
mutants_placed()
{
	new n = 0;
	for (new z = 1; z <= g_zone_n; z++)
	{
		if (g_zone_def_on[z])
		{
			n += g_zone_mut_sent[z];
		}
	}
	return n;
}

/// A point on a ring about a zone's middle (share of its radius; 0: the middle), stood on the floor.
ring_point(z, Float:deg, Float:share, Float:at[3])
{
	at[0] = g_zone_org[z][0] + floatcos(deg, degrees) * g_zone_rad[z] * share;
	at[1] = g_zone_org[z][1] + floatsin(deg, degrees) * g_zone_rad[z] * share;
	at[2] = g_zone_org[z][2];
	stand_on_floor(at);
}

/*
 * st_neutral_model as msscript names a post's model: a player model's folder ("soldier", models/player/soldier/soldier.mdl) or a
 * path to a .mdl, the way a guards.ini post's model word is read. msscript dresses a soldier in it only when it precached it as the
 * map started, from a post line of the map's guards.ini (configs\arp\maps\<map>\guards.ini, "model soldier"); else it gives
 * them a Proletarian's.
 */
neutral_model(out[], len)
{
	new word[64];
	get_pcvar_string(g_cv_def_model, word, charsmax(word));
	trim(word);
	if (!word[0] || containi(word, " ") != -1)
	{
		copy(word, charsmax(word), "soldier");
	}
	if (containi(word, ".mdl") != -1)
	{
		copy(out, len, word);
	}
	else
	{
		formatex(out, len, "models/player/%s/%s.mdl", word, word);
	}
}

/// The gun of the n-th post: the words of st_neutral_gun in turn (msscript's POST GUNS: TS's number or a p_ model's name); "-": none.
neutral_gun(n, out[], len)
{
	new text[96], word[6][16];
	get_pcvar_string(g_cv_def_gun, text, charsmax(text));
	// the default names H9's own guns: TS's rifles with a game library that has none, or with them off
	if (equali(text, ST_DEF_GUNS) && (!cvar_exists("h9_armyguns") || get_cvar_num("h9_armyguns") < 57 ||
		(cvar_exists("h9_customweapons") && !get_cvar_num("h9_customweapons"))))
	{
		copy(text, charsmax(text), "ak47 m16 aug m4");
	}
	new count = parse(text, word[0], 15, word[1], 15, word[2], 15, word[3], 15, word[4], 15, word[5], 15);
	if (count <= 0 || !word[0][0])
	{
		copy(out, len, "-");
		return;
	}
	copy(out, len, word[n % min(count, 6)]);
}

/// A zone's defenders called off: their posts go, and the soldiers walk off and go once nobody sees them.
defenders_off(z)
{
	for (new post = 1; post <= ST_DEF_POSTS; post++)
	{
		if (g_post_zone[post] == z)
		{
			server_cmd("msscript_guard_post %d off", post);
			g_post_zone[post] = 0;
		}
	}
	if (g_zone_def_mutants[z])
	{
		server_cmd("msscript_monster_at_end %d", z);
		g_zone_def_mutants[z] = false;
	}
	g_zone_mut_sent[z] = 0;
	g_zone_def_on[z] = false;
}

defenders_all_off()
{
	for (new z = 1; z <= g_zone_n; z++)
	{
		if (g_zone_def_on[z])
		{
			defenders_off(z);
		}
		g_zone_def[z] = 0;
		g_zone_def_back[z] = 0.0;
		g_zone_def_done[z] = false;
	}
	g_def_from = 0.0;
}

/// st_neutral_killed <post> <x> <y> <z> <by>: msscript's word that a neutral zone's soldier died (guards.cpp).
public srv_neutral_killed()
{
	new word[8], by[48], left = 0;
	read_argv(1, word, charsmax(word));
	read_argv(5, by, charsmax(by));
	new post = str_to_num(word);
	if (post < 1 || post > ST_DEF_POSTS || !g_post_zone[post])
	{
		return PLUGIN_HANDLED;
	}
	new z = g_post_zone[post], ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "noise1", "ms_guard")) > 0)
	{
		new p = pev_valid(ent) ? pev(ent, pev_iuser3) : 0;
		if (p >= 1 && p <= ST_DEF_POSTS && g_post_zone[p] == z && pev(ent, pev_team) == ST_NEUTRAL && pev(ent, pev_deadflag) == DEAD_NO)
		{
			left++;
		}
	}
	log_amx("[STRATEGY] zone %c: one of its soldiers was killed by %s, %d left, %d s after the first stood there.", g_zone_letter[z] ? g_zone_letter[z] : '?', by, left, floatround(get_gametime() - g_def_from));
	return PLUGIN_HANDLED;
}

/// st_neutral_held <post> <units>: a killed soldier of a neutral zone would come back, but somebody is that near its place (0: sees it).
public srv_neutral_held()
{
	new word[8];
	read_argv(1, word, charsmax(word));
	new post = str_to_num(word);
	read_argv(2, word, charsmax(word));
	if (post >= 1 && post <= ST_DEF_POSTS && g_post_zone[post])
	{
		new z = g_post_zone[post], near = str_to_num(word);
		g_def_held++;
		log_amx("[STRATEGY] zone %c: a killed soldier is held back, somebody %s (%d units); %d times this match.", g_zone_letter[z] ? g_zone_letter[z] : '?', near ? "is near" : "sees the place", near, g_def_held);
	}
	return PLUGIN_HANDLED;
}

/// The log: how many of each neutral zone's defenders stand 10 seconds, 2, 5 and 10 minutes after they were sent.
defenders_log(Float:now, const alive[])
{
	new const at[] = { 10, 120, 300, 600 };
	if (g_def_from <= 0.0 || g_def_told >= sizeof(at) || now - g_def_from < float(at[g_def_told]))
	{
		return;
	}
	new text[160], len = 0;
	for (new z = 1; z <= g_zone_n && len < charsmax(text) - 16; z++)
	{
		if (g_zone_def_sent[z] > 0)
		{
			len += formatex(text[len], charsmax(text) - len, " %c %d of %d%s", g_zone_letter[z] ? g_zone_letter[z] : '?', alive[z], g_zone_def_sent[z], g_zone_def_done[z] ? " (captured)" : "");
		}
	}
	log_amx("[STRATEGY] zone defenders alive after %d s:%s", at[g_def_told], text);
	g_def_told++;
}

free_post()
{
	for (new post = ST_DEF_POSTS; post >= 1; post--)
	{
		if (!g_post_zone[post])
		{
			return post;
		}
	}
	return 0;
}

/// A standing player's origin above the floor under at (msscript's posts are given as one).
stand_on_floor(Float:at[3])
{
	new Float:from[3], Float:to[3], Float:hit[3];
	from[0] = at[0];
	from[1] = at[1];
	from[2] = at[2] + 256.0;
	to[0] = at[0];
	to[1] = at[1];
	to[2] = at[2] - 1024.0;
	new tr = create_tr2();
	engfunc(EngFunc_TraceLine, from, to, IGNORE_MONSTERS, 0, tr);
	new Float:frac;
	get_tr2(tr, TR_flFraction, frac);
	if (frac < 1.0)
	{
		get_tr2(tr, TR_vecEndPos, hit);
		at[2] = hit[2] + 37.0;
	}
	free_tr2(tr);
}

/*
 * Each second: the defenders alive inside each zone (msscript's soldiers: noise1 ms_guard, team 99, iuser3 their post), which is
 * what stops a capture, and those alive anywhere. A zone whose posted defenders are all dead is CLEARED: its posts are called off,
 * so msscript does not bring them back by itself. With st_neutral_respawn above 0, a neutral zone with no defenders gets its full
 * set back once no player of either side has been inside it for that many seconds (STRATEGY.txt 12.5).
 */
defenders_tick(Float:now)
{
	new alive[ST_MAX_ZONES + 1];
	for (new z = 1; z <= g_zone_n; z++)
	{
		g_zone_def[z] = 0;
	}
	if (g_phase < ST_PHASE_COUNTDOWN || g_phase > ST_PHASE_PLAY)
	{
		return;
	}
	new ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "noise1", "ms_guard")) > 0)
	{
		if (!pev_valid(ent) || pev(ent, pev_team) != ST_NEUTRAL || pev(ent, pev_deadflag) != DEAD_NO)
		{
			continue;
		}
		new Float:hp;
		pev(ent, pev_health, hp);
		new post = pev(ent, pev_iuser3);
		if (hp <= 0.0 || post < 1 || post > ST_DEF_POSTS || !g_post_zone[post])
		{
			continue;
		}
		new z = g_post_zone[post];
		alive[z]++;
		new Float:at[3];
		pev(ent, pev_origin, at);
		if (in_zone(z, at))
		{
			g_zone_def[z]++;
		}
	}
	// the mutants: msscript_monster_at's bodies, noise1 ms_placed, iuser3 the tag, which is the zone's number
	ent = -1;
	while ((ent = engfunc(EngFunc_FindEntityByString, ent, "noise1", "ms_placed")) > 0)
	{
		if (!pev_valid(ent) || pev(ent, pev_deadflag) != DEAD_NO)
		{
			continue;
		}
		new Float:hp;
		pev(ent, pev_health, hp);
		new z = pev(ent, pev_iuser3);
		if (hp <= 0.0 || z < 1 || z > g_zone_n || !g_zone_def_mutants[z])
		{
			continue;
		}
		alive[z]++;
		new Float:at[3];
		pev(ent, pev_origin, at);
		if (in_zone(z, at))
		{
			g_zone_def[z]++;
		}
	}
	defenders_log(now, alive);
	new back = get_pcvar_num(g_cv_def_respawn);
	for (new z = 1; z <= g_zone_n; z++)
	{
		if (g_zone_def_on[z])
		{
			if (alive[z] > 0)
			{
				g_zone_def_seen[z] = true;
			}
			else if (g_zone_def_seen[z])
			{
				defenders_off(z);   // cleared
				g_zone_def_back[z] = (back > 0 && g_zone_owner[z] == 0) ? now + float(back) : 0.0;
			}
			continue;
		}
		if (g_zone_def_back[z] <= 0.0 || g_zone_owner[z] != 0 || g_phase != ST_PHASE_PLAY)
		{
			continue;
		}
		if (players_in_zone(z) > 0)
		{
			g_zone_def_back[z] = now + float(max(back, 1));   // the wait starts again while anyone is inside
		}
		else if (now >= g_zone_def_back[z])
		{
			g_zone_def_back[z] = 0.0;
			defenders_on(z);
		}
	}
}

bool:in_zone(z, const Float:at[3])
{
	new Float:dx = at[0] - g_zone_org[z][0], Float:dy = at[1] - g_zone_org[z][1];
	return dx * dx + dy * dy <= g_zone_rad[z] * g_zone_rad[z];
}

/// Living players of either side inside a zone.
players_in_zone(z)
{
	new n = 0;
	new maxp = get_maxplayers();
	new Float:at[3];
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (!is_user_alive(id) || !side_of(id))
		{
			continue;
		}
		pev(id, pev_origin, at);
		if (in_zone(z, at))
		{
			n++;
		}
	}
	return n;
}

/* ---- everybody in his own base (2.1; st_home.inc) --------------------------------------------------- */

/// The map's spots of each side: the game library's own team spawns.
home_load()
{
	new cls[24], ent, Float:ang[3];
	for (new s = 1; s <= St_Sides(); s++)
	{
		g_home_n[s] = 0;
		formatex(cls, charsmax(cls), "info_player_team%d", s);
		ent = -1;
		while (g_home_n[s] < ST_HOME_SPOTS && (ent = engfunc(EngFunc_FindEntityByString, ent, "classname", cls)) > 0)
		{
			pev(ent, pev_origin, g_home_at[s][g_home_n[s]]);
			g_home_at[s][g_home_n[s]][2] += 1.0;   // as the game library does
			pev(ent, pev_angles, ang);
			g_home_yaw[s][g_home_n[s]] = ang[1];
			g_home_n[s]++;
		}
		// sides 3 and 4 on a map whose BSP has no spots for them: the base points of its spawn file
		if (!g_home_n[s] && s > 2)
		{
			g_home_n[s] = st_side_spawns(s, g_home_at[s], g_home_yaw[s], ST_HOME_SPOTS);
			for (new i = 0; i < g_home_n[s]; i++)
			{
				g_home_at[s][i][2] += 1.0;
			}
		}
	}
}

/// Units from a player to the nearest spot of a side: its base's, or a spawn point of its own (a barracks); -1 when the map has none.
home_near(id, side)
{
	if (!g_home_n[side])
	{
		return -1;
	}
	new Float:at[3], Float:best = 99999.0;
	pev(id, pev_origin, at);
	for (new i = 0; i < g_home_n[side]; i++)
	{
		best = floatmin(best, get_distance_f(at, g_home_at[side][i]));
	}
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		if (g_sp_used[h] && g_sp_side[h] == side)
		{
			best = floatmin(best, get_distance_f(at, g_sp_org[h]));
		}
	}
	return floatround(best);
}

/// A player with a side he did not have, or in a new body before play, who stands far from that side's base is put into it.
home_update()
{
	static was;
	if (g_phase == ST_PHASE_LOBBY && was != ST_PHASE_LOBBY)
	{
		arrayset(g_home, 0, sizeof(g_home));   // a new lobby: everybody's place is looked at again
	}
	was = g_phase;
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (!is_user_connected(id) || is_user_hltv(id))
		{
			g_home[id] = 0;
			continue;
		}
		new side = tsm_side_of(id), bool:alive = is_user_alive(id) != 0;
		// Out of the round until a wave takes him (whoever came in as it started): a hidden body the match mode keeps anywhere.
		new bool:waits = alive && g_phase == ST_PHASE_PLAY && !tsm_in_play(id);
		alive = alive && !waits;
		g_home[id] = St_HomeKeep(side, g_home[id], alive, g_phase < ST_PHASE_PLAY || waits);
		if (!St_IsSide(side) || side == g_home[id] || !alive)
		{
			continue;
		}
		new near = home_near(id, side);
		switch (St_HomeNeed(side, g_home[id], alive, pev(id, pev_movetype) == MOVETYPE_NOCLIP, near))
		{
			case ST_HOME_OK:
			{
				g_home[id] = side;
			}
			case ST_HOME_SEND:   // done only once the next look finds him there: the match mode may put him back as play starts
			{
				g_home[id] = 0;
				home_send(id, side);
				log_amx("[STRATEGY] %n (side %d) stood %d units from that side's base: put into it.", id, side, near);
			}
		}
	}
}

/**
 * Whoever has stood inside something solid for three seconds without getting anywhere (a vehicle parked on top, two put on one place) is
 * put back where that player last stood free, else on the nearest free place (stand_near). Never one in a seat, in the command view, held
 * by a freeze, flying, or crouched where a crouched body fits (St_StuckWatch, and the trace takes the body's own size).
 */
stuck_update()
{
	static count[ST_SLOTS], Float:at[ST_SLOTS][3], Float:good[ST_SLOTS][3], bool:has[ST_SLOTS];
	static ring[ST_SLOTS], Float:put[ST_SLOTS][3], Float:when[ST_SLOTS];   // the rescue before: how far out it looked, where, when
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (!is_user_alive(id))
		{
			count[id] = 0;
			has[id] = false;   // a new body: the old one's place says nothing
			continue;
		}
		if (!St_StuckWatch(pev(id, pev_movetype) == MOVETYPE_WALK && pev(id, pev_solid) != SOLID_NOT && (g_phase != ST_PHASE_PLAY || tsm_in_play(id)),
			st_vehicle_seat(id) > 0,
			st_in_command_view(id), g_phase == ST_PHASE_COUNTDOWN || (pev(id, pev_flags) & FL_FROZEN) != 0))
		{
			count[id] = 0;
			continue;
		}
		new Float:o[3], Float:low[3], Float:high[3];
		pev(id, pev_origin, o);
		pev(id, pev_mins, low);
		pev(id, pev_maxs, high);
		new bool:inside = !body_fits(id, o, (high[2] - low[2] < 60.0) ? HULL_HEAD : HULL_HUMAN);
		if (!inside)
		{
			count[id] = 0;
			has[id] = true;
			good[id][0] = o[0];
			good[id][1] = o[1];
			good[id][2] = o[2];
			continue;
		}
		new Float:was[3];
		if (!count[id])
		{
			at[id][0] = o[0];
			at[id][1] = o[1];
			at[id][2] = o[2];
		}
		was[0] = at[id][0];
		was[1] = at[id][1];
		was[2] = at[id][2];
		count[id] = St_StuckStep(count[id], inside, get_distance_f(o, was) > 24.0);
		if (count[id] < ST_STUCK_AT)
		{
			continue;
		}
		count[id] = 0;
		new Float:to[3], Float:still[3];
		was[0] = good[id][0];
		was[1] = good[id][1];
		was[2] = good[id][2];
		// from where the player last stood free, so that nobody comes out on the other side of a wall; one put into something at once
		// (a respawn) has no such place yet and goes out from there
		new Float:now = get_gametime(), Float:there[3];
		there[0] = put[id][0];
		there[1] = put[id][1];
		there[2] = put[id][2];
		ring[id] = St_StuckRing(ring[id], when[id] > 0.0 && now >= when[id] && now - when[id] < 30.0 && get_distance_f(o, there) < 150.0);
		put[id][0] = o[0];
		put[id][1] = o[1];
		put[id][2] = o[2];
		when[id] = now;
		new bool:back = !ring[id] && has[id] && get_distance_f(o, was) < ST_STUCK_BACK;
		if (back ? stand_near(id, was, to, 3) : stand_near(id, o, to, 9, ring[id]))
		{
			engfunc(EngFunc_SetOrigin, id, to);
			set_pev(id, pev_velocity, still);
			log_amx("[STRATEGY] %n was stuck at %.0f %.0f %.0f: put %s.", id, o[0], o[1], o[2], back ? "back" : "beside it");
		}
	}
}

/// Whether a body of a hull's size overlaps nothing solid at a point (world, buildings, vehicles, players).
bool:body_fits(id, const Float:pos[3], hull)
{
	new tr = create_tr2();
	engfunc(EngFunc_TraceHull, pos, pos, DONT_IGNORE_MONSTERS, hull, id, tr);
	new bool:ok = !get_tr2(tr, TR_StartSolid) && !get_tr2(tr, TR_AllSolid);
	free_tr2(tr);
	return ok;
}

/// On the first free spot of his side's base, each slot beginning at another one; none free: near that one.
home_send(id, side)
{
	new n = g_home_n[side], first = (id * 7) % n, k = first;
	for (new i = 0; i < n; i++)
	{
		if (hull_free(id, g_home_at[side][(first + i) % n]))
		{
			k = (first + i) % n;
			break;
		}
	}
	new Float:ang[3], Float:still[3];
	ang[1] = g_home_yaw[side][k];
	new Float:to[3];
	to[0] = g_home_at[side][k][0];
	to[1] = g_home_at[side][k][1];
	to[2] = g_home_at[side][k][2];
	if (!hull_free(id, to))
	{
		stand_near(id, to, to);
	}
	engfunc(EngFunc_SetOrigin, id, to);
	ang[1] = open_yaw(id, to, ang[1]);
	set_pev(id, pev_angles, ang);
	set_pev(id, pev_v_angle, ang);
	set_pev(id, pev_fixangle, 1);
	set_pev(id, pev_velocity, still);
}

/* ---- the AI soldiers' foes ------------------------------------------------------------------------ */

/// arp_h9_guard_foes, "1:<ids>;2:<ids>": each side's soldiers shoot the living players and bots of the other team. Also notes who is dead.
public task_foes()
{
	if (!g_active)
	{
		return;
	}
	home_update();
	stuck_update();
	new maxp = get_maxplayers();
	if (g_phase >= ST_PHASE_VOTE && g_phase <= ST_PHASE_PLAY)
	{
		for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
		{
			if (is_user_connected(id) && !is_user_alive(id) && side_of(id))
			{
				g_was_dead[id] = true;
			}
		}
	}
	if (!get_pcvar_num(g_cv_foes) || !g_cv_foes_out)
	{
		return;
	}
	new out[ST_FOES_LEN], len = 0;
	new last = St_Sides() + 1;
	for (new s = 1; s <= last; s++)
	{
		// the last is the neutral defenders' list, side 99: every living player of any team
		len += formatex(out[len], charsmax(out) - len, "%s%d:", s == 1 ? "" : ";", s == last ? ST_NEUTRAL : s);
		new bool:first = true;
		for (new id = 1; id <= maxp && id < ST_SLOTS && len < charsmax(out) - 8; id++)
		{
			new t = is_user_alive(id) ? foe_team(id) : 0;
			if (t < 1 || (s < last && !St_IsFoe(s, t)))
			{
				continue;
			}
			len += formatex(out[len], charsmax(out) - len, "%s%d", first ? "" : ",", id);
			first = false;
		}
	}
	set_pcvar_string(g_cv_foes_out, out);
}

/* ---- what the players see ------------------------------------------------------------------------- */

refresh_line()
{
	if (!g_active)
	{
		return;
	}
	switch (g_phase)
	{
		case ST_PHASE_VOTE:
		{
			tsm_hud_line("COMMANDER VOTE");
		}
		case ST_PHASE_COUNTDOWN:
		{
			tsm_hud_line("STRATEGY -- GET READY");
		}
		case ST_PHASE_PLAY:
		{
			if (g_rules == ST_RULES_SCORE)
			{
				score_line();
			}
			else
			{
				tsm_hud_line("STRATEGY");
			}
		}
		default:
		{
			tsm_hud_line("");
		}
	}
}

/// The match bar's line in a match by tickets: what a spectator, and a game without the H9 HUD, sees of the score. Sent again every few seconds at the most.
score_line()
{
	new text[48], tag1[16], tag2[16];
	if (St_Sides() > 2)
	{
		tsm_hud_line("STRATEGY");
		return;
	}
	st_side_tag(1, tag1, 8);
	st_side_tag(2, tag2, 8);
	new len = formatex(text, charsmax(text), "TICKETS %s %d - %d %s", tag1, g_score[1], g_score[2], tag2);
	if (g_score_left >= 0)
	{
		formatex(text[len], charsmax(text) - len, ", %d MIN LEFT", (g_score_left + 59) / 60);
	}
	tsm_hud_line(text);
}

/// tsm_pres_prog for the card and the bots: "zones1/zones2/zones/nodes1/nodes2/nodes"; where three or four play, after those
/// six (a reader of two sides stops at them): "/sides/zones3/zones4/nodes3/nodes4".
publish_progress()
{
	if (g_phase < ST_PHASE_VOTE)
	{
		return;
	}
	new prog[48];
	new len = formatex(prog, charsmax(prog), "%d/%d/%d/%d/%d/%d", zones_of(1), zones_of(2), g_zone_n, nodes_of(1), nodes_of(2), g_node_n);
	if (St_Sides() > 2)
	{
		formatex(prog[len], charsmax(prog) - len, "/%d/%d/%d/%d/%d", St_Sides(), zones_of(3), zones_of(4), nodes_of(3), nodes_of(4));
	}
	tsm_set_progress(prog);
}

/// The other side a side's panel counts against: the only other one of two; of three or four, the one holding the most zones.
foe_of(s)
{
	if (St_Sides() == 2)
	{
		return 3 - s;
	}
	new best = 0, most = -1;
	for (new e = St_NextFoe(s, 0); e; e = St_NextFoe(s, e))
	{
		if (zones_of(e) > most)
		{
			most = zones_of(e);
			best = e;
		}
	}
	return best;
}

/// The seconds left on the enemy's running total victory (the nearest of them), -1 none. holds is by side, -1 not running.
foe_hold(s, const holds[])
{
	new left = -1;
	for (new e = St_NextFoe(s, 0); e; e = St_NextFoe(s, e))
	{
		if (holds[e] >= 0 && (left < 0 || holds[e] < left))
		{
			left = holds[e];
		}
	}
	return left;
}

/// Each player's lines until the client's HUD strip comes (M1, client.dll): credits, tickets, commander, zones and refineries, votes, holds.
hud_tick(Float:now)
{
	if (!get_pcvar_num(g_cv_hud) || g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		return;
	}
	new maxp = get_maxplayers();
	new hold = max(get_pcvar_num(g_cv_win_hold), 0);
	new text[320], cname[32];
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (!is_human(id))
		{
			continue;
		}
		new s = side_of(id);
		if (s < 1)
		{
			continue;
		}
		commander_name(s, cname, charsmax(cname));
		if (!cname[0])
		{
			copy(cname, charsmax(cname), "(empty)");
		}
		new len = formatex(text, charsmax(text), "CREDITS %d   COMMANDER %s%s^nZONES %d-%d   REFINERIES %d-%d",
			g_pool[s], cname, g_commander[s] == id ? " (you)" : "", zones_of(s), zones_of(foe_of(s)), nodes_of(s), nodes_of(foe_of(s)));
		if (g_resp_mode == ST_RESPAWN_TICKETS)
		{
			len += formatex(text[len], charsmax(text) - len, "   TICKETS %d", tsm_pool_get(s));
		}
		if (g_rules == ST_RULES_SCORE && g_phase == ST_PHASE_PLAY)
		{
			len += formatex(text[len], charsmax(text) - len, "^nMATCH TICKETS %d-%d", g_score[s], g_score[foe_of(s)]);
			if (g_score_rate[s] > 0)
			{
				len += formatex(text[len], charsmax(text) - len, " (losing %d a minute)", g_score_rate[s]);
			}
			if (g_score_left >= 0)
			{
				len += formatex(text[len], charsmax(text) - len, "   TIME LEFT %d:%02d", g_score_left / 60, g_score_left % 60);
			}
		}
		if (g_vote_stage[s] != VS_NONE)
		{
			len += formatex(text[len], charsmax(text) - len, "^nCOMMANDER VOTE %ds (.vote, .volunteer)", max(floatround(g_vote_end[s] - now), 0));
		}
		if (g_mut_open[s])
		{
			len += formatex(text[len], charsmax(text) - len, "^nMUTINY %ds (.vote)", max(floatround(g_mut_end[s] - now), 0));
		}
		if (!g_resp_open[s] && g_phase == ST_PHASE_PLAY)
		{
			len += formatex(text[len], charsmax(text) - len, !barracks_ready(s) ? "^nNO BARRACKS -- NOBODY RESPAWNS" : !barracks_supplied(s) ? "^nNO SUPPLIES: NOBODY RESPAWNS" : "^nNO CREDITS FOR A RESPAWN -- NOBODY RESPAWNS");
		}
		for (new t = 1; t <= St_Sides(); t++)
		{
			if (g_hold[t] > 0 && hold > 0)
			{
				new left = max(hold - g_hold[t], 0);
				new who[48];
				side_name(t, who, charsmax(who));
				strtoupper(who);
				len += formatex(text[len], charsmax(text) - len, "^n%s: TOTAL VICTORY IN %d:%02d", who, left / 60, left % 60);
			}
		}
		if (note_status(id, s, now))
		{
			continue; // his game draws the status panel (15.10): no HUD text
		}
		set_hudmessage(200, 170, 255, 0.02, 0.22, 0, 0.0, 1.1, 0.0, 0.1, -1);
		ShowSyncHudMsg(id, g_hud_sync, "%s", text);
	}
}

/* ---- the notices (STRATEGY.txt 15.10): H9StNote to a game whose userinfo says _h9stn 1 or more, the old line to any other ---------- */

#define NOTE_OP_NOTE      1
#define NOTE_OP_STATUS    3
#define NOTE_OP_PROGRESS  4
#define NOTE_OP_SIDES     6
#define NOTE_OP_VOTE      9     // 7 and 8 are st_loadout's
#define NOTE_TITLE        32
#define NOTE_DETAIL       101   // what fits the message's 192 bytes with a title and a plural
#define NOTE_PLURAL       49

/// A human whose game shows the notices.
bool:note_has(id)
{
	if (!g_msg_note || id < 1 || id > get_maxplayers() || !is_human(id))
	{
		return false;
	}
	new info[4];
	h9_uinfo_get(id, "_h9stn", info, charsmax(info));
	return info[0] >= '1' && info[0] <= '9';   // 2: it draws the respawn screen too (st_loadout)
}

/// This player's game draws the vote strip (client h9_vote_v2.h).
bool:vote_has(id)
{
	if (!note_has(id))
	{
		return false;
	}
	new info[4];
	h9_uinfo_get(id, "_h9stn", info, charsmax(info));
	return info[0] >= '2';
}

/// The vote open on the player's side, for the strip: once a second while one stands, and at once when it opens, changes or ends.
vote_send(id)
{
	new side = side_of(id);
	if (side < 1 || !vote_has(id))
	{
		return;
	}
	new stage = g_vote_stage[side], kind = 0;
	if (stage != VS_NONE)
	{
		kind = stage == VS_VOLUNTEER ? 1 : (stage == VS_DRAFT ? 3 : 2);
	}
	else if (g_mut_open[side] && has_commander(side) && g_commander[side] != id)
	{
		kind = 4;
	}
	new name[32], ids[ST_VOTE_ITEMS], votes[ST_VOTE_ITEMS], vol[ST_VOTE_ITEMS], line[ST_VOTE_ITEMS];
	new n = 0, yes = 0, no = 0;
	if (kind == 4)
	{
		for (new v = 1; v < ST_SLOTS; v++)
		{
			if (v != g_commander[side] && is_human(v) && side_of(v) == side)
			{
				yes += g_mut_vote[v] == 1 ? 1 : 0;
				no += g_mut_vote[v] == 2 ? 1 : 0;
			}
		}
		commander_name(side, name, charsmax(name));
	}
	else if (kind > 1)
	{
		n = candidates(side, ids, votes, vol, line);
	}
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_note, Float:{0.0, 0.0, 0.0}, id);
	write_byte(NOTE_OP_VOTE);
	write_byte(kind);
	if (kind)
	{
		write_byte((!g_volunteer[id] && !g_barred[id] ? 1 : 0) | (g_volunteer[id] ? 2 : 0));
		w_note_short(clamp(floatround((kind == 4 ? g_mut_end[side] : g_vote_end[side]) - get_gametime()), 0, 32767));
		write_byte(clamp(yes, 0, 255));
		write_byte(clamp(no, 0, 255));
		write_byte(kind == 4 ? g_mut_vote[id] : 0);
		write_string(name);
		write_byte(clamp(n, 0, 255));
		new few = min(n, 4);
		write_byte(few);
		// who has most votes first; the AI commander, when it stands, is always the last of those sent
		new bool:used[ST_VOTE_ITEMS];
		new bool:ai = n > 0 && ids[n - 1] == ST_VOTE_AI;
		for (new k = 0; k < few; k++)
		{
			new best = -1;
			if (ai && k == few - 1)
			{
				best = n - 1;
			}
			else
			{
				for (new i = 0; i < (ai ? n - 1 : n); i++)
				{
					if (!used[i] && (best < 0 || votes[i] > votes[best]))
					{
						best = i;
					}
				}
			}
			used[best] = true;
			cand_name(ids[best], name, 27);
			w_note_short(ids[best] == ST_VOTE_AI ? 0 : get_user_userid(ids[best]));
			write_byte(clamp(votes[best], 0, 255));
			write_byte(g_vote_for[id] == ids[best] ? 1 : 0);
			write_string(name);
		}
	}
	message_end();
}

/// Everybody of a side (0 both).
vote_send_side(side)
{
	for (new id = 1; id < ST_SLOTS; id++)
	{
		if (is_human(id) && side_of(id) > 0 && (!side || side_of(id) == side))
		{
			vote_send(id);
		}
	}
}

/// st_vote_for <user id> (0 the AI commander): a vote from the strip.
public cmd_vote_for(id)
{
	new side = side_of(id);
	if (!g_active || side < 1 || !is_human(id) || g_vote_stage[side] == VS_NONE)
	{
		return PLUGIN_HANDLED;
	}
	new arg[12];
	read_argv(1, arg, charsmax(arg));
	new who = arg[0] ? vote_pick_of(side, str_to_num(arg)) : 0;
	if (!who)
	{
		note(id, ST_NK_DENIED, ST_NF_PERSONAL, 0, "Vote", "", "That player can no longer command your side.");
		return PLUGIN_HANDLED;
	}
	g_vote_for[id] = who;
	vote_check(side, false);
	vote_send_side(side);
	return PLUGIN_HANDLED;
}

/// st_mutiny_say <1 yes | 2 no>: an answer to the mutiny from the strip.
public cmd_mutiny_say(id)
{
	new side = side_of(id);
	new arg[4];
	read_argv(1, arg, charsmax(arg));
	new say = str_to_num(arg);
	if (g_active && side > 0 && is_human(id) && g_mut_open[side] && g_commander[side] != id && (say == 1 || say == 2))
	{
		g_mut_vote[id] = say;
		mutiny_check(side, false);
		vote_send_side(side);
	}
	return PLUGIN_HANDLED;
}

/// One player: the popup, or the old line. 1 when he got the popup.
note_one(id, kind, flags, side, const title[], const plural[], const detail[])
{
	if (!is_human(id))
	{
		return 0;
	}
	if (note_has(id))
	{
		new t[NOTE_TITLE], d[NOTE_DETAIL], p[NOTE_PLURAL];
		copy(t, charsmax(t), title);
		copy(d, charsmax(d), detail);
		copy(p, charsmax(p), plural);
		engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_note, Float:{0.0, 0.0, 0.0}, id);
		write_byte(NOTE_OP_NOTE);
		write_byte(kind);
		write_byte(flags & 15);
		write_byte(clamp(side, 0, St_Sides()));
		write_string(t);
		write_string(d);
		write_string(p);
		message_end();
		return 1;
	}
	if (flags & ST_NF_CENTRE)
	{
		client_print(id, print_center, "%s", detail);
	}
	else if (flags & ST_NF_BARE)
	{
		client_print(id, print_chat, "%s", detail);
	}
	else
	{
		client_print(id, print_chat, "[STRATEGY] %s", detail);
	}
	return 0;
}

/// To a player, a side (ST_TO_SIDE), or everyone; skip leaves one out. Returns how many got the popup.
note_to(to, kind, flags, side, const title[], const plural[], const detail[], skip = 0)
{
	if (to >= 1 && to < ST_SLOTS)
	{
		return note_one(to, kind, flags, side, title, plural, detail);
	}
	new n = 0, maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (id == skip || !is_human(id))
		{
			continue;
		}
		if (to == ST_TO_ALL || (to > 1000 && side_of(id) == to - 1000))
		{
			n += note_one(id, kind, flags, side, title, plural, detail);
		}
	}
	return n;
}

/// note_to with a format.
note(to, kind, flags, side, const title[], const plural[], const fmt[], any:...)
{
	new detail[192];
	vformat(detail, charsmax(detail), fmt, 8);
	return note_to(to, kind, flags, side, title, plural, detail);
}

w_note_short(v)
{
	write_byte(v & 255);
	write_byte((v >> 8) & 255);
}

/// ts_matchmode brought a side's wave: the next one is an interval from now.
public tsm_wave(side, number)
{
	if (St_IsSide(side))
	{
		g_wave_next[side] = get_gametime() + get_pcvar_float(g_cv_resp_wave);
	}
}

/// What a side earns a minute: its paying refineries and its deployed truck, as income_tick pays them.
side_income(side)
{
	new Float:sum = 0.0;
	for (new i = 1; i <= g_node_n; i++)
	{
		if (g_node_owner[i] == side && node_pays(i))
		{
			sum += get_pcvar_float(g_cv_ref_amount) * g_node_rich[i];
		}
	}
	new credits = floatround(sum);
	if (g_truck_placed[side] && g_truck_alive[side] && g_truck_deployed[side])
	{
		credits += max(get_pcvar_num(g_cv_truck_income), 0);
	}
	return credits * 60 / max(get_pcvar_num(g_cv_ref_tick), 1);
}

/// How many of a side are dead and waiting.
side_waiting(side)
{
	new n = 0, maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if (!is_user_connected(id) || is_user_alive(id) || side_of(id) != side)
		{
			continue;
		}
		n++;
	}
	return n;
}

/// Both sides for the team select window (15.10): to every person whose game has it, when it changes and every 5 seconds. A side's commander
/// is no secret: its scoreboard says him to all.
sides_tick(Float:now)
{
	new mode[8], gap = 255;
	get_cvar_string("tsm_balance_mode", mode, charsmax(mode));
	if (!equali(mode, "off") && !equali(mode, "warn"))
	{
		gap = clamp(get_cvar_num("tsm_balance_gap"), 0, 254);
	}
	new z1 = clamp(zones_of(1), 0, 255), z2 = clamp(zones_of(2), 0, 255), on = g_phase == ST_PHASE_PLAY ? 1 : 0;
	new sig = (((side_chair(1) * 131 + side_chair(2)) * 131 + z1) * 131 + z2) * 512 + gap * 2 + on;
	// three or four sides: their commanders and zones after the two sides' bytes (none has a commander until the library takes them)
	new sides = clamp(get_cvar_num("st_sides_play"), 2, ST_SIDES_MAX), c3 = 0, c4 = 0, z3 = 0, z4 = 0;
	if (sides > 2)
	{
		c3 = St_IsSide(3) ? side_chair(3) : 0;
		c4 = St_IsSide(4) ? side_chair(4) : 0;
		z3 = clamp(zones_of(3), 0, 255);
		z4 = clamp(zones_of(4), 0, 255);
		sig += (((c3 * 131 + c4) * 131 + z3) * 131 + z4) * 7919;
	}
	// and after those: the sides that are out (a bit a side), and the side whose total victory is nearest (0 none)
	new out = 0, holding = 0;
	if (sides > 2 && g_phase == ST_PHASE_PLAY)
	{
		new hold = max(get_pcvar_num(g_cv_win_hold), 0);
		for (new s = 1; s <= sides; s++)
		{
			if (!side_players(s) || (g_rules == ST_RULES_SCORE && g_out[s]) || (g_resp_mode == ST_RESPAWN_TICKETS && tsm_pool_get(s) <= 0 && !side_living(s)))
			{
				out |= 1 << (s - 1);
			}
			if (hold > 0 && g_hold[s] > 0 && (!holding || g_hold[s] > g_hold[holding]))
			{
				holding = s;
			}
		}
		sig += (out * 8 + holding) * 104729;
	}
	// the tickets rules: every side's match tickets, who bleeds, the seconds left (a client counts those down between two messages)
	// decided, it keeps the last ones (the bar showed zones in their place), with no clock and nobody bleeding
	new bool:ended = g_phase == ST_PHASE_END, bool:score = g_rules == ST_RULES_SCORE && (g_phase == ST_PHASE_PLAY || ended), bleeds = 0;
	for (new s = 1; s <= sides && score; s++)
	{
		bleeds |= (!ended && g_score_rate[s] > 0) ? 1 << (s - 1) : 0;
		sig = sig * 31 + g_score[s];
	}
	sig = (sig * 17 + bleeds) * 37 + g_key_zone;
	new maxp = get_maxplayers();
	for (new id = 1; id <= maxp && id < ST_SLOTS; id++)
	{
		if ((g_sides_sig[id] == sig && now < g_sides_at[id]) || !note_has(id))
		{
			continue;
		}
		g_sides_sig[id] = sig;
		g_sides_at[id] = now + 5.0;
		engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_note, Float:{0.0, 0.0, 0.0}, id);
		write_byte(NOTE_OP_SIDES);
		write_byte(side_chair(1));
		write_byte(side_chair(2));
		write_byte(z1);
		write_byte(z2);
		write_byte(gap);
		write_byte(on);
		if (sides > 2)
		{
			write_byte(sides);
			write_byte(c3);
			write_byte(c4);
			write_byte(z3);
			write_byte(z4);
			write_byte(out);
			write_byte(holding);
		}
		else if (score)
		{
			write_byte(2);   // an older game stops here
		}
		if (score)
		{
			write_byte(ST_RULES_SCORE);
			w_note_short(ended ? -1 : g_score_left);
			write_byte(bleeds);
			for (new s = 1; s <= sides; s++)
			{
				w_note_short(clamp(g_score[s], 0, 32767));
			}
			write_byte(g_key_zone);
		}
		message_end();
	}
}

/// The side's status panel for an H9 game (15.10): what hud_tick prints as text. True when it was sent.
bool:note_status(id, s, Float:now)
{
	if (!note_has(id))
	{
		return false;
	}
	new f = 0;
	if (g_commander[s] == id)
	{
		f |= 1;
	}
	if (g_resp_mode == ST_RESPAWN_TICKETS)
	{
		f |= 2;
	}
	if (!g_resp_open[s] && g_phase == ST_PHASE_PLAY)
	{
		f |= barracks_ready(s) ? 8 : 4;
	}
	new hold = max(get_pcvar_num(g_cv_win_hold), 0);
	new holds[ST_SIDES + 1] = {-1, -1, -1, -1, -1};
	new foe = foe_of(s);
	for (new t = 1; t <= St_Sides(); t++)
	{
		if (g_hold[t] > 0 && hold > 0)
		{
			holds[t] = max(hold - g_hold[t], 0);
		}
	}
	new cname[32];
	commander_name(s, cname, charsmax(cname));
	new pool = g_pool[s];
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_note, Float:{0.0, 0.0, 0.0}, id);
	write_byte(NOTE_OP_STATUS);
	write_byte(s);
	write_byte(f);
	write_byte(pool & 255);
	write_byte((pool >> 8) & 255);
	write_byte((pool >> 16) & 255);
	write_byte((pool >> 24) & 255);
	new zall = max(g_zone_n, zones_of(s) + zones_of(foe)), nall = max(g_node_n, nodes_of(s) + nodes_of(foe));
	write_byte(clamp(zones_of(s), 0, 255));
	write_byte(clamp(zones_of(foe), 0, 255));
	write_byte(clamp(zall, 0, 255));
	write_byte(clamp(nodes_of(s), 0, 255));
	write_byte(clamp(nodes_of(foe), 0, 255));
	write_byte(clamp(nall, 0, 255));
	w_note_short(g_resp_mode == ST_RESPAWN_TICKETS ? clamp(tsm_pool_get(s), 0, 32767) : 0);
	w_note_short(g_vote_stage[s] != VS_NONE ? clamp(floatround(g_vote_end[s] - now), 0, 32767) : 0);
	w_note_short(g_mut_open[s] ? clamp(floatround(g_mut_end[s] - now), 0, 32767) : 0);
	w_note_short(holds[s]);
	w_note_short(foe_hold(s, holds));
	write_string(cname);
	// what the HUD's own clusters add; an older game reads up to the name
	new waiting = side_waiting(s);
	new bool:timed = (g_phase == ST_PHASE_PLAY && g_resp_open[s] && g_wave_next[s] > 0.0);
	write_byte(clamp(tsm_class_of(id), 0, 255));
	w_note_short(clamp(side_income(s), 0, 32767));
	w_note_short(g_phase == ST_PHASE_PLAY ? clamp(floatround(now - g_play_start, floatround_floor), 0, 32767) : 0);
	write_byte(timed ? clamp(floatround(g_wave_next[s] - now, floatround_ceil), 0, 254) : 255);
	write_byte(clamp(get_pcvar_num(g_cv_resp_wave), 0, 255));
	write_byte(clamp(waiting, 0, 255));
	write_string("");   // once the names of who waits: the owner wants the number alone
	// 1: nobody respawns for want of supplies, not of credits (the client's banner says which)
	write_byte((g_phase == ST_PHASE_PLAY && !g_resp_open[s] && barracks_ready(s) && !barracks_supplied(s)) ? 1 : 0);
	message_end();
	return true;
}

public nat_notify(plugin, params)
{
	if (!g_active || params < 7)
	{
		return 0;
	}
	new title[NOTE_TITLE], plural[NOTE_PLURAL], detail[192];
	get_string(5, title, charsmax(title));
	get_string(6, plural, charsmax(plural));
	vdformat(detail, charsmax(detail), 7, 8);
	return note_to(get_param(1), get_param(2), get_param(3), get_param(4), title, plural, detail);
}

public bool:nat_notify_progress(plugin, params)
{
	new id = get_param(1);
	if (!g_active || params < 7 || !note_has(id))
	{
		return false;
	}
	new slot = get_param(2), permille = get_param(5);
	new text[72];
	vdformat(text, charsmax(text), 7, 8);
	new tenths = clamp(floatround(get_param_f(6) * 10.0), 1, 255);
	engfunc(EngFunc_MessageBegin, MSG_ONE, g_msg_note, Float:{0.0, 0.0, 0.0}, id);
	write_byte(NOTE_OP_PROGRESS);
	write_byte(clamp(slot, 0, 3));
	write_byte(get_param(3));
	write_byte(get_param(4) & (3 | ST_NF_GOOD));
	w_note_short(permille < 0 ? -1 : clamp(permille, 0, 1000));
	write_byte(tenths);
	write_string(text);
	message_end();
	return true;
}

public bool:nat_notify_has(plugin, params)
{
	return note_has(get_param(1));
}

/* ---- the admin's commands --------------------------------------------------------------------------- */

public cmd_status(id, level, cid)
{
	if (!cmd_access(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	new names[6][12] = { "off", "lobby", "vote", "countdown", "play", "end" };
	console_print(id, "[STRATEGY] build %s, map %s, claimed %d, core %d, phase %s, respawn mode %d (0 credits, 1 tickets, 2 free), cost %d",
		ST_BUILD, g_mapname, g_active, g_have_core, names[clamp(g_phase, 0, 5)], g_resp_mode, respawn_cost());
	new cname[32], kind[16];
	for (new s = 1; s <= St_Sides(); s++)
	{
		commander_name(s, cname, charsmax(cname));
		console_print(id, "  side %d: commander %s, credits %d, tickets %d, zones %d, refineries %d, buildings %d of %d standing, truck %s, barracks %d, respawns %s, vote stage %d, mutiny %d, goals held %ds",
			s, cname[0] ? cname : "(empty)", g_pool[s], tsm_pool_get(s), zones_of(s), nodes_of(s), buildings_alive(s), buildings_placed(s),
			g_truck_placed[s] ? (g_truck_alive[s] ? "standing" : "destroyed") : "none", barracks_ready(s), g_resp_open[s] ? "open" : "shut",
			g_vote_stage[s], g_mut_open[s], g_hold[s]);
	}
	if (g_rules == ST_RULES_SCORE)
	{
		console_print(id, "  by tickets (st_win_mode 1): %d to %d of %d, bleeding %d and %d a minute, barracks %d and %d, %d s left", g_score[1], g_score[2], g_score_start,
			g_score_rate[1], g_score_rate[2], barracks_up(1), barracks_up(2), g_score_left);
	}
	console_print(id, "  zones %d, nodes %d, goals %d (all at once, held %ds), timelimit %d min", g_zone_n, g_node_n, win_flags(),
		get_pcvar_num(g_cv_win_hold), get_pcvar_num(g_cv_timelimit));
	for (new z = 1; z <= g_zone_n; z++)
	{
		console_print(id, "  zone %d %c %s: held by %d (taking %d), base %d, start %d, r %.0f, h %.0f, links %s (mask %d), defenders %d%s", z, g_zone_letter[z] ? g_zone_letter[z] : '?',
			g_zone_name[z], g_zone_owner[z], g_zone_taker[z], g_zone_base[z], g_zone_start[z], g_zone_rad[z], g_zone_height[z], g_zone_linkstr[z], g_zone_links[z],
			g_zone_def[z], g_zone_def_on[z] ? " (posted)" : "");
	}
	for (new b = 1; b <= St_Sides(); b++)
	{
		if (g_base_have[b])
		{
			console_print(id, "  base %d at %.0f %.0f %.0f, yaw %.0f, barracks %s", b, g_base_org[b][0], g_base_org[b][1], g_base_org[b][2], g_base_yaw[b], g_base_has_barracks[b] ? "given" : "600 in front of the truck");
		}
	}
	for (new n = 1; n <= g_node_n; n++)
	{
		console_print(id, "  node %d: refinery of side %d, richness %.2f, zone %d, %s", n, g_node_owner[n], g_node_rich[n], g_node_zone[n], node_pays(n) ? "paying" : "not paying");
	}
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		if (g_sp_used[h])
		{
			spawn_kind_name(g_sp_kind[h], kind, charsmax(kind));
			console_print(id, "  spawn %d: side %d, %s, %s, at %.0f %.0f %.0f", h, g_sp_side[h], kind,
				g_sp_ready[h] ? "ready" : "not ready", g_sp_org[h][0], g_sp_org[h][1], g_sp_org[h][2]);
		}
	}
	return PLUGIN_HANDLED;
}

/// amx_st_commander <player> (his side), or amx_st_commander 0 <side> to empty that chair.
public cmd_set_cmdr(id, level, cid)
{
	if (!St_DevAccess(id, level, cid, 2))
	{
		return PLUGIN_HANDLED;
	}
	new arg[32], sarg[4];
	read_argv(1, arg, charsmax(arg));
	read_argv(2, sarg, charsmax(sarg));
	if (equali(arg, "ai"))
	{
		console_print(id, admin_set_ai(str_to_num(sarg), true) ? "[STRATEGY] The AI commands." : "[STRATEGY] In a match, with the side: amx_st_commander ai <1|2>.");
		return PLUGIN_HANDLED;
	}
	if (equal(arg, "0"))
	{
		new side = str_to_num(sarg);
		console_print(id, admin_set_commander(side, 0) ? "[STRATEGY] The chair is empty." : "[STRATEGY] Give the side: amx_st_commander 0 <1|2>.");
		return PLUGIN_HANDLED;
	}
	new who = cmd_target(id, arg, CMDTARGET_ALLOW_SELF | CMDTARGET_NO_BOTS);
	if (!who)
	{
		return PLUGIN_HANDLED;
	}
	console_print(id, admin_set_commander(side_of(who), who) ? "[STRATEGY] Done." : "[STRATEGY] That player is on no side, or this is no Strategy map.");
	return PLUGIN_HANDLED;
}

/// The AI into a side's chair (an admin, a test) or out of it: from the vote to the end of play. Ends the side's vote.
bool:admin_set_ai(side, bool:on)
{
	if (!g_active || !St_IsSide(side) || g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		return false;
	}
	ai_mode();
	if (on && !g_ai_brain)
	{
		return false;
	}
	g_vote_stage[side] = VS_NONE;
	vote_menus_close(side);
	if (on && !g_ai[side])
	{
		ai_takes_chair(side, "is set by an admin");
	}
	else if (!on)
	{
		set_ai(side, false);
	}
	after_vote();
	return true;
}

bool:admin_set_commander(side, who)
{
	if (!St_IsSide(side) || !g_active)
	{
		return false;
	}
	if (who && (!is_human(who) || side_of(who) != side))
	{
		return false;
	}
	g_vote_stage[side] = VS_NONE;
	vote_menus_close(side);
	set_commander(side, who);
	if (!who)
	{
		set_ai(side, false);   // empty means empty: the AI goes too
	}
	after_vote();
	return true;
}

public cmd_credits(id, level, cid)
{
	if (!St_DevAccess(id, level, cid, 3))
	{
		return PLUGIN_HANDLED;
	}
	new arg[16];
	read_argv(1, arg, charsmax(arg));
	new side = str_to_num(arg);
	read_argv(2, arg, charsmax(arg));
	if (!St_IsSide(side) || !g_active)
	{
		console_print(id, "[STRATEGY] The side is 1 or 2, on a Strategy map.");
		return PLUGIN_HANDLED;
	}
	console_print(id, "[STRATEGY] Side %d has %d credit(s).", side, pool_change(side, str_to_num(arg)));
	return PLUGIN_HANDLED;
}

public cmd_end(id, level, cid)
{
	if (!St_DevAccess(id, level, cid, 2))
	{
		return PLUGIN_HANDLED;
	}
	new arg[8];
	read_argv(1, arg, charsmax(arg));
	new w = str_to_num(arg);
	if (w < 0 || w > St_Sides() || g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		console_print(id, "[STRATEGY] No match to end, or the side is not 0, 1 or 2.");
		return PLUGIN_HANDLED;
	}
	finish(w, 0);
	return PLUGIN_HANDLED;
}

/// amx_st_start: the lobby is cut short and the match begins now, whatever st_lobby_time and st_lobby_min_side say (a bot test too).
public cmd_start(id, level, cid)
{
	if (!St_DevAccess(id, level, cid, 1))
	{
		return PLUGIN_HANDLED;
	}
	if (!g_active || g_phase != ST_PHASE_LOBBY)
	{
		console_print(id, "[STRATEGY] No lobby to cut short (not a Strategy map, or a match is under way).");
		return PLUGIN_HANDLED;
	}
	if (!begin_from_lobby(id ? id : -1))
	{
		console_print(id, "[STRATEGY] ts_matchmode would not begin a match now (a halted match resumes on its own).");
		return PLUGIN_HANDLED;
	}
	console_print(id, "[STRATEGY] The lobby is cut short: the match begins.");
	return PLUGIN_HANDLED;
}

/* ---- the natives ------------------------------------------------------------------------------------- */

bool:valid_side(side)
{
	return St_IsSide(side);
}

public nat_active(plugin, params)
{
	return g_active;
}

public nat_side(plugin, params)
{
	new id = get_param(1);
	return g_active ? side_of(id) : 0;
}

/// st_dev_access(id): 1 he may use the test commands, 0 not, 2 the server's own admins may (st_dev.inc).
public nat_dev_access(plugin, params)
{
	new id = get_param(1);
	if (!get_pcvar_num(g_cv_dev_h9))
	{
		return 2;
	}
	if (id < 1)
	{
		return 1;   // the server's console, and rcon
	}
	return (id <= MaxClients && is_user_connected(id) && h9p_has_role(id, "h9_admin")) ? 1 : 0;
}

public nat_play_time(plugin, params)
{
	new id = get_param(1);
	return (g_active && id >= 1 && id < ST_SLOTS) ? g_played[id] : 0;
}

public nat_is_bot(plugin, params)
{
	new id = get_param(1);
	return id >= 1 && id < ST_SLOTS && is_user_connected(id) && is_user_bot(id);
}

public nat_phase(plugin, params)
{
	return g_phase;
}

public nat_end(plugin, params)
{
	new w = get_param(1);
	if (w < 0 || w > St_Sides() || g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		return 0;
	}
	finish(w, get_param(2));
	return 1;
}

public nat_play_seconds(plugin, params)
{
	if (g_phase != ST_PHASE_PLAY)
	{
		return 0;
	}
	return floatround(get_gametime() - g_play_start, floatround_floor);
}

public nat_commander(plugin, params)
{
	new side = get_param(1);
	return valid_side(side) ? g_commander[side] : 0;
}

public nat_is_commander(plugin, params)
{
	new id = get_param(1);
	if (!g_active || id < 1 || id >= ST_SLOTS)
	{
		return 0;
	}
	new side = side_of(id);
	return valid_side(side) && g_commander[side] == id;
}

public nat_commander_set(plugin, params)
{
	return admin_set_commander(get_param(1), get_param(2));
}

public nat_commander_present(plugin, params)
{
	return has_commander(get_param(1)) ? 1 : 0;
}

/// st_commander_name(side, out[], len): 1 when somebody commands.
public nat_commander_name(plugin, params)
{
	new side = get_param(1), name[32];
	if (valid_side(side))
	{
		commander_name(side, name, charsmax(name));
	}
	set_string(2, name, get_param(3));
	return name[0] ? 1 : 0;
}

public nat_ai_commander(plugin, params)
{
	new side = get_param(1);
	return (valid_side(side) && g_ai[side]) ? 1 : 0;
}

public nat_ai_commander_set(plugin, params)
{
	return admin_set_ai(get_param(1), get_param(2) != 0) ? 1 : 0;
}

/// st_ai_spend(side, amount): st_pool_spend's rules for the AI in the chair.
public nat_ai_spend(plugin, params)
{
	new side = get_param(1), amount = get_param(2);
	if (!g_active || !valid_side(side) || !g_ai[side] || g_phase != ST_PHASE_PLAY
		|| !St_CanSpend(g_pool[side], amount, true, st_reserve_now()))
	{
		return 0;
	}
	pool_change(side, -amount);
	return 1;
}

/// st_vote_candidate(side, index, &id, name[], len, &votes): a candidate of the side's open vote (id 0: the AI), 0 past the last.
public nat_vote_candidate(plugin, params)
{
	new side = get_param(1), k = get_param(2);
	if (!valid_side(side) || k < 0 || g_vote_stage[side] == VS_NONE)
	{
		return 0;
	}
	new ids[ST_VOTE_ITEMS], votes[ST_VOTE_ITEMS], vol[ST_VOTE_ITEMS], line[ST_VOTE_ITEMS], name[32];
	if (k >= candidates(side, ids, votes, vol, line))
	{
		return 0;
	}
	cand_name(ids[k], name, charsmax(name));
	set_param_byref(3, ids[k] == ST_VOTE_AI ? 0 : ids[k]);
	set_string(4, name, get_param(5));
	set_param_byref(6, votes[k]);
	return 1;
}

public nat_pool_get(plugin, params)
{
	new side = get_param(1);
	return valid_side(side) ? g_pool[side] : 0;
}

public nat_pool_add(plugin, params)
{
	new side = get_param(1);
	if (!g_active || !valid_side(side))
	{
		return 0;
	}
	return pool_change(side, get_param(2));
}

public nat_pool_spend(plugin, params)
{
	new id = get_param(1);
	new amount = get_param(2);
	if (!g_active || id < 1 || id >= ST_SLOTS || g_phase != ST_PHASE_PLAY)
	{
		return 0;
	}
	new side = side_of(id);
	if (!valid_side(side) || !St_CanSpend(g_pool[side], amount, g_commander[side] == id, st_reserve_now()))
	{
		return 0;
	}
	pool_change(side, -amount);
	return 1;
}

/// st_wave_forced(side): the side's dead about to be brought back by a wave that is paid for already (st_forcewave) cost
/// nothing as they are armed, and the side's wave timer starts again.
public nat_wave_forced(plugin, params)
{
	new side = get_param(1);
	if (!g_active || !valid_side(side))
	{
		return 0;
	}
	new Float:until = get_gametime() + 5.0;
	new most = get_maxplayers();
	for (new id = 1; id <= most && id < ST_SLOTS; id++)
	{
		if (is_user_connected(id) && !is_user_alive(id) && side_of(id) == side)
		{
			g_free_until[id] = until;
		}
	}
	if (g_resp_open[side])
	{
		tsm_wave_seconds(side, get_pcvar_float(g_cv_resp_wave));
		g_wave_next[side] = get_gametime() + get_pcvar_float(g_cv_resp_wave);
	}
	return 1;
}

/* the tickets rules (13.0) */

public nat_win_rules(plugin, params)
{
	return g_active ? g_rules : ST_RULES_TOTAL;
}

public nat_score(plugin, params)
{
	new side = get_param(1);
	new bool:on = valid_side(side) && g_active && g_rules == ST_RULES_SCORE && g_phase >= ST_PHASE_COUNTDOWN;
	if (params >= 2)
	{
		set_param_byref(2, on ? g_score_start : 0);
	}
	return on ? g_score[side] : 0;
}

public nat_score_bleed(plugin, params)
{
	new side = get_param(1);
	return (valid_side(side) && g_rules == ST_RULES_SCORE && g_phase == ST_PHASE_PLAY) ? g_score_rate[side] : 0;
}

public nat_score_left(plugin, params)
{
	return (g_active && g_rules == ST_RULES_SCORE && g_phase >= ST_PHASE_COUNTDOWN) ? g_score_left : -1;
}

public nat_base_barracks(plugin, params)
{
	new side = get_param(1);
	return valid_side(side) ? barracks_up(side) : 0;
}

public nat_key_zone(plugin, params)
{
	return (g_active && g_rules == ST_RULES_SCORE && g_phase >= ST_PHASE_COUNTDOWN) ? g_key_zone : 0;
}

public nat_base_edge(plugin, params)
{
	new side = get_param(1);
	return valid_side(side) ? St_BaseEdge(g_truck_placed[side], g_truck_alive[side], barracks_up(side), g_had_barracks[side]) : 0;
}

public nat_tickets_get(plugin, params)
{
	new side = get_param(1);
	return (g_active && valid_side(side)) ? tsm_pool_get(side) : 0;
}

public nat_tickets_add(plugin, params)
{
	new side = get_param(1);
	if (!g_active || !valid_side(side))
	{
		return 0;
	}
	return tickets_change(side, get_param(2));
}

public nat_zone_register(plugin, params)
{
	if (g_zone_n >= ST_MAX_ZONES)
	{
		return 0;
	}
	new z = ++g_zone_n;
	get_array_f(1, g_zone_org[z], 3);
	g_zone_rad[z] = get_param_f(2);
	g_zone_owner[z] = 0;
	g_zone_taker[z] = 0;
	g_zone_letter[z] = 0;
	g_zone_name[z][0] = 0;
	g_zone_height[z] = 192.0;
	g_zone_linkstr[z][0] = 0;
	g_zone_links[z] = 0;
	g_zone_base[z] = 0;
	g_zone_start[z] = 0;
	g_zone_defn[z] = -1;
	g_zone_kind[z] = -1;
	g_zone_prog[z] = -1;
	return z;
}

public nat_zone_report(plugin, params)
{
	new z = get_param(1), owner = get_param(2), taker = get_param(3);
	new prog = (params >= 4) ? get_param(4) : -1;   // a caller built before the progress was a parameter sends three
	if (z < 1 || z > g_zone_n || owner < 0 || owner > St_Sides() || taker < 0 || taker > St_Sides())
	{
		return 0;
	}
	new was = g_zone_owner[z];
	if (was != owner)
	{
		g_zone_since[z] = get_gametime();
	}
	g_zone_owner[z] = owner;
	if (owner && owner != was && g_phase == ST_PHASE_PLAY)
	{
		sum_zone(z, owner);
	}
	g_zone_taker[z] = taker;
	g_zone_prog[z] = taker ? clamp(prog, -1, 100) : -1;
	if (was == 0 && owner != 0)
	{
		defenders_off(z);   // taken: its defenders are gone for the rest of the match, also when it is neutral again
		g_zone_def_back[z] = 0.0;
		g_zone_def_done[z] = true;
	}
	else if (was != 0 && owner == 0 && g_zone_base[z] == 0 && g_phase == ST_PHASE_PLAY)
	{
		new back = get_pcvar_num(g_cv_def_respawn);
		g_zone_def_back[z] = (back > 0 && !g_zone_def_done[z]) ? get_gametime() + float(back) : 0.0;
	}
	return 1;
}

public nat_zone_owner(plugin, params)
{
	new z = get_param(1);
	return (z >= 1 && z <= g_zone_n) ? g_zone_owner[z] : -1;
}

public nat_zone_count(plugin, params)
{
	return g_zone_n;
}

public nat_zone_find(plugin, params)
{
	new l[4];
	get_string(1, l, charsmax(l));
	return zone_by_letter(toupper(l[0]));
}

public nat_zone_info(plugin, params)
{
	new z = get_param(1);
	if (z < 1 || z > g_zone_n)
	{
		return 0;
	}
	set_string(2, g_zone_name[z], get_param(3));
	set_array_f(4, g_zone_org[z], 3);
	set_float_byref(5, g_zone_rad[z]);
	set_float_byref(6, g_zone_height[z]);
	set_param_byref(7, g_zone_base[z]);
	set_param_byref(8, g_zone_start[z]);
	return g_zone_letter[z] ? g_zone_letter[z] : '?';
}

public nat_zone_links(plugin, params)
{
	new z = get_param(1);
	return (z >= 1 && z <= g_zone_n) ? g_zone_links[z] : 0;
}

public nat_zone_can_take(plugin, params)
{
	new z = get_param(1), side = get_param(2);
	if (z < 1 || z > g_zone_n || !valid_side(side))
	{
		return 0;
	}
	return St_ZoneTakeable(g_zone_links[z], held_mask(side), g_zone_owner[z], g_zone_def[z]);
}

public nat_zone_defenders(plugin, params)
{
	new z = get_param(1);
	return (z >= 1 && z <= g_zone_n) ? g_zone_def[z] : 0;
}

public nat_node_info(plugin, params)
{
	new n = get_param(1);
	if (n < 1 || n > g_node_n)
	{
		return 0;
	}
	set_array_f(2, g_node_org[n], 3);
	set_float_byref(3, g_node_rich[n]);
	set_param_byref(4, g_node_zone[n]);
	set_param_byref(5, g_node_home[n]);
	set_string(6, g_node_name[n], get_param(7));
	return 1;
}

public nat_base_info(plugin, params)
{
	new side = get_param(1);
	if (!valid_side(side) || !g_base_have[side])
	{
		return 0;
	}
	set_array_f(2, g_base_org[side], 3);
	set_float_byref(3, g_base_yaw[side]);
	set_array_f(4, g_base_barracks[side], 4);
	set_float_byref(5, g_base_radius[side]);
	return g_base_has_barracks[side] ? 2 : 1;
}

public nat_node_register(plugin, params)
{
	if (g_node_n >= ST_MAX_NODES)
	{
		return 0;
	}
	new n = ++g_node_n;
	get_array_f(1, g_node_org[n], 3);
	new Float:rich = get_param_f(2);
	g_node_rich[n] = (rich > 0.0) ? rich : 1.0;
	g_node_zone[n] = get_param(3);
	g_node_owner[n] = 0;
	g_node_tname[n][0] = 0;
	g_node_name[n][0] = 0;
	g_node_zletter[n] = (g_node_zone[n] >= 1 && g_node_zone[n] <= g_zone_n) ? g_zone_letter[g_node_zone[n]] : 0;
	g_node_home[n] = 0;
	return n;
}

public nat_node_report(plugin, params)
{
	new n = get_param(1), owner = get_param(2);
	new frame = (params >= 3) ? get_param(3) : 0;   // a caller built before the frame was a parameter sends two
	if (n < 1 || n > g_node_n || owner < 0 || owner > St_Sides() || frame < 0 || frame > 2)
	{
		return 0;
	}
	g_node_owner[n] = owner;
	g_node_frame[n] = owner ? 0 : frame;
	return 1;
}

public nat_zone_taker(plugin, params)
{
	new z = get_param(1);
	return (z >= 1 && z <= g_zone_n) ? g_zone_taker[z] : 0;
}

public nat_zone_opens(plugin, params)
{
	return zone_opens(get_param(1), get_param(2));
}

public nat_zone_spawn_why(plugin, params)
{
	return zone_why(get_param(1), get_param(2));
}

public nat_zone_progress(plugin, params)
{
	new z = get_param(1);
	return (z >= 1 && z <= g_zone_n && g_zone_taker[z]) ? g_zone_prog[z] : -1;
}

public nat_node_state(plugin, params)
{
	new n = get_param(1);
	if (n < 1 || n > g_node_n)
	{
		return -1;
	}
	return St_NodeState(g_node_owner[n], g_node_frame[n], node_pays(n));
}

public nat_building_max(plugin, params)
{
	return g_bld_n;
}

public nat_building_info(plugin, params)
{
	new b = get_param(1);
	if (b < 1 || b > g_bld_n)
	{
		return 0;
	}
	set_param_byref(2, g_bld_side[b]);
	set_param_byref(3, g_bld_ent[b]);
	set_param_byref(4, g_bld_kind[b]);
	set_param_byref(5, g_bld_alive[b]);
	set_param_byref(6, g_bld_ready[b]);
	return 1;
}

public nat_building_ready(plugin, params)
{
	new b = get_param(1);
	if (b < 1 || b > g_bld_n)
	{
		return 0;
	}
	g_bld_ready[b] = get_param(2) != 0;
	return 1;
}

public nat_truck_ent(plugin, params)
{
	new side = get_param(1);
	return (valid_side(side) && g_truck_placed[side]) ? g_truck_ent[side] : 0;
}

/* ---- the commander's marks (3.2, 15.5; M2) -------------------------------------------------------------- */

/// Takes away a side's mark in a slot (-1 all); st_mark_removed for each that was there. Returns how many went.
marks_clear(side, slot)
{
	if (!valid_side(side))
	{
		return 0;
	}
	new n = 0;
	for (new k = 0; k < ST_MARK_SLOTS; k++)
	{
		if ((slot >= 0 && k != slot) || !g_mark_kind[side][k])
		{
			continue;
		}
		g_mark_kind[side][k] = 0;
		g_mark_by[side][k] = 0;
		n++;
		if (g_fw_mark_removed != -1)
		{
			new ret;
			ExecuteForward(g_fw_mark_removed, ret, side, k);
		}
	}
	return n;
}

/// The marks older than st_mark_life go (0: none ever does).
marks_lapse(Float:now)
{
	new Float:life = get_pcvar_float(g_cv_mark_life);
	if (life <= 0.0)
	{
		return;
	}
	for (new side = 1; side <= St_Sides(); side++)
	{
		for (new k = 0; k < ST_MARK_SLOTS; k++)
		{
			if (g_mark_kind[side][k] && now - g_mark_at[side][k] >= life)
			{
				marks_clear(side, k);
			}
		}
	}
}

/// st_mark_info(side, slot, origin): the kind in a slot (0 empty) and its place.
public nat_mark_info(plugin, params)
{
	new side = get_param(1), slot = get_param(2);
	if (!g_active || !valid_side(side) || slot < 0 || slot >= ST_MARK_SLOTS || !g_mark_kind[side][slot])
	{
		new Float:none[3];
		set_array_f(3, none, 3);
		return 0;
	}
	set_array_f(3, g_mark_org[side][slot], 3);
	return g_mark_kind[side][slot];
}

/// st_mark_set(side, kind, origin, slot = -1, by = 0): the slot it went in, -1 refused.
public nat_mark_set(plugin, params)
{
	new side = get_param(1), kind = get_param(2), slot = get_param(4), by = get_param(5);
	if (!g_active || !valid_side(side) || kind < ST_MARK_ATTACK || kind > ST_MARK_KINDS || slot >= ST_MARK_SLOTS
		|| g_phase < ST_PHASE_VOTE || g_phase > ST_PHASE_PLAY)
	{
		return -1;
	}
	new Float:at[3];
	get_array_f(3, at, 3);
	if (slot < 0)
	{
		// a mark of its kind near it moves; else the first empty slot, else the oldest (St_MarkSlot)
		new nearslot = -1, Float:best = floatmax(get_pcvar_float(g_cv_mark_merge), 0.0);
		for (new k = 0; k < ST_MARK_SLOTS; k++)
		{
			if (g_mark_kind[side][k] != kind)
			{
				continue;
			}
			new Float:d = get_distance_f(at, g_mark_org[side][k]);
			if (d <= best)
			{
				best = d;
				nearslot = k;
			}
		}
		slot = St_MarkSlot(g_mark_kind[side], g_mark_order[side], ST_MARK_SLOTS, kind, nearslot);
		if (slot < 0)
		{
			return -1;
		}
	}
	if (g_mark_kind[side][slot] && g_mark_kind[side][slot] != kind)
	{
		marks_clear(side, slot);   // another kind's mark gives way
	}
	g_mark_kind[side][slot] = kind;
	g_mark_org[side][slot] = at;
	g_mark_at[side][slot] = get_gametime();
	g_mark_order[side][slot] = ++g_mark_count;
	g_mark_by[side][slot] = by;
	if (g_fw_mark_placed != -1)
	{
		new ret;
		ExecuteForward(g_fw_mark_placed, ret, side, slot, kind, PrepareArray(_:at, 3, 0));
	}
	return slot;
}

/// st_mark_clear(side, slot = -1): how many went.
public nat_mark_clear(plugin, params)
{
	new side = get_param(1), slot = get_param(2);
	if (!g_active || slot >= ST_MARK_SLOTS)
	{
		return 0;
	}
	return marks_clear(side, slot);
}

public nat_node_owner(plugin, params)
{
	new n = get_param(1);
	return (n >= 1 && n <= g_node_n) ? g_node_owner[n] : -1;
}

public nat_node_count(plugin, params)
{
	return g_node_n;
}

public nat_node_free_near(plugin, params)
{
	new Float:at[3];
	get_array_f(1, at, 3);
	new Float:best = get_param_f(2);
	new pick = 0;
	for (new n = 1; n <= g_node_n; n++)
	{
		if (g_node_owner[n])
		{
			continue;
		}
		new Float:d = get_distance_f(at, g_node_org[n]);
		if (d <= best)
		{
			best = d;
			pick = n;
		}
	}
	return pick;
}

public nat_building_register(plugin, params)
{
	new side = get_param(1);
	if (!valid_side(side) || g_bld_n >= ST_MAX_BUILDINGS)
	{
		return 0;
	}
	new b = ++g_bld_n;
	g_bld_side[b] = side;
	g_bld_ent[b] = get_param(2);
	g_bld_kind[b] = get_param(3);
	g_bld_cost[b] = max(get_param(4), 0);
	g_bld_alive[b] = true;
	g_bld_ready[b] = false;   // a frame until st_building_ready
	return b;
}

public nat_building_report(plugin, params)
{
	new b = get_param(1);
	if (b < 1 || b > g_bld_n)
	{
		return 0;
	}
	new bool:alive = get_param(2) != 0;
	if (g_bld_alive[b] && !alive && g_phase == ST_PHASE_PLAY && St_IsSide(g_bld_side[b]))
	{
		g_sum_blds[g_bld_side[b]]++;
	}
	g_bld_alive[b] = alive;
	return 1;
}

public nat_building_count(plugin, params)
{
	new side = get_param(1);
	return valid_side(side) ? buildings_alive(side) : 0;
}

public nat_truck_register(plugin, params)
{
	new side = get_param(1);
	if (!valid_side(side))
	{
		return 0;
	}
	g_truck_placed[side] = true;
	g_truck_alive[side] = true;
	g_truck_ent[side] = get_param(2);
	g_truck_deployed[side] = get_param(3) != 0;
	return 1;
}

public nat_truck_report(plugin, params)
{
	new side = get_param(1);
	if (!valid_side(side) || !g_truck_placed[side])
	{
		return 0;
	}
	g_truck_alive[side] = get_param(2) != 0;
	g_truck_deployed[side] = get_param(3) != 0;
	return 1;
}

public nat_truck_alive(plugin, params)
{
	new side = get_param(1);
	return valid_side(side) && g_truck_placed[side] && g_truck_alive[side];
}

public nat_spawn_add(plugin, params)
{
	new side = get_param(1), kind = get_param(2);
	if (!valid_side(side) || kind < ST_SPAWN_BARRACKS || kind > ST_SPAWN_APC)
	{
		return 0;
	}
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		if (g_sp_used[h])
		{
			continue;
		}
		g_sp_used[h] = true;
		g_sp_side[h] = side;
		g_sp_kind[h] = kind;
		g_sp_ready[h] = false;
		get_array_f(3, g_sp_org[h], 3);
		g_sp_yaw[h] = get_param_f(4);
		g_sp_ent[h] = get_param(5);
		g_sp_stock[h] = -1;
		g_sp_free[h] = false;
		return h;
	}
	return 0;
}

public nat_spawn_remove(plugin, params)
{
	new h = get_param(1);
	if (h < 1 || h > ST_MAX_SPAWNS || !g_sp_used[h])
	{
		return 0;
	}
	g_sp_used[h] = false;
	for (new id = 1; id < ST_SLOTS; id++)
	{
		if (g_spawn_choice[id] == h)
		{
			g_spawn_choice[id] = 0;
		}
	}
	respawn_update(g_sp_side[h]);
	return 1;
}

/// st_spawn_supply(spawn, amount, bool:nocredit): st_supply's word on a barracks: respawns left there (-1 no limit, 0 closed).
public nat_spawn_supply(plugin, params)
{
	new h = get_param(1);
	if (h < 1 || h > ST_MAX_SPAWNS || !g_sp_used[h])
	{
		return 0;
	}
	new bool:was = g_sp_stock[h] != 0;
	g_sp_stock[h] = get_param(2);
	g_sp_free[h] = get_param(3) != 0;
	if (was != (g_sp_stock[h] != 0))
	{
		respawn_update(g_sp_side[h]);
	}
	return 1;
}

/// st_spawn_ent(spawn): the entity the point stands for (a barracks' building), 0 none.
public nat_spawn_ent(plugin, params)
{
	new h = get_param(1);
	return (h >= 1 && h <= ST_MAX_SPAWNS && g_sp_used[h]) ? g_sp_ent[h] : 0;
}

/// A side's ready barracks that can take somebody: all of them, less those st_supply has emptied.
barracks_supplied(side)
{
	new n = 0;
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		if (g_sp_used[h] && g_sp_side[h] == side && g_sp_kind[h] == ST_SPAWN_BARRACKS && g_sp_ready[h] && g_sp_stock[h] != 0)
		{
			n++;
		}
	}
	return n;
}

/// The least a respawn costs a side: nothing while one of its stocked barracks asks no credits.
respawn_least(side)
{
	for (new h = 1; h <= ST_MAX_SPAWNS; h++)
	{
		if (g_sp_used[h] && g_sp_side[h] == side && g_sp_ready[h] && g_sp_stock[h] != 0 && g_sp_free[h])
		{
			return 0;
		}
	}
	return respawn_cost();
}

public nat_spawn_report(plugin, params)
{
	new h = get_param(1);
	if (h < 1 || h > ST_MAX_SPAWNS || !g_sp_used[h])
	{
		return 0;
	}
	g_sp_ready[h] = get_param(2) != 0;
	respawn_update(g_sp_side[h]);
	return 1;
}

public nat_spawn_list(plugin, params)
{
	new side = get_param(1), most = get_param(3);
	new list[ST_MAX_SPAWNS], n = 0;
	for (new h = 1; h <= ST_MAX_SPAWNS && n < most && n < ST_MAX_SPAWNS; h++)
	{
		if (spawn_usable(h, side))
		{
			list[n++] = h;
		}
	}
	if (n > 0)
	{
		set_array(2, list, n);
	}
	return n;
}

public nat_spawn_info(plugin, params)
{
	new h = get_param(1), z = choice_zone(h);
	if (z)
	{
		new why = z <= g_zone_n ? zone_why(z, g_zone_owner[z]) : ST_ZSW_NOT;
		if (why == ST_ZSW_NOT)
		{
			return 0;
		}
		set_param_byref(2, g_zone_owner[z]);
		set_param_byref(3, ST_SPAWN_ZONE);
		set_param_byref(4, why == ST_ZSW_OPEN);
		set_array_f(5, g_zone_org[z], 3);
		return 1;
	}
	if (h < 1 || h > ST_MAX_SPAWNS || !g_sp_used[h])
	{
		return 0;
	}
	set_param_byref(2, g_sp_side[h]);
	set_param_byref(3, g_sp_kind[h]);
	set_param_byref(4, g_sp_ready[h]);
	set_array_f(5, g_sp_org[h], 3);
	return 1;
}

public nat_can_respawn(plugin, params)
{
	return can_respawn(get_param(1));
}

public nat_respawn_mode(plugin, params)
{
	set_param_byref(1, st_supplies_pay() ? 0 : respawn_cost());
	return g_resp_mode;
}

public nat_spawn_choice(plugin, params)
{
	new id = get_param(1);
	return (id >= 1 && id < ST_SLOTS) ? g_spawn_choice[id] : 0;
}

public nat_spawn_choose(plugin, params)
{
	new id = get_param(1);
	if (!g_active || id < 1 || id >= ST_SLOTS || !is_user_connected(id))
	{
		return 0;
	}
	new h = get_param(2);
	if (h != 0 && !pick_usable(id, h, side_of(id)))
	{
		return 0;
	}
	g_spawn_choice[id] = h;
	return 1;
}

/* ---- the Strategy window's Team tab (st_menu, include\st_menu.inc; docs\STRATEGY.txt 15.8) ----------------------------------- */
/* The chair, the vote, the mutiny and the volunteers as rows: every one carried out by the very functions the chat commands call. */

public st_menu_build(id, tab, page)
{
	if (!g_active || tab != ST_TAB_TEAM || page != 0)
	{
		return;
	}
	new side = side_of(id);
	if (side < 1)
	{
		return;
	}
	new cmdr = g_commander[side];
	new cname[32], note[34], label[32], action[12];
	new bool:taken = has_commander(side);
	commander_name(side, cname, charsmax(cname));
	st_menu_row(STM_HEAD, "Commander", taken ? cname : "empty chair");
	new Float:now = get_gametime();
	if (g_mut_open[side] && taken)
	{
		new left = max(floatround(g_mut_end[side] - now, floatround_ceil), 0);
		new yes = 0, voters = 0;
		new maxp = get_maxplayers();
		for (new v = 1; v <= maxp && v < ST_SLOTS; v++)
		{
			if (v != cmdr && is_human(v) && side_of(v) == side)
			{
				voters++;
				if (g_mut_vote[v] == 1)
				{
					yes++;
				}
			}
		}
		formatex(note, charsmax(note), "%d of %d yes, %d s", yes, voters, left);
		if (cmdr != id)
		{
			formatex(label, charsmax(label), "Mutiny: remove %s", cname);
			st_menu_row(STM_ON | STM_RED | (g_mut_vote[id] == 1 ? STM_SEL : 0), label, note, "A majority of your side's humans removes the commander.", "mut1");
			st_menu_row(STM_ON | (g_mut_vote[id] == 2 ? STM_SEL : 0), "Keep him", g_mut_vote[id] == 2 ? "your vote" : "", "", "mut2");
		}
		else
		{
			st_menu_row(0, "A mutiny vote is on you", note, "Your side votes whether you stay. Lead well.");
		}
		return;
	}
	if (g_vote_stage[side] != VS_NONE)
	{
		new stage = g_vote_stage[side];
		new left = max(floatround(g_vote_end[side] - now, floatround_ceil), 1);
		formatex(note, charsmax(note), "%d s left", left);
		st_menu_row(STM_HEAD | STM_GAP, stage == VS_VOLUNTEER ? "Stand now" : (stage == VS_DRAFT ? "Draft a commander" : "Vote"), note);
		if (!g_volunteer[id] && stage != VS_DRAFT)
		{
			st_menu_row(g_barred[id] ? 0 : STM_ON, "Stand for commander", g_barred[id] ? "You were voted out" : "",
				"Put yourself up for commander: your side votes among those who stand.", "stand");
		}
		if (stage != VS_VOLUNTEER)
		{
			new ids[ST_VOTE_ITEMS], votes[ST_VOTE_ITEMS], vol[ST_VOTE_ITEMS], line[ST_VOTE_ITEMS];
			new n = candidates(side, ids, votes, vol, line);
			for (new i = 0; i < n && i < 8; i++)   // with the two headings, Stand and Close: the page's twelve rows
			{
				cand_name(ids[i], cname, charsmax(cname));
				formatex(label, charsmax(label), "%s", cname);
				formatex(note, charsmax(note), "%d vote%s%s", votes[i], votes[i] == 1 ? "" : "s", g_vote_for[id] == ids[i] ? ", yours" : "");
				formatex(action, charsmax(action), "v%d", ids[i] == ST_VOTE_AI ? 0 : get_user_userid(ids[i]));
				st_menu_row(STM_ON | (g_vote_for[id] == ids[i] ? STM_SEL : 0), label, note, "Your vote for your side's commander. Change it until the vote ends.", action);
			}
		}
		return;
	}
	if (g_phase == ST_PHASE_LOBBY)
	{
		if (g_volunteer[id])
		{
			st_menu_row(STM_ON, "Stop standing", "you stand", "Take back your name from the commander vote.", "unstand");
		}
		else
		{
			st_menu_row(g_barred[id] ? 0 : STM_ON, "Stand for commander", g_barred[id] ? "You were voted out" : "",
				"Put yourself up for commander: the vote opens when the match begins.", "stand");
		}
		return;
	}
	if (cmdr == id)
	{
		st_menu_row(STM_ON | STM_CONFIRM | STM_RED, "Resign", "step down", "Leave the chair: your side votes a new commander.", "resign");
		return;
	}
	if (g_ai[side])
	{
		new bool:alone = side_humans(side) <= 1;
		st_menu_row(g_mutinied[id] ? 0 : STM_ON, "Take over command", g_mutinied[id] ? "You were voted out" : (alone ? "at once" : "by a vote"),
			"The AI commands your side. Alone on your side you take over at once; else your side votes, and the AI commands until then.", "chair");
	}
	else if (!taken)
	{
		if (ai_mode())
		{
			st_menu_row(g_phase >= ST_PHASE_VOTE && g_phase <= ST_PHASE_PLAY ? STM_ON : 0, "Give it to the AI commander", "",
				"The AI builds, researches, orders vehicles and leads your side's AI until somebody takes over.", "aicmd");
		}
		new bool:may = g_phase >= ST_PHASE_VOTE && g_phase <= ST_PHASE_PLAY && !g_mutinied[id] && is_human(id);
		st_menu_row(may ? STM_ON : 0, "Take the empty chair", g_mutinied[id] ? "You were voted out" : (may ? "" : "Not now"),
			"Become your side's commander: the first to ask takes it.", "chair");
		return;
	}
	new term = floatround(now - g_term_start[side], floatround_floor);
	// the AI needs no grace, and one human is enough to vote it out
	new why = St_MutinyMayStart(get_pcvar_num(g_cv_mutiny) != 0, term, g_ai[side] ? 0 : get_pcvar_num(g_cv_mut_grace),
		floatround(g_mut_next[side] - now, floatround_ceil), floatround(g_mut_pnext[id] - now, floatround_ceil),
		side_humans(side), g_ai[side] ? 1 : get_pcvar_num(g_cv_mut_min));
	switch (why)
	{
		case ST_MUTINY_OK: note[0] = EOS;
		case ST_MUTINY_OFF: copy(note, charsmax(note), "Off on this server");
		case ST_MUTINY_FEW: copy(note, charsmax(note), "Too few players");
		case ST_MUTINY_GRACE: formatex(note, charsmax(note), "In %d s", max(get_pcvar_num(g_cv_mut_grace) - term, 1));
		case ST_MUTINY_SIDE: formatex(note, charsmax(note), "Again in %d s", floatround(g_mut_next[side] - now, floatround_ceil));
		default: formatex(note, charsmax(note), "Again in %d s", floatround(g_mut_pnext[id] - now, floatround_ceil));
	}
	st_menu_row(why == ST_MUTINY_OK ? (STM_ON | STM_CONFIRM | STM_RED) : 0, "Start a mutiny vote", note,
		"A majority of your side's humans removes the commander. Use it when he lets the side down.", "mutiny");
}

public st_menu_status(id)
{
	if (!g_active)
	{
		return;
	}
	new side = side_of(id);
	if (side >= 1 && (g_mut_open[side] || g_vote_stage[side] != VS_NONE))
	{
		st_menu_alert(ST_TAB_TEAM);
	}
}

public st_menu_do(id, tab, page, ent, const action[])
{
	if (!g_active || tab != ST_TAB_TEAM)
	{
		return;
	}
	new side = side_of(id);
	if (side < 1)
	{
		return;
	}
	if (equal(action, "stand"))
	{
		volunteer(id);
		st_menu_note(id, STM_NOTE_DONE, "You stand for commander.");
	}
	else if (equal(action, "unstand"))
	{
		cmd_unvolunteer(id);
		st_menu_note(id, STM_NOTE_DONE, "You no longer stand.");
	}
	else if (equal(action, "resign"))
	{
		cmd_resign(id);
		st_menu_close(id);
	}
	else if (equal(action, "chair"))
	{
		cmd_command(id);
		if (g_commander[side] == id)
		{
			st_menu_note(id, STM_NOTE_DONE, "You command your side now: your tabs are open.");
		}
	}
	else if (equal(action, "aicmd"))
	{
		cmd_aicommander(id);
	}
	else if (equal(action, "mutiny"))
	{
		cmd_mutiny(id);
	}
	else if (equal(action, "mut", 3))
	{
		if (g_mut_open[side] && g_commander[side] != id && is_human(id))
		{
			g_mut_vote[id] = (action[3] == '1') ? 1 : 2;
			st_menu_note(id, STM_NOTE_DONE, "Your vote counts.");
			mutiny_check(side, false);
		}
	}
	else if (action[0] == 'v')
	{
		new who = vote_pick_of(side, str_to_num(action[1]));
		if (!who)
		{
			st_menu_note(id, STM_NOTE_REFUSED, "That player can no longer command your side.");
			return;
		}
		g_vote_for[id] = who;
		new wn[32];
		cand_name(who, wn, charsmax(wn));
		st_menu_note(id, STM_NOTE_DONE, "Your vote: %s.", wn);
		vote_check(side, false);
	}
	#pragma unused page
	#pragma unused ent
}
