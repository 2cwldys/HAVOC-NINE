/*
 * h9_weather_calc.inc -- the weather of a place at a moment, as arithmetic (h9_weather.sma)
 *
 * Wx_At answers for a climate zone, a latitude, a longitude and a Unix time. It keeps nothing and draws no random number:
 * the same question has the same answer, so the weather goes on over a map change and a restart, and a whole year of it is
 * tested without a game (T\tools\weather\weather_test.py turns this very file into C++; write only what it can turn:
 * one declaration a line, no enum structs, no strings).
 *
 * Three layers of smooth noise (systems of 16 hours, 4 hours and 1 hour at rate 1) make an even number u, 0 to 1. The zone's
 * table says what share of the month something falls: the top share of u is rain or snow, harder towards the top; the part
 * under it is cloud; the rest is clear. The temperature (the zone's month, the hour of the day, a noise of its own) decides
 * between rain and snow.
 *
 * Wx_Sand makes that weather the one of a sand map: dry, clear or hazy, with a sandstorm now and then when the wind is strong.
 */
#if defined _h9_weather_calc_included
	#endinput
#endif
#define _h9_weather_calc_included

#define WX_CLEAR     0
#define WX_OVERCAST  1
#define WX_FOG       2
#define WX_DRIZZLE   3
#define WX_RAIN      4
#define WX_STORM     5   // heavy rain, with distant thunder when it is warm enough
#define WX_SNOWLIGHT 6
#define WX_SNOW      7
#define WX_BLIZZARD  8
#define WX_SANDSTORM 9   // only where a map turned it on or somebody asks for it
#define WX_ACIDRAIN  10  // rain that burns now and then: only where h9_weather_acid lets some rain turn into it, or somebody asks for it
#define WX_KINDS     11

// what Wx_At fills in
#define WXO_KIND     0
#define WXO_STRENGTH 1   // of the rain or snow, 0 to 255
#define WXO_COVER    2   // clouds, 0 to 255
#define WXO_FOG      3   // 0 to 255
#define WXO_TEMP     4   // degrees Celsius
#define WXO_WIND     5   // 0 to 255
#define WXO_WINDDIR  6   // 0 to 255, a full turn
#define WXO_THUNDER  7   // 0 or 1
#define WXO_TINT     8   // the fog's colour: 0 the sky's own, else one of the client's table
#define WXO_SIZE     9

#define WX_TINT_SAND 7   // the fog's colour of sand
#define WX_TINT_ACID 10  // ... of acid rain (a game that does not know it keeps the sky's)

#define WXZ_POLAR         0
#define WXZ_COLD          1
#define WXZ_TEMPERATE     2
#define WXZ_OCEANIC       3
#define WXZ_CONTINENTAL   4
#define WXZ_MEDITERRANEAN 5
#define WXZ_DESERT        6
#define WXZ_STEPPE        7
#define WXZ_SUBTROPICAL   8
#define WXZ_MONSOON       9
#define WXZ_TROPICAL      10
#define WXZ_COUNT         11

#define WX_HOLD_NONE 0
#define WX_HOLD_RAIN 1   // the map has rain of its own
#define WX_HOLD_SNOW 2   // the map has snow of its own

// the mean temperature of each month in the north, January first; a southern place is read half a year on
stock const WX_TEMP[WXZ_COUNT * 12] = {
	-22, -23, -21, -14, -5, 1, 4, 3, -1, -8, -15, -20,
	-9, -9, -4, 2, 9, 14, 17, 15, 10, 4, -2, -7,
	0, 1, 5, 9, 14, 17, 19, 18, 14, 9, 4, 1,
	5, 5, 7, 9, 12, 15, 17, 17, 14, 11, 8, 5,
	-2, 0, 5, 12, 17, 22, 25, 24, 19, 13, 6, 0,
	8, 9, 11, 14, 18, 23, 26, 26, 22, 17, 13, 9,
	13, 16, 20, 25, 30, 33, 35, 34, 31, 26, 19, 14,
	-5, -3, 4, 11, 17, 22, 25, 23, 17, 10, 3, -3,
	9, 11, 14, 18, 22, 26, 28, 28, 25, 19, 14, 10,
	19, 21, 25, 29, 31, 30, 28, 28, 28, 27, 23, 20,
	26, 26, 27, 27, 27, 27, 26, 26, 27, 27, 26, 26
};

