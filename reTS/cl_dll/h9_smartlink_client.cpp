// H9: the local player's Smart Link locks on the client (h9_smartlink_client.h). ASCII only.
#include "h9_smartlink_client.h"

static int s_count;
static int s_ent[H9SMART_CLIENT_LOCKS];
static float s_scale;

void H9Smart_SetClientLocks(int n, const int *entindex, float scale)
{
	s_count = 0;
	s_scale = scale;
	if (n <= 0 || !entindex)
		return;
	for (int i = 0; i < n && s_count < H9SMART_CLIENT_LOCKS; i++)
		if (entindex[i] > 0)
			s_ent[s_count++] = entindex[i];
}

int H9Smart_GetClientLocks(int *entindex, float *scale)
{
	if (entindex)
		for (int i = 0; i < s_count; i++)
			entindex[i] = s_ent[i];
	if (scale)
		*scale = s_scale;
	return s_count;
}
