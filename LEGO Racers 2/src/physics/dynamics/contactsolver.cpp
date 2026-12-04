#include "physics/collision/collisioncontacts.h"
#include "physics/collision/collisionservice.h"
#include "physics/dynamics/contactimpulse.h"
#include "floatorder.h"

// GLOBAL: LEGORACERS2 0x005368dc
LegoFloat g_contactResponseThreshold = 0.3f;

namespace
{
struct ContactLifecycleDispatch {
	typedef LegoBool32(__fastcall* Predicate)(PhysicalLifecycleState*, void*, LegoU32);
	typedef void(__fastcall* ContactAction)(PhysicalLifecycleState*, void*, CollisionContact*);
	typedef const Vector3*(__fastcall* Position)(PhysicalLifecycleState*, void*);
	typedef LegoBool32(__fastcall* Filter)(PhysicalLifecycleState*, void*, CollisionContact*);
	typedef void(__fastcall* ImpulseAction)(PhysicalLifecycleState*, void*, CollisionContact*, ContactImpulseBody*);
	Predicate m_isActive;
	undefined m_unknown0x04[0x10 - 0x04];
	ContactAction m_contact;
	Position m_position;
	undefined m_unknown0x18[0x34 - 0x18];
	Filter m_filter;
	undefined m_unknown0x38[4];
	ImpulseAction m_impulse;
};
DECOMP_SIZE_ASSERT(ContactLifecycleDispatch, 0x40);
DECOMP_STATIC_ASSERT(offsetof(ContactLifecycleDispatch, m_filter) == 0x34);

inline const ContactLifecycleDispatch* ContactDispatch(PhysicalLifecycleState* p_body)
{
	return (const ContactLifecycleDispatch*) p_body->m_base.m_vtable;
}

inline void SnapshotImpulseBody(ContactImpulseBody& p_snapshot, PhysicalLifecycleState* p_body)
{
	p_snapshot.m_linearMomentum = &p_body->m_linearMomentum;
	p_snapshot.m_angularMomentum = &p_body->m_angularMomentum;
	p_snapshot.m_inverseMass = p_body->m_inverseMass;
	p_snapshot.m_inverseInertia = &p_body->m_inverseInertiaTensor;
	p_snapshot.m_restitution = p_body->m_contactResponse;
}

inline void ApplyImpulseBody(PhysicalLifecycleState* p_body, const ContactImpulseBody& p_snapshot)
{
	p_body->m_linearMomentum.m_x += p_snapshot.m_linearImpulse.m_x;
	p_body->m_linearMomentum.m_y += p_snapshot.m_linearImpulse.m_y;
	p_body->m_linearMomentum.m_z += p_snapshot.m_linearImpulse.m_z;
	p_body->m_angularMomentum.m_x += p_snapshot.m_angularImpulse.m_x;
	p_body->m_angularMomentum.m_y += p_snapshot.m_angularImpulse.m_y;
	p_body->m_angularMomentum.m_z += p_snapshot.m_angularImpulse.m_z;
	p_body->UpdateAndClampVelocities();
}
} // namespace

