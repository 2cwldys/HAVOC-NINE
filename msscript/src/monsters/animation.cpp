/***
*
*	Copyright (c) 1999, 2000 Valve LLC. All rights reserved.
*	
*	This product contains software technology licensed from Id 
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc. 
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef MSC_PRELUDE
#define BOOL bool
#else
typedef bool BOOL;
#endif

// hack into header files that we can ship
typedef int qboolean;
typedef unsigned char byte;
#ifndef MSSCRIPT // msscript: the SDK headers are in include/sdk
#include "../utils/common/mathlib.h"
#else
#include <math.h>
#include "mathlib.h"
#endif
#include "const.h"

#include "progdefs.h"
#include "edict.h"
#include "eiface.h"

#include "studio.h"

#ifndef MSSCRIPT // msscript: the same header (include/sdk/studio.h, above)
#include "../engine/studio.h"
#endif

#ifndef ACTIVITY_H
#include "activity.h"
#endif

#include "activitymap.h"

#ifndef ANIMATION_H
#include "animation.h"
#endif

#ifndef SCRIPTEVENT_H
#include "scriptevent.h"
#endif

#ifndef ENGINECALLBACK_H
#include "enginecallback.h"
#endif

extern globalvars_t *gpGlobals;

#pragma warning(disable : 4244)

// msscript: a sequence's description, or NULL when the header is not a studio model's or the number is out of its table. A monster's
// pev->sequence can be -1 (a LookupActivity or LookupSequence that found nothing, assigned unchecked; a script's setprop sequence),
// and the stock checks rejected only numbers past the end: -1 read the bytes before the table as a description and crashed in
// GetAnimationEvent (2026-12-19, a guided acid ball killed by a bullet; docs\PITFALLS.txt, 3).
#ifndef IDSTUDIOHEADER
#define IDSTUDIOHEADER (('T' << 24) + ('S' << 16) + ('D' << 8) + 'I') // "IDST"
#endif
static mstudioseqdesc_t *SeqDesc(studiohdr_t *pstudiohdr, int sequence)
{
	if (!pstudiohdr || pstudiohdr->id != IDSTUDIOHEADER || sequence < 0 || sequence >= pstudiohdr->numseq || pstudiohdr->seqindex <= 0 ||
		pstudiohdr->seqindex + (sequence + 1) * (int)sizeof(mstudioseqdesc_t) > pstudiohdr->length)
		return NULL;
	return (mstudioseqdesc_t *)((byte *)pstudiohdr + pstudiohdr->seqindex) + sequence;
}

int ExtractBbox(void *pmodel, int sequence, float *mins, float *maxs)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	mstudioseqdesc_t *pseqdesc = SeqDesc(pstudiohdr, sequence);
	if (!pseqdesc)
		return 0;
	pseqdesc -= sequence; // the table, as the stock code indexes it below

	mins[0] = pseqdesc[sequence].bbmin[0];
	mins[1] = pseqdesc[sequence].bbmin[1];
	mins[2] = pseqdesc[sequence].bbmin[2];

	maxs[0] = pseqdesc[sequence].bbmax[0];
	maxs[1] = pseqdesc[sequence].bbmax[1];
	maxs[2] = pseqdesc[sequence].bbmax[2];

	return 1;
}

int LookupActivity(void *pmodel, entvars_t *pev, int activity)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	if (!pstudiohdr)
		return 0;

	mstudioseqdesc_t *pseqdesc;

	pseqdesc = (mstudioseqdesc_t *)((byte *)pstudiohdr + pstudiohdr->seqindex);

	int weighttotal = 0;
	int seq = ACTIVITY_NOT_AVAILABLE;
	for (int i = 0; i < pstudiohdr->numseq; i++)
	{
		if (pseqdesc[i].activity == activity)
		{
			weighttotal += pseqdesc[i].actweight;
			if (!weighttotal || RANDOM_LONG(0, weighttotal - 1) < pseqdesc[i].actweight)
				seq = i;
		}
	}

	return seq;
}

int LookupActivityHeaviest(void *pmodel, entvars_t *pev, int activity)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	if (!pstudiohdr)
		return 0;

	mstudioseqdesc_t *pseqdesc;

	pseqdesc = (mstudioseqdesc_t *)((byte *)pstudiohdr + pstudiohdr->seqindex);

	int weight = 0;
	int seq = ACTIVITY_NOT_AVAILABLE;
	for (int i = 0; i < pstudiohdr->numseq; i++)
	{
		if (pseqdesc[i].activity == activity)
		{
			if (pseqdesc[i].actweight > weight)
			{
				weight = pseqdesc[i].actweight;
				seq = i;
			}
		}
	}

	return seq;
}

void GetEyePosition(void *pmodel, float *vecEyePosition)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;

	if (!pstudiohdr)
	{
		ALERT(at_console, "GetEyePosition() Can't get pstudiohdr ptr!\n");
		return;
	}

	VectorCopy(pstudiohdr->eyeposition, vecEyePosition);
}

int LookupSequence(void *pmodel, const char *label)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	if (!pstudiohdr)
		return 0;

	mstudioseqdesc_t *pseqdesc;

	pseqdesc = (mstudioseqdesc_t *)((byte *)pstudiohdr + pstudiohdr->seqindex);

	for (int i = 0; i < pstudiohdr->numseq; i++)
	{
		if (stricmp(pseqdesc[i].label, label) == 0)
			return i;
	}

	return -1;
}
//Thothie JUN2007b - need a way to pull the string of the current animation
//- meh, screw it, going to set animation indexes in scripts when they are played instead
/*char LookupSequenceName( void *pmodel, const int *inseqindex )
{
	studiohdr_t *pstudiohdr;
	
	pstudiohdr = (studiohdr_t *)pmodel;
	if (! pstudiohdr)
		return 0;

	mstudioseqdesc_t	*pseqdesc;
	
	pseqdesc = (mstudioseqdesc_t *)((byte *)pstudiohdr + pstudiohdr->seqindex);

	return STRING(pseqdesc[inseqindex].label);

	return -1;
}*/

