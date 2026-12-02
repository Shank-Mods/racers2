#include "game/weapons/weaponsmanager.h"

#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/runtime/gamerender.h"
#include "game/session/gamecontrollersession.h"
#include "game/state/gamerandom.h"
#include "game/weapons/weaponcommon.h"
#include "core/strings/charbuffer128.h"
#include "memory/memoryblock.h"
#include "memory/memoryheap.h"
#include "scene/objects/foyermodelrender.h"
#include "physics/timing/simulationtiming.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/draw/rendererdrawpacketview.h"

#include <math.h>
#include <new.h>

#include <string.h>

// Retail passes the writable empty string at 0x00553888; its extent is unknown.
static LegoChar g_weaponEmptyName[8] = "";

// The weapon templates. Retail fills each one in its own start-up
// initialiser; all are named "Weapon slizer" and differ in flags, model and
// physical settings. Five weapon classes share the first.
// GLOBAL: LEGORACERS2 0x00572fc0
static FoyerModelRenderTemplate g_weaponTemplate;
// GLOBAL: LEGORACERS2 0x00573580
static FoyerModelRenderTemplate g_weaponTemplate0x4f0;
// GLOBAL: LEGORACERS2 0x00573fb0
static FoyerModelRenderTemplate g_weaponCorkscrewTemplate;
// GLOBAL: LEGORACERS2 0x005740a8
static FoyerModelRenderTemplate g_weaponTemplate0x9f8;
// GLOBAL: LEGORACERS2 0x00576490
static FoyerModelRenderTemplate g_weaponSlizerTemplate;

inline void FillWeaponTemplate(
	FoyerModelRenderTemplate* p_template,
	LegoU32 p_flags,
	LegoFloat p_friction,
	LegoFloat p_response,
	LegoFloat p_mass,
	LegoFloat p_inertia,
	const LegoChar* p_modelPath
)
{
	p_template->m_base.m_flags = p_flags;
	p_template->m_base.m_first = CharBuffer24("NoName");
	p_template->m_base.m_second = CharBuffer24(g_weaponEmptyName);
	p_template->m_physical.m_position.m_x = 0.0f;
	p_template->m_physical.m_position.m_y = 0.0f;
	p_template->m_physical.m_position.m_z = 0.0f;
	p_template->m_physical.m_orientation.m_x = 0.0f;
	p_template->m_physical.m_orientation.m_y = 0.0f;
	p_template->m_physical.m_orientation.m_z = 0.0f;
	p_template->m_physical.m_orientation.m_w = 1.0f;
	p_template->m_physical.m_contactFriction = p_friction;
	p_template->m_physical.m_contactResponse = p_response;
	p_template->m_physical.m_propertyIndex = 0;
	p_template->m_physical.m_mass = p_mass;
	p_template->m_physical.m_inertia.m_x = p_inertia;
	p_template->m_physical.m_inertia.m_y = p_inertia;
	p_template->m_physical.m_inertia.m_z = p_inertia;
	CharBuffer128 path(p_modelPath);
	memcpy(p_template->m_path, path.m_data, sizeof(p_template->m_path));
	p_template->m_childFlags = 0;
	p_template->m_base.m_first = CharBuffer24("Weapon slizer");
}

// The five retail initialisers write every field in line; these drafts share
// one helper.
// STUB: LEGORACERS2 0x00481050
static void InitializeWeaponTemplate()
{
	FillWeaponTemplate(
		&g_weaponTemplate,
		0xa,
		0.5f,
		0.5f,
		1.0f,
		1.0f,
		"game data\\common\\models\\pickups\\pickup.md2"
	);
}

// STUB: LEGORACERS2 0x00481760
static void InitializeWeaponTemplate0x4f0()
{
	FillWeaponTemplate(
		&g_weaponTemplate0x4f0,
		0xa,
		0.5f,
		0.5f,
		1.0f,
		1.0f,
		"game data\\common\\weapons\\bloodhound\\models\\bloodhound_weapon.md2"
	);
}

// STUB: LEGORACERS2 0x00483880
static void InitializeWeaponCorkscrewTemplate()
{
	FillWeaponTemplate(
		&g_weaponCorkscrewTemplate,
		0,
		0.0f,
		1.0f,
		1.0f,
		1.0f,
		"game data\\common\\weapons\\corkscrew\\models\\corkscrew_rocket.md2"
	);
}

// STUB: LEGORACERS2 0x00485ae0
static void InitializeWeaponTemplate0x9f8()
{
	FillWeaponTemplate(
		&g_weaponTemplate0x9f8,
		0xa,
		0.5f,
		0.5f,
		10.0f,
		0.1f,
		"game data\\arctic\\objects\\models\\bergs_icicle.md2"
	);
}

// STUB: LEGORACERS2 0x0048b540
static void InitializeWeaponSlizerTemplate()
{
	FillWeaponTemplate(
		&g_weaponSlizerTemplate,
		2,
		0.0f,
		1.0f,
		1.0f,
		1.0f,
		"game data\\common\\weapons\\slizer disk\\slizer disk.md2"
	);
}

struct WeaponTemplateStartup {
	WeaponTemplateStartup()
	{
		InitializeWeaponTemplate();
		InitializeWeaponTemplate0x4f0();
		InitializeWeaponCorkscrewTemplate();
		InitializeWeaponTemplate0x9f8();
		InitializeWeaponSlizerTemplate();
	}
};
static WeaponTemplateStartup g_weaponTemplateStartup;

