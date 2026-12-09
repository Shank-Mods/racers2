#ifndef LR2_SECONDARYBRICKRESOURCES_H
#define LR2_SECONDARYBRICKRESOURCES_H
#include "core/strings/charbuffer128.h"
#include "game/objects/gamemanager.h"
#include "render/models/modelresource.h"
struct SecondaryBrickParameters {
	LegoChar m_path[128];
	LegoS32 m_category;
	LegoFloat m_scale;
	LegoS32 m_orientation;
	LegoFloat m_offset;
};
struct SecondaryCarModel {
	ModelResource* m_resource;
	Vector3 m_minimum;
	Vector3 m_maximum;
	Vector3 m_origin;
};
struct SecondaryBrickResource {
	LegoU32 m_loaded;
	CharBuffer128 m_path;
	LegoS32 m_nameId;   // 0x84
	LegoS32 m_category; // 0x88: retail AppendSecondaryBrickResource and GetSecondaryBrickPath use +0x88
	SecondaryCarModel m_models[4];
	LegoFloat m_scale;
	LegoS32 m_orientation;
	LegoFloat m_offset;
	LegoU32 m_worldMask;
};
struct SecondaryBuilderCell;
struct SecondaryCarCollisionStore {
	void Release();
	void LoadSecondaryCarCollisionStore();
	LegoU8* GetSecondaryBrickVoxel(LegoU32 p_type, LegoU32 p_rotation, const SecondaryBuilderCell* p_cell);
	GameObject* m_owner;
	void* m_collisionData;
	LegoS32 m_count;
	void* m_records[512];
	void* m_payloads[512];
};
struct SecondaryCarResourcePool : GameObject {
	void ReleaseSecondaryBrickModels();
	LegoU32 LoadSecondaryBrickMask(const LegoChar* p_path, LegoU32* p_masks, LegoS32 p_world);
	LegoS32 FindSecondaryBrickPath(const LegoChar* p_path);
	void AppendSecondaryBrickResource(const SecondaryBrickParameters* p_parameters);
	const LegoChar* GetSecondaryBrickPath(LegoS32 p_index, LegoS32* p_category);
	LegoFloat GetSecondaryBrickOffset(LegoS32 p_index);
	LegoS32 GetSecondaryBrickOrientation(LegoS32 p_index);
	LegoFloat GetSecondaryBrickScale(LegoS32 p_index);
	void AlignSecondaryBrickModel(SecondaryBrickResource* p_entry, LegoS32 p_variant);
	void LoadSecondaryBrickModels(LegoU32 p_loadVariants);
	void LoadSecondaryBuilderWorldMasks(
		LegoS32 p_world,
		const CharBuffer128* p_generic,
		const CharBuffer128* p_worldPath,
		const CharBuffer128* p_extra
	);
	LegoU32 GetSecondaryBrickWorldMask(LegoS32 p_index);
	LegoU32 IsSecondaryBrickLoaded(LegoS32 p_index);
	LegoFloat m_unk0x58;
	LegoFloat m_unk0x5c;
	CharBuffer128 m_paths[3];
	void** m_defaultCars;
	LegoS32 m_defaultCarCount;
	void** m_savedCars;
	LegoS32 m_savedCarCount;
	LegoU32 m_loadMode;
	LegoU32 m_createCollisionStore;
	LegoS32 m_entryCount;
	SecondaryBrickResource m_entries[512];
	LegoFloat m_progressStart;
	LegoFloat m_progressEnd;
	SecondaryCarCollisionStore* m_collisionStore;
	LegoU32 m_unk0x27a08;
	LegoS32 m_remainingEntries;
};
// Construction parameters for the brick pool (PS2 LegoUniqueBlocks). The menu
// and the in-game manager setup at 0x00408bf0 both fill one on the stack.
struct GameControllerItemBlock;
struct SecondaryCarResourceTemplate {
	SecondaryCarResourceTemplate() {}
	SecondaryCarResourceTemplate(
		const GameObjectTemplate& p_base,
		const CharBuffer128& p_allBricksPath,
		const CharBuffer128& p_genericBricksPath,
		const CharBuffer128& p_worldBricksPath,
		void** p_defaultCars,
		LegoS32 p_defaultCarCount,
		GameControllerItemBlock** p_savedCars,
		LegoS32 p_savedCarCount,
		LegoU32 p_loadMode,
		LegoU32 p_createDisplay,
		LegoFloat p_progressStart,
		LegoFloat p_progressEnd
	)
		: m_base(p_base), m_allBricksPath(p_allBricksPath), m_genericBricksPath(p_genericBricksPath),
		  m_worldBricksPath(p_worldBricksPath), m_defaultCars(p_defaultCars), m_defaultCarCount(p_defaultCarCount),
		  m_savedCars(p_savedCars), m_savedCarCount(p_savedCarCount), m_loadMode(p_loadMode),
		  m_createDisplay(p_createDisplay), m_progressStart(p_progressStart), m_progressEnd(p_progressEnd)
	{
	}
	GameObjectTemplate m_base;
	CharBuffer128 m_allBricksPath;
	CharBuffer128 m_genericBricksPath;
	CharBuffer128 m_worldBricksPath;
	void** m_defaultCars;
	LegoS32 m_defaultCarCount;
	GameControllerItemBlock** m_savedCars;
	LegoS32 m_savedCarCount;
	LegoU32 m_loadMode;
	LegoU32 m_createDisplay;
	LegoFloat m_progressStart;
	LegoFloat m_progressEnd;
};
DECOMP_SIZE_ASSERT(SecondaryBrickParameters, 0x90);
DECOMP_SIZE_ASSERT(SecondaryCarModel, 0x28);
DECOMP_SIZE_ASSERT(SecondaryBrickResource, 0x13c);
DECOMP_SIZE_ASSERT(SecondaryCarCollisionStore, 0x100c);
DECOMP_SIZE_ASSERT(SecondaryCarResourcePool, 0x27a10);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarResourcePool, m_entries) == 0x1fc);
DECOMP_STATIC_ASSERT(offsetof(SecondaryCarResourcePool, m_collisionStore) == 0x27a04);

extern CharBuffer128 g_secondaryAllBrickPath;
extern CharBuffer128 g_secondaryGenericBrickPath;
GameObject* ConstructSecondaryCarResources(SecondaryCarResourceTemplate* p_template);
extern CharBuffer128 g_secondaryWorldBrickPaths[5];
#endif
