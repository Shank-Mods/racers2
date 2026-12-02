#include "game/race/carbrickmanager.h"

#include "core/debug/diagnostics.h"
#include "core/strings/charbuffer24.h"
#include "frontend/preview/cardisplay.h"
#include "game/character/charactercollisioneffects.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/race/carshellmanager.h"
#include "game/race/legocar.h"
#include "game/race/legoracer.h"
#include "game/state/gamerandom.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisioncontacts.h"
#include "physics/collision/collisionproxy.h"
#include "physics/collision/collisionservice.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/models/modelbounds.h"
#include "render/models/modelresource.h"
#include "render/models/modelresourcechunks.h"
#include "render/models/modelshadow.h"
#include "scene/objects/foyermodelrender.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <math.h>
#include <new.h>
#include <stdio.h>
#include <string.h>

// Model-object pieces this file shares with the character head and the
// other physical model objects (src/game/character/...).
void InitializeCharacterVisualHeadBase(GameObject* p_object, GameObjectTemplate* p_template);
GameObject* __fastcall DestroyCharacterVisualHead(GameObject* p_object, void*, LegoU32 p_flags);
GameObject* __fastcall DestroyCharacterVisualHeadLifecycle(PhysicalLifecycleState*, void*, LegoU32);
void __fastcall RefreshCharacterVisualModelFlags(GameObjectModelBinding* p_binding, void*);
void __fastcall UpdateCharacterVisualBindingTransform(GameObjectModelBinding* p_binding, void*, const LegoS32* p_values);
void __fastcall RegisterCharacterVisualBindingAssociation(GameController*, void*, void* p_binding, LegoFloat p_value);
void __fastcall UnregisterCharacterVisualBindingAssociation(GameController*, void*, void* p_binding);
void __fastcall SetCharacterVisualBindingAssociationValue(GameController*, void*, void* p_binding, LegoFloat p_value);
void __fastcall ReleaseCharacterVisualModelBinding(GameObjectModelBinding*, void*, LegoU32, LegoU32, LegoU32);
void __fastcall ConfigureCharacterShadowBounds(ModelShadowData*, void*, ModelBounds*, LegoFloat, LegoFloat);
LegoU32 __fastcall FUN_00440060(void* p_this, void*);
LegoU32* __fastcall ReorderCharacterCollisionColor(LegoU32* p_output, void*, const LegoU32* p_input);
LegoFloat __fastcall GetCharacterCollisionSpeed(const Vector3* p_velocity, void*);
void* __fastcall FindCarDisplayModelResource(const LegoU8* p_resourceTable, void*, LegoU32 p_group, LegoU32 p_item);
struct SecondaryCarResourcePool;
const LegoChar* __fastcall GetSecondaryBrickPath(SecondaryCarResourcePool*, void*, LegoS32 p_index, LegoS32* p_category);
void __fastcall SetFoyerSceneTargetAnimation(void* p_target, void*, LegoU32 p_state);
void __fastcall ConfigureModelShadow(ModelResource*, void*, LegoU32, const LegoChar*, LegoU32);
LegoU32 __fastcall FUN_004447d0(void* p_this, void* p_edx);
LegoU32 __fastcall FUN_004447e0(void* p_this, void* p_edx);

// Not recovered anywhere yet: the effects manager's loose-brick sparkle
// (EffectsManager +0x60 sub-object) and the collision service's merge of
// proxies into one bounding-box resource (0x004b98d0, which runs
// 0x004f4ff0, PS2 ciCollisionSystem::GenerateBoundingBoxInternal).
void __fastcall AddEffectsBrickSparkle(void* p_effect, void*, const Vector3* p_position); // 0x0047ac40
void __cdecl GenerateCollisionBoundingBox(
	void** p_resource,
	CollisionProxy** p_proxies,
	LegoS32 p_count,
	const Vector3* p_minimum,
	const Vector3* p_maximum
); // 0x004b98d0

template <class T>
static T& BrickField(void* p_object, LegoU32 p_offset)
{
	return *(T*) ((LegoU8*) p_object + p_offset);
}

static GameObjectModelBinding* ObjectBinding(GameObject* p_object)
{
	return (GameObjectModelBinding*) p_object->m_unk0x48;
}

static CollisionProxy* ObjectCollisionProxy(GameObject* p_object)
{
	return BrickField<CollisionProxy*>(p_object, 0x60);
}

// Flag 8 hides an object; clearing it also raises flag 0x2000000.
static void ShowGameObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 0) {
		p_object->m_flags &= ~8;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

static void HideGameObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 8) {
		p_object->m_flags |= 8;
	}
}

static LegoFloat NextBrickRandom()
{
	GameRandomState* random = GetGameRandomState();
	if (random->m_unk0x48 == 0) {
		return 0.0f;
	}
	return GetFoyerSceneRandomUnit(&random->m_floatStreams[0], NULL);
}

static LegoBool32 SupportsExtendedTextureStages()
{
	return ((const RendererMainDispatch*) g_displayRenderer->m_vtable)
		->m_supportsExtendedTextureStages(g_displayRenderer, NULL);
}

static PhysicalLifecycleState* ObjectState(GameObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
}

static const Quaternion* StateOrientation(PhysicalLifecycleState* p_state)
{
	return p_state->GetTransformDispatch()->m_orientation(p_state, NULL);
}

static void SetStatePosition(PhysicalLifecycleState* p_state, const Vector3* p_position)
{
	p_state->GetTransformDispatch()->m_setPosition(p_state, NULL, p_position);
}

static void SetStateOrientation(PhysicalLifecycleState* p_state, const Quaternion* p_orientation)
{
	typedef void(__fastcall * SetOrientation)(PhysicalLifecycleState*, void*, const Quaternion*);
	(*(SetOrientation*) ((const LegoU8*) p_state->m_base.m_vtable + 0x24))(p_state, NULL, p_orientation);
}

// ---------------------------------------------------------------------------
// The ring of the last sixteen loose bricks (retail 0x0056d100, 0x44 bytes).
// A brick pushed out of it is marked to fade at once.

struct LooseBrickRing {
	CarBrick* m_bricks[16]; // 0x00
	LegoS32 m_next;         // 0x40

	void Reset();               // 0x0043eac0
	void Add(CarBrick* p_brick); // 0x0043eae0
	void Remove(CarBrick* p_brick); // 0x0043eb10
};
DECOMP_SIZE_ASSERT(LooseBrickRing, 0x44);

