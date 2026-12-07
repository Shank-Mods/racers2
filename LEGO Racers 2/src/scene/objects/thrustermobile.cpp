#include "core/strings/charbuffer128.h"
#include "frontend/preview/cardisplay.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/state/gamerandom.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/buffers/rendererbufferdispatch.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/resources/rendererrecords.h"
#include "scene/effects/effectsmanager.h"
#include "scene/effects/effectsystems.h"
#include "scene/effects/steampoint.h"
#include "scene/objects/foyermodelrender.h"
#include "scene/scripts/foyerscenecirclepool.h"

#include <new.h>
#include <string.h>

// A thruster mobile ("cThrusterMobile", type 9; PS2 ThrusterMobile): moving
// scenery like cGeneralMobile (the same physical model object) with two jets.
// On its first setup it finds the marker groups of its model, whose base
// texture is named THRUSTERPOS01, THRUSTERPOS02 or FLAREPOS01, and puts a
// steam point and a flare on each thruster marker and one more flare on the
// flare marker. The steam points and flares follow the object.

struct ThrusterMobileTemplate {
	FoyerModelRenderTemplate m_base; // 0x00
	LegoU8 m_thrusterFlareColor[4];  // 0xf0, R, G, B, A
	LegoU8 m_steamColor[4];          // 0xf4, copied into the steam records
	LegoU8 m_flareColor[4];          // 0xf8, R, G, B, A
	LegoS32 m_flareKind;             // 0xfc, flare texture 0..2 for the flare marker
};
DECOMP_SIZE_ASSERT(ThrusterMobileTemplate, 0x100);

struct ThrusterMobile : GameObject {
	void Destruct();

	PhysicalLifecycleState* GetLifecycle() { return (PhysicalLifecycleState*) ((LegoU8*) this + 0x58); }
	LegoU32 FindMarkerPosition(Vector3* p_position, const LegoChar* p_textureName);

	undefined m_model[0x180 - 0x58]; // 0x058, the physical model object's state
	LegoU32 m_markersPlaced;         // 0x180
	SteamPoint* m_firstSteam;        // 0x184
	SteamPoint* m_secondSteam;       // 0x188
	LegoU8 m_thrusterFlareColor[4];  // 0x18c
	LegoU8 m_steamColor[4];          // 0x190
	LegoU8 m_flareColor[4];          // 0x194
	LegoS32 m_flareKind;             // 0x198
};
DECOMP_SIZE_ASSERT(ThrusterMobile, 0x19c);

// What EffectFlares::Add (0x00477170) reads.
struct EffectFlareRequest {
	Vector3 m_position;   // 0x00, world position, or the offset in m_object's axes
	GameObject* m_object; // 0x0c, object the flare follows, or NULL
	LegoU32 m_color;      // 0x10, B, G, R, A
	LegoFloat m_size;     // 0x14
	LegoS32 m_kind;       // 0x18, flare texture 0..2
};
DECOMP_SIZE_ASSERT(EffectFlareRequest, 0x1c);

LegoS32 __fastcall AddEffectFlare(EffectFlares* p_flares, void*, const EffectFlareRequest* p_request);

GameObject* __fastcall DestroyThrusterMobile(GameObject* p_object, void*, LegoU32 p_flags);
static void __fastcall InitializeThrusterMobile(GameObject* p_object, void*);
void __fastcall RemoveThrusterMobile(GameObject* p_object, void*);
static GameObject* __fastcall DestroyThrusterMobileLifecycleOwner(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags);

static const void* __fastcall GetThrusterMobileTypeAddress(GameObject* p_object, void*)
{
	// Retail 0x40ec90 is the shared LEA EAX,[ECX+4]; RET body.
	return &p_object->m_type;
}

