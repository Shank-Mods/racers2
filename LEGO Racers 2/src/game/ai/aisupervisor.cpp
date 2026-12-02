#include "game/ai/aisupervisor.h"

#include "core/application/application.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/race/racesupport.h"
#include "math/matrix3.h"
#include "memory/memoryheap.h"
#include "physics/dynamics/physicallifecycle.h"
#include "render/buffers/sourcevertexlayout.h"

#include <math.h>
#include <new.h>
#include <stdio.h>
#include <string.h>

GameObject* __cdecl FindGameObjectByName(const LegoChar* p_name, LegoU32 p_unused, const LegoU32* p_typeMask); // 4a37f0
void __fastcall ToggleGameObjectFlag(LegoU32* p_mask, void*, LegoU32 p_bitIndex);                              // 4a3a60
void __fastcall FUN_004b60c0(void* p_this, void*, void* p_entry); // registers an AI section with its supervisor

struct AIObjectDispatch {
	GameObjectDispatchView m_base;
	LegoU32(__fastcall* m_getAllocationSize)(GameObject*, void*);
};
DECOMP_SIZE_ASSERT(AIObjectDispatch, 0x54);

static LegoU32 __fastcall GetAISectionAllocationSize(GameObject*, void*);
static void __fastcall InitializeAISection(GameObject* p_object, void*);
static LegoU32 __fastcall GetAISupervisorAllocationSize(GameObject*, void*);
static void __fastcall InitializeAISupervisor(GameObject* p_object, void*);

// Shared retail bodies reused by these tables: 0x004047a0 (xor eax, eax;
// ret 4) and 0x004ba110 (mov eax, 3; ret). The rebuild points the latter at
// GetFileStorageMode, which has the same bytes; the linker folds the two, and
// a second copy here would flip which name the report keeps.
LegoBool32 __stdcall IsCollisionSweepPositionClear(CollisionProxy* p_proxy);
LegoS32 GetFileStorageMode();

#define AI_OBJECT_DISPATCH(p_initialize, p_isActive, p_update, p_size)                                             \
	{{&GameObjectBaseDestroy,                                                                                        \
	  &GameObjectBaseApplyChildTransform,                                                                            \
	  &GameObjectBaseNoOp,                                                                                           \
	  &GameObjectBaseNoOp,                                                                                           \
	  (p_initialize),                                                                                                \
	  (p_isActive),                                                                                                  \
	  (p_update),                                                                                                    \
	  &GameObjectBaseRemove,                                                                                         \
	  &GameObjectBaseZero,                                                                                           \
	  &GameObjectBaseZero,                                                                                           \
	  &GameObjectBaseNoOp,                                                                                           \
	  &GameObjectBaseNoOp,                                                                                           \
	  &GameObjectBaseDrawChild,                                                                                      \
	  &GameObjectBaseNoOpOneArgument,                                                                                \
	  &GameObjectBaseZero,                                                                                           \
	  &GameObjectBaseNoOpTwoArguments,                                                                               \
	  &GameObjectBaseZero,                                                                                           \
	  &GameObjectBaseZeroTwoArguments,                                                                               \
	  &GameObjectBaseUpdateRegion,                                                                                   \
	  &GameObjectBaseNoOpOneArgument},                                                                               \
	 (p_size)}

// Retail table 0x00535d6c.
static const AIObjectDispatch g_aiSectionDispatch =
	AI_OBJECT_DISPATCH(&InitializeAISection, &GameObjectBaseTrue, &GameObjectBaseZeroOneArgument, &GetAISectionAllocationSize);

// Retail table 0x00535e14.
static const AIObjectDispatch g_aiSupervisorDispatch = AI_OBJECT_DISPATCH(
	&InitializeAISupervisor,
	&GameObjectBaseZero,
	(GameObjectDispatchView::ValueArgument) &IsCollisionSweepPositionClear,
	&GetAISupervisorAllocationSize
);

#undef AI_OBJECT_DISPATCH

static void CopyAISectionData(AISection* p_section, const AISectionTemplate* p_template)
{
	p_section->m_index = p_template->m_index;
	p_section->m_marked = p_template->m_marked;
	p_section->m_unk0xa2 = p_template->m_unk0x7a;
	p_section->m_unk0xa4 = p_template->m_unk0x7c;
}

// STUB: LEGORACERS2 0x004b5680
AISection::AISection(AISectionTemplate* p_template) : GameObject(0x900, &p_template->m_base, NULL)
{
	CopyAISectionData(this, p_template);
	m_vtable = &g_aiSectionDispatch.m_base;
}