// GLOBAL: LEGORACERS2 0x0056d100
static LooseBrickRing g_looseBricks;

// FUNCTION: LEGORACERS2 0x0043eac0
void LooseBrickRing::Reset()
{
	m_next = 0;
	for (LegoS32 index = 0; index < 16; index++) {
		m_bricks[index] = NULL;
	}
}

// FUNCTION: LEGORACERS2 0x0043eae0
void LooseBrickRing::Add(CarBrick* p_brick)
{
	if (m_bricks[m_next] != NULL) {
		m_bricks[m_next]->m_state |= c_carBrickRecycled;
	}
	m_bricks[m_next] = p_brick;
	m_next = (m_next + 1) & 0xf;
}

// As in retail, only the slot at m_next is examined (sixteen times).
// STUB: LEGORACERS2 0x0043eb10
void LooseBrickRing::Remove(CarBrick* p_brick)
{
	CarBrick** slot = &m_bricks[m_next];
	for (LegoS32 attempt = 0; attempt < 16; attempt++) {
		if (*slot == p_brick) {
			*slot = NULL;
			return;
		}
	}
}

// ---------------------------------------------------------------------------
// CarBrickManager

void __fastcall InitializeCarBrickManager(GameObject* p_object, void*);
LegoU32 __fastcall UpdateCarBrickManager(GameObject* p_object, void*, LegoU32 p_delta);
void __fastcall RemoveCarBrickManager(GameObject* p_object, void*);

// Retail 0x0043a2a0: "return 0x78", shared with the other 0x78-byte classes.
static LegoU32 __fastcall GetCarBrickManagerSize(GameObject*, void*)
{
	return sizeof(CarBrickManager);
}

struct CarBrickManagerDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getSize)(GameObject*, void*);
};

// Retail table 0x00531460.
static const CarBrickManagerDispatch g_carBrickManagerDispatch = {
	{&GameObjectBaseDestroy,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeCarBrickManager,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateCarBrickManager,
	 &RemoveCarBrickManager,
	 &GameObjectBaseZero,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 (GameObjectDispatchView::Update) &GameObjectBaseNoOpOneArgument},
	&GetCarBrickManagerSize
};

// PS2 CarBrickManager::CarBrickManager. Type 0xa00 (retail builds the type
// word with GameObjectType's constructor).
// STUB: LEGORACERS2 0x0043eb40
CarBrickManager::CarBrickManager(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass10, p_template, NULL)
{
	CarBrickManagerTemplate* source = (CarBrickManagerTemplate*) p_template;
	m_car = source->m_car;
	m_configuration = source->m_configuration;
	m_savedCarModel = NULL;
	m_unk0x6c = 0;
	m_vtable = &g_carBrickManagerDispatch.m_base;
}

static const CarBrickRecord* GetBrickRecord(const CarBrickConfiguration* p_configuration, LegoS32 p_index)
{
	return &p_configuration->m_records[p_index];
}

static LegoBool32 IsChassisRecord(const CarBrickConfiguration* p_configuration, LegoS32 p_index)
{
	return p_index == p_configuration->m_count - 1;
}

// Construction template of a brick (0xf8 bytes).
struct CarBrickTemplate {
	FoyerModelRenderTemplate m_model;  // 0x00
	CarBrickManager* m_manager;        // 0xf0
	const CarBrickRecord* m_record;    // 0xf4
};
DECOMP_SIZE_ASSERT(CarBrickTemplate, 0xf8);

// GLOBAL: LEGORACERS2 0x0056d148
static CarBrickTemplate g_carBrickTemplate;
// GLOBAL: LEGORACERS2 0x0056d2e8
static LegoS32 g_carBrickNameCounter;

// The chassis files that cast the round flying shadow (retail 0x005423ac,
// count 0x005423bc).
static const LegoChar* const g_flyingChassisNames[4] = {
	"lom_hover chassis.md2",
	"lom_hover2 chassis.md2",
	"lom_hover3 chassis.md2",
	"arctic surfer.md2"
};

void KeepVector3Minimum(Vector3* p_value, const Vector3* p_other);
void KeepVector3Maximum(Vector3* p_value, const Vector3* p_other);
void __fastcall RegisterCarBrickTextures(CarBrick* p_brick, void*, LegoU32 p_register, LegoCar* p_car);

// Fills the shared brick template on first use. Retail keeps it as a
// function-local static (guard 0x0056d260 bit 0) and captures the manager
// that set it up first.
static void InitializeCarBrickTemplate(CarBrickManager* p_manager)
{
	static LegoBool32 initialized = FALSE;
	if (initialized) {
		return;
	}
	initialized = TRUE;
	CarBrickTemplate* brick = &g_carBrickTemplate;
	brick->m_model.m_base.m_flags = 0;
	brick->m_model.m_base.m_first = CharBuffer24("LegoBrick");
	brick->m_model.m_base.m_second = CharBuffer24("");
	PhysicalLifecycleParameters* physical = &brick->m_model.m_physical;
	physical->m_position.m_x = 0.0f;
	physical->m_position.m_y = 0.0f;
	physical->m_position.m_z = 0.0f;
	physical->m_orientation.m_x = 0.0f;
	physical->m_orientation.m_y = 0.0f;
	physical->m_orientation.m_z = 0.0f;
	physical->m_orientation.m_w = 1.0f;
	physical->m_contactFriction = 1.5f;
	physical->m_contactResponse = 0.8f;
	physical->m_propertyIndex = 0;
	physical->m_mass = 10.0f;
	physical->m_inertia.m_x = 0.1f;
	physical->m_inertia.m_y = 0.1f;
	physical->m_inertia.m_z = 0.1f;
	strcpy(brick->m_model.m_path, "game data\\objects\\bricks\\square\\1X1 black.MD2");
	brick->m_model.m_childFlags = 0;
	brick->m_manager = p_manager;
	brick->m_record = NULL;
}

