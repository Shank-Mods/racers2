#include "memory/memoryblock.h"
#include "math/floatabs.h"
#include "physics/collision/collisionqueries.h"

#include "math/matrix3.h"
#include "physics/collision/collisiongeometry.h"
#include "physics/collision/collisionresource.h"
#include "physics/collision/collisionservice.h"
#include "scene/terrain/terrain.h"
#include "floatorder.h"

#include <math.h>
#include <string.h>



// GLOBAL: LEGORACERS2 0x006ff034
static Vector3* g_collisionQueryFirstPosition = NULL;
// GLOBAL: LEGORACERS2 0x006ff038
static Vector3* g_collisionQuerySecondPosition = NULL;
// GLOBAL: LEGORACERS2 0x006ff03c
static CollisionProxy* g_collisionQueryFirstProxy = NULL;
// GLOBAL: LEGORACERS2 0x006ff040
static CollisionProxy* g_collisionQuerySecondProxy = NULL;

// GLOBAL: LEGORACERS2 0x006fd7c4
static LegoS32 g_collisionQueryVisitedLinks[0x200];
// GLOBAL: LEGORACERS2 0x006ff018
const CollisionTriangleRecord* g_collisionTriangleArrayBase = NULL;

void __fastcall RemoveOpposedMeshContacts(CollisionSphereContactSet*, void*, CollisionContact*, LegoS32*);
LegoBool32 __fastcall FinishMeshEdgeContact(
	const CollisionSphereEdgeKey* p_edge,
	void*,
	const CollisionBoxRecord* p_box,
	CollisionContact* p_contact
);

// Appends a mesh contact to the pair query's list and marks (bit 0) whether
// the shape's centre (a sphere's or a box's) lies in front of the contact
// plane.
static void CopyMeshContact(
	CollisionPairQueryState* p_state,
	const CollisionContact* p_contact,
	const Vector3* p_center
)
{
	CollisionContact* record = &p_state->m_records[p_state->m_currentLinkCount];
	*record = *p_contact;
	LegoFloat centre =
		record->m_normal.m_z * p_center->m_z + record->m_normal.m_y * p_center->m_y + record->m_normal.m_x * p_center->m_x;
	LegoFloat plane = record->m_normal.m_z * record->m_point.m_z + record->m_normal.m_y * record->m_point.m_y +
					  record->m_normal.m_x * record->m_point.m_x;
	LegoU16 behind = plane < centre ? 1 : 0;
	record->m_unk0x4a = (LegoU16) ((record->m_unk0x4a & ~1) | behind);
	p_state->m_currentLinkCount++;
}

// Copies the gathered mesh contacts (faces, then vertices, then edges, which
// only a box finishes) into the pair query's list, then drops the opposed
// ones. Retail writes this out in both TestCollisionGeometryAgainstSphere and
// TestCollisionGeometryAgainstBox.
static LegoBool32 CopyMeshContacts(CollisionSphereContactSet* p_contacts, const Vector3* p_center)
{
	CollisionPairQueryState* state = g_collisionServiceState;
	LegoS32 total = p_contacts->m_edgeCount + p_contacts->m_vertexCount + p_contacts->m_faceCount;
	if (total == 0) {
		return TRUE;
	}
	LegoS32 first = state->m_currentLinkCount;
	if (total + first > 0x100) {
		return TRUE;
	}
	LegoS32 slot;
	LegoS32 copied;
	if (p_contacts->m_faceCount > 0) {
		slot = 0;
		copied = 0;
		do {
			if (slot >= 16) {
				break;
			}
			if ((LegoS32) p_contacts->m_faces[slot] > 0x10) {
				CopyMeshContact(state, &p_contacts->m_faceContacts[slot], p_center);
				copied++;
			}
			slot++;
		} while (copied < p_contacts->m_faceCount);
	}
	if (p_contacts->m_vertexCount > 0) {
		slot = 0;
		copied = 0;
		do {
			if (slot >= 32) {
				break;
			}
			if ((LegoS32) p_contacts->m_vertices[slot] > 0x20) {
				CopyMeshContact(state, &p_contacts->m_vertexContacts[slot], p_center);
				copied++;
			}
			slot++;
		} while (copied < p_contacts->m_vertexCount);
	}
	if (p_contacts->m_edgeCount > 0) {
		slot = 0;
		copied = 0;
		do {
			if (slot >= 32) {
				break;
			}
			if ((LegoS32) p_contacts->m_edges[slot].m_first > 0x20) {
				// Only a box finishes an edge contact.
				if (FinishMeshEdgeContact(
						&p_contacts->m_edges[slot],
						NULL,
						p_contacts->m_box,
						&p_contacts->m_edgeContacts[slot]
					) != FALSE) {
					CopyMeshContact(state, &p_contacts->m_edgeContacts[slot], p_center);
				}
				copied++;
			}
			slot++;
		} while (copied < p_contacts->m_edgeCount);
	}
	LegoS32 count = state->m_currentLinkCount - first;
	RemoveOpposedMeshContacts(p_contacts, NULL, &state->m_records[first], &count);
	state->m_currentLinkCount = count + first;
	return TRUE;
}

// STUB: LEGORACERS2 0x004f96a0
LegoBool32 CollisionGeometryView::TestCollisionGeometryPair(const CollisionGeometryView* p_other)
{
	LegoBool32 intersects = FALSE;
	const CollisionModelTransform* transform = &g_collisionServiceState->m_firstTransform;

	if (p_other->m_sphereCount != 0) {
		const CollisionSphereRecord* record = (const CollisionSphereRecord*) p_other->m_sphereRecords;
		const CollisionSphereRecord* end = record + p_other->m_sphereCount;
		for (; record != end; ++record) {
			CollisionSphereRecord transformed;
			memcpy(&transformed, record, sizeof(transformed));
			transformed.TransformCollisionSphereRecord(transform);
			if (this->TestCollisionGeometryAgainstSphere(&transformed) != FALSE) {
				intersects = TRUE;
			}
		}
	}

	if (p_other->m_boxCount != 0) {
		const CollisionBoxRecord* record = (const CollisionBoxRecord*) p_other->m_boxRecords;
		const CollisionBoxRecord* end = record + p_other->m_boxCount;
		for (; record != end; ++record) {
			CollisionBoxRecord transformed;
			memcpy(&transformed, record, sizeof(transformed));
			Vector3* center = (Vector3*) &transformed.m_values[0];
			center->FUN_004a4e00(&transform->m_rotation);
			center->m_x += transform->m_position.m_x;
			center->m_y += transform->m_position.m_y;
			center->m_z += transform->m_position.m_z;
			((Vector3*) &transformed.m_values[3])->FUN_004a4e00(&transform->m_rotation);
			((Vector3*) &transformed.m_values[6])->FUN_004a4e00(&transform->m_rotation);
			((Vector3*) &transformed.m_values[9])->FUN_004a4e00(&transform->m_rotation);
			if (this->TestCollisionGeometryAgainstBox(&transformed) != FALSE) {
				intersects = TRUE;
			}
		}
	}
	return intersects;
}

// STUB: LEGORACERS2 0x004f97f0
LegoBool32 CollisionGeometryView::TestCollisionGeometryAgainstSphere(const CollisionSphereRecord* p_sphere)
{
	LegoBool32 intersects = FALSE;
	if (m_sphereCount != 0) {
		const CollisionSphereRecord* record = (const CollisionSphereRecord*) m_sphereRecords;
		const CollisionSphereRecord* end = record + m_sphereCount;
		for (; record != end; ++record) {
			if (record->AppendSphereSphereContact(p_sphere) != FALSE) {
				intersects = TRUE;
			}
		}
	}
	if (m_boxCount != 0) {
		const CollisionBoxRecord* record = (const CollisionBoxRecord*) m_boxRecords;
		const CollisionBoxRecord* end = record + m_boxCount;
		for (; record != end; ++record) {
			if (record->TestBoxAgainstSphereRecord(p_sphere, 0) != FALSE) {
				intersects = TRUE;
			}
		}
	}
	if (m_unk0x00 == 0 && m_unk0x04 == NULL) {
		return intersects;
	}

	// The triangle mesh (a compound tree, or the ground's scratch mesh):
	// gather one contact per touched face, edge or vertex, then copy them.
	CollisionSphereContactSet contacts;
	contacts.m_box = NULL;
	contacts.m_faceCount = 0;
	contacts.m_vertexCount = 0;
	contacts.m_edgeCount = 0;
	contacts.m_freeEdge = -1;
	contacts.m_freeVertex = -1;
	contacts.m_freeFace = -1;
	LegoBool32 touched;
	if (m_unk0x00 != 0) {
		touched =
			((CollisionCompoundTriangles*) m_unk0x00)->CollectCompoundSphereContacts(p_sphere, &contacts);
	}
	else {
		touched =
			((CollisionSimpleTriangles*) m_unk0x04)->CollectTerrainSphereContacts(p_sphere, &contacts);
	}
	if (touched == FALSE) {
		return intersects;
	}
	return CopyMeshContacts(&contacts, &p_sphere->m_center);
}

