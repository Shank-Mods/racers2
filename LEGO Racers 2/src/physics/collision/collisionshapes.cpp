#include "core/debug/diagnostics.h"
#include "math/matrix3.h"
#include "math/quaternion.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "physics/collision/collisionproxy.h"
#include "physics/collision/collisionresource.h"

#include <math.h>
#include <new.h>

struct CollisionSphere {
	Vector3 m_center;  // 0x00
	LegoFloat m_radius; // 0x0c
	undefined4 m_unk0x10;
};
DECOMP_SIZE_ASSERT(CollisionSphere, 0x14);

struct CollisionShapeSet {
	Vector3* GetMinimum(Vector3* p_result);
	Vector3* GetMaximum(Vector3* p_result);

	void* m_unk0x00;            // 0x00, has a centre at +0x18 and half extents at +0x24
	CollisionSimpleTriangles* m_unk0x04; // 0x04, the terrain shape
	CollisionSphere* m_spheres; // 0x08
	CollisionBox* m_boxes;      // 0x0c
	LegoS32 m_sphereCount;      // 0x10
	LegoS32 m_boxCount;         // 0x14
	LegoFloat m_radius;         // 0x18, bounding radius about the origin
	Vector3 m_minimum;          // 0x1c
	Vector3 m_maximum;          // 0x28
};

void __cdecl MinimizeCollisionVector(Vector3* p_result, const Vector3* p_other);
void __cdecl MaximizeCollisionVector(Vector3* p_result, const Vector3* p_other);
void __fastcall SetQuaternionFromTwoVectors(Quaternion*, void*, const Vector3*, const Vector3*);

// STUB: LEGORACERS2 0x004a5290
void __fastcall SetMatrixFromTwoVectors(Matrix3* p_result, void*, const Vector3* p_from, const Vector3* p_to)
{
	Quaternion rotation;
	SetQuaternionFromTwoVectors(&rotation, NULL, p_from, p_to);
	p_result->FUN_004a4d30(&rotation.m_x);
}

// Turns p_from onto p_to: half-angle quaternion about their cross product.
// Opposite vectors use an axis perpendicular to p_from instead.
// STUB: LEGORACERS2 0x004a5b90
void __fastcall SetQuaternionFromTwoVectors(Quaternion* p_result, void*, const Vector3* p_from, const Vector3* p_to)
{
	LegoFloat cosine = p_from->m_x * p_to->m_x + p_to->m_z * p_from->m_z + p_to->m_y * p_from->m_y;
	LegoFloat half = (cosine + 1.0f) * 0.5f;
	LegoFloat w = (LegoFloat) sqrt(half);
	LegoFloat scale = (LegoFloat) sqrt(1.0f - half);
	Vector3 axis;
	if (cosine < -0.999f) {
		axis.m_z = 0.0f - p_from->m_x;
		axis.m_x = p_from->m_z - 0.0f;
		axis.m_y = 0.0f - 0.0f;
		if (axis.m_z * axis.m_z + axis.m_y * axis.m_y + axis.m_x * axis.m_x < 0.001f) {
			axis.m_z = p_from->m_y - 0.0f;
			axis.m_x = 0.0f - 0.0f;
			axis.m_y = 0.0f - p_from->m_z;
		}
	}
	else {
		axis.m_z = p_from->m_x * p_to->m_y - p_to->m_x * p_from->m_y;
		axis.m_x = p_to->m_z * p_from->m_y - p_to->m_y * p_from->m_z;
		axis.m_y = p_to->m_x * p_from->m_z - p_from->m_x * p_to->m_z;
	}
	if (scale < 0.00001f) {
		axis.m_x = 0.0f;
		axis.m_y = 0.0f;
		axis.m_z = 0.0f;
	}
	else {
		axis.Normalize();
	}
	p_result->m_w = w;
	p_result->m_x = axis.m_x * scale;
	p_result->m_y = axis.m_y * scale;
	p_result->m_z = axis.m_z * scale;
}

