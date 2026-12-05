/*
 * h9_fallbackmodel -- the model a player is drawn in when his own model is not on the viewer's disk.
 *
 * Every player entity carries the model the game gave it, models/player.mdl (Gordon). A client draws
 * a player in the model file named by his "model" key; when that file is not installed on the
 * client (a custom model he has not downloaded, a model the server never told him to fetch), the
 * client's studio renderer falls back to the entity's own model: Gordon. This plugin lets the server
 * pick that fallback: the entity's model is set to models/player/<name>/<name>.mdl, so a viewer who
 * lacks a player's model sees <name> instead.
 *
 * h9_fallbackmodel "name"   a model folder under models/player, such as seal. Empty (stock): nothing is
 *                           changed and the game's own fallback stays. Read at map start: the model
 *                           has to be precached then, and the cvars of the cfg do not exist yet, so
 *                           the plugin reads its own h9_fallbackmodel.cfg for the name (the same line
 *                           the cvar is set from). A name that is not installed is logged and ignored.
 *
 * The model a player wears is his "model" key, which this plugin never touches: only the entity's
 * model changes, and only when the name is set. Server-side hit boxes and animations come from the
 * entity's model as well, so choose a model with the Specialists' player skeleton (every TS player
 * model has it).
 */

#include <amxmodx>
#include <amxmisc>
#include <fakemeta>

#define PLUGIN  "H9 Fallback Model"
#define VERSION "0.1"
#define AUTHOR  "HAVOC 9"

// Player slots, the same convention ts_matchmode uses (see h9_radio.sma).
#define FB_SLOTS       MAX_PLAYERS

new g_name[32];          // the fallback model's folder, "" when none
new g_index;             // its model index, 0 when none
new g_maxplayers;
new g_cv_model;

public plugin_precache()
{
	g_name[0] = 0;
	g_index = 0;

	new name[32];
	read_cfg_name( name, charsmax( name ));

	if( !name[0] )
		return;

	new path[96];
	formatex( path, charsmax( path ), "models/player/%s/%s.mdl", name, name );

	if( !file_exists( path ))
	{
		log_amx( "[H9FALLBACK] %s is not installed: the game's own fallback model stays.", path );
		return;
	}

	g_index = precache_model( path );
	copy( g_name, charsmax( g_name ), name );
}

public plugin_init()
{
	register_plugin( PLUGIN, VERSION, AUTHOR );

	g_cv_model = register_cvar( "h9_fallbackmodel", "" );   // "" = stock: the game's own fallback model
	g_maxplayers = get_maxplayers();

	if( !g_index )
		return;

	// the cvar shows what was precached, whatever the cfg and the console say after it
	set_pcvar_string( g_cv_model, g_name );

	register_forward( FM_PlayerPostThink, "fw_post_think" );
	log_amx( "[H9FALLBACK] players are drawn as %s where a viewer lacks their model.", g_name );
}

// The game writes its own model on spawn and whenever it likes; one integer compare a frame keeps it ours.
public fw_post_think( id )
{
	if( id < 1 || id > g_maxplayers )
		return FMRES_IGNORED;

	if( pev( id, pev_modelindex ) != g_index )
		set_pev( id, pev_modelindex, g_index );

	return FMRES_IGNORED;
}

// The name from h9_fallbackmodel.cfg: the last uncommented line that sets h9_fallbackmodel.
read_cfg_name( out[], len )
{
	out[0] = 0;

	new path[128], line[160], n, ln;
	get_configsdir( path, charsmax( path ));
	format( path, charsmax( path ), "%s/h9_fallbackmodel.cfg", path );

	if( !file_exists( path ))
		return;

	while( read_file( path, ln++, line, charsmax( line ), n ))
	{
		trim( line );

		if( !line[0] || line[0] == ';' || ( line[0] == '/' && line[1] == '/' ))
			continue;

		if( containi( line, "h9_fallbackmodel" ) != 0 )
			continue;

		new q1 = -1, q2 = -1;

		for( new c = 0; line[c]; c++ )
		{
			if( line[c] == '"' )
			{
				if( q1 < 0 )
					q1 = c;
				else
					q2 = c;
			}
		}

		if( q1 < 0 || q2 < q1 )
			continue;

		new take = q2 - q1 - 1;

		if( take > len )
			take = len;

		out[0] = 0;
		copy( out, take, line[q1 + 1] );
		trim( out );
	}
}
