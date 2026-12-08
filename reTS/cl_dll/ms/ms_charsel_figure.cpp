// ---- MS character screen: a figure's draw ---------------------------------------------------------------------------------------
// The character screen's figures (ms_charsel.h) are drawn here, by the studio renderer, as Master Sword Rebirth's CRenderChar::Render
// draws its characters (vgui_choosecharacter.cpp; Half-Life SDK license, as reTS): in front of the eye, facing it, small and near so
// that no wall of the map is ever between them and the eye. The place is taken from the view of this very frame (so a figure never
// trails the view by a frame), the model is turned and shrunk by its rotation matrix, and its light is its own: a key light from above
// and behind the eye, given back its length so the shrunk bones light it as a full-size model (the bones' rotations carry the scale,
// and Xash3D turns the light into each bone's space through them), and the light of the map at the eye left out, so that a figure
// looks the same in a dark corridor as in the sun. The gun is the p_ model on the figure's bones, as a player's weapon model is
// (StudioDrawPlayer).

#include "hud.h"
#include "cl_util.h"
#include "const.h"
#include "com_model.h"
#include "studio.h"
#include "entity_state.h"
#include "cl_entity.h"
#include "dlight.h"
#include "triangleapi.h"
#include <math.h>
#include <string.h>
#include "studio_util.h"
#include "r_studioint.h"
#include "StudioModelRenderer.h"
#include "ms_charsel.h"

extern engine_studio_api_t IEngineStudio;

bool CStudioModelRenderer::StudioDrawMSFigure(int flags)
{
	m_pCurrentEntity = IEngineStudio.GetCurrentEntity();
	MSCharSelPose pose;
	if (!MSCharSel_FigurePose(m_pCurrentEntity, pose) || pose.scale <= 0.0f)
		return false;
	if ((flags & STUDIO_RENDER) == 0)
		return true; // no studio events and no attachments for a figure

	IEngineStudio.GetTimes(&m_nFrameCount, &m_clTime, &m_clOldTime);
	IEngineStudio.GetViewInfo(m_vRenderOrigin, m_vUp, m_vRight, m_vNormal);
	IEngineStudio.GetAliasScale(&m_fSoftwareXScale, &m_fSoftwareYScale);
	m_pPlayerInfo = NULL;

	m_pRenderModel = m_pCurrentEntity->model;
	if (m_pRenderModel == NULL)
		return false;
	m_pStudioHeader = (studiohdr_t*)IEngineStudio.Mod_Extradata(m_pRenderModel);
	if (m_pStudioHeader == NULL || m_pStudioHeader->numbodyparts == 0)
		return false;
	IEngineStudio.StudioSetHeader(m_pStudioHeader);
	IEngineStudio.SetRenderModel(m_pRenderModel);

	// The figure's axes: facing the eye (its forward the view's back), turned by its yaw about the view's up. A studio model's
	// matrix holds forward, left and up in its columns (AngleMatrix); a figure facing the eye has its left on the eye's right.
	const float a = pose.yaw * (float)(M_PI / 180.0);
	const float ca = cosf(a), sa = sinf(a);
	float fwd[3], left[3], org[3];
	for (int i = 0; i < 3; i++)
	{
		fwd[i] = -m_vNormal[i] * ca + m_vRight[i] * sa;
		left[i] = m_vRight[i] * ca + m_vNormal[i] * sa;
		org[i] = m_vRenderOrigin[i] + m_vNormal[i] * pose.dist + m_vRight[i] * pose.right + m_vUp[i] * pose.up;
	}
	for (int i = 0; i < 3; i++)
	{
		(*m_protationmatrix)[i][0] = fwd[i] * pose.scale;
		(*m_protationmatrix)[i][1] = left[i] * pose.scale;
		(*m_protationmatrix)[i][2] = m_vUp[i] * pose.scale;
		(*m_protationmatrix)[i][3] = org[i];
		m_pCurrentEntity->origin[i] = org[i];
		m_pCurrentEntity->curstate.origin[i] = org[i];
	}

	const bool interp = m_fDoInterp;
	m_fDoInterp = true; // the frame follows the clock (StudioEstimateFrame), and a new animation blends from the last
	StudioSetupBones();
	m_fDoInterp = interp;
	StudioSaveBones();

	(*m_pModelsDrawn)++;
	(*m_pStudioModelCount)++; // render data cache cookie

	alight_t lighting;
	Vector dir;
	lighting.plightvec = dir;
	IEngineStudio.StudioDynamicLight(m_pCurrentEntity, &lighting);
	IEngineStudio.StudioEntityLight(&lighting);
	lighting.ambientlight = (int)pose.ambient;
	lighting.shadelight = (int)pose.shade;
	lighting.color = Vector(1.0f, 1.0f, 1.0f);
	if (pose.ghost)
		lighting.color = Vector(0.62f, 0.48f, 1.0f);
	// the key light travels down, away from the eye and a little to its left; its length undoes the scale in the bones
	float key[3], len = 0.0f;
	for (int i = 0; i < 3; i++)
	{
		key[i] = m_vNormal[i] * 0.55f - m_vUp[i] * 0.75f - m_vRight[i] * 0.35f;
		len += key[i] * key[i];
	}
	len = sqrtf(len);
	for (int i = 0; i < 3; i++)
		dir[i] = key[i] / (len * pose.scale);
	IEngineStudio.StudioSetupLighting(&lighting);
	IEngineStudio.StudioSetRemapColors(0, 0);

	if (pose.ghost) // an empty slot: the shape alone, as a shell of violet light
	{
		const entity_state_t keep = m_pCurrentEntity->curstate;
		m_pCurrentEntity->curstate.renderfx = kRenderFxGlowShell;
		m_pCurrentEntity->curstate.renderamt = 12;
		m_pCurrentEntity->curstate.rendercolor.r = 96;
		m_pCurrentEntity->curstate.rendercolor.g = 72;
		m_pCurrentEntity->curstate.rendercolor.b = 170;
		IEngineStudio.SetChromeOrigin();
		IEngineStudio.SetForceFaceFlags(STUDIO_NF_CHROME);
		gEngfuncs.pTriAPI->SpriteTexture(m_pChromeSprite, 0);
		StudioRenderFinal();
		IEngineStudio.SetForceFaceFlags(0);
		m_pCurrentEntity->curstate = keep;
		return true;
	}
	StudioRenderModel();

	if (pose.gun != NULL)
	{
		studiohdr_t* gunHeader = (studiohdr_t*)IEngineStudio.Mod_Extradata(pose.gun);
		if (gunHeader != NULL && gunHeader->numbodyparts != 0)
		{
			cl_entity_t saveent = *m_pCurrentEntity;
			m_pCurrentEntity->curstate.sequence = 0; // the gun's own (a p_ model has the one); the figure's is put back below
			m_pStudioHeader = gunHeader;
			IEngineStudio.StudioSetHeader(m_pStudioHeader);
			StudioMergeBones(pose.gun);
			IEngineStudio.StudioSetupLighting(&lighting);
			StudioRenderModel();
			*m_pCurrentEntity = saveent;
		}
	}
	return true;
}
// ---- end MS character screen: a figure's draw ------------------------------------------------------------------------------------
