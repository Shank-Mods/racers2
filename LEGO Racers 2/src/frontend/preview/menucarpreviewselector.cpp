#include "frontend/preview/menucarpreviewselector.h"

#include "frontend/preview/cardisplay.h"
#include "frontend/preview/menucarpreviewtuning.h"
#include "frontend/secondary/secondarymanager.h"
#include "frontend/secondary/secondarymanagerleases.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectrenderprep.h"
#include "math/floatround.h"
#include "math/vector3.h"
#include "memory/memoryheap.h"
#include "render/device/displayconfig.h"
#include "scene/lighting/gamelight.h"

#include <stddef.h>

// The preview camera's viewport rectangle in pixels, as SetGameObjectViewport
// stores it, and the projection fields ConfigureViewport writes.
struct PreviewCameraRectangle {
	undefined m_prefix[0x1a4];
	LegoFloat m_viewScale; // 0x1a4, field of view in degrees
	undefined m_gap0x1a8[0x1b0 - 0x1a8];
	LegoS32 m_left;    // 0x1b0
	LegoS32 m_top;     // 0x1b4
	LegoS32 m_width;   // 0x1b8
	LegoS32 m_height;  // 0x1bc
	LegoU32 m_enabled; // 0x1c0
};
DECOMP_STATIC_ASSERT(offsetof(PreviewCameraRectangle, m_viewScale) == 0x1a4);
DECOMP_STATIC_ASSERT(offsetof(PreviewCameraRectangle, m_left) == 0x1b0);
DECOMP_STATIC_ASSERT(offsetof(PreviewCameraRectangle, m_enabled) == 0x1c0);

static inline LegoS32 RoundPreviewPixel(LegoFloat p_value)
{
	LegoS32 result;
#if LR2_MSVC_X86_TRICKS
	__asm {
		fld p_value
		fistp result
	}
#else
	result = RoundToNearestEvenInt(p_value);
#endif
	return result;
}

static void __fastcall CarPreviewUpdateBounds(MenuWidgetBase* p_widget, void*)
{
	((MenuCarPreviewSelector*) p_widget)->UpdateBounds();
}

static void __fastcall CarPreviewSetFont(MenuWidgetBase* p_widget, void*, BitmapFont* p_font)
{
	((MenuCarPreviewSelector*) p_widget)->SetFont(p_font);
}

static void __fastcall CarPreviewRelease(MenuWidgetBase* p_widget, void*)
{
	((MenuCarPreviewSelector*) p_widget)->ReleaseResources();
}

static void __fastcall CarPreviewReset(MenuWidgetBase* p_widget, void*)
{
	((MenuCarPreviewSelector*) p_widget)->Reset();
}

static LegoU32 __fastcall CarPreviewInput(MenuWidgetBase* p_widget, void*, LegoU32* p_result, const LegoU32* p_input)
{
	return ((MenuCarPreviewSelector*) p_widget)->HandleInput(p_result, p_input);
}

static void __fastcall CarPreviewClip(
	MenuWidgetBase* p_widget,
	void*,
	const LegoFloat* p_topLeft,
	const LegoFloat* p_bottomRight
)
{
	((MenuCarPreviewSelector*) p_widget)->SetClipRectangle(p_topLeft, p_bottomRight);
}

const MenuWidgetDispatch g_menuCarPreviewSelectorDispatch =
	{CarPreviewUpdateBounds, CarPreviewSetFont, CarPreviewRelease, CarPreviewReset, CarPreviewInput, CarPreviewClip};

// STUB: LEGORACERS2 0x0042b690
MenuCarPreviewSelector::MenuCarPreviewSelector() : MenuWidgetBase(-1)
{
	m_vtable = &g_menuCarPreviewSelectorDispatch;
	m_cameraLease = -1;
	m_disabled = 0;
	m_count = 0;
	m_selection = 0;
	m_camera = NULL;
	m_carDisplay = NULL;
	m_ambient = NULL;
	m_ambientLease = -1;
	m_lights[0] = m_lights[1] = NULL;
	m_lightLeases[0] = m_lightLeases[1] = -1;
	m_size[0] = m_size[1] = 0.0f;
	m_position[0] = m_position[1] = 0.0f;
}

