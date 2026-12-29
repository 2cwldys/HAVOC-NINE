/*
h9_ownweapons.cpp -- H9: a player's own weapon models over the server's custom hands copies

With h9_customhands 1 or 2 (ts_matchmode, the server's) the server does not send the view model the weapon names
(models/v_m4.mdl): it sends a copy fitted with H9's hands, models/matchmode/<set>/v_m4.mdl, the stock model with other arms. A
player who has put a weapon model of his own in models/ (a new gun, not a new skin) would never see it. While cl_h9_ownweapons
is 1 (the default) the client draws his models/<file> in place of such a copy whenever that file is not the stock one: not the
size and FNV-1a 64 of the file H9 ships (TS 3.0's own, and H9's weapons under models/h9/; the table below). A stock file
keeps the custom hands copy, and with it the generated hands (h9_hands.cpp acts only on models under models/matchmode/). The
server already has every models/<file> precached (ts_matchmode precaches the stock file of each copy it sends, to know its
index), so the engine has it loaded, from the player's own disk. Each copy is looked at once a map: its file is read once, on
the first draw.

0 draws what the server sends, as before.
*/

#include "hud.h"
#include "cl_util.h"
#include "com_model.h"
#include "h9_ownweapons.h"

#include <cstring>
#include <string>

static cvar_t* s_cvOwn = nullptr;

struct H9StockVm
{
	const char* file;   // under models/
	int size;
	unsigned long long fnv;
};

