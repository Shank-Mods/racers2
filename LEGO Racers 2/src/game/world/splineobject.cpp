#include "core/application/application.h"
#include "core/debug/diagnostics.h"
#include "core/strings/charbuffer128.h"
#include "game/objects/gameobjectdispatch.h"
#include "game/objects/gameobjectfactoryregistry.h"
#include "game/objects/gameobjectmodelbinding.h"
#include "game/world/editormodels.h"
#include "math/mathhelpers.h"
#include "math/spline.h"
#include "memory/memoryheap.h"
#include "render/core/renderer.h"
#include "render/debug/editorview.h"

#include <new.h>
#include <string.h>

// A curved path placed on a track ("cSpline", type 7): the object behind
// SplinePath. Cameras, AI and moving scenery follow it by name. In
// development mode it also shows an editor model: arrows along the curve and
// a line along each control point's tangent (SplinePath::MakeModel).

// Filled by the static initialiser at 0x004d0c70 (not annotated: compiler
// generated; roadmap step 4).
// GLOBAL: LEGORACERS2 0x0067b7c8
static CharBuffer128 g_splineControlPointModelPath(EDITOR_CONTROL_POINT_MODEL_PATH);

// Retail reads these from 0x006e4e20 and 0x006e4e58, filled by static
// initialisers of an unrecovered unit (0x004f4940, 0x004f4970).
static const Vector3 g_splineDefaultPoint = {0.0f, 0.0f, 7.0f};
static const Vector3 g_splineDefaultTangent = {0.0f, 1.0f, 0.0f};

struct SplineTemplate {
	GameObjectTemplate m_base; // 0x00
	LegoS32 m_closed;          // 0x34
	LegoS32 m_segmentCount;    // 0x38
	LegoU32 m_unk0x3c;         // 0x3c
	LegoFloat m_basisParameter; // 0x40
	SplineSegment m_segments[1]; // 0x44, m_segmentCount of them
};

struct SplineObject : GameObject {
	SplineObject(SplineTemplate* p_template);
	~SplineObject();

	SplineSegment* m_segments;     // 0x58
	LegoS32 m_closed;              // 0x5c
	LegoS32 m_segmentCount;        // 0x60
	LegoFloat m_basisParameter;    // 0x64
	LegoFloat m_totalLength;       // 0x68
	LegoS32 m_cachedSegmentIndex;  // 0x6c
	LegoS32 m_cachedSampleIndex;   // 0x70
	undefined m_unk0x74[0x174 - 0x74];
	SplineBasis* m_basis;          // 0x174
	ModelResource* m_editorModel;  // 0x178, development mode only

	SplinePath* AsPath() { return (SplinePath*) this; }
	void CopySegments(const SplineTemplate* p_template);
};
DECOMP_SIZE_ASSERT(SplineObject, 0x17c);
DECOMP_STATIC_ASSERT(offsetof(SplineObject, m_basis) == offsetof(SplinePath, m_basis));

GameObject* __fastcall DestroySplineObject(GameObject* p_object, void*, LegoU32 p_flags);
static void __fastcall InitializeSplineObject(GameObject* p_object, void*);

// Retail fills 0x0067b700 in the static initialiser 0x004d0c10 (a zero
// vector and w = 1); here it is constant data.
const LegoFloat g_editorModelRotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};

// Retail table 0x005369e8.
static const GameObjectDispatchView g_splineObjectDispatch = {
	&DestroySplineObject,
	&GameObjectBaseApplyChildTransform,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&InitializeSplineObject,
	&GameObjectBaseTrue,
	&GameObjectBaseZeroOneArgument,
	&GameObjectBaseRemove,
	&GameObjectBaseZero,
	&GameObjectBaseZero,
	&GameObjectBaseNoOp,
	&GameObjectBaseNoOp,
	&GameObjectBaseDrawChild,
	&GameObjectBaseNoOpOneArgument,
	&GameObjectBaseZero,
	&GameObjectBaseNoOpTwoArguments,
	&GameObjectBaseZero,
	&GameObjectBaseZeroTwoArguments,
	&GameObjectBaseUpdateRegion,
	&GameObjectBaseNoOpOneArgument
};

void SplineObject::CopySegments(const SplineTemplate* p_template)
{
	for (LegoS32 segment = 0; segment < m_segmentCount; segment++) {
		m_segments[segment] = p_template->m_segments[segment];
	}
}

// The record is always kept (flag 4).
// STUB: LEGORACERS2 0x004d0b90
static GameObject* __fastcall ConstructSpline(GameObjectFactoryEntry*, void*, LegoU32, GameObjectTemplate* p_template)
{
	if ((p_template->m_flags & 4) != 4) {
		p_template->m_flags |= 4;
	}
	void* storage = AllocateHeapMemory(sizeof(SplineObject));
	if (storage == NULL) {
		return NULL;
	}
	return new (storage) SplineObject((SplineTemplate*) p_template);
}

