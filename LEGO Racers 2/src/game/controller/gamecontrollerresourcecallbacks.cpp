#include "game/character/charactervisual.h"
#include "game/controller/gamecontrollerrendercallbacks.h"
#include "render/core/renderer.h"
#include "render/resources/rendererresourcecallbacks.h"

// FUNCTION: LEGORACERS2 0x0045f610
void RegisterGameControllerCallbacks()
{
	g_displayRenderer->RegisterResourceCallback("CRYSTL", (RendererAuxiliaryResourceCallback) &CrystalMaterialResourceCallback);
	g_displayRenderer->RegisterResourceCallback("CRYSTL1", (RendererAuxiliaryResourceCallback) &CrystalVariantMaterialResourceCallback);
	g_displayRenderer->RegisterResourceCallback("CRYSTL2", (RendererAuxiliaryResourceCallback) &SlowCrystalMaterialResourceCallback);
	g_displayRenderer->RegisterResourceCallback("SHIELD", (RendererAuxiliaryResourceCallback) &CharacterShieldResourceCallback);
	g_displayRenderer->RegisterResourceCallback("MSHIELD", (RendererAuxiliaryResourceCallback) &CharacterSheenResourceCallback);
	g_displayRenderer->RegisterResourceCallback("SHAFTS", (RendererAuxiliaryResourceCallback) &LightShaftMaterialResourceCallback);
	g_displayRenderer->RegisterResourceCallback("TRACKS", (RendererAuxiliaryResourceCallback) &TrackTextureResourceCallback);
	g_displayRenderer->RegisterResourceCallback("PORTAL", (RendererAuxiliaryResourceCallback) &PortalMaterialResourceCallback);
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