// the files H9 ships, which are TS 3.0's own (the Steam install's, byte for byte) and H9's four weapons
static const H9StockVm s_stock[] =
{
	{"v_ak47.mdl", 573208, 0x57F869109CF42FAFULL},
	{"v_aug.mdl", 327552, 0x75C58DA1D5E84843ULL},
	{"v_beretta.mdl", 749220, 0xDD79F98B10F17D26ULL},
	{"v_berettas.mdl", 841588, 0xD8E165B51B8C87ADULL},
	{"v_bull.mdl", 482476, 0xEF802FCA9A6AE4F6ULL},
	{"v_contender.mdl", 663744, 0xC5A2D25B42577F46ULL},
	{"v_desert.mdl", 406940, 0xFB15C7626900C4E3ULL},
	{"v_fnh.mdl", 322504, 0xF50006CCDFA054BDULL},
	{"v_fnh_akimbo.mdl", 481976, 0x782D332FE271C275ULL},
	{"v_glock18.mdl", 403700, 0xF3F53B7BBDC2BEC8ULL},
	{"v_glock22.mdl", 532472, 0xC821F870760DD0D5ULL},
	{"v_gold.mdl", 419456, 0x3C314847BD3164B8ULL},
	{"v_katana.mdl", 640700, 0xC4BB7FFB996E7D57ULL},
	{"v_knife.mdl", 401128, 0x83299DE2480AE9BFULL},
	{"v_m16.mdl", 683112, 0xAF4157103294AC51ULL},
	{"v_m3.mdl", 594264, 0x21EEBA86F0B167AAULL},
	{"v_m4.mdl", 604192, 0x34FF0C1533C7B141ULL},
	{"v_m60.mdl", 406200, 0xF24DF78DCC8F53C4ULL},
	{"v_m61.mdl", 366824, 0x23764BB716C999CBULL},
	{"v_m82.mdl", 444316, 0x2AA908B581BA1EAAULL},
	{"v_melee.mdl", 486460, 0xE759FA8DFCE3D265ULL},
	{"v_mk23.mdl", 492240, 0x22AE21B37D31874EULL},
	{"v_mk23_akimbo.mdl", 531436, 0xCA6A41BA71225B0DULL},
	{"v_mossberg.mdl", 428356, 0x5A06DCB359225EC6ULL},
	{"v_mp5k.mdl", 524996, 0x2EC72D4F98FDA0C8ULL},
	{"v_mp5sd.mdl", 490832, 0x5B5BBE9836B70C21ULL},
	{"v_pdw.mdl", 373356, 0xCA38130DE3CE2C2CULL},
	{"v_ruger.mdl", 510396, 0xA695524CF4ACD9D9ULL},
	{"v_sawedoff.mdl", 426312, 0x5B1CE7C521958EA2ULL},
	{"v_sealknife.mdl", 649428, 0x6D6765A3132B0FD0ULL},
	{"v_skorpion.mdl", 389144, 0x5F093948B9CE3AEEULL},
	{"v_skorpion_ak.mdl", 423632, 0xBB72E20D49F54518ULL},
	{"v_spas12.mdl", 352212, 0xB07FA134E73ED2BAULL},
	{"v_tmp.mdl", 303316, 0xD8B05A26FDF82152ULL},
	{"v_ump.mdl", 688960, 0x642B0E40A80EE79AULL},
	{"v_usas.mdl", 724744, 0xC81F7751BB8D5D5AULL},
	{"v_uzi.mdl", 362432, 0x44DEFA77E9EA3DAAULL},
	{"v_uzi_akimbo.mdl", 385896, 0xAF4DA12DBD018235ULL},
	{"h9/v_ppsh41.mdl", 1016276, 0x3C7AB31044C6B9DCULL},
	{"h9/v_laserrifle.mdl", 1322104, 0x80117BE6D0EBF617ULL},
	{"h9/v_mechminigun.mdl", 451472, 0x8C65DB0DFE8E08FFULL},
	{"h9/v_mechrocket.mdl", 343452, 0x75C56F6F77FED1B9ULL},
	{"h9/v_mg42.mdl", 806272, 0x8FA78800EDE34578ULL},
	{"h9/v_smartpistol.mdl", 724596, 0x7E08251143A909FAULL}, // the smart pistol on the Glock-18's arms (export-weapons/smartpistol)
	{"h9/v_smartsmg.mdl", 705504, 0xC30428606C75AC7AULL},    // the smart SMG on the MP7-PDW's arms (export-weapons/smartsmg)
	{"h9/v_mininglaser.mdl", 834920, 0xA2E81CFAB9A26C3BULL}, // the mining laser on the M60's arms (export-weapons/mininglaser)
	{"h9/v_flashlight.mdl", 761868, 0x033E47A022F1A203ULL},  // the held flashlight on the Glock-18's right arm, its left parked for the wrist raise (export-weapons/flashlight)
	{"h9/v_sapperstorch.mdl", 1034816, 0xF373031D1EBE7230ULL}, // Strategy's Sapper's Torch on the UMP's arms (export-weapons/sapperstorch)
	{"h9/v_buildkit.mdl", 875652, 0x9B29C64287482B7DULL},     // Strategy's construction kit on the MP5K's arms (export-weapons/buildkit)
	{"h9/v_medpack.mdl", 799916, 0xFC32689DAA32093DULL},      // Strategy's medpack on the Glock-18's arms (export-weapons/medpack)
	{"h9/v_sentrykit.mdl", 1489016, 0xF49A362EB0034CBFULL},   // Strategy's sentry kit on the MP5K's arms (export-weapons/sentrykit)
	{"h9/v_teleporter.mdl", 1436524, 0x9FB02B286F0F9D50ULL},  // Strategy's teleporter kit on the MP5K's arms (export-weapons/teleporter)
	{"h9/v_entmover.mdl", 552792, 0x59821AD16E429CDCULL},   // EntMod's phaser on the Glock-18's arms (export-weapons/entmover)
	{"h9/v_halcyon.mdl", 1129516, 0x49615E7937A0E45EULL},   // Strategy's HR-7 Halcyon on the M4A1's arms (export-weapons/halcyon)
	{"h9/v_ripsaw.mdl", 1002328, 0xC1FAECE1D37ABE03ULL},   // Strategy's army guns (export-weapons/ripsaw)
	{"h9/v_kestrel.mdl", 991420, 0x0AA42C4EB7AE09EBULL},   // Strategy's army guns (export-weapons/kestrel)
	{"h9/v_jackal.mdl", 1137228, 0x4D0ED1655BE668EEULL},   // Strategy's army guns (export-weapons/jackal)
	{"h9/v_monsoon.mdl", 905700, 0x25BB5C53E15A5C65ULL},   // Strategy's army guns (export-weapons/monsoon)
	{"h9/v_mauler.mdl", 880044, 0xBCAD2CBAF27EA416ULL},   // Strategy's army guns (export-weapons/mauler)
	{"h9/v_meridian.mdl", 921004, 0x1C46A589C7E14D14ULL},   // Strategy's army guns (export-weapons/meridian)
	{"h9/v_vulture.mdl", 889484, 0x541758503DF77257ULL},   // Strategy's army guns (export-weapons/vulture)
	{"h9/v_warden.mdl", 1013516, 0x60B91CBBD0F6B593ULL},   // Strategy's army guns (export-weapons/warden)
	{"h9/v_breaker.mdl", 1183040, 0x9F0826C714AB692EULL},   // Strategy's army guns (export-weapons/breaker)
	{"h9/v_frag.mdl", 491848, 0x7610E22CD9935689ULL},   // Strategy's own frag, sword and knife (export-weapons/fieldgear)
	{"h9/v_saber.mdl", 1301208, 0x9E0581A4C9600CFAULL},   // Strategy's own frag, sword and knife (export-weapons/fieldgear)
	{"h9/v_trenchknife.mdl", 1026828, 0x473DA3306102F4B0ULL},   // Strategy's own frag, sword and knife (export-weapons/fieldgear)
	{"h9/v_quarrel.mdl", 900224, 0x043C7171A609A5FAULL},   // Strategy's own rocket launcher (export-weapons/quarrel)
};

