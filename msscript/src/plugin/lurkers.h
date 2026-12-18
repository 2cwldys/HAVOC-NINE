// msscript: what lurkers.cpp lends to others (guards.cpp's hunters): the map's net of points (a standing player's origin each,
// the spots and ways of addons/msscript/mutants/<map>.txt or those learned as the map is played), the walks over it, and whether
// a person sees a place. The mutants' own rules stay in lurkers.cpp.
#pragma once

#define MSLURK_WALK 4500.0f // a longer walk than this is no way

int MSLurk_Points();							  // how many points the net has
Vector MSLurk_Point(int Node);					  // where one is
int MSLurk_PointAt(const Vector &At);			  // the point a body standing there is at, -1: it is off the net
void MSLurk_WalksTo(int Node);					  // each point's walk to this one, read with MSLurk_WalkOf
float MSLurk_WalkOf(int Node);					  // MSLURK_WALK or more: there is none
bool MSLurk_Straight(const Vector &From, const Vector &To); // a body gets from one to the other in a straight line
bool MSLurk_InSight(const Vector &Feet, bool Back); // a person has a clear line to a body whose feet are there
// The points from one place to the other, the first where the body is; 0: there is no way. Walk: how long the way is
int MSLurk_Path(const Vector &From, const Vector &To, short *pPath, int Max, float &Walk);
// A walker on such a way (guards.cpp's patrols, civilians.cpp): the place it walks to now. The points it has come to (within 48 sideways
// and 72 up or down) are passed, AtPath the next; To itself once every point is behind it
Vector MSLurk_WayPoint(const Vector &From, const Vector &To, const short *pPath, int nPath, int &AtPath);
// A soldier's order (guards.cpp, ORDERS): the same, over the whole net on a Strategy map (MSLurk_LongWalk: LURK_WALK_ST there, else
// MSLURK_WALK). Each point's walks are worked out once and kept for the next soldier sent to it; -1: another point was worked out in
// this frame, ask again in the next
int MSLurk_LongPath(const Vector &From, const Vector &To, short *pPath, int Max, float &Walk);
float MSLurk_LongWalk();
// The floor players stand on is learned on this map too, where the mutants do not learn it (a roleplay map without the file):
// points and ways only, never a spot of theirs. Called while something else needs the net
void MSLurk_LearnAlso();
