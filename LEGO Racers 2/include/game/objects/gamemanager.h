#ifndef LR2_GAMEMANAGER_H
#define LR2_GAMEMANAGER_H

#include "core/strings/charbuffer24.h"
#include "decomp.h"
#include "types.h"

#include <stddef.h>

struct GameObject;
struct CollisionContact;

// Constants of retail's game-object header. Like g_pi, every file including
// it has its own copy, and its start-up code builds the name and computes the
// derived values (see docs/wip/static-initialisers.md). Working names: the
// name is the default bodypart name of the character templates; the 0.5 and
// 0.25 periods are read as rates (1 / period) by racer lean, character idle
// animation and weapon fade code; the start-light timing is
// StartLightsManager's (racemanager.cpp still has its own copy).
static const CharBuffer24 g_defaultBodypartName = CharBuffer24("noname");
const LegoFloat g_animationBlendTime = 0.5f;
const LegoFloat g_animationBlendRate = 1.0f / g_animationBlendTime;
const LegoFloat g_animationShortBlendTime = 0.25f;
const LegoFloat g_animationShortBlendRate = 1.0f / g_animationShortBlendTime;
const LegoFloat g_raceStartLightInterval = 0.8f;
const LegoFloat g_raceStartLightBestTime = g_raceStartLightInterval * 3.0f - g_raceStartLightInterval;
const LegoFloat g_raceStartPowerWindow = 0.25f;
const LegoFloat g_raceStartPowerScale = 1.0f / g_raceStartPowerWindow;

// Construction parameters every game object starts from (retail
// sInitCObject): flags, name and type name. The constructor is in line;
// retail templates built from it construct both default names (left to
// right) before copying them.
struct GameObjectTemplate {
	GameObjectTemplate() {}
	GameObjectTemplate(
		LegoU32 p_flags,
		const CharBuffer24& p_first = CharBuffer24("NoName"),
		const CharBuffer24& p_second = CharBuffer24("")
	)
		: m_flags(p_flags), m_first(p_first), m_second(p_second)
	{
	}
	void NormalizeDevelopmentFlags();
	LegoU32 m_flags;
	CharBuffer24 m_first;
	CharBuffer24 m_second;
};
DECOMP_SIZE_ASSERT(GameObjectTemplate, 0x34);

class CollisionProxy;
struct GameLifecycleComponent;

struct GameLifecycleDispatchView {
	typedef LegoBool32(__fastcall* Predicate)(GameLifecycleComponent*, void*, LegoU32);
	typedef void(__fastcall* Action)(GameLifecycleComponent*, void*);
	Predicate m_isActive; // 0x00
	undefined m_unk0x04[0x40 - 0x04];
	Action m_prepare; // 0x40
};

extern LegoU32 g_gameObjectInitializationValue;

struct GameLifecycleComponent {
	void ClearLifecycleParent(LegoU32 p_flag);
	void SetLifecycleParent(GameLifecycleComponent* p_parent, LegoU32 p_flag);
	const GameLifecycleDispatchView* m_vtable;
	GameObject* m_owner;              // 0x04
	CollisionProxy* m_collisionProxy; // 0x08
	LegoU32 m_stateFlags;             // 0x0c
};

struct GameObjectDispatchView {
	typedef GameObject*(__fastcall* Destroy)(GameObject*, void*, LegoU32);
	typedef void(__fastcall* TwoArguments)(GameObject*, void*, LegoU32, LegoU32);
	typedef void(__fastcall* Action)(GameObject*, void*);
	typedef LegoU32(__fastcall* Value)(GameObject*, void*);
	typedef LegoU32(__fastcall* ValueArgument)(GameObject*, void*, LegoU32);
	typedef void(__fastcall* Update)(GameObject*, void*, LegoU32);
	typedef LegoU32(__fastcall* ValueTwoArguments)(GameObject*, void*, LegoU32, LegoU32);