GameObject* __fastcall WeaponsManagerDestroy(GameObject*, void*, LegoU32);
void __fastcall WeaponsManagerInitialize(GameObject*, void*);
void __fastcall WeaponsManagerRemove(GameObject*, void*);
void __fastcall WeaponPickupBandRendererInitialize(void*, void*);
LegoU32 __fastcall WeaponPickupBandRendererUpdate(void*, void*);
void __fastcall WeaponPickupBandRendererDraw(void*, void*, GameObject*);
void __fastcall WeaponPickupBandRendererShutdown(void*, void*);
void __fastcall BonusPickupRendererInitialize(void*, void*);
LegoU32 __fastcall BonusPickupRendererUpdate(void*, void*);
void __fastcall BonusPickupRendererDraw(void*, void*, GameObject*);
void __fastcall BonusPickupRendererShutdown(void*, void*);
// Unfinished boundary; see controllerdeferred.cpp. Builds the shell's draw
// packet: (packet out, material, texture, detail, two floats).
void __fastcall BuildRendererShellPacket(
	DisplayRenderer*,
	void*,
	RendererDrawPacketView**,
	LegoS32,
	LegoS32,
	LegoS32,
	LegoFloat,
	LegoFloat
); // 4be8d0
// Unfinished boundaries; see controllerdeferred.cpp.
// Constructors of the nine weapon classes. Each takes the object's storage
// and its template and returns the object.
GameObject* __fastcall ConstructWeapon0x4f0(void*, void*, GameObjectTemplate*);   // 481910
GameObject* __fastcall ConstructWeaponCorkscrew(void*, void*, GameObjectTemplate*); // 483a50
GameObject* __fastcall ConstructWeapon0x9f8(void*, void*, GameObjectTemplate*);   // 485c90
GameObject* __fastcall ConstructWeapon0x45a8(void*, void*, GameObjectTemplate*);  // 486b90
GameObject* __fastcall ConstructWeapon0x220(void*, void*, GameObjectTemplate*);   // 488970
GameObject* __fastcall ConstructWeaponShockwave(void*, void*, GameObjectTemplate*); // 489ae0
GameObject* __fastcall ConstructWeaponSlizer(void*, void*, GameObjectTemplate*);  // 48b850
GameObject* __fastcall ConstructWeapon0x1b0(void*, void*, GameObjectTemplate*);   // 48db50
GameObject* __fastcall ConstructWeapon0x258(void*, void*, GameObjectTemplate*);   // 48e4f0
LegoU32 __fastcall WeaponsManagerUpdate(GameObject*, void*, LegoU32);         // 48ff80
void __fastcall WeaponsManagerProcessMessage(GameObject*, void*, LegoU32, LegoU32);

void __fastcall FUN_004814f0(void* p_this, void*); // sets a weapon's state to 3

// The weapon pickup's own routines (trackpickups.cpp).
struct WeaponPickup;
void __fastcall SetWeaponPickupState(WeaponPickup* p_pickup, void*, LegoU32 p_state);
void __fastcall PlayWeaponPickupSound(WeaponPickup* p_pickup, void*);

// The two weapon slots the manager calls: +0x58 hands an idle weapon to a
// racer (the base version marks it held, state 2, and records it in the
// active list) and +0x5c fires it.
struct WeaponRacerDispatch {
	void* m_gameObjectSlots[22];
	void(__fastcall* m_giveToRacer)(GameObject*, void*, void*); // 0x58
	void(__fastcall* m_fire)(GameObject*, void*);               // 0x5c
};

