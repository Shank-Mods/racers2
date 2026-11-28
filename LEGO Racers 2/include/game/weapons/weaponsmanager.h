#ifndef LR2_WEAPONSMANAGER_H
#define LR2_WEAPONSMANAGER_H

#include "game/objects/gamemanager.h"

// An embedded helper of WeaponsManager with its own dispatch table. Two of
// them sit at +0x220 (table 0x005341b8) and +0x2f8 (table 0x005341a4); the PS2
// symbols name slot 0 of the first WeaponPickupBandRenderer::Initialise.
typedef void(__fastcall* WeaponsManagerPartSlot)(void*, void*);
struct WeaponsManagerDispatchedPart {
	// Slot 0 sets the part up and slot 4 (+0x10) shuts it down.
	const WeaponsManagerPartSlot* m_vtable;
};

// In-game owner of the weapons. Created by CreateInGameManagers and stored in
// GameController +0xac. The layout is known only as far as the constructor at
// 0x0048fdd0 and the setup routine at 0x0048fea0 show it.
struct WeaponsManager : GameObject {
	WeaponsManager(GameObjectTemplate* p_template);
	~WeaponsManager();
	void Initialize();
	void Remove();
	void CreateAllWeapons();
	void DestroyAllWeapons();

	LegoS32 m_weaponCount;                      // 0x58
	GameObject* m_weapons[0x50];                // 0x5c, extent inferred from the next known field
	LegoU32 m_unk0x19c;                         // 0x19c
	LegoU32 m_unk0x1a0[16][2];                  // 0x1a0, cleared by the setup routine
	WeaponsManagerDispatchedPart m_pickupBands; // 0x220
	undefined4 m_unk0x224;                      // 0x224
	LegoS32 m_unk0x228;                         // 0x228
	LegoS32 m_unk0x22c;                         // 0x22c
	undefined m_unk0x230[0x274 - 0x230];        // 0x230
	LegoU32 m_unk0x274;                         // 0x274
	undefined m_unk0x278[0x290 - 0x278];        // 0x278
	LegoS32 m_unk0x290;                         // 0x290
	LegoS32 m_unk0x294;                         // 0x294
	undefined m_unk0x298[0x2dc - 0x298];        // 0x298
	LegoU32 m_unk0x2dc;                         // 0x2dc
	undefined m_unk0x2e0[0x2f8 - 0x2e0];        // 0x2e0
	WeaponsManagerDispatchedPart m_unk0x2f8;    // 0x2f8
	LegoS32 m_unk0x2fc;                         // 0x2fc
	LegoS32 m_unk0x300;                         // 0x300
	undefined m_unk0x304[0x36c - 0x304];        // 0x304
	LegoU32 m_unk0x36c;                         // 0x36c
	undefined m_unk0x370[0x394 - 0x370];        // 0x370
	LegoU32 m_unk0x394;                         // 0x394
	undefined m_unk0x398[0x498 - 0x398];        // 0x398
};
DECOMP_SIZE_ASSERT(WeaponsManager, 0x498);
DECOMP_STATIC_ASSERT(offsetof(WeaponsManager, m_unk0x19c) == 0x19c);
DECOMP_STATIC_ASSERT(offsetof(WeaponsManager, m_pickupBands) == 0x220);
DECOMP_STATIC_ASSERT(offsetof(WeaponsManager, m_unk0x2f8) == 0x2f8);
DECOMP_STATIC_ASSERT(offsetof(WeaponsManager, m_unk0x394) == 0x394);

extern const GameObjectDispatchView g_weaponsManagerDispatch;

#endif // LR2_WEAPONSMANAGER_H