#define THRUSTER_CALLBACK(p_function) ((void(__cdecl*)())(p_function))
// Retail table 0x00531d60: the physical model's lifecycle table with this
// object's destroy thunk at +0x48.
// GLOBAL: LEGORACERS2 0x00531d60
static const PhysicalLifecycleDispatch g_thrusterMobileLifecycleDispatch = {
	{THRUSTER_CALLBACK(&IsLifecycleActive),
	 THRUSTER_CALLBACK(&GetLifecycleParentValue),
	 THRUSTER_CALLBACK(&GameObjectBaseTrue),
	 THRUSTER_CALLBACK(&CarDisplayLifecycleCopyTargetData),
	 THRUSTER_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 THRUSTER_CALLBACK(&GetLifecyclePosition),
	 THRUSTER_CALLBACK(&GetLifecycleRotation),
	 THRUSTER_CALLBACK(&GetLifecycleOrientation),
	 THRUSTER_CALLBACK(&SetLifecyclePosition),
	 THRUSTER_CALLBACK(&SetLifecycleOrientation),
	 THRUSTER_CALLBACK(&GetLifecycleParent),
	 THRUSTER_CALLBACK(&IntegrateFoyerLifecycleMotion),
	 THRUSTER_CALLBACK(&ApplyFoyerLifecycleForces),
	 THRUSTER_CALLBACK(&GameObjectBaseZeroOneArgument),
	 THRUSTER_CALLBACK(&GameObjectBaseNoOpOneArgument),
	 THRUSTER_CALLBACK(&GameObjectBaseNoOpTwoArguments),
	 THRUSTER_CALLBACK(&CaptureLifecycleTransform),
	 THRUSTER_CALLBACK(&GetCapturedLifecycleTransform),
	 THRUSTER_CALLBACK(&DestroyThrusterMobileLifecycleOwner),
	 THRUSTER_CALLBACK(&ClearLifecycleMotion)}
};
#undef THRUSTER_CALLBACK

// Retail table 0x00531db0 (21 slots). The update (+0x18, retail 0x004047a0)
// is a plain "return 0" with one argument.
// GLOBAL: LEGORACERS2 0x00531db0
static const FoyerModelRenderDispatch g_thrusterMobileDispatch = {
	{&DestroyThrusterMobile,
	 &GameObjectBaseApplyChildTransform,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &InitializeThrusterMobile,
	 &GameObjectBaseTrue,
	 &GameObjectBaseZeroOneArgument,
	 &RemoveThrusterMobile,
	 &IntegrateFoyerModelRenderMotion,
	 &ApplyFoyerModelRenderForces,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseNoOp,
	 &GameObjectBaseDrawChild,
	 &GameObjectBaseNoOpOneArgument,
	 &GameObjectBaseZero,
	 &GameObjectBaseNoOpTwoArguments,
	 &GameObjectBaseZero,
	 &GameObjectBaseZeroTwoArguments,
	 &GameObjectBaseUpdateRegion,
	 (GameObjectDispatchView::Update) &UpdateFoyerModelRenderRegion},
	&GetThrusterMobileTypeAddress
};

// STUB: LEGORACERS2 0x00451cd0
ThrusterMobile* __fastcall ConstructThrusterMobile(ThrusterMobile* p_object, void*, ThrusterMobileTemplate* p_template)
{
	ConstructFoyerModelRenderObject(p_object, NULL, e_gameObjectClass9, &p_template->m_base.m_base);
	p_object->m_markersPlaced = 0;
	memcpy(p_object->m_thrusterFlareColor, p_template->m_thrusterFlareColor, 4);
	memcpy(p_object->m_steamColor, p_template->m_steamColor, 4);
	memcpy(p_object->m_flareColor, p_template->m_flareColor, 4);
	p_object->m_flareKind = p_template->m_flareKind;
	p_object->m_vtable = &g_thrusterMobileDispatch.m_object;
	p_object->GetLifecycle()->m_base.m_vtable = (const GameLifecycleDispatchView*) &g_thrusterMobileLifecycleDispatch;
	return p_object;
}


