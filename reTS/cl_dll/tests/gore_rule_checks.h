// gore_test's checks of the rule (dlls/h9_gore_rule.h) and of the flight (cl_dll/h9_gore_fly.h); included by gore_test.cpp

static Blow OneHit(int kind, int part, float damage)
{
	Blow b;
	memset(&b, 0, sizeof(b));
	b.kind = kind;
	b.shot = kind == KIND_HEAVY || kind == KIND_SHOTGUN || kind == KIND_OTHER;
	b.maxHealth = 100;
	b.chance = 1;
	b.away = b.close = 1;
	for (int p = 0; p < PART_N; p++)
	{
		b.has[p] = true;
		b.joint[p] = LEVEL_FAR;
	}
	if (part >= 0)
		b.part[part] = damage;
	else
		b.trunk = damage;
	return b;
}

// how often something comes off, of 20000 seeds
static float Share(const Blow& b, const Numbers& n, int* most = nullptr, int* level = nullptr)
{
	int hits = 0;
	for (unsigned int seed = 0; seed < 20000; seed++)
	{
		const Cuts c = Roll(b, n, seed);
		hits += c.count > 0 ? 1 : 0;
		if (most != nullptr && c.count > *most)
			*most = c.count;
		if (level != nullptr && c.count > 0)
			for (int p = 0; p < PART_N; p++)
				if (c.level[p] != 0)
					*level = c.level[p];
	}
	return hits / 20000.0f;
}

