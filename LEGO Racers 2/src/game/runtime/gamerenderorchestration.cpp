#include "core/application/application.h"
#include "core/debug/profiler.h"
#include "frontend/overlay/globaloverlaymanager.h"
#include "game/objects/gamemanager.h"
#include "game/objects/gameobjectrenderprep.h"
#include "game/runtime/gamerender.h"
#include "game/runtime/gamerenderaudio.h"
#include "game/runtime/gamerenderframe.h"
#include "render/buffers/rendererbuffer.h"
#include "render/core/renderer.h"
#include "render/core/rendererconstructiondispatch.h"
#include "render/debug/editorview.h"
#include "render/draw/rendererquaddraw.h"
#include "render/resources/rendererrecords.h"

#include <string.h>

namespace
{

inline void ClearRendererLookupTables(DisplayRenderer* p_renderer)
{
	for (LegoU32 index = 0; index < 3; ++index) {
		p_renderer->m_drawLookupTables[index]->Clear();
	}
}

inline void FlushRendererLookupTable(DisplayRenderer* p_renderer, LegoU32 p_index)
{
	RendererLookupTableState* table = p_renderer->m_drawLookupTables[p_index];
	const RendererLookupDispatch* dispatch = (const RendererLookupDispatch*) table->m_vtable;
	dispatch->m_flush(table, NULL);
}

inline void ConfigureObjectStencil(DisplayRenderer* p_renderer, LegoU32 p_function, LegoU32 p_operation)
{
	const RendererMainDispatch* dispatch = (const RendererMainDispatch*) p_renderer->m_vtable;
	dispatch->m_setStencilBufferEnabled(p_renderer, NULL, 1);
	dispatch->m_setStencilFunction(p_renderer, NULL, p_function);
	dispatch->m_setStencilOperation(p_renderer, NULL, 2, p_operation, 0);
}

inline void ConfigureSecondaryStencil(DisplayRenderer* p_renderer)
{
	const RendererMainDispatch* dispatch = (const RendererMainDispatch*) p_renderer->m_vtable;
	dispatch->m_setStencilBufferEnabled(p_renderer, NULL, 1);
	dispatch->m_setStencilFunction(p_renderer, NULL, 7);
	dispatch->m_setStencilOperation(p_renderer, NULL, 2, 6, 0);
	dispatch->m_setStencilOperation(p_renderer, NULL, 1, 6, 0);
}

inline void DrawGameObject(GameObject* p_object)
{
	p_object->m_vtable->m_action0x30(p_object, NULL);
}

} // namespace