// Retail table 0x00534150. It is not labelled as data: the rebuild's slots
// are fastcall bridges.
extern const GameObjectDispatchView g_weaponsManagerDispatch = {
	&WeaponsManagerDestroy,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&WeaponsManagerInitialize,
	&GameObjectBaseTrue,
	&WeaponsManagerUpdate,
	&WeaponsManagerRemove,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&GameObjectBaseDrawChild,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&WeaponsManagerProcessMessage,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

// Retail tables 0x005341b8 and 0x005341a4, five slots each (the second ends
// where the first begins). The rebuild's slots are fastcall bridges, so the
// tables are not labelled as data.
static const WeaponsManagerPartSlot g_weaponPickupBandDispatch[5] = {
	&WeaponPickupBandRendererInitialize,
	(WeaponsManagerPartSlot) &WeaponPickupBandRendererUpdate,
	(WeaponsManagerPartSlot) &GameObjectBaseNoOp,
	(WeaponsManagerPartSlot) &WeaponPickupBandRendererDraw,
	&WeaponPickupBandRendererShutdown
};
static const WeaponsManagerPartSlot g_weaponsManagerPartDispatch[5] = {
	&BonusPickupRendererInitialize,
	(WeaponsManagerPartSlot) &BonusPickupRendererUpdate,
	(WeaponsManagerPartSlot) &GameObjectBaseNoOp,
	(WeaponsManagerPartSlot) &BonusPickupRendererDraw,
	&BonusPickupRendererShutdown
};

// The stores follow retail order. Retail builds the type word with the
// constructor (0x00401410) and inlines the constructors of the two
// embedded parts, which is why their fields are set here.
// STUB: LEGORACERS2 0x0048fdd0
WeaponsManager::WeaponsManager(GameObjectTemplate* p_template) : GameObject(e_gameObjectClass7, p_template, NULL)
{
	m_weaponCount = 0;
	m_activeCount = 0;
	m_pickupBands.m_bandMaterial = -1;
	m_pickupBands.m_bandTexture = -1;
	m_pickupBands.m_bandPacket = NULL;
	m_pickupBands.m_shellMaterial = -1;
	m_pickupBands.m_shellTexture = -1;
	m_pickupBands.m_shellPacket = NULL;
	m_pickupBands.m_vtable = g_weaponPickupBandDispatch;
	m_bonusPickup.m_material = -1;
	m_bonusPickup.m_texture = -1;
	m_bonusPickup.m_packet = NULL;
	m_bonusPickup.m_vtable = g_weaponsManagerPartDispatch;
	m_unk0x394 = 0;
	m_vtable = &g_weaponsManagerDispatch;
}

// Retail 0x0048fe60. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 WeaponsManagerGetObjectSize()
{
	return sizeof(WeaponsManager);
}

// FUNCTION: LEGORACERS2 0x0048fe70
GameObject* __fastcall WeaponsManagerDestroy(GameObject* p_object, void*, LegoU32 p_flags)
{
	((WeaponsManager*) p_object)->~WeaponsManager();
	if (p_flags & 1) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// STUB: LEGORACERS2 0x0048fe90
WeaponsManager::~WeaponsManager()
{
	m_vtable = &g_weaponsManagerDispatch;
}

void __fastcall WeaponsManagerInitialize(GameObject* p_object, void*)
{
	((WeaponsManager*) p_object)->Initialize();
}

// Sets the two embedded parts up, creates every weapon object, then runs each
// weapon's own setup and clears the active-weapon list.
// Retail 0x0048fea0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void WeaponsManager::Initialize()
{
	if ((m_flags & 0x800000) == 0) {
		DecompThiscallVoid(&m_pickupBands.m_vtable[0], &m_pickupBands);
		DecompThiscallVoid(&m_bonusPickup.m_vtable[0], &m_bonusPickup);
		m_weaponCount = 0;
		CreateAllWeapons();
	}
	GameObject::Initialize();
	m_unk0x394 = 0;
	m_activeCount = 0;
	for (LegoS32 index = 0; index < m_weaponCount; index++) {
		GameObject* weapon = m_weapons[index];
		DecompThiscallVoid(&weapon->m_vtable->m_initialize, weapon);
	}
	for (LegoS32 slot = 0; slot < 16; slot++) {
		m_active[slot].m_owner = NULL;
		m_active[slot].m_weapon = NULL;
	}
}

void __fastcall WeaponsManagerRemove(GameObject* p_object, void*)
{
	((WeaponsManager*) p_object)->Remove();
}

// Retail 0x0048ff30. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void WeaponsManager::Remove()
{
	for (LegoS32 index = m_weaponCount - 1; index >= 0; index--) {
		GameObject* weapon = m_weapons[index];
		DecompThiscallVoid(&weapon->m_vtable->m_remove, weapon);
	}
	GameObject::Remove();
	DestroyAllWeapons();
	DecompThiscallVoid(&m_bonusPickup.m_vtable[4], &m_bonusPickup);
	DecompThiscallVoid(&m_pickupBands.m_vtable[4], &m_pickupBands);
}

// Updates the two pickup renderers through their own tables (slot +0x04).
// STUB: LEGORACERS2 0x0048ff80
LegoU32 __fastcall WeaponsManagerUpdate(GameObject* p_object, void*, LegoU32)
{
	typedef LegoU32(__fastcall * PartUpdate)(void*, void*);
	WeaponsManager* manager = (WeaponsManager*) p_object;
	((PartUpdate) manager->m_pickupBands.m_vtable[1])(&manager->m_pickupBands, NULL);
	((PartUpdate) manager->m_bonusPickup.m_vtable[1])(&manager->m_bonusPickup, NULL);
	return 1;
}

// The three messages the manager handles. Retail compares with its own
// buffers at 0x00576f80, 0x00576ff8 and 0x00577010, filled by the static
// initialisers at 0x004918b0, 0x004918d0 and 0x004918f0.
static const CharBuffer24* GetPlayerWantsWeaponName()
{
	static CharBuffer24 name("PLAYER WANTS WEAPON");
	return &name;
}

static const CharBuffer24* GetPlayerDemandsWeaponName()
{
	static CharBuffer24 name("PLAYER DEMANDS WEAPON");
	return &name;
}

static const CharBuffer24* GetPlayerFiresWeaponName()
{
	static CharBuffer24 name("PLAYER FIRES WEAPON");
	return &name;
}

void __fastcall WeaponsManagerProcessMessage(GameObject* p_object, void*, LegoU32 p_name, LegoU32 p_value)
{
	((WeaponsManager*) p_object)->ProcessMessage((const CharBuffer24*) p_name, (void*) p_value);
}

// Slot +0x3c. "PLAYER WANTS WEAPON" comes from a racer that touched a weapon
// pickup (the racer's own handler turns "HIT A PICKUP" into it) with the
// racer and the pickup: a racer without a weapon gets a random one, and the
// pickup plays its sound and is taken (state 3). "PLAYER DEMANDS WEAPON"
// carries a racer and a weapon kind and gives that kind; "PLAYER FIRES
// WEAPON" carries the racer: a held weapon (state 2) is marked to fire
// (state 3), and one already marked fires through its slot +0x5c.
// Retail 0x0048ffb0 (slot +0x3c). Not annotated: the address is missing from
// the tracked function inventory (see docs/fork-notes.md).
void WeaponsManager::ProcessMessage(const CharBuffer24* p_name, void* p_value)
{
	if (strncmp(p_name->m_data, GetPlayerWantsWeaponName()->m_data, 24) == 0) {
		WeaponRequest* request = (WeaponRequest*) p_value;
		if (GiveRacerRandomWeapon(request->m_racer) == 1 && request->m_pickup != NULL) {
			PlayWeaponPickupSound((WeaponPickup*) request->m_pickup, NULL);
			SetWeaponPickupState((WeaponPickup*) request->m_pickup, NULL, 3);
		}
		return;
	}
	if (strncmp(p_name->m_data, GetPlayerDemandsWeaponName()->m_data, 24) == 0) {
		WeaponRequest* request = (WeaponRequest*) p_value;
		GiveRacerWeapon(request->m_racer, (LegoS32) request->m_pickup);
		return;
	}
	if (strncmp(p_name->m_data, GetPlayerFiresWeaponName()->m_data, 24) == 0) {
		GameObject* weapon = FindRacerWeapon(p_value);
		if (weapon == NULL) {
			return;
		}
		LegoU32 state = WeaponField<LegoU32>(weapon, 0x184);
		if (state == 2) {
			FUN_004814f0(weapon, NULL);
		}
		else if (state == 3) {
			DecompThiscallVoid(&((const WeaponRacerDispatch*) weapon->m_vtable)->m_fire, weapon);
		}
	}
}

// Gives a racer that holds no weapon a random one; returns 1 when it did.
// FUNCTION: LEGORACERS2 0x004900d0
LegoU32 WeaponsManager::GiveRacerRandomWeapon(void* p_racer)
{
	if (FindRacerWeapon(p_racer) != NULL) {
		return 0;
	}
	return PickRandomWeaponForRacer(p_racer) == 1;
}

// Gives a racer that holds no weapon one of the given kind; returns 1 unless
// the racer already had one (whether a weapon of the kind was free is not
// reported).
// FUNCTION: LEGORACERS2 0x00490100
LegoU32 WeaponsManager::GiveRacerWeapon(void* p_racer, LegoS32 p_kind)
{
	if (FindRacerWeapon(p_racer) != NULL) {
		return 0;
	}
	GiveWeaponOfKind(p_racer, p_kind);
	return 1;
}

// The weapon a racer holds or has fired: the active entry with that owner
// whose state is not 4. PS2 WeaponsManager::DoesRacerHaveAWeapon.
// STUB: LEGORACERS2 0x00490130
GameObject* WeaponsManager::FindRacerWeapon(void* p_racer)
{
	for (LegoS32 index = 0; index < m_activeCount; index++) {
		if (WeaponField<LegoU32>(m_active[index].m_weapon, 0x184) != 4 && m_active[index].m_owner == p_racer) {
			return m_active[index].m_weapon;
		}
	}
	return NULL;
}

// Appends p_count objects of one weapon class, each flagged 0x400000.
#define CREATE_WEAPONS(p_count, p_size, p_construct, p_template)                                                       \
	for (index = p_count; index != 0; index--) {                                                                       \
		void* storage = AllocateHeapMemory(p_size);                                                                    \
		GameObject* weapon =                                                                                           \
			(storage != NULL) ? p_construct(storage, NULL, &(p_template).m_base) : NULL;                 \
		weapon->m_flags |= 0x400000;                                                                                   \
		m_weapons[m_weaponCount] = weapon;                                                                             \
		m_weaponCount++;                                                                                               \
	}

// FUNCTION: LEGORACERS2 0x00490170
void WeaponsManager::AddActiveWeapon(GameObject* p_weapon, void* p_owner)
{
	m_active[m_activeCount].m_owner = p_owner;
	m_active[m_activeCount].m_weapon = p_weapon;
	m_activeCount++;
}

// Removes a weapon from the active list by moving the last entry into its
// place. The second argument is not used.
// STUB: LEGORACERS2 0x004901b0
void WeaponsManager::RemoveActiveWeapon(GameObject* p_weapon, void*)
{
	for (LegoS32 index = 0; index < m_activeCount; index++) {
		if (m_active[index].m_weapon == p_weapon) {
			if (index != m_activeCount) {
				m_active[index].m_weapon = m_active[m_activeCount - 1].m_weapon;
				m_active[index].m_owner = m_active[m_activeCount - 1].m_owner;
			}
			m_activeCount--;
			return;
		}
	}
}

// Creates the 42 weapon objects of the nine weapon classes. The two
// corkscrews are named "CorkScrew1" and "CorkScrew2" in their template before
// each is built. PS2 WeaponsManager::CreateAllWeaponsForThisGame.
// STUB: LEGORACERS2 0x00490290
void WeaponsManager::CreateAllWeapons()
{
	LegoS32 index;
	CREATE_WEAPONS(2, 0x45a8, ConstructWeapon0x45a8, g_weaponTemplate)
	CREATE_WEAPONS(2, 0x6bc, ConstructWeaponShockwave, g_weaponTemplate)
	CREATE_WEAPONS(4, 0x258, ConstructWeapon0x258, g_weaponTemplate)

	const LegoChar* suffixes[2];
	suffixes[0] = "1";
	suffixes[1] = "2";
	for (LegoS32 corkscrew = 0; corkscrew < 2; corkscrew++) {
		LegoChar* name = g_weaponCorkscrewTemplate.m_base.m_first.m_data;
		strcpy(name, "CorkScrew");
		strcat(name, suffixes[corkscrew]);
		CREATE_WEAPONS(1, 0x5bc, ConstructWeaponCorkscrew, g_weaponCorkscrewTemplate)
	}

	CREATE_WEAPONS(8, 0x2cb8, ConstructWeaponSlizer, g_weaponSlizerTemplate)
	CREATE_WEAPONS(4, 0x4f0, ConstructWeapon0x4f0, g_weaponTemplate0x4f0)
	CREATE_WEAPONS(4, 0x1b0, ConstructWeapon0x1b0, g_weaponTemplate)
	CREATE_WEAPONS(8, 0x220, ConstructWeapon0x220, g_weaponTemplate)
	CREATE_WEAPONS(8, 0x9f8, ConstructWeapon0x9f8, g_weaponTemplate0x9f8)
}
#undef CREATE_WEAPONS

// Destroys every weapon object, last first.
// FUNCTION: LEGORACERS2 0x00490570
void WeaponsManager::DestroyAllWeapons()
{
	for (LegoS32 index = m_weaponCount - 1; index >= 0; index--) {
		GameObject* weapon = m_weapons[index];
		if (weapon != NULL) {
			DecompThiscall(&weapon->m_vtable->m_destroy, weapon, 1);
		}
	}
}

// Rolls 0 to 100 against the racer's seven weapon chances (see
// GetWeaponChances): starting from kind 1, the roll is compared with each
// chance and reduced by it, wrapping round, for up to 21 steps. The first
// kind it falls in that has an idle weapon (state 0) gives that weapon to the
// racer. Returns 1 when a weapon was given. With the random generator off
// (+0x48 clear) the roll is 0.
// STUB: LEGORACERS2 0x004905a0
LegoU32 WeaponsManager::PickRandomWeaponForRacer(void* p_racer)
{
	LegoFloat chances[7];
	GetWeaponChances(chances, p_racer);
	GameRandomState* random = GetGameRandomState();
	LegoFloat roll;
	if (random->m_unk0x48 == 0) {
		roll = 0.0f;
	}
	else {
		GameFloatRandom* stream = &random->m_floatStreams[0];
		stream->m_frame = stream->m_frame * stream->m_multiplier + stream->m_increment;
		LegoU32 bits = (stream->m_frame & stream->m_mantissaMask) | stream->m_state;
		roll = (*(LegoFloat*) &bits - 1.0f) * 100.0f;
	}
	GameObject* found = NULL;
	LegoS32 kind = 0;
	for (LegoS32 step = 0; step <= 20; step++) {
		if (roll < chances[kind] && chances[kind] != 0.0f) {
			for (LegoS32 index = 0; index < m_weaponCount; index++) {
				GameObject* weapon = m_weapons[index];
				if (WeaponField<LegoS32>(weapon, 0x180) == kind + 1 && WeaponField<LegoU32>(weapon, 0x184) == 0) {
					found = weapon;
					break;
				}
			}
		}
		roll -= chances[kind];
		if (found != NULL) {
			DecompThiscallVoid(&((const WeaponRacerDispatch*) found->m_vtable)->m_giveToRacer, found, p_racer);
			return 1;
		}
		kind++;
		if (kind >= 7) {
			kind = 0;
		}
	}
	return 0;
}

// Gives the racer the first idle weapon (state 0) of the kind, if any.
// FUNCTION: LEGORACERS2 0x004906a0
void WeaponsManager::GiveWeaponOfKind(void* p_racer, LegoS32 p_kind)
{
	for (LegoS32 index = 0; index < m_weaponCount; index++) {
		GameObject* weapon = m_weapons[index];
		if (WeaponField<LegoS32>(weapon, 0x180) == p_kind && WeaponField<LegoU32>(weapon, 0x184) == 0) {
			DecompThiscallVoid(&((const WeaponRacerDispatch*) weapon->m_vtable)->m_giveToRacer, weapon, p_racer);
			return;
		}
	}
}

// Percent chances of the seven weapon kinds by race position (rows) for
// races of up to four, up to six and more racers.
// GLOBAL: LEGORACERS2 0x00533f58
static const LegoFloat g_weaponChancesEightRacers[8][7] = {
	{0.0f, 0.0f, 20.0f, 7.0f, 45.0f, 5.0f, 23.0f},
	{0.0f, 0.0f, 20.0f, 10.0f, 40.0f, 5.0f, 25.0f},
	{18.0f, 6.0f, 11.0f, 11.0f, 26.0f, 22.0f, 6.0f},
	{17.0f, 11.0f, 11.0f, 11.0f, 22.0f, 17.0f, 11.0f},
	{10.0f, 15.0f, 15.0f, 15.0f, 20.0f, 15.0f, 10.0f},
	{5.0f, 18.0f, 18.0f, 15.0f, 15.0f, 15.0f, 14.0f},
	{4.0f, 22.0f, 22.0f, 17.0f, 13.0f, 9.0f, 13.0f},
	{0.0f, 27.0f, 24.0f, 18.0f, 13.0f, 5.0f, 13.0f}
};
// GLOBAL: LEGORACERS2 0x00534038
static const LegoFloat g_weaponChancesSixRacers[6][7] = {
	{0.0f, 0.0f, 20.0f, 7.0f, 45.0f, 5.0f, 23.0f},
	{0.0f, 0.0f, 20.0f, 10.0f, 40.0f, 5.0f, 25.0f},
	{18.0f, 6.0f, 11.0f, 11.0f, 26.0f, 22.0f, 6.0f},
	{10.0f, 15.0f, 15.0f, 15.0f, 20.0f, 15.0f, 10.0f},
	{5.0f, 18.0f, 18.0f, 15.0f, 15.0f, 15.0f, 14.0f},
	{0.0f, 27.0f, 24.0f, 18.0f, 13.0f, 5.0f, 13.0f}
};
// GLOBAL: LEGORACERS2 0x005340e0
static const LegoFloat g_weaponChancesFourRacers[4][7] = {
	{0.0f, 0.0f, 20.0f, 7.0f, 45.0f, 5.0f, 23.0f},
	{18.0f, 6.0f, 11.0f, 11.0f, 26.0f, 22.0f, 6.0f},
	{10.0f, 15.0f, 15.0f, 15.0f, 20.0f, 15.0f, 10.0f},
	{4.0f, 20.0f, 25.0f, 20.0f, 13.0f, 5.0f, 13.0f}
};

// Fills the seven chances (percent) of the weapon kinds 1 to 7 for a racer.
// Session mode 3 and mode 5 use fixed sets (mode 5 only kind 4); otherwise
// the row comes from the racer's race position (racer +0x120, +0x3c, 1 =
// leading) in the table for the session's racer count (+0x18). A racer
// whose +0x68 is 2 gets kind 2's chance added to kind 4's.
// STUB: LEGORACERS2 0x004906f0
void WeaponsManager::GetWeaponChances(LegoFloat* p_chances, void* p_racer)
{
	memset(p_chances, 0, 7 * sizeof(LegoFloat));
	switch (g_gameControllerSession->m_mode) {
	case 3:
		p_chances[0] = 20.0f;
		p_chances[1] = 0.0f;
		p_chances[4] = 30.0f;
		p_chances[5] = 15.0f;
		p_chances[3] = 25.0f;
		p_chances[2] = 0.0f;
		p_chances[6] = 10.0f;
		return;
	case 5:
		p_chances[3] = 100.0f;
		p_chances[0] = 0.0f;
		p_chances[1] = 0.0f;
		p_chances[4] = 0.0f;
		p_chances[5] = 0.0f;
		p_chances[2] = 0.0f;
		p_chances[6] = 0.0f;
		return;
	}
	LegoS32 row = *(LegoS32*) (*(LegoU8**) ((LegoU8*) p_racer + 0x120) + 0x3c) - 1;
	for (LegoS32 kind = 0; kind < 7; kind++) {
		LegoS32 racers = (LegoS32) g_gameControllerSession->m_unk0x18;
		if (racers <= 4) {
			p_chances[kind] = g_weaponChancesFourRacers[row][kind];
		}
		else if (racers <= 6) {
			p_chances[kind] = g_weaponChancesSixRacers[row][kind];
		}
		else {
			p_chances[kind] = g_weaponChancesEightRacers[row][kind];
		}
	}
	if (*(LegoS32*) ((LegoU8*) p_racer + 0x68) == 2) {
		p_chances[3] += p_chances[1];
		p_chances[1] = 0.0f;
	}
}

void __fastcall WeaponPickupBandRendererInitialize(void* p_object, void*)
{
	((WeaponPickupBandRenderer*) p_object)->Initialize();
}

// Sets up both shapes. The band is a strip of two vertices per segment around
// a ring of radius 0.95 and height 0.3, drawn with "pickup band.tga"; the
// shell is built by the renderer from "pickup shell.tga". Both materials use
// colour 0.6 grey and differ only in mode (1 and 2). Ends by running the
// update once. PS2 WeaponPickupBandRenderer::Initialise.
// STUB: LEGORACERS2 0x00490830
void WeaponPickupBandRenderer::Initialize()
{
	m_bandHue = 0;
	m_bandRotation.m_x = 0.0f;
	m_bandRotation.m_y = 0.0f;
	m_bandRotation.m_z = 0.0f;
	m_bandHueStep = 0x1680000 / (LegoS32) (g_simulationFrameRate * 5);
	LegoFloat perUpdate = 1.0f / (LegoFloat) (LegoS32) (g_simulationFrameRate + g_simulationFrameRate);
	m_bandRotationStep.m_x = 3.14159274f * perUpdate;
	m_bandRotationStep.m_y = 3.14159274f * -2.0f * perUpdate;
	m_bandRotationStep.m_z = 0.0f * perUpdate;
	m_segments = 0x20;
	m_shellRotation.m_x = 0.0f;
	m_shellHue = 0xb40000;
	m_shellScaleA = 0.0f;
	m_shellRotation.m_y = 0.0f;
	m_shellRotation.m_z = 0.0f;
	m_shellHueStep = 0x1680000 / (LegoS32) (g_simulationFrameRate * 5);
	m_shellRotationStep.m_x = -3.14159274f * perUpdate;
	m_shellRotationStep.m_y = (3.14159274f + 3.14159274f) * perUpdate;
	m_shellRotationStep.m_z = 0.0f * perUpdate;

	RendererAuxiliaryResourceRecord record;
	LegoS32 component;
	for (component = 0; component < 4; component++) {
		record.m_color0[component] = 0.0f;
		record.m_color1[component] = 0.0f;
		record.m_color2[component] = 0.0f;
		record.m_scaledColor1[component] = 0.0f;
	}
	record.m_color1[0] = 0.6f;
	record.m_color1[1] = 0.6f;
	record.m_color1[2] = 0.6f;
	record.m_power = 0.0f;
	record.m_modeFactor = 0.0f;
	record.m_mode = 1;
	record.m_path[0] = 0;
	record.m_callback = NULL;
	m_bandMaterial = g_displayRenderer->AcquireAuxiliaryResource(&record, 0);
	m_bandMaterialRecord = g_displayRenderer->GetAuxiliaryResource(m_bandMaterial);
	m_bandTexture =
		g_displayRenderer->CreateTextureResource("game data\\common\\textures\\pickup band.tga", 0, -1, 1, 1);

	RendererDrawPacketView* packet = (RendererDrawPacketView*) AllocateHeapMemory(sizeof(RendererDrawPacketView));
	if (packet != NULL) {
		packet->m_primitiveCount = 0;
		packet->m_vertexCount = 0;
		packet->m_auxiliaryRecord = 0;
		packet->m_flags = 0;
		packet->m_payload = NULL;
		packet->m_vertices = NULL;
		packet->m_indices = NULL;
		new (&packet->m_defaults) RendererDefaultRecord;
	}
	LegoS32 vertexCount = m_segments * 2;
	m_bandPacket = packet;
	packet->m_auxiliaryRecord = (LegoS16) m_bandMaterial;
	m_bandPacket->m_primitiveCount = (LegoU16) (vertexCount - 2);
	m_bandPacket->m_vertexCount = (LegoU16) vertexCount;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	m_bandPacket->m_vertices = DecompThiscall(&renderer->m_createVertexBuffer, g_displayRenderer, 0xb, vertexCount, 1, 0);
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	m_bandPacket->m_indices = DecompThiscall(&renderer->m_createIndexBuffer, g_displayRenderer, 1, vertexCount);
	RendererDefaultRecord* defaults = &m_bandPacket->m_defaults;
	defaults->m_unk0x00 = 0;
	defaults->m_unk0x04 = 0;
	defaults->m_unk0x07 = 1;
	defaults = &m_bandPacket->m_defaults;
	LegoS32 texture = m_bandTexture;
	if ((LegoS16) defaults->m_unk0x04 < 4) {
		RendererDefaultSlot* slot = &defaults->m_slots[(LegoS16) defaults->m_unk0x04];
		defaults->m_unk0x04++;
		slot->m_value = 0;
		slot->m_mask = (LegoU16) texture;
		slot->m_kind = 0;
		slot->m_flags = 3;
		defaults->m_unk0x00 |= 1;
	}

	RendererVertexBuffer* vertices = m_bandPacket->m_vertices;
	const RendererVertexBufferDispatch* vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	if (DecompThiscall(&vertexDispatch->m_lock, vertices, 0, 0, 1, 0) == 1) {
		LegoFloat angle = 0.0f;
		LegoFloat along = 1.0f;
		LegoFloat angleStep = (3.14159274f + 3.14159274f) / (LegoFloat) m_segments;
		LegoFloat alongStep = -2.0f / (LegoFloat) m_segments;
		vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&vertexDispatch->m_setCursor, vertices, 0);
		for (LegoS32 segment = 0; segment < m_segments; segment++) {
			LegoFloat cosine = (LegoFloat) cos(angle);
			LegoFloat sine = (LegoFloat) sin(angle);
			Vector3 normal;
			normal.m_x = -cosine;
			normal.m_y = 0.0f;
			normal.m_z = sine;
			Vector3 position;
			position.m_x = cosine * -0.95f;
			position.m_y = 0.15f;
			position.m_z = sine * 0.95f;
			RendererTextureCoordinate coordinate;
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentPosition, vertices, &position);
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentNormal, vertices, &normal);
			coordinate.m_u = 0.0f;
			coordinate.m_v = along;
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentTextureCoordinate, vertices, 0, &coordinate);
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_advanceCursor, vertices);

			position.m_y = -0.15f;
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentPosition, vertices, &position);
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentNormal, vertices, &normal);
			coordinate.m_u = 1.0f;
			coordinate.m_v = along;
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_setCurrentTextureCoordinate, vertices, 0, &coordinate);
			vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&vertexDispatch->m_advanceCursor, vertices);

			along += alongStep;
			angle += angleStep;
		}
		vertexDispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&vertexDispatch->m_unlock, vertices, 1);
	}

	// The indices are simply 0..n-1, built in scratch memory from the end of
	// the heap and appended to the index buffer.
	RendererIndexBuffer* indices = m_bandPacket->m_indices;
	const RendererIndexBufferDispatch* indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
	if (DecompThiscall(&indexDispatch->m_lock, indices, 0, 0, 1) == 1) {
		LegoU32 bytes = vertexCount * 2;
		LegoU16* scratch = (LegoU16*) GetMemoryHeap()->AllocateFromEnd(bytes, "Temp indices");
		for (LegoS32 index = 0; index < vertexCount; index++) {
			scratch[index] = (LegoU16) index;
		}
		CopyMemoryBlock(indices->m_writtenEnd, scratch, bytes);
		indices->m_writtenEnd += bytes;
		GetMemoryHeap()->Free(scratch);
		indexDispatch = (const RendererIndexBufferDispatch*) indices->m_vtable;
		DecompThiscallVoid(&indexDispatch->m_unlock, indices, 1, 1);
	}
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) m_bandPacket);

	record.m_mode = 2;
	m_shellMaterial = g_displayRenderer->AcquireAuxiliaryResource(&record, 0);
	m_shellMaterialRecord = g_displayRenderer->GetAuxiliaryResource(m_shellMaterial);
	m_shellTexture =
		g_displayRenderer->CreateTextureResource("game data\\common\\textures\\pickup shell.tga", 0, -1, 1, 1);
	BuildRendererShellPacket(
		g_displayRenderer,
		NULL,
		&m_shellPacket,
		m_shellMaterial,
		m_shellTexture,
		g_displayRenderer->m_unk0x4d0 >= 5 ? 8 : 6,
		1.34f,
		2.0f
	);
	DecompThiscall((LegoU32(__fastcall* const*)(void*, void*)) &m_vtable[1], this);
}