// A collision model holding one box, p_box, with bounds from it.
// STUB: LEGORACERS2 0x004d78b0
CollisionResource::CollisionResource(const CollisionBox* p_box)
{
	m_signature = 0x82;
	m_geometry.Clear();
	m_geometry.m_radius = 0.0f;
	m_geometry.m_maximum.m_z = 0.0f;
	m_geometry.m_minimum.m_z = 0.0f;
	m_geometry.m_maximum.m_y = 0.0f;
	m_geometry.m_minimum.m_y = 0.0f;
	m_geometry.m_maximum.m_x = 0.0f;
	m_geometry.m_minimum.m_x = 0.0f;
	m_children.Clear();
	m_runtimeState = 0;
	m_geometry.Clear();
	m_geometry.Allocate(0, 1, FALSE, FALSE);
	SetBox(p_box);
}

// Makes p_box the model's only box and recomputes the bounds (bounding radius
// about the origin, minimum, maximum) the way the terrain constructor does.
// STUB: LEGORACERS2 0x004d7910
void CollisionResource::SetBox(const CollisionBox* p_box)
{
	*(CollisionBox*) m_geometry.m_boxes = *p_box;
	m_geometry.m_boxCount = 1;

	CollisionShapeSet* shapes = (CollisionShapeSet*) &m_geometry;
	Vector3 scratchMaximum;
	Vector3 scratchMinimum;
	Vector3 maximum = *shapes->GetMaximum(&scratchMaximum);
	Vector3 minimum = *shapes->GetMinimum(&scratchMinimum);
	Vector3 center;
	center.m_x = (maximum.m_x + minimum.m_x) * 0.5f;
	center.m_y = (maximum.m_y + minimum.m_y) * 0.5f;
	center.m_z = (maximum.m_z + minimum.m_z) * 0.5f;
	Vector3 half;
	half.m_x = (maximum.m_x - minimum.m_x) * 0.5f;
	half.m_y = (maximum.m_y - minimum.m_y) * 0.5f;
	half.m_z = (maximum.m_z - minimum.m_z) * 0.5f;

	Vector3 signs[8];
	signs[0].SetValues(-1.0f, -1.0f, -1.0f);
	signs[1].SetValues(1.0f, -1.0f, -1.0f);
	signs[2].SetValues(-1.0f, 1.0f, -1.0f);
	signs[3].SetValues(1.0f, 1.0f, -1.0f);
	signs[4].SetValues(-1.0f, -1.0f, 1.0f);
	signs[5].SetValues(1.0f, -1.0f, 1.0f);
	signs[6].SetValues(-1.0f, 1.0f, 1.0f);
	signs[7].SetValues(1.0f, 1.0f, 1.0f);
	LegoFloat radiusSquared = -1000000.0f;
	for (LegoS32 index = 0; index < 8; index++) {
		Vector3 corner;
		corner.m_x = half.m_x * signs[index].m_x + center.m_x;
		corner.m_y = half.m_y * signs[index].m_y + center.m_y;
		corner.m_z = half.m_z * signs[index].m_z + center.m_z;
		LegoFloat distanceSquared = corner.Dot(&corner);
		if (distanceSquared > radiusSquared) {
			radiusSquared = distanceSquared;
		}
	}
	m_geometry.m_radius = (LegoFloat) sqrt(radiusSquared);
	m_geometry.m_minimum = minimum;
	m_geometry.m_maximum = maximum;
}

// Frees the children, then the shapes.
// FUNCTION: LEGORACERS2 0x004d7bc0
CollisionResource::~CollisionResource()
{
	m_children.Release();
	m_geometry.Release();
}