// the share of the time in which rain or snow falls, percent
stock const WX_WET[WXZ_COUNT * 12] = {
	15, 14, 14, 12, 12, 12, 14, 16, 18, 18, 16, 15,
	22, 19, 17, 16, 16, 18, 20, 22, 23, 24, 25, 24,
	22, 19, 19, 17, 18, 19, 18, 17, 17, 18, 22, 23,
	27, 23, 23, 21, 20, 20, 20, 21, 22, 26, 28, 28,
	17, 16, 18, 18, 18, 16, 14, 13, 13, 13, 15, 17,
	19, 18, 15, 13, 9, 5, 2, 3, 8, 14, 19, 20,
	3, 3, 3, 2, 1, 1, 1, 1, 1, 1, 2, 3,
	9, 8, 9, 10, 12, 11, 9, 8, 8, 9, 10, 10,
	15, 15, 17, 15, 16, 20, 19, 19, 18, 13, 12, 13,
	2, 2, 3, 5, 10, 28, 38, 37, 28, 12, 4, 2,
	26, 25, 26, 27, 25, 21, 20, 20, 22, 25, 28, 28
};

// how far the day is warmer than the mean in the afternoon, and how far the noise takes the temperature either way
stock const WX_DAYSWING[WXZ_COUNT] = { 2, 4, 4, 3, 5, 5, 8, 7, 5, 5, 4 };
stock const WX_TEMPSWING[WXZ_COUNT] = { 7, 8, 6, 4, 7, 4, 4, 7, 5, 3, 1 };

// fog by kind, percent at full strength
stock const WX_FOGOF[WX_KINDS] = { 0, 12, 80, 22, 36, 58, 30, 48, 88, 100, 60 };

// 32 mixed bits of three numbers
stock Wx_Hash(a, b, c)
{
	new h = a * 73856093;
	h = h ^ (b * 19349663);
	h = h ^ (c * 83492791);
	h = h ^ Wx_Shr(h, 15);
	h = h * 715827883;
	h = h ^ Wx_Shr(h, 13);
	h = h * 1274126177;
	h = h ^ Wx_Shr(h, 16);
	return h;
}

// 0 to 1, the same for the same three numbers
stock Float:Wx_Rand(a, b, c)
{
	return float(Wx_Shr(Wx_Hash(a, b, c), 12)) / 1048576.0;
}

stock Float:Wx_Clamp(Float:v, Float:lo, Float:hi)
{
	if (v < lo)
	{
		return lo;
	}
	if (v > hi)
	{
		return hi;
	}
	return v;
}

stock Float:Wx_Smooth(Float:lo, Float:hi, Float:v)
{
	new Float:t = Wx_Clamp((v - lo) / (hi - lo), 0.0, 1.0);
	return t * t * (3.0 - 2.0 * t);
}

// smooth noise over the minutes, -1 to 1: a new value every `period`
stock Float:Wx_Noise(seed, channel, minute, period)
{
	new cell = minute / period;
	new Float:f = float(minute % period) / float(period);
	new Float:a = Wx_Rand(seed, channel, cell);
	new Float:b = Wx_Rand(seed, channel, cell + 1);
	f = f * f * (3.0 - 2.0 * f);
	return (a + (b - a) * f) * 2.0 - 1.0;
}

// three layers, as an even number: each tenth of 0 to 1 comes up about as often as another
stock Float:Wx_Even(seed, channel, minute)
{
	new Float:z = Wx_Noise(seed, channel, minute, 960) * 0.9;
	z = z + Wx_Noise(seed, channel + 1, minute, 240) * 0.8;
	z = z + Wx_Noise(seed, channel + 2, minute, 60) * 0.55;
	return 1.0 / (1.0 + Wx_Exp(0.0 - z * 2.65));
}

// the place in the year of a Unix time, 0 to 12: 0.5 is the middle of January; a southern place is half a year on
stock Float:Wx_Month(unixtime, south)
{
	new days = unixtime / 86400;                  // since 1970
	new quarter = days * 4 + 2;                   // a year is 1461 quarter days; 1972 was the first leap year
	new Float:m = float(quarter % 1461) / 121.75;
	if (south)
	{
		m = m + 6.0;
	}
	if (m >= 12.0)
	{
		m = m - 12.0;
	}
	return m;
}

// a zone's monthly table at a place in the year, between the middles of two months
stock Float:Wx_TempOf(zone, Float:month)
{
	new Float:p = month + 11.5;
	new i = floatround(p, floatround_floor);
	new Float:f = p - float(i);
	new Float:a = float(WX_TEMP[zone * 12 + i % 12]);
	new Float:b = float(WX_TEMP[zone * 12 + (i + 1) % 12]);
	return a + (b - a) * f;
}

