// H9 gore: the user message H9Gore, the same for the server (h9_gore.cpp) and the client (cl_dll/h9_gore.cpp).
//
// It goes only to a client whose userinfo has _h9gore and that can see the place, unreliable, inside a budget of bytes: what it tells is
// seen once (a spray, a limb in the air). What a body lacks is not in it but in the body's entity state (h9_gore_parts.h, PackState).
//
//   BYTE   bits 0-1 what it is (below), 2-4 the blood (Blood), 5 a blast, 6 a bullet or pellets, 7 a blade
//   SHORT  the entity
//   COORD  x y z of the hit (a blast: the middle of the body)
//   BYTE   the way the blow went: yaw (256 = 360 degrees)
//   CHAR   and pitch, up (127 = 90 degrees)
//   BYTE   the damage, at most 255
//   GOREMSG_HIT ends here: 13 bytes
//   SHORT  the seed
//   SHORT  what came off: two bits for each part, its Level; bit 10: pieces fly (a creature with no limbs to lose, or too much for a hole);
//          bit 11: the trunk bursts, a pile is left
//   CHAR   for each part that came off: x y z of its joint from the hit, in units of two
#pragma once

namespace h9gore
{
enum Message
{
	GOREMSG_HIT = 1,   // somebody alive was hit
	GOREMSG_DEATH = 2, // the killing blow
	GOREMSG_BODY = 3   // a hit on a body
};
const int GOREMSG_PIECES = 1 << 10, GOREMSG_PILE = 1 << 11;
const int GOREMSG_BLAST = 1 << 5, GOREMSG_SHOT = 1 << 6, GOREMSG_BLADE = 1 << 7;
const int GOREMSG_HIT_BYTES = 13, GOREMSG_CUT_BYTES = 17; // and 3 for each part
} // namespace h9gore
