#ifndef LR2_STATICINITIALIZERS_H
#define LR2_STATICINITIALIZERS_H

// Annotations only; no code includes this header.
//
// The compiler-generated start-up functions: VC6 emits one for every
// file-scope object or variable whose initialiser is not a constant (it
// constructs the object or computes the value), and lists it in the C++
// initialiser table that the C runtime runs before WinMain. These functions
// have no source line of their own, so their markers name the variable they
// initialise and reccmp finds them through the initialiser table: it pairs
// the two tables by the variable each function writes (which needs that
// variable's GLOBAL marker in its source file, or, for the per-file copies
// of the constants in util/types.h and game/objects/gamemanager.h, a row in
// reccmp/shared-constants.csv). Each group names the source file that holds
// the variable; see docs/wip/static-initialisers.md.


// frontend/preview/characterselectionposition.cpp
// FUNCTION: LEGORACERS2 0x00401060
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00401080
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x004010b0
// Static initializer for g_animationShortBlendRate

// frontend/secondary/secondarymanagerlifecycle.cpp
// FUNCTION: LEGORACERS2 0x004010e0
// Static initializer for g_secondaryGenericBrickPath
// FUNCTION: LEGORACERS2 0x00403460
// Static initializer for g_twoPi

// frontend/preview/cardisplay.cpp
// FUNCTION: LEGORACERS2 0x004037a0
// Static initializer for g_twoPi

// frontend/overlay/globaloverlaycallbacks.cpp
// FUNCTION: LEGORACERS2 0x00403880
// Static initializer for g_twoPi

// math/vector3arithmetic.cpp
// FUNCTION: LEGORACERS2 0x00403fc0
// Static initializer for g_twoPi

// frontend/secondary/secondarymanagerlifecycle.cpp
// FUNCTION: LEGORACERS2 0x004042f0
// Static initializer for g_secondaryAllBrickPath

// frontend/preview/characterselectionposition.cpp
// FUNCTION: LEGORACERS2 0x00404a30
// Static initializer for g_twoPi

// game/modes/battlemanager.cpp
// FUNCTION: LEGORACERS2 0x00405f50
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00405f70
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00405fa0
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x00405fd0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00405ff0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00406020
// Static initializer for g_animationShortBlendRate

// frontend/menu/controllerstartupscene.cpp
// FUNCTION: LEGORACERS2 0x004069d0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004069f0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00406a20
// Static initializer for g_raceStartPowerScale

// game/controller/gamecontrollerconstruction.cpp
// FUNCTION: LEGORACERS2 0x00406de0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00406e00
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00406e30
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x00406e60
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00406e80
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00406eb0
// Static initializer for g_animationShortBlendRate

// game/controller/gamecontrollerlocalization.cpp
// FUNCTION: LEGORACERS2 0x00406f90
// Static initializer for g_gameLocalizationPath

// game/save/gamecontrollerunlocks.cpp
// FUNCTION: LEGORACERS2 0x0040a880
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0040a8a0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0040a8d0
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x0040a900
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0040a920
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0040a950
// Static initializer for g_animationShortBlendRate

// game/pause/gamepauseobserver.cpp
// FUNCTION: LEGORACERS2 0x0040b3f0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0040b410
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0040b440
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x0040b470
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0040b490
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0040b4c0
// Static initializer for g_animationShortBlendRate

// game/race/racemanager.cpp
// FUNCTION: LEGORACERS2 0x0040b8d0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0040b8f0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0040b920
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x0040b950
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0040b970
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0040b9a0
// Static initializer for g_animationShortBlendRate

// game/world/racestartposition.cpp
// FUNCTION: LEGORACERS2 0x0040eb70
// Static initializer for g_twoPi

// game/race/racemanager.cpp
// FUNCTION: LEGORACERS2 0x0040eb90
// Static initializer for g_startLightBestTime
// FUNCTION: LEGORACERS2 0x0040ebc0
// Static initializer for g_startPowerScale

// game/world/racestartposition.cpp
// FUNCTION: LEGORACERS2 0x0040ebf0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0040ec10
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0040ec40
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0040ec70
// Static initializer for g_raceStartPositionFactoryRegistration

// frontend/foyer/foyerselectionquery.cpp
// FUNCTION: LEGORACERS2 0x004108c0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004108e0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00410910
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x00410940
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00410960
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00410990
// Static initializer for g_animationShortBlendRate

// frontend/secondary/secondarymanagerlifecycle.cpp
// FUNCTION: LEGORACERS2 0x004120d0
// Static initializer for g_secondaryWheelFullAngle
// FUNCTION: LEGORACERS2 0x004120f0
// Static initializer for g_secondaryWheelPosition
// FUNCTION: LEGORACERS2 0x00412120
// Static initializer for g_secondaryWheelHeaderSize
// FUNCTION: LEGORACERS2 0x00412160
// Static initializer for g_secondaryWheelIconSize
// FUNCTION: LEGORACERS2 0x004121a0
// Static initializer for g_secondaryWheelCenterOffset
// FUNCTION: LEGORACERS2 0x004121d0
// Static initializer for g_secondaryWheelFirstBasis
// FUNCTION: LEGORACERS2 0x00412210
// Static initializer for g_secondaryWheelSecondBasis
// FUNCTION: LEGORACERS2 0x00412250
// Static initializer for g_secondaryWheelPhase
// FUNCTION: LEGORACERS2 0x00412280
// Static initializer for g_secondaryWheelAngularSpeed
// FUNCTION: LEGORACERS2 0x004122b0
// Static initializer for g_secondaryWheelShadowOffset

// frontend/input/menuinputbindinglabels.cpp
// FUNCTION: LEGORACERS2 0x004131c0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004131e0
// Static initializer for g_menuInputMode3Names
// STUB: LEGORACERS2 0x00413310
// Static initializer for g_menuInputMode1Names
// STUB: LEGORACERS2 0x00414b00
// Static initializer for g_menuInputTranslations
// FUNCTION: LEGORACERS2 0x004154f0
// Static initializer for g_menuInputFallbackNames
// FUNCTION: LEGORACERS2 0x00415740
// Static initializer for g_menuInputRowSpacing

// frontend/widgets/menutrackselector.cpp
// FUNCTION: LEGORACERS2 0x00416b10
// Static initializer for g_twoPi

// scene/scripts/foyerscenemenuactions.cpp
// FUNCTION: LEGORACERS2 0x00417560
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00417580
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x004175b0
// Static initializer for g_raceStartPowerScale

// frontend/widgets/menupanel.cpp
// FUNCTION: LEGORACERS2 0x00417a10
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00417a30
// Static initializer for g_menuPanelCloseDuration
// FUNCTION: LEGORACERS2 0x00417a60
// Static initializer for g_menuPanelResizeDuration
// FUNCTION: LEGORACERS2 0x00417a90
// Static initializer for g_menuPanelTotalDuration
// FUNCTION: LEGORACERS2 0x00417ab0
// Static initializer for g_menuPanelCloseEnd
// FUNCTION: LEGORACERS2 0x00417ae0
// Static initializer for g_menuPanelOpenStart
// FUNCTION: LEGORACERS2 0x00417b10
// Static initializer for g_menuPanelOpenEnd
// FUNCTION: LEGORACERS2 0x00417b40
// Static initializer for g_menuPanelBorder
// FUNCTION: LEGORACERS2 0x00417b70
// Static initializer for g_menuPanelPadding
// FUNCTION: LEGORACERS2 0x00417ba0
// Static initializer for g_menuPanelLargeBorder
// FUNCTION: LEGORACERS2 0x00417bd0
// Static initializer for g_menuPanelLargePadding
// FUNCTION: LEGORACERS2 0x00417c00
// Static initializer for g_menuPanelSmallBorder
// FUNCTION: LEGORACERS2 0x00417c30
// Static initializer for g_menuPanelSmallPadding
// FUNCTION: LEGORACERS2 0x00417c60
// Static initializer for g_menuPanelSecondaryBorder
// FUNCTION: LEGORACERS2 0x00417c90
// Static initializer for g_menuPanelSecondaryInset
// FUNCTION: LEGORACERS2 0x00417cc0
// Static initializer for g_menuPanelSecondaryOffset
// FUNCTION: LEGORACERS2 0x00417cf0
// Static initializer for g_menuPanelShadowOffset

