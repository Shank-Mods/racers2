#include "frontend/preview/menucharacterpreviewselector.h"

#include "frontend/preview/menucharacterpreviewtuning.h"
#include "frontend/secondary/secondarymanagerleases.h"
#include "game/character/charactervisual.h"
#include "game/controller/gamecontroller.h"
#include "game/objects/gameobjectrenderprep.h"
#include "math/floatround.h"
#include "render/device/displayconfig.h"
#include "scene/lighting/gamelight.h"

#include <string.h>

struct MenuPreviewCameraRectangleView {
	undefined m_prefix[0x1a4];
	LegoFloat m_viewScale;
	undefined m_gap0x1a8[8];
	LegoS32 m_left;
	LegoS32 m_top;
	LegoS32 m_width;
	LegoS32 m_height;
	LegoU32 m_enabled;
};
DECOMP_STATIC_ASSERT(offsetof(MenuPreviewCameraRectangleView, m_width) == 0x1b8);
DECOMP_STATIC_ASSERT(offsetof(MenuPreviewCameraRectangleView, m_enabled) == 0x1c0);

static inline LegoS32 RoundPreviewPixel(LegoFloat p_value)
{
	// FISTP observes the current x87 rounding mode; a C++ cast truncates.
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

static void __fastcall CharacterPreviewBounds(MenuWidgetBase* p_widget, void*)
{
	((MenuCharacterPreviewSelector*) p_widget)->UpdateBounds();
}
static void __fastcall CharacterPreviewRelease(MenuWidgetBase* p_widget, void*)
{
	((MenuCharacterPreviewSelector*) p_widget)->ReleasePreviewResources();
}
static void __fastcall CharacterPreviewReset(MenuWidgetBase* p_widget, void*)
{
	((MenuCharacterPreviewSelector*) p_widget)->Reset();
}
static LegoU32 __fastcall CharacterPreviewInput(
	MenuWidgetBase* p_widget,
	void*,
	LegoU32* p_result,
	const LegoU32* p_input
)
{
	return ((MenuCharacterPreviewSelector*) p_widget)->HandleInput(p_result, p_input);
}
static void __fastcall CharacterPreviewClip(
	MenuWidgetBase* p_widget,
	void*,
	const LegoFloat* p_first,
	const LegoFloat* p_second
)
{
	((MenuCharacterPreviewSelector*) p_widget)->SetClipRectangle(p_first, p_second);
}

const MenuWidgetDispatch g_menuCharacterPreviewSelectorDispatch = {
	CharacterPreviewBounds,
	SetMenuWidgetFont,
	CharacterPreviewRelease,
	CharacterPreviewReset,
	CharacterPreviewInput,
	CharacterPreviewClip
};

// STUB: LEGORACERS2 0x0042c410
MenuCharacterPreviewSelector::MenuCharacterPreviewSelector() : MenuWidgetBase(-1)
{
	m_disabled = 0;
	for (LegoS32 index = 0; index < 10; ++index) {
		for (LegoS32 part = 0; part < 4; ++part) {
			m_choices[index].m_parts[part] = 0;
		}
	}
	m_count = m_selection = 0;
	m_camera = m_previewObject = m_ambient = NULL;
	m_cameraLease = m_previewLease = m_ambientLease = -1;
	for (LegoS32 light = 0; light < 2; ++light) {
		m_lights[light] = NULL;
		m_lightLeases[light] = -1;
	}
	m_size[0] = m_size[1] = m_position[0] = m_position[1] = 0;
	m_vtable = &g_menuCharacterPreviewSelectorDispatch;
}

// STUB: LEGORACERS2 0x0042c4b0
void MenuCharacterPreviewSelector::ReleasePreviewResources()
{
	SecondaryManager* manager = (SecondaryManager*) g_gameController.m_secondaryManager;
	if (m_cameraLease != -1) {
		manager->ReleasePreviewCamera(&m_camera, m_cameraLease);
		m_cameraLease = -1;
	}
	if (m_previewLease != -1) {
		manager->ReleasePreviewCharacter(&m_previewObject, m_previewLease);
		m_previewLease = -1;
	}
	ReleaseLighting();
}

// FUNCTION: LEGORACERS2 0x0042c670
void MenuCharacterPreviewSelector::AddChoice(const MenuCharacterPreviewChoice* p_choice)
{
	m_choices[m_count] = *p_choice;
	++m_count;
}

// FUNCTION: LEGORACERS2 0x0042c6b0
void MenuCharacterPreviewSelector::SelectChoice(LegoS32 p_index)
{
	m_selection = p_index;
	ApplyChoice(p_index);
}

// FUNCTION: LEGORACERS2 0x0042c6d0
LegoU32 MenuCharacterPreviewSelector::HandleInput(LegoU32* p_result, const LegoU32* p_input)
{
	LegoS32 previous;
	*p_result = 0xffffffff;
	if (m_disabled == 0) {
		LegoS32 direction = GetNavigationDirection(p_input, 1);
		if (direction != 0) {
			previous = m_selection;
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
					if (!m_unk0x14) {
						m_selection = m_count - 1;
					}
					else {
						m_selection = 0;
					}
				}
				const MenuCharacterPreviewChoice& choice = m_choices[m_selection];
				if ((choice.m_parts[0] >= 0 && 0 <= choice.m_parts[1] && choice.m_parts[2] >= 0 &&
					 choice.m_parts[3] >= 0) ||
					m_selection == previous) {
					break;
				}
			} while (TRUE);
			if (m_selection != previous) {
				ApplyChoice(m_selection);
				*p_result = 3;
			}
		}
	}
	return 0;
}

