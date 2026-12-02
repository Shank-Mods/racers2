#ifndef LR2_AISUPERVISOR_H
#define LR2_AISUPERVISOR_H

#include "core/strings/charbuffer24.h"
#include "game/objects/gamemanager.h"
#include "math/vector3.h"

#include <stddef.h>

struct PhysicalLifecycleState;

// The computer cars' route data. A track has one AI supervisor per layer
// ("cAISupervisor", type 8) and many AI sections ("cAISection", type 9); each
// section names its supervisor and registers itself there by index during
// setup. The supervisor's setup runs first (objects are set up in type order)
// and clears the section table. Neither class has its own per-frame update.

// One point of a section's route (0x24 bytes). The direction points along the
// route in its forward sense; the two widths are the track's half widths on
// either side (the narrower one bounds "still at this point").
struct AIRouteRecord {
	Vector3 m_position;   // 0x00
	Vector3 m_direction;  // 0x0c
	LegoFloat m_widthA;   // 0x18
	LegoFloat m_widthB;   // 0x1c
	LegoU32 m_unk0x20;    // 0x20
};
DECOMP_SIZE_ASSERT(AIRouteRecord, 0x24);

// One saved AI section record: a GameObjectTemplate (whose second name is the
// supervisor's name), then the section's data.
struct AISectionTemplate {
	GameObjectTemplate m_base;   // 0x00
	LegoU32 m_index;             // 0x34
	LegoU32 m_next[8];           // 0x38
	LegoU32 m_previous[8];       // 0x58
	LegoU16 m_marked;            // 0x78
	LegoU16 m_unk0x7a;           // 0x7a
	LegoU32 m_unk0x7c;           // 0x7c
	AIRouteRecord m_records[8];  // 0x80
};
DECOMP_SIZE_ASSERT(AISectionTemplate, 0x1a0);

// A run of eight route points. m_next / m_previous hold the supervisor indices
// (1-based, 0 = none) of the sections that follow / precede it; more than one
// entry is a branch.
struct AISection : GameObject {
	AISection(AISectionTemplate* p_template);

	GameObject* m_supervisor;    // 0x58
	LegoU32 m_index;             // 0x5c, its slot in the supervisor (1-based)
	LegoU32 m_next[8];           // 0x60
	LegoU32 m_previous[8];       // 0x80
	LegoU16 m_marked;            // 0xa0, preferred branch when choosing a route
	LegoU16 m_unk0xa2;           // 0xa2
	LegoU32 m_unk0xa4;           // 0xa4
	AIRouteRecord m_records[8];  // 0xa8
};
DECOMP_SIZE_ASSERT(AISection, 0x1c8);

struct ModelResource;

// One saved AI quad record ("cAIQuad", type 9): an editor-only marker of a
// route area. Only m_unk0x96 is touched outside development mode.
struct AIQuadTemplate {
	GameObjectTemplate m_base;  // 0x00
	Vector3 m_corners[4];       // 0x34
	Vector3 m_unk0x64;          // 0x64
	undefined m_unk0x70[0x26];  // 0x70
	LegoU16 m_unk0x96;          // 0x96, 1 is replaced by 100 at setup
};

// PS2 AIQuad. In development mode it shows its four corners as a textured,
// double-sided quad ("AI.tga"); otherwise it is an invisible object.
struct AIQuad : GameObject {
	AIQuad(AIQuadTemplate* p_template);
	~AIQuad();
	void MakeModel();

	ModelResource* m_model;      // 0x58, the editor model (development mode)
	Vector3 m_corners[4];        // 0x5c, template +0x34
	Vector3 m_unk0x8c;           // 0x8c, template +0x64
	undefined m_unk0x98[0x28];   // 0x98
};
DECOMP_SIZE_ASSERT(AIQuad, 0xc0);

struct AISupervisorTemplate {
	GameObjectTemplate m_base; // 0x00
	LegoU32 m_unk0x34;         // 0x34
	LegoU32 m_unk0x38;         // 0x38
	LegoU32 m_unk0x3c;         // 0x3c
	LegoS32 m_sectionCount;    // 0x40
};

struct AISupervisor : GameObject {
	AISupervisor(AISupervisorTemplate* p_template);

	LegoS32 m_sectionCount;      // 0x58, template +0x40
	AISection* m_sections[256];  // 0x5c, section index n is at [n - 1]
	LegoU32 m_unk0x45c;          // 0x45c, template +0x3c
	LegoU32 m_unk0x460;          // 0x460, template +0x38
	undefined m_unk0x464[0x864 - 0x464];
	LegoU32 m_unk0x864;          // 0x864, template +0x34
	LegoFloat m_branchScores[8]; // 0x868, scratch for ChooseNextAISection
	LegoS32 m_objectCount;       // 0x888, AI objects (cars) added by AddAISupervisorObject
	GameObject* m_objects[32];   // 0x88c
};
DECOMP_SIZE_ASSERT(AISupervisor, 0x90c);

