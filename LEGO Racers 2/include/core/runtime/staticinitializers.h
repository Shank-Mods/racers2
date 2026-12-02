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
// variable's GLOBAL marker in its source file). See
// docs/wip/static-initialisers.md.


// game/world/racestartposition.cpp
// FUNCTION: LEGORACERS2 0x0040ec70
// Static initializer for g_raceStartPositionFactoryRegistration

// game/world/checkpoints.cpp
// FUNCTION: LEGORACERS2 0x0042d1c0
// Static initializer for g_mapMarkerFactoryRegistration

// game/world/trackpickups.cpp
// FUNCTION: LEGORACERS2 0x00439560
// Static initializer for g_bonusVortexFactoryRegistration
// FUNCTION: LEGORACERS2 0x0043b490
// Static initializer for g_goldenBrickFactoryRegistration

// game/character/minifigobject.cpp
// FUNCTION: LEGORACERS2 0x0043c590
// Static initializer for g_miniFigFactoryRegistration

// scene/effects/flarecircle.cpp
// FUNCTION: LEGORACERS2 0x0043c5e0
// Static initializer for g_flareFactoryRegistration
// FUNCTION: LEGORACERS2 0x0043c730
// Static initializer for g_flareCircleFactoryRegistration

// audio/reverb/reverbobjects.cpp
// FUNCTION: LEGORACERS2 0x0043ceb0
// Static initializer for g_reverbAreaFactoryRegistration
// FUNCTION: LEGORACERS2 0x0043cf20
// Static initializer for g_reverbGatewayFactoryRegistration
// FUNCTION: LEGORACERS2 0x0043dd00
// Static initializer for g_reverbInitFactoryRegistration

// game/race/legocar.cpp
// FUNCTION: LEGORACERS2 0x00440810
// Static initializer for g_legoCarFactoryRegistration

// game/world/checkpoints.cpp
// FUNCTION: LEGORACERS2 0x00451c40
// Static initializer for g_thePitsFactoryRegistration

// scene/objects/thrustermobile.cpp
// FUNCTION: LEGORACERS2 0x00452330
// Static initializer for g_thrusterMobileFactoryRegistration

// scene/effects/clouds.cpp
// FUNCTION: LEGORACERS2 0x0046b2a0
// Static initializer for g_cloudsFactoryRegistration

// scene/effects/worldsnow.cpp
// FUNCTION: LEGORACERS2 0x0046eb50
// Static initializer for g_worldSnowFactoryRegistration

// scene/effects/sunflare.cpp
// FUNCTION: LEGORACERS2 0x0046f6d0
// Static initializer for g_sunFlareFactoryRegistration

// scene/effects/boulderspitter.cpp
// FUNCTION: LEGORACERS2 0x0046fa60
// Static initializer for g_boulderSpitterFactoryRegistration

// scene/effects/fireworks.cpp
// FUNCTION: LEGORACERS2 0x004742e0
// Static initializer for g_fireWorkFactoryRegistration

// scene/effects/geyser.cpp
// FUNCTION: LEGORACERS2 0x00477500
// Static initializer for g_geyserFactoryRegistration

// scene/effects/laser.cpp
// FUNCTION: LEGORACERS2 0x00478ba0
// Static initializer for g_laserFactoryRegistration

// game/world/trackpickups.cpp
// FUNCTION: LEGORACERS2 0x004899b0
// Static initializer for g_weaponPickupFactoryRegistration

// scene/objects/legostompermech.cpp
// FUNCTION: LEGORACERS2 0x004933d0
// Static initializer for g_legoStomperMechFactoryRegistration

// game/modes/bonuspickup.cpp
// FUNCTION: LEGORACERS2 0x00496490
// Static initializer for g_bonusPickupFactoryRegistration

// physics/dynamics/physicallifecycletransforms.cpp
// FUNCTION: LEGORACERS2 0x004a71e0
// Static initializer for g_worldPropertiesFactoryRegistration

// game/world/killspheresupervisor.cpp
// FUNCTION: LEGORACERS2 0x004b6dd0
// Static initializer for g_killSphereFactoryRegistration
// FUNCTION: LEGORACERS2 0x004b6e80
// Static initializer for g_killBoxFactoryRegistration
// FUNCTION: LEGORACERS2 0x004b6f50
// Static initializer for g_killSphereSupervisorFactoryRegistration

// game/world/checkpoints.cpp
// FUNCTION: LEGORACERS2 0x004bcc20
// Static initializer for g_checkPointSupervisorFactoryRegistration
// FUNCTION: LEGORACERS2 0x004bccc0
// Static initializer for g_checkPointFactoryRegistration

// game/race/carbase.cpp
// FUNCTION: LEGORACERS2 0x004c77e0
// Static initializer for g_carBaseFactoryRegistration

// scene/effects/waterfall.cpp
// FUNCTION: LEGORACERS2 0x004cfe10
// Static initializer for g_waterFallFactoryRegistration

// scene/effects/steampoint.cpp
// FUNCTION: LEGORACERS2 0x004d0af0
// Static initializer for g_steamPointFactoryRegistration

// game/objects/gametemplateinstance.cpp
// FUNCTION: LEGORACERS2 0x004d7340
// Static initializer for g_splineLinkerFactoryRegistration

// game/world/layermanager.cpp
// FUNCTION: LEGORACERS2 0x004e64f0
// Static initializer for g_layerManagerFactoryRegistration

// game/objects/gameobjectfactoryregistry.cpp
// FUNCTION: LEGORACERS2 0x004e7e00
// Static initializer for g_surfaceManagerFactoryRegistration

// physics/dynamics/forcejoints.cpp
// FUNCTION: LEGORACERS2 0x004fbfe0
// Static initializer for g_forceSpringFactoryRegistration
// FUNCTION: LEGORACERS2 0x004fc010
// Static initializer for g_forceUniJointFactoryRegistration

// audio/sources/worldsound.cpp
// FUNCTION: LEGORACERS2 0x004ff910
// Static initializer for g_worldSoundFactoryRegistration

// scene/lighting/gamelightobjects.cpp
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

// scene/lighting/spotlightobjects.cpp
// FUNCTION: LEGORACERS2 0x00501d60
// Static initializer for g_spotLightLinkerFactoryRegistration

#endif // LR2_STATICINITIALIZERS_H