// STUB: LEGORACERS2 0x0042c7a0
void MenuCharacterPreviewSelector::Reset()
{
	if (m_disabled == 0) {
		ReleaseChildSprites();
	}
	ResetState();
	ReleasePreviewResources();
}

// STUB: LEGORACERS2 0x0042c810
void MenuCharacterPreviewSelector::ApplyChoice(LegoS32 p_index)
{
	CharacterVisual* character = (CharacterVisual*) m_previewObject;
	const MenuCharacterPreviewChoice& choice = m_choices[p_index];
	character->SetHeadModel(choice.m_parts[0]);
	character->SetFaceGroup(choice.m_parts[1]);
	character->SetFaceVariant(0);
	character->SetTorsoTexture(choice.m_parts[2], 0);
	character->SetLegTexture(choice.m_parts[3]);
}

// STUB: LEGORACERS2 0x0042c880
void MenuCharacterPreviewSelector::SetClipRectangle(const LegoFloat* p_first, const LegoFloat* p_second)
{
	SetChildClipRectangle(p_first, p_second);
	LegoFloat size[2] = {p_second[0] - p_first[0], p_second[1] - p_first[1]};
	if (size[0] > m_size[0]) {
		size[0] = m_size[0];
	}
	if (size[1] > m_size[1]) {
		size[1] = m_size[1];
	}
	ConfigureViewport(m_position, size);
}