// STUB: LEGORACERS2 0x004e6ad0
LegoS32 GameManager::SolveContacts(CollisionContact** p_contacts)
{
	if (g_collisionProxyService == NULL) {
		return 0;
	}
	LegoS32 count =
		(LegoS32)
			DecompThiscall(&g_collisionProxyService->m_vtable->m_prepareQuery, g_collisionProxyService, (LegoU32*) p_contacts);
	for (LegoS32 i = 0; i < count; ++i) {
		CollisionContact& contact = (*p_contacts)[i];
		PhysicalLifecycleState* first = (PhysicalLifecycleState*) contact.m_first;
		PhysicalLifecycleState* second = (PhysicalLifecycleState*) contact.m_second;
		if (!DecompThiscall(&ContactDispatch(first)->m_isActive, first, 1)) {
			contact.SwapParticipants(NULL, contact.m_first, contact.m_second);
			second = first;
			first = (PhysicalLifecycleState*) contact.m_first;
		}
		// ((first - second) + point) + penetration * axis, in this grouping
		// as retail (VC6 merged the three updates and regrouped them).
		const Vector3* firstPosition = DecompThiscall(&ContactDispatch(first)->m_position, first);
		Vector3 offset = *firstPosition;
		const Vector3* secondPosition = DecompThiscall(&ContactDispatch(second)->m_position, second);
		offset.m_x = KeepFloatOrder(KeepFloatOrder(offset.m_x - secondPosition->m_x) + contact.m_point.m_x);
		offset.m_y = KeepFloatOrder(KeepFloatOrder(offset.m_y - secondPosition->m_y) + contact.m_point.m_y);
		offset.m_z = KeepFloatOrder(KeepFloatOrder(offset.m_z - secondPosition->m_z) + contact.m_point.m_z);
		contact.m_secondOffset.m_x = contact.m_penetration * contact.m_separationAxis.m_x + offset.m_x;
		contact.m_secondOffset.m_y = contact.m_penetration * contact.m_separationAxis.m_y + offset.m_y;
		contact.m_secondOffset.m_z = contact.m_penetration * contact.m_separationAxis.m_z + offset.m_z;
	}
	for (LegoU32 pass = 0; pass < 2; ++pass) {
		bool applied = false;
		for (LegoS32 i = 0; i < count; ++i) {
			CollisionContact& contact = (*p_contacts)[i];
			PhysicalLifecycleState* first = (PhysicalLifecycleState*) contact.m_first;
			PhysicalLifecycleState* second = (PhysicalLifecycleState*) contact.m_second;
			contact.m_relativeVelocity.Cross(&first->m_worldAngularVelocity, &contact.m_point);
			contact.m_relativeVelocity.m_x += first->m_linearVelocity.m_x;
			contact.m_relativeVelocity.m_y += first->m_linearVelocity.m_y;
			contact.m_relativeVelocity.m_z += first->m_linearVelocity.m_z;
			if (DecompThiscall(&ContactDispatch(second)->m_isActive, second, 0)) {
				Vector3 velocity;
				velocity.Cross(&second->m_worldAngularVelocity, &contact.m_secondOffset);
				contact.m_relativeVelocity.m_x -= velocity.m_x + second->m_linearVelocity.m_x;
				contact.m_relativeVelocity.m_y -= velocity.m_y + second->m_linearVelocity.m_y;
				contact.m_relativeVelocity.m_z -= velocity.m_z + second->m_linearVelocity.m_z;
			}
			LegoFloat normalVelocity = contact.m_normal.m_x * contact.m_relativeVelocity.m_x +
									   contact.m_normal.m_y * contact.m_relativeVelocity.m_y +
									   contact.m_normal.m_z * contact.m_relativeVelocity.m_z;
			if (g_contactResponseThreshold * -0.5f < normalVelocity) {
				contact.m_flags = normalVelocity < g_contactResponseThreshold ? 2 : 0x10;
			}
			else {
				contact.m_flags = 1;
				first->m_base.m_stateFlags &= ~2;
				second->m_base.m_stateFlags &= ~2;
			}
			LegoBool32 firstFiltered = DecompThiscall(&ContactDispatch(first)->m_filter, first, &contact);
			LegoBool32 secondFiltered = DecompThiscall(&ContactDispatch(second)->m_filter, second, &contact);
			if (firstFiltered || secondFiltered) {
				contact.m_flags &= 0x40;
				continue;
			}
			DecompThiscallVoid(&ContactDispatch(first)->m_contact, first, &contact);
			DecompThiscallVoid(&ContactDispatch(second)->m_contact, second, &contact);
			if (contact.m_flags != 1) {
				continue;
			}
			ContactImpulseBody firstBody;
			SnapshotImpulseBody(firstBody, first);
			applied = true;
			if (!DecompThiscall(&ContactDispatch(second)->m_isActive, second, 0)) {
				SeparateContactFromStaticBody(first, &contact);
				firstBody.m_restitution *= second->m_contactResponse;
				ComputeSingleBodyContactImpulse(&firstBody, &contact);
				DecompThiscallVoid(&ContactDispatch(first)->m_impulse, first, &contact, &firstBody);
			}
			else if (!DecompThiscall(&ContactDispatch(second)->m_isActive, second, 1)) {
				SeparateContactFromStaticBody(first, &contact);
				ContactImpulseBody secondBody;
				SnapshotImpulseBody(secondBody, second);
				ComputeTwoBodyContactImpulse(&firstBody, &secondBody, &contact);
				DecompThiscallVoid(&ContactDispatch(first)->m_impulse, first, &contact, &firstBody);
				DecompThiscallVoid(&ContactDispatch(second)->m_impulse, second, &contact, &secondBody);
			}
			else {
				SeparateContactBodies(first, second, &contact);
				ContactImpulseBody secondBody;
				SnapshotImpulseBody(secondBody, second);
				ComputeTwoBodyContactImpulse(&firstBody, &secondBody, &contact);
				DecompThiscallVoid(&ContactDispatch(first)->m_impulse, first, &contact, &firstBody);
				DecompThiscallVoid(&ContactDispatch(second)->m_impulse, second, &contact, &secondBody);
				ApplyImpulseBody(second, secondBody);
			}
			ApplyImpulseBody(first, firstBody);
			first->m_base.m_owner->m_flags &= ~2;
			second->m_base.m_owner->m_flags &= ~2;
		}
		if (!applied) {
			return count;
		}
	}
	return count;
}