stock Float:Wx_WetOf(zone, Float:month)
{
	new Float:p = month + 11.5;
	new i = floatround(p, floatround_floor);
	new Float:f = p - float(i);
	new Float:a = float(WX_WET[zone * 12 + i % 12]);
	new Float:b = float(WX_WET[zone * 12 + (i + 1) % 12]);
	return (a + (b - a) * f) / 100.0;
}

stock Wx_Byte(Float:v)
{
	return floatround(Wx_Clamp(v, 0.0, 1.0) * 255.0, floatround_floor);
}

// the fog of a kind, with more of it in the cold
stock Float:Wx_FogOf(kind, Float:strength, Float:cover, temp)
{
	new Float:f = float(WX_FOGOF[kind]) / 100.0;
	if (kind == WX_OVERCAST)
	{
		f = f * cover;
	}
	else if (kind >= WX_DRIZZLE)
	{
		f = f * (0.6 + 0.4 * strength);
	}
	if (temp <= 4)
	{
		f = f + 0.10 * Wx_Smooth(0.0, 6.0, float(4 - temp));
	}
	return Wx_Clamp(f, 0.0, 1.0);
}

// The weather of a place. rate10: tenths, 10 = 1.0, how fast the systems go by. seed: the place's own number.
stock Wx_At(zone, south, Float:longitude, unixtime, rate10, seed, out[WXO_SIZE])
{
	// minutes since 2020, as many of them as the rate makes: a whole number, so there is nothing to round away
	new minute = ((unixtime - 1577836800) / 60) * rate10 / 10;
	new Float:month = Wx_Month(unixtime, south);
	new Float:wet = Wx_WetOf(zone, month);
	new Float:u = Wx_Even(seed, 10, minute);

	new Float:hour = float((unixtime / 60) % 1440) / 60.0 + longitude / 15.0;
	new Float:day = Wx_Cos((hour - 15.0) * 0.2617994);   // 1 in the afternoon, -1 before the morning
	new Float:cloudshare = wet * 1.2 + 0.04;
	new Float:cover = Wx_Smooth(1.0 - wet - cloudshare * 1.4, 1.0 - wet, u);

	new Float:warm = Wx_TempOf(zone, month);
	warm = warm + float(WX_DAYSWING[zone]) * day * (1.0 - 0.6 * cover);
	warm = warm + float(WX_TEMPSWING[zone]) * (Wx_Noise(seed, 20, minute, 2880) * 0.75 + Wx_Noise(seed, 21, minute, 600) * 0.35);
	new temp = floatround(warm, floatround_floor);

	new Float:wind = 0.5 + 0.5 * Wx_Noise(seed, 30, minute, 420);
	wind = wind * wind * 0.75;
	new Float:dir = Wx_Noise(seed, 31, minute, 1300) + 0.15 * Wx_Noise(seed, 32, minute, 90);

	new kind = WX_CLEAR;
	new Float:strength = 0.0;
	new thunder = 0;

	if (u >= 1.0 - wet)
	{
		new Float:e = (u - (1.0 - wet)) / wet;       // 0 to 1: how far into it
		if (temp <= 0)
		{
			if (e > 0.80)
			{
				kind = WX_BLIZZARD;
				wind = wind + 0.55;
				strength = 0.8 + e * 0.2;
			}
			else if (e > 0.35)
			{
				kind = WX_SNOW;
				wind = wind + 0.1;
				strength = 0.35 + e * 0.45;
			}
			else
			{
				kind = WX_SNOWLIGHT;
				strength = 0.1 + e * 0.6;
			}
		}
		else if (e > 0.80)
		{
			kind = WX_STORM;
			wind = wind + 0.35;
			strength = 0.75 + e * 0.25;
			if (temp >= 11)
			{
				thunder = 1;
			}
		}
		else if (e > 0.35)
		{
			kind = WX_RAIN;
			wind = wind + 0.1;
			strength = 0.35 + e * 0.4;
		}
		else
		{
			kind = WX_DRIZZLE;
			strength = 0.1 + e * 0.6;
		}
		cover = 1.0;
	}
	else if (cover > 0.5)
	{
		kind = WX_OVERCAST;
	}

	// fog: still, damp, cool, and at its most before and after sunrise
	if (kind <= WX_OVERCAST && wet >= 0.08 && temp >= -6 && temp <= 13)
	{
		new Float:damp = Wx_Noise(seed, 40, minute, 300) * 0.5 + 0.5 - wind * 0.35 - day * 0.12;
		if (damp > 0.80)
		{
			kind = WX_FOG;
			if (cover < 0.7)
			{
				cover = 0.7;
			}
		}
	}

	out[WXO_KIND] = kind;
	out[WXO_STRENGTH] = Wx_Byte(strength);
	out[WXO_COVER] = Wx_Byte(cover);
	out[WXO_FOG] = Wx_Byte(Wx_FogOf(kind, strength, cover, temp));
	out[WXO_TEMP] = temp;
	out[WXO_WIND] = Wx_Byte(wind);
	out[WXO_WINDDIR] = floatround((dir + 2.0) * 128.0, floatround_floor) & 255;
	out[WXO_THUNDER] = thunder;
	out[WXO_TINT] = 0;
}