// FUNCTION: LEGORACERS2 0x00451d40
GameObject* __fastcall DestroyThrusterMobile(GameObject* p_object, void*, LegoU32 p_flags)
{
	((ThrusterMobile*) p_object)->Destruct();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// FUNCTION: LEGORACERS2 0x00451d60
void ThrusterMobile::Destruct()
{
	m_vtable = &g_thrusterMobileDispatch.m_object;
	GetLifecycle()->m_base.m_vtable = (const GameLifecycleDispatchView*) &g_thrusterMobileLifecycleDispatch;
	((FoyerModelRenderObject*) this)->Destruct();
}

// Builds the record shared by both jets. Retail leaves the record's position,
// offset and dormant word uninitialized on its stack; the position only feeds
// the culling radius (FollowParent moves the point), so they are zero here,
// and a zero dormant word keeps the steam updated.
static inline void BuildThrusterSteamTemplate(SteamPointTemplate* p_template, const LegoU8* p_color)
{
	memset(p_template, 0, sizeof(*p_template));
	p_template->m_base.m_flags = 0;
	p_template->m_base.m_first = CharBuffer24("NoName");
	p_template->m_base.m_second = CharBuffer24("");
	p_template->m_parentName = CharBuffer24();
	memcpy(p_template->m_color, p_color, 4);
	p_template->m_orientation.m_x = 0.0f;
	p_template->m_orientation.m_y = 0.0f;
	p_template->m_orientation.m_z = 0.0f;
	p_template->m_orientation.m_w = 1.0f;
	p_template->m_lifetime = 0.5f;
	p_template->m_growth = -0.45f;
	p_template->m_size = 0.75f;
	p_template->m_radius = 0.5f;
	p_template->m_height = 0.25f;
	p_template->m_density = 1.0f;
	p_template->m_speed = 0.15f;
	p_template->m_spin = 0.5f;
	p_template->m_alpha = 1.0f;
}

static inline SteamPoint* CreateThrusterSteam(SteamPointTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(SteamPoint));
	SteamPoint* steam = storage != NULL ? new (storage) SteamPoint(p_template) : NULL;
	// Retail calls the setup slot without a NULL check.
	if (steam != NULL) {
		steam->m_vtable->m_initialize(steam, NULL);
	}
	return steam;
}

static inline LegoU32 PackThrusterFlareColor(const LegoU8* p_color)
{
	LegoU32 color;
	LegoU8* bytes = (LegoU8*) &color;
	bytes[LR2_WORD_BYTE(0)] = p_color[2];
	bytes[LR2_WORD_BYTE(1)] = p_color[1];
	bytes[LR2_WORD_BYTE(2)] = p_color[0];
	bytes[LR2_WORD_BYTE(3)] = p_color[3];
	return color;
}

// PS2 ThrusterMobile::InitialiseObject.
// Retail 0x00451d80 (slot +0x10; inside the inventory entry at 0x00451d60).
static void __fastcall InitializeThrusterMobile(GameObject* p_object, void*)
{
	ThrusterMobile* thruster = (ThrusterMobile*) p_object;
	if ((thruster->m_flags & 0x800000) == 0) {
		SteamPointTemplate steamTemplate;
		BuildThrusterSteamTemplate(&steamTemplate, thruster->m_steamColor);
		thruster->m_firstSteam = CreateThrusterSteam(&steamTemplate);
		thruster->m_secondSteam = CreateThrusterSteam(&steamTemplate);
	}
	InitializeFoyerModelRenderObject(thruster, NULL);
	thruster->m_flags = (thruster->m_flags & 0xffe03fff) | 0x2000;
	if (thruster->m_markersPlaced != 0) {
		return;
	}
	thruster->m_markersPlaced = 1;
	EffectFlares* flares = ((EffectsManager*) g_gameController.m_effectsManager)->m_flares;
	EffectFlareRequest flare;
	flare.m_object = thruster;
	flare.m_color = PackThrusterFlareColor(thruster->m_thrusterFlareColor);
	flare.m_size = 1.25f;
	flare.m_kind = 0;
	Vector3 marker;
	thruster->FindMarkerPosition(&marker, "THRUSTERPOS01");
	flare.m_position = marker;
	AddEffectFlare(flares, NULL, &flare);
	if (thruster->m_firstSteam != NULL) {
		thruster->m_firstSteam->Attach(thruster->GetLifecycle(), &marker);
	}
	thruster->FindMarkerPosition(&marker, "THRUSTERPOS02");
	flare.m_position = marker;
	AddEffectFlare(flares, NULL, &flare);
	if (thruster->m_secondSteam != NULL) {
		thruster->m_secondSteam->Attach(thruster->GetLifecycle(), &marker);
	}
	if (thruster->FindMarkerPosition(&marker, "FLAREPOS01") != 0) {
		flare.m_position = marker;
		flare.m_color = PackThrusterFlareColor(thruster->m_flareColor);
		flare.m_size = 6.0f;
		flare.m_kind = thruster->m_flareKind;
		AddEffectFlare(flares, NULL, &flare);
	}
}