// Retail 0x004b56d0 (inside the inventory entry at 0x004b5680).
static LegoU32 __fastcall GetAISectionAllocationSize(GameObject*, void*)
{
	return sizeof(AISection);
}

// Retail 0x004b56e0 (slot +0x10; inside the inventory entry at 0x004b5680).
// Outside development mode the section finds its supervisor by name, on its
// own layer (or any layer for layer 0xfc), and registers itself there.
static void __fastcall InitializeAISection(GameObject* p_object, void*)
{
	AISection* section = (AISection*) p_object;
	section->Initialize();
	AISectionTemplate* source = (AISectionTemplate*) section->m_template;
	CopyAISectionData(section, source);
	for (LegoS32 index = 0; index < 8; index++) {
		section->m_next[index] = source->m_next[index];
		section->m_previous[index] = source->m_previous[index];
	}
	for (LegoS32 record = 0; record < 8; record++) {
		memcpy(&section->m_records[record], &source->m_records[record], sizeof(section->m_records[record]));
	}
	if (GetApplication()->IsDevelopmentMode() != FALSE) {
		return;
	}
	LegoU8 layer = (LegoU8) (source->m_base.m_flags >> 5);
	LegoU32 mask[8];
	LegoU32 fill = layer == 0xfc ? 0xffffffff : 0;
	for (LegoS32 word = 0; word < 8; word++) {
		mask[word] = fill;
	}
	if (layer != 0xfc) {
		ToggleGameObjectFlag(mask, NULL, layer);
	}
	section->m_supervisor = FindGameObjectByName(source->m_base.m_second.m_data, 1, mask);
	FUN_004b60c0(section->m_supervisor, NULL, section);
}

// Development tools only (editor models, occlusion generation).
// STUB: LEGORACERS2 0x004b5f10
void SourceVertexLayout::Initialize(LegoU32 p_flags, LegoU16 p_unk0x1a, LegoS32 p_texCoordCount, LegoU32 p_alignment)
{
	m_stride = 0;
	m_unk0x1a = p_unk0x1a;
	m_texCoordCount = p_texCoordCount;
	m_flags = (LegoU16) p_flags;
	if (p_flags & 1) {
		m_positionOffset = 0;
		m_stride = 12;
	}
	LegoU32 mask = ~(p_alignment - 1);
	m_stride = (p_alignment + m_stride - 1) & mask;
	if (p_flags & 2) {
		m_normalOffset = m_stride;
		m_stride += 12;
	}
	m_stride = (p_alignment + m_stride - 1) & mask;
	if (p_alignment == 16) {
		if (p_flags & 0x14) {
			m_colorOffset = m_stride - 4;
		}
	}
	else {
		if (p_flags & 0x14) {
			m_colorOffset = m_stride;
			m_stride += 4;
		}
		m_stride = (p_alignment + m_stride - 1) & mask;
	}
	if ((p_flags & 8) && p_texCoordCount > 0) {
		m_texCoordOffset = m_stride;
		m_stride += p_texCoordCount * 8;
	}
	m_stride = (p_alignment + m_stride - 1) & mask;
}

static void CopyAISupervisorData(AISupervisor* p_supervisor, const AISupervisorTemplate* p_template)
{
	p_supervisor->m_sectionCount = p_template->m_sectionCount;
	p_supervisor->m_unk0x45c = p_template->m_unk0x3c;
	p_supervisor->m_unk0x460 = p_template->m_unk0x38;
	p_supervisor->m_unk0x864 = p_template->m_unk0x34;
	p_supervisor->m_objectCount = 0;
}

// STUB: LEGORACERS2 0x004b5ff0
AISupervisor::AISupervisor(AISupervisorTemplate* p_template) : GameObject(0x800, &p_template->m_base, NULL)
{
	CopyAISupervisorData(this, p_template);
	m_vtable = &g_aiSupervisorDispatch.m_base;
}

// Retail 0x004b6050 (inside the inventory entry at 0x004b5ff0).
static LegoU32 __fastcall GetAISupervisorAllocationSize(GameObject*, void*)
{
	return sizeof(AISupervisor);
}

// STUB: LEGORACERS2 0x004b6060
static void __fastcall InitializeAISupervisor(GameObject* p_object, void*)
{
	((AISupervisor*) p_object)->Initialize();
	AISupervisor* supervisor = (AISupervisor*) p_object;
	CopyAISupervisorData(supervisor, (const AISupervisorTemplate*) supervisor->m_template);
	memset(supervisor->m_objects, 0, sizeof(supervisor->m_objects));
	memset(supervisor->m_sections, 0, sizeof(supervisor->m_sections));
}

