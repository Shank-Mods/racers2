#include "game/modes/bonuspickup.h"

#include "core/strings/charbuffer128.h"
#include "core/strings/charbuffer24.h"
#include "frontend/preview/cardisplay.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/session/gamecontrollersession.h"
#include "game/weapons/weaponsmanager.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisioncontacts.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/core/renderer.h"
#include "render/models/modelrendering.h"
#include "scene/effects/effectexplosions.h"
#include "scene/effects/effectsmanager.h"
#include "scene/objects/foyermodelrender.h"
#include "scene/terrain/terrain.h"

#include <math.h>
#include <new.h>
#include <string.h>

// Retail .rdata 0x00534470.
static const LegoFloat c_bonusPickupPi = 3.14159274f;

// The bob of the model: one cycle every 0.75 s. Retail computes the rate in
// the static initializer at 0x00495ac0.
// GLOBAL: LEGORACERS2 0x005781f0
LegoFloat g_bonusPickupBobRate = 1.0f / 0.75f;

// The collected model's flight takes 1 s. Retail computes the rate in the
// static initializer at 0x00495af0.
// GLOBAL: LEGORACERS2 0x005780d0
LegoFloat g_bonusPickupFlightRate = 1.0f / 1.0f;

// The record the bobbing model is built from; its path is set from the bonus
// game manager (+0xdc) before each build.
// GLOBAL: LEGORACERS2 0x005780e0
FoyerModelRenderTemplate g_bonusPickupModelTemplate;

// The event a touching racer gets. Retail builds it in the static
// initializer at 0x00491970.
// GLOBAL: LEGORACERS2 0x00576f68
CharBuffer24 g_bonusPickupEventName("HIT A BONUS PICKUP");

GameObject* __fastcall DestroyBonusPickup(GameObject* p_object, void*, LegoU32 p_flags);
void __fastcall DestructBonusPickup(GameObject* p_object, void*);
static void __fastcall InitializeBonusPickup(GameObject* p_object, void*);
void __fastcall RemoveBonusPickup(GameObject* p_object, void*);
static LegoU32 __fastcall UpdateBonusPickup(GameObject* p_object, void*, LegoFloat p_elapsed);
void __fastcall DrawBonusPickup(GameObject* p_object, void*);
static LegoU32 __fastcall TouchBonusPickup(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact);
LegoU32 __fastcall MoveBonusPickup(GameObject* p_object, void*);
static LegoU32 __fastcall MoveBonusPickupFromLifecycle(PhysicalLifecycleState* p_state, void*);
static GameObject* __fastcall DestroyBonusPickupFromLifecycle(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags);

static const void* __fastcall GetBonusPickupTypeAddress(GameObject* p_object, void*)
{
	// Retail 0x40ec90 is the shared LEA EAX,[ECX+4]; RET body.
	return &p_object->m_type;
}

#define BONUS_PICKUP_CALLBACK(p_function) ((void(__cdecl*)())(p_function))
// Retail table 0x00534490: the physical model's lifecycle table with this
// class's move (+0x2c), touch (+0x34) and destroy (+0x48).
static const PhysicalLifecycleDispatch g_bonusPickupLifecycleDispatch = {
	{BONUS_PICKUP_CALLBACK(&IsLifecycleActive),
	 BONUS_PICKUP_CALLBACK(&GetLifecycleParentValue),
	 BONUS_PICKUP_CALLBACK(&GameObjectBaseTrue),
	 BONUS_PICKUP_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 BONUS_PICKUP_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 BONUS_PICKUP_CALLBACK(&GetLifecyclePosition),
	 BONUS_PICKUP_CALLBACK(&GetLifecycleRotation),
	 BONUS_PICKUP_CALLBACK(&GetLifecycleOrientation),
	 BONUS_PICKUP_CALLBACK(&SetLifecyclePosition),
	 BONUS_PICKUP_CALLBACK(&SetLifecycleOrientation),
	 BONUS_PICKUP_CALLBACK(&GetLifecycleParent),
	 BONUS_PICKUP_CALLBACK(&MoveBonusPickupFromLifecycle),
	 BONUS_PICKUP_CALLBACK(&ApplyFoyerLifecycleForces),
	 BONUS_PICKUP_CALLBACK(&TouchBonusPickup),
	 BONUS_PICKUP_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 BONUS_PICKUP_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 BONUS_PICKUP_CALLBACK(&CaptureLifecycleTransform),
	 BONUS_PICKUP_CALLBACK(&GetCapturedLifecycleTransform),
	 BONUS_PICKUP_CALLBACK(&DestroyBonusPickupFromLifecycle),
	 BONUS_PICKUP_CALLBACK(&ClearLifecycleMotion)}
};
#undef BONUS_PICKUP_CALLBACK

