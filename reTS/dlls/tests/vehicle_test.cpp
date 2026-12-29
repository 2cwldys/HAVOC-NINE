/***
*  vehicle_test.cpp -- Strategy's ground vehicles with no game (h9_vehicle_calc.h, the server's h9_vehicle.cpp and the client's
*  h9_vehicle_view.cpp share it).
*
*  The type table, the design's speed, armour by facing and the hull, repair, the damage state and the skins, the tread phase, the
*  seats (the nearest free one, switching, who lays the turret and fires what), the exits, the frames (the engine's own rotation, a
*  point on the turret and the gun), the turret's traverse and limits, crushing and ramming, the handling of a tracked and a wheeled
*  hull, the ground under four points and the fall.
*
*    cmake --build <dir> --target vehicle_test --config Release, then run vehicle_test
*
*  It prints each check that fails and ends with "PASS" or "FAIL" and the count, which it also returns.
***/
#include "../h9_vehicle_calc.h"
#include "../h9_controller_calc.h"

#include <stdio.h>
#include <stdlib.h>

using namespace h9veh;

static int g_checks = 0, g_failed = 0;

static void Expect(bool ok, const char* what)
{
	g_checks++;
	if (!ok)
	{
		g_failed++;
		printf("  WRONG: %s\n", what);
	}
}

static bool Near(float a, float b, float tol) { return fabsf(a - b) <= tol; }
static float Dist2(V3 a, V3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }
static bool NearV(V3 a, V3 b, float tol) { return Near(a.x, b.x, tol) && Near(a.y, b.y, tol) && Near(a.z, b.z, tol); }

static void TestTable()
{
	Expect(TypeByClassname("h9_veh_tank") == TYPE_TANK, "h9_veh_tank is the tank");
	Expect(TypeByClassname("h9_veh_apc") == TYPE_APC, "h9_veh_apc is the APC");
	Expect(TypeByClassname("h9_veh_truck") == TYPE_TRUCK, "h9_veh_truck is the truck");
	Expect(TypeByClassname("h9_veh_supply") == TYPE_SUPPLY && TYPE_SUPPLY == 9 && TypeByName("supply") == TYPE_SUPPLY, "h9_veh_supply is type 9");
	Expect(TypeOf(TYPE_SUPPLY).nSeats == 2 && TypeOf(TYPE_SUPPLY).nWeapons == 0 && TypeOf(TYPE_SUPPLY).seats[0].role == ROLE_DRIVER, "the supply lorry: a driver, a passenger, no gun");
	Expect(SupplyBody(0) == 0 && SupplyBody(1) == 1 && SupplyBody(3) == 3 && SupplyBody(9) == 3 && SupplyBody(-1) == 0, "its load is its body, 0 to 3");
	Expect(TypeByClassname("h9_car") == TYPE_NONE && TypeByClassname(nullptr) == TYPE_NONE, "no other classname is a vehicle");
	Expect(TypeByName("tank") == TYPE_TANK && TypeByName("APC") == TYPE_APC && TypeByName("Truck") == TYPE_TRUCK, "the short names, any case");
	Expect(TypeByName("h9_veh_apc") == TYPE_APC && TypeByName("tan") == TYPE_NONE && TypeByName("tanks") == TYPE_NONE && TypeByName("") == TYPE_NONE,
		"a classname is a name too; a part or more of one is not");
	Expect(&TypeOf(0) == &TypeOf(TYPE_TANK) && &TypeOf(99) == &TypeOf(TYPE_TANK), "a type out of range reads the tank's row");
	for (int i = TYPE_NONE + 1; i < TYPE_COUNT; i++)
	{
		const Type& t = TypeOf(i);
		char what[160];
		snprintf(what, sizeof(what), "%s: seats, weapons, fx and exits within the table's room", t.title);
		Expect(t.nSeats > 0 && t.nSeats <= MAX_VEH_SEATS && (t.nWeapons > 0 || t.drive == DRIVE_AIR || i == TYPE_SUPPLY) && t.nWeapons <= MAX_VEH_WEAPONS && t.nFx <= MAX_VEH_FX && t.nExits <= MAX_VEH_EXITS, what);
		snprintf(what, sizeof(what), "%s: its models are the Strategy folder's", t.title);
		Expect(strncmp(t.model, "models/h9/strategy/st_", 22) == 0 && strncmp(t.wreck, "models/h9/strategy/st_", 22) == 0, what);
		snprintf(what, sizeof(what), "%s: seat 0 is the driver, and only one", t.title);
		int drivers = 0;
		for (int s = 0; s < t.nSeats; s++)
			drivers += t.seats[s].role == ROLE_DRIVER;
		Expect(t.seats[0].role == ROLE_DRIVER && drivers == 1 && DriverSeat(t) == 0, what);
		snprintf(what, sizeof(what), "%s: every seat's own gun is a weapon of the type and not the turret's", t.title);
		bool ok = true;
		for (int s = 0; s < t.nSeats; s++)
			if (t.seats[s].weapon >= 0)
				ok = ok && t.seats[s].weapon < t.nWeapons && t.weapons[t.seats[s].weapon].on != ON_GUN;
		Expect(ok, what);
		if (i == TYPE_SUPPLY)
			continue; // unarmed
		if (t.drive == DRIVE_AIR)
			continue; // the helicopter: no turret, its guns are its door gunners' own (heli_test.cpp has its flight)
		snprintf(what, sizeof(what), "%s: the gun's limits run low to high and hold 0", t.title);
		Expect(t.gunMin < 0 && t.gunMax > 0, what);
		snprintf(what, sizeof(what), "%s: a muzzle ahead of its pivot", t.title);
		int w[2];
		Expect(TurretWeapons(t, w) >= 1 && t.weapons[w[0]].muzzle.x > t.gunPivot.x, what);
	}
	Expect(TypeOf(TYPE_TANK).nSeats == 3 && TypeOf(TYPE_APC).nSeats == 8 && KeySeats(TypeOf(TYPE_TRUCK)) == 4,
		"seats: tank 3, APC 8 (8.1), truck 4 (8.1) and its command seat");
	Expect(TypeOf(TYPE_TANK).drive == DRIVE_TRACKED && TypeOf(TYPE_APC).drive == DRIVE_WHEELED && TypeOf(TYPE_TRUCK).drive == DRIVE_WHEELED,
		"the tank is tracked, the APC and the truck wheeled");
	Expect(TypeOf(TYPE_TANK).weapons[0].kind == WPN_CANNON && Near(TypeOf(TYPE_TANK).weapons[0].damage, 350, 0.01f) &&
			   Near(TypeOf(TYPE_TANK).weapons[0].radius, 200, 0.01f) && Near(TypeOf(TYPE_TANK).weapons[0].interval, 3, 0.01f),
		"the tank's cannon: 350, splash 200, one shot every 3 s (8.1)");
	Expect(Near(1.0f / TypeOf(TYPE_APC).weapons[0].interval, 9, 0.01f) && Near(TypeOf(TYPE_APC).weapons[0].damage, 33, 0.01f),
		"the MG: 33 a round, 9 a second (8.9.4)");
	Expect(TypeOf(TYPE_TANK).treads && !TypeOf(TYPE_APC).treads && !TypeOf(TYPE_TRUCK).treads, "only the tank has tread phases");
	Expect(TypeOf(TYPE_APC).nExits == 6 && TypeOf(TYPE_APC).exits[0].x < -150, "the APC's exits stand behind its ramp");
}

static void TestDesign()
{
	Expect(Near(TypeTop(TypeOf(TYPE_TANK)), 465, 1), "the stock tank: 480 x (1.25 - 0.5 x 9/16) = 465");
	Expect(Near(TypeTop(TypeOf(TYPE_APC)), 615, 1), "the stock APC: 600 x (1.25 - 0.5 x 4.5/10) = 615");
	Expect(Near(TypeTop(TypeOf(TYPE_TRUCK)), 350, 1), "the truck at half its weight: its chassis's 350 (8.1)");
	Expect(Near(DesignTop(400, 1, 10, 10), 300, 0.5f), "fully loaded, a Standard engine: 0.75 of the chassis's");
	Expect(Near(DesignTop(400, 1, 5, 10), 400, 0.5f), "at half weight: the chassis's own");
	Expect(Near(DesignTop(400, 2, 0, 10), 460, 0.5f), "never past 1.15 of the chassis's");
	Expect(Near(DesignTop(400, 0.2f, 10, 10), 160, 0.5f), "never under 0.4 of it");

	Health h;
	const Type& tank = TypeOf(TYPE_TANK);
	HealthInit(h, tank.hull, tank.plates, tank.plateArmour);
	Expect(Near(h.armourMax[FACE_FRONT], 600, 0.01f) && Near(h.armourMax[FACE_LEFT], 300, 0.01f) && Near(h.armourMax[FACE_RIGHT], 300, 0.01f) &&
			   Near(h.armourMax[FACE_REAR], 150, 0.01f),
		"the tank's plates 4/2/1: 600 front, 300 each side, 150 rear (8.9.3)");
	Expect(Near(HealthMax(h), 3550, 0.01f), "the tank: 2200 hull + 1350 armour");
	const Type& apc = TypeOf(TYPE_APC);
	HealthInit(h, apc.hull, apc.plates, apc.plateArmour);
	Expect(Near(HealthMax(h), 2400, 0.01f), "the APC: 1200 hull + 1200 armour");
	const Type& truck = TypeOf(TYPE_TRUCK);
	HealthInit(h, truck.hull, truck.plates, truck.plateArmour);
	Expect(Near(HealthMax(h), 8000, 0.01f), "the truck: 8000 in all (8.1)");
	const int none[3] = {0, 0, 0};
	HealthInit(h, 0, none, 150);
	Expect(h.hullMax >= 1 && HealthShare(h) == 1, "a hull of 0 is made 1, never a division by 0");
}

static void TestDamage()
{
	// facings
	Expect(HitFacing(Make(1, 0, 0), false) == FACE_FRONT, "from straight ahead: the front");
	Expect(HitFacing(Make(1, 0.99f, 0), false) == FACE_FRONT, "44.7 degrees off the nose: still the front");
	Expect(HitFacing(Make(1, 1.02f, 0), false) == FACE_LEFT, "past 45 degrees to the left: the left");
	Expect(HitFacing(Make(0, -1, 0), false) == FACE_RIGHT, "from the right");
	Expect(HitFacing(Make(-1, 0.5f, 0), false) == FACE_REAR, "from behind, 27 degrees off the tail: the rear");
	Expect(HitFacing(Make(-1, 1.02f, 0), false) == FACE_LEFT, "past 45 degrees off the tail: the side");
	Expect(HitFacing(Make(0.2f, 0, 1), true) == FACE_REAR, "splash from 11 degrees off straight above: the rear (8.9.3)");
	Expect(HitFacing(Make(1, 0, 1), true) == FACE_FRONT, "splash from 45 degrees up ahead: the front");
	Expect(HitFacing(Make(0.2f, 0, 1), false) == FACE_FRONT, "a bullet from high ahead is not splash: by its yaw");
	Expect(HitFacing(Make(0, 0, 1), false) == FACE_REAR && HitFacing(Make(0, 0, -1), true) == FACE_REAR, "straight up or down: the rear");

	{	// 8.23: light rockets an armoured carrier and a tank take, by the side they come from (nothing else hurting it)
		const auto hits = [](int type, int facing, float damage) {
			Health v;
			HealthInit(v, TypeOf(type).hull, TypeOf(type).plates, TypeOf(type).plateArmour);
			int n = 0;
			while (v.hull > 0 && n < 99)
			{
				ApplyHit(v, facing, damage);
				n++;
			}
			return n;
		};
		Expect(hits(TYPE_APC, FACE_REAR, 500) == 3 && hits(TYPE_APC, FACE_LEFT, 500) == 3 && hits(TYPE_APC, FACE_RIGHT, 500) == 3 && hits(TYPE_APC, FACE_FRONT, 500) == 4,
			"light rockets of 500: a carrier dies to 3 from the rear or a side, 4 from the front");
		Expect(hits(TYPE_TANK, FACE_REAR, 400) == 6 && hits(TYPE_TANK, FACE_LEFT, 400) == 7 && hits(TYPE_TANK, FACE_FRONT, 400) == 7, "a tank takes 400 of each: 6, 7 and 7 as before");
	}

	// armour first, then the hull
	Health h;
	const Type& tank = TypeOf(TYPE_TANK);
	HealthInit(h, tank.hull, tank.plates, tank.plateArmour);
	Expect(Near(ApplyHit(h, FACE_FRONT, 350), 0, 0.01f) && Near(h.armour[FACE_FRONT], 250, 0.01f) && Near(h.hull, 2200, 0.01f),
		"a shell on the front: the plates take it all");
	Expect(Near(ApplyHit(h, FACE_FRONT, 350), 100, 0.01f) && Near(h.armour[FACE_FRONT], 0, 0.01f) && Near(h.hull, 2100, 0.01f),
		"the next: 250 to the plates, 100 through to the hull");
	Expect(Near(ApplyHit(h, FACE_REAR, 100), 0, 0.01f) && Near(h.armour[FACE_REAR], 50, 0.01f), "the rear's own plates are apart");
	Expect(Near(ApplyHit(h, 7, 60), 10, 0.01f), "a facing out of range counts as the rear");
	Expect(Near(ApplyHit(h, FACE_LEFT, -5), 0, 0.01f) && Near(h.armour[FACE_LEFT], 300, 0.01f), "a negative hit does nothing");
	Expect(Near(ApplyHit(h, FACE_FRONT, 99999), 2090, 0.01f) && h.hull == 0, "a hit never takes the hull under 0");
	Expect(Near(ScaledDamage(33, true, 0.10f), 3.3f, 0.001f) && Near(ScaledDamage(350, false, 0.10f), 350, 0.001f),
		"bullets x0.10, blasts whole (8.1)");
	Expect(Near(ScaledDamage(33, true, 7), 33, 0.001f) && ScaledDamage(-3, false, 1) == 0, "the scale is held to 0..1; no negative damage");

	// repair: the hull first, then the most worn facing
	HealthInit(h, 1000, tank.plates, 150);
	ApplyHit(h, FACE_FRONT, 700); // 600 armour, 100 hull
	ApplyHit(h, FACE_LEFT, 150);  // half the left
	Expect(Near(Repair(h, 50), 50, 0.01f) && Near(h.hull, 950, 0.01f) && Near(h.armour[FACE_FRONT], 0, 0.01f), "repair mends the hull first");
	Expect(Near(Repair(h, 100), 100, 0.01f) && Near(h.hull, 1000, 0.01f) && Near(h.armour[FACE_FRONT], 50, 0.01f),
		"then the most worn facing (the front, at 0)");
	Expect(Near(Repair(h, 100000), 700, 0.01f) && Near(HealthTotal(h), HealthMax(h), 0.01f), "and no further than whole");
	Expect(Repair(h, 10) == 0 && Repair(h, -4) == 0, "a whole vehicle takes nothing");

	// the state and the skins
	Expect(DamageState(1.0f) == 0 && DamageState(0.67f) == 0 && DamageState(0.66f) == 1 && DamageState(0.34f) == 1 && DamageState(0.33f) == 2 &&
			   DamageState(0) == 2,
		"damaged under two thirds, heavily under a third (the Mech's mw_wear)");
	Expect(SkinOf(0, 0, 0, false, true) == 0 && SkinOf(1, 0, 0, false, true) == 1 && SkinOf(2, 0, 0, false, true) == 2, "the colours: neutral, MSR, Insurrection");
	Expect(SkinOf(2, 2, 0, false, true) == 8 && SkinOf(1, 1, 0, false, false) == 4, "colour + 3 x damage");
	Expect(SkinOf(1, 1, 2, false, true) == 24 && SkinOf(1, 1, 2, false, false) == 4, "+ 10 x the tread phase, the tank's alone");
	Expect(SkinOf(2, 2, 1, true, true) == 19 && SkinOf(1, 0, 0, true, false) == 9, "burnt out: 9, with the phase");
	Expect(SkinOf(7, 9, -1, false, true) == 6 + 20, "a side, damage or phase out of range is held to the table");
}

