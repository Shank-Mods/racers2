#ifndef LR2_WEAPONSMANAGER_H
#define LR2_WEAPONSMANAGER_H

#include "game/objects/gamemanager.h"
#include "math/matrix3.h"
#include "math/vector3.h"

struct RendererDrawPacketView;
struct RendererAuxiliaryResourceRecord;

// An embedded helper of WeaponsManager with its own dispatch table. Two of
// them sit at +0x220 (table 0x005341b8) and +0x2f8 (table 0x005341a4); the PS2
// symbols name slot 0 of the first WeaponPickupBandRenderer::Initialise.
// Both tables have five slots: +0x00 set up, +0x04 update, +0x08 no-op
// (0x004038d0), +0x0c draw one pickup (queued as sorted draw kind 4 with the
// pickup) and +0x10 shut down.
typedef void(__fastcall* WeaponsManagerPartSlot)(void*, void*);
struct WeaponsManagerDispatchedPart {
	// Slot 0 sets the part up and slot 4 (+0x10) shuts it down.
	const WeaponsManagerPartSlot* m_vtable;
};

// Draws the two spinning, colour-cycling shapes around a weapon pickup: a
// band (a ring of m_segments quads) and a shell built by the renderer. PS2
// WeaponPickupBandRenderer; table 0x005341b8.
struct WeaponPickupBandRenderer {
	void Initialize();
	void Shutdown();
	LegoU32 Update();
	void Draw(GameObject* p_pickup);

	const WeaponsManagerPartSlot* m_vtable;                // 0x00
	LegoS32 m_segments;                                    // 0x04
	LegoS32 m_bandMaterial;                                // 0x08
	LegoS32 m_bandTexture;                                 // 0x0c
	LegoS32 m_bandHue;                                     // 0x10, degrees in 16.16 fixed point
	LegoS32 m_bandHueStep;                                 // 0x14
	Vector3 m_bandRotation;                                // 0x18
	Vector3 m_bandRotationStep;                            // 0x24
	Matrix3 m_bandMatrix;                                  // 0x30
	RendererDrawPacketView* m_bandPacket;                  // 0x54
	RendererAuxiliaryResourceRecord* m_bandMaterialRecord; // 0x58
	LegoFloat m_bandColor[4];                              // 0x5c
	LegoFloat m_shellScaleB;                               // 0x6c
	LegoS32 m_shellMaterial;                               // 0x70
	LegoS32 m_shellTexture;                                // 0x74
	LegoS32 m_shellHue;                                    // 0x78
	LegoS32 m_shellHueStep;                                // 0x7c
	Vector3 m_shellRotation;                               // 0x80
	Vector3 m_shellRotationStep;                           // 0x8c
	Matrix3 m_shellMatrix;                                 // 0x98
	RendererDrawPacketView* m_shellPacket;                 // 0xbc
	RendererAuxiliaryResourceRecord* m_shellMaterialRecord; // 0xc0
	LegoFloat m_shellColor[4];                             // 0xc4
	LegoFloat m_shellScaleA;                               // 0xd4
};
DECOMP_SIZE_ASSERT(WeaponPickupBandRenderer, 0xd8);

// Draws the bonus game pickup: a flattened sphere ("bonus game pickup.tga")
// that spins and cycles through two opposite hues. Table 0x005341a4; no PS2
// name is mapped, so the name is a working one.
struct BonusPickupRenderer {
	void Initialize();
	void Shutdown();
	LegoU32 Update();
	void Draw(GameObject* p_pickup);

	const WeaponsManagerPartSlot* m_vtable;            // 0x00
	LegoS32 m_material;                                // 0x04
	LegoS32 m_texture;                                 // 0x08
	LegoS32 m_hue;                                     // 0x0c, degrees in 16.16 fixed point
	LegoS32 m_hueStep;                                 // 0x10
	Vector3 m_rotation;                                // 0x14
	Vector3 m_rotationStep;                            // 0x20
	Matrix3 m_matrix;                                  // 0x2c
	Matrix3 m_mirroredMatrix;                          // 0x50, from the rotation with y negated
	RendererDrawPacketView* m_packet;                  // 0x74
	RendererAuxiliaryResourceRecord* m_materialRecord; // 0x78
	LegoFloat m_color[4];                              // 0x7c
	LegoFloat m_oppositeColor[4];                      // 0x8c, hue + 180 degrees
};
DECOMP_SIZE_ASSERT(BonusPickupRenderer, 0x9c);

