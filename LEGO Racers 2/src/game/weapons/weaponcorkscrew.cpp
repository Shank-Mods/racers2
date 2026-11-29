#include "audio/service/audioservice.h"
#include "audio/sources/audiosourcetemplate.h"
#include "core/strings/charbuffer128.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/weapons/weaponcommon.h"
#include "math/quaternion.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisionservice.h"
#include "render/core/renderer.h"
#include "scene/effects/effectexplosions.h"
#include "scene/objects/foyermodelrender.h"

#include <new.h>
#include <string.h>

// Retail passes the writable empty string at 0x00553888; its extent is unknown.
static LegoChar g_corkscrewEmptyName[8] = "";

void __fastcall UpdateFoyerSceneTargetOscillation(void*, void*); // 4d7460

// ---------------------------------------------------------------------------
// The spinner: a 0x90-byte GameObject of type 0xd00 (table 0x00536b2c) that
// turns its parent object about an axis. The foyer scene code already calls
// its helper at 0x004d7460 "target oscillation". Field meanings beyond the
// axis and speed are not established.
struct SceneSpinnerTemplate {
	GameObjectTemplate m_base; // 0x00
	Vector3 m_axis;            // 0x34
	LegoFloat m_speed;         // 0x40
	Vector3 m_unk0x44;         // 0x44
	LegoFloat m_unk0x50;       // 0x50
	LegoFloat m_unk0x54;       // 0x54
	LegoFloat m_unk0x58;       // 0x58
};
DECOMP_SIZE_ASSERT(SceneSpinnerTemplate, 0x5c);

struct SceneSpinner : GameObject {
	Vector3 m_axis;                   // 0x58
	LegoFloat m_speed;                // 0x64
	LegoFloat m_stepAngle;            // 0x68, written by 0x004d7460
	Quaternion m_step;                // 0x6c, the turn per step
	LegoS32 m_unk0x7c;                // 0x7c, slide direction (+1 / -1, 0 = none)
	LegoFloat m_unk0x80;              // 0x80
	Vector3 m_unk0x84;                // 0x84
};
DECOMP_SIZE_ASSERT(SceneSpinner, 0x90);