// PS2 cObjectList::RenderAllObjects.
// STUB: LEGORACERS2 0x004aa8e0
void GameManager::RenderAllObjects(LegoFloat p_frameDelta)
{
	DisplayRenderer* renderer = g_displayRenderer;
	RendererMainDispatch* dispatch = (RendererMainDispatch*) renderer->m_vtable;

	if (g_gameLifecycleHooksNeedRefresh != 0) {
		if (g_unk0x0067bafc != NULL) {
			for (LegoS32 index = 0; index < g_gameObjectCount; ++index) {
				GameObject* object = g_gameObjects[index];
				object->m_vtable->m_action0x48(object, NULL, (LegoU32) g_unk0x0067bafc);
			}
		}
		g_gameLifecycleHooksNeedRefresh = 0;
	}

	CharBuffer24 beginRenderingName("Begin Rendering");
	void* beginRenderingRange = BeginProfileRange(&beginRenderingName);
	LegoS32 beganScene = DecompThiscall(&dispatch->m_beginScene, renderer);
	EndProfileRange(beginRenderingRange);

	CharBuffer24 renderingTimeName("Rendering Time");
	void* renderingTimeRange = BeginProfileRange(&renderingTimeName);
	UpdateComponents(p_frameDelta);
	PrepareDebugVisualisationFrame(); // fork code, not in retail (render/debug/editorview.h)

	if (beganScene == 1) {
		LegoU32 firstRenderableType3 = 0xffffffff;
		for (LegoS32 index = 0; index < g_gameObjectCount; ++index) {
			GameObject* object = g_gameObjects[index];
			LegoU32 typePrefix = object->m_type & 0xffffff00;
			if ((LegoS32) typePrefix < 0x300) {
				continue;
			}
			if ((object->m_type >> 8) != 3) {
				break;
			}
			if (*(LegoU32*) ((LegoU8*) object + 0x1c0) == 0 || (object->m_flags & 1) != 0) {
				continue;
			}
			if (firstRenderableType3 == 0xffffffff) {
				firstRenderableType3 = (LegoU32) index;
			}

			DecompThiscallFunctionVoid(&PrepareGameObjectForRendering, object);
			if (*(LegoU32*) ((LegoU8*) object + 0x1cc) != 0) {
				ClearRendererLookupTables(renderer);
				for (LegoS32 objectIndex = 0; objectIndex < g_gameObjectCount; ++objectIndex) {
					GameObject* secondary = g_gameObjects[objectIndex];
					LegoS32 type = ((LegoS32) secondary->m_type) >> 8;
					if (type > 2) {
						break;
					}
					if (type == 2) {
						DecompThiscallFunctionVoid(&ForwardPositionToChildGeometry, secondary, (const LegoFloat*) ((LegoU8*) object + 0x188));
					}
				}
				LegoS32 secondaryPassStart = 0;
				LegoS32 secondaryObjectCount = g_gameObjectCount;
				if (DecompThiscall(&dispatch->m_isSolidPassOverrideActive, renderer) != 0) {
					GameObject* selectedSecondary = g_gameObjects[0];
					if (secondaryObjectCount > 0) {
						for (secondaryPassStart = 0; secondaryPassStart < secondaryObjectCount; ++secondaryPassStart) {
							GameObject* secondary = g_gameObjects[secondaryPassStart];
							selectedSecondary = secondary;
							if (((secondary->m_flags >> 1) & 8) == 0 && (secondary->m_flags & 8) == 0 &&
								*(LegoU32*) ((LegoU8*) secondary + 0x48) != 0) {
								break;
							}
						}
					}
					DecompThiscallVoid(&dispatch->m_setDepthAlwaysWrite, renderer);
					ConfigureObjectStencil(renderer, 7, 1);
					DrawGameObject(selectedSecondary);
					DecompThiscallVoid(&dispatch->m_applyTextureOperation, renderer, 0);
					renderer->m_unk0x4c8 = 0;
					renderer->m_unk0x4cc = NULL;
					FlushRendererLookupTable(renderer, 1);
					if (renderer->m_unk0x4c8 != 0) {
						dispatch->m_applyTextureOperation(renderer, NULL, 0x0e);
					}
					DecompThiscallVoid(&dispatch->m_setStencilBufferEnabled, renderer, 0);
					DecompThiscallVoid(&dispatch->m_setDepthState, renderer, 1);
					++secondaryPassStart;
				}
				if (GetApplication()->GetUnknownFlag() != 0) {
					ConfigureSecondaryStencil(renderer);
				}
				GameObject** secondary = g_gameObjects + secondaryPassStart;
				GameObject** secondaryEnd = g_gameObjects + secondaryObjectCount;
				do {
					GameObject* secondaryObject = *secondary;
					if (((secondaryObject->m_flags >> 1) & 8) == 0 && (secondaryObject->m_flags & 8) == 0) {
						DrawGameObject(secondaryObject);
					}
					++secondary;
				} while (secondary != secondaryEnd);
				DecompThiscallVoid(&dispatch->m_applyTextureOperation, renderer, 0);
				renderer->m_unk0x4c8 = 0;
				renderer->m_unk0x4cc = NULL;
				FlushRendererLookupTable(renderer, 1);
				if (renderer->m_unk0x4c8 != 0) {
					dispatch->m_applyTextureOperation(renderer, NULL, 0x0e);
				}
				DecompThiscallVoid(&dispatch->m_noOp014, renderer);

				DecompThiscallVoid(&dispatch->m_applyTextureOperation, renderer, 0);
				renderer->m_unk0x4c8 = 0;
				renderer->m_unk0x4cc = NULL;
				FlushRendererLookupTable(renderer, 2);
				if (renderer->m_unk0x4c8 != 0) {
					dispatch->m_applyTextureOperation(renderer, NULL, 0x0e);
				}
				DecompThiscallVoid(&dispatch->m_noOp014, renderer);

				DecompThiscallVoid(&dispatch->m_applyTextureOperation, renderer, 0);
				renderer->m_unk0x4c8 = 0;
				renderer->m_unk0x4cc = NULL;
				FlushRendererLookupTable(renderer, 0);
				if (renderer->m_unk0x4c8 != 0) {
					dispatch->m_applyTextureOperation(renderer, NULL, 0x0e);
				}
				DrawDebugVisualisation(); // fork code, not in retail (render/debug/editorview.h)
			}
			else if (GetApplication()->GetUnknownFlag() != 0) {
				ConfigureSecondaryStencil(renderer);
			}
			DecompThiscallVoid(&dispatch->m_noOp018, renderer);
			if (*(LegoS32*) ((LegoU8*) object + 0x1c8) != -1) {
				g_globalOverlayManager.RenderGlobalOverlayPass(0);
			}
			if (GetApplication()->GetUnknownFlag() != 0) {
				// Retail keeps these two draw packets adjacent on the stack: the
				// first rectangle begins one DWORD into the storage used by the
				// second rectangle, and the defaults record starts immediately
				// after the first rectangle. Keep the byte overlap explicit.
				LegoU32 overlayStorage[31];
				ZeroMemory(overlayStorage, sizeof(overlayStorage));
				LegoU32* stripeWords = &overlayStorage[1];
				LegoU32* colorWords = &overlayStorage[0];
				RendererDefaultRecord* defaults = (RendererDefaultRecord*) &overlayStorage[21];

				// Stack-record initialization from 0x004aad09..0x004aae83.
				stripeWords[4] = 0xffc00000;
				stripeWords[7] = 0x3f800000;
				stripeWords[8] = 0x3f800000;
				stripeWords[16] = 0x3f800000;
				stripeWords[17] = 0x3f800000;
				LegoU32* defaultsWords = (LegoU32*) defaults;
				defaultsWords[0] = 0xffffffff;
				defaultsWords[1] = 0xffc00000;
				defaultsWords[4] = 0x3f800000;
				defaultsWords[5] = 0x3f800000;

				// The other rectangle is the preceding 0x54 bytes. It shares its
				// trailing fields with the first rectangle and defaults record.
				colorWords[3] = 0x3f800000;
				colorWords[4] = 0x3f800000;
				colorWords[5] = 0xffc00000;
				colorWords[7] = 0x3f800000;
				colorWords[8] = 0x3f800000;
				colorWords[9] = 0x3f800000;

				DecompThiscallVoid(&dispatch->m_setDepthState, renderer, 0);
				// One stripe per stencil value, a 32nd of the screen high and
				// 0.0235 wide; word 9 takes the row number's raw bits (retail).
				const LegoFloat width = 0.02349624f;
				for (LegoS32 row = 0; row < 32; ++row) {
					LegoFloat lower = (LegoFloat) row * 0.03125f;
					LegoFloat upper = (LegoFloat) (row + 1) * 0.03125f;
					stripeWords[9] = (LegoU32) row;
					memcpy(&stripeWords[10], &lower, sizeof(lower));
					memcpy(&stripeWords[11], &width, sizeof(width));
					memcpy(&stripeWords[12], &upper, sizeof(upper));
					DecompThiscallVoid(&dispatch->m_setStencilOperation, renderer, 2, 2, (LegoU32) row);
					DecompThiscallVoid(&dispatch->m_setStencilOperation, renderer, 1, 2, (LegoU32) row);
					DecompThiscallVoid(&dispatch->m_setStencilOperation, renderer, 0, 2, (LegoU32) row);
					DecompThiscallVoid(
						&dispatch->m_drawGuiRectangle,
						renderer,
						(RendererGuiRectangle*) stripeWords,
						defaults
					);
				}
				DecompThiscallVoid(&dispatch->m_setStencilOperation, renderer, 2, 0, 32);
				DecompThiscallVoid(&dispatch->m_setStencilOperation, renderer, 1, 0, 32);
				DecompThiscallVoid(&dispatch->m_setStencilOperation, renderer, 0, 0, 32);

				colorWords[10] = 0xffffffff;
				DecompThiscallVoid(&dispatch->m_applyTextureOperation, renderer, 0x0b);
				for (LegoS32 hue = 0x90; hue < 0x190; hue += 8) {
					LegoU32 color;
					BuildAnimationHueColor(&color, hue % 0x168, 0x3ff, 0x3ff);
					colorWords[10] = color;
					DecompThiscallVoid(
						&dispatch->m_drawGuiRectangle,
						renderer,
						(RendererGuiRectangle*) colorWords,
						defaults
					);
					DecompThiscallVoid(&dispatch->m_applyTextureOperation, renderer, 0x0c);
				}
				DecompThiscallVoid(&dispatch->m_applyTextureOperation, renderer, 0x0d);
				DecompThiscallVoid(&dispatch->m_setDepthState, renderer, 1);
			}
		}

		if (firstRenderableType3 < (LegoU32) g_gameObjectCount) {
			for (LegoS32 index = (LegoS32) firstRenderableType3; index < g_gameObjectCount; ++index) {
				GameObject* object = g_gameObjects[index];
				if ((object->m_type >> 8) != 3) {
					break;
				}
				if (*(LegoU32*) ((LegoU8*) object + 0x1c0) != 0 && (object->m_flags & 1) == 0) {
					DecompThiscallFunctionVoid(&PrepareGameObjectForRendering, object);
					if (*(LegoS32*) ((LegoU8*) object + 0x1c8) != -1) {
						g_globalOverlayManager.RenderGlobalOverlayPass(1);
					}
				}
			}
		}
	}

	EndProfileRange(renderingTimeRange);
	CharBuffer24 finishRenderingName("Finish Rendering");
	void* finishRenderingRange = BeginProfileRange(&finishRenderingName);
	if (beganScene == 1) {
		DecompThiscallVoid(&dispatch->m_endScene, renderer);
	}
	DecompThiscall(&dispatch->m_present, renderer);
	// Clear colour, depth and stencil (slot 0x20, flags 7) for the next frame
	// unless a solid pass draws over the whole screen instead. The stencil
	// clear is what resets the shadow-volume counts between frames.
	if (DecompThiscall(&dispatch->m_isSolidPassOverrideActive, renderer) == 0) {
		DecompThiscall(&dispatch->m_clearBuffers, renderer, 7);
	}
	EndProfileRange(finishRenderingRange);
	VizFinishFrame();
}