struct H9OwnSlot
{
	model_s* from;
	char name[64];
	model_s* to;    // nullptr: draw the copy
};

static H9OwnSlot s_slots[64];
static int s_slotCount = 0;

void H9OwnWeapons_Init()
{
	s_cvOwn = CVAR_CREATE("cl_h9_ownweapons", "1", FCVAR_ARCHIVE); // H9: your own models/v_*.mdl over the server's custom hands copies, when they are not the stock ones (0 the server's copies)
}

static unsigned long long Fnv1a64(const unsigned char* p, int len)
{
	unsigned long long h = 0xcbf29ce484222325ULL;
	for (int i = 0; i < len; i++)
	{
		h ^= p[i];
		h *= 0x100000001b3ULL;
	}
	return h;
}

// whether models/<file> is the stock file H9 ships; a file that is missing counts as stock (nothing of the player's to draw)
static bool IsStock(const char* file, const unsigned char* data, int len)
{
	const unsigned long long h = Fnv1a64(data, len);
	for (const H9StockVm& s : s_stock)
	{
		if (0 == stricmp(s.file, file))
			return s.size == len && s.fnv == h;
	}
	// a weapon H9 does not ship a stock file for: the player's own
	return false;
}

static model_s* Decide(model_s* model)
{
	const char* root = "models/matchmode/";
	const size_t rootLen = strlen(root);
	if (strnicmp(model->name, root, rootLen) != 0)
		return nullptr;
	const char* set = model->name + rootLen;
	const char* slash = strchr(set, '/');
	if (slash == nullptr || slash[1] == '\0')
		return nullptr;
	const std::string file = slash + 1;
	const std::string own = "models/" + file;

	int len = 0;
	unsigned char* data = gEngfuncs.COM_LoadFile(own.c_str(), 5, &len);
	if (data == nullptr)
		return nullptr;
	const bool stock = IsStock(file.c_str(), data, len);
	gEngfuncs.COM_FreeFile(data);
	if (stock)
		return nullptr;

	model_s* to = gEngfuncs.CL_LoadModel(own.c_str(), nullptr);
	if (to == nullptr || to->type != mod_studio)
		return nullptr;
	gEngfuncs.Con_DPrintf("cl_h9_ownweapons: %s is your own model, drawn in place of %s\n", own.c_str(), model->name);
	return to;
}

model_s* H9OwnWeapons_ViewModel(model_s* model)
{
	if (model == nullptr || s_cvOwn == nullptr || s_cvOwn->value == 0.0f)
		return model;

	// a new map frees and reuses models: every decision is made again
	static char s_level[64] = "";
	const char* level = gEngfuncs.pfnGetLevelName();
	if (level != nullptr && 0 != strncmp(level, s_level, sizeof(s_level) - 1))
	{
		strncpy(s_level, level, sizeof(s_level) - 1);
		s_level[sizeof(s_level) - 1] = 0;
		s_slotCount = 0;
	}

	for (int i = 0; i < s_slotCount; i++)
	{
		H9OwnSlot& s = s_slots[i];
		if (s.from == model && 0 == strncmp(s.name, model->name, sizeof(s.name) - 1))
			return s.to != nullptr ? s.to : model;
	}

	model_s* to = Decide(model);
	H9OwnSlot& s = s_slots[s_slotCount < 64 ? s_slotCount++ : 63];
	s.from = model;
	strncpy(s.name, model->name, sizeof(s.name) - 1);
	s.name[sizeof(s.name) - 1] = '\0';
	s.to = to;
	return to != nullptr ? to : model;
}