// Puts the chassis model on the car and gives it a shadow sized from the
// model's bounds; hover chassis get the round flying shadow.
static void SetUpCarChassis(CarBrickManager* p_manager, const CarBrickRecord* p_record)
{
	const LegoU8* pool = (const LegoU8*) g_gameController.m_brickPool;
	ModelResource* model = (ModelResource*) FindCarDisplayModelResource(pool, NULL, p_record->m_brickId, 0);
	LegoS32 category;
	const LegoChar* path =
		GetSecondaryBrickPath((SecondaryCarResourcePool*) pool, NULL, p_record->m_brickId, &category);
	GameObjectModelBinding* binding = ObjectBinding((GameObject*) p_manager->m_car);
	p_manager->m_savedCarModel = binding->m_model;
	binding->m_model = model;

	const LegoChar* shadowTexture = NULL;
	LegoS32 length = (LegoS32) strlen(path);
	LegoS32 slash = length;
	while (slash >= 0 && path[slash] != '\\') {
		slash--;
	}
	if ((LegoU32) (length - slash) < 0x20) {
		LegoChar name[0x20];
		strcpy(name, path + slash + 1);
		_strlwr(name);
		for (LegoS32 index = 0; index < 4; index++) {
			if (strcmp(name, g_flyingChassisNames[index]) == 0) {
				shadowTexture = "game data\\common\\effects\\shadow\\fly_shadow.tga";
				break;
			}
		}
	}
	ReleaseCharacterVisualModelBinding(binding, NULL, 1, (LegoU32) shadowTexture, 1);

	Vector3 minimum;
	Vector3 maximum;
	minimum.m_x = minimum.m_y = minimum.m_z = 2147483648.0f;
	maximum.m_x = maximum.m_y = maximum.m_z = -2147483648.0f;
	const Vector3* corner = model->m_bounds->m_corners;
	for (LegoS32 cornerIndex = 0; cornerIndex < 8; cornerIndex++) {
		KeepVector3Minimum(&minimum, corner);
		KeepVector3Maximum(&maximum, corner);
		corner++;
	}
	LegoFloat width = maximum.m_x - minimum.m_x;
	LegoFloat depth = maximum.m_z - minimum.m_z;
	if (width < 2.0f) {
		width = 2.0f;
	}
	else if (width > 5.0f) {
		width = 5.0f;
	}
	if (depth < 2.0f) {
		depth = 2.0f;
	}
	else if (depth > 5.0f) {
		depth = 5.0f;
	}
	ConfigureCharacterShadowBounds(
		(ModelShadowData*) model->m_unk0x28,
		NULL,
		model->m_bounds,
		2.0f - (width - 2.0f) * 0.33333334f,
		1.5f - (depth - 2.0f) * 0.33333334f * 0.5f
	);
}

// Creates one brick object for a record.
static CarBrick* CreateCarBrick(CarBrickManager* p_manager, const CarBrickRecord* p_record)
{
	CarBrickTemplate* brickTemplate = &g_carBrickTemplate;
	brickTemplate->m_record = p_record;
	brickTemplate->m_manager = p_manager;
	LegoChar name[0x20];
	sprintf(name, "LegoBrick%d", g_carBrickNameCounter++);
	strcpy(brickTemplate->m_model.m_base.m_first.m_data, name);
	CarBrick* brick = NULL;
	void* storage = AllocateHeapMemory(sizeof(CarBrick));
	if (storage != NULL) {
		brick = new (storage) CarBrick((GameObjectTemplate*) brickTemplate);
	}
	brick->m_flags |= 0x400000;
	ModelResource* model = (ModelResource*) FindCarDisplayModelResource(
		(const LegoU8*) g_gameController.m_brickPool,
		NULL,
		p_record->m_brickId,
		0
	);
	ObjectBinding(brick)->m_model = model;
	if (SupportsExtendedTextureStages() == 1) {
		ConfigureModelShadow(model, NULL, 1, NULL, 1);
	}
	RegisterCarBrickTextures(brick, NULL, 1, p_manager->m_car);
	return brick;
}

// Slot +0x10. Makes a brick object for every brick but the chassis, puts the
// chassis model on the car, and creates the car's shell manager; then
// attaches every brick.
// Retail 0x0043eb90 (inside the inventory entry at 0x0043eb40).
void __fastcall InitializeCarBrickManager(GameObject* p_object, void*)
{
	CarBrickManager* manager = (CarBrickManager*) p_object;
	g_looseBricks.Reset();
	InitializeCarBrickTemplate(manager);
	const CarBrickConfiguration* configuration = manager->m_configuration;
	if ((manager->m_flags & 0x800000) == 0) {
		manager->m_brickCount = 0;
		manager->m_bricks = (CarBrick**) GetMemoryHeap()->Allocate(
			configuration->m_count * sizeof(CarBrick*),
			"array of GM ptrs for carbricks"
		);
		CarBrick** slot = manager->m_bricks;
		for (LegoS32 index = 0; index < configuration->m_count; index++) {
			const CarBrickRecord* record = GetBrickRecord(configuration, index);
			if (IsChassisRecord(configuration, index)) {
				SetUpCarChassis(manager, record);
			}
			else {
				*slot = CreateCarBrick(manager, record);
				manager->m_brickCount++;
			}
			slot++;
		}
		CarShellManager* shell = NULL;
		void* storage = AllocateHeapMemory(sizeof(CarShellManager));
		if (storage != NULL) {
			shell = new (storage) CarShellManager();
		}
		manager->m_car->m_shellManager = shell;
		manager->m_car->m_shellManager->Initialise(manager->m_car);
	}
	manager->GameObject::Initialize();
	manager->m_attachedCount = 0;
	for (LegoS32 brickIndex = 0; brickIndex < configuration->m_count; brickIndex++) {
		if (!IsChassisRecord(configuration, brickIndex)) {
			CarBrick* brick = manager->m_bricks[brickIndex];
			DecompThiscallVoid(&brick->m_vtable->m_initialize, brick);
			brick->m_state = 0;
			manager->AttachBrick(brickIndex, 0.0f);
		}
	}
	manager->m_unk0x74 = 0;
}

// STUB: LEGORACERS2 0x0043f1c0
void KeepVector3Minimum(Vector3* p_value, const Vector3* p_other)
{
	if (p_value->m_x > p_other->m_x) {
		p_value->m_x = p_other->m_x;
	}
	if (p_value->m_y > p_other->m_y) {
		p_value->m_y = p_other->m_y;
	}
	if (p_value->m_z > p_other->m_z) {
		p_value->m_z = p_other->m_z;
	}
}

// STUB: LEGORACERS2 0x0043f200
void KeepVector3Maximum(Vector3* p_value, const Vector3* p_other)
{
	if (p_value->m_x < p_other->m_x) {
		p_value->m_x = p_other->m_x;
	}
	if (p_value->m_y < p_other->m_y) {
		p_value->m_y = p_other->m_y;
	}
	if (p_value->m_z < p_other->m_z) {
		p_value->m_z = p_other->m_z;
	}
}