// Creates the AI object (class p_className, for example "cCarAIObject") that
// drives p_mobile, links it to the supervisor and the mobile, and returns it.
// LegoRacer::InitialiseObject calls it with the racer's AI class name and 1.
// Retail stores and dereferences the result without a NULL check.
// STUB: LEGORACERS2 0x004b60d0
GameObject* __fastcall AddAISupervisorObject(
	AISupervisor* p_supervisor,
	void*,
	GameObject* p_mobile,
	CharBuffer24 p_className,
	LegoU32 p_flag
)
{
	// Retail's second name is the writable empty string at 0x00553888.
	CharBuffer24 secondName("");
	GameObjectTemplate objectTemplate;
	objectTemplate.m_flags = 0;
	objectTemplate.m_first = CharBuffer24("NoName");
	objectTemplate.m_second = secondName;
	objectTemplate.m_first = p_className;
	p_supervisor->m_objects[p_supervisor->m_objectCount] =
		g_gameObjectFactoryRegistry.ConstructByClassName(p_className.m_data, 0x34, &objectTemplate, TRUE);
	((AIObject*) p_supervisor->m_objects[p_supervisor->m_objectCount])->m_supervisor = p_supervisor;
	((AIObject*) p_supervisor->m_objects[p_supervisor->m_objectCount])->m_mobile = p_mobile;
	((AIObject*) p_supervisor->m_objects[p_supervisor->m_objectCount])->m_unk0x64 = p_flag;
	p_supervisor->m_objectCount++;
	return p_supervisor->m_objects[p_supervisor->m_objectCount - 1];
}

// Hands the AI object driving p_old to p_new and clears its 32 route
// records. PS2 AISupervisor::ChangeRegisteredObject.
// STUB: LEGORACERS2 0x004b61b0
void __fastcall ChangeAISupervisorObject(void* p_supervisor, void*, GameObject* p_old, GameObject* p_new)
{
	GameObject* object = GetAISupervisorObject(p_supervisor, NULL, p_old);
	if (object != NULL) {
		LegoU8* bytes = (LegoU8*) object;
		*(GameObject**) (bytes + 0x58) = p_new;
		LegoU32* record = (LegoU32*) (bytes + 0x74);
		LegoU32* end = (LegoU32*) (bytes + 0x1f4);
		while (record != end) {
			record[0] = 0;
			record[1] = 0;
			record[2] = 0;
			record += 3;
		}
		*end = 0;
	}
}

// The AI object whose mobile (+0x58) is p_mobile, or NULL. PS2
// AISupervisor::GetAIObject.
// STUB: LEGORACERS2 0x004b61f0
GameObject* __fastcall GetAISupervisorObject(void* p_supervisor, void*, GameObject* p_mobile)
{
	AISupervisor* supervisor = (AISupervisor*) p_supervisor;
	LegoS32 index;
	for (index = 0; index < 32; index++) {
		GameObject* object = supervisor->m_objects[index];
		if (object != NULL && *(GameObject**) ((LegoU8*) object + 0x58) == p_mobile) {
			return supervisor->m_objects[index];
		}
	}
	return NULL;
}

static inline LegoFloat AIRouteDistanceSquared(const Vector3* p_position, const Vector3* p_point)
{
	LegoFloat x = p_position->m_x - p_point->m_x;
	LegoFloat y = p_position->m_y - p_point->m_y;
	LegoFloat z = p_position->m_z - p_point->m_z;
	return z * z + y * y + x * x;
}

