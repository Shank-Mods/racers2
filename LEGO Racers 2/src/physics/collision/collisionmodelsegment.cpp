#include "memory/memoryheap.h"
#include "physics/collision/collisiongeometry.h"
#include "physics/collision/collisionresource.h"

#include <math.h>
#include <string.h>

struct CollisionTriangleTree {
	const LegoU16* m_words;
	LegoU32 m_unk0x04;
	const CollisionTriangleRecord* m_records;
	undefined m_unk0x0c[0x18 - 0x0c];
	Vector3 m_center;
	Vector3 m_halfExtent;
	Vector3 m_childOffsets[8];
	LegoS32 m_childCount;
	LegoU32 m_splitAxes;
};
DECOMP_STATIC_ASSERT(offsetof(CollisionTriangleTree, m_childOffsets) == 0x30);
DECOMP_SIZE_ASSERT(CollisionTriangleTree, 0x98);

struct CollisionTriangleCandidates : CollisionTriangleIndexList {
	CollisionTriangleCandidates();
	LegoBool32 Insert(LegoU32, CollisionTriangleIndexNode**);
	void AppendRange(const LegoU16*, LegoS32, CollisionTriangleIndexNode**);
	void AddRange(const LegoU16*, LegoU32);
	LegoS32 m_count;
	LegoS32 m_capacity;
	LegoBool32 m_rejectDuplicates;
};
DECOMP_SIZE_ASSERT(CollisionTriangleCandidates, 0x18);

// GLOBAL: LEGORACERS2 0x006fdfd8
static CollisionTriangleCandidates g_collisionTriangleCandidates;
// GLOBAL: LEGORACERS2 0x006fdff4
static LegoU8 g_collisionTriangleCandidatesReleased;

struct CollisionTreeQueueEntry {
	LegoU16 m_wordIndex;
	LegoU16 m_scale;
	Vector3 m_center;
};
DECOMP_SIZE_ASSERT(CollisionTreeQueueEntry, 0x10);

struct CollisionTreeQueue {
	CollisionTreeQueueEntry m_entries[256];
	CollisionTreeQueueEntry* m_read;
	CollisionTreeQueueEntry* m_write;
	LegoU32 m_readCount;
	LegoU32 m_writeCount;
	LegoU32 m_unk0x1010;
	void Reset(LegoFloat p_x, LegoFloat p_y, LegoFloat p_z); // 0x0050a280
	void AdvanceRead();                                     // 0x0050a2e0
	void AdvanceWrite();
};
DECOMP_SIZE_ASSERT(CollisionTreeQueue, 0x1014);
// GLOBAL: LEGORACERS2 0x006fe000
static CollisionTreeQueue g_collisionTreeQueue;
// The box queries have a queue each for trees split on one, two and three
// axes. Retail 0x00701580, 0x00700560 and 0x006ff540.
static CollisionTreeQueue g_collisionLineQueue;
static CollisionTreeQueue g_collisionAreaQueue;
static CollisionTreeQueue g_collisionVolumeQueue;

LegoBool32 __fastcall CollectCompoundBoxTriangles(
	CollisionCompoundTriangles* p_tree,
	void*,
	const Vector3* p_minimum,
	const Vector3* p_maximum
);
void __cdecl AddLeafTriangles(const LegoU16* p_leaf, CollisionTriangleCandidates* p_candidates);
LegoBool32 __fastcall CollectCompoundAreaTriangles(
	CollisionCompoundTriangles* p_tree,
	void*,
	LegoFloat p_minimumA,
	LegoFloat p_minimumB,
	LegoFloat p_maximumA,
	LegoFloat p_maximumB,
	LegoFloat p_startA,
	LegoFloat p_startB
);
LegoBool32 __fastcall CollectCompoundVolumeTriangles(
	CollisionCompoundTriangles* p_tree,
	void*,
	LegoFloat p_minimumX,
	LegoFloat p_minimumY,
	LegoFloat p_minimumZ,
	LegoFloat p_maximumX,
	LegoFloat p_maximumY,
	LegoFloat p_maximumZ
);
LegoU32 __fastcall GetCompoundVolumeSides(
	CollisionCompoundTriangles* p_tree,
	void*,
	const Vector3* p_center,
	LegoFloat p_minimumX,
	LegoFloat p_maximumX,
	LegoFloat p_minimumY,
	LegoFloat p_maximumY,
	LegoFloat p_minimumZ,
	LegoFloat p_maximumZ
);
void __fastcall SplitCompoundLine(
	CollisionCompoundTriangles* p_tree,
	void*,
	LegoFloat p_minimum,
	LegoFloat p_maximum,
	const CollisionTreeQueueEntry* p_entry,
	CollisionTreeQueue* p_queue
);
LegoBool32 __cdecl AddTriangleFaceContact(
	const CollisionTriangleRecord* p_triangle,
	const Vector3* p_normal,
	LegoFloat p_radius,
	const CollisionSphereRecord* p_sphere,
	LegoFloat p_distance,
	CollisionSphereContactSet* p_contacts
);
LegoBool32 __cdecl AddTriangleEdgeContact(
	const CollisionTriangleRecord* p_triangle,
	const CollisionSphereRecord* p_sphere,
	const Vector3* p_first,
	const Vector3* p_second,
	const Vector3* p_offset,
	const Vector3* p_base,
	LegoFloat p_fraction,
	CollisionSphereContactSet* p_contacts
);

// A mesh contact's flags: bit 1 marks it as made against a triangle, and
// bits 2 and up hold that triangle's index in the array last walked.
static LegoU16 GetTriangleContactFlags(LegoU16 p_flags, const CollisionTriangleRecord* p_triangle)
{
	p_flags |= 2;
	return (LegoU16) (((p_triangle - g_collisionTriangleArrayBase) << 2) | (p_flags & 3));
}

LegoBool32 __fastcall IntersectCollisionGeometrySegment(
	CollisionGeometryView* p_geometry,
	void*,
	const Vector3* p_start,
	const Vector3* p_delta,
	CollisionQueryResult* p_result
);
LegoBool32 __fastcall IntersectTerrainCollisionSegment(
	void*,
	void*,
	const Vector3*,
	const Vector3*,
	CollisionQueryResult*
);
static LegoBool32 __fastcall IntersectCollisionTreeSegment(
	CollisionTriangleTree*,
	void*,
	const Vector3*,
	const Vector3*,
	CollisionQueryResult*
);