// Drops each contact behind the sphere's centre (flag bit 0) whose normal
// opposes that of a contact in front of it. Retail 0x004f9cb0 is a method
// of the contact set but does not use it.
// STUB: LEGORACERS2 0x004f9cb0
void __fastcall RemoveOpposedMeshContacts(
	CollisionSphereContactSet*,
	void*,
	CollisionContact* p_contacts,
	LegoS32* p_count
)
{
	LegoS32 index = 0;
	while (index < *p_count) {
		CollisionContact* contact = &p_contacts[index];
		LegoBool32 removed = FALSE;
		if ((contact->m_unk0x4a & 1) != 0) {
			LegoS32 count = *p_count;
			for (LegoS32 other = 0; other < count; other++) {
				const CollisionContact* front = &p_contacts[other];
				if ((front->m_unk0x4a & 1) != 0) {
					continue;
				}
				if (contact->m_normal.m_z * front->m_normal.m_z + front->m_normal.m_x * contact->m_normal.m_x +
						contact->m_normal.m_y * front->m_normal.m_y <
					0.0f) {
					for (LegoS32 next = index; next < *p_count - 1; next++) {
						p_contacts[next] = p_contacts[next + 1];
					}
					--*p_count;
					removed = TRUE;
					break;
				}
			}
		}
		if (removed == FALSE) {
			index++;
		}
	}
}

// STUB: LEGORACERS2 0x004f9d50
LegoBool32 CollisionGeometryView::TestCollisionGeometryAgainstBox(const CollisionBoxRecord* p_box)
{
	LegoBool32 intersects = FALSE;
	if (m_sphereCount != 0) {
		const CollisionSphereRecord* record = (const CollisionSphereRecord*) m_sphereRecords;
		const CollisionSphereRecord* end = record + m_sphereCount;
		for (; record != end; ++record) {
			if (p_box->TestBoxAgainstSphereRecord(record, 1) != FALSE) {
				intersects = TRUE;
			}
		}
	}
	if (m_boxCount != 0) {
		const CollisionBoxRecord* record = (const CollisionBoxRecord*) m_boxRecords;
		const CollisionBoxRecord* end = record + m_boxCount;
		for (; record != end; ++record) {
			if (record->TestBoxAgainstBoxRecord(p_box) != FALSE) {
				intersects = TRUE;
			}
		}
	}
	if (m_unk0x00 == 0 && m_unk0x04 == NULL) {
		return intersects;
	}

	// The triangle mesh, as for a sphere; the box also finishes the edge
	// contacts.
	CollisionSphereContactSet contacts;
	contacts.m_box = p_box;
	contacts.m_faceCount = 0;
	contacts.m_vertexCount = 0;
	contacts.m_edgeCount = 0;
	contacts.m_freeEdge = -1;
	contacts.m_freeVertex = -1;
	contacts.m_freeFace = -1;
	LegoBool32 touched;
	if (m_unk0x00 != 0) {
		touched = ((CollisionCompoundTriangles*) m_unk0x00)->CollectCompoundBoxContacts(p_box, &contacts);
	}
	else {
		touched = ((CollisionSimpleTriangles*) m_unk0x04)->CollectTerrainBoxContacts(p_box, &contacts);
	}
	if (touched == FALSE) {
		return intersects;
	}
	return CopyMeshContacts(&contacts, (const Vector3*) p_box->m_values);
}

LegoBool32 __fastcall TestCollisionTriangleArray(
	const CollisionTriangleArrayView* p_geometry,
	void*,
	const Vector3* p_origin,
	const Vector3* p_direction,
	CollisionContact* p_contact
);
// The triangles CollectCompoundBoxTriangles found (collisionmodelsegment.cpp).
extern CollisionTriangleCandidates g_collisionTriangleCandidates;

// A box used as a beam (the weapon disk sensor; see SetCollisionProxyBeam):
// casts a ray from the box centre along its first axis, as long as its first
// half extent, at the geometry's spheres, its compound triangle tree and the
// ground, keeping the nearest hit in p_contact (m_penetration is the hit's
// fraction of the ray). Retail computes the end of the box records but never
// tests them.
// STUB: LEGORACERS2 0x004fa2b0
LegoBool32 CollisionGeometryView::TestGeometryBoxContact(const CollisionBoxRecord* p_box, CollisionContact* p_contact)
{
	LegoBool32 intersects = FALSE;
	Vector3 sweepDirection;
	const LegoFloat* values = p_box->m_values;
	const Vector3* origin = (const Vector3*) values;
	LegoS32 i;
	p_contact->m_penetration = 1.0f;
	sweepDirection.m_x = values[3] * values[12];
	sweepDirection.m_y = values[4] * values[12];
	sweepDirection.m_z = values[5] * values[12];
	for (i = 0; i < m_sphereCount; ++i) {
		const CollisionSphereRecord* sphere = (const CollisionSphereRecord*) m_sphereRecords + i;
		if (sphere->IntersectRayWithCollisionSphere(origin, &sweepDirection, p_contact) != FALSE) {
			intersects = TRUE;
		}
	}
	if (m_unk0x00 == 0 && m_unk0x04 == NULL) {
		return intersects;
	}

	if (m_unk0x00 != 0) {
		// The tree's triangles inside the box's world-axis bounds.
		LegoFloat halfX = AbsoluteFloat(values[3]) * values[12] + AbsoluteFloat(values[9]) * values[14] +
						  AbsoluteFloat(values[6]) * values[13];
		LegoFloat halfY = AbsoluteFloat(values[4]) * values[12] + AbsoluteFloat(values[10]) * values[14] +
						  AbsoluteFloat(values[7]) * values[13];
		LegoFloat halfZ = AbsoluteFloat(values[5]) * values[12] + AbsoluteFloat(values[11]) * values[14] +
						  AbsoluteFloat(values[8]) * values[13];
		Vector3 maximum = *origin;
		Vector3 minimum = *origin;
		minimum.m_x -= halfX;
		minimum.m_y -= halfY;
		minimum.m_z -= halfZ;
		maximum.m_x += halfX;
		maximum.m_y += halfY;
		maximum.m_z += halfZ;
		CollisionCompoundTriangles* tree = (CollisionCompoundTriangles*) m_unk0x00;
		if (tree->CollectCompoundBoxTriangles(&minimum, &maximum) != FALSE &&
			TestIndexedCollisionTriangles(
				(const CollisionTriangleRecordBase*) &tree->m_mesh,
				NULL,
				origin,
				&sweepDirection,
				p_contact,
				(const CollisionTriangleIndexList*) (const void*) &g_collisionTriangleCandidates
			) != FALSE) {
			intersects = TRUE;
		}
	}

	if (m_unk0x04 != NULL) {
		// The ground around the ray: a sphere centred halfway along it. Retail
		// stores the full length squared as the radius squared; only the
		// centre and radius are read.
		CollisionSimpleTriangles* ground = (CollisionSimpleTriangles*) m_unk0x04;
		CollisionSphereRecord bounds;
		LegoFloat half = values[12] * 0.5f;
		bounds.m_center.m_x = origin->m_x + half * values[3];
		bounds.m_center.m_y = origin->m_y + half * values[4];
		bounds.m_center.m_z = origin->m_z + half * values[5];
		bounds.m_radius = half;
		bounds.m_radiusSquared = values[12] * values[12];
		if (ground->FillTerrainSphereTriangles(&bounds) != FALSE &&
			DecompThiscallFunction(
				&TestCollisionTriangleArray,
				(const CollisionTriangleArrayView*) &ground->m_mesh,
				origin,
				&sweepDirection,
				p_contact
			) != FALSE) {
			return TRUE;
		}
	}
	return intersects;
}

// Fills the ground shape's scratch mesh with the ground under the sphere;
// true when it holds any triangles.
// FUNCTION: LEGORACERS2 0x004fae40
LegoBool32 CollisionSimpleTriangles::FillTerrainSphereTriangles(const CollisionSphereRecord* p_sphere)
{
	m_terrain->FillCollisionMesh(this, &p_sphere->m_center, p_sphere->m_radius);
	return m_mesh.m_triangleCount > 0;
}

// FUNCTION: LEGORACERS2 0x004fae70
LegoBool32 CollisionSimpleTriangles::CollectTerrainSphereContacts(
	const CollisionSphereRecord* p_sphere,
	CollisionSphereContactSet* p_contacts
)
{
	if (FillTerrainSphereTriangles(p_sphere) == FALSE) {
		return FALSE;
	}
	return ((const CollisionTriangleArrayView*) &m_mesh)->CollectTriangleArraySphereContacts(p_sphere, p_contacts);
}