// Moves (section, record) along the route past every point whose plane the
// position has crossed (dot with the point's direction >= 0, reversed when
// driving backwards). A position farther than the point's narrower width
// (plus 40) skips ahead while the following point is closer. At most 100
// points are passed; the result is the first point still ahead.
// STUB: LEGORACERS2 0x004b6230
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
)
{
	AISection* next = *p_section;
	LegoS32 nextRecord = *p_record;
	AISection* section;
	LegoS32 record;
	LegoS32 passed = 0;
	do {
		section = next;
		record = nextRecord;
		if (p_forward != FALSE) {
			if (record == 7) {
				ChooseNextAISection(p_supervisor, NULL, &next, p_position, p_heading, TRUE, p_takeMarked, p_mobile);
				nextRecord = 0;
			}
			else {
				nextRecord = record + 1;
			}
		}
		else if (record == 0) {
			ChooseNextAISection(p_supervisor, NULL, &next, p_position, p_heading, FALSE, p_takeMarked, p_mobile);
			nextRecord = 7;
		}
		else {
			nextRecord = record - 1;
		}

		const AIRouteRecord* current = &section->m_records[record];
		LegoFloat width = current->m_widthA;
		if (width > current->m_widthB) {
			width = current->m_widthB;
		}
		Vector3 offset;
		offset.m_x = p_position->m_x - current->m_position.m_x;
		offset.m_y = p_position->m_y - current->m_position.m_y;
		offset.m_z = p_position->m_z - current->m_position.m_z;
		LegoFloat distance = offset.m_z * offset.m_z + offset.m_y * offset.m_y + offset.m_x * offset.m_x;
		if (distance > width * width + 40.0f &&
			AIRouteDistanceSquared(p_position, &next->m_records[nextRecord].m_position) < distance) {
			continue;
		}

		Vector3 direction = current->m_direction;
		if (p_forward == FALSE) {
			direction.m_x *= -1.0f;
			direction.m_y *= -1.0f;
			direction.m_z *= -1.0f;
		}
		if (offset.m_z * direction.m_z + offset.m_y * direction.m_y + offset.m_x * direction.m_x < 0.0f) {
			break;
		}
		passed++;
	} while (passed < 100);
	*p_section = section;
	*p_record = record;
}

// Picks the section after (or before) *p_section. A single link is taken
// directly. At a branch with p_mobile NULL each candidate scores 1 - its
// alignment with p_heading (normalized in place; retail leaves the Y of a
// reversed direction unnegated), a marked section scores 10000 and, with
// p_takeMarked, is taken outright. With p_mobile the score is the number of
// sections from the candidate to the mobile's AI object's section. The lowest
// non-negative score wins; the first link is the default.
// STUB: LEGORACERS2 0x004b6450
void __fastcall ChooseNextAISection(
	AISupervisor* p_supervisor,
	void*,
	AISection** p_section,
	const Vector3*,
	Vector3* p_heading,
	LegoBool32 p_forward,
	LegoBool32 p_takeMarked,
	GameObject* p_mobile
)
{
	LegoU32 marked = 0;
	const LegoU32* links = p_forward != FALSE ? (*p_section)->m_next : (*p_section)->m_previous;
	LegoS32 count;
	for (count = 0; count < 8; count++) {
		if (links[count] == 0) {
			break;
		}
	}
	if (count < 2) {
		*p_section = p_supervisor->m_sections[links[0] - 1];
		return;
	}

	LegoFloat* scores = p_supervisor->m_branchScores;
	LegoS32 fill;
	for (fill = 0; fill < 8; fill++) {
		scores[fill] = -1.0f;
	}
	if (p_mobile == NULL) {
		LegoS32 link;
		for (link = 0; link < 8; link++) {
			if (links[link] == 0) {
				continue;
			}
			p_heading->Normalize();
			AISection* candidate = p_supervisor->m_sections[links[link] - 1];
			LegoFloat x;
			LegoFloat y;
			LegoFloat z;
			if (p_forward != FALSE) {
				x = candidate->m_records[0].m_direction.m_x;
				y = candidate->m_records[0].m_direction.m_y;
				z = candidate->m_records[0].m_direction.m_z;
			}
			else {
				x = -candidate->m_records[7].m_direction.m_x;
				y = candidate->m_records[7].m_direction.m_y;
				z = -candidate->m_records[7].m_direction.m_z;
			}
			LegoFloat alignment = y * p_heading->m_y + z * p_heading->m_z + x * p_heading->m_x;
			if (alignment < 0.0f) {
				alignment = 0.0f;
			}
			LegoFloat score = 1.0f - alignment;
			if (score < 0.0f) {
				score = 0.0f;
			}
			else if (score > 1.0f) {
				score = 1.0f;
			}
			scores[link] = score;
			if (candidate->m_marked != 0 && marked == 0) {
				scores[link] = 10000.0f;
				marked = links[link];
			}
		}
		if (marked != 0 && p_takeMarked != FALSE) {
			*p_section = p_supervisor->m_sections[marked - 1];
			return;
		}
	}
	else {
		AIObject* object = (AIObject*) GetAISupervisorObject(p_supervisor, NULL, p_mobile);
		if (object != NULL) {
			AISection* target = object->m_section;
			LegoS32 branch;
			for (branch = 0; branch < 8; branch++) {
				if (links[branch] != 0) {
					scores[branch] = (LegoFloat) CountAISectionSteps(
						p_supervisor,
						NULL,
						p_supervisor->m_sections[links[branch] - 1],
						target,
						0,
						0
					);
				}
			}
		}
	}

	LegoFloat best = scores[0];
	LegoU32 choice = links[0];
	LegoS32 scan;
	for (scan = 1; scan < 8; scan++) {
		if (scores[scan] >= 0.0f && best > scores[scan]) {
			choice = links[scan];
			best = scores[scan];
		}
	}
	*p_section = p_supervisor->m_sections[choice - 1];
}