void __fastcall WeaponPickupBandRendererShutdown(void* p_object, void*)
{
	((WeaponPickupBandRenderer*) p_object)->Shutdown();
}

// Frees the shell packet, both textures and materials, then the band packet.
// STUB: LEGORACERS2 0x00490dc0
void WeaponPickupBandRenderer::Shutdown()
{
	RendererDrawPacketView* packet = m_shellPacket;
	if (packet != NULL) {
		ReleaseRendererDrawPacket(packet, NULL);
		FreeHeapMemory(packet);
		m_shellPacket = NULL;
	}
	g_displayRenderer->ReleaseTextureResourceReference(m_shellTexture, 1);
	g_displayRenderer->ReleaseAuxiliaryResource(m_shellMaterial);
	g_displayRenderer->ReleaseTextureResourceReference(m_bandTexture, 1);
	g_displayRenderer->ReleaseAuxiliaryResource(m_bandMaterial);
	packet = m_bandPacket;
	if (packet != NULL) {
		ReleaseRendererDrawPacket(packet, NULL);
		FreeHeapMemory(packet);
		m_bandPacket = NULL;
	}
}

LegoU32 __fastcall WeaponPickupBandRendererUpdate(void* p_object, void*)
{
	return ((WeaponPickupBandRenderer*) p_object)->Update();
}