// Slot +0x1c. Removes the bricks; on the final shutdown (flag 0x800000)
// also frees them, shuts the shell manager down and gives the car back its
// own model.
// Retail 0x0043f250 (inside the inventory entry at 0x0043f200).
void __fastcall RemoveCarBrickManager(GameObject* p_object, void*)
{
	CarBrickManager* manager = (CarBrickManager*) p_object;
	const CarBrickConfiguration* configuration = manager->m_configuration;
	LegoS32 count = configuration->m_count;
	LegoS32 index;
	for (index = count - 1; index >= 0; index--) {
		if (IsChassisRecord(configuration, index)) {
			continue;
		}
		CarBrick* brick = manager->m_bricks[index];
		GameObjectModelBinding* binding = ObjectBinding(brick);
		ModelResource* model = (ModelResource*) binding->m_model;
		RegisterCarBrickTextures(brick, NULL, 0, manager->m_car);
		if (SupportsExtendedTextureStages() == 1) {
			ConfigureModelShadow(model, NULL, 0, NULL, 1);
		}
		CollisionProxy* proxy = BrickField<CollisionProxy*>(brick->m_lifecycle0x54, 8);
		if (proxy != NULL) {
			DestroyCollisionProxy(&proxy);
		}
		binding->m_model = NULL;
		DecompThiscallVoid(&brick->m_vtable->m_remove, brick);
	}
	ObjectBinding((GameObject*) manager->m_car)->m_model = NULL;
	manager->GameObject::Remove();
	if ((manager->m_flags & 0x800000) == 0) {
		return;
	}
	manager->m_car->m_shellManager->ShutDown();
	CarShellManager* shell = manager->m_car->m_shellManager;
	if (shell != NULL) {
		shell->~CarShellManager();
		FreeHeapMemory(shell);
	}
	manager->m_car->m_shellManager = NULL;
	const LegoU8* pool = (const LegoU8*) g_gameController.m_brickPool;
	for (index = count - 1; index >= 0; index--) {
		const CarBrickRecord* record = GetBrickRecord(configuration, index);
		if (IsChassisRecord(configuration, index)) {
			ModelResource* chassis = (ModelResource*) FindCarDisplayModelResource(pool, NULL, record->m_brickId, 0);
			ConfigureModelShadow(chassis, NULL, 0, NULL, 1);
			ObjectBinding((GameObject*) manager->m_car)->m_model = manager->m_savedCarModel;
		}
		else {
			FindCarDisplayModelResource(pool, NULL, record->m_brickId, 0);
			CarBrick* brick = manager->m_bricks[index];
			if (brick != NULL) {
				DecompThiscall(&brick->m_vtable->m_destroy, brick, (LegoU32) 1);
			}
		}
	}
	GetMemoryHeap()->Free(manager->m_bricks);
}

// Slot +0x18. Bricks flying in from the pits attach when their time runs
// out, with the "PitAddBrick" sound.
// STUB: LEGORACERS2 0x0043f430
LegoU32 __fastcall UpdateCarBrickManager(GameObject* p_object, void*, LegoU32 p_delta)
{
	CarBrickManager* manager = (CarBrickManager*) p_object;
	LegoFloat delta = *(LegoFloat*) &p_delta;
	CarBrick** bricks = manager->m_bricks;
	for (LegoS32 index = 0; index < manager->m_brickCount; index++) {
		CarBrick* brick = bricks[index];
		if ((brick->m_state & c_carBrickFlyingIn) != 0) {
			brick->m_attachTime -= delta;
			if (brick->m_attachTime < 0.0f) {
				brick->m_state = (brick->m_state & ~c_carBrickFlyingIn) | c_carBrickAttached;
				FUN_004447d0(manager->m_car, NULL);
			}
		}
	}
	return 1;
}

// Knocks off every brick that is still on the car or flying in.
// STUB: LEGORACERS2 0x0043f4a0
void CarBrickManager::DetachAllBricks(LegoFloat p_unused)
{
	for (LegoS32 index = 0; index < m_brickCount; index++) {
		if ((m_bricks[index]->m_state & (c_carBrickKnockedOff | c_carBrickGone)) == 0) {
			DetachBrick(index, p_unused);
		}
	}
}

// Knocks off the first attached brick; 0 when none is left.
// FUNCTION: LEGORACERS2 0x0043f4e0
LegoBool32 CarBrickManager::DetachFirstBrick(LegoFloat p_unused)
{
	for (LegoS32 index = 0; index < m_brickCount; index++) {
		if ((m_bricks[index]->m_state & c_carBrickAttached) != 0) {
			DetachBrick(index, p_unused);
			return TRUE;
		}
	}
	return FALSE;
}

// Brings back the last loose brick, flying in over p_time seconds.
// FUNCTION: LEGORACERS2 0x0043f520
LegoBool32 CarBrickManager::ReattachLastBrick(LegoFloat p_time)
{
	for (LegoS32 index = m_brickCount; index > 0; index--) {
		if ((m_bricks[index - 1]->m_state & c_carBrickKnockedOff) != 0) {
			AttachBrick(index - 1, p_time);
			return TRUE;
		}
	}
	return FALSE;
}

// Knocks one brick off: it plays "BrickLost", becomes a loose body with the
// car's velocity and a random push, and leaves the car's collision shape.
// STUB: LEGORACERS2 0x0043f560
void CarBrickManager::DetachBrick(LegoS32 p_index, LegoFloat)
{
	FUN_004447e0(m_car, NULL);
	CarBrick* brick = m_bricks[p_index];
	brick->m_offTime = 0.0f;
	brick->m_state = (brick->m_state & ~c_carBrickAttached) | c_carBrickKnockedOff;
	AttachCollisionProxy(ObjectCollisionProxy(brick));
	brick->m_physical.m_parentValue = BrickField<LegoU32>(m_car->m_racer, 0x60) + 2;
	LegoFloat pushX = NextBrickRandom() - 0.5f;
	LegoFloat pushY = NextBrickRandom();
	LegoFloat pushZ = NextBrickRandom() - 0.5f;
	brick->m_pendingVelocity = m_car->m_physical.m_linearVelocity;
	brick->m_pendingForce.m_x = pushX * 8000.0f;
	brick->m_pendingForce.m_y = pushY * 8000.0f;
	brick->m_pendingForce.m_z = pushZ * 8000.0f;
	brick->m_pendingFlags |= 3;
	m_car->m_shellManager->RemoveBrick(p_index);
	g_looseBricks.Add(brick);
	m_attachedCount--;
}

