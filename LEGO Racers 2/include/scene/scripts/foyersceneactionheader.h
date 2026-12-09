#ifndef LR2_FOYERSCENEACTIONHEADER_H
#define LR2_FOYERSCENEACTIONHEADER_H

#include "scene/scripts/foyersceneactionsbase.h"

// The base action's table (retail 0x0053335c); its update slot is pure.
extern const FoyerSceneActionDispatch g_foyerSceneActionBaseDispatch;

// The base action's constructor: the type, the event time and
// the owning scene, then the base table. Each action's constructor stores its
// own table last, as retail does; VC6 drops the base store when nothing lies
// between the two.
inline void InitializeFoyerSceneActionHeader(void* p_action, const LegoU32* p_words, LegoU32 p_type)
{
	LegoU32* words = (LegoU32*) p_action;
	words[1] = p_type;
	words[2] = p_words[1];
	words[3] = p_words[0];
	words[0] = (LegoU32) &g_foyerSceneActionBaseDispatch;
}

#endif // LR2_FOYERSCENEACTIONHEADER_H