// STUB: LEGORACERS2 0x004fa210
LegoBool32 __fastcall IntersectCollisionGeometrySegment(
	CollisionGeometryView* p_geometry,
	void*,
	const Vector3* p_start,
	const Vector3* p_delta,
	CollisionQueryResult* p_result
)
{
	LegoBool32 hit = FALSE;
	for (LegoS32 i = 0; i < p_geometry->m_sphereCount; ++i) {
		const CollisionSphereRecord* sphere = (const CollisionSphereRecord*) p_geometry->m_sphereRecords + i;
		if (IntersectRayWithCollisionSphere(sphere, NULL, p_start, p_delta, p_result)) {
			hit = TRUE;
		}
	}
	if (p_geometry->m_unk0x00 != 0) {
		if (IntersectCollisionTreeSegment(
				(CollisionTriangleTree*) p_geometry->m_unk0x00,
				NULL,
				p_start,
				p_delta,
				p_result
			)) {
			return TRUE;
		}
	}
	else if (p_geometry->m_unk0x04 != NULL) {
		if (IntersectTerrainCollisionSegment(p_geometry->m_unk0x04, NULL, p_start, p_delta, p_result)) {
			return TRUE;
		}
	}
	return hit;
}

static void ReleaseTriangleCandidates();

// STUB: LEGORACERS2 0x00508da0
CollisionTriangleCandidates::CollisionTriangleCandidates()
{
	m_capacity = 500;
	m_nodes = (CollisionTriangleIndexNode*) GetMemoryHeap()->Allocate(m_capacity * 4, "New list of UINT16s.");
	m_end = m_nodes + 0xffff;
	m_rejectDuplicates = TRUE;
	m_count = 0;
	m_firstNodeIndex = 0xffff;
}

// STUB: LEGORACERS2 0x00508e10
static void ReleaseTriangleCandidates()
{
	if (!(g_collisionTriangleCandidatesReleased & 1)) {
		g_collisionTriangleCandidatesReleased |= 1;
		if (g_collisionTriangleCandidates.m_nodes != NULL) {
			GetMemoryHeap()->Free((void*) g_collisionTriangleCandidates.m_nodes);
		}
	}
}

// The original registers 508e10 through its CRT initializer at 508d90/508e00.
struct TriangleCandidatesExitRegistration {
	TriangleCandidatesExitRegistration();
};
#include <stdlib.h>
TriangleCandidatesExitRegistration::TriangleCandidatesExitRegistration()
{
	atexit(ReleaseTriangleCandidates);
}
static TriangleCandidatesExitRegistration g_triangleCandidatesExitRegistration;

// Collects the tree's triangles near the sphere, then the contacts with
// them.
// STUB: LEGORACERS2 0x00509c40
LegoBool32 __fastcall CollectCompoundSphereContacts(
	CollisionCompoundTriangles* p_tree,
	void*,
	const CollisionSphereRecord* p_sphere,
	CollisionSphereContactSet* p_contacts
)
{
	Vector3 maximum = p_sphere->m_center;
	Vector3 minimum = p_sphere->m_center;
	minimum.m_x -= p_sphere->m_radius;
	minimum.m_y -= p_sphere->m_radius;
	minimum.m_z -= p_sphere->m_radius;
	maximum.m_x += p_sphere->m_radius;
	maximum.m_y += p_sphere->m_radius;
	maximum.m_z += p_sphere->m_radius;
	if (CollectCompoundBoxTriangles(p_tree, NULL, &minimum, &maximum) == FALSE) {
		return FALSE;
	}
	return CollectIndexedTriangleSphereContacts(
		(const CollisionTriangleRecordBase*) &p_tree->m_mesh.m_triangles,
		NULL,
		p_sphere,
		&g_collisionTriangleCandidates,
		p_contacts
	);
}

// Walks a tree split on one axis: p_start is the first split position,
// p_minimum..p_maximum the box along that axis. p_leafRange chooses how the
// leaves are added (the two retail cases differ).
static void QueryCompoundLine(
	CollisionCompoundTriangles* p_tree,
	LegoFloat p_start,
	LegoFloat p_minimum,
	LegoFloat p_maximum,
	LegoBool32 p_leafRange
)
{
	CollisionTriangleCandidates& candidates = g_collisionTriangleCandidates;
	CollisionTreeQueue& queue = g_collisionLineQueue;
	queue.Reset(p_start, 0.0f, 0.0f);
	while (queue.m_readCount != queue.m_writeCount) {
		const CollisionTreeQueueEntry* entry = queue.m_read;
		const LegoU16* words = p_tree->m_indices + entry->m_wordIndex;
		if (words[0] == 0) {
			if (p_leafRange) {
				candidates.AddRange(words + 2, words[1]);
			}
			else {
				AddLeafTriangles(words + 1, &candidates);
			}
		}
		else {
			if ((LegoS32) (queue.m_writeCount - queue.m_readCount + 8) > 0x100) {
				return;
			}
			SplitCompoundLine(p_tree, NULL, p_minimum, p_maximum, entry, &queue);
		}
		queue.AdvanceRead();
	}
}