// What an AI object (cCarAIObject and relatives) knows about the objects
// around its mobile: distance, cosine between the mobile's forward axis and
// the direction to the object, and the object's body.
struct AIObjectNeighbour {
	LegoFloat m_distance;            // 0x00
	LegoFloat m_alignment;           // 0x04
	PhysicalLifecycleState* m_body;  // 0x08
};
DECOMP_SIZE_ASSERT(AIObjectNeighbour, 0x0c);

// Evidenced prefix of the AI object base that drives one mobile (a car). The
// supervisor creates it by class name (AddAISupervisorObject) and fills the
// three links; the complete class and its size are not recovered.
struct AIObject : GameObject {
	// Derived constructors (cCarAIObject 0x00455ca0) build the GameObject
	// base directly; the base fills no AI fields.
	AIObject(LegoU32 p_type, GameObjectTemplate* p_template) : GameObject(p_type, p_template, NULL) {}

	GameObject* m_mobile;                  // 0x58, the driven car
	LegoU32 m_unk0x5c;                     // 0x5c
	AISupervisor* m_supervisor;            // 0x60
	LegoU32 m_unk0x64;                     // 0x64, AddAISupervisorObject's last argument
	AISection* m_section;                  // 0x68, current route section
	LegoU32 m_unk0x6c;                     // 0x6c
	LegoFloat m_neighbourRangeSquared;     // 0x70
	AIObjectNeighbour m_neighbours[32];    // 0x74
	LegoS32 m_neighbourCount;              // 0x1f4
};
DECOMP_STATIC_ASSERT(offsetof(AIObject, m_section) == 0x68);
DECOMP_STATIC_ASSERT(offsetof(AIObject, m_neighbours) == 0x74);
DECOMP_STATIC_ASSERT(offsetof(AIObject, m_neighbourCount) == 0x1f4);

// AISupervisor routines (retail thiscall; fastcall bridges, EDX unused).
GameObject* __fastcall AddAISupervisorObject(
	AISupervisor* p_supervisor,
	void*,
	GameObject* p_mobile,
	CharBuffer24 p_className,
	LegoU32 p_flag
); // 4b60d0
void __fastcall ChangeAISupervisorObject(void* p_supervisor, void*, GameObject* p_old, GameObject* p_new); // 4b61b0
GameObject* __fastcall GetAISupervisorObject(void* p_supervisor, void*, GameObject* p_mobile);           // 4b61f0
void __fastcall AdvanceAIRoutePosition(
	AISupervisor* p_supervisor,
	void*,
	AISection** p_section,
	LegoS32* p_record,
	const Vector3* p_position,
	Vector3* p_heading,
	LegoBool32 p_forward,
	LegoBool32 p_takeMarked,
	GameObject* p_mobile
); // 4b6230
void __fastcall ChooseNextAISection(
	AISupervisor* p_supervisor,
	void*,
	AISection** p_section,
	const Vector3* p_position,
	Vector3* p_heading,
	LegoBool32 p_forward,
	LegoBool32 p_takeMarked,
	GameObject* p_mobile
); // 4b6450
LegoS32 __fastcall CountAISectionSteps(
	AISupervisor* p_supervisor,
	void*,
	AISection* p_from,
	AISection* p_to,
	LegoS32 p_steps,
	LegoS32 p_depth
); // 4b66f0
void __fastcall GetAIRouteDirection(
	AISupervisor* p_supervisor,
	void*,
	AISection* const* p_section,
	const LegoS32* p_record,
	const Vector3* p_position,
	LegoBool32 p_forward,
	Vector3* p_direction,
	LegoBool32 p_takeMarked,
	Vector3 p_heading
); // 4b67f0
void __fastcall FindAIRoutePosition(
	AISupervisor* p_supervisor,
	void*,
	AISection** p_section,
	LegoS32* p_record,
	const Vector3* p_position
); // 4b6930
LegoBool32 __fastcall IsAIRoutePositionAhead(
	AISupervisor* p_supervisor,
	void*,
	AISection* p_from,
	LegoS32 p_fromRecord,
	AISection* p_to,
	LegoS32 p_toRecord,
	LegoU32 p_unused,
	LegoBool32 p_unconnected
); // 4b6a60
LegoS32 __fastcall FindAISectionDepthForward(AISupervisor* p_supervisor, void*, AISection* p_from, AISection* p_to, LegoS32 p_depth);  // 4b6b30
LegoS32 __fastcall FindAISectionDepthBackward(AISupervisor* p_supervisor, void*, AISection* p_from, AISection* p_to, LegoS32 p_depth); // 4b6bc0

// AI object base helpers (retail thiscall on the AI object).
void __fastcall GatherAIObjectNeighbours(AIObject* p_object, void*);                                           // 4b6fa0
LegoFloat __fastcall GetAIObjectPathOffset(AIObject* p_object, void*, const Vector3* p_point, LegoFloat p_radius); // 4b7250
LegoS32 __fastcall ClassifyAIObjectDirection(
	AIObject* p_object,
	void*,
	const Vector3* p_forward,
	const Vector3* p_direction,
	const Vector3* p_axis
); // 4b73d0

#endif // LR2_AISUPERVISOR_H