// The ground under a box: the scratch mesh is filled for the box's bounding
// sphere.
// FUNCTION: LEGORACERS2 0x004faea0
LegoBool32 CollisionSimpleTriangles::CollectTerrainBoxContacts(
	const CollisionBoxRecord* p_box,
	CollisionSphereContactSet* p_contacts
)
{
	CollisionSphereRecord bounds;
	p_box->BuildBoxBoundingSphere(&bounds);
	if (FillTerrainSphereTriangles(&bounds) == FALSE) {
		return FALSE;
	}
	return ((const CollisionTriangleArrayView*) &m_mesh)->CollectTriangleArrayBoxContacts(p_box, p_contacts);
}

// Tests the sphere against each listed triangle whose plane it reaches.
// FUNCTION: LEGORACERS2 0x004fb180
LegoBool32 CollisionTriangleRecordBase::CollectIndexedTriangleSphereContacts(
	const CollisionSphereRecord* p_sphere,
	const CollisionTriangleIndexList* p_indices,
	CollisionSphereContactSet* p_contacts
) const
{
	g_collisionTriangleArrayBase = m_records;
	LegoBool32 touched = FALSE;
	const CollisionTriangleIndexNode* node = p_indices->m_nodes + p_indices->m_firstNodeIndex;
	while (node != p_indices->m_end) {
		const CollisionTriangleRecord* triangle = m_records + node->m_triangleIndex;
		LegoFloat distance = triangle->m_normal.m_z * p_sphere->m_center.m_z +
							 triangle->m_normal.m_y * p_sphere->m_center.m_y +
							 triangle->m_normal.m_x * p_sphere->m_center.m_x - triangle->m_planeDistance;
		if (AbsoluteFloat(distance) < p_sphere->m_radius &&
			DecompThiscallFunction(&AddTriangleSphereContact, triangle, p_sphere, distance, p_contacts) != FALSE) {
			touched = TRUE;
		}
		node = p_indices->m_nodes + node->m_nextIndex;
	}
	return touched;
}

// Tests the box against each listed triangle.
// STUB: LEGORACERS2 0x004fb240
LegoBool32 CollisionTriangleRecordBase::CollectIndexedTriangleBoxContacts(
	const CollisionBoxRecord* p_box,
	const CollisionTriangleIndexList* p_indices,
	CollisionSphereContactSet* p_contacts
) const
{
	g_collisionTriangleArrayBase = m_records;
	LegoBool32 touched = FALSE;
	const CollisionTriangleIndexNode* node = p_indices->m_nodes + p_indices->m_firstNodeIndex;
	while (node != p_indices->m_end) {
		if ((m_records + node->m_triangleIndex)->AddTriangleBoxContact(p_box, p_contacts) != FALSE) {
			touched = TRUE;
		}
		node = p_indices->m_nodes + node->m_nextIndex;
	}
	return touched;
}

// The same for every triangle of a mesh.
// FUNCTION: LEGORACERS2 0x004fb2c0
LegoBool32 CollisionTriangleArrayView::CollectTriangleArraySphereContacts(
	const CollisionSphereRecord* p_sphere,
	CollisionSphereContactSet* p_contacts
) const
{
	if (m_count == 0) {
		return FALSE;
	}
	g_collisionTriangleArrayBase = m_records;
	LegoBool32 touched = FALSE;
	const CollisionTriangleRecord* triangle = m_records;
	const CollisionTriangleRecord* end = triangle + m_count;
	for (; triangle != end; ++triangle) {
		const Vector3* normal = &triangle->m_normal;
		// The plane distance of the centre; retail sums the z and x terms first.
		LegoFloat distance = p_sphere->m_center.m_y * normal->m_y +
							 (normal->m_z * p_sphere->m_center.m_z + normal->m_x * p_sphere->m_center.m_x) -
							 triangle->m_planeDistance;
		if (AbsoluteFloat(distance) < p_sphere->m_radius &&
			DecompThiscallFunction(&AddTriangleSphereContact, triangle, p_sphere, distance, p_contacts) != FALSE) {
			touched = TRUE;
		}
	}
	return touched;
}

// Tests the box against every triangle of a mesh.
// FUNCTION: LEGORACERS2 0x004fb380
LegoBool32 CollisionTriangleArrayView::CollectTriangleArrayBoxContacts(
	const CollisionBoxRecord* p_box,
	CollisionSphereContactSet* p_contacts
) const
{
	if (m_count == 0) {
		return FALSE;
	}
	g_collisionTriangleArrayBase = m_records;
	LegoBool32 touched = FALSE;
	const CollisionTriangleRecord* triangle = m_records;
	const CollisionTriangleRecord* end = triangle + m_count;
	for (; triangle != end; ++triangle) {
		if (triangle->AddTriangleBoxContact(p_box, p_contacts) != FALSE) {
			touched = TRUE;
		}
	}
	return touched;
}

// STUB: LEGORACERS2 0x004fb3e0
LegoBool32 __fastcall TestIndexedCollisionTriangles(
	const CollisionTriangleRecordBase* p_geometry,
	void*,
	const Vector3* p_origin,
	const Vector3* p_direction,
	CollisionContact* p_contact,
	const CollisionTriangleIndexList* p_indices
)
{
	LegoBool32 intersects = FALSE;
	const CollisionTriangleIndexNode* node = p_indices->m_nodes + p_indices->m_firstNodeIndex;
	g_collisionTriangleArrayBase = p_geometry->m_records;
	while (node != p_indices->m_end) {
		const CollisionTriangleRecord* triangle = p_geometry->m_records + node->m_triangleIndex;
		if (triangle->IntersectRayWithCollisionTriangle(p_origin, p_direction, p_contact) != FALSE) {
			intersects = TRUE;
		}
		node = p_indices->m_nodes + node->m_nextIndex;
	}
	return intersects;
}

// STUB: LEGORACERS2 0x004fb460
LegoBool32 __fastcall TestCollisionTriangleArray(
	const CollisionTriangleArrayView* p_geometry,
	void*,
	const Vector3* p_origin,
	const Vector3* p_direction,
	CollisionContact* p_contact
)
{
	LegoBool32 intersects = FALSE;
	if (p_geometry->m_count == 0) {
		return FALSE;
	}
	const CollisionTriangleRecord* triangle = p_geometry->m_records;
	const CollisionTriangleRecord* end = triangle + p_geometry->m_count;
	g_collisionTriangleArrayBase = p_geometry->m_records;
	for (; triangle != end; ++triangle) {
		if (triangle->IntersectRayWithCollisionTriangle(p_origin, p_direction, p_contact) != FALSE) {
			intersects = TRUE;
		}
	}
	return intersects;
}

// FUNCTION: LEGORACERS2 0x004fb550
CollisionQueryBounds* CollisionQueryBounds::InitializeCollisionQueryBoundsFromEndpoints(
	const Vector3* p_first,
	const Vector3* p_second
)
{
	FillMemoryBlock(this, 0, sizeof(*this));
	m_minX = p_first->m_x < p_second->m_x ? p_first->m_x : p_second->m_x;
	m_minZ = p_first->m_z < p_second->m_z ? p_first->m_z : p_second->m_z;
	m_maxX = p_first->m_x > p_second->m_x ? p_first->m_x : p_second->m_x;
	m_maxZ = p_first->m_z > p_second->m_z ? p_first->m_z : p_second->m_z;
	return this;
}

// FUNCTION: LEGORACERS2 0x004fb610
CollisionQueryBounds* CollisionQueryBounds::InitializeCollisionQueryBoundsFromRadius(
	const Vector3* p_center,
	LegoFloat p_radius
)
{
	FillMemoryBlock(this, 0, sizeof(*this));
	m_minX = p_center->m_x - p_radius;
	// Retail writes the Z minimum to +0x1c again, leaving +0x20 zeroed.
	m_minX = p_center->m_z - p_radius;
	m_maxX = p_center->m_x + p_radius;
	m_maxZ = p_center->m_z + p_radius;
	return this;
}

// The direction projected on a box axis, (z + y) + x as retail (VC6
// regroups the three-term sum).
static inline LegoFloat ProjectOnBoxAxis(const Vector3* p_direction, const LegoFloat* p_axis)
{
	return KeepFloatOrder(p_direction->m_z * p_axis[2] + p_direction->m_y * p_axis[1]) + p_direction->m_x * p_axis[0];
}

// The box centre plus the three axes scaled by p_coordinate, added one axis
// at a time as retail.
static inline void SetBoxCornerPoint(const LegoFloat* p_values, const LegoFloat* p_coordinate, Vector3* p_point)
{
	LegoFloat x = p_values[0];
	LegoFloat y = p_values[1];
	LegoFloat z = p_values[2];
	for (LegoS32 axis = 0; axis < 3; ++axis) {
		const LegoFloat* direction = &p_values[3 + axis * 3];
		x = KeepFloatOrder(p_coordinate[axis] * direction[0] + x);
		y = KeepFloatOrder(p_coordinate[axis] * direction[1] + y);
		z = KeepFloatOrder(p_coordinate[axis] * direction[2] + z);
	}
	p_point->m_x = x;
	p_point->m_y = y;
	p_point->m_z = z;
}