// Puts a brick back on the car, at once (p_time 0) or flying in over
// p_time seconds, and adds it to the car's collision shape.
// STUB: LEGORACERS2 0x0043f710
void CarBrickManager::AttachBrick(LegoS32 p_index, LegoFloat p_time)
{
	CarBrick* brick = m_bricks[p_index];
	g_looseBricks.Remove(brick);
	DetachCollisionProxy(ObjectCollisionProxy(brick));
	brick->m_physical.m_parentValue = BrickField<LegoU32>(m_car->m_racer, 0x60);
	brick->m_state &= ~c_carBrickGone;
	if ((brick->m_flags & 2) != 0) {
		brick->m_flags &= ~2;
	}
	ShowGameObject(brick);
	if ((brick->m_flags & 4) != 0) {
		brick->m_flags &= ~4;
	}
	brick->ClearPendingMotion();
	brick->m_state &= ~c_carBrickKnockedOff;
	if (p_time == 0.0f) {
		brick->m_state |= c_carBrickAttached;
	}
	else {
		brick->m_pendingForce.m_x = 0.0f;
		brick->m_pendingForce.m_y = 0.0f;
		brick->m_pendingForce.m_z = 0.0f;
		brick->m_pendingVelocity.m_x = 0.0f;
		brick->m_pendingVelocity.m_y = 0.0f;
		brick->m_pendingVelocity.m_z = 0.0f;
		brick->m_pendingFlags |= 3;
		brick->m_state |= c_carBrickFlyingIn;
		brick->m_attachTime = p_time;
	}
	m_car->m_shellManager->AddBrick(p_index, brick);
	m_attachedCount++;
}

// ---------------------------------------------------------------------------
// CarBrick

void __fastcall InitializeCarBrick(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateCarBrick(GameObject* p_object, void*, LegoU32 p_delta);
void __fastcall RemoveCarBrick(GameObject* p_object, void*);
LegoU32 __fastcall MoveCarBrick(GameObject* p_object, void*);
LegoU32 __fastcall ApplyCarBrickForces(GameObject* p_object, void*);
static LegoU32 __fastcall GetCarBrickSize(GameObject*, void*);
static void __fastcall EmitCarBrickContactDust(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact);
static LegoU32 __fastcall MoveCarBrickLifecycle(PhysicalLifecycleState* p_state, void*);
static LegoU32 __fastcall ApplyCarBrickLifecycleForces(PhysicalLifecycleState* p_state, void*);

struct CarBrickDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getSize)(GameObject*, void*);
};

// Retail table 0x0053150c.
static const CarBrickDispatch g_carBrickDispatch = {
	{&DestroyCharacterVisualHead,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeCarBrick,
	 &GameObjectBaseZero,
	 (GameObjectDispatchView::ValueArgument) &UpdateCarBrick,
	 &RemoveCarBrick,
	 &MoveCarBrick,
	 &ApplyCarBrickForces,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawFoyerModelRenderObject,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 (GameObjectDispatchView::Update) &UpdateFoyerModelRenderRegion},
	&GetCarBrickSize
};

#define CAR_BRICK_CALLBACK(p_function) ((void(__cdecl*)())(p_function))
// Retail table 0x005314bc.
static const PhysicalLifecycleDispatch g_carBrickLifecycleDispatch = {
	{CAR_BRICK_CALLBACK(&IsLifecycleActive),
	 CAR_BRICK_CALLBACK(&GetLifecycleParentValue),
	 CAR_BRICK_CALLBACK(&GameObjectBaseTrue),
	 CAR_BRICK_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 CAR_BRICK_CALLBACK(&EmitCarBrickContactDust),
	 CAR_BRICK_CALLBACK(&GetLifecyclePosition),
	 CAR_BRICK_CALLBACK(&GetLifecycleRotation),
	 CAR_BRICK_CALLBACK(&GetLifecycleOrientation),
	 CAR_BRICK_CALLBACK(&SetLifecyclePosition),
	 CAR_BRICK_CALLBACK(&SetLifecycleOrientation),
	 CAR_BRICK_CALLBACK(&GetLifecycleParent),
	 CAR_BRICK_CALLBACK(&MoveCarBrickLifecycle),
	 CAR_BRICK_CALLBACK(&ApplyCarBrickLifecycleForces),
	 CAR_BRICK_CALLBACK(&GameObjectBaseZeroOneArgument),
	 CAR_BRICK_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 CAR_BRICK_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 CAR_BRICK_CALLBACK(&CaptureLifecycleTransform),
	 CAR_BRICK_CALLBACK(&GetCapturedLifecycleTransform),
	 CAR_BRICK_CALLBACK(&DestroyCharacterVisualHeadLifecycle),
	 CAR_BRICK_CALLBACK(&ClearLifecycleMotion)}
};
#undef CAR_BRICK_CALLBACK

// Type 0xb00; the base part is the character head's constructor
// (0x0043f8d0, CharacterVisualHeadInstance).
// STUB: LEGORACERS2 0x0043f870
CarBrick::CarBrick(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass11, p_template, (LegoU8*) this + 0x58)
{
	InitializeCharacterVisualHeadBase(this, p_template);
	CarBrickTemplate* source = (CarBrickTemplate*) p_template;
	m_manager = source->m_manager;
	m_record = source->m_record;
	m_pendingFlags = 0;
	m_unk0x1bc = 0;
	m_vtable = &g_carBrickDispatch.m_base;
	m_physical.m_base.m_vtable = (const GameLifecycleDispatchView*) &g_carBrickLifecycleDispatch;
}

// Retail 0x0043f910 (slot +0x50; inside the inventory entry at 0x0043f8d0).
static LegoU32 __fastcall GetCarBrickSize(GameObject*, void*)
{
	return sizeof(CarBrick);
}

static GameObject* CarBrickRacer(CarBrick* p_brick)
{
	return p_brick->m_manager->m_car->m_racer;
}

// Slot +0x10.
// STUB: LEGORACERS2 0x0043f920
void __fastcall InitializeCarBrick(GameObject* p_object, void*)
{
	CarBrick* brick = (CarBrick*) p_object;
	InitializeFoyerModelRenderObject(brick);
	brick->m_flags = (brick->m_flags & 0xffe03fff) | 0x2000;
	if ((brick->m_flags & 0x800000) == 0 && ((LegoRacer*) CarBrickRacer(brick))->CanUseShield() == 1) {
		RegisterCharacterVisualBindingAssociation(&g_gameController, NULL, brick->m_unk0x48, 0.0f);
	}
}