// Fills the triangle candidates with the tree's leaves that the box
// p_minimum..p_maximum reaches. False when the box misses the tree.
// STUB: LEGORACERS2 0x00509d00
LegoBool32 __fastcall CollectCompoundBoxTriangles(
	CollisionCompoundTriangles* p_tree,
	void*,
	const Vector3* p_minimum,
	const Vector3* p_maximum
)
{
	CollisionTriangleCandidates& candidates = g_collisionTriangleCandidates;
	candidates.m_count = 0;
	candidates.m_firstNodeIndex = 0xffff;
	if (p_minimum->m_x > p_tree->m_maximum.m_x || p_tree->m_minimum.m_x > p_maximum->m_x ||
		p_minimum->m_y > p_tree->m_maximum.m_y || p_tree->m_minimum.m_y > p_maximum->m_y ||
		p_minimum->m_z > p_tree->m_maximum.m_z || p_tree->m_minimum.m_z > p_maximum->m_z) {
		return FALSE;
	}
	const LegoU16* words = p_tree->m_indices;
	switch (p_tree->m_axisMask) {
	case 1:
		// Split on z alone. Retail starts from the centre's y.
		if (words[0] == 0) {
			AddLeafTriangles(words + 1, &candidates);
			return TRUE;
		}
		QueryCompoundLine(p_tree, p_tree->m_center.m_y, p_minimum->m_z, p_maximum->m_z, FALSE);
		return TRUE;
	case 2:
		if (words[0] == 0) {
			candidates.AddRange(words + 2, words[1]);
			return TRUE;
		}
		QueryCompoundLine(p_tree, p_tree->m_center.m_y, p_minimum->m_y, p_maximum->m_y, FALSE);
		return TRUE;
	case 3:
		return CollectCompoundAreaTriangles(
				   p_tree,
				   NULL,
				   p_minimum->m_y,
				   p_minimum->m_z,
				   p_maximum->m_y,
				   p_maximum->m_z,
				   p_tree->m_center.m_y,
				   p_tree->m_center.m_z
			   ) != FALSE;
	case 4:
		if (words[0] == 0) {
			candidates.AddRange(words + 2, words[1]);
			return TRUE;
		}
		QueryCompoundLine(p_tree, p_tree->m_center.m_x, p_minimum->m_x, p_maximum->m_x, TRUE);
		return TRUE;
	case 5:
		return CollectCompoundAreaTriangles(
				   p_tree,
				   NULL,
				   p_minimum->m_x,
				   p_minimum->m_z,
				   p_maximum->m_x,
				   p_maximum->m_z,
				   p_tree->m_center.m_x,
				   p_tree->m_center.m_z
			   ) != FALSE;
	case 6:
		return CollectCompoundAreaTriangles(
				   p_tree,
				   NULL,
				   p_minimum->m_x,
				   p_minimum->m_y,
				   p_maximum->m_x,
				   p_maximum->m_y,
				   p_tree->m_center.m_x,
				   p_tree->m_center.m_y
			   ) != FALSE;
	case 7:
		return CollectCompoundVolumeTriangles(
				   p_tree,
				   NULL,
				   p_minimum->m_x,
				   p_minimum->m_y,
				   p_minimum->m_z,
				   p_maximum->m_x,
				   p_maximum->m_y,
				   p_maximum->m_z
			   ) != FALSE;
	}
	return FALSE;
}

// STUB: LEGORACERS2 0x0050a110
void CollisionTriangleCandidates::AddRange(const LegoU16* p_indices, LegoU32 p_count)
{
	LegoS32 count = (LegoS32) p_count;
	if (m_count + count > m_capacity) {
		count = m_capacity - m_count;
	}
	if (count <= 0) {
		return;
	}
	CollisionTriangleIndexNode* previous = (CollisionTriangleIndexNode*) this;
	if (m_count == 0) {
		AppendRange(p_indices, count, &previous);
	}
	else {
		for (; count > 0; --count, ++p_indices) {
			Insert(*p_indices, &previous);
		}
	}
}

// Empties the queue and adds the root entry at (p_x, p_y, p_z).
// STUB: LEGORACERS2 0x0050a280
void CollisionTreeQueue::Reset(LegoFloat p_x, LegoFloat p_y, LegoFloat p_z)
{
	m_writeCount = 0;
	m_readCount = 0;
	m_unk0x1010 = 0;
	m_read = m_entries;
	m_entries[0].m_wordIndex = 0;
	m_entries[0].m_center.m_x = p_x;
	m_entries[0].m_center.m_y = p_y;
	m_entries[0].m_center.m_z = p_z;
	m_entries[0].m_scale = 1;
	AdvanceWrite();
}

// STUB: LEGORACERS2 0x0050a2e0
void CollisionTreeQueue::AdvanceRead()
{
	++m_readCount;
	m_read = &m_entries[m_readCount & 0xff];
}

// Adds a leaf's triangles (p_leaf[0] of them, then their indices) to the
// sorted candidate list: CollisionTriangleCandidates::AddRange written out,
// except that an index past every listed one is compared with the last
// index seen rather than with itself.
// STUB: LEGORACERS2 0x0050a300
void __cdecl AddLeafTriangles(const LegoU16* p_leaf, CollisionTriangleCandidates* p_candidates)
{
	LegoS32 count = p_leaf[0];
	const LegoU16* index = p_leaf + 1;
	if (p_candidates->m_count + count > p_candidates->m_capacity) {
		count = p_candidates->m_capacity - p_candidates->m_count;
		if (count <= 0) {
			return;
		}
	}
	if (count == 0) {
		return;
	}
	CollisionTriangleIndexNode* previous = (CollisionTriangleIndexNode*) p_candidates;
	if (p_candidates->m_count == 0) {
		p_candidates->AppendRange(index, count, &previous);
		return;
	}
	CollisionTriangleIndexNode* nodes = (CollisionTriangleIndexNode*) p_candidates->m_nodes;
	// Retail starts from a stale register (the list's address), never a
	// triangle index.
	LegoS32 found = -1;
	for (; count > 0; --count, ++index) {
		LegoS32 value = *index;
		if (p_candidates->m_count == 0) {
			if (p_candidates->m_capacity <= 0) {
				continue;
			}
			LegoU16 head = p_candidates->m_firstNodeIndex;
			p_candidates->m_firstNodeIndex = (LegoU16) p_candidates->m_count;
			nodes[0].m_nextIndex = head;
		}
		else {
			const CollisionTriangleIndexNode* next = nodes + previous->m_nextIndex;
			while (next != p_candidates->m_end) {
				found = next->m_triangleIndex;
				if (found >= value) {
					break;
				}
				previous = nodes + previous->m_nextIndex;
				next = nodes + next->m_nextIndex;
			}
			if (found == value && p_candidates->m_rejectDuplicates) {
				continue;
			}
			if (p_candidates->m_count >= p_candidates->m_capacity) {
				continue;
			}
			LegoU16 link = previous->m_nextIndex;
			previous->m_nextIndex = (LegoU16) p_candidates->m_count;
			nodes[p_candidates->m_count].m_nextIndex = link;
		}
		nodes[p_candidates->m_count].m_triangleIndex = (LegoU16) value;
		p_candidates->m_count++;
	}
}