// What lies on the ground after `minutes` more of this weather, 0 to 1 each: snow is full after about 25 minutes of a blizzard and goes
// in the warmth or under rain; water is full after a few minutes of hard rain and dries faster when it is warm and clear.
// `fade`: how many times as fast as that the snow melts and the water dries; 0, they stay.
stock Wx_Ground(const w[WXO_SIZE], Float:minutes, Float:fade, &Float:snow, &Float:wet)
{
	new Float:strength = float(w[WXO_STRENGTH]) / 255.0;
	new Float:temp = float(w[WXO_TEMP]);
	new Float:melt = 0.0;
	if (w[WXO_KIND] >= WX_SNOWLIGHT && w[WXO_KIND] <= WX_BLIZZARD)
	{
		snow = snow + strength * minutes / 25.0;
	}
	else if (temp > 0.0)
	{
		melt = 0.006 + temp * 0.005;
		if ((w[WXO_KIND] >= WX_DRIZZLE && w[WXO_KIND] <= WX_STORM) || w[WXO_KIND] == WX_ACIDRAIN)
		{
			melt = melt + strength * 0.06;
		}
	}
	else
	{
		melt = 0.001;
	}
	melt = melt * fade;
	if (melt * minutes > snow)
	{
		melt = snow / minutes;
	}
	snow = Wx_Clamp(snow - melt * minutes, 0.0, 1.0);

	new Float:target = 0.0;
	new Float:pace = 0.0;
	if ((w[WXO_KIND] >= WX_DRIZZLE && w[WXO_KIND] <= WX_STORM) || w[WXO_KIND] == WX_ACIDRAIN)
	{
		target = Wx_Clamp(0.35 + strength * 0.75, 0.0, 1.0);
		pace = 0.06 + strength * 0.16;
	}
	if (wet < target)
	{
		wet = Wx_Clamp(wet + pace * minutes, 0.0, target);
	}
	else
	{
		new Float:dry = 0.012 + Wx_Clamp(temp, 0.0, 35.0) * 0.0016 * (1.0 - 0.6 * float(w[WXO_COVER]) / 255.0);
		if (w[WXO_KIND] == WX_SANDSTORM)
		{
			dry = dry + 0.05 * strength;
		}
		wet = Wx_Clamp(wet - dry * fade * minutes, target, 1.0);
	}
	if (melt > 0.004 * fade && wet < 0.6)
	{
		wet = Wx_Clamp(wet + melt * minutes * 1.5, 0.0, 0.6);
	}
}

// The weather made to be one kind: by the operator, or because the map has that kind of its own. The wind and, where it
// fits, the temperature stay what they were.
stock Wx_Make(kind, out[WXO_SIZE])
{
	new Float:strength = 0.0;
	new Float:cover = 1.0;
	new temp = out[WXO_TEMP];
	new wind = out[WXO_WIND];
	new thunder = 0;

	if (kind == WX_CLEAR)
	{
		cover = 0.0;
	}
	else if (kind == WX_DRIZZLE || kind == WX_SNOWLIGHT)
	{
		strength = 0.25;
	}
	else if (kind == WX_RAIN || kind == WX_SNOW || kind == WX_ACIDRAIN)
	{
		strength = 0.6;
	}
	else if (kind == WX_STORM)
	{
		strength = 1.0;
		thunder = 1;
		if (wind < 110)
		{
			wind = 110;
		}
	}
	else if (kind == WX_BLIZZARD)
	{
		strength = 1.0;
		if (wind < 180)
		{
			wind = 180;
		}
	}
	else if (kind == WX_SANDSTORM)
	{
		strength = 1.0;
		if (wind < 215)
		{
			wind = 215;
		}
	}

	if (kind >= WX_SNOWLIGHT && kind <= WX_BLIZZARD)
	{
		if (temp > -2)
		{
			temp = -2;
		}
	}
	else if (((kind >= WX_DRIZZLE && kind <= WX_STORM) || kind == WX_ACIDRAIN) && temp < 3)
	{
		temp = 3;
	}

	out[WXO_KIND] = kind;
	out[WXO_STRENGTH] = Wx_Byte(strength);
	out[WXO_COVER] = Wx_Byte(cover);
	out[WXO_FOG] = Wx_Byte(Wx_FogOf(kind, strength, cover, temp));
	out[WXO_TEMP] = temp;
	out[WXO_WIND] = wind;
	out[WXO_THUNDER] = thunder;
	out[WXO_TINT] = 0;
	if (kind == WX_SANDSTORM)
	{
		out[WXO_TINT] = WX_TINT_SAND;
	}
	if (kind == WX_ACIDRAIN)
	{
		out[WXO_TINT] = WX_TINT_ACID;
	}
}

