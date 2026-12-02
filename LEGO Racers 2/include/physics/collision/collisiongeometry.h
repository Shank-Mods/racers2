#ifndef LR2_COLLISIONGEOMETRY_H
#define LR2_COLLISIONGEOMETRY_H

#include "physics/collision/collisionqueries.h"

struct CollisionBoxRecord;
struct CollisionSphereRecord;
struct CollisionContact;
struct CollisionGeometryView {
	LegoBool32 TestGeometryBoxContact(const CollisionBoxRecord* p_box, CollisionContact* p_contact);
	LegoBool32 TestCollisionGeometryAgainstSphere(const CollisionSphereRecord* p_sphere);
	LegoBool32 TestCollisionGeometryAgainstBox(const CollisionBoxRecord* p_box);
	LegoBool32 TestCollisionGeometryPair(const CollisionGeometryView* p_other);
	LegoBool32 IntersectSegment(const Vector3*, const Vector3*, CollisionQueryResult*);
	LegoU32 m_unk0x00;
	void* m_unk0x04;
	const LegoFloat* m_sphereRecords; // 0x08: 5 floats per record
	const LegoFloat* m_boxRecords;    // 0x0c: 15 floats per record
	LegoS32 m_sphereCount;            // 0x10
	LegoS32 m_boxCount;               // 0x14
	LegoU32 m_unk0x18;
};
DECOMP_STATIC_ASSERT(offsetof(CollisionGeometryView, m_sphereRecords) == 0x08);
DECOMP_STATIC_ASSERT(offsetof(CollisionGeometryView, m_boxRecords) == 0x0c);
DECOMP_STATIC_ASSERT(offsetof(CollisionGeometryView, m_sphereCount) == 0x10);
DECOMP_STATIC_ASSERT(offsetof(CollisionGeometryView, m_boxCount) == 0x14);

struct CollisionContact;
struct CollisionModelTransform;
struct CollisionSphereRecord {
	void TransformCollisionSphereRecord(const CollisionModelTransform* p_transform);
	LegoBool32 IntersectRayWithCollisionSphere(
		const Vector3* p_start,
		const Vector3* p_delta,
		CollisionContact* p_result
	) const;
	LegoBool32 AppendSphereSphereContact(const CollisionSphereRecord* p_second) const;
	LegoFloat GetSphereRayDepth(const Vector3* p_point, const Vector3* p_direction) const;
	Vector3 m_center;
	LegoFloat m_radius;
	LegoFloat m_radiusSquared; // 0x10
};
DECOMP_SIZE_ASSERT(CollisionSphereRecord, 0x14);

struct CollisionBoxRecord {
	void GetBoxSupportPoint(const Vector3* p_direction, Vector3* p_point) const;
	LegoBool32 SelectMinimumBoxAxis(
		const CollisionBoxRecord* p_second,
		Vector3* p_centerDelta,
		Vector3* p_axis,
		LegoFloat* p_penetration,
		LegoS32* p_axisIndex
	) const;
	LegoBool32 TestOrientedBoxAxes(
		const CollisionBoxRecord* p_second,
		Vector3* p_centerDelta,
		Vector3* p_axes,
		LegoFloat* p_overlaps
	) const;
	void BuildBoxBoundingSphere(CollisionSphereRecord* p_sphere) const;
	LegoBool32 TestBoxAgainstBoxRecord(const CollisionBoxRecord* p_other) const;
	LegoFloat GetBoxRayDepth(const Vector3* p_point, const Vector3* p_direction) const;
	LegoBool32 TestBoxAgainstSphereRecord(const CollisionSphereRecord* p_sphere, LegoU32 p_side) const;
	void GetOpposingBoxSupportPoint(const Vector3* p_direction, Vector3* p_point) const;
	LegoFloat m_values[15];
};
DECOMP_SIZE_ASSERT(CollisionBoxRecord, 0x3c);