// STUB: LEGORACERS2 0x00505370
void CollisionBoxRecord::GetBoxSupportPoint(const Vector3* p_direction, Vector3* p_point) const
{
	const LegoFloat* values = m_values;
	const LegoFloat projection[3] = {
		ProjectOnBoxAxis(p_direction, &values[3]),
		ProjectOnBoxAxis(p_direction, &values[6]),
		ProjectOnBoxAxis(p_direction, &values[9])
	};
	LegoFloat coordinate[3];
	LegoS32 axis;
	for (axis = 0; axis < 3; ++axis) {
		if (projection[axis] < -0.05f) {
			coordinate[axis] = values[12 + axis];
		}
		else if (projection[axis] < 0.05f) {
			coordinate[axis] = 0.0f;
		}
		else {
			coordinate[axis] = -values[12 + axis];
		}
	}
	SetBoxCornerPoint(values, coordinate, p_point);
}

// STUB: LEGORACERS2 0x005054d0
void CollisionBoxRecord::GetOpposingBoxSupportPoint(const Vector3* p_direction, Vector3* p_point) const
{
	const LegoFloat* values = m_values;
	const LegoFloat projection[3] = {
		ProjectOnBoxAxis(p_direction, &values[3]),
		ProjectOnBoxAxis(p_direction, &values[6]),
		ProjectOnBoxAxis(p_direction, &values[9])
	};
	LegoFloat coordinate[3];
	LegoS32 axis;
	for (axis = 0; axis < 3; ++axis) {
		if (projection[axis] < -0.05f) {
			coordinate[axis] = -values[12 + axis];
		}
		else if (projection[axis] < 0.05f) {
			coordinate[axis] = 0.0f;
		}
		else {
			coordinate[axis] = values[12 + axis];
		}
	}
	SetBoxCornerPoint(values, coordinate, p_point);
}

// STUB: LEGORACERS2 0x00505630
LegoBool32 CollisionBoxRecord::TestBoxAgainstSphereRecord(const CollisionSphereRecord* p_sphere, LegoU32 p_side) const
{
	const LegoFloat* values = m_values;
	LegoFloat projections[3];
	LegoFloat separations[3];
	LegoU32 outsideMask = 0;
	LegoS32 axis;
	const LegoFloat centerDelta[3] =
		{p_sphere->m_center.m_x - values[0], p_sphere->m_center.m_y - values[1], p_sphere->m_center.m_z - values[2]};

	for (axis = 0; axis < 3; ++axis) {
		const LegoFloat* direction = values + 3 + axis * 3;
		// (z + x) + y as retail; VC6 regroups the three-term sum.
		const LegoFloat projection =
			KeepFloatOrder(centerDelta[2] * direction[2] + centerDelta[0] * direction[0]) + centerDelta[1] * direction[1];
		const LegoFloat magnitude = AbsoluteFloat(projection);
		const LegoFloat separation = (p_sphere->m_radius + values[12 + axis]) - magnitude;
		if (separation < 0.0f) {
			return FALSE;
		}
		projections[axis] = projection;
		separations[axis] = separation;
		if (values[12 + axis] <= magnitude) {
			outsideMask |= 1 << (axis & 0x1f);
		}
	}

	CollisionContact* contact = &g_collisionServiceState->m_records[g_collisionServiceState->m_currentLinkCount];
	LegoFloat normalX;
	LegoFloat normalY;
	LegoFloat normalZ;
	LegoFloat penetration;
	if (outsideMask == 0 || outsideMask == 1 || outsideMask == 2 || outsideMask == 4) {
		axis = 0;
		if (outsideMask == 0) {
			if (separations[1] < separations[0]) {
				axis = 1;
				separations[0] = separations[1];
			}
			if (separations[0] > separations[2]) {
				axis = 2;
			}
		}
		else if (outsideMask == 2) {
			axis = 1;
		}
		else if (outsideMask == 4) {
			axis = 2;
		}

		const LegoFloat* direction = values + 3 + axis * 3;
		const LegoFloat orientation = projections[axis] > 0.0f ? -1.0f : 1.0f;
		normalX = orientation * direction[0];
		normalY = orientation * direction[1];
		normalZ = orientation * direction[2];
		penetration = separations[axis];
		contact->m_point.m_x = p_sphere->m_center.m_x + (p_sphere->m_radius - penetration) * normalX;
		contact->m_point.m_y = p_sphere->m_center.m_y + (p_sphere->m_radius - penetration) * normalY;
		contact->m_point.m_z = p_sphere->m_center.m_z + (p_sphere->m_radius - penetration) * normalZ;
	}
	else {
		LegoFloat closestX = 0.0f;
		LegoFloat closestY = 0.0f;
		LegoFloat closestZ = 0.0f;
		for (axis = 0; axis < 3; ++axis) {
			if ((outsideMask & (1 << (axis & 0x1f))) != 0) {
				const LegoFloat* direction = values + 3 + axis * 3;
				LegoFloat distance = p_sphere->m_radius - separations[axis];
				if (projections[axis] >= 0.0f) {
					distance = -distance;
				}
				closestX += distance * direction[0];
				closestY += distance * direction[1];
				closestZ += distance * direction[2];
			}
		}
		const LegoFloat distanceSquared = KeepFloatOrder(closestZ * closestZ + closestY * closestY) + closestX * closestX;
		// Retail compares with the record's squared radius (+0x10), not with
		// m_radius squared; a car's wheel spheres keep a smaller value there.
		if (p_sphere->m_radiusSquared < distanceSquared) {
			return FALSE;
		}
		const LegoFloat distance = (LegoFloat) sqrt(distanceSquared);
		const LegoFloat scale = 1.0f / distance;
		normalX = scale * closestX;
		normalY = scale * closestY;
		normalZ = scale * closestZ;
		penetration = p_sphere->m_radius - distance;
		contact->m_point.m_x = p_sphere->m_center.m_x + distance * normalX;
		contact->m_point.m_y = p_sphere->m_center.m_y + distance * normalY;
		contact->m_point.m_z = p_sphere->m_center.m_z + distance * normalZ;
	}

	contact->m_unk0x4a &= (LegoU16) ~2;
	contact->m_normal.m_x = normalX;
	contact->m_normal.m_y = normalY;
	contact->m_normal.m_z = normalZ;
	contact->m_separationAxis = contact->m_normal;
	contact->m_penetration = penetration;
	if (p_side != 0) {
		contact->m_point.m_x += penetration * contact->m_normal.m_x;
		contact->m_point.m_y += penetration * contact->m_normal.m_y;
		contact->m_point.m_z += penetration * contact->m_normal.m_z;
		contact->m_normal.m_x = -contact->m_normal.m_x;
		contact->m_normal.m_y = -contact->m_normal.m_y;
		contact->m_normal.m_z = -contact->m_normal.m_z;
		contact->m_separationAxis = contact->m_normal;
	}
	if (g_collisionServiceState->m_currentLinkCount < 0xff) {
		++g_collisionServiceState->m_currentLinkCount;
	}
	return TRUE;
}

// The dot product of two box axes or of an axis and the centre offset.
static inline LegoFloat DotBoxAxes(const Vector3* p_first, const Vector3* p_second)
{
	// (z + y) + x as retail; VC6 regroups the three-term sum differently at
	// different call sites.
	return KeepFloatOrder(p_first->m_z * p_second->m_z + p_first->m_y * p_second->m_y) + p_first->m_x * p_second->m_x;
}

// Stores p_secondAxis x p_firstAxis in p_axis, the direction of an edge
// pair, and returns the length of the centre offset projected on it.
static inline LegoFloat SetEdgePairAxis(
	Vector3* p_axis,
	const Vector3* p_firstAxis,
	const Vector3* p_secondAxis,
	const Vector3* p_centerDelta
)
{
	LegoFloat x = p_firstAxis->m_z * p_secondAxis->m_y - p_firstAxis->m_y * p_secondAxis->m_z;
	LegoFloat y = p_firstAxis->m_x * p_secondAxis->m_z - p_secondAxis->m_x * p_firstAxis->m_z;
	p_axis->m_z = p_secondAxis->m_x * p_firstAxis->m_y - p_firstAxis->m_x * p_secondAxis->m_y;
	p_axis->m_x = x;
	p_axis->m_y = y;
	return AbsoluteFloat(KeepFloatOrder(y * p_centerDelta->m_y + p_centerDelta->m_z * p_axis->m_z) + x * p_centerDelta->m_x);
}