// frontend/widgets/menurangeslider.cpp
// FUNCTION: LEGORACERS2 0x004196e0
// Static initializer for g_twoPi

// frontend/secondary/secondarymenuinteraction.cpp
// FUNCTION: LEGORACERS2 0x0041c010
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0041c030
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0041c050
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0041c080
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0041c0b0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0041c0e0
// Static initializer for g_raceStartPowerScale

// frontend/secondary/secondarymenunetwork.cpp
// FUNCTION: LEGORACERS2 0x0041c270
// Static initializer for g_menuDisabledColor

// frontend/widgets/menuwidget.cpp
// FUNCTION: LEGORACERS2 0x00423e20
// Static initializer for g_twoPi

// frontend/menu/menunetworkstatus.cpp
// FUNCTION: LEGORACERS2 0x00425830
// Static initializer for g_twoPi

// frontend/secondary/secondarymanagerleases.cpp
// FUNCTION: LEGORACERS2 0x00426d50
// Static initializer for g_twoPi

// frontend/secondary/secondarymanagerlifecycle.cpp
// FUNCTION: LEGORACERS2 0x00426d70
// Static initializer for g_secondaryDefaultBodypartName

// frontend/secondary/secondarymanagerleases.cpp
// FUNCTION: LEGORACERS2 0x00426d90
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00426dc0
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00426df0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00426e20
// Static initializer for g_raceStartPowerScale

// frontend/secondary/secondarymanagerstate.cpp
// FUNCTION: LEGORACERS2 0x0042af60
// Static initializer for g_twoPi

// frontend/preview/menucharacterpreviewselector.cpp
// FUNCTION: LEGORACERS2 0x0042c0f0
// Static initializer for g_animationBlendRate

// render/fonts/bitmapfontset.cpp
// FUNCTION: LEGORACERS2 0x0042ce50
// Static initializer for g_twoPi

// game/race/racehud.cpp
// FUNCTION: LEGORACERS2 0x0042d0c0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0042d0e0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0042d100
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0042d130
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0042d160
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0042d190
// Static initializer for g_raceStartPowerScale

// game/world/checkpoints.cpp
// FUNCTION: LEGORACERS2 0x0042d1c0
// Static initializer for g_mapMarkerFactoryRegistration

// game/race/racehud.cpp
// FUNCTION: LEGORACERS2 0x0042d970
// Static initializer for g_raceHudSafeMargin
// FUNCTION: LEGORACERS2 0x0042d9a0
// Static initializer for g_raceHudSafeMargins

// frontend/foyer/foyermanagerstate.cpp
// FUNCTION: LEGORACERS2 0x0042dd60
// Static initializer for g_twoPi

// physics/dynamics/physicallifecycletransforms.cpp
// FUNCTION: LEGORACERS2 0x0042dd80
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0042dda0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0042ddd0
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0042de00
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0042de30
// Static initializer for g_raceStartPowerScale

// game/race/racehud.cpp
// FUNCTION: LEGORACERS2 0x0042de60
// Static initializer for g_raceHudArrowOffset
// FUNCTION: LEGORACERS2 0x0042de90
// Static initializer for g_raceHudArrowOffsetHigh
// FUNCTION: LEGORACERS2 0x0042dec0
// Static initializer for g_raceHudArrowOffsetLow
// FUNCTION: LEGORACERS2 0x0042def0
// Static initializer for g_raceHudArrowRaceOffset
// FUNCTION: LEGORACERS2 0x0042df20
// Static initializer for g_raceHudArrowTargetOffset
// FUNCTION: LEGORACERS2 0x0042df50
// Static initializer for g_raceHudArrowTravelRate
// FUNCTION: LEGORACERS2 0x0042df80
// Static initializer for g_raceHudFadeRate

// frontend/overlay/globaloverlayglyphmanager.cpp
// FUNCTION: LEGORACERS2 0x004334b0
// Static initializer for g_twoPi

// frontend/resources/controllerloadingprogress.cpp
// FUNCTION: LEGORACERS2 0x004337c0
// Static initializer for g_twoPi

// frontend/resources/controllerloadingtuning.cpp
// FUNCTION: LEGORACERS2 0x004337e0
// Static initializer for g_controllerLoadingProgressOrigin
// FUNCTION: LEGORACERS2 0x00433810
// Static initializer for g_controllerLoadingProgressSize
// FUNCTION: LEGORACERS2 0x00433840
// Static initializer for g_controllerLoadingEqualizerOrigin
// FUNCTION: LEGORACERS2 0x00433870
// Static initializer for g_controllerLoadingEqualizerSize
// FUNCTION: LEGORACERS2 0x004338a0
// Static initializer for g_controllerLoadingWordSize

// frontend/resources/controllerhudtextures.cpp
// FUNCTION: LEGORACERS2 0x004341b0
// Static initializer for g_twoPi

// frontend/resources/controllerloadingtextures.cpp
// FUNCTION: LEGORACERS2 0x004341d0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x004341f0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00434220
// Static initializer for g_animationShortBlendRate

// frontend/foyer/awarddisplay.cpp
// FUNCTION: LEGORACERS2 0x00439080
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004390a0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x004390d0
// Static initializer for g_raceStartPowerScale

// game/world/trackpickups.cpp
// FUNCTION: LEGORACERS2 0x00439390
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004393b0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x004393e0
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x00439410
// Static initializer for g_bonusVortexBlueFunnel
// FUNCTION: LEGORACERS2 0x00439440
// Static initializer for g_bonusVortexGreenFunnel
// FUNCTION: LEGORACERS2 0x00439470
// Static initializer for g_bonusVortexRedFunnel
// FUNCTION: LEGORACERS2 0x004394a0
// Static initializer for g_bonusVortexYellowWhisp
// FUNCTION: LEGORACERS2 0x004394d0
// Static initializer for g_bonusVortexMagentaWhisp
// FUNCTION: LEGORACERS2 0x00439500
// Static initializer for g_bonusVortexCyanWhisp
// FUNCTION: LEGORACERS2 0x00439530
// Static initializer for g_bonusVortexPointStep
// FUNCTION: LEGORACERS2 0x00439560
// Static initializer for g_bonusVortexFactoryRegistration

// frontend/foyer/foyerstartposition.cpp
// FUNCTION: LEGORACERS2 0x0043a0e0
// Static initializer for g_twoPi

// frontend/secondary/secondarymanagerlifecycle.cpp
// FUNCTION: LEGORACERS2 0x0043a100
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0043a120
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0043a150
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0043a180
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0043a1b0
// Static initializer for g_raceStartPowerScale

// game/objects/gameobjectmodelbinding.cpp
// FUNCTION: LEGORACERS2 0x0043b380
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0043b3a0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0043b3d0
// Static initializer for g_raceStartPowerScale

// game/world/trackpickups.cpp
// FUNCTION: LEGORACERS2 0x0043b400
// Static initializer for g_goldenBrickFadeRate
// FUNCTION: LEGORACERS2 0x0043b430
// Static initializer for g_goldenBrickShardTilt
// FUNCTION: LEGORACERS2 0x0043b460
// Static initializer for g_goldenBrickBobRate
// FUNCTION: LEGORACERS2 0x0043b490
// Static initializer for g_goldenBrickFactoryRegistration

// game/character/minifigobject.cpp
// FUNCTION: LEGORACERS2 0x0043c3b0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0043c3f0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0043c420
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0043c590
// Static initializer for g_miniFigFactoryRegistration

// scene/effects/flarecircle.cpp
// FUNCTION: LEGORACERS2 0x0043c5c0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0043c5e0
// Static initializer for g_flareFactoryRegistration
// FUNCTION: LEGORACERS2 0x0043c730
// Static initializer for g_flareCircleFactoryRegistration

// audio/sources/collisionsfxmanager.cpp
// FUNCTION: LEGORACERS2 0x0043c940
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0043c960
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0043c980
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0043c9b0
// Static initializer for g_animationShortBlendRate

// audio/reverb/reverbmanager.cpp
// FUNCTION: LEGORACERS2 0x0043cd70
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0043cd90
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0043cdb0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0043cde0
// Static initializer for g_animationShortBlendRate