struct CollisionSphereContactSet;
struct CollisionBoxTriangleAxis;
struct CollisionTriangleRecord {
	LegoBool32 TestBoxTriangleAxes(const CollisionBoxRecord* p_box, CollisionBoxTriangleAxis* p_axes) const;
	LegoBool32 IntersectRayWithCollisionTriangle(
		const Vector3* p_origin,
		const Vector3* p_direction,
		CollisionContact* p_contact
	) const;
	const Vector3* GetTriangleLowestVertex(const Vector3* p_direction) const;
	LegoBool32 FindBoxTriangleOverlap(
		const CollisionBoxRecord* p_box,
		Vector3* p_normal,
		LegoFloat* p_depth,
		LegoS32* p_axisIndex
	) const;
	LegoBool32 AddTriangleBoxContact(const CollisionBoxRecord* p_box, CollisionSphereContactSet* p_contacts) const;
	void RemapCollisionTriangleVertices(const LegoU8* p_newVertices, const LegoU8* p_oldVertices);
	const Vector3* m_vertices[3];
	Vector3 m_normal;
	LegoFloat m_planeDistance;
};
DECOMP_SIZE_ASSERT(CollisionTriangleRecord, 0x1c);

// A mesh vertex: the triangles point at these 0x18-byte records.
struct CollisionVertex {
	LegoBool32 InterpolateCollisionVertex(
		const CollisionVertex* p_first,
		const CollisionVertex* p_second,
		LegoFloat p_fraction
	);
	Vector3 m_position;
	Vector3 m_normal; // 0x0c
};
DECOMP_SIZE_ASSERT(CollisionVertex, 0x18);

struct CollisionTriangleIndexNode {
	LegoU16 m_triangleIndex;
	LegoU16 m_nextIndex;
};
DECOMP_SIZE_ASSERT(CollisionTriangleIndexNode, 4);

struct CollisionTriangleIndexList {
	LegoU16 m_unk0x00;
	LegoU16 m_firstNodeIndex;
	const CollisionTriangleIndexNode* m_nodes;
	const CollisionTriangleIndexNode* m_end;
};
DECOMP_SIZE_ASSERT(CollisionTriangleIndexList, 0x0c);

struct CollisionTriangleRecordBase {
	LegoBool32 CollectIndexedTriangleSphereContacts(
		const CollisionSphereRecord* p_sphere,
		const CollisionTriangleIndexList* p_indices,
		CollisionSphereContactSet* p_contacts
	) const;
	LegoBool32 CollectIndexedTriangleBoxContacts(
		const CollisionBoxRecord* p_box,
		const CollisionTriangleIndexList* p_indices,
		CollisionSphereContactSet* p_contacts
	) const;
	const CollisionTriangleRecord* m_records;
};
DECOMP_SIZE_ASSERT(CollisionTriangleRecordBase, 4);

struct CollisionTriangleArrayView {
	LegoBool32 CollectTriangleArraySphereContacts(
		const CollisionSphereRecord* p_sphere,
		CollisionSphereContactSet* p_contacts
	) const;
	LegoBool32 CollectTriangleArrayBoxContacts(
		const CollisionBoxRecord* p_box,
		CollisionSphereContactSet* p_contacts
	) const;
	const CollisionTriangleRecord* m_records;
	LegoU32 m_unk0x04;
	LegoU32 m_unk0x08;
	LegoU32 m_count;
};
DECOMP_SIZE_ASSERT(CollisionTriangleArrayView, 0x10);

// The contacts one sphere makes with a triangle mesh, gathered before they
// are copied into the pair query's list (retail keeps this 0x1a9c-byte block
// on the stack of TestCollisionGeometryAgainstSphere). A contact is filed by
// what the sphere touched: a triangle's face, an edge (its two vertices) or a
// single vertex, so that one feature shared by several triangles gives one
// contact. Each table threads a free list through its keys: a freed slot's
// key holds the next free slot (a small number, which is how the copy loops
// tell free slots from vertex and triangle pointers).
struct CollisionSphereEdgeKey {
	const Vector3* m_first;                          // 0x00, vertex
	const Vector3* m_second;                         // 0x04, vertex
	const CollisionTriangleRecord* m_firstTriangle;  // 0x08, never set by the sphere tests
	const CollisionTriangleRecord* m_secondTriangle; // 0x0c
};
DECOMP_SIZE_ASSERT(CollisionSphereEdgeKey, 0x10);