// Advances both shapes: hue (wrapping at 360 degrees), rotation and matrix,
// then turns the hue into a colour. The band's colour is also written to its
// material; the shell additionally gets two scale factors from its rotation.
// Retail 0x00490e50. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 WeaponPickupBandRenderer::Update()
{
	LegoU32 color;
	LegoU8* bytes;

	m_bandHue += m_bandHueStep;
	if (m_bandHue >= 0x1680000) {
		m_bandHue -= 0x1680000;
	}
	m_bandRotation.m_x += m_bandRotationStep.m_x;
	m_bandRotation.m_y += m_bandRotationStep.m_y;
	m_bandRotation.m_z += m_bandRotationStep.m_z;
	m_bandMatrix.FUN_004a4f60(&m_bandRotation.m_x);
	bytes = (LegoU8*) BuildAnimationHueColor(&color, m_bandHue >> 16, 0x3ff, 0x3ff);
	m_bandColor[0] = bytes[2] * (1.0f / 255.0f);
	m_bandColor[1] = bytes[1] * (1.0f / 255.0f);
	m_bandColor[2] = bytes[0] * (1.0f / 255.0f);
	m_bandColor[3] = bytes[3] * (1.0f / 255.0f);
	m_bandMaterialRecord->m_scaledColor1[0] = m_bandColor[0];
	m_bandMaterialRecord->m_scaledColor1[1] = m_bandColor[1];
	m_bandMaterialRecord->m_scaledColor1[2] = m_bandColor[2];
	m_bandMaterialRecord->m_scaledColor1[3] = m_bandColor[3];

	m_shellHue += m_shellHueStep;
	if (m_shellHue >= 0x1680000) {
		m_shellHue -= 0x1680000;
	}
	m_shellRotation.m_x += m_shellRotationStep.m_x;
	m_shellRotation.m_y += m_shellRotationStep.m_y;
	m_shellRotation.m_z += m_shellRotationStep.m_z;
	m_shellMatrix.FUN_004a4f60(&m_shellRotation.m_x);
	bytes = (LegoU8*) BuildAnimationHueColor(&color, m_shellHue >> 16, 0x3ff, 0x3ff);
	m_shellColor[0] = bytes[2] * (1.0f / 255.0f);
	m_shellColor[1] = bytes[1] * (1.0f / 255.0f);
	m_shellColor[2] = bytes[0] * (1.0f / 255.0f);
	m_shellColor[3] = bytes[3] * (1.0f / 255.0f);
	m_shellScaleA = (LegoFloat) sin(m_shellRotation.m_y) * 0.25f + 0.75f;
	m_shellScaleB = (LegoFloat) cos(m_shellRotation.m_y) * 0.25f + 0.75f;
	return 1;
}