// audio/reverb/reverbobjects.cpp
// FUNCTION: LEGORACERS2 0x0043ceb0
// Static initializer for g_reverbAreaFactoryRegistration
// FUNCTION: LEGORACERS2 0x0043cf20
// Static initializer for g_reverbGatewayFactoryRegistration
// FUNCTION: LEGORACERS2 0x0043dd00
// Static initializer for g_reverbInitFactoryRegistration

// game/race/legobergracer.cpp
// FUNCTION: LEGORACERS2 0x0043dde0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0043de00
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0043de20
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0043de50
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0043de80
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0043deb0
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x0043dee0
// Static initializer for g_bergRacerBodyTemplate

// game/race/carbrickmanager.cpp
// FUNCTION: LEGORACERS2 0x0043ea00
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0043ea20
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0043ea40
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0043ea70
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0043eaa0
// Static initializer for g_looseBricks

// game/race/legocar.cpp
// FUNCTION: LEGORACERS2 0x00440620
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00440640
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00440660
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00440690
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x004406c0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x004406f0
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x00440810
// Static initializer for g_legoCarFactoryRegistration

// game/race/legomechracer.cpp
// FUNCTION: LEGORACERS2 0x00445be0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00445c00
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00445c20
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00445c50
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00445c80
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00445cb0
// Static initializer for g_raceStartPowerScale

// game/race/legonormalracer.cpp
// FUNCTION: LEGORACERS2 0x004471a0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004471c0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x004471e0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00447210
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00447240
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00447270
// Static initializer for g_raceStartPowerScale

// scene/scripts/foyerscenecontrolleractions.cpp
// FUNCTION: LEGORACERS2 0x004483c0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004483e0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00448410
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x00448440
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00448460
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00448490
// Static initializer for g_animationShortBlendRate

// scene/terrain/terrainobject.cpp
// FUNCTION: LEGORACERS2 0x0044b0e0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0044b100
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0044b120
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0044b150
// Static initializer for g_animationShortBlendRate

// game/race/carwheel.cpp
// FUNCTION: LEGORACERS2 0x0044b260
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0044b280
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0044b2a0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0044b2d0
// Static initializer for g_animationShortBlendRate

// game/race/legoracer.cpp
// FUNCTION: LEGORACERS2 0x0044ca60
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0044ca80
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0044caa0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0044cad0
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0044cb00
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0044cb30
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x0044cb60
// Static initializer for g_rageRate

// game/character/bodypartresources.cpp
// FUNCTION: LEGORACERS2 0x0044cc70
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0044cc90
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0044ccb0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0044cce0
// Static initializer for g_animationShortBlendRate

// game/character/charactervisualmodes.cpp
// FUNCTION: LEGORACERS2 0x0044e330
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0044e350
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0044e370
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0044e3a0
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0044e3d0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0044e400
// Static initializer for g_raceStartPowerScale

// game/character/charactervisualconstructor.cpp
// FUNCTION: LEGORACERS2 0x0044e4c0
// Static initializer for g_humanCharacterVisualBodyTemplate
// FUNCTION: LEGORACERS2 0x0044e6b0
// Static initializer for g_characterVisualHeadTemplate
// FUNCTION: LEGORACERS2 0x0044e850
// Static initializer for g_alienCharacterVisualBodyTemplate
// FUNCTION: LEGORACERS2 0x0044ea40
// Static initializer for g_ramaCharacterVisualBodyTemplate

// game/world/checkpoints.cpp
// FUNCTION: LEGORACERS2 0x00451aa0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00451ac0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00451ae0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00451b10
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00451c40
// Static initializer for g_thePitsFactoryRegistration

// scene/objects/thrustermobile.cpp
// FUNCTION: LEGORACERS2 0x00451cc0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00452330
// Static initializer for g_thrusterMobileFactoryRegistration

// game/character/charactervisualbody.cpp
// FUNCTION: LEGORACERS2 0x00452370
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00452390
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x004523b0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x004523e0
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00452410
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00452440
// Static initializer for g_raceStartPowerScale

// game/ai/bergaiobject.cpp
// FUNCTION: LEGORACERS2 0x00453330
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00453350
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00453370
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x004533a0
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x004533d0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00453400
// Static initializer for g_raceStartPowerScale

// game/ai/bonusaiobject.cpp
// FUNCTION: LEGORACERS2 0x00454bf0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00454c10
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00454c30
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00454c60
// Static initializer for g_animationShortBlendRate

// game/ai/caraiobject.cpp
// FUNCTION: LEGORACERS2 0x00455af0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00455b10
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00455b30
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00455b60
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00455b90
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00455bc0
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x00455bf0
// Static initializer for g_carAILaneBlockDistanceSquared
// FUNCTION: LEGORACERS2 0x00455c20
// Static initializer for g_carAIAheadCosine

// game/ai/mechaiobject.cpp
// FUNCTION: LEGORACERS2 0x004597c0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004597e0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00459800
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00459830
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00459860
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00459890
// Static initializer for g_raceStartPowerScale

// scene/scripts/foyersceneaudiotarget.cpp
// FUNCTION: LEGORACERS2 0x0045b1e0
// Static initializer for g_twoPi

// frontend/foyer/controllertasktargetselection.cpp
// FUNCTION: LEGORACERS2 0x0045b8a0
// Static initializer for g_twoPi

// frontend/foyer/controllerfoyertaskmanager.cpp
// FUNCTION: LEGORACERS2 0x0045c240
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0045c260
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0045c290
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x0045c2c0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0045c2e0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0045c310
// Static initializer for g_animationShortBlendRate

// scene/scripts/foyerscenescheduledaction.cpp
// FUNCTION: LEGORACERS2 0x0045c4a0
// Static initializer for g_twoPi

// scene/scripts/foyersceneactionhelpers.cpp
// FUNCTION: LEGORACERS2 0x0045c4c0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0045c4e0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0045c510
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0045c540
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0045c570
// Static initializer for g_raceStartPowerScale

// scene/scripts/foyersceneactionsbase.cpp
// FUNCTION: LEGORACERS2 0x0045c5a0
// Static initializer for g_foyerActionAxisZ
// FUNCTION: LEGORACERS2 0x0045c5d0
// Static initializer for g_foyerActionAxisX
// FUNCTION: LEGORACERS2 0x0045c600
// Static initializer for g_foyerActionAxisY

// scene/scripts/foyersceneactionhelpers.cpp
// FUNCTION: LEGORACERS2 0x0045db00
// Static initializer for g_twoPi

// io/text/token.cpp
// FUNCTION: LEGORACERS2 0x0045dca0
// Static initializer for g_twoPi

// game/controller/gamecontrollerrendercallbacks.cpp
// FUNCTION: LEGORACERS2 0x0045e020
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0045e040
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0045e070
// Static initializer for g_raceStartPowerScale

// game/character/charactervisualconstructor.cpp
// FUNCTION: LEGORACERS2 0x0045e500
// Static initializer for g_characterVisualBindingAssociations

// frontend/overlay/screenprinter.cpp
// FUNCTION: LEGORACERS2 0x0045f760
// Static initializer for g_twoPi

// frontend/dialogue/npctextmanager.cpp
// FUNCTION: LEGORACERS2 0x0045f9d0
// Static initializer for g_twoPi

// frontend/preview/selectiongridmenu.cpp
// FUNCTION: LEGORACERS2 0x004604d0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004604f0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00460510
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00460540
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00460570
// Static initializer for g_gridSceneCentre
// FUNCTION: LEGORACERS2 0x004605a0
// Static initializer for g_gridCameraOffset
// FUNCTION: LEGORACERS2 0x004605d0
// Static initializer for g_gridOrigin
// FUNCTION: LEGORACERS2 0x00460600
// Static initializer for g_gridCameraUp
// FUNCTION: LEGORACERS2 0x00460630
// Static initializer for g_gridViewportPosition
// FUNCTION: LEGORACERS2 0x00460660
// Static initializer for g_gridViewportSize
// FUNCTION: LEGORACERS2 0x00462130
// Static initializer for g_gridGrowthScale
// FUNCTION: LEGORACERS2 0x00462160
// Static initializer for g_gridInverseCentreZone