struct CollisionSphereContactSet {
	CollisionContact* AddVertexContact(const Vector3* p_vertex);   // 0x0050b910
	LegoS32 FindEdgeWithVertex(const Vector3* p_vertex);           // 0x0050bbd0
	LegoS32 FindVertex(const Vector3* p_vertex);                   // 0x0050bc00
	void RemoveEdge(LegoS32 p_slot);                               // 0x0050bc30
	LegoS32 FindFaceWithVertex(const Vector3* p_first, const Vector3* p_second); // 0x0050bea0
	LegoS32 FindEdge(const Vector3* p_first, const Vector3* p_second);           // 0x0050bef0
	void RemoveVertices(const Vector3* p_first, const Vector3* p_second);         // 0x0050bf30
	LegoS32 FindFaceWithCorner(const Vector3* p_vertex);                         // 0x0050ca30
	LegoS32 FindFaceInPlane(const Vector3* p_normal);                            // 0x0050ca70
	void RemoveTriangleFeatures(const CollisionTriangleRecord* p_triangle);      // 0x0050cad0

	CollisionSphereEdgeKey m_edges[32];          // 0x000
	const Vector3* m_vertices[32];               // 0x200
	const CollisionTriangleRecord* m_faces[16];  // 0x280
	LegoS32 m_freeEdge;                          // 0x2c0
	LegoS32 m_freeVertex;                        // 0x2c4
	LegoS32 m_freeFace;                          // 0x2c8
	const CollisionBoxRecord* m_box;             // 0x2cc, null for a sphere
	CollisionContact m_edgeContacts[32];         // 0x2d0
	CollisionContact m_faceContacts[16];         // 0xc50
	CollisionContact m_vertexContacts[32];       // 0x1110
	LegoS32 m_faceCount;                         // 0x1a90
	LegoS32 m_edgeCount;                         // 0x1a94
	LegoS32 m_vertexCount;                       // 0x1a98
};
DECOMP_SIZE_ASSERT(CollisionSphereContactSet, 0x1a9c);
DECOMP_STATIC_ASSERT(offsetof(CollisionSphereContactSet, m_freeEdge) == 0x2c0);
DECOMP_STATIC_ASSERT(offsetof(CollisionSphereContactSet, m_faceContacts) == 0xc50);
DECOMP_STATIC_ASSERT(offsetof(CollisionSphereContactSet, m_faceCount) == 0x1a90);

// The triangle array the last mesh test walked; contacts record their
// triangle's index in it.
extern const CollisionTriangleRecord* g_collisionTriangleArrayBase;

struct CollisionCompoundTriangles;
struct CollisionTriangleCandidates;
 // 0x00509c40
 // 0x004fb180
 // 0x004fb2c0
LegoBool32 __fastcall AddTriangleSphereContact(
	const CollisionTriangleRecord* p_triangle,
	void*,
	const CollisionSphereRecord* p_sphere,
	LegoFloat p_distance,
	CollisionSphereContactSet* p_contacts
); // 0x0050b4a0
 // 0x00509a90
 // 0x004fb240
 // 0x004fb380
 // 0x0050c410
 // 0x005054d0
 // 0x00506cf0
 // 0x00509920

LegoBool32 __fastcall TestIndexedCollisionTriangles(
	const CollisionTriangleRecordBase*,
	void*,
	const Vector3*,
	const Vector3*,
	CollisionContact*,
	const CollisionTriangleIndexList*
);


#endif