int IsSoundEvent(int eventNumber)
{
	//Thothie APR2010_19 - MSC doesn't use sound anim events, so don't waste time tripping the system for them
	/*
	if ( eventNumber == SCRIPT_EVENT_SOUND || eventNumber == SCRIPT_EVENT_SOUND_VOICE )
		return 1;
	*/
	return 0;
}

void SequencePrecache(void *pmodel, const char *pSequenceName)
{
	int index = LookupSequence(pmodel, pSequenceName);
	if (index >= 0)
	{
		studiohdr_t *pstudiohdr;

		pstudiohdr = (studiohdr_t *)pmodel;
		if (!pstudiohdr || index >= pstudiohdr->numseq)
			return;

		mstudioseqdesc_t *pseqdesc;
		mstudioevent_t *pevent;

		pseqdesc = (mstudioseqdesc_t *)((byte *)pstudiohdr + pstudiohdr->seqindex) + index;
		pevent = (mstudioevent_t *)((byte *)pstudiohdr + pseqdesc->eventindex);

		for (int i = 0; i < pseqdesc->numevents; i++)
		{
			// Don't send client-side events to the server AI
			if (pevent[i].event >= EVENT_CLIENT)
				continue;

			// UNDONE: Add a callback to check to see if a sound is precached yet and don't allocate a copy
			// of it's name if it is.
			// Thothie APR2010_19 - don't bother with this if we ain't gonna use it
			/*
			if ( IsSoundEvent( pevent[i].event ) )
			{
				if ( !strlen(pevent[i].options) )
				{
					ALERT( at_error, "Bad sound event %d in sequence %s :: %s (sound is \"%s\")\n", pevent[i].event, pstudiohdr->name, pSequenceName, pevent[i].options );
				}

				PRECACHE_SOUND( (char *)(gpGlobals->pStringBase + ALLOC_STRING(pevent[i].options) ) );
			}
			*/
		}
	}
}

void GetSequenceInfo(void *pmodel, entvars_t *pev, float *pflFrameRate, float *pflGroundSpeed)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	if (!pstudiohdr)
		return;

	mstudioseqdesc_t *pseqdesc = SeqDesc(pstudiohdr, (int)pev->sequence);

	if (!pseqdesc)
	{
		*pflFrameRate = 0.0;
		*pflGroundSpeed = 0.0;
		return;
	}

	if (pseqdesc->numframes > 1)
	{
		*pflFrameRate = 256 * pseqdesc->fps / (pseqdesc->numframes - 1);
		*pflGroundSpeed = sqrt(pseqdesc->linearmovement[0] * pseqdesc->linearmovement[0] + pseqdesc->linearmovement[1] * pseqdesc->linearmovement[1] + pseqdesc->linearmovement[2] * pseqdesc->linearmovement[2]);
		*pflGroundSpeed = *pflGroundSpeed * pseqdesc->fps / (pseqdesc->numframes - 1);
	}
	else
	{
		*pflFrameRate = 256.0;
		*pflGroundSpeed = 0.0;
	}
}