static void TestTreads()
{
	float along = 0;
	int phase = 0;
	phase = TreadAdvance(along, phase, 2.0f, 2.33f, 1);
	Expect(phase == 0 && Near(along, 2.0f, 0.001f), "under a step the phase waits");
	phase = TreadAdvance(along, phase, 0.5f, 2.33f, 1);
	Expect(phase == 1 && Near(along, 0.17f, 0.01f), "a step: the next phase");
	phase = TreadAdvance(along, phase, 50.0f, 2.33f, 1);
	Expect(phase == 2, "a long move steps once at most, so it never strobes backwards");
	along = 0;
	phase = TreadAdvance(along, 0, -2.4f, 2.33f, 1);
	Expect(phase == 2, "backwards: the phase runs the other way, round from 0 to 2");
	Expect(TreadAdvance(along, 1, 5, 0, 1) == 1, "no step size: no change");
}

static void TestSeats()
{
	const Type& tank = TypeOf(TYPE_TANK);
	const Type& apc = TypeOf(TYPE_APC);
	Expect(NearestFreeSeat(tank, 0, Make(150, 60, 0)) == 0, "beside the tank's front left: the driver's seat");
	Expect(NearestFreeSeat(tank, 0, Make(-60, -80, 0)) == 1, "beside the turret's right: the gunner's");
	Expect(NearestFreeSeat(tank, 0, Make(-60, 90, 0)) == 2, "beside the turret's left: the commander's");
	Expect(NearestFreeSeat(tank, 1u, Make(150, 60, 0)) != 0, "a taken seat is passed over");
	Expect(NearestFreeSeat(tank, 7u, Make(0, 0, 0)) == -1, "a full tank: none");
	// a person's seat (st_veh_best_seat): the wheel, a gun, a place, wherever he stands
	Expect(BestFreeSeat(tank, 0, Make(-60, -80, 0)) == 0 && BestFreeSeat(apc, 0, Make(-250, 0, 0)) == 0, "the wheel first, from the back too");
	Expect(BestFreeSeat(tank, 1, Make(150, 60, 0)) == 1 && BestFreeSeat(apc, 1, Make(-250, 0, 0)) == 1, "then the gun");
	Expect(BestFreeSeat(tank, 3, Make(150, 60, 0)) == 2 && BestFreeSeat(apc, 3, Make(-250, 0, 0)) >= 2, "then the next gun, or a place");
	Expect(BestFreeSeat(tank, 7, Make(0, 0, 0)) == -1, "a full tank: none");
	Expect(BestFreeSeat(TypeOf(TYPE_HELI), 1, Make(0, 0, 0)) == 2, "a helicopter's door gun before its co-pilot's place");
	for (int k = TYPE_NONE + 1; k < TYPE_COUNT; k++)
		if (HasRow(k))
			for (unsigned taken = 0; taken < (1u << TypeOf(k).nSeats); taken++)
			{
				const int seat = BestFreeSeat(TypeOf(k), taken, Make(-60, 80, 0));
				Expect(seat < 0 ? NearestFreeSeat(TypeOf(k), taken, Make(0, 0, 0)) < 0 : !SeatTaken(taken, seat) && TypeOf(k).seats[seat].role != ROLE_HQ, "always a free one, never the command seat");
			}
	Expect(!DriverBarred(0, 5, true) && !DriverBarred(DRIVER_PEOPLE, 5, false) && !DriverBarred(5, 5, true), "who may drive");
	Expect(DriverBarred(DRIVER_PEOPLE, 5, true) && DriverBarred(DRIVER_PEOPLE, 0, false) && DriverBarred(DRIVER_NOBODY, 5, false) && DriverBarred(4, 5, false), "who may not");
	Expect(NearestFreeSeat(apc, 0, Make(-250, 0, 0)) >= 2, "behind the APC: a passenger's seat");
	Expect(CanSwitch(tank, 1u, 0, 1) && !CanSwitch(tank, 3u, 0, 1) && !CanSwitch(tank, 1u, 0, 0) && !CanSwitch(tank, 1u, 0, 3) &&
			   !CanSwitch(tank, 1u, 0, -1),
		"a switch goes to a free seat of the type that is not his own");
	Expect(TurretSeat(tank, 1u) == 0, "the tank's driver alone lays the turret (8.1: he fires the main gun)");
	Expect(TurretSeat(tank, 3u) == 1 && TurretSeat(tank, 2u) == 1, "with a gunner, the gunner does");
	Expect(TurretSeat(tank, 4u) == -1, "the commander alone does not");
	Expect(TurretSeat(apc, 1u) == -1 && TurretSeat(apc, 2u) == 1, "the APC's driver never lays its turret");
	int w[2];
	SeatWeapons(tank, 1u, 0, w);
	Expect(w[0] == 0 && w[1] == 1, "the tank's driver alone: the cannon on attack, the coaxial MG on attack2");
	SeatWeapons(tank, 3u, 0, w);
	Expect(w[0] == -1 && w[1] == -1, "with a gunner the driver fires nothing");
	SeatWeapons(tank, 3u, 1, w);
	Expect(w[0] == 0 && w[1] == 1, "the gunner: the cannon and the coaxial MG");
	SeatWeapons(tank, 7u, 2, w);
	Expect(w[0] == 2 && w[1] == -1, "the commander: his pintle MG");
	SeatWeapons(apc, 0xffu, 4, w);
	Expect(w[0] == -1 && w[1] == -1, "a passenger fires nothing");
	SeatWeapons(apc, 0xffu, 9, w);
	Expect(w[0] == -1 && w[1] == -1, "no such seat: nothing");

	V3 spots[MAX_EXIT_SPOTS];
	int n = ExitSpots(apc, 3, 20, spots);
	Expect(n == 6 + 7 && NearV(spots[0], Make(-205, -34, 0), 0.01f), "an APC passenger leaves behind the ramp first");
	n = ExitSpots(apc, 0, 20, spots);
	Expect(n == 7 && spots[0].y > apc.width / 2 && Near(spots[0].x, 64, 0.01f), "its driver leaves on his own side (left), beside his seat");
	n = ExitSpots(tank, 1, 20, spots);
	Expect(spots[0].y < -tank.width / 2 && spots[1].y > tank.width / 2, "the tank's gunner sits right: right first, then left");
	Expect(Near(spots[n - 1].z, tank.height + 1, 0.01f), "the roof is the last resort");
}

static void TestFrames()
{
	const V3 f = Make(1, 0, 0), l = Make(0, 1, 0);
	Expect(NearV(Apply(Rotation(0, 0, 0), Make(3, 4, 5)), Make(3, 4, 5), 1e-4f), "no angles: no turn");
	Expect(NearV(Apply(Rotation(0, 90, 0), f), Make(0, 1, 0), 1e-4f), "yaw 90: the nose points along +y");
	Expect(Apply(Rotation(10, 0, 0), f).z > 0.17f, "pitch is nose up (the engine draws AngleMatrix of -pitch)");
	Expect(Apply(Rotation(0, 0, 10), l).z > 0.17f, "roll lifts the left side, as the engine draws it");
	const Mat r = Rotation(7, 123, -11);
	Expect(NearV(ApplyInverse(r, Apply(r, Make(3, -4, 5))), Make(3, -4, 5), 1e-3f), "the inverse undoes the turn");
	Expect(NearV(ToWorld(Make(100, 200, 300), 0, 180, 0, Make(10, 0, 5)), Make(90, 200, 305), 1e-3f), "a point of the model in the world");

	const Type& tank = TypeOf(TYPE_TANK);
	const V3 muzzle = tank.weapons[0].muzzle;
	Expect(NearV(Mounted(tank, ON_GUN, muzzle, 0, 0), muzzle, 1e-3f), "at rest the muzzle is where the rig has it");
	const V3 left = Mounted(tank, ON_GUN, muzzle, 90, 0);
	Expect(Near(left.x, tank.turretPivot.x, 0.01f) && Near(left.y, muzzle.x - tank.turretPivot.x, 0.01f), "turret 90: the gun over the left side");
	const V3 up = Mounted(tank, ON_GUN, muzzle, 0, 15);
	Expect(up.z > muzzle.z + 40 && up.x < muzzle.x, "the gun raised 15: the muzzle higher and drawn in");
	Expect(NearV(Mounted(tank, ON_TURRET, tank.gunPivot, 0, 30), tank.gunPivot, 1e-3f), "the gun's pitch does not move a turret point");
	Expect(NearV(Mounted(tank, ON_HULL, muzzle, 90, 30), muzzle, 1e-3f), "nor anything move a hull point");
	const V3 eye0 = SeatEye(tank, 1, 0, 0), eye180 = SeatEye(tank, 1, 180, 0);
	Expect(Near(eye0.y, -eye180.y, 0.01f) && Near(eye0.z, eye180.z, 0.01f), "the gunner's eye turns with the turret");
	Expect(NearV(SeatEye(tank, 0, 120, 10), tank.seats[0].eye, 1e-3f), "the driver's does not");
	Expect(NearV(SeatEye(tank, 99, 0, 0), Make(0, 0, tank.height), 1e-3f), "no such seat: over the middle");
	float yaw, pitch;
	DirAngles(GunDir(-135, 12), yaw, pitch);
	Expect(Near(yaw, -135, 0.01f) && Near(pitch, 12, 0.01f), "an aim's angles come back from its direction");
	Expect(Near(AngleDiff(170, -170), -20, 0.001f) && Near(AngleDiff(-170, 170), 20, 0.001f) && Near(Wrap180(540), -180, 0.001f),
		"angles wrap the short way round");
}

