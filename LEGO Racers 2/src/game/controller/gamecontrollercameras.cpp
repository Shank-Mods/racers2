#include "audio/service/audioservice.h"
#include "core/strings/charbuffer24.h"
#include "game/controller/gamecontroller.h"
#include "game/session/gamecontrollersession.h"
#include "memory/memoryheap.h"
#include "render/device/displayconfig.h"
#include "scene/camera/secondaryrenderowner.h"

extern DisplayConfiguration* g_displayConfiguration;

// Retail passes the writable empty string at 0x00553888; its extent is unknown.
static LegoChar g_controllerCameraEmptyName[8] = "";

struct ControllerViewport {
	LegoS32 m_left;
	LegoS32 m_top;
	LegoS32 m_width;
	LegoS32 m_height;
};

// Retail updates the template's flag word field by field and leaves its upper
// bits as they were on the stack.
// The fields are the low byte of the word (read elsewhere as masks); big-endian
// GCC allocates bitfields from the most significant bit, so they are listed in
// reverse there, after the untouched upper 24 bits.
struct ControllerCameraFlags {
#if LR2_BIG_ENDIAN
	LegoU32 m_upper : 24;
	LegoU32 m_unk7 : 1;
	LegoU32 m_unk5 : 2;
	LegoU32 m_unk4 : 1;
	LegoU32 m_unk3 : 1;
	LegoU32 m_index : 3;
#else
	LegoU32 m_index : 3;
	LegoU32 m_unk3 : 1;
	LegoU32 m_unk4 : 1;
	LegoU32 m_unk5 : 2;
	LegoU32 m_unk7 : 1;
#endif
};

// Creates one in-game camera (the 0x350-byte render owner) for a viewport and
// stores it in GameController +0xe4[p_index]. The template's four words at
// +0x34 carry the viewport rectangle here.
// STUB: LEGORACERS2 0x00408a10
void GameController::CreateCamera(
	LegoU32 p_index,
	const ControllerViewport* p_viewport,
	LegoS32 p_shadowState,
	LegoU32 p_addListener
)
{
	SecondaryRenderOwnerTemplate ownerTemplate;
	ownerTemplate.m_base.m_flags = 0;
	ownerTemplate.m_base.m_first = CharBuffer24("NoName");
	ownerTemplate.m_base.m_second = CharBuffer24(g_controllerCameraEmptyName);
	ownerTemplate.m_modelIds[0] = p_viewport->m_left;
	ownerTemplate.m_modelIds[1] = p_viewport->m_top;
	ownerTemplate.m_modelIds[2] = p_viewport->m_width;
	ownerTemplate.m_modelIds[3] = p_viewport->m_height;
	ownerTemplate.m_orientation.m_x = 0.0f;
	ownerTemplate.m_orientation.m_y = 0.0f;
	ownerTemplate.m_orientation.m_z = 0.0f;
	ownerTemplate.m_orientation.m_w = 1.0f;
	ownerTemplate.m_position.m_x = 0.0f;
	ownerTemplate.m_position.m_y = 0.0f;
	ownerTemplate.m_position.m_z = 0.0f;
	ControllerCameraFlags* flags = (ControllerCameraFlags*) &ownerTemplate.m_flags;
	flags->m_index = p_index;
	flags->m_unk3 = 0;
	flags->m_unk4 = 0;
	flags->m_unk5 = 0;
	flags->m_unk7 = 1;
	ownerTemplate.m_nearDistance = 0.01f;

	GameObject* owner = (GameObject*) AllocateHeapMemory(sizeof(SecondaryRenderOwner));
	if (owner != NULL) {
		owner = ConstructSecondaryRenderOwner(owner, NULL, &ownerTemplate);
	}
	m_cameras[p_index] = owner;
	DecompThiscallVoid(&owner->m_vtable->m_initialize, owner);

	SecondaryRenderOwner* camera = (SecondaryRenderOwner*) owner;
	camera->m_geometryUsable = 0;
	camera->m_shadowState = p_shadowState;
	if (p_addListener != 0) {
		AudioService* audio = GetAudioService(1);
		DecompThiscallVoid(&audio->m_vtable->m_addListener, audio, (const LegoU32*) ((LegoU8*) owner + 0x10), (LegoU32) owner);
		camera->m_unk0x34c = 1;
	}
	else {
		camera->m_updateProjectionRatio = 0;
	}
}

// Creates the cameras for the session's screen layout (GameControllerSession
// +0x1c): 0 is one full-screen view; 1 stacks two half-height views; 2 puts
// two half-width views side by side. Both split layouts add a third,
// full-screen camera without an audio listener.
// STUB: LEGORACERS2 0x004092d0
void GameController::CreateControllerCameras()
{
	switch (g_gameControllerSession->m_unk0x1c) {
	case 0: {
		ControllerViewport full;
		full.m_left = 0;
		full.m_top = 0;
		full.m_width = g_displayConfiguration->m_width;
		full.m_height = g_displayConfiguration->m_height;
		CreateCamera(0, &full, 0, 1);
		break;
	}
	case 1: {
		LegoU32 halfHeight = g_displayConfiguration->m_height >> 1;
		LegoU32 width = g_displayConfiguration->m_width;
		ControllerViewport top;
		top.m_left = 0;
		top.m_top = 0;
		top.m_width = width;
		top.m_height = halfHeight;
		CreateCamera(0, &top, 1, 1);
		ControllerViewport bottom;
		bottom.m_left = 0;
		bottom.m_top = halfHeight;
		bottom.m_width = width;
		bottom.m_height = halfHeight;
		CreateCamera(1, &bottom, 2, 1);
		ControllerViewport full;
		full.m_left = 0;
		full.m_top = 0;
		full.m_width = g_displayConfiguration->m_width;
		full.m_height = g_displayConfiguration->m_height;
		CreateCamera(2, &full, 0, 0);
		break;
	}
	case 2: {
		LegoU32 halfWidth = g_displayConfiguration->m_width >> 1;
		LegoU32 height = g_displayConfiguration->m_height;
		ControllerViewport left;
		left.m_left = 0;
		left.m_top = 0;
		left.m_width = halfWidth;
		left.m_height = height;
		CreateCamera(0, &left, 1, 1);
		ControllerViewport right;
		right.m_left = halfWidth;
		right.m_top = 0;
		right.m_width = halfWidth;
		right.m_height = height;
		CreateCamera(1, &right, 2, 1);
		ControllerViewport full;
		full.m_left = 0;
		full.m_top = 0;
		full.m_width = g_displayConfiguration->m_width;
		full.m_height = g_displayConfiguration->m_height;
		CreateCamera(2, &full, 0, 0);
		break;
	}
	}
}