// Walks a tree split on two axes (A and B): the box is p_minimumA..
// p_maximumA by p_minimumB..p_maximumB, the root split at p_startA, p_startB.
// Each node has up to four children, bit 0 the low A side and bit 1 the low
// B side clear. Always true.
// STUB: LEGORACERS2 0x0050a470
LegoBool32 __fastcall CollectCompoundAreaTriangles(
	CollisionCompoundTriangles* p_tree,
	void*,
	LegoFloat p_minimumA,
	LegoFloat p_minimumB,
	LegoFloat p_maximumA,
	LegoFloat p_maximumB,
	LegoFloat p_startA,
	LegoFloat p_startB
)
{
	CollisionTriangleCandidates& candidates = g_collisionTriangleCandidates;
	if (p_tree->m_indices[0] == 0) {
		candidates.AddRange(p_tree->m_indices + 2, p_tree->m_indices[1]);
		return TRUE;
	}
	CollisionTreeQueue& queue = g_collisionAreaQueue;
	queue.Reset(p_startA, p_startB, 0.0f);
	while (queue.m_readCount != queue.m_writeCount) {
		const CollisionTreeQueueEntry* entry = queue.m_read;
		const LegoU16* words = p_tree->m_indices + entry->m_wordIndex;
		LegoU32 children = words[0];
		if (children == 0) {
			candidates.AddRange(words + 2, words[1]);
		}
		else {
			if ((LegoS32) (queue.m_writeCount - queue.m_readCount + 8) > 0x100) {
				return TRUE;
			}
			LegoU32 sides = 0x1f;
			if (entry->m_center.m_x < p_minimumA) {
				sides = 0x1a;
			}
			else if (entry->m_center.m_x > p_maximumA) {
				sides = 0x15;
			}
			if (entry->m_center.m_y < p_minimumB) {
				sides &= 0x1c;
			}
			else if (entry->m_center.m_y > p_maximumB) {
				sides &= 0x13;
			}
			LegoU32 selected = sides & children;
			if (selected != 0) {
				LegoU16 scale = (LegoU16) (entry->m_scale << 1);
				LegoFloat inverse = 1.0f / (LegoFloat) (LegoS32) scale;
				const LegoU16* offset = words + 1;
				LegoU32 bit = 1;
				for (LegoS32 child = 0; child < 4; child++, bit <<= 1) {
					if ((children & bit) == 0) {
						continue;
					}
					if ((selected & bit) != 0) {
						CollisionTreeQueueEntry* output = queue.m_write;
						output->m_center.m_x = inverse * p_tree->m_projectionCorners[child][0] + entry->m_center.m_x;
						output->m_center.m_y = inverse * p_tree->m_projectionCorners[child][1] + entry->m_center.m_y;
						output->m_scale = scale;
						output->m_wordIndex = (LegoU16) (*offset + entry->m_wordIndex);
						queue.AdvanceWrite();
					}
					offset++;
				}
			}
		}
		queue.AdvanceRead();
	}
	return TRUE;
}

// STUB: LEGORACERS2 0x0050a710
LegoBool32 CollisionTriangleCandidates::Insert(LegoU32 p_index, CollisionTriangleIndexNode** p_previous)
{
	CollisionTriangleIndexNode* nodes = (CollisionTriangleIndexNode*) m_nodes;
	if (m_count == 0) {
		if (m_capacity <= 0) {
			return FALSE;
		}
		nodes[0].m_nextIndex = m_firstNodeIndex;
		m_firstNodeIndex = (LegoU16) m_count;
	}
	else {
		CollisionTriangleIndexNode* next = nodes + (*p_previous)->m_nextIndex;
		LegoU32 value = p_index;
		while (next != m_end) {
			value = next->m_triangleIndex;
			if ((LegoS32) p_index <= (LegoS32) value) {
				break;
			}
			*p_previous = next;
			next = nodes + next->m_nextIndex;
		}
		if (value == p_index && m_rejectDuplicates) {
			return FALSE;
		}
		if (m_count >= m_capacity) {
			return FALSE;
		}
		nodes[m_count].m_nextIndex = (*p_previous)->m_nextIndex;
		(*p_previous)->m_nextIndex = (LegoU16) m_count;
	}
	nodes[m_count].m_triangleIndex = (LegoU16) p_index;
	++m_count;
	return TRUE;
}

// STUB: LEGORACERS2 0x0050a810
void CollisionTriangleCandidates::AppendRange(
	const LegoU16* p_indices,
	LegoS32 p_count,
	CollisionTriangleIndexNode** p_previous
)
{
	LegoU16 next = (*p_previous)->m_nextIndex;
	(*p_previous)->m_nextIndex = (LegoU16) m_count;
	CollisionTriangleIndexNode* nodes = (CollisionTriangleIndexNode*) m_nodes;
	*p_previous = nodes + m_count;
	for (; p_count > 1; --p_count, ++p_indices) {
		++m_count;
		(*p_previous)->m_triangleIndex = *p_indices;
		(*p_previous)->m_nextIndex = (LegoU16) m_count;
		++*p_previous;
	}
	(*p_previous)->m_triangleIndex = *p_indices;
	(*p_previous)->m_nextIndex = next;
	++m_count;
}

// FUNCTION: LEGORACERS2 0x0050a890
void CollisionTreeQueue::AdvanceWrite()
{
	++m_writeCount;
	m_write = &m_entries[m_writeCount & 0xff];
}

static void __fastcall CollectCollisionSegmentTriangles(
	CollisionTriangleTree*,
	void*,
	const Vector3*,
	const Vector3*,
	CollisionQueryResult*
);

// Walks a tree split on all three axes from its centre, keeping the
// children the box reaches. Always true.
// STUB: LEGORACERS2 0x0050a8b0
LegoBool32 __fastcall CollectCompoundVolumeTriangles(
	CollisionCompoundTriangles* p_tree,
	void*,
	LegoFloat p_minimumX,
	LegoFloat p_minimumY,
	LegoFloat p_minimumZ,
	LegoFloat p_maximumX,
	LegoFloat p_maximumY,
	LegoFloat p_maximumZ
)
{
	CollisionTriangleCandidates& candidates = g_collisionTriangleCandidates;
	if (p_tree->m_indices[0] == 0) {
		candidates.AddRange(p_tree->m_indices + 2, p_tree->m_indices[1]);
		return TRUE;
	}
	CollisionTreeQueue& queue = g_collisionVolumeQueue;
	queue.Reset(p_tree->m_center.m_x, p_tree->m_center.m_y, p_tree->m_center.m_z);
	while (queue.m_readCount != queue.m_writeCount) {
		const CollisionTreeQueueEntry* entry = queue.m_read;
		const LegoU16* words = p_tree->m_indices + entry->m_wordIndex;
		if (words[0] == 0) {
			candidates.AddRange(words + 2, words[1]);
		}
		else {
			if ((LegoS32) (queue.m_writeCount - queue.m_readCount + 8) > 0x100) {
				return TRUE;
			}
			LegoU32 sides = GetCompoundVolumeSides(
				p_tree,
				NULL,
				&entry->m_center,
				p_minimumX,
				p_maximumX,
				p_minimumY,
				p_maximumY,
				p_minimumZ,
				p_maximumZ
			);
			LegoU32 children = words[0];
			LegoU32 selected = children & sides;
			if (selected != 0) {
				const LegoU16* offset = words + 1;
				LegoU16 scale = (LegoU16) (entry->m_scale << 1);
				LegoFloat inverse = 1.0f / (LegoFloat) (LegoS32) scale;
				LegoU32 bit = 1;
				for (LegoS32 child = 0; child < 8; child++, bit <<= 1) {
					if ((children & bit) == 0) {
						continue;
					}
					if ((selected & bit) != 0) {
						CollisionTreeQueueEntry* output = queue.m_write;
						output->m_center.m_x = inverse * p_tree->m_cornerOffsets[child].m_x + entry->m_center.m_x;
						output->m_center.m_y = inverse * p_tree->m_cornerOffsets[child].m_y + entry->m_center.m_y;
						output->m_center.m_z = inverse * p_tree->m_cornerOffsets[child].m_z + entry->m_center.m_z;
						output->m_scale = scale;
						output->m_wordIndex = (LegoU16) (entry->m_wordIndex + *offset);
						queue.AdvanceWrite();
					}
					offset++;
				}
			}
		}
		queue.AdvanceRead();
	}
	return TRUE;
}