// STUB: LEGORACERS2 0x0042c910
void MenuCharacterPreviewSelector::UpdateBounds()
{
	LegoFloat top;
	MenuWidgetBase::UpdateBounds();
	LegoFloat width = (LegoFloat) (LegoS32) g_displayConfiguration->m_width;
	LegoFloat height = (LegoFloat) (LegoS32) g_displayConfiguration->m_height;
	if (width >= 0.001f && height >= 0.001f) {
		LegoFloat left;
		LegoFloat scaleY;
		LegoFloat scaleX;
		LegoFloat bottom;
		scaleX = 1.0f / width;
		MenuPreviewCameraRectangleView* camera = (MenuPreviewCameraRectangleView*) m_camera;
		left = (LegoFloat) camera->m_left * scaleX;
		scaleY = 1.0f / height;
		top = (LegoFloat) camera->m_top * scaleY;
		bottom = top;
		LegoFloat right = (LegoFloat) camera->m_width * scaleX + left;
		bottom += ((LegoFloat) camera->m_height * scaleY);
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

// FUNCTION: LEGORACERS2 0x0042ca10
LegoS32 MenuCharacterPreviewSelector::GetChoice(MenuCharacterPreviewChoice* p_choice)
{
	*p_choice = m_choices[m_selection];
	return m_selection;
}

// STUB: LEGORACERS2 0x0042ca50
void MenuCharacterPreviewSelector::InitializeLighting()
{
	SecondaryManager* manager = (SecondaryManager*) g_gameController.m_secondaryManager;
	if (m_ambientLease == -1) {
		m_ambientLease = manager->AcquireMenuPreviewAmbient(&m_ambient);
	}
	for (LegoS32 index = 0; index < 2; ++index) {
		if (m_lightLeases[index] == -1) {
			m_lightLeases[index] = manager->AcquireMenuPreviewLight(&m_lights[index]);
		}
	}
	GameAmbientLight* ambient = (GameAmbientLight*) m_ambient;
	memcpy(ambient->m_color, g_menuCharacterPreviewTuning.m_ambientColor, sizeof(ambient->m_color));
	ambient->ApplyToRenderer();
	GameDirectionalLight* first = (GameDirectionalLight*) m_lights[0];
	memcpy(&first->m_properties.m_ambient, g_menuCharacterPreviewTuning.m_firstAmbient, sizeof(D3DCOLORVALUE));
	memcpy(&first->m_properties.m_diffuse, g_menuCharacterPreviewTuning.m_firstDiffuse, sizeof(D3DCOLORVALUE));
	memcpy(&first->m_properties.m_specular, g_menuCharacterPreviewTuning.m_firstSpecular, sizeof(D3DCOLORVALUE));
	first->m_direction = g_menuCharacterPreviewTuning.m_firstDirection;
	first->m_properties.SetEnabled(1);
	first->UpdateRendererLight();
	GameDirectionalLight* second = (GameDirectionalLight*) m_lights[1];
	memcpy(&second->m_properties.m_ambient, g_menuCharacterPreviewTuning.m_secondAmbient, sizeof(D3DCOLORVALUE));
	memcpy(&second->m_properties.m_diffuse, g_menuCharacterPreviewTuning.m_secondDiffuse, sizeof(D3DCOLORVALUE));
	memcpy(&second->m_properties.m_specular, g_menuCharacterPreviewTuning.m_secondSpecular, sizeof(D3DCOLORVALUE));
	second->m_direction = g_menuCharacterPreviewTuning.m_secondDirection;
	second->m_properties.SetEnabled(1);
	second->UpdateRendererLight();
}

// STUB: LEGORACERS2 0x0042cc40
void MenuCharacterPreviewSelector::ReleaseLighting()
{
	SecondaryManager* manager = (SecondaryManager*) g_gameController.m_secondaryManager;
	if (m_ambientLease != -1) {
		manager->ReleaseMenuPreviewAmbient(&m_ambient, m_ambientLease);
		m_ambientLease = -1;
	}
	for (LegoS32 index = 0; index < 2; ++index) {
		if (m_lightLeases[index] != -1) {
			manager->ReleaseMenuPreviewLight(&m_lights[index], m_lightLeases[index]);
			m_lightLeases[index] = -1;
		}
	}
}

// STUB: LEGORACERS2 0x0042cca0
void MenuCharacterPreviewSelector::ConfigureViewport(const LegoFloat* p_position, const LegoFloat* p_size)
{
	LegoS32 viewportHeight;
	LegoFloat left;
	if (m_camera != NULL) {
		MenuPreviewCameraRectangleView* camera = (MenuPreviewCameraRectangleView*) m_camera;
		if (p_size[0] >= 0.01f && p_size[1] >= 0.01f) {
			LegoFloat top = p_position[1] + p_size[1] * -0.5f;
			left = p_position[0] + p_size[0] * -0.5f;
			LegoFloat width = (LegoFloat) (LegoS32) g_displayConfiguration->m_width;
			LegoFloat height = (LegoFloat) (LegoS32) g_displayConfiguration->m_height;
			viewportHeight = RoundPreviewPixel(p_size[1] * height);
			LegoS32 viewportWidth = RoundPreviewPixel(width * p_size[0]);
			LegoS32 viewportTop = RoundPreviewPixel(top * height);
			LegoS32 viewportLeft = RoundPreviewPixel(left * width);
			((GameObjectView*) camera)->SetGameObjectViewport(viewportLeft, viewportTop, viewportWidth, viewportHeight);
			camera->m_viewScale = 50.0f;
			((GameObjectView*) camera)->UpdateGameObjectRenderGeometry();
			Vector3 target;
			target.m_x =
				g_menuCharacterPreviewTuning.m_targetOffset.m_x + g_menuCharacterPreviewTuning.m_cameraPosition.m_x;
			target.m_y =
				g_menuCharacterPreviewTuning.m_cameraPosition.m_y + g_menuCharacterPreviewTuning.m_targetOffset.m_y;
			target.m_z =
				g_menuCharacterPreviewTuning.m_cameraPosition.m_z + g_menuCharacterPreviewTuning.m_targetOffset.m_z;
			Vector3 up = {0, 1, 0};
			DecompThiscallFunction(
				&SetGameObjectLookAt,
				camera,
				&g_menuCharacterPreviewTuning.m_cameraPosition,
				&target,
				&up
			);
			return;
		}
		camera->m_enabled = 0;
	}
}