static void TestTurret()
{
	const Type& tank = TypeOf(TYPE_TANK);
	Turret tu;
	float turned = TurretStep(tu, 90, 0, tank.traverse, tank.elevate, tank.gunMin, tank.gunMax, 0.5f);
	Expect(Near(tu.yaw, 27.5f, 0.01f) && Near(turned, 27.5f, 0.01f), "55 degrees a second: half a second turns 27.5");
	for (int i = 0; i < 20; i++)
		TurretStep(tu, 90, 0, tank.traverse, tank.elevate, tank.gunMin, tank.gunMax, 0.1f);
	Expect(Near(tu.yaw, 90, 0.01f), "it reaches the aim and stops there");
	Expect(TurretStep(tu, 90, 0, tank.traverse, tank.elevate, tank.gunMin, tank.gunMax, 0.1f) == 0, "on the aim it turns no further");
	tu.yaw = 170;
	TurretStep(tu, -170, 0, tank.traverse, tank.elevate, tank.gunMin, tank.gunMax, 0.5f);
	Expect(Near(tu.yaw, -170, 0.01f), "the short way across the back, not 340 degrees round");
	tu = Turret();
	TurretStep(tu, 0, 60, tank.traverse, tank.elevate, tank.gunMin, tank.gunMax, 0.5f);
	Expect(Near(tu.pitch, 15, 0.01f), "the gun rises at 30 degrees a second");
	for (int i = 0; i < 30; i++)
		TurretStep(tu, 0, 60, tank.traverse, tank.elevate, tank.gunMin, tank.gunMax, 0.1f);
	Expect(Near(tu.pitch, tank.gunMax, 0.01f), "and stops at its top (+20)");
	for (int i = 0; i < 30; i++)
		TurretStep(tu, 0, -80, tank.traverse, tank.elevate, tank.gunMin, tank.gunMax, 0.1f);
	Expect(Near(tu.pitch, tank.gunMin, 0.01f), "and at its lowest (-10)");
	tu.pitch = 45; // a gun put out of its limits (a design changed under it) comes back into them
	TurretStep(tu, 0, 0, tank.traverse, tank.elevate, tank.gunMin, tank.gunMax, 0.01f);
	Expect(tu.pitch <= tank.gunMax, "a gun outside its limits is held to them");
	Expect(TurretStep(tu, 50, 0, 40, 20, -10, 20, 0) == 0, "no time: no turn");
	const Type& truck = TypeOf(TYPE_TRUCK);
	tu = Turret();
	for (int i = 0; i < 40; i++)
		TurretStep(tu, 0, 70, truck.traverse, truck.elevate, truck.gunMin, truck.gunMax, 0.1f);
	Expect(Near(tu.pitch, 50, 0.01f), "the truck's MG to +50");
}

static void TestCrush()
{
	Expect(CrushDamage(CRUSH_MIN, 40) == 0 && CrushDamage(50, 40) == 0, "a crawl pushes, never hurts");
	Expect(CrushDamage(120, 3) == 0, "the buggy at 120 only shoves");
	Expect(Near(CrushDamage(200, 3), 40, 0.01f), "the buggy at 200 hurts badly: 40");
	Expect(CrushDamage(320, 3) >= 100 && CrushDamage(350, 3) >= 100, "the buggy from about 350 kills a man without armour");
	Expect(CrushDamage(300, 40) >= 210 && CrushDamage(200, 40) >= 110 && CrushDamage(500, 40) >= 410, "a tank as before or more");
	Expect(Near(CrushDamage(-300, 40), CrushDamage(300, 40), 0.01f), "backing over a man too");
	Expect(CrushDamage(300, 10) > 100 && CrushDamage(300, 10) < CrushDamage(300, 40), "a truck at 300 kills, under the tank");
	Expect(CrushDamage(260, 40) >= 100 && CrushDamage(260, 3) < 100, "the heavy vehicle kills at a lower speed");
	Expect(CrushDamage(400, 3) > CrushDamage(200, 40), "speed counts most");
	Expect(Near(CrushKeep(3), 0.92f, 0.001f) && CrushKeep(40) > 0.99f && CrushKeep(1000) >= 0.99f && CrushKeep(0.5f) >= 0.92f, "a run-over costs a little speed");
	Expect(CrushDamage(400, 40) > CrushDamage(300, 40) && CrushDamage(300, 40) > CrushDamage(300, 15), "more by speed, more by mass");
	Expect(CrushDamage(500, 0) == 0, "no mass: nothing");
	Expect(RamDamage(RAM_MIN, 40) == 0, "a nudge does no ramming damage");
	Expect(Near(RamDamage(400, 40), 672, 0.01f) && Near(RamDamage(400, 10), 168, 0.01f), "a ram at 400: 672 from a tank, 168 from a truck");
}

// A hull on a flat plane, driven for a while.
struct Drive
{
	Motion m;
	float yaw = 0, x = 0, y = 0;
	void Run(const Type& t, const Input& in, float seconds, float dt, float slope = 0)
	{
		const float top = TypeTop(t);
		const int steps = (int)(seconds / dt + 0.5f);
		for (int i = 0; i < steps; i++)
		{
			yaw += Step(t, top, m, in, slope, true, false, dt);
			x += cosf(yaw * RAD) * m.speed * dt;
			y += sinf(yaw * RAD) * m.speed * dt;
		}
	}
};

static void TestHandling()
{
	const Type& tank = TypeOf(TYPE_TANK);
	const Type& apc = TypeOf(TYPE_APC);
	Input w;
	w.push = 1;
	Drive d;
	d.Run(tank, w, 6, 0.02f);
	Expect(Near(d.m.speed, TypeTop(tank), 1), "flat out the tank reaches its top speed (465)");
	Drive slow;
	slow.Run(tank, w, 6, 0.1f);
	Expect(Near(slow.m.speed, d.m.speed, 2), "the same at 10 thinks a second as at 50");
	Drive fast;
	fast.Run(tank, w, 1, 0.02f);
	Expect(fast.m.speed > 150 && fast.m.speed < 300, "a second after setting off: under way, not yet at the top");
	Input s;
	s.push = -1;
	Drive r;
	r.Run(tank, s, 6, 0.02f);
	Expect(Near(r.m.speed, -TypeTop(tank) * tank.backShare, 1), "backwards at its back share");
	Input brake;
	brake.brake = true;
	d.Run(tank, brake, 1, 0.02f);
	Expect(d.m.speed == 0, "the brake stops it inside a second");

	Input pivot;
	pivot.turn = 1;
	Drive p;
	p.Run(tank, pivot, 1, 0.02f);
	Expect(Near(p.m.yawRate, tank.turnRate, 0.5f) && Near(p.x, 0, 0.01f) && Near(p.y, 0, 0.01f), "a tank pivots in place at its turn rate");
	Expect(Near(p.yaw, tank.turnRate * (1 - TRACK_BUILD / 2), 1.0f), "which it has built up in a fifth of a second");
	const float held = p.yaw;
	Input rest;
	p.Run(tank, rest, 0.5f, 0.02f);
	Expect(p.m.yawRate == 0 && p.yaw - held < 6, "let go, it stops within six degrees");
	Input right;
	right.turn = -1;
	Drive pr;
	pr.Run(tank, right, 1, 0.02f);
	Expect(pr.m.yawRate < -tank.turnRate + 0.5f, "D turns it right");
	{
		// the buggy at its top: the tyres hold so much, a tap of the key is a small turn, and slow it turns as tight as ever
		const Type& buggy = TypeOf(TYPE_BUGGY);
		const float top = TypeTop(buggy);
		Motion m;
		Input l;
		l.push = l.turn = 1;
		for (int i = 0; i < 100; i++)
			m.speed = top, Step(buggy, top, m, l, 0, true, false, 0.01f);
		Expect(m.yawRate > 55 && m.yawRate < 95, "the buggy at its top turns, and does not spin");
		Expect(Near(SteerLock(buggy, 200, top), buggy.maxSteer * (1 - 0.4f * 200 / top), 0.01f), "slow, its wheels turn as far as they go");
		for (int k = TYPE_NONE + 1; k < TYPE_COUNT; k++)
			if (HasRow(k) && TypeOf(k).drive == DRIVE_WHEELED)
				for (float v = 0; v <= TypeTop(TypeOf(k)); v += 5)
					Expect(SteerLock(TypeOf(k), v, TypeTop(TypeOf(k))) > 5, "steerable at every speed");
	}
	Input fwdLeft;
	fwdLeft.push = 1;
	fwdLeft.turn = 1;
	Drive moving;
	moving.Run(tank, w, 6, 0.02f);
	const float before = moving.yaw;
	moving.Run(tank, fwdLeft, 0.5f, 0.02f);
	Expect(moving.yaw - before < tank.turnRate * 0.5f * 0.6f, "at speed it turns more slowly than in place");

	Drive still;
	still.Run(apc, pivot, 1, 0.02f);
	Expect(Near(still.yaw, 0, 0.001f) && Near(still.m.steer, apc.maxSteer, 0.5f), "a wheeled hull at a standstill steers its wheels, not its body");
	Drive turning;
	turning.Run(apc, fwdLeft, 3, 0.02f);
	Expect(turning.yaw > 30 && turning.y > 0, "driving with the wheels turned: a curve to the left");
	Input none;
	turning.Run(apc, none, 1, 0.02f);
	Expect(Near(turning.m.steer, 0, 0.01f), "let go, the wheels come back straight");
	Drive back;
	Input backLeft;
	backLeft.push = -1;
	backLeft.turn = 1;
	back.Run(apc, backLeft, 2, 0.02f);
	Expect(back.yaw < 0, "backing with the wheels left swings the nose right, as a car does");

	// slopes
	Drive parked;
	parked.Run(tank, none, 3, 0.02f, 20);
	Expect(parked.m.speed == 0, "stopped on a 20 degree slope it stays (HOLD_SLOPE)");
	Drive rolls;
	rolls.Run(tank, none, 2, 0.02f, 35);
	Expect(rolls.m.speed < -20, "on 35 degrees it rolls back down");
	Drive climb, flat;
	climb.Run(tank, w, 4, 0.02f, 20);
	flat.Run(tank, w, 4, 0.02f, 0);
	Expect(climb.m.speed > 50 && climb.m.speed < flat.m.speed - 30, "it climbs 20 degrees, slower than on the flat");
	Drive air;
	air.m.speed = 300;
	const float turnInAir = Step(tank, TypeTop(tank), air.m, w, 0, false, false, 0.1f);
	Expect(air.m.speed == 300 && turnInAir == 0, "off the ground nothing drives or turns it");
	Drive stalled;
	stalled.m.speed = 0;
	Step(tank, TypeTop(tank), stalled.m, w, 0, true, true, 0.5f);
	Expect(stalled.m.speed == 0, "a stalled engine does not drive");
	Expect(Step(tank, TypeTop(tank), stalled.m, w, 0, true, false, 0) == 0, "no time: no step");
}

static void TestGround()
{
	const Type& tank = TypeOf(TYPE_TANK);
	float along[4], across[4];
	GroundPoints(tank, along, across);
	Expect(along[0] > 0 && along[2] < 0 && across[0] > 0 && across[1] < 0, "the points: front left, front right, rear left, rear right");
	float z = 5, pitch = 3, roll = 4;
	const bool all[4] = {true, true, true, true};
	const float flat[4] = {10, 10, 10, 10};
	Expect(Floor(tank, flat, all, z, pitch, roll) == 4 && Near(z, 10, 0.001f) && Near(pitch, 0, 0.001f) && Near(roll, 0, 0.001f), "flat ground: level");
	const float nose[4] = {30, 30, 10, 10};
	Floor(tank, nose, all, z, pitch, roll);
	Expect(pitch > 4 && Near(roll, 0, 0.001f) && Near(z, 20, 0.001f), "the front higher: nose up");
	const float leftUp[4] = {20, 10, 20, 10};
	Floor(tank, leftUp, all, z, pitch, roll);
	Expect(roll > 4 && Near(pitch, 0, 0.001f), "the left higher: the roll lifts the left");
	const bool some[4] = {true, false, false, false};
	pitch = 7;
	Expect(Floor(tank, leftUp, some, z, pitch, roll) == 1 && Near(pitch, 7, 0.001f) && Near(z, 20, 0.001f), "on one point: its height, the tilt kept");
	const bool nothing[4] = {false, false, false, false};
	z = 99;
	Expect(Floor(tank, flat, nothing, z, pitch, roll) == 0 && z == 99, "on none: nothing changes");

	float height = 100, fall = 0;
	Expect(FallStep(height, fall, true, 100, 0.02f) == 0 && height == 100, "on the floor it stays");
	float hit = 0;
	for (int i = 0; i < 100 && hit == 0; i++)
		hit = FallStep(height, fall, true, 0, 0.02f);
	Expect(height == 0 && fall == 0 && hit > 300 && hit < 450, "off a 100 unit drop: it lands at about 400 a second");
	height = 50;
	FallStep(height, fall, true, 80, 0.02f);
	Expect(height == 80, "a rise under it lifts it at once");
	height = 50;
	fall = 0;
	FallStep(height, fall, false, 0, 0.1f);
	Expect(height < 50 && fall < 0, "with no floor it falls");
	height = 10;
	FallStep(height, fall, true, 30, 0);
	Expect(height == 30 && fall == 0, "placed (no time): on its floor");
}