// Sections from p_from to p_to: follows single links (counting each), and at
// a branch recurses into every link, keeping the smallest count. 10000 means
// unreachable: a loop back to p_from, more than 10 steps or a fourth branch.
// STUB: LEGORACERS2 0x004b66f0
LegoS32 __fastcall CountAISectionSteps(
	AISupervisor* p_supervisor,
	void*,
	AISection* p_from,
	AISection* p_to,
	LegoS32 p_steps,
	LegoS32 p_depth
)
{
	if (p_from == p_to) {
		return p_steps;
	}
	AISection* section = p_from;
	for (;;) {
		LegoS32 count;
		for (count = 0; count < 8; count++) {
			if (section->m_next[count] == 0) {
				break;
			}
		}
		if (count >= 2) {
			break;
		}
		p_steps++;
		if (section == p_to) {
			return p_steps;
		}
		section = p_supervisor->m_sections[section->m_next[0] - 1];
		if (section == p_from) {
			return 10000;
		}
	}
	if (p_steps > 10 || p_depth > 2) {
		return 10000;
	}
	LegoS32 results[8];
	LegoS32 link;
	for (link = 0; link < 8; link++) {
		LegoS32 index = (LegoS32) section->m_next[link] - 1;
		if (index < 0) {
			results[link] = 10000;
		}
		else {
			results[link] =
				CountAISectionSteps(p_supervisor, NULL, p_supervisor->m_sections[index], p_to, p_steps, p_depth + 1);
		}
	}
	LegoS32 best = 10000;
	LegoS32 scan;
	for (scan = 0; scan < 8; scan++) {
		if (results[scan] < best) {
			best = results[scan];
		}
	}
	return best;
}

// The route direction at (section, record): the mean of its direction and
// the next four points' (0.2 each), flipped in X and Z when driving
// backwards. Branches are resolved by heading (p_heading is a copy).
// STUB: LEGORACERS2 0x004b67f0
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
)
{
	AISection* section = *p_section;
	LegoS32 record = *p_record;
	Vector3 sum = section->m_records[record].m_direction;
	LegoS32 remaining;
	for (remaining = 4; remaining != 0; remaining--) {
		if (p_forward != FALSE) {
			if (record == 7) {
				ChooseNextAISection(p_supervisor, NULL, &section, p_position, &p_heading, TRUE, p_takeMarked, NULL);
				record = 0;
			}
			else {
				record++;
			}
		}
		else if (record == 0) {
			ChooseNextAISection(p_supervisor, NULL, &section, p_position, &p_heading, FALSE, p_takeMarked, NULL);
			record = 7;
		}
		else {
			record--;
		}
		const Vector3* direction = &section->m_records[record].m_direction;
		sum.m_x = direction->m_x + sum.m_x;
		sum.m_y = sum.m_y + direction->m_y;
		sum.m_z = direction->m_z + sum.m_z;
	}
	sum.m_x *= 0.2f;
	sum.m_y *= 0.2f;
	sum.m_z *= 0.2f;
	if (p_forward == FALSE) {
		sum.m_x = -sum.m_x;
		sum.m_z = -sum.m_z;
	}
	*p_direction = sum;
}

// The route point nearest to p_position across every section, starting from
// the given one. PS2 AISupervisor::FindWhereIAm.
// STUB: LEGORACERS2 0x004b6930
void __fastcall FindAIRoutePosition(
	AISupervisor* p_supervisor,
	void*,
	AISection** p_section,
	LegoS32* p_record,
	const Vector3* p_position
)
{
	AISection* bestSection = *p_section;
	LegoS32 bestRecord = *p_record;
	LegoFloat best = AIRouteDistanceSquared(p_position, &bestSection->m_records[bestRecord].m_position);
	LegoS32 index;
	for (index = 0; index < p_supervisor->m_sectionCount; index++) {
		AISection* section = p_supervisor->m_sections[index];
		LegoS32 point;
		for (point = 0; point < 8; point++) {
			LegoFloat distance = AIRouteDistanceSquared(p_position, &section->m_records[point].m_position);
			if (distance < best) {
				best = distance;
				bestRecord = point;
				bestSection = section;
			}
		}
	}
	*p_section = bestSection;
	*p_record = bestRecord;
}