// Which of a node's eight children (bit 0 the high x side, bit 1 high y,
// bit 2 high z) the box can reach from a split at p_center.
// STUB: LEGORACERS2 0x0050ab60
LegoU32 __fastcall GetCompoundVolumeSides(
	CollisionCompoundTriangles*,
	void*,
	const Vector3* p_center,
	LegoFloat p_minimumX,
	LegoFloat p_maximumX,
	LegoFloat p_minimumY,
	LegoFloat p_maximumY,
	LegoFloat p_minimumZ,
	LegoFloat p_maximumZ
)
{
	LegoU32 sides = 0x1ff;
	if (p_center->m_x < p_minimumX) {
		sides = 0x1aa;
	}
	else if (p_center->m_x > p_maximumX) {
		sides = 0x155;
	}
	if (p_center->m_y < p_minimumY) {
		sides &= 0x1cc;
	}
	else if (p_center->m_y > p_maximumY) {
		sides &= 0x133;
	}
	if (p_center->m_z < p_minimumZ) {
		return sides & 0x1f0;
	}
	if (p_center->m_z > p_maximumZ) {
		sides &= 0x10f;
	}
	return sides;
}

// Queues the children of a one-axis node that the range p_minimum..
// p_maximum reaches (bit 0 the low side).
// STUB: LEGORACERS2 0x0050abf0
void __fastcall SplitCompoundLine(
	CollisionCompoundTriangles* p_tree,
	void*,
	LegoFloat p_minimum,
	LegoFloat p_maximum,
	const CollisionTreeQueueEntry* p_entry,
	CollisionTreeQueue* p_queue
)
{
	LegoU32 sides = 7;
	if (p_entry->m_center.m_x < p_minimum) {
		sides = 6;
	}
	else if (p_entry->m_center.m_x > p_maximum) {
		sides = 5;
	}
	const LegoU16* words = p_tree->m_indices + p_entry->m_wordIndex;
	LegoU32 children = words[0];
	LegoU32 selected = sides & children;
	if (selected == 0) {
		return;
	}
	const LegoU16* offset = words + 1;
	LegoU16 scale = (LegoU16) (p_entry->m_scale << 1);
	LegoFloat inverse = 1.0f / (LegoFloat) (LegoS32) scale;
	LegoU32 bit = 1;
	for (LegoS32 child = 0; child < 2; child++, bit <<= 1) {
		if ((children & bit) == 0) {
			continue;
		}
		if ((selected & bit) != 0) {
			CollisionTreeQueueEntry* output = p_queue->m_write;
			output->m_center.m_x = inverse * p_tree->m_lineOffsets[child] + p_entry->m_center.m_x;
			output->m_scale = scale;
			output->m_wordIndex = (LegoU16) (p_entry->m_wordIndex + *offset);
			p_queue->AdvanceWrite();
		}
		offset++;
	}
}

// STUB: LEGORACERS2 0x0050ad20
static LegoBool32 __fastcall IntersectCollisionTreeSegment(
	CollisionTriangleTree* p_tree,
	void*,
	const Vector3* p_start,
	const Vector3* p_delta,
	CollisionQueryResult* p_result
)
{
	CollectCollisionSegmentTriangles(p_tree, NULL, p_start, p_delta, p_result);
	return TestIndexedCollisionTriangles(
		(const CollisionTriangleRecordBase*) &p_tree->m_records,
		NULL,
		p_start,
		p_delta,
		p_result,
		&g_collisionTriangleCandidates
	);
}

// STUB: LEGORACERS2 0x0050ad60
static LegoBool32 __cdecl IntersectSegmentBounds(
	const Vector3* p_start,
	const Vector3* p_delta,
	const LegoFloat* p_distance,
	const Vector3* p_center,
	const Vector3* p_halfExtent
)
{
	LegoFloat enter = 0.0f;
	LegoFloat exit = *p_distance;
	const LegoFloat* start = &p_start->m_x;
	const LegoFloat* delta = &p_delta->m_x;
	const LegoFloat* center = &p_center->m_x;
	const LegoFloat* halfExtent = &p_halfExtent->m_x;
	for (LegoS32 axis = 0; axis < 3; ++axis) {
		if ((LegoFloat) fabs(delta[axis]) >= 0.00001f) {
			LegoFloat first = ((center[axis] - halfExtent[axis]) - start[axis]) / delta[axis];
			LegoFloat second = ((center[axis] + halfExtent[axis]) - start[axis]) / delta[axis];
			if (second < first) {
				LegoFloat temporary = first;
				first = second;
				second = temporary;
			}
			if (exit < first || second < enter) {
				return FALSE;
			}
			if (enter < first) {
				enter = first;
			}
			if (second < exit) {
				exit = second;
			}
		}
		else if (start[axis] <= center[axis] - halfExtent[axis] || center[axis] + halfExtent[axis] <= start[axis]) {
			return FALSE;
		}
	}
	return !(exit < enter);
}

static void __fastcall GetCollisionChildHalfExtent(CollisionTriangleTree*, void*, LegoFloat, Vector3*);

