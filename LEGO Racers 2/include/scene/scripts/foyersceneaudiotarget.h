#ifndef LR2_FOYERSCENEAUDIOTARGET_H
#define LR2_FOYERSCENEAUDIOTARGET_H
#include "game/objects/gamemanager.h"
extern GameObject* g_foyerSceneAudioTarget;

// The cinematic camera's spline context, or NULL (retail 0x0045b5c0).
void* __fastcall GetFoyerSceneTargetSpline(GameObject*, void*);
#endif
