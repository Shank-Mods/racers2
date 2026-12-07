#ifndef LR2_COLLISIONRESOURCE_H
#define LR2_COLLISIONRESOURCE_H

#include "physics/collision/collisiongeometry.h"

struct CollisionResource;
struct CollisionServiceObject;
class CollisionProxy;
class Terrain;

struct CollisionTriangleMesh {
	CollisionTriangleRecord* m_triangles;
	LegoU8* m_vertices; // interleaved 0x18-byte vertex records
	LegoS32 m_vertexCount;
	LegoS32 m_triangleCount;
	void RemapVertices(const LegoU8* p_oldVertices);
	LegoU8* Relocate(LegoU8* p_cursor);
	LegoU8* Serialize(LegoU8* p_cursor, LegoU32* p_size, LegoU32 p_limit);
	void Clear();
	void Free();
	void Allocate(LegoS32 p_vertexCount, LegoS32 p_triangleCount);
};
DECOMP_SIZE_ASSERT(CollisionTriangleMesh, 0x10);

struct CollisionBoxRecord;
struct CollisionSphereContactSet;
class Vector3;
struct CollisionSphereRecord;
struct CollisionCompoundTriangles {
	LegoU32 GetCompoundVolumeSides(const Vector3* p_center, LegoFloat p_minimumX, LegoFloat p_maximumX, LegoFloat p_minimumY, LegoFloat p_maximumY, LegoFloat p_minimumZ, LegoFloat p_maximumZ);
	LegoBool32 CollectCompoundSphereContacts(
		const CollisionSphereRecord* p_sphere,
		CollisionSphereContactSet* p_contacts
	);
	LegoBool32 CollectCompoundBoxTriangles(const Vector3* p_minimum, const Vector3* p_maximum);
	LegoBool32 CollectCompoundBoxContacts(const CollisionBoxRecord* p_box, CollisionSphereContactSet* p_contacts);
	LegoBool32 CollectCompoundVolumeTriangles(
		LegoFloat p_minimumX,
		LegoFloat p_minimumY,
		LegoFloat p_minimumZ,
		LegoFloat p_maximumX,
		LegoFloat p_maximumY,
		LegoFloat p_maximumZ
	);
	LegoBool32 CollectCompoundAreaTriangles(
		LegoFloat p_minimumA,
		LegoFloat p_minimumB,
		LegoFloat p_maximumA,
		LegoFloat p_maximumB,
		LegoFloat p_startA,
		LegoFloat p_startB
	);
	LegoU16* m_indices;
	LegoS32 m_indexCount;
	CollisionTriangleMesh m_mesh;
	Vector3 m_center;
	Vector3 m_halfExtents;
	Vector3 m_cornerOffsets[8];
	LegoU32 m_cornerCount;
	LegoU32 m_axisMask;
	LegoU32 m_axisCount;
	Vector3 m_minimum;
	Vector3 m_maximum;
	LegoFloat m_projectionCorners[4][2]; // 0xb4, child offsets of a two-axis tree
	LegoFloat m_lineOffsets[2];          // 0xd4, child offsets of a one-axis tree
	undefined m_unk0xdc[0x100 - 0xdc];
	LegoU8* Relocate(LegoU8* p_cursor);
	LegoU8* Serialize(LegoU8* p_cursor, LegoU32* p_size, LegoU32 p_limit);
	void Clear();
	void ClearBounds()
	{
		m_axisMask = 0;
		m_axisCount = 0;
		m_minimum.m_x = 0.0f;
		m_minimum.m_y = 0.0f;
		m_minimum.m_z = 0.0f;
		m_maximum.m_x = 0.0f;
		m_maximum.m_y = 0.0f;
		m_maximum.m_z = 0.0f;
	}
	void Release();
	void RebuildBounds();
};
DECOMP_SIZE_ASSERT(CollisionCompoundTriangles, 0x100);
DECOMP_STATIC_ASSERT(offsetof(CollisionCompoundTriangles, m_center) == 0x18);
DECOMP_STATIC_ASSERT(offsetof(CollisionCompoundTriangles, m_cornerCount) == 0x90);
DECOMP_STATIC_ASSERT(offsetof(CollisionCompoundTriangles, m_projectionCorners) == 0xb4);