// frontend/preview/secondarycharacterselector.cpp
// FUNCTION: LEGORACERS2 0x00463b70
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00463bb0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00463be0
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00463c10
// Static initializer for g_secondaryCharacterLabelLimit
// FUNCTION: LEGORACERS2 0x00463c70
// Static initializer for g_secondaryCharacterAmbient

// frontend/preview/secondarycarselector.cpp
// FUNCTION: LEGORACERS2 0x004654c0
// Static initializer for g_twoPi
// STUB: LEGORACERS2 0x004658f0
// Static initializer for g_carSelectorSpriteDefinitions

// game/character/characterpartpreset.cpp
// FUNCTION: LEGORACERS2 0x004663d0
// Static initializer for g_twoPi

// frontend/preview/secondarycarselector.cpp
// FUNCTION: LEGORACERS2 0x004663f0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00466410
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00466440
// Static initializer for g_animationShortBlendRate

// game/character/characterpartpreset.cpp (retail has the presets in the
// same file as the car selector)
// FUNCTION: LEGORACERS2 0x00466470
// Static initializer for g_characterPartPresets

// frontend/preview/secondarycarselector.cpp
// FUNCTION: LEGORACERS2 0x00467420
// Static initializer for g_secondaryCarHeadingLimit
// FUNCTION: LEGORACERS2 0x00467490
// Static initializer for g_secondaryCarBricksLeftPosition
// FUNCTION: LEGORACERS2 0x00467580
// Static initializer for g_carTopViewOffset
// FUNCTION: LEGORACERS2 0x004675b0
// Static initializer for g_carBuilderLook
// FUNCTION: LEGORACERS2 0x004675e0
// Static initializer for g_carDefaultLook
// FUNCTION: LEGORACERS2 0x00467610
// Static initializer for g_carTopViewUp
// FUNCTION: LEGORACERS2 0x00467640
// Static initializer for g_carTurningOffset
// FUNCTION: LEGORACERS2 0x00467670
// Static initializer for g_carTurningTarget
// FUNCTION: LEGORACERS2 0x004676a0
// Static initializer for g_carCameraTurnRate
// FUNCTION: LEGORACERS2 0x004676d0
// Static initializer for g_carCameraAngle0x5714ac
// FUNCTION: LEGORACERS2 0x00467700
// Static initializer for g_carCameraAngle0x5715f4
// FUNCTION: LEGORACERS2 0x00467730
// Static initializer for g_carTurningUp
// FUNCTION: LEGORACERS2 0x00467790
// Static initializer for g_secondaryCarAmbient

// frontend/preview/cardisplay.cpp
// FUNCTION: LEGORACERS2 0x0046a270
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0046a290
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0046a2c0
// Static initializer for g_animationShortBlendRate

// scene/effects/clouds.cpp
// FUNCTION: LEGORACERS2 0x0046a930
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0046b2a0
// Static initializer for g_cloudsFactoryRegistration

// scene/effects/worldrain.cpp
// FUNCTION: LEGORACERS2 0x0046b300
// Static initializer for g_twoPi

// scene/effects/worldsnow.cpp
// FUNCTION: LEGORACERS2 0x0046d7e0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0046eb50
// Static initializer for g_worldSnowFactoryRegistration

// scene/effects/sunflare.cpp
// FUNCTION: LEGORACERS2 0x0046ebb0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0046f6d0
// Static initializer for g_sunFlareFactoryRegistration

// scene/effects/boulderspitter.cpp
// FUNCTION: LEGORACERS2 0x0046f730
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0046fa60
// Static initializer for g_boulderSpitterFactoryRegistration

// scene/scripts/foyersceneactionsecondaryfx.cpp
// FUNCTION: LEGORACERS2 0x0046fac0
// Static initializer for g_twoPi

// scene/effects/effectsystems.cpp
// FUNCTION: LEGORACERS2 0x0046fae0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0046fb00
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0046fb30
// Static initializer for g_animationShortBlendRate

// scene/scripts/foyerscenecirclepool.cpp
// FUNCTION: LEGORACERS2 0x00470100
// Static initializer for g_twoPi

// game/character/charactercollisioneffects.cpp
// FUNCTION: LEGORACERS2 0x00470700
// Static initializer for g_twoPi

// scene/effects/effectsmanager.cpp
// FUNCTION: LEGORACERS2 0x00470c70
// Static initializer for g_twoPi

// scene/effects/effectexplosions.cpp
// FUNCTION: LEGORACERS2 0x00471170
// Static initializer for g_twoPi

// scene/objects/foyermodelrender.cpp
// FUNCTION: LEGORACERS2 0x00473160
// Static initializer for g_twoPi

// scene/effects/effectexplosions.cpp
// FUNCTION: LEGORACERS2 0x00473180
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x004731a0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x004731d0
// Static initializer for g_animationShortBlendRate

// scene/effects/fireworks.cpp
// FUNCTION: LEGORACERS2 0x004742c0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004742e0
// Static initializer for g_fireWorkFactoryRegistration

// game/character/characterfootsteptrail.cpp
// FUNCTION: LEGORACERS2 0x00475bc0
// Static initializer for g_twoPi

// scene/effects/effectsystems.cpp
// FUNCTION: LEGORACERS2 0x00475be0
// Static initializer for g_characterTrailFadeStart
// FUNCTION: LEGORACERS2 0x00475c10
// Static initializer for g_flameTrailFadeTime
// FUNCTION: LEGORACERS2 0x00475c40
// Static initializer for g_characterTrailInverseSegment
// FUNCTION: LEGORACERS2 0x00475c70
// Static initializer for g_characterTrailSegmentSquared

// game/weapons/weaponbloodhound.cpp
// FUNCTION: LEGORACERS2 0x00476f20
// Static initializer for g_twoPi

// scene/effects/geyser.cpp
// FUNCTION: LEGORACERS2 0x004774e0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00477500
// Static initializer for g_geyserFactoryRegistration

// scene/effects/laser.cpp
// FUNCTION: LEGORACERS2 0x00478100
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00478ba0
// Static initializer for g_laserFactoryRegistration

// scene/effects/secondaryfxmanager.cpp
// FUNCTION: LEGORACERS2 0x00478bd0
// Static initializer for g_twoPi

// scene/effects/shootingstars.cpp
// FUNCTION: LEGORACERS2 0x00479050
// Static initializer for g_twoPi

// scene/effects/skideffects.cpp
// FUNCTION: LEGORACERS2 0x00479bb0
// Static initializer for g_twoPi

// scene/effects/waveform.cpp
// FUNCTION: LEGORACERS2 0x0047ad70
// Static initializer for g_twoPi

// scene/effects/effectsystems.cpp
// FUNCTION: LEGORACERS2 0x0047b220
// Static initializer for g_twoPi

// frontend/foyer/foyerassetcache.cpp
// FUNCTION: LEGORACERS2 0x0047b500
// Static initializer for g_twoPi

// game/character/charactervisualconstructor.cpp
// FUNCTION: LEGORACERS2 0x0047b540
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0047b570
// Static initializer for g_animationShortBlendRate

// scene/scripts/foyersceneevents.cpp
// FUNCTION: LEGORACERS2 0x0047bfa0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0047bfc0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0047bfe0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0047c010
// Static initializer for g_animationShortBlendRate

// scene/animation/foyeranimation.cpp
// FUNCTION: LEGORACERS2 0x0047c040
// Static initializer for g_foyerAnimationTickScale

// scene/scripts/foyersceneparser.cpp
// FUNCTION: LEGORACERS2 0x0047ca70
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0047ca90
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0047cab0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0047cae0
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0047cb10
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0047cb40
// Static initializer for g_raceStartPowerScale

// scene/scripts/foyersceneparserblocks.cpp
// FUNCTION: LEGORACERS2 0x0047cc40
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0047cc60
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0047cc80
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0047ccb0
// Static initializer for g_animationShortBlendRate

// scene/effects/controllersceneobject.cpp
// FUNCTION: LEGORACERS2 0x0047e160
// Static initializer for g_controllerSceneSoundTemplate
// FUNCTION: LEGORACERS2 0x0047e290
// Static initializer for g_controllerSceneObjectTemplate

// scene/scripts/scripttrigger.cpp
// FUNCTION: LEGORACERS2 0x0047e7e0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0047e800
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0047e820
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0047e850
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0047e880
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x0047e8b0
// Static initializer for g_raceStartPowerScale