// The buggy (M3, third pass): its row, its speed, its open seats and the crew the model shows.
static void TestBuggy()
{
	int w0[2];
	const Type& b = TypeOf(TYPE_BUGGY);
	Expect(TypeByClassname("h9_veh_buggy") == TYPE_BUGGY && TypeByName("Buggy") == TYPE_BUGGY, "h9_veh_buggy and \"buggy\" are the buggy");
	Expect(b.drive == DRIVE_WHEELED && b.nSeats == 3 && b.seats[0].role == ROLE_DRIVER && b.seats[1].role == ROLE_GUNNER && b.seats[1].turret,
		"the buggy: a driver, and a gunner who lays its MG");
	Expect(b.seats[2].role == ROLE_PASSENGER && !b.seats[2].turret && KeySeats(b) == 3 && Near(b.seats[2].sit.y, -b.seats[0].sit.y, 0.01f), "and a passenger beside the driver");
	SeatWeapons(b, 0b111, 2, w0);
	Expect(w0[0] < 0 && w0[1] < 0, "who fires nothing");
	Expect(b.seats[0].open && b.seats[1].open && b.seats[2].open, "its seats are open (8.1)");
	Expect(Near(b.bulletScale, 0.5f, 0.001f), "bullets do half to it (st_vdmg_bullet_light, 8.1)");
	Expect(Near(TypeTop(b), 975, 1), "the stock buggy: 900 x (1.25 - 0.5 x 1/3) = 975, the fastest");
	Expect(TypeTop(b) > TypeTop(TypeOf(TYPE_APC)) && b.mass < TypeOf(TYPE_TRUCK).mass, "faster than the APC, lighter than the truck");
	Health h;
	HealthInit(h, b.hull, b.plates, b.plateArmour);
	Expect(Near(HealthMax(h), 550, 0.01f) && Near(h.armourMax[FACE_FRONT], 150, 0.01f) && h.armourMax[FACE_REAR] == 0,
		"400 hull and one front plate: 550 (8.1 had 600)");
	int w[2];
	SeatWeapons(b, 0b11, 0, w);
	Expect(w[0] < 0 && w[1] < 0, "its driver fires nothing");
	SeatWeapons(b, 0b11, 1, w);
	Expect(w[0] == 0 && b.weapons[0].kind == WPN_MG, "its gunner fires the MG");
	SeatWeapons(b, 0b01, 0, w);
	Expect(w[0] < 0, "nor does the driver alone (no driverTurret)");
	Expect(CrewBody(b, 0) == 0 && CrewBody(b, 0b01) == 1 && CrewBody(b, 0b10) == 2 && CrewBody(b, 0b11) == 3 && CrewBody(b, 0b100) == 0, "the crew shown: driver + 2 x gunner");
	Expect(CrewBody(TypeOf(TYPE_APC), 0xff) == 0, "a closed vehicle shows no crew");
	// a round into the open seats: the driver's head and body, a near miss, the bonnet
	const V3 sit = b.seats[0].sit, eye = b.seats[0].eye;
	Expect(OpenSeatHit(sit, eye, Make(eye.x + 4, eye.y + 6, eye.z), 14), "a round at the driver's head strikes him");
	Expect(OpenSeatHit(sit, eye, Make(sit.x, sit.y - 8, sit.z + 20), 14), "and one at his chest");
	Expect(!OpenSeatHit(sit, eye, Make(sit.x, sit.y - 30, sit.z + 20), 14), "one a hand's breadth past him does not");
	Expect(!OpenSeatHit(sit, eye, Make(90, 0, 38), 14), "the bonnet is no rider");
	Expect(!OpenSeatHit(sit, eye, Make(eye.x, eye.y, eye.z + 40), 14), "nor the air over his head");
	Expect(!OpenSeatHit(sit, sit, Make(sit.x, sit.y, sit.z), 14), "a seat with no height is never struck");
	// the gunner's eye turns with the ring
	const V3 eye0 = SeatEye(b, 1, 0, 0), eye90 = SeatEye(b, 1, 90, 0);
	Expect(Near(eye0.x, -46.5f, 0.25f) && fabsf(eye90.y - eye0.y) > 0.5f, "the gunner's eye turns with the ring");
	Expect(b.seqLand >= 0 && b.landTime > 0.3f, "it bounces on a hard landing");
	Expect(b.drivePerFrame > 50 && b.drivePerFrame < 60, "its wheels turn 56.5 units a second at framerate 1");
	Drive d;
	Input go;
	go.push = 1;
	d.Run(b, go, 4, 0.02f);
	Expect(Near(d.m.speed, TypeTop(b), 2), "flat out it reaches its top speed within four seconds");
	Drive t;
	t.Run(TypeOf(TYPE_TANK), go, 2, 0.02f);
	Drive q;
	q.Run(b, go, 2, 0.02f);
	Expect(q.m.speed > t.m.speed * 1.8f, "it gets away far quicker than the tank");
}

// The artillery (8.4): its row, the arc to a mark (exact, in range, flattened for the gun), the spread, the gun's floor over the cab,
// the deploy's progress.
static void TestArty()
{
	const Type& a = TypeOf(TYPE_ARTY);
	Expect(TypeByClassname("h9_veh_arty") == TYPE_ARTY && TypeByName("arty") == TYPE_ARTY && TypeByName("Artillery") == TYPE_ARTY,
		"h9_veh_arty, \"arty\" and \"artillery\" are the artillery");
	Expect(TypeByName("artiller") == TYPE_NONE && TypeByName("artillerys") == TYPE_NONE, "but not a part of its long name, or more");
	Expect(a.indirect && SlowDeploy(a) && a.nSeats == 2 && a.seats[1].turret && a.weapons[0].kind == WPN_ARTY, "the artillery: deploys, its gunner lays the howitzer");
	Expect(!SlowDeploy(TypeOf(TYPE_APC)) && !SlowDeploy(TypeOf(TYPE_TRUCK)) && !TypeOf(TYPE_TANK).indirect, "the others deploy at once and fire along their look");
	Expect(Near(TypeTop(a), 383.3f, 1), "the stock artillery: 400 x (1.25 - 0.5 x 7/12) = 383");
	Expect(WireTop(TypeTop(a)) == 383.375f && WireTop(465) == 465 && WireTop(-0.06f) == 0, "the top a vehicle drives at is a whole eighth, as the wire carries it");
	Health h;
	HealthInit(h, a.hull, a.plates, a.plateArmour);
	Expect(Near(HealthMax(h), 1600, 0.01f), "1000 hull and 1/1/1 plates: 1600");
	const float g = GRAVITY * a.weapons[0].gravity;
	// exact: the shell's own flight lands on the mark, at every range and height
	const V3 from = Make(0, 0, 110);
	const V3 marks[] = {Make(2000, 0, 0), Make(5000, 3000, 200), Make(-7000, -7000, -300), Make(0, 9990, 600), Make(2500, 100, 1500)};
	bool exact = true, inTime = true, inGun = true;
	for (const V3& m : marks)
	{
		const ArtyShot s = ArtySolve(from, m, g, 2000, 10000, a.gunMax);
		if (s.why != ARTY_OK)
		{
			exact = false;
			continue;
		}
		exact = exact && Len(Sub(ArtyAt(from, s.vel, g, s.time), m)) < 0.5f;
		inTime = inTime && s.time >= 2.0f && s.time <= ARTY_T_FAR + 0.01f;
		inGun = inGun && s.pitch <= a.gunMax + 0.01f && s.pitch > 0;
	}
	Expect(exact, "the arc's flight ends on the mark, to half a unit, near and far, high and low");
	Expect(inTime, "every flight lasts 2 to 6 seconds (8.4: 3 to 6, a high mark sooner)");
	Expect(inGun, "and the gun can be laid on every one of them");
	const ArtyShot nearShot = ArtySolve(from, Make(2100, 0, 0), g, 2000, 10000, a.gunMax), farShot = ArtySolve(from, Make(9900, 0, 0), g, 2000, 10000, a.gunMax);
	Expect(nearShot.pitch > farShot.pitch + 10 && nearShot.time < farShot.time, "near it lobs high and soon, far it sends long and flatter");
	Expect(Near(farShot.time, ARTY_T_FAR, 0.05f), "at the greatest range the flight is 6 seconds");
	Expect(ArtySolve(from, Make(1999, 0, 0), g, 2000, 10000, a.gunMax).why == ARTY_NEAR, "nearer than st_arty_min: too close");
	Expect(ArtySolve(from, Make(10001, 0, 0), g, 2000, 10000, a.gunMax).why == ARTY_FAR, "farther than st_arty_max: out of range");
	Expect(ArtySolve(from, Make(2100, 0, 9000), g, 2000, 10000, a.gunMax).why == ARTY_STEEP, "a mark far above the gun's highest arc: none reaches it");
	Expect(fabsf(ArtySolve(from, Make(3045, 0, 0), g, 2000, 10000, a.gunMax, false).pitch - ArtySolve(from, Make(3000, 0, 0), g, 2000, 10000, a.gunMax).pitch) < 0.5f,
		"a mark the spread moved is shot on the arc the gun is laid on");
	Expect(ArtySolve(from, Make(1990, 0, 0), g, 2000, 10000, a.gunMax, false).why == ARTY_OK, "a mark the spread put just inside the least range: still shot");
	const ArtyShot steep = ArtySolve(from, Make(2100, 0, 900), g, 2000, 10000, 45);
	Expect(steep.why == ARTY_OK && steep.pitch <= 45.01f && Len(Sub(ArtyAt(from, steep.vel, g, steep.time), Make(2100, 0, 900))) < 0.5f,
		"too steep for a gun that rises 45: flattened to 45, and still on the mark");
	Expect(Near(ArtySolve(from, Make(0, 5000, 0), g, 2000, 10000, a.gunMax).yaw, 90, 0.01f), "its way: the mark's bearing");
	// the spread
	bool within = true;
	for (int i = 0; i < 50; i++)
	{
		const V3 p = ArtySpread(Make(1000, 1000, 50), 5000, 10000, 150, (i % 7) / 6.0f, (i % 11) / 10.0f);
		within = within && Dist2(p, Make(1000, 1000, 50)) <= 75.01f && Near(p.z, 50, 0.001f);
	}
	Expect(within, "at half the greatest range a shell lands within half the spread of its mark");
	Expect(Len(Sub(ArtySpread(Make(5, 6, 7), 0, 10000, 150, 1, 1), Make(5, 6, 7))) < 0.001f, "at no range, on the mark");
	// the gun over the cab
	Expect(Near(GunFloor(a, 0), 2.5f, 0.001f) && Near(GunFloor(a, 25), 2.5f, 0.001f) && Near(GunFloor(a, 30), -5, 0.001f) && Near(GunFloor(a, 180), -5, 0.001f),
		"the artillery's gun keeps 2.5 up within 26 degrees of ahead, -5 elsewhere");
	Expect(Near(GunFloor(TypeOf(TYPE_TANK), 0), -10, 0.001f), "the tank's has no floor but its limit");
	Turret tu;
	tu.yaw = 60;
	tu.pitch = -5;
	TurretStepOf(a, tu, 0, -5, 0.1f);
	Expect(Near(tu.yaw, 57.6f, 0.01f) && Near(tu.pitch, -5, 0.01f), "low, far from the cab, it turns at its rate (24 a second)");
	tu.yaw = 27;
	tu.pitch = -5;
	const float turned = TurretStepOf(a, tu, 0, -5, 0.1f);
	Expect(turned == 0 && Near(tu.yaw, 27, 0.001f) && tu.pitch > -5, "at the cab's edge it first raises the gun and holds its yaw");
	for (int i = 0; i < 200; i++)
		TurretStepOf(a, tu, 0, -5, 0.05f);
	Expect(Near(tu.yaw, 0, 0.01f) && Near(tu.pitch, 2.5f, 0.01f), "then it comes round over the cab at 2.5, never lower");
	Turret tank;
	TurretStepOf(TypeOf(TYPE_TANK), tank, 90, -10, 0.1f);
	Expect(Near(tank.yaw, 5.5f, 0.01f) && Near(tank.pitch, -3, 0.01f), "the tank's turret steps as before");
	// the deploy
	Expect(Near(DeployShare(10, 10, 6), 0, 0.001f) && Near(DeployShare(13, 10, 6), 0.5f, 0.001f) && Near(DeployShare(20, 10, 6), 1, 0.001f) &&
			   Near(DeployShare(5, 5, 0), 1, 0.001f),
		"the deploy's progress over its time, done at once with no time");
	Expect(a.seqDeploy >= 0 && a.seqUndeploy >= 0 && a.seqDeployed >= 0 && a.deploySeqTime > 0 && Near(a.deployTime, 6, 0.001f), "its legs' sequences, 6 seconds (st_arty_deploy)");
	// the recoil by the elevation: the breech's lowest corner (26 behind and 9 under the trunnions) stays over the floor (z 83, the
	// trunnions at 110) at the top of each band, with the recoil each band's sequence has (arty.mjs: 36, 18, 6, 2.5)
	Expect(FireSeqFor(a, 0) == a.seqFire && FireSeqFor(a, 13.9f) == a.seqFire && FireSeqFor(a, 14) == 6 && FireSeqFor(a, 21.9f) == 6 &&
			   FireSeqFor(a, 22) == 7 && FireSeqFor(a, 32) == 8 && FireSeqFor(a, 70) == 8,
		"the artillery fires the sequence of its elevation's band");
	Expect(FireSeqFor(TypeOf(TYPE_TANK), 20) == TypeOf(TYPE_TANK).seqFire, "every other type its own");
	const float tops[4] = {a.fireMidAt, a.fireHighAt, a.fireTopAt, a.gunMax}, recoils[4] = {36, 18, 6, 2.5f};
	bool clear = true;
	for (int i = 0; i < 4; i++)
	{
		const float e = tops[i] * RAD, low = 110 - (26 + recoils[i]) * sinf(e) - 9 * cosf(e);
		clear = clear && (i == 3 ? low > 79 : low >= 83);
	}
	Expect(clear, "at each band's top the breech is over the floor (at 70 within the floor's 4 of plate, behind the cheeks)");
}