void __fastcall SceneSpinnerInitialize(GameObject*, void*);
// Retail 0x004d7680 (slot +0x18; inside the inventory entry at 0x004d7460).
// Turns the parent by the step rotation, slides it back and forth along the
// record's vector between 0 and the limit, and gives an active parent body
// the matching spin and slide velocities.
static LegoU32 __fastcall SceneSpinnerUpdate(GameObject* p_object, void*, LegoFloat p_elapsed)
{
	typedef const Quaternion*(__fastcall * GetOrientation)(GameLifecycleComponent*, void*);
	typedef void(__fastcall * SetOrientation)(GameLifecycleComponent*, void*, const Quaternion*);
	typedef void(__fastcall * SetPosition)(GameLifecycleComponent*, void*, const Vector3*);
	typedef LegoBool32(__fastcall * IsActive)(GameLifecycleComponent*, void*, LegoU32);

	SceneSpinner* spinner = (SceneSpinner*) p_object;
	if (spinner->m_parent == NULL) {
		return 1;
	}
	GameLifecycleComponent* physical = spinner->m_parent->m_lifecycle0x54;
	if (physical == NULL) {
		return 1;
	}
	const void* const* slots = (const void* const*) physical->m_vtable;
	Quaternion orientation = *((GetOrientation) slots[0x1c / 4])(physical, NULL);
	orientation.MultiplyRight(&spinner->m_step);
	orientation.Normalize();
	((SetOrientation) slots[0x24 / 4])(physical, NULL, &orientation);

	const SceneSpinnerTemplate* settings = (const SceneSpinnerTemplate*) spinner->m_template;
	LegoS32 direction = spinner->m_unk0x7c;
	if (direction != 0) {
		LegoFloat delta = (LegoFloat) direction * settings->m_unk0x54 * p_elapsed;
		LegoFloat offset = spinner->m_unk0x80 + delta;
		spinner->m_unk0x80 = offset;
		if (offset < 0.0f || offset > settings->m_unk0x50) {
			spinner->m_unk0x7c = -direction;
			spinner->m_unk0x80 = offset - delta;
		}
		Vector3 position;
		position.m_x = spinner->m_unk0x84.m_x + spinner->m_unk0x80 * settings->m_unk0x44.m_x;
		position.m_y = spinner->m_unk0x84.m_y + spinner->m_unk0x80 * settings->m_unk0x44.m_y;
		position.m_z = spinner->m_unk0x84.m_z + spinner->m_unk0x80 * settings->m_unk0x44.m_z;
		((SetPosition) slots[0x20 / 4])(physical, NULL, &position);
	}

	GameLifecycleComponent* parentPhysical = spinner->m_parent->m_lifecycle0x54;
	if (((IsActive) ((const void* const*) parentPhysical->m_vtable)[0])(parentPhysical, NULL, 0) != FALSE) {
		Vector3* linearVelocity = (Vector3*) ((LegoU8*) physical + 0xc0);
		Vector3* angularVelocity = (Vector3*) ((LegoU8*) physical + 0xcc);
		LegoFloat spin = 3.14159265f * 2.0f * (1.0f / 60.0f) * settings->m_speed;
		*angularVelocity = settings->m_axis;
		angularVelocity->m_x *= spin;
		angularVelocity->m_y *= spin;
		angularVelocity->m_z *= spin;
		*linearVelocity = settings->m_unk0x44;
		LegoFloat slide = (LegoFloat) spinner->m_unk0x7c * settings->m_unk0x54;
		linearVelocity->m_x *= slide;
		linearVelocity->m_y *= slide;
		linearVelocity->m_z *= slide;
	}
	return 1;
}

// Retail table 0x00536b2c.
static const GameObjectDispatchView g_sceneSpinnerDispatch = {
	&GameObjectBaseDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&SceneSpinnerInitialize,
	&GameObjectBaseTrue,
	(GameObjectDispatchView::ValueArgument) &SceneSpinnerUpdate,
	&GameObjectBaseRemove,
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
	&GameObjectBaseNoOpOneArgument
};

// ---------------------------------------------------------------------------
// Templates. Retail fills each in a start-up initialiser.
// GLOBAL: LEGORACERS2 0x00573a80
static SceneSpinnerTemplate g_corkscrewSpinnerTemplate;
// GLOBAL: LEGORACERS2 0x00573eb8
static FoyerModelRenderTemplate g_corkscrewDrillTemplate;
// GLOBAL: LEGORACERS2 0x00576000
static FoyerModelRenderTemplate g_diskSensorTemplate;

inline void FillCorkscrewModelTemplate(
	FoyerModelRenderTemplate* p_template,
	LegoU32 p_flags,
	LegoFloat p_z,
	LegoFloat p_friction,
	const LegoChar* p_modelPath
)
{
	p_template->m_base.m_flags = p_flags;
	p_template->m_base.m_first = CharBuffer24("NoName");
	p_template->m_base.m_second = CharBuffer24(g_corkscrewEmptyName);
	p_template->m_physical.m_position.m_x = 0.0f;
	p_template->m_physical.m_position.m_y = 0.0f;
	p_template->m_physical.m_position.m_z = p_z;
	p_template->m_physical.m_orientation.m_x = 0.0f;
	p_template->m_physical.m_orientation.m_y = 0.0f;
	p_template->m_physical.m_orientation.m_z = 0.0f;
	p_template->m_physical.m_orientation.m_w = 1.0f;
	p_template->m_physical.m_contactFriction = p_friction;
	p_template->m_physical.m_contactResponse = 0.5f;
	p_template->m_physical.m_propertyIndex = 0;
	p_template->m_physical.m_mass = 1.0f;
	p_template->m_physical.m_inertia.m_x = 1.0f;
	p_template->m_physical.m_inertia.m_y = 1.0f;
	p_template->m_physical.m_inertia.m_z = 1.0f;
	CharBuffer128 path(p_modelPath);
	memcpy(p_template->m_path, path.m_data, sizeof(p_template->m_path));
	p_template->m_childFlags &= ~1;
	p_template->m_childFlags &= ~2;
	p_template->m_childFlags &= 3;
}