// TRUE when (p_to, p_toRecord) is at or ahead of (p_from, p_fromRecord):
// always on a route of two sections or fewer; by record within one section;
// by a direct link; otherwise by the shallower of the forward and backward
// searches (both failing gives !p_unconnected).
// STUB: LEGORACERS2 0x004b6a60
LegoBool32 __fastcall IsAIRoutePositionAhead(
	AISupervisor* p_supervisor,
	void*,
	AISection* p_from,
	LegoS32 p_fromRecord,
	AISection* p_to,
	LegoS32 p_toRecord,
	LegoU32,
	LegoBool32 p_unconnected
)
{
	if (p_supervisor->m_sectionCount <= 2) {
		return TRUE;
	}
	if (p_from == p_to) {
		return p_toRecord >= p_fromRecord;
	}
	LegoU32 index = p_to->m_index;
	LegoS32 relation = -1;
	LegoS32 link;
	for (link = 0; link < 8; link++) {
		if (p_from->m_next[link] == index) {
			relation = 0;
		}
	}
	for (link = 0; link < 8; link++) {
		if (p_from->m_previous[link] == index) {
			relation = 1;
		}
	}
	if (relation != -1) {
		return relation == 0;
	}
	LegoS32 forward = FindAISectionDepthForward(p_supervisor, NULL, p_from, p_to, 0);
	LegoS32 backward = FindAISectionDepthBackward(p_supervisor, NULL, p_from, p_to, 0);
	if (forward == 9 && backward == forward) {
		return p_unconnected == FALSE;
	}
	return forward <= backward;
}

// Link depth (from p_depth) at which p_to follows p_from, 9 when not found
// within five links; -1 for a dead end.
// STUB: LEGORACERS2 0x004b6b30
LegoS32 __fastcall FindAISectionDepthForward(
	AISupervisor* p_supervisor,
	void*,
	AISection* p_from,
	AISection* p_to,
	LegoS32 p_depth
)
{
	LegoS32 result = -1;
	LegoS32 link;
	for (link = 0; link < 8; link++) {
		if (p_from->m_next[link] == p_to->m_index) {
			result = 0;
		}
	}
	if (result == 0) {
		return p_depth;
	}
	if (p_depth == 5) {
		return 9;
	}
	for (link = 0; link < 8; link++) {
		LegoU32 index = p_from->m_next[link];
		if (index != 0) {
			result = FindAISectionDepthForward(p_supervisor, NULL, p_supervisor->m_sections[index - 1], p_to, p_depth + 1);
			if (result != 9) {
				break;
			}
		}
	}
	return result;
}

// The same search through the preceding links.
// STUB: LEGORACERS2 0x004b6bc0
LegoS32 __fastcall FindAISectionDepthBackward(
	AISupervisor* p_supervisor,
	void*,
	AISection* p_from,
	AISection* p_to,
	LegoS32 p_depth
)
{
	LegoS32 result = -1;
	LegoS32 link;
	for (link = 0; link < 8; link++) {
		if (p_from->m_previous[link] == p_to->m_index) {
			result = 1;
		}
	}
	if (result == 1) {
		return p_depth;
	}
	if (p_depth == 5) {
		return 9;
	}
	for (link = 0; link < 8; link++) {
		LegoU32 index = p_from->m_previous[link];
		if (index != 0) {
			result = FindAISectionDepthBackward(p_supervisor, NULL, p_supervisor->m_sections[index - 1], p_to, p_depth + 1);
			if (result != 9) {
				break;
			}
		}
	}
	return result;
}

static const LegoChar* __fastcall GetAIFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// Retail 0x004b6c80 (inside the inventory entry at 0x004b6c60).
static GameObject* __fastcall ConstructAISupervisor(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	void* storage = AllocateHeapMemory(sizeof(AISupervisor));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) AISupervisor((AISupervisorTemplate*) p_template);
}

// Retail 0x004b6cb0: names a new supervisor after its layer (editor use).
static LegoU32 __fastcall NameAISupervisor(
	GameObjectFactoryEntry*,
	void*,
	LegoU32 p_template,
	LegoU32,
	LegoU32 p_mode,
	LegoU32
)
{
	if ((LegoS32) p_mode >= 2) {
		return 0;
	}
	GameObjectTemplate* source = (GameObjectTemplate*) p_template;
	sprintf(source->m_first.m_data, "AI Supervisor Layer %i", (source->m_flags >> 5) & 0xff);
	return 1;
}