// Heat, ammunition, stalls and weapon groups (8.9.2, 8.9.4 to 8.9.6).
static void TestHeatAmmo()
{
	// the loads and heats by kind (8.9.4), and every type's heat out (8.9.1)
	const Type& tank = TypeOf(TYPE_TANK);
	Expect(tank.weapons[0].ammo == 30 && Near(tank.weapons[0].heat, 18, 0.001f) && tank.weapons[1].ammo == 300 && Near(tank.weapons[1].heat, 0.4f, 0.001f),
		"the cannon: 30 shells, 18 heat a shot; an MG: 300 rounds, 0.4 a round");
	Expect(TypeOf(TYPE_ARTY).weapons[0].ammo == 20 && Near(TypeOf(TYPE_ARTY).weapons[0].heat, 20, 0.001f), "the artillery gun: 20 shells, 20 a shot");
	Expect(Near(TypeOf(TYPE_BUGGY).heatOut, 15, 0.001f) && Near(TypeOf(TYPE_ARTY).heatOut, 10, 0.001f) && Near(tank.heatOut, 12, 0.001f) &&
			   Near(TypeOf(TYPE_APC).heatOut, 12, 0.001f),
		"heat out: the buggy 15, the APC and the tank 12, the artillery 10 (8.9.1)");
	// the sums of 8.9.4 and 8.9.5
	Expect(SecondsToOverheat(0.4f * 9, 12) < 0, "an MG alone never overheats (3.6 a second against 12 out)");
	Expect(Near(SecondsToOverheat(20, 10), 10, 0.001f), "20 a second against 10 out: 10 seconds from cold");
	// a shot's heat, the overheat, its end
	Heat h;
	bool over = false;
	int shots = 0;
	while (!over && shots < 20)
	{
		over = HeatShot(h, 18, 100, 4);
		shots++;
	}
	Expect(over && shots == 6 && h.over && Near(h.heat, HEAT_MAX, 0.001f) && Near(h.until, 104, 0.001f), "the sixth cannon shot from cold overheats it for 4 seconds");
	Expect(!HeatShot(h, 18, 101, 4), "overheated it takes no more shots");
	Expect(HeatTick(h, 12, 0, 103, 0.02f, 4) == 0 && h.over && Near(h.heat, HEAT_MAX, 0.001f), "it waits out its time, not cooling");
	Expect(HeatTick(h, 12, 0, 104, 0.02f, 4) == -1 && !h.over && Near(h.heat, HEAT_RESTART, 0.001f), "then restarts with 40 heat (8.9.5)");
	HeatTick(h, 12, 0, 105, 1.0f, 4);
	Expect(Near(h.heat, 28, 0.001f), "and sheds its heat out a second");
	for (int i = 0; i < 10; i++)
		HeatTick(h, 12, 0, 106.0f + i, 1.0f, 4);
	Expect(Near(h.heat, 0, 0.001f), "down to nothing, never below");
	Heat hot;
	hot.heat = 99;
	Expect(HeatTick(hot, 1, 4, 200, 1.0f, 4) == 1 && hot.over && Near(hot.until, 204, 0.001f), "full throttle past what it sheds overheats it too");
	Heat cool;
	cool.heat = 50;
	Expect(HeatTick(cool, 12, 2, 0, 1.0f, 4) == 0 && Near(cool.heat, 40, 0.001f), "the throttle's 2 against 12 out: it still cools");
	// a rearm
	Expect(Rearm(0, 300, 0.1f) == 30 && Rearm(290, 300, 0.1f) == 300 && Rearm(300, 300, 0.5f) == 300 && Rearm(5, 20, 0.001f) == 6 && Rearm(3, 30, 0) == 3,
		"a rearm: its share of a full load, at least a round, never past the full");
	// stalls
	Expect(Near(StallChance(FACE_REAR, 10, 0.9f, 0.05f, 0.15f), 0.05f, 1e-5f), "through the rear into the hull: the engine's chance (5%)");
	Expect(StallChance(FACE_FRONT, 10, 0.9f, 0.05f, 0.15f) == 0, "through the front, a sound vehicle: none");
	Expect(Near(StallChance(FACE_FRONT, 10, 0.2f, 0.05f, 0.15f), 0.15f, 1e-5f), "badly damaged (under a third): the damaged chance, whichever facing");
	Expect(StallChance(FACE_REAR, 0, 0.2f, 0.05f, 0.15f) == 0, "a hit the armour took whole: none");
	Expect(Near(StallChance(FACE_REAR, 10, 0.2f, 0.2f, 0.15f), 0.2f, 1e-5f), "the greater of the two");
	Expect(Near(RestartChance(0.5f, 1), 0.75f, 1e-5f) && Near(RestartChance(0.5f, 0), 0.25f, 1e-5f) && RestartChance(0.01f, 0) >= 0.1f && RestartChance(1, 1) <= 0.95f,
		"a restart: likelier on a sound hull, never sure, never hopeless");
	// weapon groups
	bool f0, f1;
	GroupFire(GROUP_FIRST, true, false, f0, f1);
	Expect(f0 && !f1, "group 1: attack fires the first");
	GroupFire(GROUP_FIRST, false, true, f0, f1);
	Expect(!f0 && f1, "and attack2 the second");
	GroupFire(GROUP_SECOND, true, false, f0, f1);
	Expect(!f0 && f1, "group 2: attack fires the second");
	GroupFire(GROUP_SECOND, false, true, f0, f1);
	Expect(f0 && !f1, "and attack2 the first");
	GroupFire(GROUP_BOTH, true, false, f0, f1);
	Expect(f0 && f1, "both: attack fires both");
	GroupFire(GROUP_BOTH, false, true, f0, f1);
	Expect(!f0 && f1, "and attack2 the second alone");
	GroupFire(0, true, true, f0, f1);
	Expect(f0 && f1, "no mode set is group 1's");
	Expect(NextGroup(GROUP_FIRST, true) == GROUP_SECOND && NextGroup(GROUP_SECOND, true) == GROUP_BOTH && NextGroup(GROUP_BOTH, true) == GROUP_FIRST &&
			   NextGroup(0, true) == GROUP_FIRST && NextGroup(GROUP_SECOND, false) == GROUP_FIRST,
		"F: 1, 2, both, round; one weapon: group 1 alone");
	// a stalled engine drives nothing, it rolls on
	Input go;
	go.push = 1;
	Motion m;
	m.speed = 200;
	for (int i = 0; i < 25; i++)
		Step(tank, 465, m, go, 0, true, true, 0.02f);
	Expect(m.speed < 200 && m.speed > 0, "stalled, W pushes nothing: it rolls on and slows");
}

// The command truck's command seat (STRATEGY.txt 15.7): the commander in his top-down view sits in it, closed; it is taken by name alone.
static void TestCommandSeat()
{
	const Type& k = TypeOf(TYPE_TRUCK);
	const int hq = k.nSeats - 1;
	Expect(k.nSeats == 5 && k.seats[hq].role == ROLE_HQ && !k.seats[hq].open && KeySeats(k) == 4, "the truck: four seats by key, the closed command seat last");
	Expect(KeySeats(TypeOf(TYPE_TANK)) == TypeOf(TYPE_TANK).nSeats && KeySeats(TypeOf(TYPE_APC)) == 8, "every other type: all its seats by key");
	Expect(NearestFreeSeat(k, 0b01111, k.seats[hq].sit) == -1, "the use key never takes it, even standing on it with the rest full");
	Expect(NearestFreeSeat(k, 0, k.seats[hq].sit) != hq, "nor when every seat is free");
	Expect(!CanSwitch(k, 0, 0, hq) && !CanSwitch(k, 0, hq, 1), "no seat key goes into it or out of it");
	int w[2];
	SeatWeapons(k, 0b10000, hq, w);
	Expect(w[0] < 0 && w[1] < 0, "it fires nothing");
	Expect(TurretSeat(k, 0b10000) == -1 && TurretSeat(k, 0b10010) == 1, "the gunner still lays the ring with the commander inside");
	V3 spots[MAX_EXIT_SPOTS];
	Expect(ExitSpots(k, hq, 20, spots) >= 6 && fabsf(spots[0].y) > k.width / 2, "he leaves beside the truck, at a door");
}

static void TestHud()
{
	Expect(Readiness(10, 9, 3) == 255 && Readiness(10, 10, 3) == 255, "ready: 255");
	Expect(Readiness(10, 13, 3) == 0, "just fired: 0");
	Expect(Readiness(10, 11.5f, 3) == 127, "half way: 127");
	Expect(Readiness(10, 11, 0) == 255, "no interval: ready");
}

// The turret's controller byte (h9_controller_calc.h, the server's SetController and the client's crew controllers): a -180..180
// full-circle controller keeps an angle to the right where it is; the SDK clamped every one of them to 180, a turret drawn pointing back.
static void TestController()
{
	const int ZR_LOOP = 0x0020 | 0x8000, YR = 0x0010;
	auto decode = [](float setting, float start) { return setting * (360.0f / 256.0f) + start; }; // StudioCalcBoneAdj's RLOOP
	const float yaws[] = {-179, -120, -30, -1, 0, 1, 30, 120, 179};
	for (float yaw : yaws)
	{
		const float back = decode((float)(int)h9ctl::Setting(yaw, -180, 180, ZR_LOOP), -180);
		Expect(fabsf(back - yaw) < 3.0f, "a -180..180 turret's angle comes back from its byte (left and right)");
	}
	Expect((int)h9ctl::Setting(-30, -180, 180, ZR_LOOP) == 106, "30 degrees right is byte 106, not the SDK's 255 (pointing back)");
	Expect((int)h9ctl::Setting(330, -180, 180, ZR_LOOP) == 106, "330 is 30 right");
	Expect((int)h9ctl::Setting(190, -180, 180, ZR_LOOP) == 7, "190 is 170 right");
	// the SDK's own case, 0..360, unchanged
	Expect((int)h9ctl::Setting(-30, 0, 360, ZR_LOOP) == (int)(255 * 330 / 360.0f), "a 0..360 controller wraps as the SDK did");
	Expect((int)h9ctl::Setting(400, 0, 360, ZR_LOOP) == (int)(255 * 40 / 360.0f), "and past 360");
	// the gun, written backwards (5..-70): +60 up is byte 221, as before
	Expect((int)h9ctl::Setting(60, 5, -70, YR) == 221, "the artillery's elevation +60");
	Expect((int)h9ctl::Setting(-5, 5, -70, YR) == 0 && (int)h9ctl::Setting(70, 5, -70, YR) == 255, "its ends");
}

// Getting out (mp.dll change 145): the owner got stuck in the vehicle getting out. The clearance trace left the vehicle out, and its
// box square to the map (FitBox) holds the turned hull: at a slant the type's own side spot lies inside that box. The trace now meets
// the vehicle, and past the type's spots a ring is tried, whose third circle is outside the box at any yaw.
static void TestExit()
{
	int insideAtSlant = 0, ringInHull = 0, ringOutsideBox = 0, cases = 0;
	for (int type = TYPE_NONE + 1; type < TYPE_COUNT; type++)
	{
		const Type& t = TypeOf(type);
		for (int yaw = 0; yaw < 360; yaw += 15)
		{
			const float c = cosf(yaw * RAD), s = sinf(yaw * RAD);
			const float hx = fabsf(c) * t.length / 2 + fabsf(s) * t.width / 2, hy = fabsf(s) * t.length / 2 + fabsf(c) * t.width / 2;
			for (int seat = 0; seat < t.nSeats; seat++)
			{
				V3 spots[MAX_EXIT_SPOTS];
				const int n = ExitSpots(t, seat, 20.0f, spots);
				for (int i = 0; i < n; i++)
				{
					if (spots[i].z > 1)
						continue;
					const float x = spots[i].x * c - spots[i].y * s, y = spots[i].x * s + spots[i].y * c;
					if (fabsf(x) < hx + 16 && fabsf(y) < hy + 16 && yaw % 90 != 0)
						insideAtSlant++;
				}
				bool outside = true;
				for (int k = 0; k < 12; k++)
				{
					const V3 r0 = ExitRingSpot(t, seat, 0, k), r2 = ExitRingSpot(t, seat, 2, k);
					if (fabsf(r0.x) < t.length / 2 + 16 && fabsf(r0.y) < t.width / 2 + 16)
						ringInHull++;
					const float x = r2.x * c - r2.y * s, y = r2.x * s + r2.y * c;
					if (fabsf(x) < hx + 16 && fabsf(y) < hy + 16)
						outside = false;
				}
				ringOutsideBox += outside ? 1 : 0;
				cases++;
			}
		}
	}
	char what[200];
	snprintf(what, sizeof(what), "at a slant the type's own exit spots lie inside the box square to the map (%d of them): the clearance trace must meet the vehicle", insideAtSlant);
	Expect(insideAtSlant > 0, what);
	snprintf(what, sizeof(what), "the ring's first circle is never in the hull (%d in)", ringInHull);
	Expect(ringInHull == 0, what);
	snprintf(what, sizeof(what), "the ring's third circle is outside the box square to the map, every type, seat and yaw (%d of %d)", ringOutsideBox, cases);
	Expect(ringOutsideBox == cases, what);
}