// Axis (0, 0, 1) and speed 600; everything else zero.
// STUB: LEGORACERS2 0x004835e0
static void InitializeCorkscrewSpinnerTemplate()
{
	g_corkscrewSpinnerTemplate.m_base.m_flags = 0;
	g_corkscrewSpinnerTemplate.m_base.m_first = CharBuffer24("NoName");
	g_corkscrewSpinnerTemplate.m_base.m_second = CharBuffer24(g_corkscrewEmptyName);
	g_corkscrewSpinnerTemplate.m_axis.m_x = 0.0f;
	g_corkscrewSpinnerTemplate.m_axis.m_y = 0.0f;
	g_corkscrewSpinnerTemplate.m_axis.m_z = 1.0f;
	g_corkscrewSpinnerTemplate.m_speed = 600.0f;
	g_corkscrewSpinnerTemplate.m_unk0x44.m_x = 0.0f;
	g_corkscrewSpinnerTemplate.m_unk0x44.m_y = 0.0f;
	g_corkscrewSpinnerTemplate.m_unk0x44.m_z = 0.0f;
	g_corkscrewSpinnerTemplate.m_unk0x50 = 0.0f;
	g_corkscrewSpinnerTemplate.m_unk0x54 = 0.0f;
	g_corkscrewSpinnerTemplate.m_unk0x58 = 0.0f;
}

// STUB: LEGORACERS2 0x004836e0
static void InitializeCorkscrewDrillTemplate()
{
	FillCorkscrewModelTemplate(
		&g_corkscrewDrillTemplate,
		0,
		2.67f,
		0.0f,
		"game data\\common\\weapons\\corkscrew\\models\\corkscrew_drill.md2"
	);
}

// Resets the eight trail quads at +0x22c: first trail texture, white corners,
// v running from 1 at the first two corners to 0 at the last two.
// STUB: LEGORACERS2 0x00485270
void __fastcall ResetCorkscrewTrail(GameObject* p_weapon, void*)
{
	LegoS32 texture = WeaponField<LegoS32>(p_weapon, 0x218);
	ExplosionQuad* quad = &WeaponField<ExplosionQuad>(p_weapon, 0x22c);
	for (LegoS32 index = 0; index < 8; index++, quad++) {
		quad->m_unk0x04 = 2;
		quad->m_texture = texture;
		quad->m_corners[0].m_u = 0.0f;
		quad->m_corners[1].m_u = 1.0f;
		quad->m_corners[2].m_u = 0.0f;
		quad->m_corners[3].m_u = 1.0f;
		quad->m_corners[0].m_v = 1.0f;
		quad->m_corners[1].m_v = 1.0f;
		quad->m_corners[2].m_v = 0.0f;
		quad->m_corners[3].m_v = 0.0f;
		quad->m_corners[0].m_color = 0xffffffff;
		quad->m_corners[1].m_color = 0xffffffff;
		quad->m_corners[2].m_color = 0xffffffff;
		quad->m_corners[3].m_color = 0xffffffff;
	}
}

// STUB: LEGORACERS2 0x0048d410
static void InitializeDiskSensorTemplate()
{
	FillCorkscrewModelTemplate(
		&g_diskSensorTemplate,
		2,
		0.0f,
		0.5f,
		"game data\\common\\weapons\\slizer disk\\disk sensor.md2"
	);
}