	Destroy m_destroy;             // 0x00
	TwoArguments m_action0x04;     // 0x04
	Action m_action0x08;           // 0x08
	Action m_action0x0c;           // 0x0c
	Action m_initialize;           // 0x10
	Value m_isActive;              // 0x14
	ValueArgument m_update;        // 0x18
	Action m_remove;               // 0x1c
	Value m_value0x20;             // 0x20
	Value m_value0x24;             // 0x24
	Action m_action0x28;           // 0x28
	Action m_action0x2c;           // 0x2c
	Action m_action0x30;           // 0x30
	Update m_action0x34;           // 0x34
	Value m_value0x38;             // 0x38
	TwoArguments m_action0x3c;     // 0x3c
	Value m_value0x40;             // 0x40
	ValueTwoArguments m_value0x44; // 0x44
	Update m_action0x48;           // 0x48
	Update m_action0x4c;           // 0x4c
};

DECOMP_SIZE_ASSERT(GameObjectDispatchView, 0x50);
DECOMP_STATIC_ASSERT(offsetof(GameObjectDispatchView, m_isActive) == 0x14);
DECOMP_STATIC_ASSERT(offsetof(GameObjectDispatchView, m_update) == 0x18);
extern const GameObjectDispatchView g_gameObjectBaseDispatch;

// A game object table with the 21st slot many retail classes append: +0x50
// returns the object's size in bytes. Install it through m_base. Keep tables
// as long as retail's: a call through a slot the table lacks reads whatever
// follows it (the jump to Mars crash, 2026-12-03).
struct GameObjectSizedDispatchView {
	typedef LegoU32(__fastcall* Size)(GameObject*, void*);
	GameObjectDispatchView m_base; // 0x00
	Size m_getAllocationSize;      // 0x50
};
DECOMP_SIZE_ASSERT(GameObjectSizedDispatchView, 0x54);

// The class of a game object, stored in bits 8..15 of GameObject::m_type.
// LegoWorld keeps its object list sorted by it (lower classes first). The
// names only record the value; the users seen are listed beside each one.
enum GameObjectClass {
	e_gameObjectClass1 = 1,   // LegoWorld
	e_gameObjectClass2 = 2,   // SkyBox
	e_gameObjectClass3 = 3,   // secondary render owner; skipped by the main draw loop
	e_gameObjectClass7 = 7,   // WeaponsManager
	e_gameObjectClass8 = 8,   // AI and kill-sphere supervisors, character heads, boulders, power-up bricks
	e_gameObjectClass9 = 9,   // most managers and scene objects
	e_gameObjectClass10 = 10, // car brick manager, reverb objects, bonus pickups
	e_gameObjectClass11 = 11, // car bricks, weapons, disk sensors
	e_gameObjectClass12 = 12, // corkscrew drill
	e_gameObjectClass13 = 13, // reverb manager, scene spinners
	e_gameObjectClass14 = 14  // contact cache controller
};

// The type word passed to GameObject's constructor by value. Retail builds it
// in the argument slot by implicit conversion from the class
// (`push ecx; mov ecx, esp; push 9; call 0x00401410`); an explicit
// `e_gameObjectClass9` would build a temporary and copy it instead.
class GameObjectType {
public:
	GameObjectType(GameObjectClass p_class);

	// Transitional: wraps an already-shifted word (0x900). Only for callers in
	// files other branches are still editing (frontend/foyer, frontend/dialogue,
	// scene/scripts, game/world/checkpoints.cpp, killspheresupervisor.cpp,
	// splineobject.cpp, scene/terrain/terrainobject.cpp, AIQuad in
	// aisupervisor.cpp). Convert them to GameObjectClass and remove this
	// constructor when they land.
	GameObjectType(LegoU32 p_word) : m_word(p_word) {}

	LegoU32 m_word; // 0x00
};