// STUB: LEGORACERS2 0x0050b090
static void __fastcall CollectCollisionSegmentTriangles(
	CollisionTriangleTree* p_tree,
	void*,
	const Vector3* p_start,
	const Vector3* p_delta,
	CollisionQueryResult* p_result
)
{
	CollisionTriangleCandidates& candidates = g_collisionTriangleCandidates;
	candidates.m_count = 0;
	candidates.m_firstNodeIndex = 0xffff;
	LegoFloat distance = p_result->m_penetration;
	if (p_tree->m_words[0] == 0) {
		candidates.AddRange(p_tree->m_words + 2, p_tree->m_words[1]);
		return;
	}
	CollisionTreeQueue& queue = g_collisionTreeQueue;
	queue.m_readCount = queue.m_writeCount = queue.m_unk0x1010 = 0;
	queue.m_read = queue.m_write = queue.m_entries;
	queue.m_entries[0].m_wordIndex = 0;
	queue.m_entries[0].m_scale = 1;
	queue.m_entries[0].m_center = p_tree->m_center;
	queue.AdvanceWrite();
	while (queue.m_readCount != queue.m_writeCount) {
		CollisionTreeQueueEntry* current = queue.m_read;
		const LegoU16* words = p_tree->m_words + current->m_wordIndex;
		if (*words == 0) {
			LegoS32 count = words[1];
			if (candidates.m_count + count > candidates.m_capacity) {
				count = candidates.m_capacity - candidates.m_count;
			}
			if (count > 0) {
				CollisionTriangleIndexNode* previous = (CollisionTriangleIndexNode*) &candidates;
				if (candidates.m_count == 0) {
					candidates.AppendRange(words + 2, count, &previous);
				}
				else {
					for (LegoS32 i = 0; i < count; ++i) {
						candidates.Insert(words[2 + i], &previous);
					}
				}
			}
		}
		else {
			if ((LegoS32) (queue.m_writeCount - queue.m_readCount + 8) > 256) {
				return;
			}
			LegoFloat scale = 1.0f / (LegoFloat) ((LegoU32) current->m_scale << 1);
			Vector3 halfExtent;
			// The original helper leaves unsplit components untouched. This
			// remains unresolved; retain its writes rather than invent defaults.
			GetCollisionChildHalfExtent(p_tree, NULL, scale, &halfExtent);
			const LegoU16* child = words + 1;
			for (LegoS32 i = 0; i < p_tree->m_childCount; ++i) {
				if (((1u << i) & *words) != 0) {
					CollisionTreeQueueEntry* output = queue.m_write;
					output->m_center = current->m_center;
					output->m_center.m_x += scale * p_tree->m_childOffsets[i].m_x;
					output->m_center.m_y += scale * p_tree->m_childOffsets[i].m_y;
					output->m_center.m_z += scale * p_tree->m_childOffsets[i].m_z;
					if (IntersectSegmentBounds(p_start, p_delta, &distance, &output->m_center, &halfExtent)) {
						output->m_scale = (LegoU16) ((LegoU32) current->m_scale << 1);
						output->m_wordIndex = (LegoU16) (*child + current->m_wordIndex);
						queue.AdvanceWrite();
					}
					++child;
				}
			}
		}
		++queue.m_readCount;
		queue.m_read = &queue.m_entries[queue.m_readCount & 0xff];
	}
}

// STUB: LEGORACERS2 0x0050b380
static void __fastcall GetCollisionChildHalfExtent(
	CollisionTriangleTree* p_tree,
	void*,
	LegoFloat p_scale,
	Vector3* p_output
)
{
	if (p_tree->m_splitAxes > 7) {
		return;
	}
	if (p_tree->m_splitAxes == 0) {
		*p_output = p_tree->m_halfExtent;
		return;
	}
	if (p_tree->m_splitAxes & 4) {
		p_output->m_x = p_scale * p_tree->m_halfExtent.m_x;
	}
	if (p_tree->m_splitAxes & 2) {
		p_output->m_y = p_scale * p_tree->m_halfExtent.m_y;
	}
	if (p_tree->m_splitAxes & 1) {
		p_output->m_z = p_scale * p_tree->m_halfExtent.m_z;
	}
}