// A collision model for a terrain: the terrain shape alone, with bounds
// (bounding radius about the origin, minimum, maximum) from the ground's
// extent.
// STUB: LEGORACERS2 0x004d7be0
CollisionResource::CollisionResource(Terrain* p_terrain)
{
	m_signature = 0x82;
	m_geometry.InitializeTerrain(p_terrain);
	m_geometry.m_radius = 0.0f;
	m_geometry.m_maximum.m_z = 0.0f;
	m_geometry.m_minimum.m_z = 0.0f;
	m_geometry.m_maximum.m_y = 0.0f;
	m_geometry.m_minimum.m_y = 0.0f;
	m_geometry.m_maximum.m_x = 0.0f;
	m_geometry.m_minimum.m_x = 0.0f;
	m_children.Clear();
	m_runtimeState = 0;

	CollisionShapeSet* shapes = (CollisionShapeSet*) &m_geometry;
	Vector3 scratch;
	Vector3 maximum = *shapes->GetMaximum(&scratch);
	Vector3 minimum = *shapes->GetMinimum(&scratch);
	Vector3 center;
	center.m_x = maximum.m_x + minimum.m_x;
	center.m_y = maximum.m_y + minimum.m_y;
	center.m_z = maximum.m_z + minimum.m_z;
	center.Scale(0.5f);
	Vector3 half = maximum;
	half.Subtract(&minimum);
	half.Scale(0.5f);

	// The bounding radius is the farthest corner of the box from the origin.
	Vector3 signs[8];
	signs[0].SetValues(-1.0f, -1.0f, -1.0f);
	signs[1].SetValues(1.0f, -1.0f, -1.0f);
	signs[2].SetValues(-1.0f, 1.0f, -1.0f);
	signs[3].SetValues(1.0f, 1.0f, -1.0f);
	signs[4].SetValues(-1.0f, -1.0f, 1.0f);
	signs[5].SetValues(1.0f, -1.0f, 1.0f);
	signs[6].SetValues(-1.0f, 1.0f, 1.0f);
	signs[7].SetValues(1.0f, 1.0f, 1.0f);
	LegoFloat radiusSquared = -1000000.0f;
	for (LegoS32 index = 0; index < 8; index++) {
		Vector3 corner = center;
		corner.m_x = half.m_x * signs[index].m_x + corner.m_x;
		corner.m_y = half.m_y * signs[index].m_y + corner.m_y;
		corner.m_z = half.m_z * signs[index].m_z + corner.m_z;
		LegoFloat distanceSquared = corner.Dot(&corner);
		if (distanceSquared > radiusSquared) {
			radiusSquared = distanceSquared;
		}
	}
	m_geometry.m_radius = (LegoFloat) sqrt(radiusSquared);
	m_geometry.m_minimum = minimum;
	m_geometry.m_maximum = maximum;
}

// The proxy's model bounds as a world-space box: the model's axis-aligned
// bounds turned by the proxy's rotation and moved to its position. Leaves
// p_box unchanged when the proxy has no model.
// STUB: LEGORACERS2 0x004d8330
void CollisionProxy::GetWorldBox(CollisionBox* p_box)
{
	CollisionResource* resource = (CollisionResource*) m_model;
	if (resource == NULL) {
		return;
	}
	const Vector3* minimum = &resource->m_geometry.m_minimum;
	const Vector3* maximum = &resource->m_geometry.m_maximum;
	p_box->m_center.m_x = (minimum->m_x + maximum->m_x) * 0.5f;
	p_box->m_center.m_y = (minimum->m_y + maximum->m_y) * 0.5f;
	p_box->m_center.m_z = (minimum->m_z + maximum->m_z) * 0.5f;
	p_box->m_halfExtents.m_x = (maximum->m_x - minimum->m_x) * 0.5f;
	p_box->m_halfExtents.m_y = (maximum->m_y - minimum->m_y) * 0.5f;
	p_box->m_halfExtents.m_z = (maximum->m_z - minimum->m_z) * 0.5f;
	LegoFloat* axes = &p_box->m_axes[0].m_x;
	for (LegoU32 row = 0; row < 3; row++) {
		for (LegoU32 column = 0; column < 3; column++) {
			axes[row * 3 + column] = row == column ? 1.0f : 0.0f;
		}
	}
	p_box->m_center.FUN_004a4e00(&m_rotation);
	p_box->m_center.m_x += m_position.m_x;
	p_box->m_center.m_y += m_position.m_y;
	p_box->m_center.m_z += m_position.m_z;
	p_box->m_axes[0].FUN_004a4e00(&m_rotation);
	p_box->m_axes[1].FUN_004a4e00(&m_rotation);
	p_box->m_axes[2].FUN_004a4e00(&m_rotation);
}