// A design's weapons in a type's slots (st_factory.inc's designs: STRATEGY.txt 8.9.4).
static void TestMounts()
{
	Type t;
	// the stock tank's design: the cannon and the MG where the type has them, its own pintle MG
	const int stock[MOUNT_SLOTS] = {WP_CANNON, WP_MG, MOUNT_OWN};
	const Type& tank = TypeOf(TYPE_TANK);
	Expect(MountWeapons(t, TYPE_TANK, stock) && t.nWeapons == tank.nWeapons, "the stock design has the type's three guns");
	for (int i = 0; i < t.nWeapons; i++)
		Expect(t.weapons[i].kind == tank.weapons[i].kind && t.weapons[i].on == tank.weapons[i].on && t.weapons[i].damage == tank.weapons[i].damage && t.weapons[i].ammo == tank.weapons[i].ammo,
			"a stock gun is the type's own");
	Expect(t.seats[2].weapon == 2, "the pintle MG is its seat's");
	// the missile launcher alone: one gun, guided, no seat's gun left over
	const int one[MOUNT_SLOTS] = {WP_MISSILE, WP_NONE, WP_NONE};
	Expect(MountWeapons(t, TYPE_TANK, one) && t.nWeapons == 1 && t.weapons[0].guided && t.weapons[0].salvo == 1 && t.seats[2].weapon == -1, "a tank with a missile launcher alone");
	const int pod[MOUNT_SLOTS] = {WP_MG, WP_ROCKETS, WP_NONE};
	Expect(MountWeapons(t, TYPE_APC, pod) && t.nWeapons == 2 && t.weapons[1].salvo == 4 && t.weapons[1].ammo % 4 == 0, "an APC's rocket pod fires four at a time");
	const int none[MOUNT_SLOTS] = {WP_NONE, WP_NONE, WP_NONE};
	Expect(MountWeapons(t, TYPE_BUGGY, none) && t.nWeapons == 0, "a buggy with no gun");
	const int arty[MOUNT_SLOTS] = {WP_ARTY, WP_MG, WP_NONE};
	Expect(MountWeapons(t, TYPE_ARTY, arty) && t.nWeapons == 2 && t.weapons[0].kind == WPN_ARTY && t.seats[0].weapon == 1, "the artillery's howitzer and its driver's MG");
	for (int wp = WP_MG; wp < WP_COUNT; wp++)
	{
		const Weapon w = DesignWeapon(wp, ON_GUN, Make(0, 0, 0));
		Expect(w.ammo > 0 && w.interval > 0 && w.heat >= 0 && w.salvo >= 1, "every design weapon has ammunition, a rate and a heat");
	}
}

// The armour's kinds and the decoys (8.9.11).
static void Near(float a, float b, float within, const char* what) { Expect(fabsf(a - b) <= within, what); }
static void TestPlatingDecoys()
{
	const int plates[3] = {2, 1, 1};
	Health h;
	bool burst = false;
	HealthInit(h, 1000, plates, PlatePoints(PLATE_REACTIVE, 150));
	Plating p = {};
	p.kind = PLATE_REACTIVE;
	Expect(h.armour[FACE_FRONT] == 300 && PlatePoints(PLATE_CAGE, 150) == 75, "a reactive plate has a steel one's points, a cage half");
	Near(RocketLeft(p, h, FACE_FRONT, 400, burst), 160, 0.01f, "a reactive facing takes 60% off the first rocket");
	Expect(burst, "its charge bursts");
	Near(RocketLeft(p, h, FACE_FRONT, 400, burst), 400, 0.01f, "the second rocket does all of it");
	Expect(!burst, "no second burst");
	RocketLeft(p, h, FACE_LEFT, 400, burst);
	Expect(burst, "every facing has its own charge");
	h.armour[FACE_FRONT] = 10;
	PlatingMend(p, h);
	Expect(p.spent[FACE_FRONT] && !p.spent[FACE_LEFT], "a charge comes back only with the facing's armour whole");
	h.armour[FACE_FRONT] = 300;
	PlatingMend(p, h);
	Expect(!p.spent[FACE_FRONT], "repaired whole, it is armed again");
	h.armour[FACE_REAR] = 0;
	Near(RocketLeft(p, h, FACE_REAR, 400, burst), 400, 0.01f, "no plates left, no help");
	Plating c = {};
	c.kind = PLATE_CAGE;
	for (int i = 0; i < 3; i++)
		Near(RocketLeft(c, h, FACE_FRONT, 100, burst), 60, 0.01f, "a cage takes 40% off every rocket");
	Expect(ReactiveHarm(0) == REACTIVE_HURT && ReactiveHarm(REACTIVE_REACH) == 0, "the burst hurts men near it alone");
	Expect(HitFacing(Make(10, 3, -60), true) == FACE_REAR && HitFacing(Make(150, 0, -60), true) == FACE_FRONT, "a mine under the belly meets the rear plates");
	// an anti-air missile: it meets a helicopter flying across, a hard turn right after gets away
	V3 at = Make(0, 0, 0), vel = Make(0, 0, SEEK_SPEED), heli = Make(3000, 0, 1500);
	const V3 fly = Make(0, 1200, 0);
	float nearest = 1e9f;
	for (float clock = 0; clock < 8; clock += 0.02f)
	{
		const V3 to = Make(heli.x - at.x, heli.y - at.y, heli.z - at.z);
		nearest = fminf(nearest, sqrtf(to.x * to.x + to.y * to.y + to.z * to.z));
		vel = SeekTurn(vel, to, fly, 0.02f);
		at = Make(at.x + vel.x * 0.02f, at.y + vel.y * 0.02f, at.z + vel.z * 0.02f);
		heli.y += fly.y * 0.02f;
	}
	Expect(nearest < SEEK_FUSE, "a missile meets a helicopter that flies straight on");
	Near(sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z), SEEK_SPEED, 5, "it keeps its speed");
	// flares half a second after the launch: in time from 1700 units, flying or hovering, too late from 700
	for (int k = 0; k < 6; k++)
	{
		const bool far_ = k % 2 == 0;
		const V3 own = Make(0, k < 2 ? 0.0f : k < 4 ? 500.0f : 1000.0f, 0);
		V3 m = Make(0, 0, 0), h = far_ ? Make(1600, 0, 550) : Make(600, 0, 360), mv = SeekTurn(Make(SEEK_SPEED, 0, 0), h, own, 1), flare = {};
		float past = 1e9f, burst = -1, drawn = -1;
		for (float clock = 0; clock < 4 && burst < 0; clock += 0.02f)
		{
			const V3 mid = Make(h.x, h.y, h.z + 62), to = drawn < 0 ? Sub(mid, m) : Sub(FlareAt(flare, clock - drawn), m);
			past = fminf(past, sqrtf(Dot(Sub(mid, m), Sub(mid, m))));
			if (sqrtf(Dot(to, to)) < SEEK_FUSE + SEEK_SPEED * 0.01f)
				burst = sqrtf(Dot(Sub(mid, m), Sub(mid, m)));
			else if (drawn < 0 && clock >= 0.5f && SeekDecoyed(sqrtf(Dot(to, to))))
				drawn = clock, flare = h;
			else
				mv = SeekTurn(mv, to, drawn < 0 ? own : Make(0, 0, -FLARE_FALL), 0.02f);
			m = Add(m, Mul(mv, 0.02f)), h = Add(h, Mul(own, 0.02f));
		}
		Expect(far_ ? past > 200 : burst >= 0 && burst < SEEK_FUSE + 20, far_ ? "flares in time draw it off" : "flares too late do not");
	}
	// the gunship: four crew guns and two seats more; a design's three slots are its pods, its nose and the pair of doors
	const Type& gs = TypeOf(TYPE_GUNSHIP);
	Expect(TypeByName("gunship") == TYPE_GUNSHIP && TypeByName("-") == TYPE_NONE && TypeByClassname("h9_veh_gunship") == TYPE_GUNSHIP && !HasRow(TYPE_WALKER), "the gunship's row");
	Expect(gs.nSeats == 6 && gs.weapons[0].salvo == 8 && gs.seats[4].weapon < 0 && gs.seats[5].weapon < 0, "a gunship's seats");
	Type own;
	const int fit[MOUNT_SLOTS] = {WP_ROCKETS, WP_HMG, WP_MG}, bare[MOUNT_SLOTS] = {WP_MISSILE, WP_NONE, WP_NONE};
	Expect(MountWeapons(own, TYPE_GUNSHIP, fit) && own.nWeapons == 4 && own.weapons[0].salvo == 8 && own.seats[2].weapon == 2 && own.seats[3].weapon == 3 &&
		own.weapons[2].muzzle.y == -own.weapons[3].muzzle.y, "its design's guns: the doors' are a pair");
	Expect(MountWeapons(own, TYPE_GUNSHIP, bare) && own.nWeapons == 1 && own.seats[0].weapon == 0 && own.weapons[0].guided && own.seats[1].weapon < 0 && own.seats[3].weapon < 0,
		"empty slots have no gun");
	Decoys d;
	DecoysInit(d, 2, 0);
	Expect(DecoyUse(d, 1) && DecoyUse(d, 2) && !DecoyUse(d, 3), "two charges");
	DecoyTick(d, 1000);
	Expect(d.have == 0, "smoke comes back at the depot alone");
	for (int k = 0; k < 4; k++)
		Expect(DecoyRearm(d, 0.1f), "the pad's tenths add up");
	Expect(d.have == 0, "not yet a charge");
	DecoyRearm(d, 0.1f);
	Expect(d.have == 1, "five tenths: one of the two");
	DecoyRearm(d, 1);
	Expect(d.have == 2 && !DecoyRearm(d, 1), "full");
	DecoyUse(d, 1), DecoyUse(d, 2);
	DecoysInit(d, 2, 20);
	DecoyUse(d, 0), DecoyUse(d, 5);
	DecoyTick(d, 19);
	Expect(d.have == 0, "a flare is not back early");
	DecoyTick(d, 20);
	Expect(d.have == 1, "a flare after 20 seconds");
	DecoyTick(d, 40);
	Expect(d.have == 2 && d.next < 0, "then the other");
	// an AI's use of them (st_ai_smoke)
	Expect(AiFlareOnLock(0.9f, d) && !AiFlareOnLock(0.5f, d), "a flare on a lock that is nearly on");
	DecoyUse(d, 41);
	Expect(!AiFlareOnLock(1, d), "the last one waits for the missile");
	Decoys one;
	DecoysInit(one, 1, 20);
	Expect(!AiFlareOnLock(1, one), "who has one alone keeps it");
	AiHurt hurt = {0, -100};
	AiHurtAdd(hurt, 10, 0.1f);
	Expect(!AiSmokes(hurt, 10, 1, true, 1), "a small hit");
	AiHurtAdd(hurt, 12, 0.1f);
	Expect(AiSmokes(hurt, 12, 1, true, 1) && AiSmokes(hurt, 14, 1, true, 0.5f), "two of them within three seconds, and it drives away from them");
	Expect(!AiSmokes(hurt, 12, 1, true, -1) && !AiSmokes(hurt, 12, 1, true, 0), "not while it attacks what shoots at it");
	Expect(AiSmokes(hurt, 12, 0.35f, true, 0) && !AiSmokes(hurt, 12, 0.35f, false, 1), "badly hurt: whichever way it goes, not while it stands");
	Expect(!AiSmokes(hurt, 16, 1, true, 1), "that is long ago");
	AiHurtAdd(hurt, 20, 0.1f);
	Expect(!AiSmokes(hurt, 20, 1, true, 1), "a new count after a pause");
}

