#include "physics/collision/collisionqueries.h"

// STUB: LEGORACERS2 0x004f53a0
LegoU32 CollisionSpatialIndex::QuerySphere(
	const Vector3* p_center,
	LegoFloat p_radius,
	LegoU32* p_tags
)
{
	CollisionQueryBounds bounds;
	InitializeCollisionQueryBoundsFromRadius(&bounds, NULL, p_center, p_radius);
	LegoU32 result = m_dynamicIndex->CollectCandidates(&bounds, p_tags);
	// Both temporary query constructors zero the SpatialIndexLink prefix;
	// retail still runs the link destructor, which detaches.
	((SpatialIndexLink*) &bounds)->Destroy();
	return result;
}
