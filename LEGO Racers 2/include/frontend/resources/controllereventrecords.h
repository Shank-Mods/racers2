#ifndef LR2_CONTROLLEREVENTRECORDS_H
#define LR2_CONTROLLEREVENTRECORDS_H

#include "decomp.h"
#include "types.h"

#include <stddef.h>

struct ControllerEventRecord {
	LegoS32 m_index;
	LegoFloat m_u;
	LegoFloat m_v;
	LegoFloat m_uEnd;
	LegoFloat m_vEnd;
	void SetFullRegion();
};
DECOMP_SIZE_ASSERT(ControllerEventRecord, 0x14);

// The first word is also tested as resource flags by the HUD texture loader.
// Other consumers of this large record collection remain under investigation.
// PS2 OverlayTextureManager; called ControllerEventRecordTable before round 10.
struct OverlayTextureManager {
	void* ConstructControllerEventRecords();
	void LoadMenuBoxTextures(LegoU32 p_mode);
	void LoadMenuTextures(LegoU32 p_mode);
	void LoadCharacterFaceTextures(LegoS32 p_world);
	void ReleaseControllerPauseMenuTextures(LegoU32 p_mode);
	void ReleaseSecondaryNpcPortraits(LegoS32 p_world);
	void LoadSecondaryControllerPreview(LegoU32 p_player);
	void ReleaseControllerBuilderTextures(LegoU32 p_mode);
	void ReleaseSecondaryControllerPreview(LegoU32 p_mode);
	void LoadSecondaryPortraitTexture(LegoS32 p_index);
	void LoadPlayerFaceTextures(LegoChar* p_destination, LegoS32 p_index);
	void LoadSecondaryBackGroundTextures();
	void ReleaseBackgroundTextures();
	void LoadLoadingScreenTextures(LegoS32);
	void ReleaseLoadingTextures(LegoS32);
	void ReleaseHudTextures();
	void LoadTextBoxTextures();
	void LoadSecondaryCircularThingTextures(); // 0x00436f50
	void ReleaseMenuWheelTextures(); // 0x00437350
	void LoadMouseCursorTextures();  // 0x00437380
	void ReleaseCursorTextures();    // 0x00437400
	LegoU32 m_flags;
	ControllerEventRecord m_records[280];
	LegoS32 m_firstIndex;
	LegoS32 m_secondIndex;
	// Texture coordinates of a pixel rectangle, inset by 0.49 texel. Retail
	// expands it in place until VC6's inline budget runs out (the portrait
	// and text box loaders), then calls this copy.
	// FUNCTION: LEGORACERS2 0x00434d90
	// OverlayTextureManager::SetPixelTextureRegion
	void SetPixelTextureRegion(
		LegoS32 p_left,
		LegoS32 p_top,
		LegoS32 p_right,
		LegoS32 p_bottom,
		LegoU32 p_index,
		LegoFloat p_scaleU,
		LegoFloat p_scaleV
	)
	{
		m_records[p_index].m_u = (p_left + 0.49f) * p_scaleU;
		m_records[p_index].m_v = 1.0f - (p_top + 0.49f) * p_scaleV;
		m_records[p_index].m_uEnd = (p_right - 0.49f) * p_scaleU;
		m_records[p_index].m_vEnd = 1.0f - (p_bottom - 0.49f) * p_scaleV;
	}
	// FUNCTION: LEGORACERS2 0x00434e00
	// OverlayTextureManager::SetFullTextureRegion
	void SetFullTextureRegion(LegoU32 p_index)
	{
		m_records[p_index].m_u = 0.0f;
		m_records[p_index].m_v = 1.0f;
		m_records[p_index].m_uEnd = 1.0f;
		m_records[p_index].m_vEnd = 0.0f;
	}
};
DECOMP_STATIC_ASSERT(offsetof(OverlayTextureManager, m_firstIndex) == 0x15e4);
DECOMP_SIZE_ASSERT(OverlayTextureManager, 0x15ec);

void __fastcall OverlayTextureManagerLoadHUDTextures(OverlayTextureManager*, void*, LegoU32);
void __fastcall ReleaseRaceHudTextures(OverlayTextureManager*, void*, LegoU32);

#endif