// The separating-axis test of two oriented boxes (Gottschalk's OBB test).
// The fifteen candidate axes, written to p_axes in this order, are this
// box's three face axes, p_second's three, then the nine edge pairs
// p_second axis j x this box's axis i at index 6 + j * 3 + i. For each axis
// p_overlaps receives how far the two boxes' projections overlap (in units
// of the axis length); the test stops with FALSE at the first axis that
// separates them. rIJ below is |this axis I . p_second axis J|. The sums
// are pinned in retail's order with KeepFloatOrder (VC6 regroups them).
// STUB: LEGORACERS2 0x00505ae0
LegoBool32 CollisionBoxRecord::TestOrientedBoxAxes(
	const CollisionBoxRecord* p_second,
	Vector3* p_centerDelta,
	Vector3* p_axes,
	LegoFloat* p_overlaps
) const
{
	const Vector3* a = (const Vector3*) &m_values[3];
	const Vector3* b = (const Vector3*) &p_second->m_values[3];
	const LegoFloat* extentA = &m_values[12];
	const LegoFloat* extentB = &p_second->m_values[12];
	Vector3* axis = p_axes;
	LegoFloat* overlap = p_overlaps;

	*p_centerDelta = *(const Vector3*) &p_second->m_values[0];
	p_centerDelta->m_x -= m_values[0];
	p_centerDelta->m_y -= m_values[1];
	p_centerDelta->m_z -= m_values[2];

	// This box's face axes.
	LegoFloat r00 = AbsoluteFloat(DotBoxAxes(&a[0], &b[0]));
	LegoFloat r01 = AbsoluteFloat(DotBoxAxes(&a[0], &b[1]));
	LegoFloat r02 = AbsoluteFloat(DotBoxAxes(&a[0], &b[2]));
	*axis = a[0];
	*overlap = KeepFloatOrder(KeepFloatOrder(KeepFloatOrder(r02 * extentB[2] + r01 * extentB[1]) + r00 * extentB[0]) + extentA[0]) -
			   AbsoluteFloat(DotBoxAxes(axis, p_centerDelta));
	if (*overlap < 0.0f) {
		return FALSE;
	}
	axis++;
	overlap++;
	LegoFloat r10 = AbsoluteFloat(DotBoxAxes(&a[1], &b[0]));
	LegoFloat r11 = AbsoluteFloat(DotBoxAxes(&a[1], &b[1]));
	LegoFloat r12 = AbsoluteFloat(DotBoxAxes(&a[1], &b[2]));
	*axis = a[1];
	*overlap = KeepFloatOrder(KeepFloatOrder(KeepFloatOrder(r12 * extentB[2] + r11 * extentB[1]) + r10 * extentB[0]) + extentA[1]) -
			   AbsoluteFloat(DotBoxAxes(axis, p_centerDelta));
	if (*overlap < 0.0f) {
		return FALSE;
	}
	axis++;
	overlap++;
	LegoFloat r20 = AbsoluteFloat(DotBoxAxes(&a[2], &b[0]));
	LegoFloat r21 = AbsoluteFloat(DotBoxAxes(&a[2], &b[1]));
	LegoFloat r22 = AbsoluteFloat(DotBoxAxes(&a[2], &b[2]));
	*axis = a[2];
	*overlap = KeepFloatOrder(KeepFloatOrder(KeepFloatOrder(r22 * extentB[2] + r21 * extentB[1]) + r20 * extentB[0]) + extentA[2]) -
			   AbsoluteFloat(DotBoxAxes(axis, p_centerDelta));
	if (*overlap < 0.0f) {
		return FALSE;
	}

	// p_second's face axes.
	axis++;
	overlap++;
	*axis = b[0];
	*overlap = KeepFloatOrder(KeepFloatOrder(KeepFloatOrder(r00 * extentA[0] + r20 * extentA[2]) + r10 * extentA[1]) + extentB[0]) -
			   AbsoluteFloat(DotBoxAxes(axis, p_centerDelta));
	if (*overlap < 0.0f) {
		return FALSE;
	}
	axis++;
	overlap++;
	*axis = b[1];
	*overlap = KeepFloatOrder(KeepFloatOrder(KeepFloatOrder(r01 * extentA[0] + r21 * extentA[2]) + r11 * extentA[1]) + extentB[1]) -
			   AbsoluteFloat(DotBoxAxes(axis, p_centerDelta));
	if (*overlap < 0.0f) {
		return FALSE;
	}
	axis++;
	overlap++;
	*axis = b[2];
	*overlap = KeepFloatOrder(KeepFloatOrder(KeepFloatOrder(r02 * extentA[0] + r22 * extentA[2]) + r12 * extentA[1]) + extentB[2]) -
			   AbsoluteFloat(DotBoxAxes(axis, p_centerDelta));
	if (*overlap < 0.0f) {
		return FALSE;
	}

	// Edge pairs with p_second's axis 0.
	LegoFloat distance;
	axis++;
	overlap++;
	distance = SetEdgePairAxis(axis, &a[0], &b[0], p_centerDelta);
	*overlap = KeepFloatOrder(r01 * extentB[2] + r02 * extentB[1]) + KeepFloatOrder(r10 * extentA[2] + r20 * extentA[1]) - distance;
	if (*overlap < 0.0f) {
		return FALSE;
	}
	axis++;
	overlap++;
	distance = SetEdgePairAxis(axis, &a[1], &b[0], p_centerDelta);
	*overlap = KeepFloatOrder(r11 * extentB[2] + r12 * extentB[1]) + KeepFloatOrder(r20 * extentA[0] + r00 * extentA[2]) - distance;
	if (*overlap < 0.0f) {
		return FALSE;
	}
	axis++;
	overlap++;
	distance = SetEdgePairAxis(axis, &a[2], &b[0], p_centerDelta);
	*overlap = KeepFloatOrder(r10 * extentA[0] + r00 * extentA[1]) + KeepFloatOrder(r21 * extentB[2] + r22 * extentB[1]) - distance;
	if (*overlap < 0.0f) {
		return FALSE;
	}

	// Edge pairs with p_second's axis 1.
	axis++;
	overlap++;
	distance = SetEdgePairAxis(axis, &a[0], &b[1], p_centerDelta);
	*overlap = KeepFloatOrder(r00 * extentB[2] + r02 * extentB[0]) + KeepFloatOrder(r11 * extentA[2] + r21 * extentA[1]) - distance;
	if (*overlap < 0.0f) {
		return FALSE;
	}
	axis++;
	overlap++;
	distance = SetEdgePairAxis(axis, &a[1], &b[1], p_centerDelta);
	*overlap = KeepFloatOrder(r10 * extentB[2] + r12 * extentB[0]) + KeepFloatOrder(r21 * extentA[0] + r01 * extentA[2]) - distance;
	if (*overlap < 0.0f) {
		return FALSE;
	}
	axis++;
	overlap++;
	distance = SetEdgePairAxis(axis, &a[2], &b[1], p_centerDelta);
	*overlap = KeepFloatOrder(r11 * extentA[0] + r01 * extentA[1]) + KeepFloatOrder(r20 * extentB[2] + r22 * extentB[0]) - distance;
	if (*overlap < 0.0f) {
		return FALSE;
	}

	// Edge pairs with p_second's axis 2.
	axis++;
	overlap++;
	distance = SetEdgePairAxis(axis, &a[0], &b[2], p_centerDelta);
	*overlap = KeepFloatOrder(r00 * extentB[1] + r01 * extentB[0]) + KeepFloatOrder(r12 * extentA[2] + r22 * extentA[1]) - distance;
	if (*overlap < 0.0f) {
		return FALSE;
	}
	axis++;
	overlap++;
	distance = SetEdgePairAxis(axis, &a[1], &b[2], p_centerDelta);
	*overlap = KeepFloatOrder(r10 * extentB[1] + r11 * extentB[0]) + KeepFloatOrder(r22 * extentA[0] + r02 * extentA[2]) - distance;
	if (*overlap < 0.0f) {
		return FALSE;
	}
	axis++;
	overlap++;
	distance = SetEdgePairAxis(axis, &a[2], &b[2], p_centerDelta);
	*overlap = KeepFloatOrder(r12 * extentA[0] + r02 * extentA[1]) + KeepFloatOrder(r20 * extentB[1] + r21 * extentB[0]) - distance;
	if (*overlap < 0.0f) {
		return FALSE;
	}
	return TRUE;
}

// STUB: LEGORACERS2 0x00506580
LegoBool32 CollisionBoxRecord::SelectMinimumBoxAxis(
	const CollisionBoxRecord* p_second,
	Vector3* p_centerDelta,
	Vector3* p_axis,
	LegoFloat* p_penetration,
	LegoS32* p_axisIndex
) const
{
	Vector3 axes[15];
	LegoFloat overlaps[15];
	if (TestOrientedBoxAxes(p_second, p_centerDelta, axes, overlaps) == FALSE) {
		return FALSE;
	}
	// Retail keeps the running minimum in *p_penetration and the chosen
	// axis's length for the normalization below (1 when no axis is usable).
	LegoFloat bestLength = 1.0f;
	*p_penetration = 1000000.0f;
	for (LegoS32 i = 0; i < 15; ++i) {
		// (x * x + z * z) + y * y as retail; VC6 regroups the three-term sum.
		const LegoFloat lengthSquared =
			KeepFloatOrder(axes[i].m_x * axes[i].m_x + axes[i].m_z * axes[i].m_z) + axes[i].m_y * axes[i].m_y;
		if (lengthSquared >= 0.0000001f) {
			const LegoFloat length = (LegoFloat) sqrt(lengthSquared);
			overlaps[i] = overlaps[i] / length;
			if (overlaps[i] < *p_penetration) {
				*p_penetration = overlaps[i];
				*p_axisIndex = i;
				bestLength = length;
			}
		}
	}
	*p_axis = axes[*p_axisIndex];
	const LegoFloat inverseLength = 1.0f / bestLength;
	p_axis->m_x = inverseLength * p_axis->m_x;
	p_axis->m_y = inverseLength * p_axis->m_y;
	p_axis->m_z = inverseLength * p_axis->m_z;
	if (p_axis->m_z * p_centerDelta->m_z + p_axis->m_y * p_centerDelta->m_y + p_axis->m_x * p_centerDelta->m_x > 0.0f) {
		p_axis->m_x = p_axis->m_x * -1.0f;
		p_axis->m_y = p_axis->m_y * -1.0f;
		p_axis->m_z = p_axis->m_z * -1.0f;
	}
	return TRUE;
}

