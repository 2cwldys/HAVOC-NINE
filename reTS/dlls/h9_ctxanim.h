// H9: contextual animations, the game library's half (h9_ctxanim.cpp).
#pragma once

void H9CtxAnim_Init();                              // GameDLLInit: the command h9_anim
void H9CtxAnim_MapStart();                          // ServerActivate
void H9CtxAnim_Leave(int slot);                     // ClientDisconnect, ClientPutInServer
void H9CtxAnim_Frame();                             // StartFrame
void H9CtxAnim_ClientCommand(edict_t* ent);         // "h9anim <kind>" from a player's game
int H9CtxAnim_Shown(int slot);                      // AddToFullPack: the kind the others see, 0 for none