// Slot +0x1c.
// STUB: LEGORACERS2 0x0043f970
void __fastcall RemoveCarBrick(GameObject* p_object, void*)
{
	CarBrick* brick = (CarBrick*) p_object;
	if (((LegoRacer*) CarBrickRacer(brick))->CanUseShield() == 1) {
		UnregisterCharacterVisualBindingAssociation(&g_gameController, NULL, brick->m_unk0x48);
	}
	CarDisplayModelRemove(brick, NULL);
}

// Copies the racer's tint onto a model binding, as the car does for itself.
static void CopyRacerTint(GameObject* p_racer, GameObjectModelBinding* p_binding)
{
	p_binding->m_boundMinimumX = BrickField<LegoS16>(p_racer, 0x1cc);
	RefreshCharacterVisualModelFlags(p_binding, NULL);
	UpdateCharacterVisualBindingTransform(p_binding, NULL, &BrickField<LegoS32>(p_racer, 0x1c4));
	p_binding->m_flags |= 0x20;
	if (BrickField<LegoFloat>(p_racer, 0x1ac) > 0.0f) {
		SetCharacterVisualBindingAssociationValue(
			&g_gameController,
			NULL,
			p_binding,
			BrickField<LegoFloat>(p_racer, 0x1b0)
		);
	}
}

// Slot +0x18. A loose brick fades between 5 and 7 seconds and then hides.
// An attached brick follows the car (position and turn from its record); a
// brick flying in spirals down onto its place and sparkles.
// Retail 0x0043f9b0 (inside the inventory entry at 0x0043f970).
static LegoU32 __fastcall UpdateCarBrick(GameObject* p_object, void*, LegoU32 p_delta)
{
	CarBrick* brick = (CarBrick*) p_object;
	LegoFloat delta = *(LegoFloat*) &p_delta;
	if ((brick->m_state & c_carBrickKnockedOff) != 0) {
		brick->m_offTime += delta;
		LegoU32 recycled = (brick->m_state >> 4) & 1;
		LegoBool32 fading = TRUE;
		if (brick->m_offTime < 5.0f) {
			if (recycled == 0) {
				fading = FALSE;
			}
			else {
				brick->m_offTime = 5.0f;
			}
		}
		if (fading) {
			DetachCollisionProxy(ObjectCollisionProxy(brick));
			LegoFloat fade = (brick->m_offTime - 5.0f) / (7.0f - 5.0f);
			SetFoyerSceneTargetAnimation(brick, NULL, 0);
			brick->m_modelFade = fade;
			if ((brick->m_flags & 2) != 2) {
				brick->m_flags |= 2;
			}
		}
		if (brick->m_offTime < 7.0f && ((brick->m_state >> 3) & 1) == 0) {
			return 1;
		}
		brick->m_state = (brick->m_state & ~c_carBrickRecycled) | c_carBrickGone;
		if ((brick->m_flags & 2) != 2) {
			brick->m_flags |= 2;
		}
		HideGameObject(brick);
		if ((brick->m_flags & 4) != 4) {
			brick->m_flags |= 4;
		}
		SetFoyerSceneTargetAnimation(brick, NULL, 1);
		BrickField<LegoU8>(brick->m_lifecycle0x54, 0xa0) = 0;
		DetachCollisionProxy(ObjectCollisionProxy(brick));
		return 1;
	}
	if ((brick->m_state & c_carBrickGone) != 0) {
		return 1;
	}

	LegoCar* car = brick->m_manager->m_car;
	GameObject* racer = car->m_racer;
	PhysicalLifecycleState* carState = &car->m_physical;
	Vector3 carPosition = *carState->GetTransformDispatch()->m_position(carState, NULL);
	carPosition.Add(&BrickField<Vector3>(racer, 0x130));
	Quaternion carOrientation = *StateOrientation(carState);
	carOrientation.MultiplyRight(&BrickField<Quaternion>(racer, 0x13c));

	GameObject* owner = brick->m_manager->m_car->m_racer;
	GameObjectModelBinding* binding = ObjectBinding(brick);
	LegoBool32 hasOwner = owner != NULL;
	if ((brick->m_state & c_carBrickAttached) != 0) {
		if (hasOwner) {
			brick->m_modelFade = BrickField<LegoFloat>(owner, 0x70);
			if (((LegoRacer*) owner)->CanUseShield() == 1) {
				CopyRacerTint(owner, binding);
			}
		}
	}
	else {
		brick->m_modelFade = 0.0f;
		binding->m_boundMinimumX = -1;
		if (binding->m_boundMinimumY == -1) {
			binding->m_flags &= ~0x10;
		}
		else {
			binding->m_flags |= 0x10;
		}
		binding->m_boundMinimumY = -1;
	}
	if (hasOwner) {
		if (BrickField<LegoU32>(owner, 0x80) != 0) {
			brick->m_modelUnk0x184 = 1;
		}
		else {
			brick->m_modelUnk0x188 = BrickField<LegoU32>(owner, 0x84);
			brick->m_modelUnk0x184 = 0;
		}
	}

	Vector3 offset = brick->m_record->m_offset;
	Matrix3 rotation;
	rotation.FUN_004a4d30(&carOrientation.m_x);
	offset.FUN_004a4e00(&rotation);
	Vector3 position = offset;
	position.Add(&carPosition);
	Quaternion orientation = carOrientation;
	if (brick->m_record->m_orientation != 0) {
		orientation.MultiplyRight(brick->GetOrientation());
	}
	if ((brick->m_state & c_carBrickAttached) != 0) {
		SetStatePosition(&brick->m_physical, &position);
		SetStateOrientation(&brick->m_physical, &orientation);
		return 1;
	}

	// Flying in: spiral down while m_attachTime runs out.
	LegoFloat time = brick->m_attachTime;
	LegoFloat angle = 3.1415927f * 0.0055555557f * (time * 360.0f);
	position.m_x += 1.3f * (LegoFloat) cos(angle) * time;
	position.m_y += time * 1.5f;
	position.m_z += 1.3f * (LegoFloat) sin(angle) * time;
	LegoFloat half = angle * time * 0.5f;
	Quaternion spin;
	spin.m_x = 0.0f;
	spin.m_y = (LegoFloat) sin(half);
	spin.m_z = 0.0f;
	spin.m_w = (LegoFloat) cos(half);
	spin.MultiplyRight(&orientation);
	SetStatePosition(&brick->m_physical, &position);
	SetStateOrientation(&brick->m_physical, &spin);
	AddEffectsBrickSparkle(BrickField<void*>(g_gameController.m_effectsManager, 0x60), NULL, &position);
	return 1;
}