// STUB: LEGORACERS2 0x0042b710
void MenuCarPreviewSelector::SetFont(BitmapFont* p_font)
{
	m_font = p_font;
	m_carDisplay = AllocateHeapMemory(sizeof(CarDisplay));
	if (m_carDisplay != NULL) {
		CarDisplay* display = (CarDisplay*) m_carDisplay;
		display->m_resourceTable = ((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x74;
		display->m_activeCount = 0;
		display->m_selectedChoice = 0;
	}
	((CarDisplay*) m_carDisplay)->Initialize();
}

// FUNCTION: LEGORACERS2 0x0042b770
void MenuCarPreviewSelector::ReleaseResources()
{
	SecondaryManager* manager = (SecondaryManager*) g_gameController.m_secondaryManager;
	if (m_cameraLease != -1) {
		manager->ReleasePreviewCamera(&m_camera, m_cameraLease);
		m_cameraLease = -1;
	}
	ReleaseLighting();
	((CarDisplay*) m_carDisplay)->Release();
	FreeHeapMemory(m_carDisplay);
}

// STUB: LEGORACERS2 0x0042b7c0
void MenuCarPreviewSelector::Initialize(
	LegoS32 p_initialValue,
	const LegoFloat* p_position,
	LegoFloat p_scale,
	LegoU32 p_disabled,
	LegoBool32 p_lighting,
	LegoU32 p_wrap
)
{
	BeginState();
	m_initialValue = p_initialValue;
	m_unk0x14 = p_wrap;
	m_disabled = p_disabled;
	m_count = 0;
	m_selection = 0;
	SecondaryManager* manager = (SecondaryManager*) g_gameController.m_secondaryManager;
	m_cameraLease = manager->AcquirePreviewCamera(&m_camera);
	m_size[0] = p_scale * g_menuCarPreviewTuning.m_size[0];
	m_size[1] = p_scale * g_menuCarPreviewTuning.m_size[1];
	m_position[0] = p_position[0];
	m_position[1] = p_position[1] + m_size[1] * 0.5f;
	((CarDisplay*) m_carDisplay)->m_resourceTable =
		((SecondaryManager*) g_gameController.m_secondaryManager)->m_unk0x74;
	if (p_lighting != FALSE) {
		InitializeLighting();
	}
	ConfigureViewport(m_position, m_size);
	if (m_disabled == 0) {
		DecompThiscallVoid(&m_vtable->m_updateBounds, this);
		LegoFloat center[2] = {(m_bounds[0] + m_bounds[2]) * 0.5f, (m_bounds[1] + m_bounds[3]) * 0.5f};
		CreateChildSprites(center, center[0] - m_bounds[0], -1, 1.0f);
	}
	DecompThiscallVoid(&m_vtable->m_updateBounds, this);
}

// FUNCTION: LEGORACERS2 0x0042b900
void MenuCarPreviewSelector::AddChoice(LegoS32 p_choice)
{
	m_choices[m_count] = p_choice;
	++m_count;
}

// STUB: LEGORACERS2 0x0042b920
void MenuCarPreviewSelector::SelectChoice(LegoS32 p_index)
{
	static const LegoFloat identity[4] = {0.0f, 0.0f, 0.0f, 1.0f};
	m_selection = p_index;
	((CarDisplay*) m_carDisplay)->ApplyCarDisplayChoice((const LegoU32*) (size_t) (LegoU32) m_choices[p_index], &g_menuCarPreviewTuning.m_vehicleParameters[0], identity, 1);
}

// STUB: LEGORACERS2 0x0042b990
LegoU32 MenuCarPreviewSelector::HandleInput(LegoU32* p_result, const LegoU32* p_input)
{
	*p_result = 0xffffffff;
	if (m_disabled == 0) {
		LegoS32 direction = GetNavigationDirection(p_input, 1);
		if (direction != 0) {
			void* choice;
			LegoS32 previous = m_selection;
			do {
				m_selection += direction;
				if (m_selection < 0) {
					if (m_unk0x14 != 0) {
						m_selection = m_count - 1;
					}
					else {
						m_selection = 0;
					}
				}
				else if (m_selection > m_count - 1) {
					m_selection = m_unk0x14 == 0 ? m_count - 1 : 0;
				}
				choice = (void*) (size_t) m_choices[m_selection];
				if (*(LegoU32*) choice != 0 || m_selection == previous) {
					break;
				}
			} while (TRUE);
			if (m_selection != previous) {
				SelectChoice(m_selection);
				*p_result = 3;
			}
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x0042baa0
void MenuCarPreviewSelector::Reset()
{
	if (m_disabled == 0) {
		ReleaseChildSprites();
	}
	ResetState();
	SecondaryManager* manager = (SecondaryManager*) g_gameController.m_secondaryManager;
	if (m_cameraLease != -1) {
		manager->ReleasePreviewCamera(&m_camera, m_cameraLease);
		m_cameraLease = -1;
	}
	ReleaseLighting();
	((CarDisplay*) m_carDisplay)->Reset();
}

// STUB: LEGORACERS2 0x0042bb00
void MenuCarPreviewSelector::SetClipRectangle(const LegoFloat* p_topLeft, const LegoFloat* p_bottomRight)
{
	SetChildClipRectangle(p_topLeft, p_bottomRight);
	LegoFloat size[2] = {p_bottomRight[0] - p_topLeft[0], p_bottomRight[1] - p_topLeft[1]};
	if (size[0] > m_size[0]) {
		size[0] = m_size[0];
	}
	if (size[1] > m_size[1]) {
		size[1] = m_size[1];
	}
	ConfigureViewport(m_position, size);
}

// STUB: LEGORACERS2 0x0042bb90
void MenuCarPreviewSelector::UpdateBounds()
{
	LegoFloat right;
	MenuWidgetBase::UpdateBounds();
	LegoFloat width = (LegoFloat) (LegoS32) g_displayConfiguration->m_width;
	LegoFloat height = (LegoFloat) (LegoS32) g_displayConfiguration->m_height;
	if (width >= 0.001f && height >= 0.001f) {
		PreviewCameraRectangle* camera;
		LegoFloat top;
		LegoFloat bottom;
		camera = (PreviewCameraRectangle*) m_camera;
		LegoFloat inverseWidth = 1.0f / width;
		LegoFloat left = (LegoFloat) camera->m_left * inverseWidth;
		LegoFloat inverseHeight = 1.0f / height;
		top = (LegoFloat) camera->m_top * inverseHeight;
		bottom = top;
		right = left + ((LegoFloat) camera->m_width * inverseWidth);
		bottom += ((LegoFloat) camera->m_height * inverseHeight);
		if (left < m_bounds[0]) {
			m_bounds[0] = left;
		}
		if (top < m_bounds[1]) {
			m_bounds[1] = top;
		}
		if (right > m_bounds[2]) {
			m_bounds[2] = right;
		}
		if (bottom > m_bounds[3]) {
			m_bounds[3] = bottom;
		}
	}
}

// FUNCTION: LEGORACERS2 0x0042bc90
LegoS32 MenuCarPreviewSelector::GetChoice(LegoS32* p_choice)
{
	*p_choice = m_choices[m_selection];
	return m_selection;
}

// STUB: LEGORACERS2 0x0042bcb0
void MenuCarPreviewSelector::InitializeLighting()
{
	SecondaryManager* manager = (SecondaryManager*) g_gameController.m_secondaryManager;
	if (m_ambientLease == -1) {
		m_ambientLease = manager->AcquireMenuPreviewAmbient(&m_ambient);
	}
	for (LegoS32 i = 0; i < 2; ++i) {
		if (m_lightLeases[i] == -1) {
			m_lightLeases[i] = manager->AcquireMenuPreviewLight(&m_lights[i]);
		}
	}
	GameAmbientLight* ambient = (GameAmbientLight*) m_ambient;
	for (LegoS32 c = 0; c < 4; ++c) {
		ambient->m_color[c] = g_menuCarPreviewTuning.m_ambientColor[c];
	}
	ambient->ApplyToRenderer();
	GameDirectionalLight* second = (GameDirectionalLight*) m_lights[1];
	GameDirectionalLight* first = (GameDirectionalLight*) m_lights[0];
	for (LegoS32 channel = 0; channel < 4; ++channel) {
		((LegoFloat*) &first->m_properties.m_ambient)[channel] = g_menuCarPreviewTuning.m_firstAmbient[channel];
		((LegoFloat*) &first->m_properties.m_diffuse)[channel] = g_menuCarPreviewTuning.m_firstDiffuse[channel];
		((LegoFloat*) &first->m_properties.m_specular)[channel] = g_menuCarPreviewTuning.m_firstSpecular[channel];
		((LegoFloat*) &second->m_properties.m_ambient)[channel] = g_menuCarPreviewTuning.m_secondAmbient[channel];
		((LegoFloat*) &second->m_properties.m_diffuse)[channel] = g_menuCarPreviewTuning.m_secondDiffuse[channel];
		((LegoFloat*) &second->m_properties.m_specular)[channel] = g_menuCarPreviewTuning.m_secondSpecular[channel];
	}
	first->m_direction = g_menuCarPreviewTuning.m_firstDirection;
	second->m_direction = g_menuCarPreviewTuning.m_secondDirection;
	first->m_properties.SetEnabled(TRUE);
	first->UpdateRendererLight();
	second->m_properties.SetEnabled(TRUE);
	second->UpdateRendererLight();
}

// STUB: LEGORACERS2 0x0042bea0
void MenuCarPreviewSelector::ReleaseLighting()
{
	SecondaryManager* manager = (SecondaryManager*) g_gameController.m_secondaryManager;
	if (m_ambientLease != -1) {
		manager->ReleaseMenuPreviewAmbient(&m_ambient, m_ambientLease);
		m_ambientLease = -1;
	}
	for (LegoS32 i = 0; i < 2; ++i) {
		if (m_lightLeases[i] != -1) {
			manager->ReleaseMenuPreviewLight(&m_lights[i], m_lightLeases[i]);
			m_lightLeases[i] = -1;
		}
	}
}

// STUB: LEGORACERS2 0x0042bf00
void MenuCarPreviewSelector::ConfigureViewport(const LegoFloat* p_position, const LegoFloat* p_size)
{
	if (m_camera != NULL) {
		PreviewCameraRectangle* camera = (PreviewCameraRectangle*) m_camera;
		if (p_size[0] >= 0.01f && p_size[1] >= 0.01f) {
			// p_position is the centre of the preview (Initialize stores the
			// vertically centred selector position), so the viewport's top-left
			// corner is the centre minus half the size: retail multiplies the
			// size by -0.5 and adds the position (0x0042bf4e..0x0042bf6e), the
			// same as the character preview at 0x0042cca0.
			LegoFloat left = p_size[0] * -0.5f + p_position[0];
			LegoFloat top = p_size[1] * -0.5f + p_position[1];
			LegoFloat width = (LegoFloat) (LegoS32) g_displayConfiguration->m_width;
			LegoFloat height = (LegoFloat) (LegoS32) g_displayConfiguration->m_height;
			((GameObjectView*) camera)->SetGameObjectViewport(
				RoundPreviewPixel(left * width),
				RoundPreviewPixel(top * height),
				RoundPreviewPixel(p_size[0] * width),
				RoundPreviewPixel(p_size[1] * height)
			);
			camera->m_viewScale = 25.0f;
			((GameObjectView*) camera)->UpdateGameObjectRenderGeometry();
			Vector3 target = {
				g_menuCarPreviewTuning.m_cameraPosition.m_x + g_menuCarPreviewTuning.m_targetOffset.m_x,
				g_menuCarPreviewTuning.m_cameraPosition.m_y + g_menuCarPreviewTuning.m_targetOffset.m_y,
				g_menuCarPreviewTuning.m_cameraPosition.m_z + g_menuCarPreviewTuning.m_targetOffset.m_z
			};
			Vector3 up = {0.0f, 1.0f, 0.0f};
			DecompThiscallFunction(
				&SetGameObjectLookAt,
				camera,
				&g_menuCarPreviewTuning.m_cameraPosition,
				&target,
				&up
			);
		}
		else {
			camera->m_enabled = 0;
		}
	}
}