// The sphere's contact with a triangle whose plane it reaches (p_distance
// is the centre's signed distance from it). Inside all three edges it
// touches the face; otherwise the first edge it is outside of decides: the
// edge itself, or the vertex at either end. False when it misses.
// STUB: LEGORACERS2 0x0050b4a0
LegoBool32 __fastcall AddTriangleSphereContact(
	const CollisionTriangleRecord* p_triangle,
	void*,
	const CollisionSphereRecord* p_sphere,
	LegoFloat p_distance,
	CollisionSphereContactSet* p_contacts
)
{
	// The squared radius of the circle the sphere cuts from the plane.
	LegoFloat circle = p_sphere->m_radiusSquared - p_distance * p_distance;
	const Vector3* normal = &p_triangle->m_normal;
	LegoS32 previous = 2;
	Vector3 offset = p_sphere->m_center;
	offset.m_x -= p_triangle->m_vertices[2]->m_x;
	offset.m_y -= p_triangle->m_vertices[2]->m_y;
	offset.m_z -= p_triangle->m_vertices[2]->m_z;
	Vector3 edge;
	LegoFloat side;
	LegoS32 index;
	for (index = 0; index < 3; index++) {
		const Vector3* vertex = p_triangle->m_vertices[index];
		const Vector3* start = p_triangle->m_vertices[previous];
		edge.m_x = vertex->m_x - start->m_x;
		edge.m_y = vertex->m_y - start->m_y;
		edge.m_z = vertex->m_z - start->m_z;
		// The centre's side of the edge: (edge x normal) . offset.
		LegoFloat crossZ = edge.m_x * normal->m_y - edge.m_y * normal->m_x;
		LegoFloat crossX = edge.m_y * normal->m_z - edge.m_z * normal->m_y;
		LegoFloat crossY = edge.m_z * normal->m_x - edge.m_x * normal->m_z;
		side = crossZ * offset.m_z + crossY * offset.m_y + crossX * offset.m_x;
		if (side > 0.0f) {
			break;
		}
		offset.m_x -= edge.m_x;
		offset.m_y -= edge.m_y;
		offset.m_z -= edge.m_z;
		previous = index;
	}
	if (index == 3) {
		return AddTriangleFaceContact(p_triangle, normal, p_sphere->m_radius, p_sphere, p_distance, p_contacts);
	}

	LegoFloat lengthSquared = edge.m_z * edge.m_z + edge.m_y * edge.m_y + edge.m_x * edge.m_x;
	LegoFloat inverseLengthSquared = 1.0f / lengthSquared;
	if (inverseLengthSquared * side * side > circle) {
		return FALSE;
	}
	LegoFloat along = offset.m_z * edge.m_z + offset.m_y * edge.m_y + edge.m_x * offset.m_x;
	const Vector3* corner;
	CollisionContact* contact;
	if (along < 0.0f) {
		// Before the edge's start: its first vertex.
		LegoFloat distanceSquared = offset.m_z * offset.m_z + offset.m_y * offset.m_y + offset.m_x * offset.m_x;
		if (distanceSquared > p_sphere->m_radiusSquared) {
			return FALSE;
		}
		LegoFloat length = (LegoFloat) sqrt(distanceSquared);
		corner = p_triangle->m_vertices[previous];
		if (length < 0.0001f) {
			return FALSE;
		}
		// Retail normalises the direction to the vertex but does not use it.
		LegoFloat scale = -1.0f / length;
		offset.m_x = scale * offset.m_x;
		offset.m_y = offset.m_y * scale;
		offset.m_z = offset.m_z * scale;
		contact = p_contacts->AddVertexContact(corner);
	}
	else {
		LegoFloat projected = along * along * inverseLengthSquared;
		if (projected <= lengthSquared) {
			// Along the edge.
			if (offset.Dot(&offset) - projected > p_sphere->m_radiusSquared) {
				return FALSE;
			}
			LegoFloat fraction = along * inverseLengthSquared;
			edge.m_x = edge.m_x * fraction;
			edge.m_y = edge.m_y * fraction;
			edge.m_z = edge.m_z * fraction;
			return AddTriangleEdgeContact(
				p_triangle,
				p_sphere,
				p_triangle->m_vertices[previous],
				p_triangle->m_vertices[index],
				&edge,
				p_triangle->m_vertices[previous],
				fraction,
				p_contacts
			);
		}
		// Past the edge's end: its second vertex.
		offset.m_x -= edge.m_x;
		offset.m_y -= edge.m_y;
		offset.m_z -= edge.m_z;
		LegoFloat distanceSquared = offset.Dot(&offset);
		if (distanceSquared > p_sphere->m_radiusSquared) {
			return FALSE;
		}
		LegoFloat length = (LegoFloat) sqrt(distanceSquared);
		corner = p_triangle->m_vertices[index];
		if (length < 0.0001f) {
			return FALSE;
		}
		offset.Scale(-1.0f / length);
		contact = p_contacts->AddVertexContact(corner);
	}
	if (contact == NULL) {
		return FALSE;
	}
	contact->m_point = *corner;
	contact->m_unk0x4a = GetTriangleContactFlags(contact->m_unk0x4a, p_triangle);
	contact->m_normal = ((const CollisionVertex*) corner)->m_normal;
	contact->m_normal.Scale(-1.0f);
	contact->m_separationAxis = contact->m_normal;
	contact->m_penetration = GetSphereRayDepth(p_sphere, NULL, &contact->m_point, &contact->m_separationAxis);
	return TRUE;
}

// A slot for a vertex contact, or null when the vertex already has one, is
// the end of a listed edge or a corner of a listed face, or the table is
// full.
// STUB: LEGORACERS2 0x0050b910
CollisionContact* CollisionSphereContactSet::AddVertexContact(const Vector3* p_vertex)
{
	LegoS32 index;
	for (index = 0; index < m_vertexCount; index++) {
		if (m_vertices[index] == p_vertex) {
			return NULL;
		}
	}
	for (index = 0; index < m_edgeCount; index++) {
		if (m_edges[index].m_first == p_vertex || m_edges[index].m_second == p_vertex) {
			return NULL;
		}
	}
	for (index = 0; index < m_faceCount; index++) {
		const CollisionTriangleRecord* face = m_faces[index];
		if (face->m_vertices[0] == p_vertex || face->m_vertices[1] == p_vertex || face->m_vertices[2] == p_vertex) {
			return NULL;
		}
	}
	if (m_vertexCount >= 32) {
		return NULL;
	}
	LegoS32 slot = m_vertexCount;
	if (m_freeVertex >= 0) {
		slot = m_freeVertex;
		m_freeVertex = (LegoS32) m_vertices[slot];
	}
	m_vertexCount++;
	m_vertices[slot] = p_vertex;
	return &m_vertexContacts[slot];
}

// The face contact: replaces the contacts with its vertices and edges,
// unless a listed face lies in nearly the same plane. The contact point is
// the centre's projection on the plane.
// STUB: LEGORACERS2 0x0050ba00
LegoBool32 __cdecl AddTriangleFaceContact(
	const CollisionTriangleRecord* p_triangle,
	const Vector3* p_normal,
	LegoFloat p_radius,
	const CollisionSphereRecord* p_sphere,
	LegoFloat p_distance,
	CollisionSphereContactSet* p_contacts
)
{
	LegoFloat depth = p_radius - p_distance;
	if (p_contacts->m_faceCount >= 16) {
		return FALSE;
	}
	LegoS32 index;
	for (index = 0; index < 3; index++) {
		const Vector3* vertex = p_triangle->m_vertices[index];
		LegoS32 slot = p_contacts->FindVertex(vertex);
		if (slot >= 0) {
			p_contacts->m_vertices[slot] = (const Vector3*) p_contacts->m_freeVertex;
			p_contacts->m_freeVertex = slot;
			p_contacts->m_vertexCount--;
		}
		slot = p_contacts->FindEdgeWithVertex(vertex);
		if (slot >= 0) {
			p_contacts->RemoveEdge(slot);
		}
	}
	for (index = 0; index < p_contacts->m_faceCount; index++) {
		if (p_contacts->m_faces[index]->m_normal.Dot(&p_triangle->m_normal) > 0.99f) {
			return FALSE;
		}
	}
	LegoS32 slot = p_contacts->m_faceCount;
	if (p_contacts->m_freeFace >= 0) {
		slot = p_contacts->m_freeFace;
		p_contacts->m_freeFace = (LegoS32) p_contacts->m_faces[slot];
	}
	p_contacts->m_faceCount++;
	p_contacts->m_faces[slot] = p_triangle;
	CollisionContact* contact = &p_contacts->m_faceContacts[slot];
	contact->m_normal = *p_normal;
	contact->m_normal.m_x *= -1.0f;
	contact->m_normal.m_y *= -1.0f;
	contact->m_normal.m_z *= -1.0f;
	contact->m_separationAxis = contact->m_normal;
	contact->m_penetration = depth;
	contact->m_point = p_sphere->m_center;
	LegoFloat back = -p_distance;
	contact->m_point.m_x = back * p_normal->m_x + contact->m_point.m_x;
	contact->m_point.m_y = back * p_normal->m_y + contact->m_point.m_y;
	contact->m_point.m_z = back * p_normal->m_z + contact->m_point.m_z;
	contact->m_unk0x4a = GetTriangleContactFlags(contact->m_unk0x4a, p_triangle);
	return TRUE;
}