// The pickup's model binding fade (+0xc0, a float: 0 opaque).
inline LegoFloat GetPickupFade(GameObject* p_pickup)
{
	return *(const LegoFloat*) &((GameObjectModelBinding*) p_pickup->m_unk0x48)->m_unk0xC0;
}

// Transform slot +0x14 of the pickup's target at +0x58: its position.
inline const Vector3* GetPickupDrawPosition(GameObject* p_pickup)
{
	typedef const Vector3*(__fastcall * GetPosition)(void*, void*);
	void* target = (LegoU8*) p_pickup + 0x58;
	return (*(const GetPosition*) (*(const LegoU8**) target + 0x14))(target, NULL);
}

inline void SetPickupMaterialColor(
	RendererAuxiliaryResourceRecord* p_record,
	const LegoFloat* p_color,
	LegoFloat p_scale
)
{
	LegoFloat color[4];
	color[0] = p_color[0] * p_scale;
	color[1] = p_color[1] * p_scale;
	color[2] = p_color[2] * p_scale;
	color[3] = p_color[3] * p_scale;
	p_record->m_scaledColor1[0] = color[0];
	p_record->m_scaledColor1[1] = color[1];
	p_record->m_scaledColor1[2] = color[2];
	p_record->m_scaledColor1[3] = color[3];
}