// The shell's way from the gun's pivot (somebody pressed against the hull is in it): straight behind the muzzle at every lay
static void TestBore()
{
	for (int type = TYPE_TANK; type < TYPE_COUNT; type++) // each row
	{
		const Type& t = TypeOf(type);
		for (int i = 0; i < MAX_VEH_WEAPONS; i++)
			for (int lay = 0; lay < 24 && t.weapons[i].kind != WPN_NONE && t.weapons[i].on == ON_GUN; lay++)
			{
				const float yaw = lay * 15.0f, pitch = -6.0f + lay;
				const V3 back = Bore(t, t.weapons[i], yaw, pitch), muzzle = Mounted(t, ON_GUN, t.weapons[i].muzzle, yaw, pitch);
				const V3 way = Sub(muzzle, back), dir = GunDir(yaw, pitch);
				const float along = way.x * dir.x + way.y * dir.y + way.z * dir.z, all = sqrtf(way.x * way.x + way.y * way.y + way.z * way.z);
				Expect(along > 0.99f * all, "the barrel runs along the gun");
				Expect(t.weapons[i].kind != WPN_CANNON || type != TYPE_TANK || all > 100, "and the tank's is long");
			}
	}
}

// What a round can strike of an open seat's rider (ExposedOf, RiderHit): the part over the hatch's rim, past the shield, through the door.
static bool Struck(int type, int seat, V3 from, V3 to, float yaw = 0, bool* head = nullptr, float* share = nullptr)
{
	const Exposed* x = ExposedOf(type, seat);
	float s = -1;
	bool h = false;
	const bool hit = x != nullptr && RiderHit(TypeOf(type), *x, yaw, from, to, s, h);
	if (head)
		*head = h;
	if (share)
		*share = s;
	return hit && s >= 0 && s <= 1;
}
static void TestFireSize()
{
	Expect(HeavyCannon(TypeOf(TYPE_TANK).weapons[0]) && !HeavyCannon(TypeOf(TYPE_TANK).weapons[1]) && !HeavyCannon(TypeOf(TYPE_ARTY).weapons[0]), "the tank's cannon loads by h9_veh_tank_reload");
	Expect(!HeavyCannon(TypeOf(TYPE_GUNSHIP).weapons[0]), "rockets do not");
	Expect(FireSize(TypeOf(TYPE_TANK).weapons[0]) == 3 && FireSize(TypeOf(TYPE_APC).weapons[0]) == 0 && FireSize(TypeOf(TYPE_ARTY).weapons[0]) == 4 && FireSize(TypeOf(TYPE_GUNSHIP).weapons[0]) == 2, "each gun's flash");
}
// The seats' own guns that turn in the model
static void TestSwivels()
{
	const Type& tank = TypeOf(TYPE_TANK);
	const Swivel* const c = SwivelOf(TYPE_TANK, 2);
	const Type& ship = TypeOf(TYPE_GUNSHIP);
	const Swivel* const left = SwivelOf(TYPE_GUNSHIP, 2);
	const Swivel* const right = SwivelOf(TYPE_GUNSHIP, 3);
	const Swivel* const chin = SwivelOf(TYPE_GUNSHIP, 1);
	Expect(left && right && chin && SwivelOf(TYPE_GUNSHIP, 0) == nullptr && SwivelOf(TYPE_BUGGY, 1) == nullptr, "which seats have one");
	auto near = [](V3 a, V3 b) { return Len(Sub(a, b)) < 0.05f; };
	Turret rest, a;
	{
		Turret w, r;
		w.yaw = -47, w.pitch = -21;
		unsigned char two[2];
		SwivelWrite(*chin, w, two);
		r = SwivelRead(*chin, two[0], two[1]);
		Expect(fabsf(r.yaw - w.yaw) < 0.5f && fabsf(r.pitch - w.pitch) < 0.2f, "the gun under the nose goes to the clients in two bytes");
	}
	Expect(near(SwivelAt(ship, *left, ship.weapons[2].muzzle, rest, 0), ship.weapons[2].muzzle) && near(SwivelDir(*left, rest, 0), Make(0, 1, 0)), "at rest the left door's gun points out");
	a.yaw = 30;
	Expect(near(SwivelDir(*left, a, 0), GunDir(120, 0)) && SwivelAt(ship, *left, ship.weapons[2].muzzle, a, 0).x < 0, "turned to its left it points back");
	a.pitch = -45;
	Expect(SwivelAt(ship, *left, ship.weapons[2].muzzle, a, 0).z < 30 && SwivelAt(ship, *right, ship.weapons[3].muzzle, a, 0).z < 30, "down is down on both sides");
	Expect(SwivelWant(*left, ship.seats[2], GunDir(-90, 0), 0).yaw == -left->yawMost || SwivelWant(*left, ship.seats[2], GunDir(-90, 0), 0).yaw == left->yawMost, "a door's gun stops at its frame");
	Expect(SwivelWant(*right, ship.seats[3], GunDir(-90, 5), 0).yaw == 0 && fabsf(SwivelWant(*right, ship.seats[3], GunDir(-90, 5), 0).pitch - 5) < 0.01f, "the right one's rest");
	Turret b;
	b.yaw = -left->yawMost;
	Turret w;
	w.yaw = left->yawMost;
	SwivelStep(*left, b, w, 0.05f);
	Expect(b.yaw > -left->yawMost && b.yaw < 0, "it swings back through its door, not through the cabin");
	for (float yaw = -60; yaw <= 60; yaw += 20)
		Expect(fabsf(SwivelRead(*left, (int)((yaw + 65) / 130 * 255 + 0.5f), 0).yaw - yaw) < 0.3f, "its controller's byte is its yaw");
	if (!c)
		return;
	// the tank commander's: whatever the turret does, it stays where he looks
	for (float turret = -180; turret < 180; turret += 45)
	{
		const Turret t = SwivelWant(*c, tank.seats[2], GunDir(70, 12), turret);
		Expect(near(SwivelDir(*c, t, turret), GunDir(70, 12)), "the turret does not swing his aim away");
		const V3 muzzle = SwivelAt(tank, *c, tank.weapons[2].muzzle, t, turret), eye = SwivelEye(tank, *c, turret, t);
		const V3 out = Sub(muzzle, eye);
		Expect(Dot(out, GunDir(70, 0)) > 40 && fabsf(Dot(out, GunDir(160, 0))) < 0.1f && near(Sub(out, Mul(GunDir(70, 12), Dot(out, GunDir(70, 12)))), Mul(GunDir(70, -78), 9.65f)), "his eye is behind the gun, in its line, over the barrel by the ring's height");
	}
	Expect(near(SwivelAt(tank, *c, tank.weapons[2].muzzle, rest, 0), tank.weapons[2].muzzle) && near(SwivelEye(tank, *c, 0, Turret()), tank.seats[2].eye), "at rest all is where the model has it");
	a = Turret();
	SwivelStep(*c, a, SwivelWant(*c, tank.seats[2], GunDir(170, 0), 0), 0.1f);
	Expect(fabsf(a.yaw - 30) < 0.01f, "it swings at a man's pace");
	a.yaw = 170, w.yaw = -170, w.pitch = 0;
	SwivelStep(*c, a, w, 0.02f);
	Expect(fabsf(a.yaw - 176) < 0.01f, "the short way round");
	Expect(SwivelWant(*c, tank.seats[2], GunDir(0, -40), 0).pitch == -25 && SwivelWant(*c, tank.seats[2], GunDir(0, 80), 0).pitch == 60, "25 down, 60 up");
	Expect(fabsf(SwivelRead(*c, 0, 75).pitch) < 0.5f && fabsf(SwivelRead(*c, 0, 255).pitch - 60) < 0.01f, "the pitch's byte");
	// his body goes round with it: struck where he stands when he aims behind
	const Exposed* x = ExposedOf(TYPE_TANK, 2);
	bool head = false;
	float share = 0;
	w = Turret(), w.yaw = 180;
	Expect(RiderHit(tank, *x, 0, Make(-58, 1000, 127), Make(-58, -1000, 127), share, head, &w) && head, "aiming behind, his head is on the ring's other side");
}
static void TestRiders()
{
	bool head = false;
	float share = 0;
	Expect(ExposedOf(TYPE_TANK, 0) == nullptr && ExposedOf(TYPE_TANK, 1) == nullptr && ExposedOf(TYPE_APC, 2) == nullptr, "nobody inside armour can be struck");
#if H9_HATCH_MODELS
	// the tank's commander: from the side, the front and high; not under the rim, not through the lid behind him
	Expect(Struck(TYPE_TANK, 2, Make(-52, 1000, 127), Make(-52, -1000, 127), 0, &head, &share) && head && share > 0.47f && share < 0.49f, "the tank commander's head from the side");
	Expect(Struck(TYPE_TANK, 2, Make(1000, 26, 112), Make(-1000, 26, 112), 0, &head) && !head, "his chest from ahead");
	Expect(!Struck(TYPE_TANK, 2, Make(1000, 26, 95), Make(-1000, 26, 95)), "a round under the cupola's rim meets the turret");
	Expect(!Struck(TYPE_TANK, 2, Make(-1000, 26, 110), Make(1000, 26, 110)), "one from behind meets the hatch's lid");
	Expect(Struck(TYPE_TANK, 2, Make(1000, 26, 110), Make(-1100, 26, 110), 0) && !Struck(TYPE_TANK, 2, Make(1000, 26, 110), Make(-1000, 26, 110), 180), "turned about, the lid is on the other side");
	Expect(!Struck(TYPE_TANK, 2, Make(-55, 1000, 114), Make(-55, 200, 114)), "one that ends before him does not");
	Expect(!Struck(TYPE_TANK, 2, Make(-28, 1000, 114), Make(-28, -1000, 114)), "nor one that goes by");
	Expect(!Struck(TYPE_TANK, 2, Make(-55, 90, 30), Make(-55, 26, 110)), "nor one from the ground beside the hull: the roof is between");
	Expect(Struck(TYPE_TANK, 2, Make(-55, 600, 64), Make(-55, 26, 118)), "a man standing some way off reaches his head");
	// the APC's gunner: his shield ahead, his sides open
	Expect(!Struck(TYPE_APC, 1, Make(1000, 0, 106), Make(-1000, 0, 106)) && Struck(TYPE_APC, 1, Make(1000, 0, 118), Make(-1000, 0, 118)), "the APC gunner's shield covers all but his head and shoulders");
	Expect(Struck(TYPE_APC, 1, Make(2, -800, 107), Make(2, 800, 107)), "from the side he can be struck");
	// the artillery's gunner: his head and shoulders over the roof, the lid behind him
	Expect(Struck(TYPE_ARTY, 1, Make(-57, 1000, 150), Make(-57, -1000, 150), 0, &head) && head && Struck(TYPE_ARTY, 1, Make(1000, 25, 138), Make(-1000, 25, 138)), "the artillery gunner's head and chest");
	Expect(!Struck(TYPE_ARTY, 1, Make(1000, 25, 118), Make(-1000, 25, 118)) && !Struck(TYPE_ARTY, 1, Make(-1000, 25, 138), Make(1000, 25, 138)), "not through the roof, nor through the lid");
	Expect(Struck(TYPE_HELI, 2, Make(20, 900, 72), Make(20, -900, 72)) && !Struck(TYPE_HELI, 2, Make(20, -900, 72), Make(20, 900, 72)), "the left door gunner is struck from the left alone");
	Expect(Struck(TYPE_HELI, 3, Make(20, -900, 60), Make(20, 900, 60)), "the right one from the right");
#else
	Expect(!ExposedOf(TYPE_TANK, 2) && !ExposedOf(TYPE_APC, 1) && !ExposedOf(TYPE_ARTY, 1) && !ExposedOf(TYPE_HELI, 2), "nobody can be shot where nobody is drawn");
#endif
	for (int type = 1; type <= TYPE_VTOL; type++)
		for (int s = 0; HasRow(type) && s < TypeOf(type).nSeats; s++)
			if (const Exposed* x = ExposedOf(type, s))
				Expect(RiderChest(*x).z > x->rim && RiderChest(*x).z < x->high.z, "a rider's chest is over his hatch's rim");
	// the truck's gunner turns with his ring
	Expect(!Struck(TYPE_TRUCK, 1, Make(1000, 0, 132), Make(-1000, 0, 132)) && Struck(TYPE_TRUCK, 1, Make(1000, -13, 132), Make(-1000, -13, 132), 90), "the truck gunner's shield is where his gun points");
	// the doors
	Expect(!Struck(TYPE_GUNSHIP, 2, Make(900, 10, 60), Make(-900, 10, 60)), "the gunship's door gunner: not through the nose");
	Expect(!ExposedOf(TYPE_VTOL, 0) && !ExposedOf(TYPE_VTOL, 1) && !TypeOf(TYPE_VTOL).seats[0].open && !TypeOf(TYPE_VTOL).seats[1].open, "the VTOL's two sit under a closed canopy: nobody to shoot at");
	Expect(Struck(TYPE_BUGGY, 0, Make(800, 16, 50), Make(-800, 16, 50)), "the buggy's driver from ahead");
	Expect(Struck(TYPE_BUGGY, 2, Make(800, -16, 50), Make(-800, -16, 50)) && !Struck(TYPE_BUGGY, 2, Make(800, 16, 50), Make(-800, 16, 50)), "and its passenger beside him");
	for (int type = 1; type <= TYPE_VTOL; type++)
		for (int s = 0; HasRow(type) && s < TypeOf(type).nSeats; s++)
			if (TypeOf(type).seats[s].open)
				Expect(ExposedOf(type, s) != nullptr, "every open seat has what shows of its rider");
}