static void RuleItself()
{
	const Numbers n = StockNumbers();
	struct
	{
		const char* what;
		int kind, part;
		float damage, least, most;
	} rows[] = {
		// damage as the game deals it: the weapon's, doubled on the head, halved on the legs
		{"knife, arm, 30", KIND_BLADE, PART_ARML, 30, 0.40f, 0.60f},
		{"katana, head, 45", KIND_BLADE, PART_HEAD, 45, 0.60f, 0.80f},
		{"scratch of a knife, arm, 10", KIND_BLADE, PART_ARML, 10, 0, 0},
		{"beretta, arm, 27", KIND_OTHER, PART_ARMR, 27, 0.03f, 0.08f},
		{"m4, arm, 33", KIND_OTHER, PART_ARMR, 33, 0.03f, 0.09f},
		{"beretta, head, 54", KIND_OTHER, PART_HEAD, 54, 0.22f, 0.32f},
		{"glock 18, head, 48", KIND_OTHER, PART_HEAD, 48, 0.20f, 0.30f},
		{"desert eagle, head, 98", KIND_OTHER, PART_HEAD, 98, 0.43f, 0.52f},
		{"ruger .22 silenced, head, 25 (ranged)", KIND_OTHER, PART_HEAD, 25, 0.12f, 0.18f},
		{"barrett, head, 370", KIND_HEAVY, PART_HEAD, 370, 0.93f, 0.97f},
		{"barrett, leg, 92", KIND_HEAVY, PART_LEGL, 92, 0.85f, 0.92f},
		{"barrett, chest, 185", KIND_HEAVY, -1, 185, 0, 0},
		{"shotgun close up, head, 100", KIND_SHOTGUN, PART_HEAD, 100, 0.93f, 0.97f},
		{"shotgun close up, arm, 60", KIND_SHOTGUN, PART_ARML, 60, 0.40f, 0.65f},
		{"a chest hit with a pistol", KIND_OTHER, -1, 27, 0, 0},
	};
	for (const auto& r : rows)
	{
		const float s = Share(OneHit(r.kind, r.part, r.damage), n);
		printf("  %-40s %5.1f%%\n", r.what, s * 100.0f);
		CHECK(s >= r.least && s <= r.most);
	}

	// a kill with each weapon, at the damage the game deals: an ordinary gun always has a chance, under every strong kind's; a droid's is
	// twice a man's, at most the cap
	struct
	{
		const char* what;
		int kind;
		float damage;
	} guns[] = {{"pistol (beretta 27)", KIND_OTHER, 27}, {"pistol (desert eagle 49)", KIND_OTHER, 49}, {"smg (uzi 20)", KIND_OTHER, 20}, {"smg (mp5k 23)", KIND_OTHER, 23},
		{"rifle (m4 33)", KIND_OTHER, 33}, {"rifle (ak47 39)", KIND_OTHER, 39}, {"heavy (barrett 185)", KIND_HEAVY, 185}, {"shotgun close up (60)", KIND_SHOTGUN, 60},
		{"blade (knife 30)", KIND_BLADE, 30}, {"blade (katana 45)", KIND_BLADE, 45}, {"blast (120, beside him)", KIND_BLAST, 120}};
	float most_[2][PART_N] = {}, least_[2][PART_N] = {{1, 1, 1, 1, 1}, {1, 1, 1, 1, 1}}; // the likeliest ordinary gun, the unlikeliest strong one
	printf("  %-28s %17s %17s %17s\n", "man / droid, percent", "head", "arm", "leg");
	for (const auto& g : guns)
	{
		printf("  %-28s", g.what);
		for (int part : {PART_HEAD, PART_ARML, PART_LEGL})
		{
			const float damage = g.damage * (g.kind == KIND_BLAST ? 1.0f : (part == PART_HEAD ? 2.0f : (part == PART_LEGL ? 0.5f : 1.0f)));
			Blow man = OneHit(g.kind, g.kind == KIND_BLAST ? -1 : part, damage), droid;
			man.near01[part] = 1;
			droid = man;
			droid.droid = true;
			const float a = Chance(man, n, part), c = Chance(droid, n, part);
			const float cap = part == PART_HEAD && g.kind != KIND_BLADE && g.kind != KIND_BLAST ? HEAD_MOST : LIMB_MOST;
			printf("      %4.1f / %4.1f", a * 100, c * 100);
			CHECK(fabsf(c - (a * 2 > cap ? cap : a * 2)) < 0.001f);
			if (g.kind == KIND_OTHER)
				CHECK(a >= 0.04f);
			for (int d = 0; d < 2; d++)
			{
				const float x = d ? c : a;
				if (g.kind == KIND_OTHER && x > most_[d][part])
					most_[d][part] = x;
				if (g.kind != KIND_OTHER && x < least_[d][part])
					least_[d][part] = x;
			}
		}
		printf("\n");
	}
	for (int part : {PART_HEAD, PART_ARML, PART_LEGL})
		CHECK(most_[0][part] < 0.8f * least_[0][part]);
	for (int part : {PART_ARML, PART_LEGL})
		CHECK(most_[1][part] < 0.8f * least_[1][part]);
	// no damage is too small for a bullet that kills, of any gun and from a creature of any health
	for (int kind : {KIND_OTHER, KIND_HEAVY, KIND_SHOTGUN})
		for (int p = 0; p < PART_N; p++)
			for (float health : {50.0f, 100.0f, 400.0f, 2500.0f})
				for (float damage = 1; damage < 120; damage += 7)
				{
					Blow hit = OneHit(kind, p, damage);
					hit.maxHealth = health;
					const float c = Chance(hit, n, p);
					CHECK(c >= (p == PART_HEAD ? n.headChance : n.chance[KIND_OTHER]) - 0.0001f);
					CHECK(kind != KIND_OTHER || c <= (p == PART_HEAD ? BULLET_HEAD_MOST : BULLET_LIMB_MOST) + 0.0001f);
				}
	for (int kind = 0; kind < KIND_N; kind++)
		for (int p = 0; p < PART_N; p++)
			for (float damage = 5; damage < 400; damage += 15)
			{
				Blow man = OneHit(kind, p, damage), droid;
				man.near01[p] = 1;
				droid = man;
				droid.droid = true;
				CHECK(Chance(droid, n, p) >= Chance(man, n, p) && Chance(droid, n, p) <= HEAD_MOST);
			}
	CHECK(MachineOf("msrdroid_bot") == MACHINE_DROID && MachineOf("InsDroid_Bot") == MACHINE_DROID && MachineOf("robocop") == MACHINE_DROID && MachineOf("hitman") == MACHINE_NOT);
	CHECK(MachineOf("mech_msr_bot") == MACHINE_MECH && MachineOf("ed209_ts") == MACHINE_MECH && MachineOf("sentry") == MACHINE_MECH && MachineOf("MCPDgunship") == MACHINE_MECH && MachineOf("heavy") == MACHINE_NOT && MachineOf("HF_CyberOfficer") == MACHINE_NOT && MachineOf("mechanic") == MACHINE_NOT && MachineOf(nullptr) == MACHINE_NOT);

	// the ragdolls' blacklist: the names built in without a file, a file's lines with their comments, and no rule by the name's words
	SetBlacklist(nullptr, 0);
	CHECK(NoRagdoll("models/msscript/monsters/boss_mech.mdl") && NoRagdoll("models/msscript/monsters/cyclopus.mdl") && NoRagdoll("models/monsters/garg.mdl") &&
		NoRagdoll("models/monsters/K_Childre_Black.mdl") && NoRagdoll("models/monsters/skeleton.mdl") && NoRagdoll(nullptr));
	CHECK(!NoRagdoll("models/monsters/zombie.mdl") && !NoRagdoll("models/player/gordon/gordon.mdl") && !NoRagdoll("models/msscript/monsters/boss_new.mdl"));
	{
		const char text[] = "; a comment\r\n  Zombie   ; the zombie\r\n\r\nmodels/monsters/garg.mdl\nboss_mech";
		SetBlacklist(text, (int)strlen(text));
		CHECK(NoRagdoll("models/monsters/zombie.mdl") && NoRagdoll("models/monsters/garg.mdl") && NoRagdoll("x/boss_mech.mdl") && !NoRagdoll("models/monsters/skeleton.mdl"));
		SetBlacklist(nullptr, 0);
	}

	// how the head goes
	int level = 0;
	Share(OneHit(KIND_BLADE, PART_HEAD, 60), n, nullptr, &level);
	CHECK(level == HEAD_CUT);
	Share(OneHit(KIND_HEAVY, PART_HEAD, 200), n, nullptr, &level);
	CHECK(level == HEAD_BURST);
	Share(OneHit(KIND_OTHER, PART_HEAD, 60), n, nullptr, &level);
	CHECK(level == HEAD_BURST);

	// a head shot is likelier than an arm with every gun
	for (int kind : {KIND_HEAVY, KIND_SHOTGUN, KIND_OTHER})
		for (float damage = 35; damage < 200; damage += 15)
			CHECK(Chance(OneHit(kind, PART_HEAD, damage), n, PART_HEAD) >= Chance(OneHit(kind, PART_ARML, damage), n, PART_ARML));
	// more damage never makes it less likely, and no chance leaves 0..1
	for (int kind = 0; kind < KIND_N; kind++)
		for (int p = 0; p < PART_N; p++)
		{
			float last = 0;
			for (float damage = 0; damage < 400; damage += 5)
			{
				Blow b = OneHit(kind, p, damage);
				b.near01[p] = 1;
				const float c = Chance(b, n, p);
				CHECK(c >= last && c <= 1);
				last = c;
			}
		}

	// a fist takes nothing, nor does anything at h9_gore_chance 0
	Blow fist = OneHit(KIND_OTHER, PART_HEAD, 120);
	fist.shot = false;
	CHECK(Share(fist, n) == 0);
	Numbers zero = n;
	zero.all = 0;
	CHECK(Share(OneHit(KIND_HEAVY, PART_HEAD, 370), zero) == 0);
	Numbers always = n;
	always.all = 100;
	CHECK(Share(OneHit(KIND_BLADE, PART_ARML, 30), always) == 1);

	// a fall that kills: a leg by lot at the knee, at its damage; both legs only from FALL_BOTH times it; nothing else, nothing on a body
	{
		const auto fall = [](float damage)
		{
			Blow f = OneHit(KIND_FALL, PART_LEGL, 0.5f * damage);
			f.part[PART_LEGR] = 0.5f * damage;
			return f;
		};
		const auto legs = [&](const Blow& f, const Numbers& with, int& one, int& two, int& other, int& left)
		{
			one = two = other = left = 0;
			for (unsigned int seed = 0; seed < 20000; seed++)
			{
				const Cuts c = Roll(f, with, seed);
				one += c.count == 1;
				two += c.count == 2;
				left += c.level[PART_LEGL] != 0 && c.count == 1;
				for (int p = 0; p < PART_N; p++)
					other += c.level[p] != 0 && ((p != PART_LEGL && p != PART_LEGR) || c.level[p] != LEVEL_FAR);
			}
		};
		int one, two, other, left;
		legs(fall(n.need[KIND_FALL] - 1), n, one, two, other, left);
		CHECK(one == 0 && two == 0);
		legs(fall(n.need[KIND_FALL]), n, one, two, other, left);
		CHECK(fabsf(one / 20000.0f - n.chance[KIND_FALL]) < 0.015f && two == 0 && other == 0);
		CHECK(left > 0.4f * one && left < 0.6f * one);
		legs(fall(1.5f * n.need[KIND_FALL]), n, one, two, other, left);
		CHECK(fabsf(one / 20000.0f - 1.5f * n.chance[KIND_FALL]) < 0.015f && two == 0 && other == 0);
		legs(fall(FALL_BOTH * n.need[KIND_FALL]), n, one, two, other, left);
		const float p = 2.0f * n.chance[KIND_FALL];
		CHECK(fabsf(two / 20000.0f - p * p) < 0.015f && fabsf((one + two) / 20000.0f - p) < 0.015f && other == 0);
		legs(fall(1000), n, one, two, other, left);
		CHECK(fabsf((one + two) / 20000.0f - LIMB_MOST) < 0.015f && two > one && other == 0);
		for (int p = 0; p < PART_N; p++)
			CHECK((p == PART_LEGL || p == PART_LEGR) == (Chance(fall(300), n, p) > 0));
		Blow droid = fall(n.need[KIND_FALL]);
		droid.droid = true;
		CHECK(fabsf(Chance(droid, n, PART_LEGL) - 2 * n.chance[KIND_FALL]) < 0.001f);
		Blow gone = fall(1000);
		gone.off[PART_LEGL] = LEVEL_NEAR;
		legs(gone, n, one, two, other, left);
		CHECK(two == 0 && left == 0 && fabsf(one / 20000.0f - LIMB_MOST) < 0.015f);
		Numbers none = n;
		none.chance[KIND_FALL] = 0;
		CHECK(Share(fall(1000), none) == 0);
		none = n;
		none.need[KIND_FALL] = 0;
		CHECK(Share(fall(1000), none) == 0);
		CHECK(Share(fall(1000), zero) == 0);
		Blow big = fall(n.need[KIND_FALL]);
		big.maxHealth = 400;
		CHECK(Chance(big, n, PART_LEGL) == 0);
		Taken body;
		memset(&body, 0, sizeof(body));
		Blow f = fall(300);
		Count(body, f, f.part, f.trunk, 1.0f);
		CHECK(body.all == 0);
	}

	// what is gone, or was never there, does not go again; a monster's script may forbid it
	Blow b = OneHit(KIND_HEAVY, PART_HEAD, 370);
	b.off[PART_HEAD] = HEAD_CUT;
	CHECK(Share(b, always) == 0);
	b.off[PART_HEAD] = 0;
	b.has[PART_HEAD] = false;
	CHECK(Share(b, always) == 0);
	b.has[PART_HEAD] = true;
	b.chance = 0;
	CHECK(Share(b, always) == 0);

	// the damage before counts for the same part, and wears off
	Blow worn = OneHit(KIND_BLADE, PART_ARML, 20);
	CHECK(Chance(worn, n, PART_ARML) == 0);
	worn.before.part[PART_ARML] = 30;
	CHECK(Chance(worn, n, PART_ARML) > 0.4f);
	worn.before.time = 10;
	worn.before.Age(11.5f);
	CHECK(fabsf(worn.before.part[PART_ARML] - 15) < 0.01f);
	worn.before.Age(20);
	CHECK(worn.before.part[PART_ARML] == 0);

	// a boss of 2500 health needs five times the damage
	Blow boss = OneHit(KIND_HEAVY, PART_ARML, 185);
	boss.maxHealth = 2500;
	CHECK(Chance(boss, n, PART_ARML) < 0.1f);
	boss.part[PART_ARML] = 46 * 5;
	CHECK(Chance(boss, n, PART_ARML) > 0.29f);

	// a blast: the near side, three at the most; far from it nothing
	Blow blast = OneHit(KIND_BLAST, -1, 400);
	blast.near01[PART_LEGL] = 1;
	blast.near01[PART_ARML] = 0.8f;
	int most = 0, right = 0, left = 0, many = 0;
	for (unsigned int seed = 0; seed < 20000; seed++)
	{
		const Cuts c = Roll(blast, n, seed);
		right += c.level[PART_ARMR] + c.level[PART_LEGR];
		left += c.level[PART_LEGL] != 0 ? 1 : 0;
	}
	CHECK(right == 0 && left > 15000);
	for (int p = 0; p < PART_N; p++)
		blast.near01[p] = 1;
	Share(blast, n, &most);
	CHECK(most == 3);
	blast.trunk = 240;
	for (unsigned int seed = 0; seed < 20000; seed++)
		many += Roll(blast, n, seed).count;
	printf("  a blast of 240 takes %.2f parts of somebody on top of it\n", many / 20000.0f);

	// the game's own explosives that kill, near, half way and near the edge: each a real chance, more the nearer it is; close up something
	// comes off more often than a rifle bursts a head, and often more than one part
	struct
	{
		const char* what;
		float middle, inner, outer, at[3];
	} blasts[] = {{"frag grenade (110)", 110, 300, 1024, {40, 600, 1000}}, {"mech's launcher (200)", 200, 65, 260, {40, 160, 250}},
		{".rocket (65)", 65, 0, 150, {10, 75, 140}}, {".rocket at its least (50)", 50, 0, 150, {10, 75, 140}}, {"grenade key (140)", 140, 64, 256, {40, 160, 250}}};
	printf("  %-27s %22s %22s %22s\n", "any part, parts on average", "near", "half way", "near the edge");
	for (const auto& g : blasts)
		for (int d = 0; d < 2; d++)
		{
			float last = 2;
			printf("  %-27s", d ? "   a droid" : g.what);
			for (int k = 0; k < 3; k++)
			{
				const float dist = g.at[k], damage = dist <= g.inner ? g.middle : g.middle * (1 - (dist - g.inner) / (g.outer - g.inner));
				Blow hit = OneHit(KIND_BLAST, -1, damage);
				hit.droid = d != 0;
				hit.away = BlastAway(dist);
				const float nearness[PART_N] = {k == 0 ? 0.2f : 0.6f, 0.7f, k == 0 ? 0.3f : 0.5f, 1.0f, k == 0 ? 0.6f : 0.8f};
				memcpy(hit.near01, nearness, sizeof(nearness));
				int parts = 0, several = 0;
				for (unsigned int seed = 0; seed < 20000; seed++)
				{
					const int c = Roll(hit, n, seed).count;
					parts += c;
					several += c > 1 ? 1 : 0;
				}
				const float any = Share(hit, n);
				printf("  %5.1f dmg %4.0f%% %4.2f", damage, any * 100, parts / 20000.0f);
				CHECK(any >= 0.15f && any <= last + 0.12f);
				CHECK(k != 0 || any > 0.45f);
				CHECK(k != 0 || several > 1000);
				last = any;
			}
			printf("\n");
		}

	// a body that people go on shooting at: what it takes adds up, with no luck (the dice give nothing here), to a pile
	struct
	{
		const char* what;
		int kind;
		float damage;
		int pellets;
	} tools[] = {{"pistol (beretta 27)", KIND_OTHER, 27, 1}, {"smg (uzi 20)", KIND_OTHER, 20, 1}, {"rifle (m4 33)", KIND_OTHER, 33, 1}, {"rifle (ak47 39)", KIND_OTHER, 39, 1},
		{"shotgun (benelli 8 x 13)", KIND_SHOTGUN, 13, 8}, {"heavy (barrett 185)", KIND_HEAVY, 185, 1}, {"blade (knife 30)", KIND_BLADE, 30, 1}, {"frag grenade beside it", KIND_BLAST, 110, 1},
		{"grenade key beside it", KIND_BLAST, 140, 1}, {"mech's launcher beside it", KIND_BLAST, 200, 1}, {".rocket beside it", KIND_BLAST, 60, 1}};
	for (const auto& g : tools)
	{
		int hits[2] = {0, 0};
		for (int where = 0; where < 2; where++) // the arm alone, until it is off; the trunk, until it is a pile
		{
			Taken t;
			memset(&t, 0, sizeof(t));
			for (bool done = false; !done && hits[where] < 1000;)
			{
				hits[where]++;
				for (int i = 0; i < g.pellets && !done; i++)
				{
					Blow hit = OneHit(g.kind, g.kind == KIND_BLAST || where ? -1 : PART_ARML, g.damage);
					hit.corpse = true;
					for (int p = 0; p < PART_N; p++)
						hit.near01[p] = p == PART_ARML ? 1.0f : 0.5f;
					Cuts cuts;
					memset(&cuts, 0, sizeof(cuts));
					Count(t, hit, hit.part, hit.trunk);
					const bool pile = Worn(hit, n, t, cuts);
					done = where ? pile : cuts.level[PART_ARML] != 0;
					CHECK(!pile || cuts.count == PART_N);
				}
			}
		}
		printf("  %-28s an arm off after %2d, a pile after %2d\n", g.what, hits[0], hits[1]);
		CHECK(hits[0] <= hits[1] && hits[1] <= 26);
	}
	{
		Taken t;
		memset(&t, 0, sizeof(t));
		Blow fist = OneHit(KIND_OTHER, -1, 400);
		fist.corpse = true;
		fist.shot = false;
		Cuts cuts;
		memset(&cuts, 0, sizeof(cuts));
		Count(t, fist, fist.part, fist.trunk);
		CHECK(t.all == 0 && !Worn(fist, n, t, cuts));
		t.all = 1000;
		t.part[PART_LEGL] = 1000;
		Blow hit = OneHit(KIND_OTHER, -1, 20);
		CHECK(!Worn(hit, n, t, cuts) && cuts.count == 0); // somebody alive, or the killing blow: never
		hit.corpse = true;
		Numbers never = n;
		never.pile = 0;
		CHECK(!Worn(hit, never, t, cuts) && cuts.count == 1 && cuts.level[PART_LEGL] != 0);
		memset(&cuts, 0, sizeof(cuts));
		never.limb = 0;
		CHECK(!Worn(hit, never, t, cuts) && cuts.count == 0);
		never = n;
		never.all = 0;
		CHECK(!Worn(hit, never, t, cuts) && cuts.count == 0);
		CHECK(Worn(hit, n, t, cuts) && cuts.count == PART_N);
	}
	{ // a shell that kills (h9_veh_shell_gib)
		Blow hit = OneHit(KIND_BLAST, -1, 350);
		Cuts cuts;
		int burst = 0;
		for (unsigned int seed = 0; seed < 4000; seed++)
		{
			memset(&cuts, 0, sizeof(cuts));
			CHECK(Burst(hit, n, true, 999, 50, 0.75f, seed, cuts) && cuts.count == PART_N); // struck by it: always
			memset(&cuts, 0, sizeof(cuts));
			const bool did = Burst(hit, n, false, 49, 50, 0.75f, seed, cuts);
			CHECK(cuts.count == (did ? PART_N : 0));
			burst += did;
			CHECK(!Burst(hit, n, false, 51, 50, 0.75f, seed, cuts) && !Burst(hit, n, false, 0, 50, 0.0f, seed, cuts));
		}
		CHECK(burst > 2880 && burst < 3120);
		Numbers never = n;
		never.all = 0;
		CHECK(!Burst(hit, never, true, 0, 50, 1, 1, cuts));
		Blow shot = OneHit(KIND_OTHER, -1, 350);
		CHECK(!Burst(shot, n, true, 0, 50, 1, 1, cuts));
	}
	// a fist's blow on a body (a punch, a kick, a pistol whip) counts at Numbers::fist of its damage: a limb comes off after many punches,
	// after fewer slashes of a blade (the blade's dice aside); a head bursts; nothing at fist 0, and never on somebody alive
	{
		int hits[3] = {0, 0, 0}; // punches of 25 on an arm, slashes of 35 on an arm, punches of 25 on the head
		for (int k = 0; k < 3; k++)
		{
			Taken t;
			memset(&t, 0, sizeof(t));
			const int part = k == 2 ? PART_HEAD : PART_ARML;
			for (bool off = false; !off && hits[k] < 1000;)
			{
				hits[k]++;
				Blow hit = OneHit(k == 1 ? KIND_BLADE : KIND_OTHER, part, k == 1 ? 35.0f : 25.0f);
				hit.corpse = true;
				hit.shot = false;
				Cuts cuts;
				memset(&cuts, 0, sizeof(cuts));
				Count(t, hit, hit.part, hit.trunk, n.fist);
				CHECK(!Worn(hit, n, t, cuts));
				off = cuts.level[part] != 0;
				if (off && k == 2)
					CHECK(cuts.level[PART_HEAD] == HEAD_BURST);
			}
		}
		printf("  a body by fists: an arm off after %d punches of 25 (a blade: %d slashes of 35), the head bursts after %d\n", hits[0], hits[1], hits[2]);
		CHECK(hits[0] > hits[1] && hits[0] >= 8 && hits[0] <= 20 && hits[2] == hits[0]);

		Taken t;
		memset(&t, 0, sizeof(t));
		Blow fist = OneHit(KIND_OTHER, PART_LEGL, 40);
		fist.corpse = true;
		fist.shot = false;
		Numbers none = n;
		none.fist = 0;
		Count(t, fist, fist.part, fist.trunk, none.fist);
		CHECK(t.all == 0);
		t.all = 1000;
		t.part[PART_LEGL] = 1000;
		Cuts cuts;
		memset(&cuts, 0, sizeof(cuts));
		CHECK(!Worn(fist, none, t, cuts) && cuts.count == 0); // h9_gore_corpse_fist 0: fists never
		fist.corpse = false;
		CHECK(!Worn(fist, n, t, cuts) && cuts.count == 0); // somebody alive: never
		fist.corpse = true;
		CHECK(Worn(fist, n, t, cuts) && cuts.count == PART_N); // what has added up
		CHECK(Share(fist, n) == 0); // and no dice for a fist
	}

	// a body on the ground: by the dice never more than a quarter, and no more than corpseParts
	Blow body = OneHit(KIND_HEAVY, PART_HEAD, 370);
	body.corpse = true;
	float s = Share(body, n);
	printf("  a body's head, barrett                   %5.1f%%\n", s * 100.0f);
	CHECK(s > 0.2f && s < 0.28f);
	body.offAsCorpse = 5;
	CHECK(Share(body, n) == 0);

	// the same seed, the same cuts
	for (unsigned int seed = 0; seed < 1000; seed++)
	{
		const Cuts x = Roll(blast, n, seed), y = Roll(blast, n, seed);
		CHECK(memcmp(&x, &y, sizeof(x)) == 0);
	}
}