// The terrain shape: the ground it collides against, plus a scratch mesh of
// 90 vertices and 144 triangles the queries fill with nearby ground.
struct CollisionSimpleTriangles {
	LegoBool32 CollectTerrainSphereContacts(
		const CollisionSphereRecord* p_sphere,
		CollisionSphereContactSet* p_contacts
	);
	LegoBool32 CollectTerrainBoxContacts(const CollisionBoxRecord* p_box, CollisionSphereContactSet* p_contacts);
	LegoBool32 FillTerrainSphereTriangles(const CollisionSphereRecord* p_sphere);
	Terrain* m_terrain; // 0x00
	CollisionTriangleMesh m_mesh;
	LegoU8* Relocate(LegoU8* p_cursor);
	LegoU8* Serialize(LegoU8* p_cursor, LegoU32* p_size, LegoU32 p_limit);
	void Release();
	void InitializeTerrain(Terrain* p_terrain);
	Vector3* GetMinimum(Vector3* p_result);
	Vector3* GetMaximum(Vector3* p_result);
};
DECOMP_SIZE_ASSERT(CollisionSimpleTriangles, 0x14);

struct CollisionGeometryStorage {
	CollisionCompoundTriangles* m_compound;
	CollisionSimpleTriangles* m_simple;
	CollisionSphereRecord* m_spheres;
	CollisionBoxRecord* m_boxes;
	LegoS32 m_sphereCount;
	LegoS32 m_boxCount;
	LegoFloat m_radius; // 0x18, bounding radius about the origin
	Vector3 m_minimum;  // 0x1c
	Vector3 m_maximum;  // 0x28
	LegoU8* Relocate(LegoU8* p_cursor);
	LegoU8* Serialize(LegoU8* p_cursor, LegoU32* p_size, LegoU32 p_limit);
	CollisionGeometryStorage* InitializeTerrain(Terrain* p_terrain);
	CollisionGeometryStorage* Construct(); // 0x004f9100, the constructor: Clear()
	void Clear();
	void Allocate(LegoS32 p_sphereCount, LegoS32 p_boxCount, LegoBool32 p_compound, LegoBool32 p_simple);
	void Release();
};
DECOMP_SIZE_ASSERT(CollisionGeometryStorage, 0x34);
DECOMP_STATIC_ASSERT(offsetof(CollisionGeometryStorage, m_spheres) == 8);
DECOMP_STATIC_ASSERT(offsetof(CollisionGeometryStorage, m_sphereCount) == 0x10);

struct CollisionResourceChildren {
	LegoU8* m_transformRecords; // 0x30-byte records
	LegoU32* m_indices;
	LegoS32 m_transformCount;
	CollisionResource** m_children;
	LegoS32 m_childCount;
	LegoU8* Relocate(LegoU8* p_cursor);
	LegoU8* Serialize(LegoU8* p_cursor, LegoU32* p_size, LegoU32 p_limit);
	void Clear();
	void Release();
};
DECOMP_SIZE_ASSERT(CollisionResourceChildren, 0x14);

// An oriented box: the shape the bounds code reads from a collision model
// (CollisionModelView from +0x04), and a proxy's or a set of proxies' bounds.
struct CollisionBox {
	CollisionBox();
	Vector3* GetMinimum(Vector3* p_result) const;
	Vector3* GetMaximum(Vector3* p_result) const;
	void SetFromProxies(
		CollisionProxy** p_proxies,
		LegoS32 p_count,
		const Vector3* p_minimum,
		const Vector3* p_maximum
	);

	Vector3 m_center;      // 0x00
	Vector3 m_axes[3];     // 0x0c, one axis per row
	Vector3 m_halfExtents; // 0x30
};
DECOMP_SIZE_ASSERT(CollisionBox, 0x3c);

struct CollisionResource {
	LegoU32 m_signature;
	CollisionGeometryStorage m_geometry;
	CollisionResourceChildren m_children;
	LegoU32 m_runtimeState;
	CollisionResource(Terrain* p_terrain);
	CollisionResource(const CollisionBox* p_box);
	void SetBox(const CollisionBox* p_box);
	~CollisionResource();
	LegoU8* Relocate(CollisionResource* p_target);
	LegoU8* Serialize(CollisionResource* p_target, LegoU32* p_size, LegoU32 p_limit);
};
DECOMP_SIZE_ASSERT(CollisionResource, 0x50);
DECOMP_STATIC_ASSERT(offsetof(CollisionResource, m_geometry) == 4);
DECOMP_STATIC_ASSERT(offsetof(CollisionResource, m_children) == 0x38);
DECOMP_STATIC_ASSERT(offsetof(CollisionResource, m_runtimeState) == 0x4c);

#endif