// Slot +0x24: only a loose brick takes forces.
// STUB: LEGORACERS2 0x0043ffc0
LegoU32 __fastcall ApplyCarBrickForces(GameObject* p_object, void*)
{
	if ((((CarBrick*) p_object)->m_state & c_carBrickKnockedOff) != 0) {
		return ApplyFoyerModelRenderForces(p_object, NULL);
	}
	return 0;
}

// STUB: LEGORACERS2 0x0043ffe0
void CarBrick::ClearPendingMotion()
{
	m_pendingForce.m_x = 0.0f;
	m_pendingForce.m_y = 0.0f;
	m_pendingForce.m_z = 0.0f;
	m_pendingFlags = 0;
	m_pendingVelocity.m_x = 0.0f;
	m_pendingVelocity.m_y = 0.0f;
	m_pendingVelocity.m_z = 0.0f;
}

// The brick's turn on the car: one of four quarter turns about Y.
// STUB: LEGORACERS2 0x00440070
const Quaternion* CarBrick::GetOrientation()
{
	static Quaternion turns[4];
	static LegoBool32 initialized = FALSE;
	if (!initialized) {
		initialized = TRUE;
		turns[0].m_x = 0.0f;
		turns[0].m_y = 0.0f;
		turns[0].m_z = 0.0f;
		turns[0].m_w = 1.0f;
		turns[1].m_x = 0.0f;
		turns[1].m_y = 0.70711f;
		turns[1].m_z = 0.0f;
		turns[1].m_w = 0.70711f;
		turns[2].m_x = 0.0f;
		turns[2].m_y = 1.0f;
		turns[2].m_z = 0.0f;
		turns[2].m_w = 0.0f;
		turns[3].m_x = 0.0f;
		turns[3].m_y = 0.70711f;
		turns[3].m_z = 0.0f;
		turns[3].m_w = -0.70711f;
	}
	LegoS32 turn = m_record->m_orientation;
	if (turn >= 0 && turn < 4) {
		return &turns[turn];
	}
	return &turns[0];
}

// Slot +0x20: a loose brick takes the push DetachBrick queued, then moves.
// STUB: LEGORACERS2 0x004401e0
LegoU32 __fastcall MoveCarBrick(GameObject* p_object, void*)
{
	CarBrick* brick = (CarBrick*) p_object;
	if ((brick->m_state & c_carBrickKnockedOff) == 0) {
		return 0;
	}
	if (brick->m_pendingFlags != 0) {
		if ((brick->m_pendingFlags & 1) != 0) {
			brick->m_physical.m_force = brick->m_pendingForce;
		}
		if ((brick->m_pendingFlags & 2) != 0) {
			Vector3 velocity = brick->m_pendingVelocity;
			brick->m_physical.m_linearVelocity = velocity;
			LegoFloat mass = brick->m_physical.m_mass;
			brick->m_physical.m_linearMomentum.m_x = velocity.m_x * mass;
			brick->m_physical.m_linearMomentum.m_y = velocity.m_y * mass;
			brick->m_physical.m_linearMomentum.m_z = velocity.m_z * mass;
		}
		brick->m_pendingFlags = 0;
	}
	return IntegrateFoyerModelRenderMotion(p_object, NULL);
}

// Physical-state slot +0x10: dust where a brick hits something, in the
// colour of the surface it hit (as the character body does).
// Retail 0x004402b0 (inside the inventory entry at 0x004401e0).
static void __fastcall EmitCarBrickContactDust(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact)
{
	PhysicalLifecycleState* first = (PhysicalLifecycleState*) p_contact->m_first;
	PhysicalLifecycleState* other = (PhysicalLifecycleState*) p_contact->m_second;
	Vector3 position = p_contact->m_point;
	position.Add(first->GetTransformDispatch()->m_position(first, NULL));
	if (p_contact->m_second == *(GameLifecycleComponent**) ((LegoU8*) p_state - 4)) {
		other = first;
	}
	struct ContactMaterial {
		Vector3 m_values;
		LegoU32 m_color;
		LegoU16 m_kind;
		LegoU16 m_flags;
	} material;
	material.m_values.m_x = 1.0f;
	material.m_values.m_y = 0.0f;
	material.m_values.m_z = 0.0f;
	material.m_color = 0;
	material.m_kind = 0;
	material.m_flags = 2;
	typedef void(__fastcall * GetMaterial)(PhysicalLifecycleState*, void*, ContactMaterial*, const Vector3*, LegoFloat);
	(*(GetMaterial*) ((const LegoU8*) other->m_base.m_vtable + 0x0c))(other, NULL, &material, &position, 1.0f);
	LegoU32 color;
	ReorderCharacterCollisionColor(&color, NULL, &material.m_color);
	EmitCharacterCollisionDust(
		NULL,
		NULL,
		&position,
		GetCharacterCollisionSpeed(&p_contact->m_relativeVelocity, NULL),
		color,
		material.m_values.m_z
	);
}

// Registers or removes the brick's track-texture animation with its car.
// STUB: LEGORACERS2 0x004405d0
void __fastcall RegisterCarBrickTextures(CarBrick* p_brick, void*, LegoU32 p_register, LegoCar* p_car)
{
	p_car->RegisterTrackTextures(p_register, ObjectBinding(p_brick));
}

// Retail 0x004405f0 (physical-state slot +0x2c; inside the inventory entry at 0x004405d0).
static LegoU32 __fastcall MoveCarBrickLifecycle(PhysicalLifecycleState* p_state, void*)
{
	return MoveCarBrick((GameObject*) ((LegoU8*) p_state - 0x58), NULL);
}

// Retail 0x00440600 (physical-state slot +0x30; inside the inventory entry at 0x004405d0).
static LegoU32 __fastcall ApplyCarBrickLifecycleForces(PhysicalLifecycleState* p_state, void*)
{
	return ApplyCarBrickForces((GameObject*) ((LegoU8*) p_state - 0x58), NULL);
}

// ---------------------------------------------------------------------------
// CarShellManager

static CollisionProxy* BrickProxy(CarBrick* p_brick)
{
	return ObjectCollisionProxy(p_brick);
}

// Places a brick's proxy at its spot and turn on the car.
static void PlaceBrickProxy(CollisionProxy* p_proxy, CarBrick* p_brick)
{
	Matrix3 rotation;
	rotation.FUN_004a4d30(&p_brick->GetOrientation()->m_x);
	CollisionServiceObject* service = g_collisionProxyService;
	service->m_vtable->m_setTransform(
		service,
		NULL,
		p_proxy,
		(const Vector3*) FUN_00440060(p_brick, NULL),
		&rotation,
		1
	);
}