// Retail table 0x00535e68.
static const GameObjectFactoryDispatch g_aiSupervisorFactoryDispatch = {
	&GetAIFactoryClassName,
	&ConstructAISupervisor,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GetFileStorageMode,
	&NameAISupervisor
};

// The saved record is always kept (flag 4) before the section is built.
// STUB: LEGORACERS2 0x004b6d20
static GameObject* __fastcall ConstructAISection(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	if ((p_template->m_flags & 4) != 4) {
		p_template->m_flags |= 4;
	}
	void* storage = AllocateHeapMemory(sizeof(AISection));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) AISection((AISectionTemplate*) p_template);
}

// Retail table 0x00535e78.
static const GameObjectFactoryDispatch g_aiSectionFactoryDispatch = {
	&GetAIFactoryClassName,
	&ConstructAISection,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

static inline PhysicalLifecycleState* GetAIObjectMobileBody(const AIObject* p_object)
{
	return (PhysicalLifecycleState*) ((LegoU8*) p_object->m_mobile + 0x58);
}

// Records up to 32 objects with a body within the AI object's range of its
// mobile (skipping its own body, bodies parented to it, objects without
// +0x48 and those whose flag byte at bit 13 is 1), then each one's cosine
// against the mobile's forward axis (Z column; (0, 0, 1) when it has no
// horizontal part).
// STUB: LEGORACERS2 0x004b6fa0
void __fastcall GatherAIObjectNeighbours(AIObject* p_object, void*)
{
	PhysicalLifecycleState* own = GetAIObjectMobileBody(p_object);
	Vector3 position = *own->GetTransformDispatch()->m_position(own, NULL);
	PhysicalLifecycleState* ownBody = (PhysicalLifecycleState*) p_object->m_mobile->m_lifecycle0x54;
	AIObjectNeighbour* neighbour = p_object->m_neighbours;
	AIObjectNeighbour* entry;
	for (entry = p_object->m_neighbours; entry != &p_object->m_neighbours[32]; entry++) {
		entry->m_distance = 0.0f;
		entry->m_alignment = 0.0f;
		entry->m_body = NULL;
	}
	p_object->m_neighbourCount = 0;

	GetGameManager();
	GameObject** objects = g_gameObjectsWithActiveComponents;
	LegoS32 remaining;
	for (remaining = g_gameObjectsWithActiveComponentsCount; remaining > 0; remaining--, objects++) {
		GameObject* other = *objects;
		PhysicalLifecycleState* body = (PhysicalLifecycleState*) other->m_lifecycle0x54;
		if (body == NULL || (LegoU8) (other->m_flags >> 13) == 1 || other->m_unk0x48 == NULL || body == ownBody) {
			continue;
		}
		if (body->GetTransformDispatch()->m_parent(body, NULL) == ownBody) {
			continue;
		}
		LegoFloat distance = AIRouteDistanceSquared(body->GetTransformDispatch()->m_position(body, NULL), &position);
		if (distance <= p_object->m_neighbourRangeSquared) {
			neighbour->m_body = body;
			neighbour->m_distance = (LegoFloat) sqrt(distance);
			neighbour++;
			p_object->m_neighbourCount++;
			if (p_object->m_neighbourCount >= 32) {
				break;
			}
		}
	}

	const Matrix3* rotation = own->GetTransformDispatch()->m_rotation(own, NULL);
	Vector3 forward;
	forward.m_x = rotation->m_values[0][2];
	forward.m_y = rotation->m_values[1][2];
	forward.m_z = rotation->m_values[2][2];
	if (forward.m_x == 0.0f && forward.m_z == 0.0f) {
		forward.m_x = 0.0f;
		forward.m_y = 0.0f;
		forward.m_z = 1.0f;
	}
	else {
		forward.Normalize();
	}
	neighbour = p_object->m_neighbours;
	LegoS32 count;
	for (count = p_object->m_neighbourCount; count > 0; count--, neighbour++) {
		const Vector3* other = neighbour->m_body->GetTransformDispatch()->m_position(neighbour->m_body, NULL);
		LegoFloat x = other->m_x - position.m_x;
		LegoFloat y = other->m_y - position.m_y;
		LegoFloat z = other->m_z - position.m_z;
		if (x == 0.0f && z == 0.0f) {
			neighbour->m_alignment = 0.0f;
			continue;
		}
		LegoFloat cosine = (y * forward.m_y + z * forward.m_z + x * forward.m_x) / (LegoFloat) sqrt(z * z + y * y + x * x);
		if (cosine > 1.0f) {
			cosine = 1.0f;
		}
		else if (cosine < -1.0f) {
			cosine = -1.0f;
		}
		neighbour->m_alignment = cosine;
	}
}

// How far p_point lies off the mobile's line of travel, as a fraction of the
// mean of the two radii (the mobile's +0x50 and p_radius): 0 on the line,
// 255 when the point is behind, level with it, or the mobile moves slower
// than 1 unit.
// STUB: LEGORACERS2 0x004b7250
LegoFloat __fastcall GetAIObjectPathOffset(AIObject* p_object, void*, const Vector3* p_point, LegoFloat p_radius)
{
	GameObject* mobile = p_object->m_mobile;
	LegoFloat radius = mobile->m_unk0x50 * 0.5f + p_radius * 0.5f;
	Vector3 offset = *p_point;
	PhysicalLifecycleState* body = GetAIObjectMobileBody(p_object);
	const Vector3* position = body->GetTransformDispatch()->m_position(body, NULL);
	offset.m_x -= position->m_x;
	offset.m_y -= position->m_y;
	offset.m_z -= position->m_z;
	if (offset.m_x == 0.0f && offset.m_z == 0.0f) {
		return 255.0f;
	}
	Vector3 velocity = body->m_linearVelocity;
	if (velocity.m_x == 0.0f && velocity.m_z == 0.0f) {
		return 255.0f;
	}
	if (velocity.Normalize() < 1.0f) {
		return 255.0f;
	}
	LegoFloat along = velocity.m_y * offset.m_y + velocity.m_z * offset.m_z + velocity.m_x * offset.m_x;
	LegoFloat length = offset.Normalize();
	if (along < 0.0f) {
		return 255.0f;
	}
	LegoFloat across = length * length - along * along;
	if (across < 0.01f) {
		return 0.0f / radius;
	}
	return (LegoFloat) sqrt(across) / radius;
}

// Which 90-degree quadrant around p_forward p_direction falls in, using
// p_forward turned 45 degrees each way about p_axis: 0 ahead, 1 and 3 the
// sides, 2 behind, 4 on a boundary. The AI object itself is not used.
// STUB: LEGORACERS2 0x004b73d0
LegoS32 __fastcall ClassifyAIObjectDirection(
	AIObject*,
	void*,
	const Vector3* p_forward,
	const Vector3* p_direction,
	const Vector3* p_axis
)
{
	LegoFloat angle = 3.14159274f * 0.00555555569f * 45.0f;
	Vector3 forward = *p_forward;
	forward.Normalize();
	Vector3 turned = forward;
	Vector3 opposite = forward;
	RotateVectorAboutAxis(&turned, p_axis, angle, FALSE);
	RotateVectorAboutAxis(&opposite, p_axis, -angle, FALSE);
	LegoFloat first =
		turned.m_y * p_direction->m_y + turned.m_z * p_direction->m_z + turned.m_x * p_direction->m_x;
	LegoFloat second =
		opposite.m_y * p_direction->m_y + opposite.m_z * p_direction->m_z + opposite.m_x * p_direction->m_x;
	if (second > 0.0f) {
		if (first > 0.0f) {
			return 0;
		}
		if (first < 0.0f) {
			return 1;
		}
	}
	if (second < 0.0f) {
		if (first < 0.0f) {
			return 2;
		}
		if (first > 0.0f) {
			return 3;
		}
	}
	return 4;
}

struct AISupervisorFactoryRegistration : GameObjectFactoryEntry {
	AISupervisorFactoryRegistration() : GameObjectFactoryEntry("cAISupervisor") { m_vtable = &g_aiSupervisorFactoryDispatch; }
};

struct AISectionFactoryRegistration : GameObjectFactoryEntry {
	AISectionFactoryRegistration() : GameObjectFactoryEntry("cAISection") { m_vtable = &g_aiSectionFactoryDispatch; }
};

// Registered by the static initializer at 0x004b6c60.
// GLOBAL: LEGORACERS2 0x00679c28
static AISupervisorFactoryRegistration g_aiSupervisorFactoryRegistration;

// Registered by the static initializer at 0x004b6d00.
// GLOBAL: LEGORACERS2 0x00679c08
static AISectionFactoryRegistration g_aiSectionFactoryRegistration;