// Retail table 0x005344e0. Its slot +0x50 is the first word of the factory
// table that follows it (0x00534530).
static const FoyerModelRenderDispatch g_bonusPickupDispatch = {
	{&DestroyBonusPickup,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeBonusPickup,
	 &GameObjectBaseTrue,
	 (GameObjectDispatchView::ValueArgument) &UpdateBonusPickup,
	 &RemoveBonusPickup,
	 &MoveBonusPickup,
	 &ApplyFoyerModelRenderForces,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &DrawBonusPickup,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 (GameObjectDispatchView::Update) &UpdateFoyerModelRenderRegion},
	&GetBonusPickupTypeAddress
};

static inline PhysicalLifecycleState* GetObjectLifecycle(GameObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object + 0x58);
}

static inline const Vector3* GetObjectPosition(GameObject* p_object)
{
	PhysicalLifecycleState* state = GetObjectLifecycle(p_object);
	return DecompThiscall(&state->GetTransformDispatch()->m_position, state);
}

static inline void SetObjectPosition(GameObject* p_object, const Vector3* p_position)
{
	PhysicalLifecycleState* state = GetObjectLifecycle(p_object);
	DecompThiscallVoid(&state->GetTransformDispatch()->m_setPosition, state, p_position);
}

// The collision proxy of the part at 0x58.
static inline CollisionProxy* GetObjectCollisionProxy(GameObject* p_object)
{
	return GetObjectLifecycle(p_object)->m_base.m_collisionProxy;
}