static LegoBool32 IsShellEmpty(const CarShellManager* p_shell)
{
	return p_shell->m_proxies == NULL && p_shell->m_count == 0 && p_shell->m_resource == NULL &&
		   p_shell->m_chassisCollision == NULL;
}

// FUNCTION: LEGORACERS2 0x004451b0
CarShellManager::CarShellManager()
{
	m_count = 0;
	m_proxies = NULL;
	m_carProxy = NULL;
	m_chassisCollision = NULL;
	m_shellProxy = NULL;
	m_resource = NULL;
	m_radius = 0.0f;
}

// STUB: LEGORACERS2 0x004451e0
CarShellManager::~CarShellManager()
{
	if (!IsShellEmpty(this)) {
		ReportFatalError("cCarShellManager Is Not Shutdown.");
	}
}

// PS2 CarShellManager::ShutDownObject's check.
// STUB: LEGORACERS2 0x00445210
void CarShellManager::CheckInitialised()
{
	if (IsShellEmpty(this)) {
		ReportFatalError("cCarShellManager Is Not Initialised.");
	}
}

// One proxy per brick, placed on the car; the last entry is the chassis.
// STUB: LEGORACERS2 0x00445240
void CarShellManager::CreateBrickProxies(CarBrick** p_bricks, LegoS32 p_count)
{
	m_count = p_count + 1;
	m_proxies = (CollisionProxy**) AllocateHeapMemory(m_count * sizeof(CollisionProxy*));
	m_proxies[p_count] = m_shellProxy;
	for (LegoS32 index = 0; index < p_count; index++) {
		PlaceBrickProxy(BrickProxy(p_bricks[index]), p_bricks[index]);
		m_proxies[index] = BrickProxy(p_bricks[index]);
	}
}

// FUNCTION: LEGORACERS2 0x004452e0
void CarShellManager::FreeBrickProxies()
{
	FreeHeapMemory(m_proxies);
}

// Builds the car's shape from the chassis's collision model and the bricks
// and hands it to the car's proxy.
// STUB: LEGORACERS2 0x004452f0
void CarShellManager::Initialise(LegoCar* p_car)
{
	// Retail calls the destructor's check (0x004451e0) here.
	if (!IsShellEmpty(this)) {
		ReportFatalError("cCarShellManager Is Not Shutdown.");
	}
	m_minimum.m_x = -2.0f;
	m_minimum.m_y = 0.0f;
	m_minimum.m_z = -2.0f;
	m_maximum.m_x = 2.0f;
	m_maximum.m_y = 3.0f;
	m_maximum.m_z = 2.0f;
	m_carProxy = ObjectCollisionProxy(p_car);
	ModelResource* model = (ModelResource*) ObjectBinding(p_car)->m_model;
	m_chassisCollision = model->m_collisionData;
	m_shellProxy = CreateCollisionProxy((CollisionModelView*) m_chassisCollision, 0);
	DetachCollisionProxy(m_shellProxy);
	CarBrickManager* bricks = p_car->m_brickManager;
	CreateBrickProxies(bricks->m_bricks, bricks->m_brickCount);
	GenerateCollisionBoundingBox(&m_resource, m_proxies, m_count, &m_minimum, &m_maximum);
	UpdateRadius();
	SetCollisionProxyModel(g_collisionProxyService, NULL, m_carProxy, m_resource);
	DetachCollisionProxy(m_carProxy);
	AttachCollisionProxy(m_carProxy);
}

// STUB: LEGORACERS2 0x004453f0
void CarShellManager::ShutDown()
{
	CheckInitialised();
	ReleaseCollisionResource(&m_resource);
	FreeBrickProxies();
	DestroyCollisionProxy(&m_shellProxy);
	SetCollisionProxyModel(g_collisionProxyService, NULL, m_carProxy, m_chassisCollision);
	m_resource = NULL;
	m_proxies = NULL;
	m_count = 0;
	m_carProxy = NULL;
	m_chassisCollision = NULL;
	m_shellProxy = NULL;
}

// STUB: LEGORACERS2 0x00445450
void CarShellManager::RemoveBrick(LegoS32 p_index)
{
	if (p_index < 0 || p_index > m_count) {
		ReportFatalError("Bad Brick Index.");
	}
	m_proxies[p_index] = NULL;
	GenerateCollisionBoundingBox(&m_resource, m_proxies, m_count, &m_minimum, &m_maximum);
	UpdateRadius();
}

// STUB: LEGORACERS2 0x004454b0
void CarShellManager::AddBrick(LegoS32 p_index, CarBrick* p_brick)
{
	if (p_index < 0 || p_index > m_count) {
		ReportFatalError("Bad Brick Index.");
	}
	m_proxies[p_index] = BrickProxy(p_brick);
	PlaceBrickProxy(m_proxies[p_index], p_brick);
	GenerateCollisionBoundingBox(&m_resource, m_proxies, m_count, &m_minimum, &m_maximum);
	UpdateRadius();
	DetachCollisionProxy(m_carProxy);
	AttachCollisionProxy(m_carProxy);
}

// The radius of the merged box: the farther of its two corners from the
// origin (centre +0x00, half extents +0x30 of the resource's box at +0x10).
// STUB: LEGORACERS2 0x00445560
void CarShellManager::UpdateRadius()
{
	const LegoU8* box = BrickField<const LegoU8*>(m_resource, 0x10);
	const Vector3* centre = (const Vector3*) box;
	const Vector3* extent = (const Vector3*) (box + 0x30);
	Vector3 low;
	low.m_x = centre->m_x - extent->m_x;
	low.m_y = centre->m_y - extent->m_y;
	low.m_z = centre->m_z - extent->m_z;
	Vector3 high;
	high.m_x = centre->m_x + extent->m_x;
	high.m_y = centre->m_y + extent->m_y;
	high.m_z = centre->m_z + extent->m_z;
	LegoFloat lowSquared = low.m_x * low.m_x + low.m_y * low.m_y + low.m_z * low.m_z;
	LegoFloat highSquared = high.m_z * high.m_z + high.m_y * high.m_y + high.m_x * high.m_x;
	if (lowSquared > highSquared) {
		highSquared = lowSquared;
	}
	m_radius = (LegoFloat) sqrt(highSquared);
}
