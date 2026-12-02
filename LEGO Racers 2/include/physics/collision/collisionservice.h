#ifndef LR2_COLLISIONSERVICE_H
#define LR2_COLLISIONSERVICE_H

#include "physics/collision/collisionproxy.h"
#include "physics/collision/collisionspatialindex.h"

void InitializeCollisionServices();
void __cdecl DetachCollisionProxy(CollisionProxy* p_proxy);
void __cdecl AttachCollisionProxy(CollisionProxy* p_proxy);

struct CollisionServiceObject;
struct CollisionQueryResult;
struct CollisionServiceDispatch {
	typedef CollisionServiceObject*(__fastcall* Destroy)(CollisionServiceObject*, void*, LegoU32);
	typedef LegoU32(__fastcall* PrepareQuery)(void*, void*, LegoU32*);
	typedef LegoU32(__fastcall* QuerySphere)(void*, void*, const Vector3*, LegoFloat, LegoU32*);
	typedef LegoU32(__fastcall* QuerySegment)(void*, void*, const Vector3*, const Vector3*, CollisionQueryResult*);
	typedef void(__fastcall* SetTransform)(void*, void*, CollisionProxy*, const Vector3*, const Matrix3*, LegoS32);
	typedef void(__fastcall* SetPrimitivePosition)(void*, void*, CollisionProxy*, LegoS32, const Vector3*, LegoU32);
	typedef void(__fastcall* DetachAll)(void*, void*);
	typedef LegoFloat(__fastcall* Sweep)(void*, void*, CollisionProxy*, const Vector3*, LegoFloat);

	Destroy m_destroy;
	PrepareQuery m_prepareQuery;
	QuerySphere m_querySphere;
	QuerySegment m_querySegment;
	SetTransform m_setTransform;
	SetPrimitivePosition m_setPrimitivePosition;
	DetachAll m_detachAll;
	Sweep m_sweep;
};

struct CollisionModelView;
struct CollisionResource;
class Terrain;

struct CollisionServiceObject {
	CollisionProxy* CreateProxy(CollisionModelView* p_model, LegoU32 p_tag);
	CollisionResource* AddTerrain(Terrain* p_terrain);
	LegoU32 DestroyProxy(CollisionProxy** p_proxy);
	void DetachProxy(CollisionProxy* p_proxy);
	void AttachProxy(CollisionProxy* p_proxy);
	void* RelocateResourceData(void* p_data);
	LegoU32 FreeResourceData(void** p_data);
	void GenerateBoundingBoxInternal(
		CollisionResource** p_resource,
		CollisionProxy** p_proxies,
		LegoS32 p_count,
		const Vector3* p_minimum,
		const Vector3* p_maximum
	);

	const CollisionServiceDispatch* m_vtable;
};

void __fastcall SetCollisionProxyModel(CollisionServiceObject*, void*, CollisionProxy* p_proxy, void* p_model);

void __cdecl GenerateCollisionBoundingBox(
	void** p_resource,
	CollisionProxy** p_proxies,
	LegoS32 p_count,
	const Vector3* p_minimum,
	const Vector3* p_maximum
); // 4b98d0

extern CollisionServiceObject* g_collisionProxyService;
extern CollisionSpatialIndex* g_collisionSpatialIndex;

#endif // LR2_COLLISIONSERVICE_H