// scene/scripts/foyerscene.cpp
// FUNCTION: LEGORACERS2 0x0047ef10
// Static initializer for g_raceStartPowerScale

// scene/scripts/foyersceneactionsbase.cpp
// FUNCTION: LEGORACERS2 0x00480370
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00480390
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x004803b0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x004803e0
// Static initializer for g_animationShortBlendRate

// game/weapons/weaponclasses.cpp
// FUNCTION: LEGORACERS2 0x00481030
// Static initializer for g_twoPi

// game/weapons/weaponsmanager.cpp
// FUNCTION: LEGORACERS2 0x00481050
// Static initializer for g_weaponTemplate

// game/weapons/weaponsmanager.cpp
// FUNCTION: LEGORACERS2 0x004815b0
// Static initializer for g_twoPi

// game/weapons/weaponbloodhound.cpp
// FUNCTION: LEGORACERS2 0x004815d0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x004815f0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00481620
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00481650
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00481680
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x004816b0
// Static initializer for g_bloodhoundLiftDeceleration
// FUNCTION: LEGORACERS2 0x004816e0
// Static initializer for g_bloodhoundVolumeDelay
// FUNCTION: LEGORACERS2 0x00481710
// Static initializer for g_bloodhoundFlareOffset
// FUNCTION: LEGORACERS2 0x00481740
// Static initializer for g_bloodhoundBurstColor

// game/weapons/weaponsmanager.cpp
// FUNCTION: LEGORACERS2 0x00481760
// Static initializer for g_weaponTemplate0x4f0

// game/weapons/weaponcorkscrew.cpp
// FUNCTION: LEGORACERS2 0x00483540
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00483560
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00483580
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x004835b0
// Static initializer for g_animationShortBlendRate

// game/weapons/weaponcorkscrew.cpp
// FUNCTION: LEGORACERS2 0x004835e0
// Static initializer for g_corkscrewSpinnerTemplate

// game/weapons/weaponcorkscrew.cpp
// FUNCTION: LEGORACERS2 0x004836e0
// Static initializer for g_corkscrewDrillTemplate

// game/weapons/weaponsmanager.cpp
// FUNCTION: LEGORACERS2 0x00483880
// Static initializer for g_weaponCorkscrewTemplate

// game/weapons/weaponicespikes.cpp
// FUNCTION: LEGORACERS2 0x00485a20
// Static initializer for g_twoPi

// game/weapons/weaponclasses.cpp
// FUNCTION: LEGORACERS2 0x00485a40
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00485a60
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00485a90
// Static initializer for g_animationShortBlendRate

// game/weapons/weaponsmanager.cpp
// FUNCTION: LEGORACERS2 0x00485ae0
// Static initializer for g_weaponTemplate0x9f8

// game/weapons/weaponnemesis.cpp
// FUNCTION: LEGORACERS2 0x00486aa0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00486ac0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00486ae0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00486b10
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00486b40
// Static initializer for g_nemesisInverseReach
// FUNCTION: LEGORACERS2 0x00486b70
// Static initializer for g_nemesisRingStep

// game/weapons/weaponoilslick.cpp
// FUNCTION: LEGORACERS2 0x004888b0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004888d0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x004888f0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00488920
// Static initializer for g_animationShortBlendRate

// game/world/trackpickups.cpp
// FUNCTION: LEGORACERS2 0x00489090
// Static initializer for g_powerupBrickTemplate

// game/world/trackpickups.cpp
// FUNCTION: LEGORACERS2 0x004899b0
// Static initializer for g_weaponPickupFactoryRegistration

// game/weapons/weaponshockwave.cpp
// FUNCTION: LEGORACERS2 0x00489a20
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00489a40
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00489a60
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00489a90
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00489ac0
// Static initializer for g_shockwaveHitInterval

// game/weapons/weaponslizer.cpp
// FUNCTION: LEGORACERS2 0x0048b4a0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0048b4c0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0048b4e0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0048b510
// Static initializer for g_animationShortBlendRate

// game/weapons/weaponsmanager.cpp
// FUNCTION: LEGORACERS2 0x0048b540
// Static initializer for g_weaponSlizerTemplate

// game/weapons/weaponslizer.cpp
// FUNCTION: LEGORACERS2 0x0048b720
// Static initializer for g_slizerSpinRate
// FUNCTION: LEGORACERS2 0x0048b750
// Static initializer for g_slizerLaunchOffset
// FUNCTION: LEGORACERS2 0x0048b780
// Static initializer for g_slizerSparkColor
// FUNCTION: LEGORACERS2 0x0048b7a0
// Static initializer for g_slizerSpeedDrop
// FUNCTION: LEGORACERS2 0x0048b7d0
// Static initializer for g_slizerSlowdownTime
// FUNCTION: LEGORACERS2 0x0048b800
// Static initializer for g_slizerSlowdownRate
// FUNCTION: LEGORACERS2 0x0048b830
// Static initializer for g_slizerLaunchImpulse
// FUNCTION: LEGORACERS2 0x0048ce60
// Static initializer for g_slizerFlySound
// FUNCTION: LEGORACERS2 0x0048cf90
// Static initializer for g_slizerBounceSound
// FUNCTION: LEGORACERS2 0x0048d0c0
// Static initializer for g_slizerFireSound
// FUNCTION: LEGORACERS2 0x0048d1f0
// Static initializer for g_slizerExplodeSound

// game/weapons/weaponcorkscrew.cpp
// FUNCTION: LEGORACERS2 0x0048d410
// Static initializer for g_diskSensorTemplate

// game/weapons/weaponstealth.cpp
// FUNCTION: LEGORACERS2 0x0048da60
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0048da80
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0048daa0
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0048dad0
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x0048db00
// Static initializer for g_stealthFadeInRate
// FUNCTION: LEGORACERS2 0x0048db30
// Static initializer for g_stealthFadeOutRate

// game/weapons/weaponthunderball.cpp
// FUNCTION: LEGORACERS2 0x0048e480
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x0048e4a0
// Static initializer for g_thunderBallSliceStep
// FUNCTION: LEGORACERS2 0x0048e4d0
// Static initializer for g_thunderBallStackStep

// game/modes/bonuspickup.cpp
// FUNCTION: LEGORACERS2 0x0048fd40
// Static initializer for g_twoPi

// game/weapons/weaponsmanager.cpp
// FUNCTION: LEGORACERS2 0x0048fd60
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x0048fd80
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x0048fdb0
// Static initializer for g_animationShortBlendRate

// game/character/charactervisualbodylifecycle.cpp
// FUNCTION: LEGORACERS2 0x00491810
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00491830
// Static initializer for g_pitSurfaceContactEventName
// FUNCTION: LEGORACERS2 0x00491850
// Static initializer for g_hitPickupEventName
// FUNCTION: LEGORACERS2 0x00491870
// Static initializer for g_hitGoldenBrickEventName
// FUNCTION: LEGORACERS2 0x00491890
// Static initializer for g_hitBonusVortexEventName
// FUNCTION: LEGORACERS2 0x004918b0
// Static initializer for g_playerWantsWeaponEventName
// FUNCTION: LEGORACERS2 0x004918d0
// Static initializer for g_playerDemandsWeaponEventName
// FUNCTION: LEGORACERS2 0x004918f0
// Static initializer for g_playerFiresWeaponEventName
// FUNCTION: LEGORACERS2 0x00491910
// Static initializer for g_hitByCorkScrewEventName
// FUNCTION: LEGORACERS2 0x00491930
// Static initializer for g_hitBySlizerEventName
// FUNCTION: LEGORACERS2 0x00491950
// Static initializer for g_hitByBloodhoundEventName
// FUNCTION: LEGORACERS2 0x00491970
// Static initializer for g_hitBonusPickupEventName
// FUNCTION: LEGORACERS2 0x00491990
// Static initializer for g_hitRacerEventName
// FUNCTION: LEGORACERS2 0x004919b0
// Static initializer for g_hitIceSpikeEventName

// scene/objects/legostompermech.cpp
// FUNCTION: LEGORACERS2 0x004919d0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004919f0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00491a10
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00491a40
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x004933d0
// Static initializer for g_legoStomperMechFactoryRegistration