// Sets the world transform to a rotation at the pickup's position and draws
// a packet with it.
inline void DrawPickupPacket(const Matrix3* p_rotation, GameObject* p_pickup, RendererDrawPacketView* p_packet)
{
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_setWorldMatrix, g_displayRenderer, p_rotation, GetPickupDrawPosition(p_pickup));
	renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_drawRendererPacket, g_displayRenderer, p_packet);
}

void __fastcall WeaponPickupBandRendererDraw(void* p_object, void*, GameObject* p_pickup)
{
	((WeaponPickupBandRenderer*) p_object)->Draw(p_pickup);
}

// Draws one weapon pickup at its position: the shell with the shell's
// rotation and colour, the shell again with the band's rotation and colour
// (each faded by the pickup's model binding and scaled by one of the shell's
// two pulse factors), then the band in the band's rotation, whose material
// takes the raw fade as its mode factor.
// Retail 0x00491040 (slot +0x0c; inside the inventory entry at 0x00490dc0).
void WeaponPickupBandRenderer::Draw(GameObject* p_pickup)
{
	LegoFloat fade = GetPickupFade(p_pickup);
	LegoFloat opacity = 1.0f - fade;
	SetPickupMaterialColor(m_shellMaterialRecord, m_shellColor, opacity * m_shellScaleA);
	DrawPickupPacket(&m_shellMatrix, p_pickup, m_shellPacket);
	SetPickupMaterialColor(m_shellMaterialRecord, m_bandColor, opacity * m_shellScaleB);
	DrawPickupPacket(&m_bandMatrix, p_pickup, m_shellPacket);
	m_bandMaterialRecord->m_modeFactor = fade;
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_drawRendererPacket, g_displayRenderer, m_bandPacket);
}

void __fastcall BonusPickupRendererInitialize(void* p_object, void*)
{
	((BonusPickupRenderer*) p_object)->Initialize();
}