// Reshapes the first box of the proxy's model into a beam: centred on
// p_origin, its long axis along p_direction with half length p_length, and no
// thickness. Then recomputes the proxy's complexity word, the model's bounds
// (bounding radius about the origin, minimum, maximum) and re-indexes the
// proxy. Sets the high bit of the transform index.
// STUB: LEGORACERS2 0x004d8460
void __fastcall SetCollisionProxyBeam(
	CollisionProxy* p_proxy,
	void*,
	const Vector3* p_origin,
	const Vector3* p_direction,
	LegoFloat p_length
)
{
	CollisionShapeSet* shapes = (CollisionShapeSet*) ((LegoU8*) p_proxy->m_model + 4);
	CollisionBox* box = shapes->m_boxes;
	Vector3 forward;
	forward.m_x = 1.0f;
	forward.m_y = 0.0f;
	forward.m_z = 0.0f;
	Matrix3 rotation;
	SetMatrixFromTwoVectors(&rotation, NULL, &forward, p_direction);
	box->m_axes[0].m_x = rotation.m_values[0][0];
	box->m_axes[0].m_y = rotation.m_values[1][0];
	box->m_axes[0].m_z = rotation.m_values[2][0];
	box->m_axes[1].m_x = rotation.m_values[0][1];
	box->m_axes[1].m_y = rotation.m_values[1][1];
	box->m_axes[1].m_z = rotation.m_values[2][1];
	box->m_axes[2].m_x = rotation.m_values[0][2];
	box->m_axes[2].m_y = rotation.m_values[1][2];
	box->m_axes[2].m_z = rotation.m_values[2][2];
	box->m_center = *p_origin;
	box->m_halfExtents.m_x = p_length;
	box->m_halfExtents.m_y = 0.0f;
	box->m_halfExtents.m_z = 0.0f;

	LegoU32 complexity = 0;
	p_proxy->m_complexity = 0;
	if (p_proxy->m_model != NULL) {
		if ((p_proxy->m_transformIndex & 0x80000000) == 0) {
			if (shapes->m_unk0x04 != NULL) {
				p_proxy->m_complexity = 100000000;
			}
			if (shapes->m_unk0x00 != NULL) {
				p_proxy->m_complexity += 100000;
			}
			complexity = p_proxy->m_complexity + shapes->m_sphereCount;
			p_proxy->m_complexity = complexity;
			complexity += shapes->m_boxCount * 8;
		}
		p_proxy->m_complexity = complexity;
	}

	Vector3 scratch;
	Vector3 maximum = *shapes->GetMaximum(&scratch);
	Vector3 minimum = *((CollisionShapeSet*) ((LegoU8*) p_proxy->m_model + 4))->GetMinimum(&scratch);
	Vector3 center;
	center.m_x = maximum.m_x + minimum.m_x;
	center.m_y = maximum.m_y + minimum.m_y;
	center.m_z = maximum.m_z + minimum.m_z;
	center.Scale(0.5f);
	Vector3 half = maximum;
	half.Subtract(&minimum);
	half.Scale(0.5f);

	// The bounding radius is the farthest of the box's eight corners from the
	// origin.
	Vector3 signs[8];
	signs[0].SetValues(-1.0f, -1.0f, -1.0f);
	signs[1].SetValues(1.0f, -1.0f, -1.0f);
	signs[2].SetValues(-1.0f, 1.0f, -1.0f);
	signs[3].SetValues(1.0f, 1.0f, -1.0f);
	signs[4].SetValues(-1.0f, -1.0f, 1.0f);
	signs[5].SetValues(1.0f, -1.0f, 1.0f);
	signs[6].SetValues(-1.0f, 1.0f, 1.0f);
	signs[7].SetValues(1.0f, 1.0f, 1.0f);
	LegoFloat radiusSquared = -1000000.0f;
	for (LegoS32 index = 0; index < 8; index++) {
		Vector3 corner = center;
		corner.m_x = half.m_x * signs[index].m_x + corner.m_x;
		corner.m_y = half.m_y * signs[index].m_y + corner.m_y;
		corner.m_z = half.m_z * signs[index].m_z + corner.m_z;
		LegoFloat distanceSquared = corner.Dot(&corner);
		if (distanceSquared > radiusSquared) {
			radiusSquared = distanceSquared;
		}
	}
	shapes = (CollisionShapeSet*) ((LegoU8*) p_proxy->m_model + 4);
	shapes->m_radius = (LegoFloat) sqrt(radiusSquared);
	shapes->m_minimum = minimum;
	shapes->m_maximum = maximum;

	// The word at proxy +0x44 is -1 while the proxy is not in the spatial index.
	if (*(LegoS32*) ((LegoU8*) p_proxy + 0x44) != -1) {
		p_proxy->DetachFromIndex();
		p_proxy->AttachToIndex();
	}
	p_proxy->m_transformIndex |= 0x80000000;
}