DECOMP_SIZE_ASSERT(GameObjectType, 0x04);

// Only the object fields used by the recovered registry loops are typed.
struct GameObject {
	GameObject(GameObjectType p_type, GameObjectTemplate* p_template, void* p_lifecycle);
	~GameObject();
	void RefreshCollisionState();
	void Initialize();
	void Remove();
	LegoBool32 IsVisible();
	void DrawChild();
	void UpdateRegion(void* p_region);
	void ApplyChildTransform(const LegoFloat* p_position, const LegoFloat* p_rotation);
	void SetParent(GameObject* p_parent, LegoU32 p_flag);
	void ClearParent(LegoU32 p_flag);
	void DestroyModelBinding(); // gameobjectmodelbinding.cpp
	const GameObjectDispatchView* m_vtable;
	LegoU32 m_type;
	LegoU32 m_flags;
	LegoU32 m_unk0x0c;
	CharBuffer24 m_first;           // 0x10
	CharBuffer24 m_second;          // 0x28
	GameObject* m_parent;           // 0x40
	GameObjectTemplate* m_template; // 0x44
	void* m_unk0x48;
	LegoU8 m_unk0x4c;
	LegoU8 m_unk0x4d;
	LegoU16 m_unk0x4e;
	LegoFloat m_unk0x50;
	GameLifecycleComponent* m_lifecycle0x54;
};

DECOMP_STATIC_ASSERT(offsetof(GameObject, m_type) == 0x04);
DECOMP_STATIC_ASSERT(offsetof(GameObject, m_flags) == 0x08);
DECOMP_STATIC_ASSERT(offsetof(GameObject, m_lifecycle0x54) == 0x54);
DECOMP_STATIC_ASSERT(offsetof(GameObject, m_first) == 0x10);
DECOMP_STATIC_ASSERT(offsetof(GameObject, m_second) == 0x28);
DECOMP_STATIC_ASSERT(offsetof(GameObject, m_parent) == 0x40);

class GameManager {
public:
	GameObject* FindRegisteredGameObjectByName(const LegoChar* p_name, LegoU32, const LegoU32* p_typeMask);
	GameObject* FindActiveGameCamera(LegoS32 p_index);
	LegoU32 m_unk0x00;
	LegoU32 m_unk0x04;

	void RebuildObjectWorkLists();
	void ResizeObjectRegistry(LegoS32 p_capacity);
	void SortObjectsByParent();
	void RegisterObject(GameObject* p_object);
	void UnregisterObject(GameObject* p_object);
	void InitializeRegisteredObjects();
	void ReinitializeAllObjects();
	void UpdateObjects(LegoU32 p_frameParameter);
	void PrepareComponents();
	void SetControllerFrame(const LegoU32* p_frame);
	void MoveObjects(LegoFloat p_stepSeconds);
	void RefreshCollisionStates();
	LegoS32 SolveContacts(CollisionContact** p_contacts);
	void UpdateComponents(LegoFloat p_frameDelta);
	void RenderFrame(LegoFloat p_frameDelta);
	void RemoveAllObjects();
};

DECOMP_SIZE_ASSERT(GameManager, 0x08);

GameManager* GetGameManager();
void ShutdownGameManager();

// Registry backing storage shared with the game manager's other entrypoints.
extern GameObject** g_gameObjects;
extern LegoS32 g_gameObjectCount;
extern LegoS32 g_gameObjectCapacity;
extern LegoU32 g_gameObjectRegistryUsesStaticStorage;
extern LegoU32 g_gameLifecycleHooksNeedRefresh;
extern GameObject** g_gameObjectsByType;
extern GameObject** g_gameObjectsWithActiveComponents;
extern LegoS32 g_gameObjectsByTypeCount;
extern LegoS32 g_gameObjectsWithActiveComponentsCount;
extern LegoU32 g_gameObjectWorkListsValid;

#endif // LR2_GAMEMANAGER_H