int GetSequenceFlags(void *pmodel, entvars_t *pev)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	mstudioseqdesc_t *pseqdesc = SeqDesc(pstudiohdr, (int)pev->sequence);
	if (!pseqdesc)
		return 0;

	return pseqdesc->flags;
}

int GetAnimationEvent(void *pmodel, entvars_t *pev, MonsterEvent_t *pMonsterEvent, float flStart, float flEnd, int index)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	mstudioseqdesc_t *pseqdesc = SeqDesc(pstudiohdr, (int)pev->sequence);
	if (!pseqdesc || !pMonsterEvent)
		return 0;

	// msscript: the events must lie inside the model, and the index inside the events
	if (pseqdesc->numevents <= 0 || index < 0 || index > pseqdesc->numevents || pseqdesc->eventindex <= 0 ||
		pseqdesc->eventindex + pseqdesc->numevents * (int)sizeof(mstudioevent_t) > pstudiohdr->length)
		return 0;

	mstudioevent_t *pevent = (mstudioevent_t *)((byte *)pstudiohdr + pseqdesc->eventindex);

	if (pseqdesc->numframes > 1)
	{
		flStart *= (pseqdesc->numframes - 1) / 256.0;
		flEnd *= (pseqdesc->numframes - 1) / 256.0;
	}
	else
	{
		flStart = 0;
		flEnd = 1.0;
	}

	for (; index < pseqdesc->numevents; index++)
	{
		// Don't send client-side events to the server AI
		if (pevent[index].event >= EVENT_CLIENT)
			continue;

		if ((pevent[index].frame >= flStart && pevent[index].frame < flEnd) ||
			((pseqdesc->flags & STUDIO_LOOPING) && flEnd >= pseqdesc->numframes - 1 && pevent[index].frame < flEnd - pseqdesc->numframes + 1))
		{
			pMonsterEvent->event = pevent[index].event;
			pMonsterEvent->options = pevent[index].options;
			return index + 1;
		}
	}
	return 0;
}

float SetController(void *pmodel, entvars_t *pev, int iController, float flValue)
{
	int i;
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	if (!pstudiohdr)
		return flValue;

	mstudiobonecontroller_t *pbonecontroller = (mstudiobonecontroller_t *)((byte *)pstudiohdr + pstudiohdr->bonecontrollerindex);

	// find first controller that matches the index
	for (i = 0; i < pstudiohdr->numbonecontrollers; i++, pbonecontroller++)
	{
		if (pbonecontroller->index == iController)
			break;
	}
	if (i >= pstudiohdr->numbonecontrollers)
		return flValue;

	// wrap 0..360 if it's a rotational controller

	if (pbonecontroller->type & (STUDIO_XR | STUDIO_YR | STUDIO_ZR))
	{
		// ugly hack, invert value if end < start
		if (pbonecontroller->end < pbonecontroller->start)
			flValue = -flValue;

		// does the controller not wrap?
		if (pbonecontroller->start + 359.0 >= pbonecontroller->end)
		{
			if (flValue > ((pbonecontroller->start + pbonecontroller->end) / 2.0) + 180)
				flValue = flValue - 360;
			if (flValue < ((pbonecontroller->start + pbonecontroller->end) / 2.0) - 180)
				flValue = flValue + 360;
		}
		else
		{
			if (flValue > 360)
				flValue = flValue - (int)(flValue / 360.0) * 360.0;
			else if (flValue < 0)
				flValue = flValue + (int)((flValue / -360.0) + 1) * 360.0;
		}
	}

	int setting = 255 * (flValue - pbonecontroller->start) / (pbonecontroller->end - pbonecontroller->start);

	if (setting < 0)
		setting = 0;
	if (setting > 255)
		setting = 255;
	pev->controller[iController] = setting;

	return setting * (1.0 / 255.0) * (pbonecontroller->end - pbonecontroller->start) + pbonecontroller->start;
}