// Holds only the terrain shape for p_terrain.
// FUNCTION: LEGORACERS2 0x004f9110
CollisionGeometryStorage* CollisionGeometryStorage::InitializeTerrain(Terrain* p_terrain)
{
	Clear();
	Allocate(0, 0, FALSE, TRUE);
	CollisionSimpleTriangles* shape = m_simple;
	shape->m_mesh.Clear();
	shape->m_terrain = NULL;
	m_simple->InitializeTerrain(p_terrain);
	return this;
}

// FUNCTION: LEGORACERS2 0x004f9150
void CollisionGeometryStorage::Clear()
{
	m_compound = NULL;
	m_simple = NULL;
	m_spheres = NULL;
	m_boxes = NULL;
	m_boxCount = 0;
	m_sphereCount = 0;
}

// Keeps the smaller of each component in p_result.
// FUNCTION: LEGORACERS2 0x004f9170
void __cdecl MinimizeCollisionVector(Vector3* p_result, const Vector3* p_other)
{
	if (p_other->m_x < p_result->m_x) {
		p_result->m_x = p_other->m_x;
	}
	if (p_other->m_y < p_result->m_y) {
		p_result->m_y = p_other->m_y;
	}
	if (p_other->m_z < p_result->m_z) {
		p_result->m_z = p_other->m_z;
	}
}

// Keeps the larger of each component in p_result.
// FUNCTION: LEGORACERS2 0x004f91b0
void __cdecl MaximizeCollisionVector(Vector3* p_result, const Vector3* p_other)
{
	if (p_other->m_x > p_result->m_x) {
		p_result->m_x = p_other->m_x;
	}
	if (p_other->m_y > p_result->m_y) {
		p_result->m_y = p_other->m_y;
	}
	if (p_other->m_z > p_result->m_z) {
		p_result->m_z = p_other->m_z;
	}
}

// The lowest corner of the axis-aligned box around every shape, including
// the terrain shape's ground bounds.
// STUB: LEGORACERS2 0x004f91f0
Vector3* CollisionShapeSet::GetMinimum(Vector3* p_result)
{
	Vector3 minimum;
	minimum.m_x = 100000000.0f;
	minimum.m_y = 100000000.0f;
	minimum.m_z = 100000000.0f;
	Vector3 corner;
	LegoS32 index;
	for (index = 0; index < m_sphereCount; index++) {
		const CollisionSphere* sphere = &m_spheres[index];
		corner.m_x = sphere->m_center.m_x - sphere->m_radius;
		corner.m_y = sphere->m_center.m_y - sphere->m_radius;
		corner.m_z = sphere->m_center.m_z - sphere->m_radius;
		MinimizeCollisionVector(&minimum, &corner);
	}
	for (index = 0; index < m_boxCount; index++) {
		MinimizeCollisionVector(&minimum, m_boxes[index].GetMinimum(&corner));
	}
	if (m_unk0x00 != NULL) {
		const Vector3* center = (const Vector3*) ((LegoU8*) m_unk0x00 + 0x18);
		const Vector3* extents = (const Vector3*) ((LegoU8*) m_unk0x00 + 0x24);
		corner.m_x = center->m_x - extents->m_x;
		corner.m_y = center->m_y - extents->m_y;
		corner.m_z = center->m_z - extents->m_z;
		MinimizeCollisionVector(&minimum, &corner);
	}
	if (m_unk0x04 != NULL) {
		MinimizeCollisionVector(&minimum, m_unk0x04->GetMinimum(&corner));
	}
	*p_result = minimum;
	return p_result;
}