// Loads the material (mode 2, all colours zero, mode factor 0.5) and texture,
// builds a sphere and stretches it to 1.5 x 0.8 x 1.5, then runs the update
// once.
// Retail 0x00491220. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
void BonusPickupRenderer::Initialize()
{
	m_hue = 0xb40000;
	m_rotation.m_x = 0.0f;
	m_rotation.m_y = 0.0f;
	m_rotation.m_z = 0.0f;
	m_hueStep = 0x1680000 / (LegoS32) (g_simulationFrameRate * 5);
	LegoFloat perUpdate = 1.0f / (LegoFloat) (LegoS32) (g_simulationFrameRate + g_simulationFrameRate);
	m_rotationStep.m_x = 0.0f * perUpdate;
	m_rotationStep.m_y = (3.14159274f + 3.14159274f) * perUpdate;
	m_rotationStep.m_z = 3.14159274f * perUpdate;

	RendererAuxiliaryResourceRecord record;
	for (LegoS32 component = 0; component < 4; component++) {
		record.m_color0[component] = 0.0f;
		record.m_color1[component] = 0.0f;
		record.m_color2[component] = 0.0f;
		record.m_scaledColor1[component] = 0.0f;
	}
	record.m_path[0] = 0;
	record.m_callback = NULL;
	record.m_power = 0.0f;
	record.m_modeFactor = 0.5f;
	record.m_mode = 2;
	m_material = g_displayRenderer->AcquireAuxiliaryResource(&record, 0);
	m_materialRecord = g_displayRenderer->GetAuxiliaryResource(m_material);
	m_texture =
		g_displayRenderer->CreateTextureResource("game data\\common\\textures\\bonus game pickup.tga", 0, -1, 1, 1);
	BuildRendererShellPacket(
		g_displayRenderer,
		NULL,
		&m_packet,
		m_material,
		m_texture,
		g_displayRenderer->m_unk0x4d0 >= 5 ? 8 : 6,
		1.34f,
		2.5f
	);

	RendererVertexBuffer* vertices = m_packet->m_vertices;
	const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
	if (DecompThiscall(&dispatch->m_lock, vertices, 0, 0, 0, 0) == 1) {
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_setCursor, vertices, 0);
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		for (LegoS32 remaining = (LegoS32) DecompThiscall(&dispatch->m_getCount, vertices); remaining > 0; remaining--) {
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscall(&dispatch->m_getCurrentPosition, vertices)->m_x *= 1.5f;
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscall(&dispatch->m_getCurrentPosition, vertices)->m_y *= 0.8f;
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscall(&dispatch->m_getCurrentPosition, vertices)->m_z *= 1.5f;
			dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
			DecompThiscallVoid(&dispatch->m_advanceCursor, vertices);
		}
		dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		DecompThiscallVoid(&dispatch->m_unlock, vertices, 1);
	}
	const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
	DecompThiscallVoid(&renderer->m_prepareDrawPlan, g_displayRenderer, (RendererStagePlanRequest*) m_packet);
	DecompThiscall((LegoU32(__fastcall* const*)(void*, void*)) &m_vtable[1], this);
}

void __fastcall BonusPickupRendererShutdown(void* p_object, void*)
{
	((BonusPickupRenderer*) p_object)->Shutdown();
}

// Frees the packet, the texture and the material.
// STUB: LEGORACERS2 0x00491460
void BonusPickupRenderer::Shutdown()
{
	RendererDrawPacketView* packet = m_packet;
	if (packet != NULL) {
		ReleaseRendererDrawPacket(packet, NULL);
		FreeHeapMemory(packet);
		m_packet = NULL;
	}
	g_displayRenderer->ReleaseTextureResourceReference(m_texture, 1);
	g_displayRenderer->ReleaseAuxiliaryResource(m_material);
}

LegoU32 __fastcall BonusPickupRendererUpdate(void* p_object, void*)
{
	return ((BonusPickupRenderer*) p_object)->Update();
}

// Advances the hue and rotation, rebuilds both matrices and both colours.
// Retail 0x004914b0. Not annotated: the address is missing from the tracked function
// inventory (see docs/fork-notes.md).
LegoU32 BonusPickupRenderer::Update()
{
	m_hue += m_hueStep;
	if (m_hue >= 0x1680000) {
		m_hue -= 0x1680000;
	}
	LegoS32 opposite = m_hue + 0xb40000;
	if (opposite >= 0x1680000) {
		opposite -= 0x1680000;
	}
	m_rotation.m_x += m_rotationStep.m_x;
	m_rotation.m_y += m_rotationStep.m_y;
	m_rotation.m_z += m_rotationStep.m_z;
	m_matrix.FUN_004a4f60(&m_rotation.m_x);
	LegoFloat mirrored[3];
	mirrored[0] = m_rotation.m_x;
	mirrored[1] = -m_rotation.m_y;
	mirrored[2] = m_rotation.m_z;
	m_mirroredMatrix.FUN_004a4f60(mirrored);

	LegoU32 color;
	LegoU8* bytes = (LegoU8*) BuildAnimationHueColor(&color, m_hue >> 16, 0x3ff, 0x3ff);
	m_color[0] = bytes[2] * (1.0f / 255.0f);
	m_color[1] = bytes[1] * (1.0f / 255.0f);
	m_color[2] = bytes[0] * (1.0f / 255.0f);
	m_color[3] = bytes[3] * (1.0f / 255.0f);
	bytes = (LegoU8*) BuildAnimationHueColor(&color, opposite >> 16, 0x3ff, 0x3ff);
	m_oppositeColor[0] = bytes[2] * (1.0f / 255.0f);
	m_oppositeColor[1] = bytes[1] * (1.0f / 255.0f);
	m_oppositeColor[2] = bytes[0] * (1.0f / 255.0f);
	m_oppositeColor[3] = bytes[3] * (1.0f / 255.0f);
	return 1;
}

void __fastcall BonusPickupRendererDraw(void* p_object, void*, GameObject* p_pickup)
{
	((BonusPickupRenderer*) p_object)->Draw(p_pickup);
}

// Draws the sphere twice at the object's position: with the rotation and
// colour, then with the mirrored rotation and the opposite colour, both
// faded by the object's model binding.
// Retail 0x00491650 (slot +0x0c; inside the inventory entry at 0x00491460).
void BonusPickupRenderer::Draw(GameObject* p_pickup)
{
	LegoFloat opacity = 1.0f - GetPickupFade(p_pickup);
	SetPickupMaterialColor(m_materialRecord, m_color, opacity);
	DrawPickupPacket(&m_matrix, p_pickup, m_packet);
	SetPickupMaterialColor(m_materialRecord, m_oppositeColor, opacity);
	DrawPickupPacket(&m_mirroredMatrix, p_pickup, m_packet);
}