// In-game owner of the weapons. Created by CreateInGameManagers and stored in
// GameController +0xac. The layout is known only as far as the constructor at
// 0x0048fdd0 and the setup routine at 0x0048fea0 show it.
// How long the nemesis holds at full size (weaponnemesis.cpp); the car AI
// also times its fire from it.
extern const LegoFloat g_nemesisHoldTime;

// Construction parameters of the weapons manager (PS2 sInitWeaponsManager):
// an object template copied from the base one.
struct WeaponsManagerTemplate : GameObjectTemplate {
	WeaponsManagerTemplate(const GameObjectTemplate& p_base) : GameObjectTemplate(p_base) {}
};

struct WeaponsManager : GameObject {
	void DeactivateAllWeapons();
	void QueueWeaponPickupDraw(GameObject* p_pickup);
	void SetWeaponOwnerEntry(GameObject* p_weapon, void* p_owner);
	void QueueBonusPickupDraw(GameObject* p_pickup);
	void ClearWeaponOwnerEntry(GameObject* p_weapon, void* p_owner);
	WeaponsManager(GameObjectTemplate* p_template);
	~WeaponsManager();
	void Initialize();
	void Remove();
	void CreateAllWeapons();
	void DestroyAllWeapons();
	void AddActiveWeapon(GameObject* p_weapon, void* p_owner);
	void RemoveActiveWeapon(GameObject* p_weapon, void* p_owner);
	void ProcessMessage(const CharBuffer24* p_name, void* p_value);
	LegoU32 GiveRacerRandomWeapon(void* p_racer);
	LegoU32 GiveRacerWeapon(void* p_racer, LegoS32 p_kind);
	GameObject* FindRacerWeapon(void* p_racer);
	LegoU32 PickRandomWeaponForRacer(void* p_racer);
	void GiveWeaponOfKind(void* p_racer, LegoS32 p_kind);
	void GetWeaponChances(LegoFloat* p_chances, void* p_racer);

	// The value of "PLAYER WANTS WEAPON" (racer, pickup) and of "PLAYER
	// DEMANDS WEAPON" (racer, weapon kind in the second word).
	struct WeaponRequest {
		void* m_racer;        // 0x00
		GameObject* m_pickup; // 0x04
	};

	LegoS32 m_weaponCount;                     // 0x58
	GameObject* m_weapons[0x50];                // 0x5c, extent inferred from the next known field
	LegoS32 m_activeCount;                      // 0x19c
	struct ActiveWeapon {
		GameObject* m_weapon; // 0x00
		void* m_owner;        // 0x04, the argument the weapon was fired with
	} m_active[16];                             // 0x1a0
	WeaponPickupBandRenderer m_pickupBands;     // 0x220
	BonusPickupRenderer m_bonusPickup;          // 0x2f8
	LegoU32 m_unk0x394;                         // 0x394
	undefined m_unk0x398[0x498 - 0x398];        // 0x398
};
DECOMP_SIZE_ASSERT(WeaponsManager, 0x498);
DECOMP_STATIC_ASSERT(offsetof(WeaponsManager, m_activeCount) == 0x19c);
DECOMP_STATIC_ASSERT(offsetof(WeaponsManager, m_pickupBands) == 0x220);
DECOMP_STATIC_ASSERT(offsetof(WeaponsManager, m_bonusPickup) == 0x2f8);
DECOMP_STATIC_ASSERT(offsetof(WeaponsManager, m_unk0x394) == 0x394);

extern const GameObjectSizedDispatchView g_weaponsManagerDispatch;

#endif // LR2_WEAPONSMANAGER_H