// ---------------------------------------------------------------------------
struct CorkscrewTemplateStartup {
	CorkscrewTemplateStartup()
	{
		InitializeCorkscrewSpinnerTemplate();
		InitializeCorkscrewDrillTemplate();
		InitializeDiskSensorTemplate();
	}
};
static CorkscrewTemplateStartup g_corkscrewTemplateStartup;

GameObject* __fastcall ConstructSceneSpinner(void*, void*, SceneSpinnerTemplate*);
GameObject* __fastcall ConstructDiskSensor(void*, void*);

// The corkscrew (kind 4): a rocket with a spinning drill, a sensor object and
// a trail of eight quads.
//   +0x1dc  vector (0, 1, 0)        +0x1f4  drill model object
//   +0x1f8  spinner                 +0x204  -1
//   +0x208  sensor object           +0x218  four trail textures
//   +0x22c  eight trail quads       +0x5ac  Launch, FlyLoop, Explode, Drill sounds
// The child objects are named after the weapon: "<name>Drill" for the drill
// and "<name>DrillSPN" for the spinner, whose second name is the drill's name
// (so it finds the drill as its parent). Retail keeps the sound paths and
// templates as function-local statics (0x005737c8..0x00573e97).
// Retail 0x00483b20. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall InitializeWeaponCorkscrew(GameObject* p_weapon, void*)
{
	strcpy(g_corkscrewDrillTemplate.m_base.m_second.m_data, p_weapon->m_first.m_data);
	strcpy(g_corkscrewDrillTemplate.m_base.m_first.m_data, p_weapon->m_first.m_data);
	strcat(g_corkscrewDrillTemplate.m_base.m_first.m_data, "Drill");
	strcpy(g_corkscrewSpinnerTemplate.m_base.m_second.m_data, g_corkscrewDrillTemplate.m_base.m_first.m_data);
	strcpy(g_corkscrewSpinnerTemplate.m_base.m_first.m_data, g_corkscrewDrillTemplate.m_base.m_first.m_data);
	strcat(g_corkscrewSpinnerTemplate.m_base.m_first.m_data, "SPN");

	GameObject** drill = &WeaponField<GameObject*>(p_weapon, 0x1f4);
	GameObject** spinner = &WeaponField<GameObject*>(p_weapon, 0x1f8);
	GameObject** sensor = &WeaponField<GameObject*>(p_weapon, 0x208);

	if ((p_weapon->m_flags & 0x800000) == 0) {
		AudioService* audio = GetAudioService(1);
		AudioSourceRecord** sounds = &WeaponField<AudioSourceRecord*>(p_weapon, 0x5ac);
		CharBuffer24 names[4];
		names[0] = CharBuffer24("Launch");
		names[1] = CharBuffer24("FlyLoop");
		names[2] = CharBuffer24("Explode");
		names[3] = CharBuffer24("Drill");
		static CharBuffer128 launchPath("Game Data\\sounds\\weapons\\csfire.vag");
		static CharBuffer128 flyPath("Game Data\\sounds\\weapons\\loops\\CSfly.vag");
		static CharBuffer128 explodePath("Game Data\\sounds\\weapons\\bhhit.vag");
		static CharBuffer128 drillPath("Game Data\\sounds\\weapons\\loops\\CSDrill.vag");
		static AudioSourceTemplate launch = MakeAudioSourceTemplate(p_weapon->m_first, names[0], launchPath);
		static AudioSourceTemplate fly = MakeAudioSourceTemplate(p_weapon->m_first, names[1], flyPath);
		static AudioSourceTemplate explode = MakeAudioSourceTemplate(p_weapon->m_first, names[2], explodePath);
		static AudioSourceTemplate drillSound = MakeAudioSourceTemplate(p_weapon->m_first, names[3], drillPath);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &launch, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &fly, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &explode, (LegoU32) p_weapon, 0);
		DecompThiscallVoid(&audio->m_vtable->m_addSource, audio, (const LegoU32*) &drillSound, (LegoU32) p_weapon, 0);
		for (LegoS32 index = 0; index < 4; index++) {
			AudioSourceRecord* sound =
				DecompThiscall(&audio->m_vtable->m_findSource, audio, (LegoU32) p_weapon, (LPCSTR) names[index].m_data);
			sounds[index] = sound;
			DecompThiscallVoid(&sound->m_vtable->m_setPlaybackGains, sound, 1.0f, 1.0f);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setMaximumGain, sound, 1.0f);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_setFlagsHigh, sound, (index & 1) ? 0x5c0 : 0x1c0);
			sound = sounds[index];
			DecompThiscallVoid(&sound->m_vtable->m_clearSourceFlag, sound);
		}

		// Retail builds the drill's type word with the helper at 0x00401410.
		GameObject* object = (GameObject*) AllocateHeapMemory(0x180);
		if (object != NULL) {
			object = ConstructFoyerModelRenderObject(object, NULL, 0xc00, &g_corkscrewDrillTemplate.m_base);
		}
		*drill = object;
		object->m_flags |= 0x400000;

		void* storage = AllocateHeapMemory(sizeof(SceneSpinner));
		object = (storage != NULL) ? ConstructSceneSpinner(storage, NULL, &g_corkscrewSpinnerTemplate) : NULL;
		*spinner = object;
		object->m_flags |= 0x400000;

		LegoS32* trailTextures = &WeaponField<LegoS32>(p_weapon, 0x218);
		if (trailTextures[0] == -1) {
			trailTextures[0] = g_displayRenderer
								   ->CreateTextureResource("Game data\\common\\textures\\corkscrew_trail_01.tga", 0, -1, 1, 1);
			trailTextures[1] = g_displayRenderer
								   ->CreateTextureResource("Game data\\common\\textures\\corkscrew_trail_02.tga", 0, -1, 1, 1);
			trailTextures[2] = g_displayRenderer
								   ->CreateTextureResource("Game data\\common\\textures\\corkscrew_trail_03.tga", 0, -1, 1, 1);
			trailTextures[3] = g_displayRenderer
								   ->CreateTextureResource("Game data\\common\\textures\\corkscrew_trail_04.tga", 0, -1, 1, 1);
		}

		storage = AllocateHeapMemory(0x1a0);
		object = (storage != NULL) ? ConstructDiskSensor(storage, NULL) : NULL;
		*sensor = object;
		object->m_flags |= 0x400000;
	}

	InitializeWeapon(p_weapon, NULL);
	GameObject* object = *sensor;
	DecompThiscallVoid(&object->m_vtable->m_initialize, object);
	if ((p_weapon->m_flags & 8) != 8) {
		p_weapon->m_flags |= 8;
	}
	if ((p_weapon->m_flags & 4) != 4) {
		p_weapon->m_flags |= 4;
	}
	if ((p_weapon->m_flags & 2) != 2) {
		p_weapon->m_flags |= 2;
	}
	DetachCollisionProxy(WeaponField<CollisionProxy*>(p_weapon, 0x60));
	DetachCollisionProxy(WeaponField<CollisionProxy*>(*sensor, 0x60));
	p_weapon->m_flags = (p_weapon->m_flags & 0xffe09fff) | 0x8000;
	object = *drill;
	DecompThiscallVoid(&object->m_vtable->m_initialize, object);
	object = *spinner;
	DecompThiscallVoid(&object->m_vtable->m_initialize, object);
	if (((*drill)->m_flags & 8) != 8) {
		(*drill)->m_flags |= 8;
	}
	if (((*drill)->m_flags & 4) != 4) {
		(*drill)->m_flags |= 4;
	}
	if (((*drill)->m_flags & 2) != 2) {
		(*drill)->m_flags |= 2;
	}
	if (((*sensor)->m_flags & 2) != 2) {
		(*sensor)->m_flags |= 2;
	}
	if (((*sensor)->m_flags & 4) != 4) {
		(*sensor)->m_flags |= 4;
	}
	Vector3* up = &WeaponField<Vector3>(p_weapon, 0x1dc);
	up->m_x = 0.0f;
	up->m_y = 1.0f;
	up->m_z = 0.0f;
	WeaponField<LegoS32>(p_weapon, 0x204) = -1;
	ResetCorkscrewTrail(p_weapon, NULL);
}