// The highest corner; see GetMinimum.
// STUB: LEGORACERS2 0x004f9340
Vector3* CollisionShapeSet::GetMaximum(Vector3* p_result)
{
	Vector3 maximum;
	maximum.m_x = -100000000.0f;
	maximum.m_y = -100000000.0f;
	maximum.m_z = -100000000.0f;
	Vector3 corner;
	LegoS32 index;
	for (index = 0; index < m_sphereCount; index++) {
		const CollisionSphere* sphere = &m_spheres[index];
		corner.m_x = sphere->m_center.m_x + sphere->m_radius;
		corner.m_y = sphere->m_center.m_y + sphere->m_radius;
		corner.m_z = sphere->m_center.m_z + sphere->m_radius;
		MaximizeCollisionVector(&maximum, &corner);
	}
	for (index = 0; index < m_boxCount; index++) {
		MaximizeCollisionVector(&maximum, m_boxes[index].GetMaximum(&corner));
	}
	if (m_unk0x00 != NULL) {
		const Vector3* center = (const Vector3*) ((LegoU8*) m_unk0x00 + 0x18);
		const Vector3* extents = (const Vector3*) ((LegoU8*) m_unk0x00 + 0x24);
		corner.m_x = center->m_x + extents->m_x;
		corner.m_y = center->m_y + extents->m_y;
		corner.m_z = center->m_z + extents->m_z;
		MaximizeCollisionVector(&maximum, &corner);
	}
	if (m_unk0x04 != NULL) {
		MaximizeCollisionVector(&maximum, m_unk0x04->GetMaximum(&corner));
	}
	*p_result = maximum;
	return p_result;
}

// Replaces the shapes with empty ones: p_sphereCount spheres, p_boxCount
// boxes, and optionally a compound triangle shape and a terrain shape. The
// counts themselves are left to the caller.
// STUB: LEGORACERS2 0x004f9490
void CollisionGeometryStorage::Allocate(
	LegoS32 p_sphereCount,
	LegoS32 p_boxCount,
	LegoBool32 p_compound,
	LegoBool32 p_simple
)
{
	Release();
	if (p_sphereCount > 0) {
		m_spheres = (CollisionSphereRecord*) AllocateHeapMemory(p_sphereCount * sizeof(CollisionSphereRecord));
	}
	else {
		m_spheres = NULL;
	}
	if (p_boxCount > 0) {
		CollisionBox* boxes = (CollisionBox*) AllocateHeapMemory(p_boxCount * sizeof(CollisionBox));
		if (boxes != NULL) {
			for (LegoS32 index = 0; index < p_boxCount; index++) {
				new (&boxes[index]) CollisionBox();
			}
		}
		m_boxes = (CollisionBoxRecord*) boxes;
	}
	else {
		m_boxes = NULL;
	}
	if (p_compound != FALSE) {
		CollisionCompoundTriangles* compound =
			(CollisionCompoundTriangles*) AllocateHeapMemory(sizeof(CollisionCompoundTriangles));
		if (compound != NULL) {
			compound->m_mesh.Clear();
			compound->m_center.m_x = 0.0f;
			compound->m_center.m_y = 0.0f;
			compound->m_center.m_z = 0.0f;
			compound->m_halfExtents.m_x = 0.0f;
			compound->m_halfExtents.m_y = 0.0f;
			compound->m_halfExtents.m_z = 0.0f;
			for (LegoS32 corner = 0; corner < 4; corner++) {
				compound->m_projectionCorners[corner][0] = 0.0f;
				compound->m_projectionCorners[corner][1] = 0.0f;
			}
			compound->m_indices = NULL;
			compound->m_indexCount = 0;
			compound->m_mesh.Clear();
			compound->ClearBounds();
		}
		m_compound = compound;
	}
	else {
		m_compound = NULL;
	}
	if (p_simple != FALSE) {
		CollisionSimpleTriangles* shape =
			(CollisionSimpleTriangles*) AllocateHeapMemory(sizeof(CollisionSimpleTriangles));
		if (shape != NULL) {
			shape->m_mesh.Clear();
			shape->m_mesh.Clear();
			shape->m_terrain = NULL;
		}
		m_simple = shape;
	}
	else {
		m_simple = NULL;
	}
}