// frontend/secondary/secondarymenubuilder.cpp
// FUNCTION: LEGORACERS2 0x00493460
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00493480
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x004934b0
// Static initializer for g_raceStartPowerScale
// FUNCTION: LEGORACERS2 0x004934e0
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00493500
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00493530
// Static initializer for g_animationShortBlendRate

// network/networkapplayer.cpp
// FUNCTION: LEGORACERS2 0x00494eb0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00494ed0
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x00494f00
// Static initializer for g_raceStartPowerScale

// frontend/foyer/foyermanager.cpp
// FUNCTION: LEGORACERS2 0x004953f0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00495410
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00495430
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00495460
// Static initializer for g_animationShortBlendRate

// physics/dynamics/physicallifecycletransforms.cpp
// FUNCTION: LEGORACERS2 0x00495a20
// Static initializer for g_twoPi

// game/modes/bonuspickup.cpp
// FUNCTION: LEGORACERS2 0x00495a40
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00495a60
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00495a90
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00495ac0
// Static initializer for g_bonusPickupBobRate
// FUNCTION: LEGORACERS2 0x00495af0
// Static initializer for g_bonusPickupFlightRate
// FUNCTION: LEGORACERS2 0x00495ba0
// Static initializer for g_bonusPickupModelTemplate
// FUNCTION: LEGORACERS2 0x00496490
// Static initializer for g_bonusPickupFactoryRegistration

// frontend/secondary/secondarysessionplayers.cpp
// FUNCTION: LEGORACERS2 0x004964e0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00496500
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00496520
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x00496550
// Static initializer for g_animationShortBlendRate
// FUNCTION: LEGORACERS2 0x00496580
// Static initializer for g_raceStartLightBestTime
// FUNCTION: LEGORACERS2 0x004965b0
// Static initializer for g_raceStartPowerScale

// game/modes/bonusgamemanager.cpp
// FUNCTION: LEGORACERS2 0x004965e0
// Static initializer for g_bonusMarkerSize
// FUNCTION: LEGORACERS2 0x00496610
// Static initializer for g_bonusArrowColor
// FUNCTION: LEGORACERS2 0x00496640
// Static initializer for g_bonusPickupColor
// FUNCTION: LEGORACERS2 0x00496670
// Static initializer for g_bonusTargetColor
// FUNCTION: LEGORACERS2 0x004966a0
// Static initializer for g_bonusGameTemplate
// FUNCTION: LEGORACERS2 0x00498550
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00498570
// Static initializer for g_defaultBodypartName
// FUNCTION: LEGORACERS2 0x00498590
// Static initializer for g_animationBlendRate
// FUNCTION: LEGORACERS2 0x004985c0
// Static initializer for g_animationShortBlendRate

// video/moviefilter.cpp
// FUNCTION: LEGORACERS2 0x004994f0
// Static initializer for g_twoPi

// video/movieplayer.cpp
// FUNCTION: LEGORACERS2 0x0049a380
// Static initializer for g_twoPi

// game/world/legoworld.cpp
// FUNCTION: LEGORACERS2 0x0049a600
// Static initializer for g_twoPi

// core/strings/lr2string.cpp
// FUNCTION: LEGORACERS2 0x004a2120
// Static initializer for g_twoPi

// io/files/filemanager.cpp
// FUNCTION: LEGORACERS2 0x004a21a0
// Static initializer for g_twoPi

// game/objects/gamemanager.cpp
// FUNCTION: LEGORACERS2 0x004a2dc0
// Static initializer for g_twoPi

// frontend/preview/cardisplay.cpp
// FUNCTION: LEGORACERS2 0x004a3e10
// Static initializer for g_generalStaticFactoryRegistration
// FUNCTION: LEGORACERS2 0x004a3e40
// Static initializer for g_mergedGeneralStaticFactoryRegistration

// memory/memoryheap.cpp
// FUNCTION: LEGORACERS2 0x004a3ec0
// Static initializer for g_twoPi

// io/files/filemanager.cpp
// FUNCTION: LEGORACERS2 0x004a47e0
// Static initializer for g_gtcBlockCache
// FUNCTION: LEGORACERS2 0x004a47f0
// Constructor call for g_gtcBlockCache

// math/scalarutil.cpp
// FUNCTION: LEGORACERS2 0x004a4c70
// Static initializer for g_twoPi

// physics/dynamics/physicallifecycletransforms.cpp
// FUNCTION: LEGORACERS2 0x004a5fe0
// Static initializer for g_physicalLifecycleGravity
// FUNCTION: LEGORACERS2 0x004a6000
// Static initializer for g_physicalLifecycleScaledGravity

// game/runtime/gamemovement.cpp
// FUNCTION: LEGORACERS2 0x004a6050
// Static initializer for g_currentSimulationStep

// physics/dynamics/physicallifecycletransforms.cpp
// FUNCTION: LEGORACERS2 0x004a71e0
// Static initializer for g_worldPropertiesFactoryRegistration

// render/models/modelresourcereferences.cpp
// FUNCTION: LEGORACERS2 0x004a7240
// Static initializer for g_twoPi

// game/character/charactervisualconstructor.cpp
// FUNCTION: LEGORACERS2 0x004a9860
// Static initializer for g_twoPi

// scene/camera/gamecameraregistry.cpp
// FUNCTION: LEGORACERS2 0x004aa400
// Static initializer for g_twoPi

// core/debug/diagnostics.cpp
// FUNCTION: LEGORACERS2 0x004ab290
// Static initializer for g_twoPi

// render/buffers/renderervertexattributes.cpp
// FUNCTION: LEGORACERS2 0x004ab430
// Static initializer for g_twoPi

// input/service/inputlifecycle.cpp
// FUNCTION: LEGORACERS2 0x004aecc0
// Static initializer for g_twoPi

// input/service/inputservice.cpp
// FUNCTION: LEGORACERS2 0x004aece0
// Static initializer for g_inputDeviceService

// audio/service/audioservice.cpp
// FUNCTION: LEGORACERS2 0x004af2a0
// Static initializer for g_twoPi

// game/recording/controllerrecordingservice.cpp
// FUNCTION: LEGORACERS2 0x004b13f0
// Static initializer for g_twoPi

// platform/timing/systemclock.cpp
// FUNCTION: LEGORACERS2 0x004b2950
// Static initializer for g_twoPi

// frontend/overlay/overlayrecords.cpp
// FUNCTION: LEGORACERS2 0x004b2d20
// Static initializer for g_twoPi

// core/application/commandline.cpp
// FUNCTION: LEGORACERS2 0x004b4680
// Static initializer for g_twoPi

// game/ai/aisupervisor.cpp
// FUNCTION: LEGORACERS2 0x004b4f00
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004b57e0
// Static initializer for g_aiQuadControlPointModelPath
// FUNCTION: LEGORACERS2 0x004b6d00
// Static initializer for g_aiSectionFactoryRegistration

// game/world/killspheresupervisor.cpp
// FUNCTION: LEGORACERS2 0x004b6dd0
// Static initializer for g_killSphereFactoryRegistration
// FUNCTION: LEGORACERS2 0x004b6e80
// Static initializer for g_killBoxFactoryRegistration
// FUNCTION: LEGORACERS2 0x004b6f50
// Static initializer for g_killSphereSupervisorFactoryRegistration

// io/localization/localizedstringloading.cpp
// FUNCTION: LEGORACERS2 0x004b7540
// Static initializer for g_twoPi

// input/controller/inputcontrollermanager.cpp
// FUNCTION: LEGORACERS2 0x004b7b70
// Static initializer for g_twoPi

// input/controller/inputcontrollerpolling.cpp
// FUNCTION: LEGORACERS2 0x004b93c0
// Static initializer for g_twoPi

// physics/dynamics/contactswap.cpp
// FUNCTION: LEGORACERS2 0x004b95d0
// Static initializer for g_twoPi

// game/state/gamerandom.cpp
// FUNCTION: LEGORACERS2 0x004b9930
// Static initializer for g_twoPi

// game/objects/gameobjectview.cpp
// FUNCTION: LEGORACERS2 0x004b9a30
// Static initializer for g_twoPi

// scene/camera/secondaryrenderowner.cpp
// FUNCTION: LEGORACERS2 0x004b9d50
// Static initializer for g_secondaryRenderPhysicalParameters

