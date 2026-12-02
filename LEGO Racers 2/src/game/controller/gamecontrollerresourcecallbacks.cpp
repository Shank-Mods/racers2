#include "game/character/charactervisual.h"
#include "game/controller/gamecontrollerrendercallbacks.h"
#include "render/core/renderer.h"
#include "render/resources/rendererresourcecallbacks.h"

// FUNCTION: LEGORACERS2 0x0045f610
void RegisterGameControllerCallbacks()
{
	DecompThiscallFunctionVoid(&RegisterResourceCallback, g_displayRenderer, "CRYSTL", (RendererAuxiliaryResourceCallback) &CrystalMaterialResourceCallback);
	DecompThiscallFunctionVoid(&RegisterResourceCallback, g_displayRenderer, "CRYSTL1", (RendererAuxiliaryResourceCallback) &CrystalVariantMaterialResourceCallback);
	DecompThiscallFunctionVoid(&RegisterResourceCallback, g_displayRenderer, "CRYSTL2", (RendererAuxiliaryResourceCallback) &SlowCrystalMaterialResourceCallback);
	DecompThiscallFunctionVoid(&RegisterResourceCallback, g_displayRenderer, "SHIELD", (RendererAuxiliaryResourceCallback) &CharacterShieldResourceCallback);
	DecompThiscallFunctionVoid(&RegisterResourceCallback, g_displayRenderer, "MSHIELD", (RendererAuxiliaryResourceCallback) &CharacterSheenResourceCallback);
	DecompThiscallFunctionVoid(&RegisterResourceCallback, g_displayRenderer, "SHAFTS", (RendererAuxiliaryResourceCallback) &LightShaftMaterialResourceCallback);
	DecompThiscallFunctionVoid(&RegisterResourceCallback, g_displayRenderer, "TRACKS", (RendererAuxiliaryResourceCallback) &TrackTextureResourceCallback);
	DecompThiscallFunctionVoid(&RegisterResourceCallback, g_displayRenderer, "PORTAL", (RendererAuxiliaryResourceCallback) &PortalMaterialResourceCallback);
}

// FUNCTION: LEGORACERS2 0x0045f6c0
void UnregisterGameControllerCallbacks()
{
	g_displayRenderer->UnregisterResourceCallback((RendererAuxiliaryResourceCallback) &PortalMaterialResourceCallback);
	g_displayRenderer->UnregisterResourceCallback((RendererAuxiliaryResourceCallback) &TrackTextureResourceCallback);
	g_displayRenderer->UnregisterResourceCallback((RendererAuxiliaryResourceCallback) &LightShaftMaterialResourceCallback);
	g_displayRenderer->UnregisterResourceCallback((RendererAuxiliaryResourceCallback) &CharacterSheenResourceCallback);
	g_displayRenderer->UnregisterResourceCallback((RendererAuxiliaryResourceCallback) &CharacterShieldResourceCallback);
	g_displayRenderer->UnregisterResourceCallback((RendererAuxiliaryResourceCallback) &SlowCrystalMaterialResourceCallback);
	g_displayRenderer->UnregisterResourceCallback((RendererAuxiliaryResourceCallback) &CrystalVariantMaterialResourceCallback);
	g_displayRenderer->UnregisterResourceCallback((RendererAuxiliaryResourceCallback) &CrystalMaterialResourceCallback);
}