// Frees every shape and clears the storage.
// FUNCTION: LEGORACERS2 0x004f9640
void CollisionGeometryStorage::Release()
{
	CollisionSimpleTriangles* shape = m_simple;
	if (shape != NULL) {
		shape->Release();
		FreeHeapMemory(shape);
	}
	CollisionCompoundTriangles* compound = m_compound;
	if (compound != NULL) {
		compound->Release();
		FreeHeapMemory(compound);
	}
	if (m_spheres != NULL) {
		FreeHeapMemory(m_spheres);
	}
	if (m_boxes != NULL) {
		FreeHeapMemory(m_boxes);
	}
	Clear();
}

// A box at the origin with no extent; the axes are left as they are.
// STUB: LEGORACERS2 0x00505300
CollisionBox::CollisionBox()
{
	m_center.m_x = 0.0f;
	m_center.m_y = 0.0f;
	m_center.m_z = 0.0f;
	m_halfExtents.m_x = 0.0f;
	m_halfExtents.m_y = 0.0f;
	m_halfExtents.m_z = 0.0f;
}

// Retail clears the sign bit through memory.
inline LegoFloat AbsoluteBoxValue(LegoFloat p_value)
{
	LegoU32 bits = *(LegoU32*) &p_value & 0x7fffffff;
	return *(LegoFloat*) &bits;
}

// STUB: LEGORACERS2 0x00506a30
Vector3* CollisionBox::GetMinimum(Vector3* p_result) const
{
	Vector3 extent;
	extent.m_x = AbsoluteBoxValue(m_axes[0].m_x) * m_halfExtents.m_x + AbsoluteBoxValue(m_axes[2].m_x) * m_halfExtents.m_z +
				 AbsoluteBoxValue(m_axes[1].m_x) * m_halfExtents.m_y;
	extent.m_y = AbsoluteBoxValue(m_axes[0].m_y) * m_halfExtents.m_x + AbsoluteBoxValue(m_axes[2].m_y) * m_halfExtents.m_z +
				 AbsoluteBoxValue(m_axes[1].m_y) * m_halfExtents.m_y;
	extent.m_z = AbsoluteBoxValue(m_axes[0].m_z) * m_halfExtents.m_x + AbsoluteBoxValue(m_axes[2].m_z) * m_halfExtents.m_z +
				 AbsoluteBoxValue(m_axes[1].m_z) * m_halfExtents.m_y;
	Vector3 result = m_center;
	result.m_x -= extent.m_x;
	result.m_y -= extent.m_y;
	result.m_z -= extent.m_z;
	*p_result = result;
	return p_result;
}

// STUB: LEGORACERS2 0x00506b90
Vector3* CollisionBox::GetMaximum(Vector3* p_result) const
{
	Vector3 extent;
	extent.m_x = AbsoluteBoxValue(m_axes[0].m_x) * m_halfExtents.m_x + AbsoluteBoxValue(m_axes[2].m_x) * m_halfExtents.m_z +
				 AbsoluteBoxValue(m_axes[1].m_x) * m_halfExtents.m_y;
	extent.m_y = AbsoluteBoxValue(m_axes[0].m_y) * m_halfExtents.m_x + AbsoluteBoxValue(m_axes[2].m_y) * m_halfExtents.m_z +
				 AbsoluteBoxValue(m_axes[1].m_y) * m_halfExtents.m_y;
	extent.m_z = AbsoluteBoxValue(m_axes[0].m_z) * m_halfExtents.m_x + AbsoluteBoxValue(m_axes[2].m_z) * m_halfExtents.m_z +
				 AbsoluteBoxValue(m_axes[1].m_z) * m_halfExtents.m_y;
	Vector3 result = m_center;
	result.m_x += extent.m_x;
	result.m_y += extent.m_y;
	result.m_z += extent.m_z;
	*p_result = result;
	return p_result;
}