float SetBlending(void *pmodel, entvars_t *pev, int iBlender, float flValue)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	mstudioseqdesc_t *pseqdesc = SeqDesc(pstudiohdr, (int)pev->sequence);
	if (!pseqdesc)
		return flValue;

	if (pseqdesc->blendtype[iBlender] == 0)
		return flValue;

	if (pseqdesc->blendtype[iBlender] & (STUDIO_XR | STUDIO_YR | STUDIO_ZR))
	{
		// ugly hack, invert value if end < start
		if (pseqdesc->blendend[iBlender] < pseqdesc->blendstart[iBlender])
			flValue = -flValue;

		// does the controller not wrap?
		if (pseqdesc->blendstart[iBlender] + 359.0 >= pseqdesc->blendend[iBlender])
		{
			if (flValue > ((pseqdesc->blendstart[iBlender] + pseqdesc->blendend[iBlender]) / 2.0) + 180)
				flValue = flValue - 360;
			if (flValue < ((pseqdesc->blendstart[iBlender] + pseqdesc->blendend[iBlender]) / 2.0) - 180)
				flValue = flValue + 360;
		}
	}

	int setting = 255 * (flValue - pseqdesc->blendstart[iBlender]) / (pseqdesc->blendend[iBlender] - pseqdesc->blendstart[iBlender]);

	if (setting < 0)
		setting = 0;
	if (setting > 255)
		setting = 255;

	pev->blending[iBlender] = setting;

	return setting * (1.0 / 255.0) * (pseqdesc->blendend[iBlender] - pseqdesc->blendstart[iBlender]) + pseqdesc->blendstart[iBlender];
}

int FindTransition(void *pmodel, int iEndingAnim, int iGoalAnim, int *piDir)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	if (!pstudiohdr)
		return iGoalAnim;

	mstudioseqdesc_t *pseqdesc;
	pseqdesc = (mstudioseqdesc_t *)((byte *)pstudiohdr + pstudiohdr->seqindex);

	// bail if we're going to or from a node 0
	if (pseqdesc[iEndingAnim].entrynode == 0 || pseqdesc[iGoalAnim].entrynode == 0)
	{
		return iGoalAnim;
	}

	int iEndNode;

	// ALERT( at_console, "from %d to %d: ", pEndNode->iEndNode, pGoalNode->iStartNode );

	if (*piDir > 0)
	{
		iEndNode = pseqdesc[iEndingAnim].exitnode;
	}
	else
	{
		iEndNode = pseqdesc[iEndingAnim].entrynode;
	}

	if (iEndNode == pseqdesc[iGoalAnim].entrynode)
	{
		*piDir = 1;
		return iGoalAnim;
	}

	byte *pTransition = ((byte *)pstudiohdr + pstudiohdr->transitionindex);

	int iInternNode = pTransition[(iEndNode - 1) * pstudiohdr->numtransitions + (pseqdesc[iGoalAnim].entrynode - 1)];

	if (iInternNode == 0)
		return iGoalAnim;

	int i;

	// look for someone going
	for (i = 0; i < pstudiohdr->numseq; i++)
	{
		if (pseqdesc[i].entrynode == iEndNode && pseqdesc[i].exitnode == iInternNode)
		{
			*piDir = 1;
			return i;
		}
		if (pseqdesc[i].nodeflags)
		{
			if (pseqdesc[i].exitnode == iEndNode && pseqdesc[i].entrynode == iInternNode)
			{
				*piDir = -1;
				return i;
			}
		}
	}

	ALERT(at_console, "error in transition graph");
	return iGoalAnim;
}

void SetBodygroup(void *pmodel, entvars_t *pev, int iGroup, int iValue)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	if (!pstudiohdr)
		return;

	// msscript: a group past the last (Classic's test let iGroup == numbodyparts read past the table) or a submodel the
	// group does not have is ignored, so a script's setmodelbody for Classic's model leaves a re-skin with fewer bodies as it is
	if (iGroup < 0 || iGroup >= pstudiohdr->numbodyparts)
		return;

	mstudiobodyparts_t *pbodypart = (mstudiobodyparts_t *)((byte *)pstudiohdr + pstudiohdr->bodypartindex) + iGroup;

	if (iValue < 0 || iValue >= pbodypart->nummodels || pbodypart->base <= 0)
		return;

	int iCurrent = (pev->body / pbodypart->base) % pbodypart->nummodels;

	pev->body = (pev->body - (iCurrent * pbodypart->base) + (iValue * pbodypart->base));
}