// The sensor object: a 0x1a0-byte foyer model object of type 0xb00 built from
// the disk sensor template (tables 0x00533cf4 and 0x00533ca4). Retail builds
// the type word with the helper at 0x00401410.
// STUB: LEGORACERS2 0x0048d590
GameObject* __fastcall ConstructDiskSensor(void* p_storage, void*)
{
	GameObject* sensor = (GameObject*) p_storage;
	ConstructFoyerModelRenderObject(sensor, NULL, 0xb00, &g_diskSensorTemplate.m_base);
	SetWeaponTables(sensor, &g_weaponDiskSensorObjectDispatch, &g_weaponDiskSensorLifecycleDispatch);
	return sensor;
}

// Reshapes the sensor's collision box into a beam; see collisionshapes.cpp.
void __fastcall SetCollisionProxyBeam(CollisionProxy*, void*, const Vector3*, const Vector3*, LegoFloat);

// Sets the sensor up as a model object, hides it and makes its collision
// shape a beam from its origin pointing down with half length 10.
// Retail 0x0048d600. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall InitializeDiskSensor(GameObject* p_sensor, void*)
{
	InitializeFoyerModelRenderObject(p_sensor, NULL);
	if ((p_sensor->m_flags & 2) != 2) {
		p_sensor->m_flags |= 2;
	}
	if ((p_sensor->m_flags & 8) != 8) {
		p_sensor->m_flags |= 8;
	}
	if ((p_sensor->m_flags & 4) != 4) {
		p_sensor->m_flags |= 4;
	}
	DetachCollisionProxy(WeaponField<CollisionProxy*>(p_sensor, 0x60));
	Vector3 down;
	down.m_x = 0.0f;
	down.m_y = -1.0f;
	down.m_z = 0.0f;
	Vector3 origin;
	origin.m_x = 0.0f;
	origin.m_y = 0.0f;
	origin.m_z = 0.0f;
	SetCollisionProxyBeam(WeaponField<CollisionProxy*>(p_sensor, 0x60), NULL, &origin, &down, 10.0f);
	p_sensor->m_flags = (p_sensor->m_flags & 0xffe03fff) | 0x2000;
}