// STUB: LEGORACERS2 0x004d0c80
SplineObject::SplineObject(SplineTemplate* p_template) : GameObject(0x700, &p_template->m_base, NULL)
{
	m_segments = NULL;
	m_closed = p_template->m_closed;
	m_segmentCount = p_template->m_segmentCount;
	m_cachedSampleIndex = -1;
	m_cachedSegmentIndex = -1;
	m_basisParameter = p_template->m_basisParameter;
	m_editorModel = NULL;
	m_vtable = &g_splineObjectDispatch;
	SplineSegment* segments = (SplineSegment*) AllocateHeapMemory(m_segmentCount * sizeof(SplineSegment));
	if (segments != NULL) {
		// Each control point starts at retail's vectors 0x006e4e20 (0, 0, 7)
		// and 0x006e4e58 (0, 1, 0); the template's points replace them below.
		SplineSegment* segment = segments;
		for (LegoS32 remaining = m_segmentCount - 1; remaining >= 0; remaining--) {
			segment->m_vector0x00 = g_splineDefaultPoint;
			segment->m_vector0x0c = g_splineDefaultTangent;
			segment->m_flags = 0;
			segment++;
		}
	}
	m_segments = segments;
	void* basisStorage = AllocateHeapMemory(0x88);
	m_basis = basisStorage != NULL ? new (basisStorage) SplineBasis(3, m_basisParameter) : NULL;
	CopySegments(p_template);
	AsPath()->FUN_004d1a20();
	// Fork change: retail tests development mode only; the fork's
	// "/editorview" builds the model too (for splines with 2 or more points).
	if (ShouldBuildSplineEditorModel(m_segmentCount) != FALSE) {
		// Editor model: bind the control point model, then replace it with
		// the arrows and tangent lines built by SplinePath::MakeModel.
		if (m_segmentCount < 2) {
			ReportFatalError("Not enough control points");
		}
		LegoFloat position[3];
		position[0] = 0.0f;
		position[1] = 0.0f;
		position[2] = 0.0f;
		ConstructGameObjectModelBinding(
			this,
			NULL,
			(const LegoU8*) g_splineControlPointModelPath.m_data,
			position,
			g_editorModelRotation,
			1
		);
		void* storage = AllocateHeapMemory(sizeof(ModelResource));
		m_editorModel = storage != NULL ? InitializeEditorModel((ModelResource*) storage) : NULL;
		AsPath()->MakeModel(m_editorModel);
		((GameObjectModelBinding*) m_unk0x48)->m_model = m_editorModel;
	}
}

// FUNCTION: LEGORACERS2 0x004d0e70
GameObject* __fastcall DestroySplineObject(GameObject* p_object, void*, LegoU32 p_flags)
{
	((SplineObject*) p_object)->~SplineObject();
	if ((p_flags & 1) != 0) {
		FreeHeapMemory(p_object);
	}
	return p_object;
}

// Retail 0x004d0e90 (slot +0x10; inside the inventory entry at 0x004d0e70):
// copies the control points again from the record and recomputes the length.
static void __fastcall InitializeSplineObject(GameObject* p_object, void*)
{
	SplineObject* spline = (SplineObject*) p_object;
	spline->Initialize();
	spline->CopySegments((const SplineTemplate*) spline->m_template);
	spline->AsPath()->FUN_004d1a20();
	spline->m_cachedSampleIndex = -1;
	spline->m_cachedSegmentIndex = -1;
}

// STUB: LEGORACERS2 0x004d0ee0
SplineObject::~SplineObject()
{
	m_vtable = &g_splineObjectDispatch;
	// Fork change: ShouldBuildEditorModels in place of development mode.
	if (ShouldBuildEditorModels() != FALSE && m_unk0x48 != NULL) {
		((GameObjectModelBinding*) m_unk0x48)->ReleaseGameObjectModelBindingResources();
		DestroyGameObjectModelBindingForOwner(this, NULL);
		g_displayRenderer->ReleaseAuxiliaryResource(g_splineArrowMaterial);
		g_displayRenderer->ReleaseTextureResourceReference(g_splineArrowTexture, 1);
	}
	FreeHeapMemory(m_basis);
	FreeHeapMemory(m_segments);
}

static const LegoChar* __fastcall GetSplineFactoryClassName(GameObjectFactoryEntry* p_factory, void*)
{
	return p_factory->m_className.m_data;
}

// GLOBAL: LEGORACERS2 0x005369d8
static const GameObjectFactoryDispatch g_splineFactoryDispatch = {
	&GetSplineFactoryClassName,
	&ConstructSpline,
	(LegoU32(__fastcall*)(GameObjectFactoryEntry*, void*)) &GameObjectBaseZero,
	&GameObjectFactoryReturnZeroForFourArguments
};

struct SplineFactoryRegistration : GameObjectFactoryEntry {
	SplineFactoryRegistration() : GameObjectFactoryEntry("cSpline") { m_vtable = &g_splineFactoryDispatch; }
};

// Registered by the static initializer at 0x004d0b70.
// GLOBAL: LEGORACERS2 0x0067b7a8
static SplineFactoryRegistration g_splineFactoryRegistration;
