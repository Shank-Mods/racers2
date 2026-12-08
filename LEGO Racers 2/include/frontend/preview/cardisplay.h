#ifndef LR2_CAR_DISPLAY_H
#define LR2_CAR_DISPLAY_H

#include "decomp.h"
#include "frontend/preview/cardisplaybrick.h"
#include "game/objects/gamemanager.h"
#include "types.h"

#include <stddef.h>

struct GameObject;
struct GameObjectTemplate;
struct CarDisplayTransformFunctionTable;
extern const CarDisplayTransformFunctionTable g_carDisplayBaseTransformDispatch;
void __fastcall CarDisplayLifecycleCopyTargetData(void*, void*, LegoU32*, LegoU32, LegoU32);
void* __fastcall DestroyCarDisplayBaseTransform(void*, void*, LegoU32);
void __fastcall CarDisplayModelRemove(GameObject*, void*);

// The placed model object (0xb4 bytes: GameObject plus its transform target at
// 0x58) that track objects such as checkpoints and the pits derive from.
// A model object with its transform target at +0x58 (0xb4 bytes): the menu
// preview's parts, the track's plain scenery and the base of the pickups.
// The constructor is a real one so that callers build the GameObjectType
// argument in place, as retail does.
struct CarDisplayModelObject : GameObject {
	CarDisplayModelObject(GameObjectType p_type, GameObjectTemplate* p_template);

	CarDisplayTransformTarget m_transform;
};
DECOMP_SIZE_ASSERT(CarDisplayModelObject, 0xb4);

void __fastcall DestructCarDisplayModelObject(GameObject*, void*);
GameObject* __fastcall CarDisplayModelDestroy(GameObject*, void*, LegoU32);
// Transform slot +0x48: destroys the owning model object.
GameObject* __fastcall CarDisplayModelTargetDestroy(void*, void*, LegoU32);
void __fastcall CarDisplayModelInitialize(GameObject*, void*);

GameObject* __fastcall ConstructCarDisplayIndexedRecordOwner(void*, void*, LegoU32, GameObjectTemplate*);

// Observed storage used by the menu preview. The nine groups each hold four
// renderer objects; the first 0x10 bytes hold the name-array pointer and state.
struct CarDisplay {
	void Initialize();
	void Release();
	void Reset();
	void UpdateCarDisplayChoice(const LegoU32* p_choiceRecord, const LegoFloat* p_vehicleData, const LegoFloat* p_rotation, LegoU32 p_mode);
	void ApplyCarDisplayChoice(const LegoU32* p_choiceRecord, const LegoFloat* p_vehicleData, const LegoFloat* p_rotation, LegoU32 p_mode);
	void** m_nameObjects;     // +0x00, 36 pointers
	void* m_resourceTable;    // +0x04, SecondaryManager+0x74
	LegoS32 m_activeCount;    // +0x08
	LegoS32 m_selectedChoice; // +0x0c
	void* m_parts[36];        // +0x10
};
DECOMP_SIZE_ASSERT(CarDisplay, 0xa0);
DECOMP_STATIC_ASSERT(offsetof(CarDisplay, m_parts) == 0x10);

void InitializeCarDisplayModelPaths();

GameObject* LegoBrickUtilsCreateALegoBrick();
GameObject* CreateCarDisplayPartForModel(const LegoChar*, LegoU32);
void DestroyCarDisplayModelObject(GameObject*);
#endif