// render/capture/screenshot.cpp
// FUNCTION: LEGORACERS2 0x004bb1c0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004bb1e0
// Static initializer for g_screenshotDirectory

// game/pause/globalpause.cpp
// FUNCTION: LEGORACERS2 0x004bb650
// Static initializer for g_twoPi

// game/world/checkpoints.cpp
// FUNCTION: LEGORACERS2 0x004bcc20
// Static initializer for g_checkPointSupervisorFactoryRegistration
// FUNCTION: LEGORACERS2 0x004bccc0
// Static initializer for g_checkPointFactoryRegistration

// game/objects/gameobject.cpp
// FUNCTION: LEGORACERS2 0x004bcda0
// Static initializer for g_twoPi

// scene/objects/foyermodelrender.cpp
// FUNCTION: LEGORACERS2 0x004bd020
// Static initializer for g_generalMobileFactoryRegistration

// render/resources/rendererspherepacket.cpp
// FUNCTION: LEGORACERS2 0x004bd5e0
// Static initializer for g_twoPi

// scene/lighting/gamelight.cpp
// FUNCTION: LEGORACERS2 0x004becd0
// Static initializer for g_twoPi

// render/resources/rendererrecords.cpp
// FUNCTION: LEGORACERS2 0x004bf910
// Static initializer for g_twoPi

// frontend/secondary/secondarymenugeometry.cpp
// FUNCTION: LEGORACERS2 0x004c1640
// Static initializer for g_twoPi

// scene/objects/foyertemplatecallbacks.cpp
// FUNCTION: LEGORACERS2 0x004c1d90
// Static initializer for g_twoPi

// frontend/secondary/secondarymanagerlifecycle.cpp
// FUNCTION: LEGORACERS2 0x004c2ef0
// Static initializer for g_secondaryLightBaseTemplate

// platform/window/gamewindow.cpp
// FUNCTION: LEGORACERS2 0x004c2fd0
// Static initializer for g_twoPi

// render/fonts/bitmapfont.cpp
// FUNCTION: LEGORACERS2 0x004c3450
// Static initializer for g_twoPi

// scene/terrain/terrainsurface.cpp
// FUNCTION: LEGORACERS2 0x004c3f30
// Static initializer for g_twoPi

// frontend/overlay/globaloverlayglyph.cpp
// FUNCTION: LEGORACERS2 0x004c4ea0
// Static initializer for g_twoPi

// scene/animation/foyeranimationcontroller.cpp
// FUNCTION: LEGORACERS2 0x004c51a0
// Static initializer for g_twoPi

// render/models/modelshadow.cpp
// FUNCTION: LEGORACERS2 0x004c5ba0
// Static initializer for g_twoPi

// game/race/carbase.cpp
// FUNCTION: LEGORACERS2 0x004c77c0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004c77e0
// Static initializer for g_carBaseFactoryRegistration

// scene/terrain/terrain.cpp
// FUNCTION: LEGORACERS2 0x004c8170
// Static initializer for g_twoPi

// physics/dynamics/wheelobject.cpp
// FUNCTION: LEGORACERS2 0x004cc810
// Static initializer for g_twoPi

// physics/dynamics/cachedconstraint.cpp
// FUNCTION: LEGORACERS2 0x004cd7b0
// Static initializer for g_twoPi

// physics/dynamics/constraintendpoint.cpp
// FUNCTION: LEGORACERS2 0x004cdd60
// Static initializer for g_twoPi

// scene/effects/steampoint.cpp
// FUNCTION: LEGORACERS2 0x004ce3b0
// Static initializer for g_twoPi

// scene/effects/waterfall.cpp
// FUNCTION: LEGORACERS2 0x004cfe10
// Static initializer for g_waterFallFactoryRegistration

// scene/effects/steampoint.cpp
// FUNCTION: LEGORACERS2 0x004d0af0
// Static initializer for g_steamPointFactoryRegistration

// math/spline.cpp
// FUNCTION: LEGORACERS2 0x004d0b50
// Static initializer for g_twoPi

// game/world/splineobject.cpp
// FUNCTION: LEGORACERS2 0x004d0b70
// Static initializer for g_splineFactoryRegistration
// FUNCTION: LEGORACERS2 0x004d0be0
// Static initializer for g_splineDefaultBasis
// FUNCTION: LEGORACERS2 0x004d0c70
// Static initializer for g_splineControlPointModelPath

// scene/terrain/terrainocclusion.cpp
// FUNCTION: LEGORACERS2 0x004d2ca0
// Static initializer for g_twoPi

// scene/scripts/foyersceneeventstate.cpp
// FUNCTION: LEGORACERS2 0x004d62a0
// Static initializer for g_twoPi

// game/objects/gametemplateinstance.cpp
// FUNCTION: LEGORACERS2 0x004d6af0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004d7340
// Static initializer for g_splineLinkerFactoryRegistration

// scene/scripts/foyersceneactions.cpp
// FUNCTION: LEGORACERS2 0x004d73e0
// Static initializer for g_twoPi

// physics/collision/collisionsegmentquery.cpp
// FUNCTION: LEGORACERS2 0x004d78a0
// Static initializer for g_twoPi

// render/resources/renderertextureloading.cpp
// FUNCTION: LEGORACERS2 0x004d87f0
// Static initializer for g_twoPi

// render/device/rendererframeops.cpp
// FUNCTION: LEGORACERS2 0x004dc580
// Static initializer for g_twoPi

// render/pipeline/rendererstagebuilders.cpp
// FUNCTION: LEGORACERS2 0x004e1940
// Static initializer for g_twoPi

// game/world/layermanager.cpp
// FUNCTION: LEGORACERS2 0x004e64d0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004e64f0
// Static initializer for g_layerManagerFactoryRegistration

// game/runtime/gamemovement.cpp
// FUNCTION: LEGORACERS2 0x004e66a0
// Static initializer for g_twoPi

// core/debug/profiler.cpp
// FUNCTION: LEGORACERS2 0x004e71b0
// Static initializer for g_twoPi

// platform/system/platformfpu.cpp
// FUNCTION: LEGORACERS2 0x004e7ad0
// Static initializer for g_twoPi

// game/objects/gameobjectfactoryregistry.cpp
// FUNCTION: LEGORACERS2 0x004e7e00
// Static initializer for g_surfaceManagerFactoryRegistration

// render/models/modelskin.cpp
// FUNCTION: LEGORACERS2 0x004e7f00
// Static initializer for g_twoPi

// render/debug/visualisation.cpp
// FUNCTION: LEGORACERS2 0x004e83c0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004e83e0
// Static initializer for g_vizTransform
// FUNCTION: LEGORACERS2 0x004e84a0
// Static initializer for g_vizColour
// FUNCTION: LEGORACERS2 0x004e84d0
// Static initializer for g_vizViewerPosition
// FUNCTION: LEGORACERS2 0x004e8500
// Static initializer for g_vizApplicationValue0x5c
// FUNCTION: LEGORACERS2 0x004e8530
// Static initializer for g_vizApplicationValue0x60
// FUNCTION: LEGORACERS2 0x004e8560
// Static initializer for g_vizVertexSource
// FUNCTION: LEGORACERS2 0x004e8580
// Static initializer for g_vizTriangleSource
// FUNCTION: LEGORACERS2 0x004e85a0
// Static initializer for g_vizDefaultTransform
// FUNCTION: LEGORACERS2 0x004e8660
// Static initializer for g_vizDefaultColour
// FUNCTION: LEGORACERS2 0x004e8690
// Static initializer for g_vizDefaultViewerPosition

// game/world/skybox.cpp
// FUNCTION: LEGORACERS2 0x004e8e90
// Static initializer for g_twoPi

// render/buffers/rendererbufferobjects.cpp
// FUNCTION: LEGORACERS2 0x004e9410
// Static initializer for g_twoPi

// render/resources/rendereranimationresource.cpp
// FUNCTION: LEGORACERS2 0x004ea430
// Static initializer for g_twoPi

// render/terrain/rendererterrain.cpp
// FUNCTION: LEGORACERS2 0x004ea540
// Static initializer for g_twoPi

// input/service/inputqueries.cpp
// FUNCTION: LEGORACERS2 0x004ec3e0
// Static initializer for g_twoPi