// PS2 ThrusterMobile::ShutDownObject. The steam points are shut down and
// destroyed with the object.
// STUB: LEGORACERS2 0x004520d0
void __fastcall RemoveThrusterMobile(GameObject* p_object, void*)
{
	ThrusterMobile* thruster = (ThrusterMobile*) p_object;
	DecompThiscallFunctionVoid(&CarDisplayModelRemove, thruster);
	// Retail shuts each point down before its NULL check and keeps the
	// pointers; the checks here only cover a failed allocation.
	GameObject* steam = thruster->m_secondSteam;
	if (steam != NULL) {
		DecompThiscallVoid(&steam->m_vtable->m_remove, steam);
		DecompThiscall(&steam->m_vtable->m_destroy, steam, 1);
	}
	steam = thruster->m_firstSteam;
	if (steam != NULL) {
		DecompThiscallVoid(&steam->m_vtable->m_remove, steam);
		DecompThiscall(&steam->m_vtable->m_destroy, steam, 1);
	}
}

// Averages the vertices of the first model group whose base texture (the
// first layer of type 0) has the given file name, and sets that group's
// material mode factor to 2. Returns 0 with a zero position when no group
// matches.
// STUB: LEGORACERS2 0x00452110
LegoU32 ThrusterMobile::FindMarkerPosition(Vector3* p_position, const LegoChar* p_textureName)
{
	p_position->m_x = 0.0f;
	p_position->m_y = 0.0f;
	p_position->m_z = 0.0f;
	void* model = ((GameObjectModelBinding*) m_unk0x48)->m_model;
	LegoU8* geometry = *(LegoU8**) ((LegoU8*) model + 0x0c);
	LegoS32 groupCount = *(LegoS32*) (geometry + 8);
	for (LegoS32 group = 0; group < groupCount; group++) {
		LegoU8* primitive = *(LegoU8**) (geometry + 0x10) + group * 0x3c;
		LegoS32 texture = -1;
		LegoS16 layerCount = *(LegoS16*) (primitive + 0x18);
		for (LegoS16 layer = 0; layer < layerCount; layer++) {
			if (*(LegoU32*) (primitive + 0x1c + layer * 8) == 0) {
				texture = *(LegoS16*) (primitive + 0x20 + layer * 8);
				break;
			}
		}
		const RendererMainDispatch* renderer = (const RendererMainDispatch*) g_displayRenderer->m_vtable;
		RendererTextureRecord* record = DecompThiscall(&renderer->m_getTextureRecord, g_displayRenderer, texture);
		CharBuffer128 path(record->m_resourcePath);
		CharBuffer24 name;
		path.CopyBasenameTo(&name);
		if (strcmp(p_textureName, name.m_data) != 0) {
			continue;
		}
		RendererVertexBuffer* vertices = *(RendererVertexBuffer**) (primitive + 0x0c);
		const RendererVertexBufferDispatch* dispatch = (const RendererVertexBufferDispatch*) vertices->m_vtable;
		LegoS32 vertexCount = DecompThiscall(&dispatch->m_getCount, vertices);
		dispatch->m_lock(vertices, NULL, 0, vertexCount, 0, 0);
		dispatch->m_setCursor(vertices, NULL, 0);
		for (LegoS32 remaining = vertexCount; remaining > 0; remaining--) {
			const Vector3* position = dispatch->m_getCurrentPosition(vertices, NULL);
			p_position->m_x += position->m_x;
			p_position->m_y = position->m_y + p_position->m_y;
			p_position->m_z = position->m_z + p_position->m_z;
			dispatch->m_advanceCursor(vertices, NULL);
		}
		dispatch->m_unlock(vertices, NULL, 0);
		g_displayRenderer->GetAuxiliaryResource(*(LegoS16*) (primitive + 4))->m_modeFactor = 2.0f;
		LegoFloat reciprocal = 1.0f / vertexCount;
		p_position->m_x *= reciprocal;
		p_position->m_y *= reciprocal;
		p_position->m_z *= reciprocal;
		return 1;
	}
	return 0;
}

