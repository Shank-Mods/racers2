#ifndef LR2_EDITORVIEW_H
#define LR2_EDITORVIEW_H

#include "types.h"

// Fork code, not in retail: the developer views for modders on normal
// tracks (docs/modding-tools.md, docs/wip/dev-tools-viz.md).
//
// Command-line options:
// - "/editorview": the editor models (AI route quads, spline arrows) and every
//   debug shape (kill zones, checkpoint links), without the rest of
//   development mode (no terrain rebuild, cars keep their wheels, lap timers
//   exist, kill zones still work).
// - "/showkillzones": only the kill zone shapes.
// - "/showcheckpoints": only the checkpoint links (added once per drawn
//   frame by AddCheckPointLinkShapes; retail's own switch for them,
//   g_checkPointDebugDraw at 0x0067a068, is never set by anything).
// With "/devmode" the shared visualisation model is created as well, so
// development mode's own debug shapes appear.
//
// Retail never creates the visualisation model (g_vizModel) on the PC; this
// code creates it and draws it once per camera. Without any of these options
// (and without "/devmode") nothing here does anything.

// "/editorview" was given.
LegoBool32 IsEditorViewOption();

// Development mode or "/editorview": build the editor models.
LegoBool32 ShouldBuildEditorModels();

// As ShouldBuildEditorModels, but a spline needs two control points; outside
// development mode one with fewer is skipped instead of stopping the game
// with "Not enough control points".
LegoBool32 ShouldBuildSplineEditorModel(LegoS32 p_controlPointCount);

// Development mode or any of the options above: debug shapes are drawn.
LegoBool32 ShouldDrawDebugShapes();

// Loads an editor model texture ("Game Data\Editor Only\..."), or answers
// -1 (no texture: the model is drawn untextured in its material colour)
// when neither the .tga nor its .MIP exists. The retail install has neither.
LegoS32 CreateEditorModelTexture(const LegoChar* p_path);

// Called once per frame before the cameras draw: creates the visualisation
// model on first use and adds the shapes the options ask for. With any of
// the options it also writes the diagnostic log (see below) once a second.
void PrepareDebugVisualisationFrame();

// Called for every camera after its scene is drawn: draws the shapes.
void DrawDebugVisualisation();

// killspheresupervisor.cpp: adds every kill sphere and kill box to the
// visualisation model (outside development mode, where retail's own drawing
// never runs). Answers the number of kill zones added.
LegoS32 AddKillZoneShapes();

// checkpoints.cpp: adds the links of every checkpoint supervisor
// (CheckPointSupervisor::DrawDebug) to the visualisation model, once per
// drawn frame. Answers the number of supervisors with checkpoints.
LegoS32 AddCheckPointLinkShapes();

// AI quads. Retail's world loader drops every "cAIQuad" record, so on the PC
// the quads (and their editor models) never exist; the fork keeps the
// records when ShouldBuildEditorModels() (game/world/legoworld.cpp).

// How far above its four corners an AI quad's editor model is drawn, in
// world units, so it neither flickers against nor hides under the road.
static const LegoFloat k_editorAIQuadLift = 0.5f;

// Outside development mode the game's object list cannot grow: an AI quad
// is only created while this many slots stay free for the race's own
// objects (HasRoomForEditorObject).
static const LegoS32 k_editorObjectReserve = 300;
LegoBool32 HasRoomForEditorObject();

// Counters for the diagnostic log: AI quad records kept and dropped (record
// table full) by the world loader, and quads not created (object list
// nearly full).
void NoteEditorAIQuadRecords(LegoS32 p_kept, LegoS32 p_dropped);
void NoteEditorAIQuadSkipped();

// aisupervisor.cpp: the AI quads among the game's objects and how many of
// them have a built editor model.
void CountEditorAIQuads(LegoS32* p_objects, LegoS32* p_models);

// Diagnostic log for modders (fork debugging aid, kept on purpose): while
// "/editorview", "/showkillzones" or "/showcheckpoints" is on, one line per
// second is written to %TEMP%\lr2-editorview.log (emptied when the first
// line of a run is written) with what was built, submitted and drawn.
// docs/modding-tools.md explains the fields.

#endif // LR2_EDITORVIEW_H