static void Flying()
{
	// a room: the floor at 0, a wall at x = 150
	const auto room = [](V3 a, V3 b, V3& at, V3& normal) {
		float best = 2;
		if (b.z < 0 && a.z >= 0 && a.z > b.z)
		{
			best = a.z / (a.z - b.z);
			normal = Vec(0, 0, 1);
		}
		if (b.x > 150 && a.x <= 150 && b.x > a.x && (150 - a.x) / (b.x - a.x) < best)
		{
			best = (150 - a.x) / (b.x - a.x);
			normal = Vec(-1, 0, 0);
		}
		if (best > 1)
			return false;
		at = Add(a, Mul(Sub(b, a), best));
		return true;
	};
	float longest = 0, farthest = 0, apart = 0;
	for (unsigned int seed = 1; seed <= 500; seed++)
	{
		Flight end[3];
		const float frame[3] = {1.0f / 20, 1.0f / 72, 1.0f / 250};
		for (int k = 0; k < 3; k++)
		{
			Dice dice(seed);
			Flight& f = end[k];
			Launch(f, dice, Vec(0, 0, 50), Unit(Vec(1, 0.3f, 0)), (float)(seed % 200), seed * 0.1f, Vec(0, 0, 1), 2.5f);
			float t = 0;
			int lands = 0;
			for (; t < 12 && !(f.lying && f.flatten <= 0); t += frame[k])
				Fly(f, frame[k], room, [&](V3, V3, float) { lands++; });
			CHECK(f.lying && lands > 0);
			CHECK(f.pos.x <= 150 && f.pos.z > 2.0f && f.pos.z < 3.2f);
			CHECK(fabsf(Dot(Unit(Turn(f.rot, f.longWay)), f.ground)) < 0.05f); // it lies, it does not stand
			longest = t > longest ? t : longest;
			farthest = Len(f.pos) > farthest ? Len(f.pos) : farthest;
		}
		for (int k = 1; k < 3; k++)
			apart = Len(Sub(end[k].pos, end[0].pos)) > apart ? Len(Sub(end[k].pos, end[0].pos)) : apart;
	}
	printf("  500 limbs at 20, 72 and 250 frames a second: at rest within %.1f s and %.0f units, at most %.3f units apart\n", longest, farthest, apart);
	CHECK(apart < 0.5f && longest < 6);
}

static void RuleChecks()
{
	printf("the rule, with its stock numbers:\n");
	RuleItself();
	printf("the flight:\n");
	Flying();
}