static const LegoChar* __fastcall GetThrusterMobileFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004522f0 (factory slot +0x04; inside the inventory entry at 0x00452110).
static GameObject* __fastcall ConstructThrusterMobileFromFactory(
	GameObjectFactoryEntry*,
	void*,
	LegoU32,
	GameObjectTemplate* p_template
)
{
	void* storage = AllocateHeapMemory(sizeof(ThrusterMobile));
	if (storage == NULL) {
		return NULL;
	}
	return ConstructThrusterMobile((ThrusterMobile*) storage, NULL, (ThrusterMobileTemplate*) p_template);
}

// Retail 0x00452350 (lifecycle slot +0x48; inside the inventory entry at 0x00452330).
static GameObject* __fastcall DestroyThrusterMobileLifecycleOwner(PhysicalLifecycleState* p_state, void*, LegoU32 p_flags)
{
	return DestroyThrusterMobile((GameObject*) ((LegoU8*) p_state - 0x58), NULL, p_flags);
}

// Takes a free flare entry and a particle record, loads the flare texture if
// needed, and sets the record up as a whole-texture sprite of the requested
// colour and size, either at the position or following the object at that
// offset. Returns the entry index, or -1 when the entries or the particle
// pool are exhausted.
// STUB: LEGORACERS2 0x00477170
LegoS32 __fastcall AddEffectFlare(EffectFlares* p_flares, void*, const EffectFlareRequest* p_request)
{
	LegoS32 index;
	for (index = 0; index < 0x100; index++) {
		if (p_flares->m_entries[index].m_record == NULL) {
			break;
		}
	}
	if (index == 0x100) {
		return -1;
	}
	EffectParticle* record = (EffectParticle*) g_foyerSceneCirclePool.AllocateRecord();
	if (record == NULL) {
		return -1;
	}
	p_flares->m_count++;
	EffectFlares::Entry* entry = &p_flares->m_entries[index];
	entry->m_record = record;
	entry->m_object = p_request->m_object;
	if (p_flares->m_textures[p_request->m_kind] == -1) {
		p_flares->SetTextureLoaded(p_request->m_kind, TRUE);
	}
	record->m_color = p_request->m_color;
	*(LegoU32*) entry->m_unk0x14 = p_request->m_color;
	record->m_unk0x48 = 2;
	record->m_width = p_request->m_size;
	record->m_unk0x34 = 1.0f;
	record->m_height = p_request->m_size;
	EffectSpriteFrame frame;
	frame.m_texture = p_flares->m_textures[p_request->m_kind];
	frame.m_uv[0][0] = 0.0f;
	frame.m_uv[0][1] = 1.0f;
	frame.m_uv[1][0] = 1.0f;
	frame.m_uv[1][1] = 0.0f;
	record->m_frame = frame;
	record->m_velocity.m_x = 0.0f;
	record->m_velocity.m_y = 0.0f;
	record->m_velocity.m_z = 0.0f;
	if (p_request->m_object != NULL) {
		entry->m_offset = p_request->m_position;
		p_flares->UpdateEntryPosition(entry);
	}
	else {
		record->m_position = p_request->m_position;
	}
	LegoFloat random = GetFoyerSceneRandomUnit(&GetGameRandomState()->m_floatStreams[1], NULL);
	record->m_duration = 0.5f;
	record->m_state = index;
	record->m_time = random * 0.5f;
	return index;
}

// Retail table 0x00531e00.
// GLOBAL: LEGORACERS2 0x00531e00
static const GameObjectFactoryDispatch g_thrusterMobileFactoryDispatch = {
	&GetThrusterMobileFactoryClassName,
	&ConstructThrusterMobileFromFactory,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct ThrusterMobileFactoryRegistration : GameObjectFactoryEntry {
	ThrusterMobileFactoryRegistration() : GameObjectFactoryEntry("cThrusterMobile") { m_vtable = &g_thrusterMobileFactoryDispatch; }
};

// Registered by the static initializer at 0x00452330.
// GLOBAL: LEGORACERS2 0x0056f6e0
static ThrusterMobileFactoryRegistration g_thrusterMobileFactoryRegistration;