// Records the contact of two overlapping boxes along the axis that
// separates them least (TestOrientedBoxAxes' order). For a face of this box
// the contact point is p_other's deepest corner moved back by the
// penetration, for a face of p_other it is this box's deepest corner. For
// an edge pair it is the point on this box's edge line nearest to p_other's
// edge line (the edge line crossing the plane through p_other's edge and
// the normal); parallel edges record no contact and return FALSE.
// STUB: LEGORACERS2 0x005066f0
LegoBool32 CollisionBoxRecord::TestBoxAgainstBoxRecord(const CollisionBoxRecord* p_other) const
{
	LegoFloat planeX;
	Vector3 centerDelta;
	Vector3 normal;
	LegoFloat penetration;
	LegoS32 axisIndex;
	if (SelectMinimumBoxAxis(p_other, &centerDelta, &normal, &penetration, &axisIndex) == 0) {
		return FALSE;
	}
	CollisionContact* contact = &g_collisionServiceState->m_records[g_collisionServiceState->m_currentLinkCount];
	switch (axisIndex) {
	case 0:
	case 1:
	case 2:
		p_other->GetOpposingBoxSupportPoint(&normal, &contact->m_point);
		contact->m_unk0x4a &= (LegoU16) ~2;
		contact->m_normal = normal;
		contact->m_separationAxis = normal;
		contact->m_penetration = penetration;
		contact->m_point.m_x += contact->m_normal.m_x * -penetration;
		contact->m_point.m_y += contact->m_normal.m_y * -penetration;
		contact->m_point.m_z += -penetration * contact->m_normal.m_z;
		break;
	case 3:
	case 4:
	case 5:
		GetBoxSupportPoint(&normal, &contact->m_point);
		contact->m_unk0x4a &= (LegoU16) ~2;
		contact->m_normal = normal;
		contact->m_separationAxis = normal;
		contact->m_penetration = penetration;
		break;
	default: {
		LegoS32 otherAxisIndex = (axisIndex - 6) / 3;
		LegoFloat planeY;
		LegoS32 axisIndexA = axisIndex - 6 - 3 * otherAxisIndex;
		LegoFloat denominator;
		Vector3 point;
		Vector3 otherPoint;
		contact->m_unk0x4a &= (LegoU16) ~2;
		contact->m_normal = normal;
		contact->m_separationAxis = normal;
		contact->m_penetration = penetration;
		GetBoxSupportPoint(&contact->m_normal, &point);
		p_other->GetOpposingBoxSupportPoint(&contact->m_normal, &otherPoint);

		// The normal of the plane through p_other's edge and the contact normal.
		const Vector3* otherAxis = (const Vector3*) &p_other->m_values[3 + otherAxisIndex * 3];
		const Vector3* n = &contact->m_normal;
		LegoFloat planeZ = otherAxis->m_y * n->m_x - otherAxis->m_x * n->m_y;
		planeX = n->m_y * otherAxis->m_z - n->m_z * otherAxis->m_y;
		planeY = n->m_z * otherAxis->m_x - otherAxis->m_z * n->m_x;
		const Vector3* axis = (const Vector3*) &m_values[3 + axisIndexA * 3];
		denominator = axis->m_y * planeY + axis->m_z * planeZ + planeX * axis->m_x;
		if (AbsoluteFloat(denominator) < 0.0000001f) {
			return FALSE;
		}
		contact->m_point = point;
		LegoFloat distance = ((otherPoint.m_x * planeX + (planeY * otherPoint.m_y + planeZ * otherPoint.m_z)) -
							  (point.m_x * planeX + (point.m_y * planeY + planeZ * point.m_z))) /
							 denominator;
		contact->m_point.m_x += axis->m_x * distance;
		contact->m_point.m_y += distance * axis->m_y;
		contact->m_point.m_z += axis->m_z * distance;
		break;
	}
	}
	if (g_collisionServiceState->m_currentLinkCount < 0xff) {
		++g_collisionServiceState->m_currentLinkCount;
	}
	return TRUE;
}

// STUB: LEGORACERS2 0x005069e0
void CollisionBoxRecord::BuildBoxBoundingSphere(CollisionSphereRecord* p_sphere) const
{
	const LegoFloat* values = m_values;
	p_sphere->m_center.m_x = values[0];
	p_sphere->m_center.m_y = values[1];
	p_sphere->m_center.m_z = values[2];
	p_sphere->m_radius = (LegoFloat) sqrt(values[12] * values[12] + values[13] * values[13] + values[14] * values[14]);
}

// How far along p_direction from p_point the box's nearest face facing it
// lies (0 when behind the point or when no face faces it).
// STUB: LEGORACERS2 0x00506cf0
LegoFloat CollisionBoxRecord::GetBoxRayDepth(const Vector3* p_point, const Vector3* p_direction) const
{
	const LegoFloat* values = m_values;
	LegoFloat nearest = 10000000.0f;
	LegoBool32 found = FALSE;
	for (LegoS32 axis = 0; axis < 3; axis++) {
		Vector3 face;
		face.m_x = values[3 + axis * 3];
		face.m_y = values[4 + axis * 3];
		face.m_z = values[5 + axis * 3];
		// The sums keep retail's grouping (VC6 regroups three-term sums).
		if (KeepFloatOrder(face.m_z * p_direction->m_z + face.m_x * p_direction->m_x) + face.m_y * p_direction->m_y > 0.0f) {
			face.m_x *= -1.0f;
			face.m_y *= -1.0f;
			face.m_z *= -1.0f;
		}
		LegoFloat x = p_point->m_x - values[0];
		LegoFloat y = p_point->m_y - values[1];
		LegoFloat z = p_point->m_z - values[2];
		LegoFloat facing = KeepFloatOrder(face.m_z * p_direction->m_z + face.m_x * p_direction->m_x) + face.m_y * p_direction->m_y;
		if (facing > -0.000001f) {
			continue;
		}
		LegoFloat distance = (-values[12 + axis] - (KeepFloatOrder(z * face.m_z + y * face.m_y) + x * face.m_x)) / facing;
		if (distance < nearest) {
			nearest = distance;
			found = TRUE;
		}
	}
	if (found == FALSE) {
		return 0.0f;
	}
	if (nearest < 0.0f) {
		return 0.0f;
	}
	return nearest;
}

// Finishes an edge contact for a box: the normal is the reverse of the two
// triangles' normals summed (of the two vertices' normals when the edge has
// no triangles), the depth that of the box along it. Without a box there is
// no contact.
// STUB: LEGORACERS2 0x005071c0
LegoBool32 __fastcall FinishMeshEdgeContact(
	const CollisionSphereEdgeKey* p_edge,
	void*,
	const CollisionBoxRecord* p_box,
	CollisionContact* p_contact
)
{
	if (p_box == NULL) {
		return FALSE;
	}
	Vector3* normal = &p_contact->m_normal;
	if (p_edge->m_secondTriangle != NULL && p_edge->m_firstTriangle != NULL) {
		*normal = p_edge->m_firstTriangle->m_normal;
		normal->m_x = p_edge->m_secondTriangle->m_normal.m_x + normal->m_x;
		normal->m_y = p_edge->m_secondTriangle->m_normal.m_y + normal->m_y;
		normal->m_z = p_edge->m_secondTriangle->m_normal.m_z + normal->m_z;
	}
	else {
		*normal = ((const CollisionVertex*) p_edge->m_first)->m_normal;
		const Vector3* second = &((const CollisionVertex*) p_edge->m_second)->m_normal;
		normal->m_x = normal->m_x + second->m_x;
		normal->m_y = second->m_y + normal->m_y;
		normal->m_z = second->m_z + normal->m_z;
	}
	LegoFloat length =
		(LegoFloat) sqrt(KeepFloatOrder(normal->m_x * normal->m_x + normal->m_y * normal->m_y) + normal->m_z * normal->m_z);
	if (length < 0.0001f) {
		return FALSE;
	}
	LegoFloat scale = 1.0f / length;
	normal->m_x = scale * normal->m_x;
	normal->m_y = scale * normal->m_y;
	normal->m_z = scale * normal->m_z;
	normal->m_x *= -1.0f;
	normal->m_y *= -1.0f;
	normal->m_z *= -1.0f;
	p_contact->m_separationAxis = *normal;
	p_contact->m_penetration = p_box->GetBoxRayDepth(&p_contact->m_point, normal);
	return TRUE;
}