// An axis-aligned box around the world boxes of every proxy that has a model,
// a 0.2-unit cube at the origin when there is none, then limited to
// p_minimum..p_maximum where given.
// STUB: LEGORACERS2 0x00506e60
void CollisionBox::SetFromProxies(
	CollisionProxy** p_proxies,
	LegoS32 p_count,
	const Vector3* p_minimum,
	const Vector3* p_maximum
)
{
	Vector3 minimum;
	Vector3 maximum;
	minimum.m_x = 1000000.0f;
	minimum.m_y = 1000000.0f;
	minimum.m_z = 1000000.0f;
	maximum.m_x = -1000000.0f;
	maximum.m_y = -1000000.0f;
	maximum.m_z = -1000000.0f;
	LegoBool32 valid = FALSE;
	if (p_count > 0) {
		for (LegoS32 index = 0; index < p_count; index++) {
			CollisionProxy* proxy = p_proxies[index];
			if (proxy == NULL || proxy->m_model == NULL) {
				continue;
			}
			CollisionBox box;
			proxy->GetWorldBox(&box);
			Vector3 boxMaximum;
			Vector3 boxMinimum;
			box.GetMaximum(&boxMaximum);
			box.GetMinimum(&boxMinimum);
			MinimizeCollisionVector(&minimum, &boxMinimum);
			MaximizeCollisionVector(&maximum, &boxMaximum);
		}
		valid = minimum.m_x <= maximum.m_x && minimum.m_y <= maximum.m_y && minimum.m_z <= maximum.m_z;
	}
	if (!valid) {
		minimum.m_x = -0.1f;
		minimum.m_y = -0.1f;
		minimum.m_z = -0.1f;
		maximum.m_x = 0.1f;
		maximum.m_y = 0.1f;
		maximum.m_z = 0.1f;
	}
	if (p_minimum != NULL) {
		if (minimum.m_x < p_minimum->m_x) {
			minimum.m_x = p_minimum->m_x;
		}
		if (minimum.m_y < p_minimum->m_y) {
			minimum.m_y = p_minimum->m_y;
		}
		if (minimum.m_z < p_minimum->m_z) {
			minimum.m_z = p_minimum->m_z;
		}
	}
	if (p_maximum != NULL) {
		if (!(maximum.m_x <= p_maximum->m_x)) {
			maximum.m_x = p_maximum->m_x;
		}
		if (!(maximum.m_y <= p_maximum->m_y)) {
			maximum.m_y = p_maximum->m_y;
		}
		if (!(maximum.m_z <= p_maximum->m_z)) {
			maximum.m_z = p_maximum->m_z;
		}
	}
	m_center.m_x = (minimum.m_x + maximum.m_x) * 0.5f;
	m_center.m_y = (minimum.m_y + maximum.m_y) * 0.5f;
	m_center.m_z = (minimum.m_z + maximum.m_z) * 0.5f;
	m_halfExtents.m_x = (maximum.m_x - minimum.m_x) * 0.5f;
	m_halfExtents.m_y = (maximum.m_y - minimum.m_y) * 0.5f;
	m_halfExtents.m_z = (maximum.m_z - minimum.m_z) * 0.5f;
	LegoFloat* axes = &m_axes[0].m_x;
	for (LegoU32 row = 0; row < 3; row++) {
		for (LegoU32 column = 0; column < 3; column++) {
			axes[row * 3 + column] = row == column ? 1.0f : 0.0f;
		}
	}
}
