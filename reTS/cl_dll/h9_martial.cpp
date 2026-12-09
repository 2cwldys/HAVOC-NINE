// H9: the player's own moves that are still locked, for the prediction of his bare hands (dlls/ts_gun.cpp, common/h9_martial.h)
#include "hud.h"
#include "cl_util.h"
#include "h9_martial.h"

int H9Martial_Own()
{
	return H9Martial_Parse(gEngfuncs.PhysInfo_ValueForKey(H9MARTIAL_KEY));
}
