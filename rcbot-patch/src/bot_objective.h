// bot_objective.h -- the part of objective play (rcbot-patch CHANGE 11) that decides who goes where.
//
// A pure function: objectives, bots and settings go in, one post per bot comes out. It knows nothing of the
// engine, the HL SDK or CBot, it allocates nothing, and the same input gives the same answer whatever the
// order of the arrays, so it can be tested on its own (rcbot-patch\test\test_bot_objective.cpp). bot.cpp
// fills the arrays from what ts_assault, ts_uplink and ts_ctf publish on their entities (BOT OBJECTIVES,
// over CBot::ObjPlay), and from the briefcase game that TS itself plays on a ctb_ or ctf_ map (bot_briefcase.h;
// STOCK CAPTURE GAME, over CBot::ObjSide), and gives each bot the post that comes out.
//
// Sides are 1 and 2 (pev->team); 0 is nobody. A slot is the bot's edict index, which is also what the
// plugins publish for a carrier.
#ifndef BOT_OBJECTIVE_H
#define BOT_OBJECTIVE_H

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace objplan
{
	constexpr int MAX_BOTS = 128;     // a slot count, as MAX_PLAYERS in bot_const.h
	constexpr int MAX_DEMANDS = 96;   // posts one side asks for at once

	// MODE_STRATEGY (CHANGE 29): Strategy's zones, read as Assault's points, and its buildings (st_zones, st_build)
	enum Mode : std::uint8_t { MODE_NONE = 0, MODE_ASSAULT, MODE_UPLINK, MODE_CTF, MODE_STRATEGY };

	// The kinds of objective. A point is one of Assault's (and a zone of Strategy's), a zone one of the Uplink's; the uplink and
	// a flag are carried things; a building is one of Strategy's (st_building, an MG Tower's turret), a frame among them.
	enum Kind : std::uint8_t { K_NONE = 0, K_POINT, K_ZONE, K_UPLINK, K_FLAG, K_BUILDING };

	// Strategy's building kinds (st_build's iuser1, include\st_field.inc ST_KIND_*) and states (iuser2, ST_BSTATE_*)
	// M3 (CHANGE 31): the Vehicle Factory 13 and the Repair Depot 14; the command truck is reTS's h9_veh_truck from then, read as
	// BK_TRUCK (stratKindState in bot.cpp)
	enum : int { BK_TRUCK = 1, BK_BARRACKS = 2, BK_REFINERY = 3, BK_ARMORY = 4, BK_TOWER = 5, BK_SANDBAGS = 6, BK_SCRAPWALL = 9,
		BK_LAB = 10, BK_FACTORY = 13, BK_DEPOT = 14, BK_LAST = 20 };
	enum : int { BS_FRAME = 0, BS_DONE = 1, BS_RAZING = 2, BS_WRECK = 3 };
	constexpr int BUILDING_ID_BASE = 0x10000;       // a building's id: this and its edict index, apart from kind * 256 + number

	// THE SIDES (CHANGE 48): how many fight, 2 in every mode; Strategy's more-than-two maps raise it to 3 or 4 while they are played (bot.cpp
	// StratOn). Every question about a side is asked here: 0 is nobody, 99 Strategy's neutral defenders, and neither is a side. Where a map or
	// a plugin marks sides in bits, side n is bit n - 1.
	constexpr int SIDES_MOST = 4;
	inline int g_sides = 2;

	inline void setSides(const int n)
	{
		g_sides = std::max(2, std::min(SIDES_MOST, n));
	}

	inline bool isSide(const int side)
	{
		return side >= 1 && side <= g_sides;
	}

	// Whether other is a side that fights side. For two sides: other == 3 - side.
	inline bool isFoe(const int side, const int other)
	{
		return isSide(side) && isSide(other) && other != side;
	}

	// The sides that are out of a match of three or four (CHANGE 53), bits as below: nobody is on them, so beating them wins nothing. Always 0
	// with two sides.
	inline int g_out = 0;

	inline void setOut(const int bits)
	{
		g_out = g_sides > 2 ? bits : 0;
	}

	inline int sideBit(const int side)
	{
		return isSide(side) ? 1 << (side - 1) : 0;
	}

	// The bits of all sides that fight; what a plugin writes above them is not read.
	inline int sideBits()
	{
		return (1 << g_sides) - 1;
	}

	inline bool isOut(const int side)
	{
		return (g_out & sideBit(side)) != 0;
	}

	inline bool isBarricade(const int bkind)
	{
		return bkind >= BK_SANDBAGS && bkind <= BK_SCRAPWALL;
	}

	// VEHICLE SEATS (CHANGE 31). Strategy's vehicles are reTS entities (h9_veh_tank, h9_veh_apc, h9_veh_truck: iuser1 the type 1, 2, 3;
	// iuser3 1 once a wreck; euser1..4 the players in seats 1..4). A bot st_units seated in one rides there (the vehicle hides it and
	// holds it at the seat, its owner the vehicle): it walks nowhere and presses no use key (that would put it out); in a gunner's seat it
	// aims at an enemy it sees and fires, which the vehicle turns into its gun's fire (the turret laid where the gunner looks).
	enum : int { VT_NONE = 0, VT_TANK = 1, VT_APC = 2, VT_TRUCK = 3, VT_BUGGY = 4, VT_ARTY = 5 };   // 4 and 5: CHANGE 32
	enum : int { SR_NONE = 0, SR_DRIVER = 1, SR_GUNNER = 2, SR_GUN = 3, SR_PASSENGER = 4, SR_ARTY = 5 };   // SR_ARTY: CHANGE 32
	enum : int { VTK_INFANTRY = 0, VTK_VEHICLE = 1, VTK_BUILDING = 2 };   // what a gunner's target is

	constexpr float VEH_TARGET_EVERY = 0.25f;     // a gunner looks for a target this often
	constexpr float VEH_SETTLE = 0.8f;            // and fires once it has aimed at one this long (the turret follows its view at its rate)
	constexpr float VEH_MG_RANGE = 3500.0f;       // how far a gunner's MG reaches for a target
	constexpr float VEH_CANNON_RANGE = 6000.0f;   // and the tank's gun

	inline int vehSeats(const int type)
	{
		return type == VT_TANK ? 3 : (type == VT_APC ? 8 : (type == VT_TRUCK ? 4 : (type == VT_BUGGY ? 3 : (type == VT_ARTY ? 2 : 0))));
	}

	// A seat's role, seats from 1 (include\st_factory.inc St_VehSeatRole): 1 drives, 2 the gunner, the tank's 3 its commander's gun.
	inline int vehSeatRole(const int type, const int seat)
	{
		if (seat < 1 || seat > vehSeats(type))
			return SR_NONE;
		if (seat == 1)
			return SR_DRIVER;
		if (seat == 2)
			return type == VT_ARTY ? SR_ARTY : SR_GUNNER;   // CHANGE 32: the artillery's gunner lays on marks, not on what it sees
		return type == VT_TANK ? SR_GUN : SR_PASSENGER;
	}

	// Whether a seat fires anything (a gunner, a gun of his own).
	inline bool vehSeatFires(const int role)
	{
		return role == SR_GUNNER || role == SR_GUN;
	}

	// STRATEGY'S AI DRIVERS (CHANGE 32): the role a seat plays now. A bot at the wheel is driven by reTS's pilot (it presses nothing),
	// but the tank's driver lays the turret and fires its guns while nobody sits in the gunner's seat (8.1): then it is the gunner.
	inline int vehRoleNow(const int type, const int seat, const bool bGunnerTaken)
	{
		const int iRole = vehSeatRole(type, seat);

		return iRole == SR_DRIVER && type == VT_TANK && !bGunnerTaken ? SR_GUNNER : iRole;
	}

	// CHANGE 32: whether the artillery's gunner fires now: reTS publishes its state in pev vuser2 (y bits: 4 deploying, 8 deployed,
	// 16 packing up; z the side's marks it may fire at). Deployed, settled and with a mark: it holds attack, and the piece fires on its
	// mark whenever the gun is laid and loaded (st_arty_rate), as a human gunner's attack does.
	// CHANGE 40: and only while one of them is chosen (pev impulse bits 16..19: the gunner's target, its slot + 1; 0 his own aim, which is wherever
	// the bot happens to look). st_designator.amxx chooses it for the bot, with nobody of its side near the mark. bChosen: that plugin does so
	// (st_designator and st_designator_bots 1); without it any mark will do, as before.
	inline bool vehArtyFires(const int stateBits, const int marks, const int packed, const bool bChosen)
	{
		return (stateBits & 8) != 0 && (stateBits & (4 | 16)) == 0 && marks > 0 && (!bChosen || ((packed >> 16) & 15) != 0);
	}

	// CHANGE 33: a vehicle (reTS h9_veh_*: pev team its side, iuser3 set on a wreck) is an enemy of a bot of side mySide only when it
	// stands, takes damage and is the OTHER side's: never its own side's, never nobody's, never for a bot of no side.
	inline bool vehIsEnemy(const int mySide, const int owner, const bool wreck, const bool damageable)
	{
		return isFoe(mySide, owner) && !wreck && damageable;
	}

	// How far a seat reaches for a target: the tank's gunner lays the cannon, the rest an MG.
	inline float vehRange(const int type, const int role)
	{
		return type == VT_TANK && role == SR_GUNNER ? VEH_CANNON_RANGE : VEH_MG_RANGE;
	}

	// A target's score, lower first: its distance, shortened for what the seat's gun is for -- the tank's cannon for vehicles and
	// buildings (bullets do a tenth to them), an MG for infantry.
	inline float vehTargetScore(const float fDistance, const int targetKind, const int type, const int role)
	{
		const bool bCannon = type == VT_TANK && role == SR_GUNNER;

		if (bCannon)
			return targetKind == VTK_INFANTRY ? fDistance : fDistance * 0.5f;

		return targetKind == VTK_INFANTRY ? fDistance * 0.6f : fDistance;
	}

	// Whether a gunner fires now: it has aimed at the same target for VEH_SETTLE (the turret turns at its rate after the view).
	inline bool vehMayFire(const float fNow, const float fAimedSince)
	{
		return fAimedSince > 0.0f && fNow - fAimedSince >= VEH_SETTLE;
	}

	// The coaxial gun (attack2 of the tank's gunner) at infantry as well as the cannon.
	inline bool vehUseSecond(const int type, const int role, const int targetKind)
	{
		return type == VT_TANK && role == SR_GUNNER && targetKind == VTK_INFANTRY;
	}

	// What a bot does at its post.
	//   TAKE    stands in a point or a zone the other side holds or nobody does, until it is its own
	//   RETAKE  stands in a point of its side that the other side is wearing down
	//   HOLD    stands in a quiet point of its side that is near the front
	//   CLEAR   goes to the zone its side's carrier is heading for and kills whoever stands in it
	//   FETCH   walks onto the uplink, or the other side's flag, where it lies
	//   CARRY   carries what it has taken to a zone, or to its side's pad
	//   ESCORT  stays with its side's carrier
	//   HUNT    goes after the other side's carrier
	//   RETURN  walks onto its own side's dropped flag
	//   GUARD   stands near its own flag at its pad
	// Strategy's (CHANGE 29); CLEAR there is a zone whose neutral defenders still live: the bots go in together and kill them
	//   ATTACK  goes near the other side's command truck or a barracks of it and shoots it
	//   DEFEND  stands by a building of its side that is being hurt
	//   BUILD   walks up to a frame of its side and holds the use key on it (st_build counts it as a builder)
	enum Role : std::uint8_t { R_NONE = 0, R_TAKE, R_RETAKE, R_HOLD, R_FETCH, R_CARRY, R_ESCORT, R_HUNT, R_RETURN, R_GUARD, R_CLEAR,
		R_ATTACK, R_DEFEND, R_BUILD };

	// State of a point or a zone, as the plugins publish it (pev->iuser2).
	enum : int { ST_QUIET = 0, ST_TAKEN = 1, ST_CONTESTED = 2 };
	// State of the uplink or a flag: at its post or pad, carried, dropped where it lies.
	enum : int { ST_HOME = 0, ST_CARRIED = 1, ST_DROPPED = 2 };

	constexpr float OBJ_DZ_WEIGHT = 2.5f;           // a unit of height costs this many units of walking
	constexpr float OBJ_PRIO_UNITS = 1200.0f;       // one point of priority is worth this much walking
	constexpr float OBJ_STAY_BONUS = 900.0f;        // a bot keeps its post unless another is this much better
	constexpr int OBJ_DEFAULT_PER_OBJ = 4;          // most bots on one point or zone
	constexpr int OBJ_DEFAULT_FREE_PCT = 25;        // percent of a side's bots left to fight and roam as before
	constexpr int OBJ_DEFAULT_MAX_NEW = 4;          // bots of a side that may take a new post in one plan
	constexpr float OBJ_ZONE_ENEMY_COST = 1500.0f;  // a zone costs a carrier this much more for each enemy in it
	constexpr float OBJ_ZONE_CONTEST_COST = 400.0f; // and this much while the plugin says the carrier is denied there
	constexpr float OBJ_ZONE_SWITCH_MARGIN = 400.0f;// a carrier changes its zone only for one this much better
	constexpr float OBJ_FINISHING_LEFT = 0.25f;     // a point that is this near taken needs no more bots
	constexpr float OBJ_FLIES_HOME_SOON = 3.0f;     // a dropped item that flies home this soon is not worth the walk

	struct Obj
	{
		int id = 0;               // kind * 256 + number; the same objective keeps its id when its entity is made again
		Kind kind = K_NONE;
		int number = 0;           // a point's or a zone's number; the side whose flag it is; 1 for the uplink
		int owner = 0;            // point or zone: 0 or a side. A flag: the side whose flag it is. The uplink: 0
		float x = 0.0f, y = 0.0f, z = 0.0f;   // a ring: its floor point. A carried thing: its origin
		float radius = 0.0f;      // a ring: how far across the floor counts as in it. A flag: how near a guard stands
		float reach = 128.0f;     // a ring: how far above or below its floor still counts
		int state = 0;            // ST_QUIET.. for a point or a zone, ST_HOME.. for the uplink and a flag
		int taker = 0;            // point or zone, ST_TAKEN: the side taking it
		float progress = 0.0f;    // point: -1 to +1, side 1 holding it in full at +1. Zone: the carrier's hold, 0 to 1
		int holder = 0;           // point, more than two sides (CHANGE 48): whose hold progress is, then 0 to 1; 0: progress as above
		int nIn[SIDES_MOST + 1] = {}; // players inside a ring, by side (index 1 and up)
		int carrierSlot = 0;      // uplink or flag, ST_CARRIED: who carries it, and for which side
		int carrierSide = 0;
		float left = -1.0f;       // uplink or flag, ST_DROPPED: seconds before it flies home, -1 for none
		float padX = 0.0f, padY = 0.0f, padZ = 0.0f;   // a flag: its pad
		float padReach = 0.0f;    // a flag: how near its pad counts as at it, 0 for the setting's (tsm_cf_pad_radius)
		bool scoreReady = false;  // a flag, ST_CARRIED: its carrier would score at his pad now
		bool pathable = true;     // a waypoint leads to it
		// Strategy (CHANGE 29). A zone: the sides that may move it now (st_zones' iuser4, sideBit: 1 side 1, 2 side 2, 4, 8; 3, both, in
		// every other mode, so nothing changes there) and its neutral defenders alive inside it (fuser4). A building: its kind
		// (BK_*), its state (BS_*), and whether its health fell lately (it is being hurt)
		int mayTake = 3;
		int defenders = 0;
		// Strategy (CHANGE 30): the sides the map's links join to a zone (st_zones' vuser2 x, bits as above), whether
		// or not defenders live in it; 3 in every other mode. A defended zone is cleared by a side it is linked to
		int links = 3;
		int bkind = 0;
		int bstate = 0;
		bool hurt = false;
		int zblock = 0;           // the sides this building keeps out of a zone (st_zones' iuser4 on it, bits as above)
	};

	struct Bot
	{
		int slot = 0;
		int side = 0;
		float x = 0.0f, y = 0.0f, z = 0.0f;
		bool planOk = true;       // alive, started, no roamer, in no squad
		bool busy = false;        // has an enemy: keeps what it has and is given nothing new
		bool canTake = true;      // may be sent to take a flag: TS lets a player take one only with free inventory slots
		int curObj = 0;           // the post it has: objective id, role, and the zone a carrier goes for
		Role curRole = R_NONE;
		int curTarget = 0;
		int carryingObj = 0;      // id of the uplink or flag it carries, else 0
		bool commanded = false;   // Strategy's commander has given it an order (CHANGE 30): it is no bot of the plan, and counts
		                          // in a ring as a player does
	};

	struct Blocked { int slot; int obj; };   // a bot that gave an objective up: not sent there again for a while

	struct Params
	{
		int freePct = OBJ_DEFAULT_FREE_PCT;
		int perObj = OBJ_DEFAULT_PER_OBJ;
		int maxNew = OBJ_DEFAULT_MAX_NEW;
		std::uint32_t seed = 0;
		const Blocked* blocked = nullptr;
		int nBlocked = 0;
	};

	struct Assign
	{
		int obj = 0;              // the objective id, 0 for none
		Role role = R_NONE;
		int target = 0;           // CARRY: the zone the carrier goes for
		bool later = false;       // wanted a post but the change limit held it back: wait a moment, do not roam
	};

	inline float flatDist(const float ax, const float ay, const float bx, const float by)
	{
		const float dx = ax - bx;
		const float dy = ay - by;
		return std::sqrt(dx * dx + dy * dy);
	}

	// The walk from a bot to an objective: across the floor, with height counted dearer.
	inline float walkTo(const Bot& b, const Obj& o)
	{
		return flatDist(b.x, b.y, o.x, o.y) + OBJ_DZ_WEIGHT * std::fabs(b.z - o.z);
	}

	inline std::uint32_t hashSlot(const int slot, const std::uint32_t seed)
	{
		std::uint32_t h = static_cast<std::uint32_t>(slot) * 2654435761u + seed * 40503u + 12345u;
		h ^= h >> 15;
		h *= 2246822519u;
		h ^= h >> 13;
		return h;
	}

	inline bool isRing(const Obj& o)
	{
		return o.kind == K_POINT || o.kind == K_ZONE;
	}

	inline bool isCarriable(const Obj& o)
	{
		return o.kind == K_UPLINK || o.kind == K_FLAG;
	}

	// A dropped thing that is about to fly home: nobody need walk to it.
	inline bool leavingSoon(const Obj& o)
	{
		return o.state == ST_DROPPED && o.left >= 0.0f && o.left < OBJ_FLIES_HOME_SOON;
	}

	// How many players of the sides that fight this one stand in a ring.
	inline int foesIn(const Obj& o, const int side)
	{
		int n = 0;

		for (int s = 1; s <= g_sides; s++)
		{
			if (isFoe(side, s))
				n += o.nIn[s];
		}

		return n;
	}

	// A side's hold on a point: +1 in full, 0 neutral, below 0 another side's.
	inline float holdOf(const Obj& o, const int side)
	{
		return o.progress * ((o.holder != 0 ? o.holder == side : side == 1) ? 1.0f : -1.0f);
	}

	// Whether another side is at a point of this side's: a player of it inside, or its hold wearing the point down.
	inline bool underAttack(const Obj& o, const int side)
	{
		return foesIn(o, side) > 0 || (o.state == ST_TAKEN && isFoe(side, o.taker));
	}

	// Whether a role at an objective still makes sense for a bot of this side. The planner carries a post over by it, and
	// each bot's own upkeep drops a post by it.
	inline bool roleValid(const Obj* o, const Role role, const int side, const int slot)
	{
		if (o == nullptr)
			return false;

		switch (role)
		{
		case R_TAKE:
			// a Strategy zone the side may not move now (no link, defenders inside, a base with its buildings) is no TAKE
			return isRing(*o) && o->pathable && o->owner != side && (o->mayTake & sideBit(side)) != 0;
		case R_CLEAR:
			return isRing(*o) && o->pathable;
		case R_RETAKE:
			return o->kind == K_POINT && o->pathable && o->owner == side && underAttack(*o, side);
		case R_HOLD:
			return isRing(*o) && o->pathable && o->owner == side;
		case R_FETCH:
			if (o->kind == K_UPLINK)
				return o->state != ST_CARRIED && o->pathable && !leavingSoon(*o);
			if (o->kind == K_FLAG)
				return o->owner != side && o->state != ST_CARRIED && o->pathable && !leavingSoon(*o);
			return false;
		case R_CARRY:
			return isCarriable(*o) && o->state == ST_CARRIED && o->carrierSlot == slot;
		case R_ESCORT:
			return isCarriable(*o) && o->state == ST_CARRIED && o->carrierSide == side && o->carrierSlot != slot;
		case R_HUNT:
			if (o->kind == K_UPLINK)
				return o->state == ST_CARRIED && isFoe(side, o->carrierSide);
			if (o->kind == K_FLAG)
				return o->owner == side && o->state == ST_CARRIED && isFoe(side, o->carrierSide);
			return false;
		case R_RETURN:
			return o->kind == K_FLAG && o->owner == side && o->state == ST_DROPPED && o->pathable && !leavingSoon(*o);
		case R_GUARD:
			return o->kind == K_FLAG && o->owner == side && o->state == ST_HOME && o->pathable;
		case R_ATTACK:
			// a side that is out is left alone, but for what keeps this one out of a zone
			return o->kind == K_BUILDING && isFoe(side, o->owner) && o->bstate != BS_WRECK && o->pathable &&
				(!isOut(o->owner) || (o->zblock & sideBit(side)) != 0);
		case R_DEFEND:
			return o->kind == K_BUILDING && o->owner == side && o->bstate == BS_DONE && o->hurt && o->pathable;
		case R_BUILD:
			return o->kind == K_BUILDING && o->owner == side && o->bstate == BS_FRAME && o->pathable;
		default:
			return false;
		}
	}

	// What an uplink carrier goes for: the zone its side does not hold that costs least (the walk, a fixed cost for each enemy
	// inside, more while the plugin says the carrier is denied there), kept unless another is clearly better. Returns an
	// objective id, 0 for none left.
	inline int chooseTarget(const Bot& carrier, const Obj* objs, const int nObjs, const int side, const int prevTarget)
	{
		int best = 0;
		float bestCost = 1e18f;
		float prevCost = -1.0f;

		for (int i = 0; i < nObjs; i++)
		{
			const Obj& z = objs[i];

			if (z.kind != K_ZONE || z.owner == side || !z.pathable)
				continue;

			const float cost = walkTo(carrier, z) + OBJ_ZONE_ENEMY_COST * static_cast<float>(foesIn(z, side)) +
				(z.state == ST_CONTESTED ? OBJ_ZONE_CONTEST_COST : 0.0f);

			if (z.id == prevTarget)
				prevCost = cost;

			if (cost < bestCost || (cost == bestCost && z.id < best))
			{
				best = z.id;
				bestCost = cost;
			}
		}

		if (prevCost >= 0.0f && prevCost <= bestCost + OBJ_ZONE_SWITCH_MARGIN)
			return prevTarget;

		return best;
	}

	// How many bots of a side stand in a ring (the plugin's own test: across the floor within the radius, and within
	// reach above or below the floor point).
	inline int botsInside(const Obj& o, const Bot* bots, const int nBots, const int side)
	{
		int n = 0;

		for (int i = 0; i < nBots; i++)
		{
			if (bots[i].side != side || bots[i].commanded)
				continue;

			if (flatDist(bots[i].x, bots[i].y, o.x, o.y) > o.radius)
				continue;

			const float dz = bots[i].z - o.z;

			if (dz < -o.reach || dz > o.reach)
				continue;

			n++;
		}

		return n;
	}

	struct Demand
	{
		const Obj* obj;
		Role role;
		int want;
		float prio;
	};

	inline void addDemand(Demand* d, int& n, const Obj& o, const Role role, const int want, const float prio)
	{
		if (n >= MAX_DEMANDS || want < 1)
			return;

		d[n].obj = &o;
		d[n].role = role;
		d[n].want = want;
		d[n].prio = prio;
		n++;
	}

	inline const Obj* findKind(const Obj* objs, const int nObjs, const Kind kind, const int owner)
	{
		for (int i = 0; i < nObjs; i++)
		{
			if (objs[i].kind == kind && (owner == 0 || objs[i].owner == owner))
				return &objs[i];
		}

		return nullptr;
	}

	// Where the carrier of a flag turns it in: the pad of the flag that the carrier's side owns (the flag carried is another
	// side's). nullptr when the side has no flag among the objectives, or the objective is no flag.
	inline const Obj* padFor(const Obj* objs, const int nObjs, const Obj& carried)
	{
		if (carried.kind != K_FLAG || !isSide(carried.carrierSide))
			return nullptr;

		return findKind(objs, nObjs, K_FLAG, carried.carrierSide);
	}

	inline int assaultDemands(Demand* d, const int side, const Obj* objs, const int nObjs, const Bot* bots, const int nBots)
	{
		int n = 0;
		const Obj* quiet[64];
		int nQuiet = 0;
		int nHeld = 0;
		int nOpen = 0;

		for (int i = 0; i < nObjs; i++)
		{
			const Obj& o = objs[i];

			if (o.kind != K_POINT || !o.pathable)
				continue;

			if (o.owner == side)
				nHeld++;
			else
				nOpen++;
		}

		for (int i = 0; i < nObjs; i++)
		{
			const Obj& o = objs[i];

			if (o.kind != K_POINT || !o.pathable)
				continue;

			// my side's hold on it: +1 in full, 0 neutral, -1 the other side's in full
			const float q = holdOf(o, side);
			const int mineIn = botsInside(o, bots, nBots, side);
			const int others = std::max(0, o.nIn[side] - mineIn);   // players of this side in it that are no bot of the plan
			const int nFoes = foesIn(o, side);
			const bool enemyIn = nFoes > 0;

			if (o.owner != side)
			{
				// worn down to neutral first and built up after, so the other side's point asks for one more
				int base = isFoe(side, o.owner) ? 3 : 2;

				if (enemyIn)
					base++;

				float prio = 1.0f;

				if (isFoe(side, o.owner))
					prio += 0.3f;
				if (o.state == ST_CONTESTED)
					prio += 0.5f;
				if (q > 0.3f)
					prio += 0.4f;

				int want = std::max(1, base - others);

				// nearly taken with nobody against it: the bots there stay, no more come
				if (o.state == ST_TAKEN && o.taker == side && !enemyIn && (1.0f - q) <= OBJ_FINISHING_LEFT)
					want = std::max(1, mineIn);

				addDemand(d, n, o, R_TAKE, want, prio);
			}
			else if (underAttack(o, side))
			{
				// the further the other side has worn it down, the sooner
				const float wear = std::max(0.0f, std::min(1.0f, 1.0f - q));
				const int base = nFoes >= 3 ? 3 : 2;

				addDemand(d, n, o, R_RETAKE, std::max(1, base - others), 2.0f + wear);
			}
			else if (nQuiet < 64)
			{
				quiet[nQuiet++] = &o;
			}
		}

		// a quiet point of the side's is guarded only at the front: the ones nearest a point not held yet
		if (nQuiet > 0 && nOpen > 0)
		{
			float nearest[64];

			for (int k = 0; k < nQuiet; k++)
			{
				nearest[k] = 1e18f;

				for (int i = 0; i < nObjs; i++)
				{
					const Obj& o = objs[i];

					if (o.kind == K_POINT && o.pathable && o.owner != side)
						nearest[k] = std::min(nearest[k], flatDist(o.x, o.y, quiet[k]->x, quiet[k]->y));
				}
			}

			// the nearest first; a tie goes to the lower id
			int order[64];

			for (int k = 0; k < nQuiet; k++)
				order[k] = k;

			std::sort(order, order + nQuiet, [&](const int a, const int b)
				{
					if (nearest[a] != nearest[b])
						return nearest[a] < nearest[b];

					return quiet[a]->id < quiet[b]->id;
				});

			const int guards = std::max(1, nHeld / 2);

			for (int k = 0; k < nQuiet && k < guards; k++)
				addDemand(d, n, *quiet[order[k]], R_HOLD, 1, 0.3f);
		}

		return n;
	}

	inline int uplinkDemands(Demand* d, const int side, const Obj* objs, const int nObjs, const Obj* carrierTarget)
	{
		int n = 0;
		const Obj* up = findKind(objs, nObjs, K_UPLINK, 0);

		if (up == nullptr)
			return 0;

		if (up->state != ST_CARRIED)
		{
			if (up->pathable && !leavingSoon(*up))
				addDemand(d, n, *up, R_FETCH, 2, 3.0f);
		}
		else if (up->carrierSide == side)
		{
			addDemand(d, n, *up, R_ESCORT, 3, 2.5f);

			if (carrierTarget != nullptr && carrierTarget->kind == K_ZONE)
				addDemand(d, n, *carrierTarget, R_CLEAR, 1, 1.5f);
		}
		else
		{
			addDemand(d, n, *up, R_HUNT, 3, 3.0f);
		}

		return n;
	}

	inline int flagDemands(Demand* d, const int side, const Obj* objs, const int nObjs)
	{
		int n = 0;
		const Obj* own = findKind(objs, nObjs, K_FLAG, side);

		for (int s = 1; s <= g_sides; s++)
		{
			const Obj* enemy = isFoe(side, s) ? findKind(objs, nObjs, K_FLAG, s) : nullptr;

			if (enemy == nullptr)
				continue;

			if (enemy->state == ST_HOME && enemy->pathable)
				addDemand(d, n, *enemy, R_FETCH, 2, 2.0f);
			else if (enemy->state == ST_DROPPED && enemy->pathable && !leavingSoon(*enemy))
				addDemand(d, n, *enemy, R_FETCH, 2, 3.0f);
			else if (enemy->state == ST_CARRIED && enemy->carrierSide == side)
				addDemand(d, n, *enemy, R_ESCORT, 2, 2.5f);
		}

		if (own != nullptr)
		{
			if (own->state == ST_HOME && own->pathable)
				addDemand(d, n, *own, R_GUARD, 2, 1.5f);
			else if (own->state == ST_DROPPED && own->pathable && !leavingSoon(*own))
				addDemand(d, n, *own, R_RETURN, 1, 4.0f);
			else if (own->state == ST_CARRIED && isFoe(side, own->carrierSide))
				addDemand(d, n, *own, R_HUNT, 3, 3.5f);
		}

		return n;
	}

	// Strategy (CHANGE 29): how much a side's posts are scaled up for its size. 1 up to 23 bots a side, 2 up to 39, 3 up to 55, 4 at 56
	// to 71 (a server of 128 players, 64 a side), and so on.
	inline int strategyScale(const int nSide)
	{
		return std::max(1, (nSide + 8) / 16);
	}

	constexpr int ST_CLEAR_LEAST = 3;               // a zone's defenders are cleared by this many bots together, or by none
	constexpr int ST_BLOCKERS_ATTACKED = 3;         // enemy buildings that keep the side out of a zone given attack posts at once
	constexpr int ST_BARRACKS_ATTACKED = 2;         // enemy barracks given attack posts at once: the nearest the side's zones
	constexpr int ST_DEFENDED_AT_ONCE = 2;          // own buildings under attack given defenders at once
	constexpr int ST_BUILDERS = 2;                  // bots on one frame: a couple
	constexpr int ST_FRAMES_LEAST = 2;              // frames given builders at once, and one more for each step of strategyScale

	// The nearest across the floor from a place to a zone the side holds; 1e18 when it holds none.
	inline float nearestHeld(const Obj* objs, const int nObjs, const int side, const float x, const float y)
	{
		float best = 1e18f;

		for (int i = 0; i < nObjs; i++)
		{
			if (objs[i].kind == K_POINT && objs[i].owner == side)
				best = std::min(best, flatDist(objs[i].x, objs[i].y, x, y));
		}

		return best;
	}

	// Strategy's posts for one side (CHANGE 29; docs\BOT_OBJECTIVES.txt 2.5, 2.6). The zones are Assault's points, as
	// assaultDemands asks for them, with Strategy's rules: a zone whose iuser4 lacks the side is not taken; a neutral zone whose
	// defenders live is "cleared first": the defended zones nearest the side's own get a CLEAR post of ST_CLEAR_LEAST or more bots
	// (one more than its defenders, up to the cap on one zone), and only while the side has that many bots to send. Every count is
	// scaled by sc (strategyScale). The buildings: ATTACK the other side's command truck (3) and its barracks nearest the side's
	// zones (2 each, frames first); DEFEND the side's buildings that are being hurt (2, 3 the truck); BUILD the side's frames (a
	// couple each, the barracks and refineries first).
	inline int strategyDemands(Demand* d, const int side, const Obj* objs, const int nObjs, const Bot* bots, const int nBots,
		const int nAvail, const int sc, const int perObj)
	{
		int n = 0;
		const Obj* quiet[64];
		const Obj* defended[64];
		int nQuiet = 0;
		int nDefended = 0;
		int nHeld = 0;
		int nOpen = 0;

		for (int i = 0; i < nObjs; i++)
		{
			const Obj& o = objs[i];

			if (o.kind != K_POINT || !o.pathable)
				continue;

			if (o.owner == side)
				nHeld++;
			else
				nOpen++;
		}

		// the zones
		for (int i = 0; i < nObjs; i++)
		{
			const Obj& o = objs[i];

			if (o.kind != K_POINT || !o.pathable)
				continue;

			const float q = holdOf(o, side);
			const int mineIn = botsInside(o, bots, nBots, side);
			const int others = std::max(0, o.nIn[side] - mineIn);
			const int nFoes = foesIn(o, side);
			const bool enemyIn = nFoes > 0;

			if (o.owner != side)
			{
				if (o.owner == 0 && o.defenders > 0)
				{
					if (nDefended < 64)
						defended[nDefended++] = &o;

					continue;
				}

				// no link to it, or a base zone with its side's buildings still in it
				if ((o.mayTake & sideBit(side)) == 0)
					continue;

				int base = isFoe(side, o.owner) ? 3 : 2;

				if (enemyIn)
					base++;

				float prio = 1.0f;

				if (isFoe(side, o.owner))
					prio += 0.3f;
				if (o.state == ST_CONTESTED)
					prio += 0.5f;
				if (q > 0.3f)
					prio += 0.4f;

				int want = std::max(1, base * sc - others);

				if (o.state == ST_TAKEN && o.taker == side && !enemyIn && (1.0f - q) <= OBJ_FINISHING_LEFT)
					want = std::max(1, mineIn);

				addDemand(d, n, o, R_TAKE, want, prio);
			}
			else if (underAttack(o, side))
			{
				const float wear = std::max(0.0f, std::min(1.0f, 1.0f - q));
				const int base = nFoes >= 3 ? 3 : 2;

				addDemand(d, n, o, R_RETAKE, std::max(1, base * sc - others), 2.0f + wear);
			}
			else if (nQuiet < 64)
			{
				quiet[nQuiet++] = &o;
			}
		}

		// a quiet zone of the side's is held only at the front, as in Assault
		if (nQuiet > 0 && nOpen > 0)
		{
			float nearest[64];
			int order[64];

			for (int k = 0; k < nQuiet; k++)
			{
				nearest[k] = 1e18f;
				order[k] = k;

				for (int i = 0; i < nObjs; i++)
				{
					const Obj& o = objs[i];

					if (o.kind == K_POINT && o.pathable && o.owner != side)
						nearest[k] = std::min(nearest[k], flatDist(o.x, o.y, quiet[k]->x, quiet[k]->y));
				}
			}

			std::sort(order, order + nQuiet, [&](const int a, const int b)
				{
					if (nearest[a] != nearest[b])
						return nearest[a] < nearest[b];

					return quiet[a]->id < quiet[b]->id;
				});

			const int guards = std::max(1, nHeld / 2);

			for (int k = 0; k < nQuiet && k < guards; k++)
				addDemand(d, n, *quiet[order[k]], R_HOLD, sc, 0.3f);
		}

		// the defended zones the map's links join to the side (CHANGE 30, st_zones' vuser2) are cleared first, the nearest the side's
		// own first, by a group or not at all; one no link joins to the side is not cleared: taking it would not be allowed after.
		// Where no zone publishes its links (every one 0: an st_zones before them) the nearest are cleared, as CHANGE 29 did
		if (nDefended > 0)
		{
			bool linksKnown = false;

			for (int i = 0; i < nObjs; i++)
			{
				if (objs[i].kind == K_POINT && objs[i].links != 0)
					linksKnown = true;
			}

			float nearest[64];
			int order[64];
			int nLinked = 0;

			for (int k = 0; k < nDefended; k++)
			{
				nearest[k] = nearestHeld(objs, nObjs, side, defended[k]->x, defended[k]->y);

				if (!linksKnown || (defended[k]->links & sideBit(side)) != 0)
					order[nLinked++] = k;
			}

			std::sort(order, order + nLinked, [&](const int a, const int b)
				{
					if (nearest[a] != nearest[b])
						return nearest[a] < nearest[b];

					return defended[a]->id < defended[b]->id;
				});

			int left = nAvail;

			for (int k = 0; k < nLinked && k < sc; k++)
			{
				const Obj& o = *defended[order[k]];
				const int want = std::max(ST_CLEAR_LEAST, std::min(perObj, o.defenders + 1));

				if (left < want)
					break;

				left -= want;
				addDemand(d, n, o, R_CLEAR, want, 0.9f);
			}
		}

		// the buildings
		const Obj* barracks[64];
		const Obj* hurt[64];
		const Obj* blockers[64];
		int nBlockers = 0;
		const Obj* frames[64];
		int nBarracks = 0;
		int nHurt = 0;
		int nFrames = 0;
		int truckFoe = 0;         // whose command truck is attacked: with one side to fight its, with more the one nearest the side's zones
		float truckNear = 0.0f;

		for (int i = 0; i < nObjs; i++)
		{
			const Obj& o = objs[i];

			if (o.kind != K_BUILDING || !o.pathable || o.bstate == BS_WRECK || o.bkind != BK_TRUCK || !isFoe(side, o.owner) || isOut(o.owner))
				continue;

			const float d2 = nearestHeld(objs, nObjs, side, o.x, o.y);

			if (truckFoe == 0 || d2 < truckNear || (d2 == truckNear && o.owner < truckFoe))
			{
				truckFoe = o.owner;
				truckNear = d2;
			}
		}

		for (int i = 0; i < nObjs; i++)
		{
			const Obj& o = objs[i];

			if (o.kind != K_BUILDING || !o.pathable || o.bstate == BS_WRECK)
				continue;

			if (isFoe(side, o.owner))
			{
				if (o.bkind == BK_TRUCK && o.owner == truckFoe)
					addDemand(d, n, o, R_ATTACK, 3 * sc, 0.6f);
				else if (o.bkind == BK_TRUCK)
					continue;
				else if (o.bkind == BK_BARRACKS && !isOut(o.owner) && nBarracks < 64)
					barracks[nBarracks++] = &o;
				else if ((o.zblock & sideBit(side)) != 0 && nBlockers < 64)
					blockers[nBlockers++] = &o;
			}
			else if (o.owner == side)
			{
				if (o.bstate == BS_DONE && o.hurt && !isBarricade(o.bkind) && nHurt < 64)
					hurt[nHurt++] = &o;
				else if (o.bstate == BS_FRAME && nFrames < 64)
					frames[nFrames++] = &o;
			}
		}

		if (nBarracks > 0)
		{
			float nearest[64];
			int order[64];

			for (int k = 0; k < nBarracks; k++)
			{
				nearest[k] = nearestHeld(objs, nObjs, side, barracks[k]->x, barracks[k]->y);
				order[k] = k;
			}

			std::sort(order, order + nBarracks, [&](const int a, const int b)
				{
					if (nearest[a] != nearest[b])
						return nearest[a] < nearest[b];

					return barracks[a]->id < barracks[b]->id;
				});

			for (int k = 0; k < nBarracks && k < ST_BARRACKS_ATTACKED; k++)
			{
				const Obj& o = *barracks[order[k]];

				// a frame takes half again of every hit: the cheaper kill
				addDemand(d, n, o, R_ATTACK, 2 * sc, o.bstate == BS_FRAME ? 1.0f : 0.8f);
			}
		}

		// what keeps the side out of a zone, the nearest to the side's zones first (STRATEGY.txt 12.2)
		std::sort(blockers, blockers + nBlockers, [&](const Obj* a, const Obj* b)
			{
				const float da = nearestHeld(objs, nObjs, side, a->x, a->y);
				const float db = nearestHeld(objs, nObjs, side, b->x, b->y);

				if (da != db)
					return da < db;

				return a->id < b->id;
			});

		for (int k = 0; k < nBlockers && k < ST_BLOCKERS_ATTACKED; k++)
			addDemand(d, n, *blockers[k], R_ATTACK, sc, 0.9f);

		// the truck first, then the lower id
		std::sort(hurt, hurt + nHurt, [](const Obj* a, const Obj* b)
			{
				if ((a->bkind == BK_TRUCK) != (b->bkind == BK_TRUCK))
					return a->bkind == BK_TRUCK;

				return a->id < b->id;
			});

		for (int k = 0; k < nHurt && k < ST_DEFENDED_AT_ONCE; k++)
			addDemand(d, n, *hurt[k], R_DEFEND, (hurt[k]->bkind == BK_TRUCK ? 3 : 2) * sc, 2.2f);

		// the frames that matter most first: a barracks is the side's spawn, a refinery its pay
		const auto framePrio = [](const Obj* o) -> float
		{
			switch (o->bkind)
			{
			case BK_BARRACKS:
				return 1.6f;
			case BK_REFINERY:
				return 1.4f;
			case BK_TOWER:
				return 1.2f;
			default:
				return isBarricade(o->bkind) ? 0.7f : 1.1f;
			}
		};

		std::sort(frames, frames + nFrames, [&](const Obj* a, const Obj* b)
			{
				const float pa = framePrio(a);
				const float pb = framePrio(b);

				if (pa != pb)
					return pa > pb;

				return a->id < b->id;
			});

		for (int k = 0; k < nFrames && k < ST_FRAMES_LEAST + sc - 1; k++)
			addDemand(d, n, *frames[k], R_BUILD, ST_BUILDERS, framePrio(frames[k]));

		return n;
	}

	// COMMANDED ORDERS (CHANGE 30; docs\BOT_OBJECTIVES.txt 2.7, docs\STRATEGY.txt 14). Strategy's commander orders his side's bots
	// through st_units.amxx, which publishes each commanded bot's order on an entity of its own, classname st_order: iuser1 the
	// bot's edict index, iuser2 the kind (st_units.inc's ST_ORDER_*, the numbers below), iuser3 the target's edict index (a building
	// to attack, a player to follow; 0 none), iuser4 the order's serial (a new order, a new number), team the side, origin the point,
	// fuser1 a zone's radius (0 a point), fuser2 the leash (0 the kind's own). A bot with an order plays it ahead of the plan; the
	// plugin ends it (done, released, lapsed, the bot dead) by taking the entity away, and the bot goes back to the plan.
	enum OrderKind : int { O_NONE = 0, O_MOVE = 1, O_ATTACKMOVE = 2, O_ATTACK = 3, O_CAPTURE = 4, O_DEFEND = 5, O_HOLD = 6,
		O_FOLLOW = 7, O_BOARD = 8, O_UNLOAD = 9, O_BUILD = 10, O_RELEASE = 11 };

	constexpr float ORDER_REACH = 96.0f;        // st_units' ST_ORDER_REACH: within this of its point across the floor it is there
	constexpr float ORDER_LEASH = 600.0f;       // a defender's leash when the order gives none (st_ai_leash)
	constexpr float ORDER_ZONE_SHARE = 0.6f;    // in a zone it stands within this share of the radius, as at a ring (OBJ_HERE_SHARE)
	constexpr float ORDER_FOLLOW_NEAR = 300.0f; // a follower stays within this of its player (STRATEGY.txt 14.3: 150 to 300 behind)
	constexpr float ORDER_FOLLOW_FAR = 450.0f;  // and walks after him when he is farther

	// a follower with a place of its own (fuser1 set; CHANGE 65): the order's point is that place, and it stands on it rather than anywhere near
	constexpr float ORDER_SPOT_NEAR = 48.0f;
	constexpr float ORDER_SPOT_FAR = 100.0f;
	constexpr float ORDER_SPOT_LEASH = 700.0f;  // and goes after an enemy it lost sight of no farther from it than this

	struct Order
	{
		int slot = 0;             // the bot's edict index (iuser1)
		int kind = O_NONE;        // iuser2
		int target = 0;           // iuser3: a building (attack), a player (follow); 0 none
		int serial = 0;           // iuser4
		int side = 0;             // team
		float x = 0.0f, y = 0.0f, z = 0.0f;   // origin: the point
		float radius = 0.0f;      // fuser1: a zone's radius (capture, attack-move to a zone); 0 a point. follow: not 0, the point is its own place
		float leash = 0.0f;       // fuser2: how far from the point it chases (defend); 0 the kind's own. follow: the edict index of whom its leader shoots at
	};

	// Whether a bot plays an order of this kind: board, unload and build wait for Strategy's M3, release is no order.
	inline bool orderPlayable(const int kind)
	{
		return kind >= O_MOVE && kind <= O_FOLLOW;
	}

	// The order a bot plays of those published: one for its slot and its side, playable, the newest (the highest serial; the lower
	// index on a tie, the same answer whatever the order of the array). nullptr for none.
	inline const Order* orderFor(const Order* orders, const int n, const int slot, const int side)
	{
		const Order* best = nullptr;

		for (int i = 0; i < n; i++)
		{
			const Order& o = orders[i];

			if (o.slot != slot || o.side != side || !isSide(side) || !orderPlayable(o.kind))
				continue;

			if (best == nullptr || o.serial > best->serial)
				best = &o;
		}

		return best;
	}

	// Whether a follower has a place of its own, and whom its leader shoots at (an edict index, 0 nobody) (CHANGE 65)
	inline bool orderHasSpot(const Order& o)
	{
		return o.kind == O_FOLLOW && o.radius > 0.0f;
	}

	// Whether the path a follower walks leads to where his player was: his place has moved so far since it was asked for that the rest of the
	// way (left: to the place now) is no guide any more.
	inline bool followPathStale(const float moved, const float left)
	{
		return moved > std::max(300.0f, left * 0.35f);
	}

	// Off the waypoints (CHANGE 36) a bot walks to the nearest one, wherever that lies. A follower does not when that takes it clearly farther from
	// its place (CHANGE 65): it walks straight, and only where straight on is blocked goes back to one. left: from the bot to its place; wptLeft:
	// from the waypoint to it.
	constexpr float OFF_BACK = 150.0f;

	inline bool offWaypointHelps(const bool follows, const bool blocked, const float left, const float wptLeft)
	{
		return !follows || blocked || wptLeft <= left + OFF_BACK;
	}

	// A follower whose path leads it away from its place (CHANGE 65). grew: how much farther from the place its own last steps took it (less than 0
	// nearer), the place taken as it is now, so that a player who walks off counts for nothing. A path that has led it AWAY farther is dropped and it
	// walks straight; where that gets nowhere it asks again, and the next path may lead three times as far round, the third as far as it likes. So
	// a building is gone round after two tries at most. It starts afresh at its place, or once the place is somewhere else (AWAY_MOVED).
	constexpr float AWAY = 600.0f;
	constexpr float AWAY_ROUND = 1800.0f;
	constexpr float AWAY_MOVED = 1500.0f;
	constexpr float AWAY_STEP = 400.0f;     // farther than this between two looks: it was put there
	constexpr float AWAY_GAIN = 64.0f;      // straight on, this much nearer than ever is getting on
	constexpr float AWAY_WAIT = 5.0f;       // and this long without it is getting nowhere

	struct Away
	{
		float gone = 0.0f;         // how far the paths since the last drop have led it away
		int drops = 0;
		bool straight = false;     // it walks straight, and asks for no path
		float best = 0.0f, bestAt = 0.0f;
		float x = 0.0f, y = 0.0f;  // the place at the last drop

		void clear() { *this = Away(); }

		// One look. onPath: it walks a path. True: drop that path.
		bool look(const float grew, const bool onPath, const float left, const float px, const float py, const float now)
		{
			if (drops > 0 && std::hypot(px - x, py - y) > AWAY_MOVED)
				clear();

			if (straight)
			{
				if (left < best - AWAY_GAIN || bestAt > now)
				{
					best = left;
					bestAt = now;
				}
				else if (now - bestAt > AWAY_WAIT)
					nowhere();
			}

			if (!onPath)
				return false;

			gone = std::max(0.0f, gone + grew);

			if (drops >= 2 || gone <= (drops == 0 ? AWAY : AWAY_ROUND))
				return false;

			gone = 0.0f;
			drops++;
			straight = true;
			best = left;
			bestAt = now;
			x = px;
			y = py;
			return true;
		}

		// Straight on got nowhere: a path again
		void nowhere()
		{
			straight = false;
			gone = 0.0f;
		}
	};

	inline int orderHelps(const Order& o)
	{
		return o.kind == O_FOLLOW && o.leash >= 1.0f ? static_cast<int>(o.leash + 0.5f) : 0;
	}

	// How a bot plays its order.
	struct OrderShape
	{
		float here = ORDER_REACH;     // how near its mark across the floor counts as there
		bool hold = true;             // it stands at its mark (every kind but follow)
		bool track = false;           // its mark is a player who moves (follow): it stays near him and walks after him
		bool face = false;            // at its mark it faces its target (attack: bot.cpp works out the building's own here)
		bool quiet = false;           // on its way it looks for no fight until it is hurt (move)
		float leash = 0.0f;           // it follows an enemy at most this far from its point; 0 no limit, -1 it follows none
	};

	// STRATEGY.txt 14.3: move goes and fights back only when hit; attack-move and capture fight what they meet; attack goes for its
	// building; defend holds the point and chases no farther than the leash; hold stays and fires at what is in range; follow keeps
	// near its player. Every one still fights back when it is hit.
	inline OrderShape orderShape(const Order& o)
	{
		OrderShape s;
		const float here = o.radius > 0.0f ? std::max(ORDER_REACH, o.radius * ORDER_ZONE_SHARE) : ORDER_REACH * 0.75f;

		switch (o.kind)
		{
		case O_MOVE:
			s.here = here;
			s.quiet = true;
			s.leash = -1.0f;
			break;
		case O_ATTACKMOVE:
		case O_CAPTURE:
			s.here = here;
			break;
		case O_ATTACK:
			s.face = true;
			break;
		case O_DEFEND:
			s.here = here;
			s.leash = o.leash > 0.0f ? o.leash : (o.radius > 0.0f ? std::max(o.radius, ORDER_LEASH) : ORDER_LEASH);
			break;
		case O_HOLD:
			s.here = ORDER_REACH;
			s.leash = -1.0f;
			break;
		case O_FOLLOW:
			s.hold = false;
			s.track = true;
			s.here = ORDER_FOLLOW_NEAR;
			s.leash = o.radius > 0.0f ? ORDER_SPOT_LEASH : 0.0f;
			break;
		default:
			break;
		}

		return s;
	}

	// Whether a commanded bot goes after an enemy it has lost sight of: an enemy this far from the order's point
	inline bool orderMayChase(const OrderShape& s, const float enemyFromPoint)
	{
		if (s.leash < 0.0f)
			return false;

		return s.leash == 0.0f || enemyFromPoint <= s.leash;
	}

	// Whether a commanded bot looks for a fight now: a quiet one (move) only at its mark or when hurt lately
	inline bool orderSeeksFight(const OrderShape& s, const bool here, const bool hurtLately)
	{
		return !s.quiet || here || hurtLately;
	}

	struct Pair
	{
		float cost;
		int slot;
		int bot;     // index into the bots array
		int demand;
	};

	// One post for each bot, in the order of the bots array. A bot without one (R_NONE) is left to the stock behaviour; with
	// `later` set it waits a moment first.
	//
	// Per side, the sides independent of each other:
	//   1. a carrier carries, never freed and never counted against the change limit
	//   2. a bot with an enemy keeps its post while it still makes sense, and is given nothing new
	//   3. a share of the side (freePct) is left to fight and roam as before, the same bots for a seed; a bot fetching or
	//      returning something is never one of them
	//   4. what the objectives ask for (assaultDemands, uplinkDemands, flagDemands), each with places and a priority
	//   5. the cheapest bot and post first (the walk less the priority, less a bonus for the post it has), while the post
	//      has places left; at most maxNew bots of the side take a post they did not have
	inline void plan(const Mode mode, const Obj* objs, const int nObjs, const Bot* bots, const int nBots, const Params& p, Assign* out)
	{
		for (int i = 0; i < nBots; i++)
			out[i] = Assign();

		if (mode == MODE_NONE || objs == nullptr || nObjs <= 0 || bots == nullptr || nBots <= 0 || nBots > MAX_BOTS)
			return;

		static Pair pairs[MAX_BOTS * MAX_DEMANDS];
		static Demand demands[MAX_DEMANDS];
		bool deferred[MAX_BOTS] = {};

		for (int side = 1; side <= g_sides; side++)
		{
			int changes = 0;
			int mine[MAX_BOTS];
			int nMine = 0;

			// a bot under the commander's order (CHANGE 30) plays its order, not the plan: it is given nothing and counts for nothing
			for (int i = 0; i < nBots; i++)
			{
				if (bots[i].side == side && !bots[i].commanded)
					mine[nMine++] = i;
			}

			if (nMine == 0)
				continue;

			std::sort(mine, mine + nMine, [&](const int a, const int b) { return bots[a].slot < bots[b].slot; });

			// Strategy's caps grow with the side (CHANGE 29); every other mode keeps its own
			const int sc = (mode == MODE_STRATEGY) ? strategyScale(nMine) : 1;
			const int perObj = p.perObj * sc;
			const int maxNew = p.maxNew * sc;

			auto byId = [&](const int id) -> const Obj*
			{
				if (id == 0)
					return nullptr;

				for (int k = 0; k < nObjs; k++)
				{
					if (objs[k].id == id)
						return &objs[k];
				}

				return nullptr;
			};

			// 1. carriers
			const Obj* carrierTarget = nullptr;

			for (int k = 0; k < nMine; k++)
			{
				const int i = mine[k];
				const Obj* o = byId(bots[i].carryingObj);

				if (o != nullptr && o->state == ST_CARRIED && o->carrierSlot == bots[i].slot)
				{
					out[i].obj = o->id;
					out[i].role = R_CARRY;
					out[i].target = 0;

					if (o->kind == K_UPLINK)
					{
						out[i].target = chooseTarget(bots[i], objs, nObjs, side, bots[i].curTarget);
						carrierTarget = byId(out[i].target);
					}
				}
			}

			// 2. who can be given a post
			int cand[MAX_BOTS];
			int nCand = 0;

			for (int k = 0; k < nMine; k++)
			{
				const int i = mine[k];

				if (out[i].role != R_NONE || !bots[i].planOk)
					continue;

				if (bots[i].busy)
				{
					const Obj* cur = byId(bots[i].curObj);

					if (cur != nullptr && roleValid(cur, bots[i].curRole, side, bots[i].slot))
					{
						out[i].obj = cur->id;
						out[i].role = bots[i].curRole;
						out[i].target = 0;
					}

					continue;
				}

				cand[nCand++] = i;
			}

			// 3. the free share
			const int nFree = nMine * p.freePct / 100;
			bool isFree[MAX_BOTS] = {};
			int ranked[MAX_BOTS];

			for (int k = 0; k < nCand; k++)
				ranked[k] = cand[k];

			std::sort(ranked, ranked + nCand, [&](const int a, const int b)
				{
					const std::uint32_t ha = hashSlot(bots[a].slot, p.seed);
					const std::uint32_t hb = hashSlot(bots[b].slot, p.seed);

					if (ha != hb)
						return ha < hb;

					return bots[a].slot < bots[b].slot;
				});

			int freed = 0;

			for (int k = 0; k < nCand && freed < nFree; k++)
			{
				const int i = ranked[k];

				if ((bots[i].curRole == R_FETCH || bots[i].curRole == R_RETURN) && roleValid(byId(bots[i].curObj), bots[i].curRole, side, bots[i].slot))
					continue;

				isFree[i] = true;
				freed++;
			}

			// 4. what is asked for
			int nDemands = 0;

			switch (mode)
			{
			case MODE_ASSAULT:
				nDemands = assaultDemands(demands, side, objs, nObjs, bots, nBots);
				break;
			case MODE_UPLINK:
				nDemands = uplinkDemands(demands, side, objs, nObjs, carrierTarget);
				break;
			case MODE_CTF:
				nDemands = flagDemands(demands, side, objs, nObjs);
				break;
			case MODE_STRATEGY:
				nDemands = strategyDemands(demands, side, objs, nObjs, bots, nBots, nCand - freed, sc, perObj);
				break;
			default:
				break;
			}

			// 5. the cheapest first
			int nPairs = 0;

			for (int di = 0; di < nDemands; di++)
			{
				for (int k = 0; k < nCand; k++)
				{
					const int i = cand[k];

					if (isFree[i])
						continue;

					bool blocked = false;

					for (int b = 0; b < p.nBlocked; b++)
					{
						if (p.blocked[b].slot == bots[i].slot && p.blocked[b].obj == demands[di].obj->id)
							blocked = true;
					}

					if (blocked)
						continue;

					// a bot too heavy to carry a flag can stand on it all day
					if (demands[di].role == R_FETCH && demands[di].obj->kind == K_FLAG && !bots[i].canTake)
						continue;

					float cost = walkTo(bots[i], *demands[di].obj) - demands[di].prio * OBJ_PRIO_UNITS;

					if (bots[i].curObj == demands[di].obj->id && bots[i].curRole == demands[di].role)
						cost -= OBJ_STAY_BONUS;

					pairs[nPairs].cost = cost;
					pairs[nPairs].slot = bots[i].slot;
					pairs[nPairs].bot = i;
					pairs[nPairs].demand = di;
					nPairs++;
				}
			}

			std::sort(pairs, pairs + nPairs, [](const Pair& a, const Pair& b)
				{
					if (a.cost != b.cost)
						return a.cost < b.cost;
					if (a.slot != b.slot)
						return a.slot < b.slot;

					return a.demand < b.demand;
				});

			for (int pi = 0; pi < nPairs; pi++)
			{
				const int i = pairs[pi].bot;
				const Demand& dm = demands[pairs[pi].demand];

				if (out[i].role != R_NONE)
					continue;

				int onRole = 0;
				int onObj = 0;

				for (int k = 0; k < nMine; k++)
				{
					const Assign& a = out[mine[k]];

					if (a.obj == dm.obj->id)
					{
						onObj++;

						if (a.role == dm.role)
							onRole++;
					}
				}

				if (onRole >= dm.want)
					continue;

				if ((dm.role == R_TAKE || dm.role == R_RETAKE || dm.role == R_HOLD || dm.role == R_CLEAR) && onObj >= perObj)
					continue;

				if (!(bots[i].curObj == dm.obj->id && bots[i].curRole == dm.role))
				{
					if (changes >= maxNew)
					{
						deferred[i] = true;
						continue;
					}

					changes++;
				}

				out[i].obj = dm.obj->id;
				out[i].role = dm.role;
				out[i].target = 0;
			}
		}

		for (int i = 0; i < nBots; i++)
		{
			if (deferred[i] && out[i].role == R_NONE)
				out[i].later = true;
		}
	}
}

#endif // BOT_OBJECTIVE_H
