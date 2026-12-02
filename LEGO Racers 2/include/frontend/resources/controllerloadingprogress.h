#ifndef LR2_CONTROLLERLOADINGPROGRESS_H
#define LR2_CONTROLLERLOADINGPROGRESS_H

#include "decomp.h"
#include "types.h"
#include "math/floatpair.h"

#include <stddef.h>

struct GlobalOverlaySprite;
struct ControllerLoadingProgress {
	void* ConstructControllerSelectionState();
	void InitializeControllerSelectionProgress(LegoU32 p_frontend);
	void FinalizeControllerSelectionProgress();
	void UpdateControllerLoadingEqualizerBar(LegoS32 p_index, LegoFloat p_value);
	void AdvanceControllerLoadingEqualizer(LegoFloat p_delta);
	void CreateControllerLoadingSprites();
	void UpdateControllerLoadingSprites();
	LegoU32 m_active;
	LegoS32 m_mode;
	LegoFloat m_progress;
	LegoFloat m_elapsed;
	LegoFloat m_lastUpdate;
	LegoFloat m_targets[5];
	LegoFloat m_values[5];
	LegoFloat m_velocities[5];
	GlobalOverlaySprite* m_sprites[18];
};
DECOMP_SIZE_ASSERT(ControllerLoadingProgress, 0x98);
DECOMP_STATIC_ASSERT(offsetof(ControllerLoadingProgress, m_targets) == 0x14);
DECOMP_STATIC_ASSERT(offsetof(ControllerLoadingProgress, m_values) == 0x28);
DECOMP_STATIC_ASSERT(offsetof(ControllerLoadingProgress, m_velocities) == 0x3c);
DECOMP_STATIC_ASSERT(offsetof(ControllerLoadingProgress, m_sprites) == 0x50);

void __fastcall UpdateControllerSelectionProgress(void*, void*, LegoU32);
void __fastcall SetControllerSelectionProgressValue(void*, void*, LegoFloat);

// The loading screen layout (controllerloadingtuning.cpp), each built by
// its own start-up routine.
extern FloatPair g_controllerLoadingWordSize;
extern FloatPair g_controllerLoadingProgressSize;
extern FloatPair g_controllerLoadingEqualizerSize;
extern FloatPair g_controllerLoadingEqualizerOrigin;
extern FloatPair g_controllerLoadingProgressOrigin;

#endif