// Flag 8 hides an object; clearing it also raises flag 0x2000000. Retail
// also tests for 0x2000000 after setting flag 8, which cannot apply.
static inline void HideBonusPickupObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 8) {
		p_object->m_flags |= 8;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

static inline void ShowBonusPickupObject(GameObject* p_object)
{
	if ((p_object->m_flags & 8) != 0) {
		p_object->m_flags &= ~8u;
		if ((p_object->m_flags & 8) == 0) {
			p_object->m_flags |= 0x2000000;
		}
	}
}

// Queues the pickup for the weapons manager's bonus pickup renderer (kind 4
// of the renderer's first sorted list: the renderer's slot +0x0c with the
// pickup), sorted by the pickup's position. The weapon pickups' version is
// QueueWeaponPickupDraw (0x004911e0).
// STUB: LEGORACERS2 0x004917c0
void __fastcall QueueBonusPickupDraw(WeaponsManager* p_manager, void*, GameObject* p_pickup)
{
	LegoS32 sortKey = GetModelPointSortKey(g_displayRenderer, NULL, GetObjectPosition(p_pickup));
	RendererLookupTableState* queue = g_displayRenderer->m_drawLookupTables[0];
	typedef void(__fastcall * Insert)(RendererLookupTableState*, void*, LegoU32, LegoU32, LegoU32, LegoS32);
	(*(const Insert*) queue->m_vtable)(queue, NULL, 4, (LegoU32) p_pickup, (LegoU32) &p_manager->m_bonusPickup, sortKey);
}

// Retail builds the type word with the unrecovered helper at 0x00401410.
// STUB: LEGORACERS2 0x00495b10
BonusPickup* __fastcall ConstructBonusPickup(BonusPickup* p_object, void*, GameObjectTemplate* p_template)
{
	ConstructFoyerModelRenderObject(p_object, NULL, 0xa00, p_template);
	p_object->m_vtable = &g_bonusPickupDispatch.m_object;
	p_object->m_state = BonusPickup::e_stateOff;
	p_object->m_bonusModel = NULL;
	GetObjectLifecycle(p_object)->m_base.m_vtable = (const GameLifecycleDispatchView*) &g_bonusPickupLifecycleDispatch;
	return p_object;
}

// STUB: LEGORACERS2 0x00495b50
GameObject* __fastcall DestroyBonusPickup(GameObject* p_object, void*, LegoU32 p_flags)
{
	DestructBonusPickup(p_object, NULL);
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// STUB: LEGORACERS2 0x00495b70
void __fastcall DestructBonusPickup(GameObject* p_object, void*)
{
	p_object->m_vtable = &g_bonusPickupDispatch.m_object;
	GetObjectLifecycle(p_object)->m_base.m_vtable = (const GameLifecycleDispatchView*) &g_bonusPickupLifecycleDispatch;
	DestructFoyerModelRenderObject(p_object, NULL);
}

// A "NoName" physical model without a parent, at the origin, mass 1, unit
// inertia; the path is filled in later.
// STUB: LEGORACERS2 0x00495ba0
void InitializeBonusPickupModelTemplate()
{
	FoyerModelRenderTemplate* model = &g_bonusPickupModelTemplate;
	model->m_base.m_flags = 2;
	model->m_base.m_first = CharBuffer24("NoName");
	model->m_base.m_second = CharBuffer24("");
	model->m_physical.m_position.m_x = 0.0f;
	model->m_physical.m_position.m_y = 0.0f;
	model->m_physical.m_position.m_z = 0.0f;
	model->m_physical.m_orientation.m_x = 0.0f;
	model->m_physical.m_orientation.m_y = 0.0f;
	model->m_physical.m_orientation.m_z = 0.0f;
	model->m_physical.m_orientation.m_w = 1.0f;
	model->m_physical.m_contactFriction = 0.5f;
	model->m_physical.m_contactResponse = 0.5f;
	model->m_physical.m_propertyIndex = 0;
	model->m_physical.m_mass = 1.0f;
	model->m_physical.m_inertia.m_x = 1.0f;
	model->m_physical.m_inertia.m_y = 1.0f;
	model->m_physical.m_inertia.m_z = 1.0f;
	CharBuffer128 path("");
	memcpy(model->m_path, path.m_data, sizeof(model->m_path));
	model->m_childFlags &= ~3u;
}

struct BonusPickupModelTemplateStartup {
	BonusPickupModelTemplateStartup() { InitializeBonusPickupModelTemplate(); }
};
static BonusPickupModelTemplateStartup g_bonusPickupModelTemplateStartup;

// Slot +0x10. On the first setup builds the bobbing model from the bonus
// game manager's model path and lifts the pickup half a unit. Every setup
// takes the model out of collisions, clears the timers, sets the pickup off
// and reads the terrain bounds.
// Retail 0x00495d30 (inside the inventory entry at 0x00495ba0).
static void __fastcall InitializeBonusPickup(GameObject* p_object, void*)
{
	BonusPickup* pickup = (BonusPickup*) p_object;
	if ((pickup->m_flags & 0x800000) == 0) {
		const LegoChar* modelPath = *(const LegoChar**) ((LegoU8*) g_gameController.m_bonusGameManager + 0xdc);
		CharBuffer128 path(modelPath);
		memcpy(g_bonusPickupModelTemplate.m_path, path.m_data, sizeof(g_bonusPickupModelTemplate.m_path));
		void* storage = AllocateHeapMemory(0x180);
		pickup->m_bonusModel = storage != NULL ? ConstructFoyerModelRenderObject(
													 (GameObject*) storage,
													 NULL,
													 0x800,
													 &g_bonusPickupModelTemplate.m_base
												 )
											   : NULL;
		pickup->m_bonusModel->m_flags |= 0x400000;

		Vector3 position = *GetObjectPosition(pickup);
		position.m_y += 0.5f;
		SetObjectPosition(pickup, &position);
	}
	pickup->m_bonusModel->m_vtable->m_initialize(pickup->m_bonusModel, NULL);
	DetachCollisionProxy(GetObjectCollisionProxy(pickup->m_bonusModel));
	pickup->m_timer = 0.0f;
	pickup->m_returnTime = 0.0f;
	pickup->m_bobTime = 0.0f;
	pickup->m_state = BonusPickup::e_stateOff;
	InitializeFoyerModelRenderObject(pickup);

	Terrain* terrain = (Terrain*) GetGameControllerSession()->m_unk0x48;
	Vector3 bound;
	pickup->m_terrainMinimum = *terrain->GetMinimumBounds(&bound);
	pickup->m_terrainMaximum = *terrain->GetMaximumBounds(&bound);
}

// Slot +0x1c: shuts down and destroys the bobbing model with the pickup.
// STUB: LEGORACERS2 0x00495e80
void __fastcall RemoveBonusPickup(GameObject* p_object, void*)
{
	BonusPickup* pickup = (BonusPickup*) p_object;
	CarDisplayModelRemove(pickup, NULL);
	pickup->m_bonusModel->m_vtable->m_remove(pickup->m_bonusModel, NULL);
	if (pickup->m_bonusModel != NULL) {
		pickup->m_bonusModel->m_vtable->m_destroy(pickup->m_bonusModel, NULL, 1);
	}
}

void __fastcall BobBonusPickupModel(BonusPickup* p_pickup, void*, LegoFloat p_elapsed);
void __fastcall FlyBonusPickupModel(BonusPickup* p_pickup, void*, LegoFloat p_elapsed);

// Slot +0x18.
// Retail 0x00495eb0 (inside the inventory entry at 0x00495e80).
static LegoU32 __fastcall UpdateBonusPickup(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	BonusPickup* pickup = (BonusPickup*) p_object;
	switch (pickup->m_state) {
	case BonusPickup::e_stateShown:
	case BonusPickup::e_stateReturning:
		BobBonusPickupModel(pickup, NULL, p_elapsed);
		return 1;
	case BonusPickup::e_stateCollected:
		FlyBonusPickupModel(pickup, NULL, p_elapsed);
		return 1;
	}
	return 0;
}

// States 1 and 4: counts down the return time (then shows the pickup) and
// bobs the model 0.2 above and below the pickup.
// STUB: LEGORACERS2 0x00495ef0
void __fastcall BobBonusPickupModel(BonusPickup* p_pickup, void*, LegoFloat p_elapsed)
{
	if (p_pickup->m_returnTime > 0.0f) {
		p_pickup->m_returnTime -= p_elapsed;
		if (p_pickup->m_returnTime < 0.0f) {
			p_pickup->m_returnTime = 0.0f;
			SetBonusPickupState(p_pickup, NULL, BonusPickup::e_stateShown, NULL, NULL);
		}
	}
	p_pickup->m_timer += p_elapsed;
	if (p_pickup->m_timer > 0.05f) {
		p_pickup->m_timer -= 0.05f;
	}
	p_pickup->m_bobTime += p_elapsed;
	if (p_pickup->m_bobTime > 0.75f) {
		p_pickup->m_bobTime -= 0.75f;
	}

	Vector3 position = GetObjectLifecycle(p_pickup)->m_position;
	LegoFloat phase = c_bonusPickupPi * g_bonusPickupBobRate * p_pickup->m_bobTime;
	position.m_y = (LegoFloat) sin(phase + phase) * 0.2f + position.m_y;
	SetObjectPosition(p_pickup->m_bonusModel, &position);
}

// State 3: the model flies from m_flightStart to the end point in a 3 unit
// high arc over one second, then the pickup is switched off.
// STUB: LEGORACERS2 0x00495ff0
void __fastcall FlyBonusPickupModel(BonusPickup* p_pickup, void*, LegoFloat p_elapsed)
{
	p_pickup->m_timer += p_elapsed;
	if (p_pickup->m_timer > 1.0f) {
		SetBonusPickupState(p_pickup, NULL, BonusPickup::e_stateOff, NULL, NULL);
		// Then 80 yellow sparks at the model's position (its lifecycle's
		// position slot +0x14), through the effects manager's explosions.
		PhysicalLifecycleState* model = (PhysicalLifecycleState*) ((LegoU8*) p_pickup->m_bonusModel + 0x58);
		const LifecycleTransformDispatch* dispatch = *(const LifecycleTransformDispatch**) model;
		EffectExplosions* explosions = ((EffectsManager*) g_gameController.m_effectsManager)->m_explosions;
		explosions->AddSparks(dispatch->m_position(model, NULL), 0.75f, 3.0f, 0x50, 0x00ffff00, 1.0f);
		return;
	}
	LegoFloat t = p_pickup->m_timer * g_bonusPickupFlightRate;
	Vector3 position = p_pickup->m_flightStart;
	position.m_x += p_pickup->m_flightOffset.m_x * t;
	position.m_y += p_pickup->m_flightOffset.m_y * t + (LegoFloat) sin(t * c_bonusPickupPi) * 3.0f;
	position.m_z += p_pickup->m_flightOffset.m_z * t;
	SetObjectPosition(p_pickup->m_bonusModel, &position);
}

// Slot +0x30: a visible pickup is drawn by the weapons manager's bonus pickup
// renderer.
// STUB: LEGORACERS2 0x00496140
void __fastcall DrawBonusPickup(GameObject* p_object, void*)
{
	if (p_object->IsVisible()) {
		QueueBonusPickupDraw((WeaponsManager*) g_gameController.m_weaponsManager, NULL, p_object);
	}
}

// Lifecycle slot +0x34: an active object that touches the pickup gets the
// "HIT A BONUS PICKUP" event with the pickup.
// Retail 0x00496160 (inside the inventory entry at 0x00496140).
static LegoU32 __fastcall TouchBonusPickup(PhysicalLifecycleState* p_state, void*, CollisionContact* p_contact)
{
	GameObject* pickup = (GameObject*) ((LegoU8*) p_state - 0x58);
	GameObject* other = p_contact->m_first->m_owner;
	if (other == pickup) {
		other = p_contact->m_second->m_owner;
	}
	PhysicalLifecycleState* lifecycle = (PhysicalLifecycleState*) other->m_lifecycle0x54;
	if (DecompThiscall(&lifecycle->GetTransformDispatch()->m_isActive, lifecycle, (LegoU32) 0) == FALSE) {
		return 0;
	}
	other->m_vtable->m_action0x3c(other, NULL, (LegoU32) &g_bonusPickupEventName, (LegoU32) pickup);
	return 1;
}

// Slot +0x20: moves the physical model and keeps it 3 inside the terrain's
// x and z bounds.
// STUB: LEGORACERS2 0x004961b0
LegoU32 __fastcall MoveBonusPickup(GameObject* p_object, void*)
{
	BonusPickup* pickup = (BonusPickup*) p_object;
	PhysicalLifecycleState* state = GetObjectLifecycle(pickup);
	LegoU32 result = IntegratePhysicalLifecycleMotion(state, NULL);
	LegoFloat low = pickup->m_terrainMinimum.m_x + 3.0f;
	if (low > state->m_position.m_x) {
		state->m_position.m_x = low;
	}
	else {
		LegoFloat high = pickup->m_terrainMaximum.m_x - 3.0f;
		if (high < state->m_position.m_x) {
			state->m_position.m_x = high;
		}
	}
	low = pickup->m_terrainMinimum.m_z + 3.0f;
	if (low > state->m_position.m_z) {
		state->m_position.m_z = low;
	}
	else {
		LegoFloat high = pickup->m_terrainMaximum.m_z - 3.0f;
		if (high < state->m_position.m_z) {
			state->m_position.m_z = high;
		}
	}
	return result;
}

// 0 and 2 hide the pickup and the model and take the pickup out of
// collisions; 1 shows both and makes the pickup touchable; 3 hides the pickup
// and starts the model's flight from p_flightStart to p_flightEnd; 4 shows
// only the model, makes the pickup touchable and shows it after 2 s. Flag 2
// is set while the pickup is out of collisions.
// STUB: LEGORACERS2 0x00496250
void __fastcall SetBonusPickupState(
	BonusPickup* p_pickup,
	void*,
	LegoS32 p_state,
	const Vector3* p_flightStart,
	const Vector3* p_flightEnd
)
{
	switch (p_state) {
	case BonusPickup::e_stateOff:
	case 2:
		HideBonusPickupObject(p_pickup);
		if ((p_pickup->m_flags & 2) != 2) {
			p_pickup->m_flags |= 2;
		}
		DetachCollisionProxy(GetObjectCollisionProxy(p_pickup));
		HideBonusPickupObject(p_pickup->m_bonusModel);
		break;
	case BonusPickup::e_stateShown:
		ShowBonusPickupObject(p_pickup);
		if ((p_pickup->m_flags & 2) != 0) {
			p_pickup->m_flags &= ~2u;
		}
		AttachCollisionProxy(GetObjectCollisionProxy(p_pickup));
		ShowBonusPickupObject(p_pickup->m_bonusModel);
		break;
	case BonusPickup::e_stateCollected:
		p_pickup->m_flightStart = *p_flightStart;
		p_pickup->m_flightOffset = *p_flightEnd;
		p_pickup->m_flightOffset.m_x -= p_pickup->m_flightStart.m_x;
		p_pickup->m_flightOffset.m_y -= p_pickup->m_flightStart.m_y;
		p_pickup->m_flightOffset.m_z -= p_pickup->m_flightStart.m_z;
		HideBonusPickupObject(p_pickup);
		if ((p_pickup->m_flags & 2) != 2) {
			p_pickup->m_flags |= 2;
		}
		DetachCollisionProxy(GetObjectCollisionProxy(p_pickup));
		ShowBonusPickupObject(p_pickup->m_bonusModel);
		break;
	case BonusPickup::e_stateReturning:
		HideBonusPickupObject(p_pickup);
		if ((p_pickup->m_flags & 2) != 0) {
			p_pickup->m_flags &= ~2u;
		}
		AttachCollisionProxy(GetObjectCollisionProxy(p_pickup));
		ShowBonusPickupObject(p_pickup->m_bonusModel);
		p_pickup->m_returnTime = 2.0f;
		break;
	}
	p_pickup->m_state = p_state;
}

// Whether the pickup is still waiting to be shown again (state 4).
// FUNCTION: LEGORACERS2 0x00496430
LegoBool32 __fastcall IsBonusPickupReturning(BonusPickup* p_pickup, void*)
{
	return p_pickup->m_returnTime > 0.0f;
}

// Retail 0x00496450 (factory slot +0x04; inside the inventory entry at 0x00496430).
static GameObject* __fastcall ConstructBonusPickupFromFactory(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	void* storage = AllocateHeapMemory(sizeof(BonusPickup));
	if (storage == NULL) {
		return NULL;
	}
	return ConstructBonusPickup((BonusPickup*) storage, NULL, p_template);
}

// Retail 0x004964b0 (lifecycle slot +0x2c; inside the inventory entry at 0x00496490).
static LegoU32 __fastcall MoveBonusPickupFromLifecycle(PhysicalLifecycleState* p_state, void*)
{
	return MoveBonusPickup((GameObject*) ((LegoU8*) p_state - 0x58), NULL);
}

// Retail 0x004964c0 (lifecycle slot +0x48; inside the inventory entry at 0x00496490).
static GameObject* __fastcall DestroyBonusPickupFromLifecycle(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags)
{
	return DestroyBonusPickup((GameObject*) ((LegoU8*) p_state - 0x58), NULL, p_flags);
}

static const LegoChar* __fastcall GetBonusPickupFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail table 0x00534530.
static const GameObjectFactoryDispatch g_bonusPickupFactoryDispatch = {
	&GetBonusPickupFactoryClassName,
	&ConstructBonusPickupFromFactory,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct BonusPickupFactoryRegistration : GameObjectFactoryEntry {
	BonusPickupFactoryRegistration() : GameObjectFactoryEntry("cBonusPickup") { m_vtable = &g_bonusPickupFactoryDispatch; }
};

// Registered by the static initializer at 0x00496490.
// GLOBAL: LEGORACERS2 0x005781f8
static BonusPickupFactoryRegistration g_bonusPickupFactoryRegistration;