// STUB: LEGORACERS2 0x0050bbd0
LegoS32 CollisionSphereContactSet::FindEdgeWithVertex(const Vector3* p_vertex)
{
	for (LegoS32 index = 0; index < m_edgeCount; index++) {
		if (m_edges[index].m_first == p_vertex || m_edges[index].m_second == p_vertex) {
			return index;
		}
	}
	return -1;
}

// STUB: LEGORACERS2 0x0050bc00
LegoS32 CollisionSphereContactSet::FindVertex(const Vector3* p_vertex)
{
	for (LegoS32 index = 0; index < m_vertexCount; index++) {
		if (m_vertices[index] == p_vertex) {
			return index;
		}
	}
	return -1;
}

// STUB: LEGORACERS2 0x0050bc30
void CollisionSphereContactSet::RemoveEdge(LegoS32 p_slot)
{
	m_edges[p_slot].m_first = (const Vector3*) m_freeEdge;
	m_edges[p_slot].m_second = (const Vector3*) m_freeEdge;
	m_freeEdge = p_slot;
	m_edgeCount--;
}

// The edge contact at p_fraction along p_first..p_second: point and
// normal (reversed) interpolated from the two vertices, which lose their
// own contacts. None when the edge is listed or belongs to a listed face.
// p_offset and p_base are not used.
// STUB: LEGORACERS2 0x0050bc70
LegoBool32 __cdecl AddTriangleEdgeContact(
	const CollisionTriangleRecord* p_triangle,
	const CollisionSphereRecord* p_sphere,
	const Vector3* p_first,
	const Vector3* p_second,
	const Vector3*,
	const Vector3*,
	LegoFloat p_fraction,
	CollisionSphereContactSet* p_contacts
)
{
	if (p_contacts->FindEdge(p_first, p_second) >= 0) {
		return FALSE;
	}
	if (p_contacts->FindFaceWithVertex(p_first, p_second) >= 0) {
		return FALSE;
	}
	if (p_contacts->m_edgeCount >= 32) {
		return FALSE;
	}
	LegoS32 slot = p_contacts->m_edgeCount;
	if (p_contacts->m_freeEdge >= 0) {
		slot = p_contacts->m_freeEdge;
		p_contacts->m_freeEdge = (LegoS32) p_contacts->m_edges[slot].m_first;
	}
	p_contacts->m_edgeCount++;
	p_contacts->m_edges[slot].m_first = p_first;
	p_contacts->m_edges[slot].m_second = p_second;
	p_contacts->RemoveVertices(p_first, p_second);
	CollisionContact* contact = &p_contacts->m_edgeContacts[slot];
	contact->m_unk0x4a = GetTriangleContactFlags(contact->m_unk0x4a, p_triangle);
	const CollisionVertex* first = (const CollisionVertex*) p_first;
	const CollisionVertex* second = (const CollisionVertex*) p_second;
	LegoFloat remaining = 1.0f - p_fraction;
	CollisionVertex point;
	point.m_position.m_x = remaining * first->m_position.m_x + p_fraction * second->m_position.m_x;
	point.m_position.m_y = remaining * first->m_position.m_y + p_fraction * second->m_position.m_y;
	point.m_position.m_z = remaining * first->m_position.m_z + p_fraction * second->m_position.m_z;
	point.m_normal.m_x = p_fraction * second->m_normal.m_x + remaining * first->m_normal.m_x;
	point.m_normal.m_y = remaining * first->m_normal.m_y + p_fraction * second->m_normal.m_y;
	point.m_normal.m_z = remaining * first->m_normal.m_z + p_fraction * second->m_normal.m_z;
	contact->m_point = point.m_position;
	contact->m_normal = point.m_normal;
	LegoFloat lengthSquared = contact->m_normal.Dot(&contact->m_normal);
	if (lengthSquared < 0.00001f) {
		return FALSE;
	}
	LegoFloat scale = 1.0f / -(LegoFloat) sqrt(lengthSquared);
	contact->m_normal.m_x = scale * contact->m_normal.m_x;
	contact->m_normal.m_y = scale * contact->m_normal.m_y;
	contact->m_normal.m_z = scale * contact->m_normal.m_z;
	contact->m_separationAxis = contact->m_normal;
	contact->m_penetration = GetSphereRayDepth(p_sphere, NULL, &contact->m_point, &contact->m_normal);
	return TRUE;
}

// A listed face with either vertex as a corner.
// STUB: LEGORACERS2 0x0050bea0
LegoS32 CollisionSphereContactSet::FindFaceWithVertex(const Vector3* p_first, const Vector3* p_second)
{
	for (LegoS32 index = 0; index < m_faceCount; index++) {
		const CollisionTriangleRecord* face = m_faces[index];
		for (LegoS32 corner = 0; corner < 3; corner++) {
			if (face->m_vertices[corner] == p_first || face->m_vertices[corner] == p_second) {
				return index;
			}
		}
	}
	return -1;
}

// STUB: LEGORACERS2 0x0050bef0
LegoS32 CollisionSphereContactSet::FindEdge(const Vector3* p_first, const Vector3* p_second)
{
	for (LegoS32 index = 0; index < m_edgeCount; index++) {
		if (m_edges[index].m_first == p_first && m_edges[index].m_second == p_second) {
			return index;
		}
	}
	return -1;
}

// Frees the vertex contacts of both vertices.
// STUB: LEGORACERS2 0x0050bf30
void CollisionSphereContactSet::RemoveVertices(const Vector3* p_first, const Vector3* p_second)
{
	LegoS32 slot = FindVertex(p_first);
	if (slot >= 0) {
		m_vertices[slot] = (const Vector3*) m_freeVertex;
		m_freeVertex = slot;
		m_vertexCount--;
	}
	slot = FindVertex(p_second);
	if (slot >= 0) {
		m_vertices[slot] = (const Vector3*) m_freeVertex;
		m_freeVertex = slot;
		m_vertexCount--;
	}
}