// The weather Wx_At gave, on a map that has sandstorms. No rain, no snow and no closed clouds: the sky is clear, hazy with sand when there is some wind. In
// every two hours a front may pass: while the wind is strong (the same wind as Wx_At's, which turns over hours) it is a storm of 16 to 60 minutes, hardest in its
// middle. The warmer and the drier the month, the more fronts there are. None while it would rain or snow elsewhere.
stock Wx_Sand(zone, south, unixtime, rate10, seed, out[WXO_SIZE])
{
	new minute = ((unixtime - 1577836800) / 60) * rate10 / 10;
	new Float:month = Wx_Month(unixtime, south);
	new Float:windy = 0.5 + 0.5 * Wx_Noise(seed, 30, minute, 420);
	new cell = minute / 120;
	new Float:wide = 8.0 + 22.0 * Wx_Rand(seed, 51, cell);             // half of its minutes
	new Float:middle = 35.0 + 50.0 * Wx_Rand(seed, 52, cell);
	new Float:off = (float(minute % 120) - middle) / wide;             // -1 to 1 while it passes
	new Float:season = Wx_Smooth(-5.0, 25.0, Wx_TempOf(zone, month)) * (1.0 - Wx_Clamp(Wx_WetOf(zone, month) * 2.0, 0.0, 0.6));
	new Float:strength = 0.0;

	if (out[WXO_KIND] < WX_DRIZZLE && windy > 0.60 && off > -1.0 && off < 1.0 && Wx_Rand(seed, 50, cell) < 0.20 + 0.35 * season)
	{
		strength = 1.0 - off * off;
		if ((windy - 0.60) / 0.15 < strength)
		{
			strength = (windy - 0.60) / 0.15;
		}
		strength = 0.45 + 0.55 * Wx_Smooth(0.0, 0.8, strength);
		Wx_Make(WX_SANDSTORM, out);
		out[WXO_STRENGTH] = Wx_Byte(strength);
		out[WXO_WIND] = Wx_Byte(0.70 + 0.30 * strength);
		out[WXO_FOG] = Wx_Byte(Wx_FogOf(WX_SANDSTORM, strength, 1.0, 20));
	}
	else
	{
		out[WXO_KIND] = WX_CLEAR;
		out[WXO_STRENGTH] = 0;
		out[WXO_COVER] = out[WXO_COVER] * 35 / 100;
		out[WXO_FOG] = Wx_Byte(0.22 * Wx_Smooth(0.35, 0.70, windy));
		out[WXO_THUNDER] = 0;
		out[WXO_TINT] = WX_TINT_SAND;
	}
}

// A map with rain (or snow) of its own: the weather is of that sort whatever the season, and as hard as it would be.
stock Wx_Hold(hold, out[WXO_SIZE])
{
	new kind = out[WXO_KIND];
	if (hold == WX_HOLD_RAIN && (kind < WX_DRIZZLE || kind > WX_STORM) && kind != WX_ACIDRAIN)
	{
		if (kind >= WX_SNOWLIGHT && kind <= WX_BLIZZARD)
		{
			Wx_Make(kind - 3, out);
		}
		else
		{
			Wx_Make(WX_RAIN, out);
		}
	}
	else if (hold == WX_HOLD_SNOW && (kind < WX_SNOWLIGHT || kind > WX_BLIZZARD))
	{
		if (kind >= WX_DRIZZLE && kind <= WX_STORM)
		{
			Wx_Make(kind + 3, out);
		}
		else if (kind == WX_ACIDRAIN)
		{
			Wx_Make(WX_SNOW, out);
		}
		else
		{
			Wx_Make(WX_SNOW, out);
		}
	}
}