// STUB: LEGORACERS2 0x004d73f0
GameObject* __fastcall ConstructSceneSpinner(void* p_storage, void*, SceneSpinnerTemplate* p_template)
{
	SceneSpinner* spinner = (SceneSpinner*) p_storage;
	new (spinner) GameObject(0xd00, &p_template->m_base, NULL);
	spinner->m_axis = p_template->m_axis;
	spinner->m_speed = p_template->m_speed;
	spinner->m_unk0x7c = 1;
	spinner->m_unk0x80 = 0.0f;
	spinner->m_unk0x84.m_x = 0.0f;
	spinner->m_unk0x84.m_y = 0.0f;
	spinner->m_unk0x84.m_z = 0.0f;
	spinner->m_vtable = &g_sceneSpinnerDispatch;
	return spinner;
}

// Copies the parent's active state into its physical-state flags, reloads the
// axis and speed from the template and runs the oscillation helper. If the
// template's vector at +0x44 and its two limits are non-trivial, the parent
// is also moved along that vector.
// Retail 0x004d7510. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void __fastcall SceneSpinnerInitialize(GameObject* p_object, void*)
{
	SceneSpinner* spinner = (SceneSpinner*) p_object;
	spinner->GameObject::Initialize();
	if (spinner->m_parent != NULL) {
		GameLifecycleComponent* physical = spinner->m_parent->m_lifecycle0x54;
		LegoU32 active = 1;
		if (DecompThiscall(&physical->m_vtable->m_isActive, physical, 0) == 0) {
			active = 0;
		}
		physical->m_stateFlags = ((physical->m_stateFlags ^ active) & 1) ^ physical->m_stateFlags;
	}
	SceneSpinnerTemplate* settings = (SceneSpinnerTemplate*) spinner->m_template;
	spinner->m_speed = settings->m_speed;
	spinner->m_axis = settings->m_axis;
	UpdateFoyerSceneTargetOscillation(spinner, NULL);

	settings = (SceneSpinnerTemplate*) spinner->m_template;
	if (settings->m_unk0x50 >= 0.000001f && settings->m_unk0x54 >= 0.000001f &&
		settings->m_unk0x44.m_x * settings->m_unk0x44.m_x + settings->m_unk0x44.m_y * settings->m_unk0x44.m_y +
				settings->m_unk0x44.m_z * settings->m_unk0x44.m_z >=
			0.0000001f) {
		spinner->m_unk0x7c = 1;
	}
	else {
		spinner->m_unk0x7c = 0;
	}
	if (spinner->m_unk0x7c == 0) {
		return;
	}
	spinner->m_unk0x80 = settings->m_unk0x58;
	if (settings->m_unk0x58 > settings->m_unk0x50) {
		spinner->m_unk0x80 = settings->m_unk0x50;
	}
	if (spinner->m_parent == NULL) {
		return;
	}
	GameLifecycleComponent* physical = spinner->m_parent->m_lifecycle0x54;
	if (physical == NULL) {
		return;
	}
	// Physical-state slots +0x14 (get position) and +0x20 (set position).
	typedef const Vector3*(__fastcall* GetPosition)(GameLifecycleComponent*, void*);
	typedef void(__fastcall* SetPosition)(GameLifecycleComponent*, void*, const Vector3*);
	const void* const* slots = (const void* const*) physical->m_vtable;
	const Vector3* current = DecompThiscall((const GetPosition*) &slots[0x14 / 4], physical);
	spinner->m_unk0x84 = *current;
	Vector3 moved = *current;
	const Vector3* direction = &((SceneSpinnerTemplate*) spinner->m_template)->m_unk0x44;
	moved.m_x += spinner->m_unk0x80 * direction->m_x;
	moved.m_y += spinner->m_unk0x80 * direction->m_y;
	moved.m_z += spinner->m_unk0x80 * direction->m_z;
	slots = (const void* const*) physical->m_vtable;
	DecompThiscallVoid((const SetPosition*) &slots[0x20 / 4], physical, &moved);
}

static const LegoChar* __fastcall GetSpinnerFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004d7860 (inside the inventory entry at 0x004d7840): a spinner
// placed on a track ("cSpinner").
static GameObject* __fastcall ConstructSpinner(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(SceneSpinner));
	if (storage == NULL) {
		return NULL;
	}
	return ConstructSceneSpinner(storage, NULL, (SceneSpinnerTemplate*) p_template);
}

// Retail table 0x00536b84.
static const GameObjectFactoryDispatch g_spinnerFactoryDispatch = {
	&GetSpinnerFactoryClassName,
	&ConstructSpinner,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct SpinnerFactoryRegistration : GameObjectFactoryEntry {
	SpinnerFactoryRegistration() : GameObjectFactoryEntry("cSpinner") { m_vtable = &g_spinnerFactoryDispatch; }
};

// Registered by the static initializer at 0x004d7840.
// GLOBAL: LEGORACERS2 0x0067bb40
static SpinnerFactoryRegistration g_spinnerFactoryRegistration;