// STUB: LEGORACERS2 0x00508520
void StaticSpatialGrid::CollectGridCollisionCandidates(SpatialIndexLink* p_link)
{
	// The dynamic link's grid range is scratch space here; the cells are
	// found the way StaticSpatialGrid::Insert files the static links.
	const LegoFloat inverseCellSize = m_inverseCellSize;
	p_link->m_gridMinX = RoundGridCoordinate((p_link->m_minX - m_origin.m_x) * inverseCellSize - 0.5f);
	p_link->m_gridMinZ = RoundGridCoordinate((p_link->m_minZ - m_origin.m_z) * inverseCellSize - 0.5f);
	p_link->m_gridMaxX = RoundGridCoordinate((p_link->m_maxX - m_origin.m_x) * inverseCellSize + 0.5f);
	p_link->m_gridMaxZ = RoundGridCoordinate((p_link->m_maxZ - m_origin.m_z) * inverseCellSize + 0.5f);
	if (p_link->m_gridMinX < 0) {
		p_link->m_gridMinX = 0;
	}
	if (p_link->m_gridMinZ < 0) {
		p_link->m_gridMinZ = 0;
	}
	if (p_link->m_gridMaxX >= m_size) {
		p_link->m_gridMaxX = m_size - 1;
	}
	if (p_link->m_gridMaxZ >= m_size) {
		p_link->m_gridMaxZ = m_size - 1;
	}

	LegoS32 visitedCount = 0;
	for (LegoS32 x = p_link->m_gridMinX; x < p_link->m_gridMaxX; ++x) {
		for (LegoS32 z = p_link->m_gridMinZ; z < p_link->m_gridMaxZ; ++z) {
			SpatialGridCell* cell = GetCell(x, z);
			for (SpatialSlotNode* node = cell->m_head; node != NULL; node = node->m_next) {
				SpatialIndexLink* candidate = (SpatialIndexLink*) node->m_value;
				LegoS32 i = 0;
				while (i < visitedCount && g_collisionQueryVisitedLinks[i] != candidate->m_index) {
					++i;
				}
				if (i == visitedCount) {
					++visitedCount;
					g_collisionQueryVisitedLinks[i] = candidate->m_index;
					if (visitedCount >= 0x200) {
						return;
					}
					((CollisionPairQueryState*) g_collisionServiceState)->TryRecordCollisionPair(p_link->m_proxy, candidate->m_proxy);
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x005088b0
void StaticSpatialGrid::PrepareQuery(DynamicSpatialIndex* p_dynamicIndex)
{
	for (SpatialSlotNode* node = p_dynamicIndex->m_axes[0].m_head; node != NULL; node = node->m_next) {
		SpatialIndexLink* link = (SpatialIndexLink*) node->m_value;
		if (link->m_filter != -1 && link->m_filter != -2 && link->m_filter != -3) {
			CollectGridCollisionCandidates(link);
		}
	}
}

// STUB: LEGORACERS2 0x00508a10
LegoBool32 CollisionPairQueryState::TryRecordCollisionPair(CollisionProxy* p_first, CollisionProxy* p_second)
{
	m_firstProxy = p_first;
	m_secondProxy = p_second;
	m_unk0x4c6c = 0;

	CollisionContact* contact = &m_records[m_currentLinkCount];
	if (p_first->m_indexLink.m_filter == -3 || p_second->m_indexLink.m_filter == -3) {
		contact->m_point.m_x = 0.0f;
		contact->m_point.m_y = 0.0f;
		contact->m_point.m_z = 0.0f;
		contact->m_normal.m_x = 0.0f;
		contact->m_normal.m_y = 1.0f;
		contact->m_normal.m_z = 0.0f;
		contact->m_separationAxis.m_x = 0.0f;
		contact->m_separationAxis.m_y = 1.0f;
		contact->m_separationAxis.m_z = 0.0f;
		contact->m_penetration = 0.0f;
		contact->m_first = (GameLifecycleComponent*) p_first->m_tag;
		contact->m_second = (GameLifecycleComponent*) p_second->m_tag;
		if (m_currentLinkCount < 0xff) {
			++m_currentLinkCount;
		}
		return TRUE;
	}

	if ((LegoS32) p_first->m_complexity < (LegoS32) p_second->m_complexity) {
		m_firstProxy = p_second;
		m_secondProxy = p_first;
	}
	p_first = m_firstProxy;
	p_second = m_secondProxy;

	m_firstTransform.m_position.m_x = p_second->m_position.m_x - p_first->m_position.m_x;
	m_firstTransform.m_position.m_y = p_second->m_position.m_y - p_first->m_position.m_y;
	m_firstTransform.m_position.m_z = p_second->m_position.m_z - p_first->m_position.m_z;
	m_firstTransform.m_position.FUN_004a4e50(&p_first->m_rotation);
	m_firstTransform.m_rotation.FUN_004a4f00(&p_first->m_rotation, &p_second->m_rotation);

	const LegoS32 oldCount = m_currentLinkCount;
	CollisionModelView* firstModel = p_first->m_model;
	CollisionModelView* secondModel = p_second->m_model;
	LegoBool32 intersects;
	if ((p_second->m_transformIndex & 0x80000000U) == 0) {
		g_collisionQueryFirstPosition = &p_first->m_position;
		g_collisionQuerySecondPosition = &p_second->m_position;
		g_collisionQueryFirstProxy = p_first;
		g_collisionQuerySecondProxy = p_second;
		intersects = ((CollisionGeometryView*) ((LegoU8*) firstModel + sizeof(LegoU32)))->TestCollisionGeometryPair((const CollisionGeometryView*) ((const LegoU8*) secondModel + sizeof(LegoU32)));
		g_collisionQueryFirstProxy = NULL;
		g_collisionQuerySecondProxy = NULL;
	}
	else {
		intersects = this->TryAppendBoxContact(
			(const CollisionGeometryView*) ((const LegoU8*) firstModel + sizeof(LegoU32)),
			(const CollisionBoxRecord*) secondModel->m_unk0x10
		);
	}
	if (intersects == FALSE) {
		return FALSE;
	}

	for (LegoS32 i = oldCount; i < m_currentLinkCount; ++i) {
		contact = &m_records[i];
		contact->m_first = (GameLifecycleComponent*) p_first->m_tag;
		contact->m_second = (GameLifecycleComponent*) p_second->m_tag;
		contact->m_point.FUN_004a4e00(&p_first->m_rotation);
		contact->m_normal.FUN_004a4e00(&p_first->m_rotation);
		contact->m_separationAxis.FUN_004a4e00(&p_first->m_rotation);
	}
	return TRUE;
}

// STUB: LEGORACERS2 0x00508ca0
LegoBool32 CollisionPairQueryState::TryAppendBoxContact(
	const CollisionGeometryView* p_geometry,
	const CollisionBoxRecord* p_record
)
{
	if (m_currentLinkCount >= 0xff) {
		return FALSE;
	}

	CollisionContact* contact = &m_records[m_currentLinkCount];
	CollisionBoxRecord transformed = *p_record;
	CollisionModelTransform* transform = &m_firstTransform;
	Vector3* center = (Vector3*) &transformed.m_values[0];
	center->FUN_004a4e00(&transform->m_rotation);
	center->m_x += transform->m_position.m_x;
	center->m_y += transform->m_position.m_y;
	center->m_z += transform->m_position.m_z;
	((Vector3*) &transformed.m_values[3])->FUN_004a4e00(&transform->m_rotation);
	((Vector3*) &transformed.m_values[6])->FUN_004a4e00(&transform->m_rotation);
	((Vector3*) &transformed.m_values[9])->FUN_004a4e00(&transform->m_rotation);
	if (((CollisionGeometryView*) p_geometry)->TestGeometryBoxContact(&transformed, contact) == FALSE) {
		return FALSE;
	}
	++m_currentLinkCount;
	return TRUE;
}

// STUB: LEGORACERS2 0x00509600
LegoBool32 CollisionSphereRecord::AppendSphereSphereContact(const CollisionSphereRecord* p_second) const
{
	const LegoFloat deltaX = m_center.m_x - p_second->m_center.m_x;
	const LegoFloat deltaY = m_center.m_y - p_second->m_center.m_y;
	const LegoFloat deltaZ = m_center.m_z - p_second->m_center.m_z;
	// (x * x + y * y) + z * z as retail; VC6 regroups the three-term sum.
	const LegoFloat distanceSquared = KeepFloatOrder(deltaX * deltaX + deltaY * deltaY) + deltaZ * deltaZ;
	const LegoFloat radius = p_second->m_radius + m_radius;
	if (radius * radius < distanceSquared || distanceSquared < 0.000001f) {
		return FALSE;
	}

	CollisionPairQueryState* state = g_collisionServiceState;
	CollisionContact* contact = &state->m_records[state->m_currentLinkCount];
	contact->m_unk0x4a &= (LegoU16) ~2;
	const LegoFloat inverseDistance = 1.0f / (LegoFloat) sqrt(distanceSquared);
	contact->m_normal.m_x = inverseDistance * deltaX;
	contact->m_normal.m_y = inverseDistance * deltaY;
	contact->m_normal.m_z = inverseDistance * deltaZ;
	contact->m_separationAxis = contact->m_normal;
	contact->m_penetration = radius - (LegoFloat) sqrt(distanceSquared);
	contact->m_point.m_x = m_center.m_x - m_radius * contact->m_normal.m_x;
	contact->m_point.m_y = m_center.m_y - m_radius * contact->m_normal.m_y;
	contact->m_point.m_z = m_center.m_z - m_radius * contact->m_normal.m_z;
	if (state->m_currentLinkCount < 0xff) {
		++state->m_currentLinkCount;
	}
	return TRUE;
}

// STUB: LEGORACERS2 0x00509760
LegoBool32 CollisionSphereRecord::IntersectRayWithCollisionSphere(
	const Vector3* p_start,
	const Vector3* p_delta,
	CollisionContact* p_result
) const
{
	LegoFloat x = p_start->m_x - m_center.m_x;
	LegoFloat y = p_start->m_y - m_center.m_y;
	LegoFloat z = p_start->m_z - m_center.m_z;
	LegoFloat a = p_delta->m_z * p_delta->m_z + p_delta->m_y * p_delta->m_y + p_delta->m_x * p_delta->m_x;
	// (z + x) + y as retail; VC6 regroups the three-term sum.
	LegoFloat b = KeepFloatOrder(z * p_delta->m_z + x * p_delta->m_x) + y * p_delta->m_y;
	b += b;
	LegoFloat radiusSquared = m_radiusSquared;
	LegoFloat discriminant = b * b - ((x * x + y * y + z * z) - radiusSquared) * a * 4.0f;
	if (discriminant >= 0.0f) {
		LegoFloat distance = (-b - (LegoFloat) sqrt(discriminant)) / (a + a);
		if (distance <= p_result->m_penetration && distance >= 0.0f) {
			p_result->m_unk0x4a &= 0xfffd;
			p_result->m_penetration = distance;
			p_result->m_point.m_x = distance * p_delta->m_x + p_start->m_x;
			p_result->m_point.m_y = distance * p_delta->m_y + p_start->m_y;
			p_result->m_point.m_z = distance * p_delta->m_z + p_start->m_z;
			p_result->m_normal = p_result->m_point;
			p_result->m_normal.m_x -= m_center.m_x;
			p_result->m_normal.m_y -= m_center.m_y;
			p_result->m_normal.m_z -= m_center.m_z;
			LegoFloat inverseRadius = 1.0f / m_radius;
			p_result->m_normal.m_x *= inverseRadius;
			p_result->m_normal.m_y *= inverseRadius;
			p_result->m_normal.m_z *= inverseRadius;
			p_result->m_separationAxis = p_result->m_normal;
			return TRUE;
		}
	}
	return FALSE;
}

// How far the sphere reaches along p_direction from p_point: the nearer
// of the two crossings of the line (each at least 0), 0 when it misses.
// STUB: LEGORACERS2 0x00509920
LegoFloat CollisionSphereRecord::GetSphereRayDepth(const Vector3* p_point, const Vector3* p_direction) const
{
	LegoFloat x = m_center.m_x - p_point->m_x;
	LegoFloat y = m_center.m_y - p_point->m_y;
	LegoFloat z = m_center.m_z - p_point->m_z;
	LegoFloat a = p_direction->m_x * p_direction->m_x + p_direction->m_y * p_direction->m_y +
				  p_direction->m_z * p_direction->m_z;
	// (z + x) + y in both sums as retail; VC6 regroups three-term sums.
	LegoFloat b = KeepFloatOrder(z * p_direction->m_z + x * p_direction->m_x) + y * p_direction->m_y;
	b += b;
	LegoFloat lengthSquared = KeepFloatOrder(z * z + x * x) + y * y;
	LegoFloat discriminant = b * b - (lengthSquared - m_radiusSquared) * a * 4.0f;
	if (discriminant < 0.0f) {
		return 0.0f;
	}
	LegoFloat root = (LegoFloat) sqrt(discriminant);
	LegoFloat nearT = (-b - root) / (a + a);
	LegoFloat farT = (root - b) / (a + a);
	if (nearT < 0.0f) {
		nearT = 0.0f;
	}
	if (farT < 0.0f) {
		farT = 0.0f;
	}
	if (farT < nearT) {
		return farT;
	}
	return nearT;
}

// FUNCTION: LEGORACERS2 0x00509a40
void CollisionSphereRecord::TransformCollisionSphereRecord(const CollisionModelTransform* p_transform)
{
	Vector3* center = &m_center;
	center->FUN_004a4e00(&p_transform->m_rotation);
	center->m_x += p_transform->m_position.m_x;
	center->m_y += p_transform->m_position.m_y;
	center->m_z += p_transform->m_position.m_z;
}

// The cross product used by the ray/triangle edge tests: (corner - point) x
// (other corner - corner). With the triangles' winding it points along the
// normal while the point is inside the edge; the reverse order rejected every
// point inside a triangle. Retail copies both corners and turns the copies
// into the edge and the offset in place.
static inline void CrossRayTriangleEdge(
	Vector3* p_cross,
	const Vector3* p_corner,
	const Vector3* p_next,
	const Vector3* p_point
)
{
	Vector3 edge = *p_next;
	Vector3 offset = *p_corner;
	edge.m_x = edge.m_x - offset.m_x;
	edge.m_y = edge.m_y - offset.m_y;
	edge.m_z = edge.m_z - offset.m_z;
	offset.m_x = offset.m_x - p_point->m_x;
	offset.m_y = offset.m_y - p_point->m_y;
	offset.m_z = offset.m_z - p_point->m_z;
	p_cross->m_z = edge.m_y * offset.m_x - offset.m_y * edge.m_x;
	p_cross->m_x = edge.m_z * offset.m_y - edge.m_y * offset.m_z;
	p_cross->m_y = offset.m_z * edge.m_x - edge.m_z * offset.m_x;
}

// STUB: LEGORACERS2 0x0050bfd0
LegoBool32 CollisionTriangleRecord::IntersectRayWithCollisionTriangle(
	const Vector3* p_origin,
	const Vector3* p_direction,
	CollisionContact* p_contact
) const
{
	const Vector3* normal = &m_normal;
	LegoFloat distance = m_planeDistance - (normal->m_z * p_origin->m_z + normal->m_y * p_origin->m_y +
											 p_origin->m_x * normal->m_x);
	if (distance > 0.0000001f) {
		return FALSE;
	}
	const LegoFloat directionSide = normal->m_z * p_direction->m_z + normal->m_y * p_direction->m_y +
									p_direction->m_x * normal->m_x;
	if (directionSide > -0.0000001f) {
		return FALSE;
	}
	distance = distance / directionSide;
	if (distance > p_contact->m_penetration || distance < 0.0f) {
		return FALSE;
	}
	Vector3 point = *p_origin;
	point.m_x = distance * p_direction->m_x + point.m_x;
	point.m_y = distance * p_direction->m_y + point.m_y;
	point.m_z = distance * p_direction->m_z + point.m_z;

	// The point must lie on the inner side of all three edges. Retail writes
	// the third test's dot product as an out-of-line call.
	Vector3 cross;
	CrossRayTriangleEdge(&cross, m_vertices[0], m_vertices[1], &point);
	if (cross.m_z * normal->m_z + cross.m_y * normal->m_y + cross.m_x * normal->m_x < -0.0000001f) {
		return FALSE;
	}
	CrossRayTriangleEdge(&cross, m_vertices[1], m_vertices[2], &point);
	if (cross.m_z * normal->m_z + cross.m_y * normal->m_y + cross.m_x * normal->m_x < -0.0000001f) {
		return FALSE;
	}
	CrossRayTriangleEdge(&cross, m_vertices[2], m_vertices[0], &point);
	if (normal->Dot(&cross) < -0.0000001f) {
		return FALSE;
	}

	p_contact->m_penetration = distance;
	p_contact->m_normal = *normal;
	p_contact->m_unk0x4a |= 2;
	p_contact->m_point = point;
	{
		const LegoS32 byteOffset =
			(LegoS32) ((const LegoU8*) this - (const LegoU8*) g_collisionTriangleArrayBase);
		const LegoS32 triangleIndex = byteOffset / (LegoS32) sizeof(CollisionTriangleRecord);
		const LegoU16 flags = p_contact->m_unk0x4a & 3;
		p_contact->m_unk0x4a = (LegoU16) (triangleIndex * 4 | flags);
	}
	p_contact->m_separationAxis = *normal;
	return TRUE;
}