// input/devices/inputdevice.cpp
// FUNCTION: LEGORACERS2 0x004ec580
// Static initializer for g_twoPi

// input/feedback/joystickfeedback.cpp
// FUNCTION: LEGORACERS2 0x004ec660
// Static initializer for g_twoPi

// audio/streaming/audiocommentary.cpp
// FUNCTION: LEGORACERS2 0x004ee6f0
// Static initializer for g_twoPi

// audio/service/audioservicemedia.cpp
// FUNCTION: LEGORACERS2 0x004eec20
// Static initializer for g_twoPi

// audio/output/audiooutputupdates.cpp
// FUNCTION: LEGORACERS2 0x004ef920
// Static initializer for g_twoPi

// audio/output/audiooutputproviders.cpp
// FUNCTION: LEGORACERS2 0x004f04d0
// Static initializer for g_twoPi

// audio/output/audioprovider.cpp
// FUNCTION: LEGORACERS2 0x004f0a90
// Static initializer for g_twoPi

// audio/streaming/audioframeobjects.cpp
// FUNCTION: LEGORACERS2 0x004f1190
// Static initializer for g_twoPi

// audio/music/audiomusiccontroller.cpp
// FUNCTION: LEGORACERS2 0x004f1310
// Static initializer for g_twoPi

// audio/streaming/audioreadrequests.cpp
// FUNCTION: LEGORACERS2 0x004f2100
// Static initializer for g_twoPi

// math/spline.cpp
// FUNCTION: LEGORACERS2 0x004f4940
// Static initializer for g_splineDefaultPoint
// FUNCTION: LEGORACERS2 0x004f4970
// Static initializer for g_splineDefaultTangent

// platform/timing/multimediatimer.cpp
// FUNCTION: LEGORACERS2 0x004f4a10
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004f4a30
// Static initializer for g_multimediaTimerStorage

// physics/collision/collisionservice.cpp
// FUNCTION: LEGORACERS2 0x004f4c40
// Static initializer for g_twoPi

// physics/collision/collisionproxy.cpp
// FUNCTION: LEGORACERS2 0x004f50d0
// Static initializer for g_twoPi

// physics/spatial/spatialregistry.cpp
// FUNCTION: LEGORACERS2 0x004f5130
// Static initializer for g_twoPi

// render/bitmap/bitmapimage.cpp
// FUNCTION: LEGORACERS2 0x004f5490
// Static initializer for g_twoPi

// scene/objects/foyermesh.cpp
// FUNCTION: LEGORACERS2 0x004f5d50
// Static initializer for g_twoPi

// scene/animation/foyerskeleton.cpp
// FUNCTION: LEGORACERS2 0x004f60e0
// Static initializer for g_twoPi

// platform/system/platformservices.cpp
// FUNCTION: LEGORACERS2 0x004f6300
// Static initializer for g_twoPi

// scene/animation/foyeranimationmaster.cpp
// FUNCTION: LEGORACERS2 0x004f63b0
// Static initializer for g_twoPi

// scene/animation/foyeranimationplayer.cpp
// FUNCTION: LEGORACERS2 0x004f6830
// Static initializer for g_twoPi

// scene/terrain/terraineditor.cpp
// FUNCTION: LEGORACERS2 0x004f6de0
// Static initializer for g_twoPi

// scene/effects/watersheet.cpp
// FUNCTION: LEGORACERS2 0x004f6f60
// Static initializer for g_twoPi

// game/objects/gameobjectterrainray.cpp
// FUNCTION: LEGORACERS2 0x004f8460
// Static initializer for g_twoPi

// physics/spatial/spatialgrid.cpp
// FUNCTION: LEGORACERS2 0x004f9040
// Static initializer for g_spatialGridOrigin

// physics/collision/collisionshapes.cpp
// FUNCTION: LEGORACERS2 0x004f90d0
// Static initializer for g_twoPi

// physics/collision/collisionresource.cpp
// FUNCTION: LEGORACERS2 0x004fa5d0
// Static initializer for g_twoPi

// scene/terrain/terraincollisionquery.cpp
// FUNCTION: LEGORACERS2 0x004fae10
// Static initializer for g_twoPi

// physics/collision/collisionqueries.cpp
// FUNCTION: LEGORACERS2 0x004fb030
// Static initializer for g_twoPi

// physics/collision/collisionspatialindex.cpp
// FUNCTION: LEGORACERS2 0x004fb4e0
// Static initializer for g_twoPi

// render/draw/rendererimmediate.cpp
// FUNCTION: LEGORACERS2 0x004fb7e0
// Static initializer for g_twoPi

// render/draw/rendererquaddraw.cpp
// FUNCTION: LEGORACERS2 0x004fb870
// Static initializer for g_twoPi

// physics/dynamics/contactcache.cpp
// FUNCTION: LEGORACERS2 0x004fba20
// Static initializer for g_twoPi

// physics/dynamics/forcejoints.cpp
// FUNCTION: LEGORACERS2 0x004fbfe0
// Static initializer for g_forceSpringFactoryRegistration
// FUNCTION: LEGORACERS2 0x004fc010
// Static initializer for g_forceUniJointFactoryRegistration

// physics/dynamics/contactimpulse.cpp
// FUNCTION: LEGORACERS2 0x004fc040
// Static initializer for g_twoPi

// scene/effects/lightning.cpp
// FUNCTION: LEGORACERS2 0x004fc760
// Static initializer for g_twoPi

// scene/effects/sea.cpp
// FUNCTION: LEGORACERS2 0x004fdd20
// Static initializer for g_twoPi

// audio/sources/worldsound.cpp
// FUNCTION: LEGORACERS2 0x004ff8f0
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004ff910
// Static initializer for g_worldSoundFactoryRegistration

// scene/lighting/gamelightobjects.cpp
// FUNCTION: LEGORACERS2 0x004ff980
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x004ff9a0
// Static initializer for g_directionalLightFactoryRegistration
// FUNCTION: LEGORACERS2 0x004ffad0
// Static initializer for g_pointLightFactoryRegistration
// FUNCTION: LEGORACERS2 0x004ffbf0
// Static initializer for g_spotLightFactoryRegistration

// scene/lighting/spotlightobjects.cpp
// FUNCTION: LEGORACERS2 0x004ffdc0
// Static initializer for g_modelAndSpotLightFactoryRegistration

// scene/lighting/gamelightobjects.cpp
// FUNCTION: LEGORACERS2 0x00500130
// Static initializer for g_ambientLightFactoryRegistration

// scene/effects/watercourse.cpp
// FUNCTION: LEGORACERS2 0x00500280
// Static initializer for g_twoPi

// scene/lighting/spotlightobjects.cpp
// FUNCTION: LEGORACERS2 0x00501b30
// Static initializer for g_twoPi
// FUNCTION: LEGORACERS2 0x00501d60
// Static initializer for g_spotLightLinkerFactoryRegistration

// render/debug/visualisationshapes.cpp
// FUNCTION: LEGORACERS2 0x005027a0
// Static initializer for g_vizCubeBuilt
// FUNCTION: LEGORACERS2 0x005027e0
// Static initializer for g_vizCylinderBuilt
// FUNCTION: LEGORACERS2 0x00502820
// Static initializer for g_vizSphereBuilt
// FUNCTION: LEGORACERS2 0x00502860
// Static initializer for g_vizConeBuilt
// FUNCTION: LEGORACERS2 0x005028a0
// Static initializer for g_vizArrowBuilt

// audio/output/audioformat.cpp
// FUNCTION: LEGORACERS2 0x00502d00
// Static initializer for g_twoPi

// physics/spatial/spatialslots.cpp
// FUNCTION: LEGORACERS2 0x00507300
// Static initializer for g_twoPi

// physics/spatial/spatialqueries.cpp
// FUNCTION: LEGORACERS2 0x005077a0
// Static initializer for g_twoPi

// physics/spatial/spatialgrid.cpp
// FUNCTION: LEGORACERS2 0x005084a0
// Static initializer for g_twoPi

// physics/collision/collisionmodelsegment.cpp
// FUNCTION: LEGORACERS2 0x00508d80
// Static initializer for g_twoPi

#endif // LR2_STATICINITIALIZERS_H