int GetBodygroup(void *pmodel, entvars_t *pev, int iGroup)
{
	studiohdr_t *pstudiohdr;

	pstudiohdr = (studiohdr_t *)pmodel;
	if (!pstudiohdr)
		return 0;

	if (iGroup < 0 || iGroup >= pstudiohdr->numbodyparts) // msscript: was >, one past the table
		return 0;

	mstudiobodyparts_t *pbodypart = (mstudiobodyparts_t *)((byte *)pstudiohdr + pstudiohdr->bodypartindex) + iGroup;

	if (pbodypart->nummodels <= 1 || pbodypart->base <= 0)
		return 0;

	int iCurrent = (pev->body / pbodypart->base) % pbodypart->nummodels;

	return iCurrent;
}

// msscript: the sequence checks above, on a model made in memory (selftest.h runs it: msharness --selftest, test/hitmath.mjs). The
// description before the table's start is made to look valid, as the bytes there can: the stock code took sequence -1 as it.
void MSAnim_SelfTest(void (*Check)(bool Ok, const char *pszWhat))
{
	static union
	{
		studiohdr_t h;
		byte b[4096];
	} m;
	memset(&m, 0, sizeof(m));
	const int EVENTS = 2048;
	m.h.id = IDSTUDIOHEADER;
	m.h.length = sizeof(m);
	m.h.numseq = 1;
	m.h.seqindex = 512 + sizeof(mstudioseqdesc_t);
	mstudioseqdesc_t *pBefore = (mstudioseqdesc_t *)(m.b + 512), *pSeq0 = pBefore + 1;
	mstudioevent_t *pEvent = (mstudioevent_t *)(m.b + EVENTS);
	pEvent->frame = 0;
	pEvent->event = 1004;
	pBefore->numevents = pSeq0->numevents = 1;
	pBefore->eventindex = pSeq0->eventindex = EVENTS;
	pBefore->numframes = pSeq0->numframes = 2;
	pBefore->fps = pSeq0->fps = 10;
	pBefore->flags = 1;

	entvars_t ev;
	memset(&ev, 0, sizeof(ev));
	MonsterEvent_t Event;
	float FrameRate = 1, GroundSpeed = 1, Mins[3], Maxs[3];

	ev.sequence = 0;
	Check(GetAnimationEvent(&m, &ev, &Event, 0, 255, 0) == 1 && Event.event == 1004, "anim: the model's sequence 0 gives its event");
	ev.sequence = -1;
	Check(GetAnimationEvent(&m, &ev, &Event, 0, 255, 0) == 0, "anim: sequence -1 (a death lookup that found nothing) gives no event");
	Check(GetSequenceFlags(&m, &ev) == 0, "anim: sequence -1 has no flags");
	GetSequenceInfo(&m, &ev, &FrameRate, &GroundSpeed);
	Check(FrameRate == 0 && GroundSpeed == 0, "anim: sequence -1 has no frame rate");
	Check(SetBlending(&m, &ev, 0, 7.0f) == 7.0f, "anim: sequence -1 blends nothing");
	Check(ExtractBbox(&m, -1, Mins, Maxs) == 0, "anim: sequence -1 has no box");
	ev.sequence = 1;
	Check(GetAnimationEvent(&m, &ev, &Event, 0, 255, 0) == 0, "anim: a sequence past the table gives no event");
	ev.sequence = 0;
	Check(GetAnimationEvent(&m, &ev, &Event, 0, 255, -1) == 0, "anim: event index -1 gives no event");
	pSeq0->eventindex = sizeof(m) - 4;
	Check(GetAnimationEvent(&m, &ev, &Event, 0, 255, 0) == 0, "anim: events outside the model give no event");
	pSeq0->eventindex = EVENTS;
	m.h.id = 0;
	Check(GetAnimationEvent(&m, &ev, &Event, 0, 255, 0) == 0, "anim: a header that is not a studio model's gives no event");
	Check(GetAnimationEvent(NULL, &ev, &Event, 0, 255, 0) == 0, "anim: no model gives no event");
}