// The tank's gunner sees over his own turret: its roof (st_tank.mdl: to x 33.6 ahead, z 95) does not stand before his crosshair at any angle the gun
// reaches, nor with the hull 15 degrees nose up or down.
static void TestGunnerSees()
{
	// a shell from a gun under an aircraft's nose goes along the sight, however it flies
	for (int yaw = 0; yaw < 360; yaw += 30)
		for (float down = 0; down <= 50; down += 10)
		{
			const V3 sight = GunDir((float)yaw, -down), own = Make(1100, 300, -80), v = Add(Mul(AlongSight(sight, own, 4500), 4500), own);
			Expect(Dot(v, sight) / sqrtf(Dot(v, v)) > 0.99999f && Dot(v, sight) > 3000, "a shell from a moving aircraft goes where its gunner looks");
		}
	// the Anti-Tank Gun's eye is before its sight's lens (export-weapons/strategy/buildings/atgun/shape.mjs: 12.1 ahead, 53.6 up, 2.3 round) however
	// the gun is laid, and over the shield's lower wings
	const TowerGun& at = *TowerGunOf(TOWER_AT);
	for (float p = at.down; p <= at.up; p += 1)
	{
		float ahead, left, up;
		TowerEye(at, p, ahead, left, up);
		const float s = sinf(p * RAD), c = cosf(p * RAD), x = 12.1f - at.pin[0], z = 53.6f - at.pin[1] - 2.3f;
		Expect(ahead > at.pin[0] + x * c - z * s + 2 && up > 51, "the Anti-Tank Gun's gunner looks from before its sight");
	}
	const Type& t = TypeOf(TYPE_TANK);
	for (int yaw = -180; yaw < 180; yaw += 30)
	{
		const V3 eye = TurnYaw(SeatEye(t, 1, (float)yaw, 0), t.turretPivot, (float)-yaw);
		for (float down = 0; down <= -t.gunMin + 15; down += 1)
			Expect(eye.z - Max(33.6f - eye.x, 0) * tanf(down * RAD) > 95 + 4, "the tank's gunner looks over the turret's roof"); // (4: the near plane)
	}
}

// The gun goes to the point under the crosshair, from the seat and from the camera behind, on level ground and on slopes: how far the gun's line
// passes from what he aims at, once the turret has turned there. aim_near: from here on out the gun reaches a standing man's middle.
struct AimRow
{
	int type, seat;
	bool turret;
};
static const AimRow s_aimRows[] = {{TYPE_BUGGY, 1, true}, {TYPE_TRUCK, 1, true}, {TYPE_APC, 1, true}, {TYPE_TANK, 1, true}, {TYPE_TANK, 2, false}, {TYPE_HELI, 2, false}, {TYPE_GUNSHIP, 1, false}};

static float AimMiss(const AimRow& r, V3 target, float tiltPitch, float tiltRoll, bool chase, float over, bool before, bool* past, float* ring = nullptr)
{
	Type t = TypeOf(r.type);
	if (before) // the limits as they were
		t.gunMin = t.gunMin < -10 && r.turret ? -10 : t.gunMin, t.cabArc = 0, t.seats[r.seat].pitchMin = r.type == TYPE_TANK ? -10 : t.seats[r.seat].pitchMin;
	const Swivel* w = r.turret ? nullptr : SwivelOf(r.type, r.seat);
	const V3 origin = Make(0, 0, 0);
	const Mat rot = Rotation(tiltPitch, 0, tiltRoll);
	Turret gun;
	float miss = 0;
	for (int i = 0; i < 160; i++)
	{
		V3 seat = Apply(rot, w ? SwivelEye(t, *w, 0, gun) : SeatEye(t, r.seat, gun.yaw, gun.pitch));
		const V3 middle = Apply(rot, ChaseMiddle(t));
		// he moves his view until the crosshair is on it
		float yaw = 0, pitch = 0;
		V3 eye = seat, look;
		for (int k = 0; k < 8; k++)
		{
			if (chase)
				eye = Add(middle, Mul(ViewUp(-pitch, yaw), over));
			DirAngles(Sub(target, eye), yaw, pitch);
			if (before)
				continue;
			const V3 way = ApplyInverse(rot, GunDir(yaw, pitch));
			const Turret lies = w ? SightOf(t, *w, gun, way, 0) : SightOf(t, r.seat, gun, way);
			seat = Apply(rot, w ? SwivelEye(t, *w, 0, lies) : SeatEye(t, r.seat, lies.yaw, lies.pitch));
			if (!chase)
				eye = seat;
			if (ring) // degrees between his look and the line through his eye and the ring's middle
			{
				const V3 axis = w ? SwivelDir(*w, lies, 0) : GunDir(lies.yaw, lies.pitch);
				*ring = acosf(Clamp(Dot(axis, way), -1, 1)) / RAD;
			}
		}
		look = GunDir(yaw, pitch);
		const V3 pivot = Apply(rot, w ? SwivelAt(t, *w, w->pivot, gun, 0) : TurnYaw(t.gunPivot, t.turretPivot, gun.yaw));
		if (before) // both cameras' looks were traced from the seat
			eye = seat;
		const float along = Dot(Sub(target, eye), look);
		const V3 at = before ? Add(eye, Mul(look, Max(along, w ? SWIVEL_NEAR : 0))) :
							   AimPoint(eye, look, pivot, chase, w ? SWIVEL_NEAR : 0, 8192, [&](V3 from, V3) { return Add(from, Mul(look, Max(Dot(Sub(target, from), look), 0))); });
		const V3 dir = ApplyInverse(rot, Sub(at, pivot));
		V3 muzzle, way;
		if (w)
		{
			SwivelStep(*w, gun, SwivelWant(*w, t.seats[r.seat], dir, 0), 0.05f);
			muzzle = SwivelAt(t, *w, t.weapons[t.seats[r.seat].weapon].muzzle, gun, 0), way = SwivelDir(*w, gun, 0);
		}
		else
		{
			float wy, wp;
			DirAngles(dir, wy, wp);
			TurretStepOf(t, gun, wy, wp, 0.05f);
			if (past)
				*past = GunPast(t, gun.yaw, wy, wp);
			int g[2];
			TurretWeapons(t, g);
			muzzle = Mounted(t, ON_GUN, t.weapons[g[0]].muzzle, gun.yaw, gun.pitch), way = GunDir(gun.yaw, gun.pitch);
		}
		const V3 from = Apply(rot, muzzle), go = Apply(rot, way), d = Sub(target, from), off = Sub(d, Mul(go, Dot(d, go)));
		miss = sqrtf(Dot(off, off));
	}
	return miss;
}

static float s_ringMost, s_ringSum;
static int s_ringN;
static void TestAim()
{
	static const float dist[] = {150, 200, 300, 600, 1500, 3000};
	static const float tilt[][2] = {{0, 0}, {-12, 0}, {12, 0}, {0, 15}};
	const bool show = ::getenv("AIMTABLE") != nullptr;
	for (const AimRow& r : s_aimRows)
	{
		const Type& t = TypeOf(r.type);
		const bool air = t.drive == DRIVE_AIR;
		for (int c = 0; c < 3; c++)
			for (int k = 0; k < 4; k++)
				for (int s = 0; s < 3; s++)
				{
					const float bearing[] = {0, 20, air ? 40.0f : 90.0f};
					if (show)
						printf("%-9s seat %d %s tilt %3.0f/%2.0f bearing %2.0f:", t.title, r.seat, c == 0 ? "seat " : (c == 1 ? "chase" : "climb"), tilt[k][0], tilt[k][1], bearing[s]);
					for (float d : dist)
					{
						// a man's middle on the ground the vehicle stands on (a door gunner: as far below as that); from the pivot
						const float a = (bearing[s] + (r.type == TYPE_HELI ? 90.0f : 0)) * RAD;
						const V3 target = Apply(Rotation(tilt[k][0], 0, tilt[k][1]), Make(cosf(a) * d, sinf(a) * d, air ? -d * 0.3f : 36));
						bool past = false;
						float ring = 0;
						const float now = AimMiss(r, target, tilt[k][0], tilt[k][1], c > 0, c == 2 ? 60.0f : 0.0f, false, &past, &ring);
						if (c == 0 && !past && now < 4.0f && (r.turret ? t.seats[r.seat].eyeOn == ON_GUN : SwivelOf(r.type, r.seat)->yawAt >= 0))
						{
							s_ringMost = Max(s_ringMost, ring);
							s_ringSum += ring, s_ringN++;
						}
						if (show)
							printf("  %4.0f: %5.1f -> %4.1f", d, AimMiss(r, target, tilt[k][0], tilt[k][1], c > 0, c == 2 ? 60.0f : 0.0f, true, nullptr), now);
						char what[160];
						snprintf(what, sizeof(what), "%s seat %d camera %d tilt %d bearing %.0f: the gun is on a man %.0f away (off %.1f)", t.title, r.seat, c, k, bearing[s], d, now);
						const float reach = r.type == TYPE_TANK && r.turret ? 420.0f : (r.type == TYPE_TRUCK ? 300.0f : 200.0f);
						if (d >= reach && !(s == 1 && r.type == TYPE_TANK && r.turret))
							Expect(now < 4.0f, what);
						if (past && now < 4.0f)
							Expect(false, "the sight does not say the gun is at its limit while it is on the aim");
					}
					if (show)
						printf("\n");
				}
	}
	printf("the ring sight: off his crosshair by %.2f degrees at most, %.3f on average, in %d cases\n", s_ringMost, s_ringSum / Max((float)s_ringN, 1), s_ringN);
	float over;
	Expect(!AimOfCmd(0, over) && AimOfCmd(AimToCmd(0), over) && Near(over, 0, 0.01f) && AimOfCmd(AimToCmd(-37.5f), over) && Near(over, -37.5f, 0.01f), "the camera's line as a command carries it");
	Expect(AimToCmd(500) < 4096 && !AimOfCmd(3000, over), "it fits the field, and nonsense is the seat's");
	const V3 wall = AimPoint(Make(0, 0, 0), Make(1, 0, 0), Make(40, 0, 0), true, 0, 8192, [](V3 from, V3) { return from; });
	Expect(Near(wall.x, 104, 0.01f), "his nose at a wall: a point ahead of the gun, not in it");
	const Type& b = TypeOf(TYPE_BUGGY);
	const Type& tr = TypeOf(TYPE_TRUCK);
	Expect(Near(GunFloor(b, 0), -24, 0.01f) && Near(GunFloor(b, -40), -16, 0.01f) && Near(GunFloor(b, 90), -24, 0.01f), "the buggy's gun over the corners of its cage");
	Expect(Near(GunFloor(tr, 30), -30, 0.01f) && Near(GunFloor(tr, 180), -20, 0.01f) && Near(GunFloor(tr, -100), -20, 0.01f), "the truck's over its cab and over its bed");
}

// The sides: two, and with two the answers "1 or 2" and "3 - side" gave; three and four when the server says so.
static void TestSides()
{
	bool same = SidesRef() == 2;
	for (int a = -1; a <= 101; a++)
		for (int b = -1; b <= 101; b++)
			same = same && IsSide(a) == (a == 1 || a == 2) && IsFoe(a, b) == ((a == 1 || a == 2) && b == 3 - a);
	Expect(same, "two sides: who is a side and who fights whom, as before");
	SidesSet(4);
	bool four = true;
	for (int a = 0; a <= 5; a++)
		for (int b = 0; b <= 5; b++)
			four = four && IsFoe(a, b) == (a >= 1 && a <= 4 && b >= 1 && b <= 4 && a != b);
	Expect(four && !IsFoe(1, 99) && !IsSide(99), "four sides: each fights the other three, nobody's and the neutral defenders are none");
	SidesSet(3);
	Expect(IsFoe(3, 1) && !IsFoe(1, 4), "three sides");
	SidesSet(9);
	Expect(SidesRef() == SIDES_MOST, "never more than four");
	SidesSet(0);
	Expect(SidesRef() == 2, "never fewer than two");
}

int main()
{
	TestGunnerSees();
	TestSides();
	TestAim();
	TestBore();
	TestSwivels();
	TestRiders();
	TestFireSize();
	TestPlatingDecoys();
	TestMounts();
	TestTable();
	TestDesign();
	TestDamage();
	TestTreads();
	TestSeats();
	TestFrames();
	TestTurret();
	TestCrush();
	TestHandling();
	TestGround();
	TestBuggy();
	TestArty();
	TestHeatAmmo();
	TestCommandSeat();
	TestHud();
	TestController();
	TestExit();
	if (g_failed)
		printf("FAIL: %d of %d checks wrong\n", g_failed, g_checks);
	else
		printf("PASS: %d checks\n", g_checks);
	return g_failed;
}
