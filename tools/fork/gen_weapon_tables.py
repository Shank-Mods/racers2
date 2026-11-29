"""Generate LEGO Racers 2/src/game/weapons/weapontables.cpp from the original.

    python tools/fork/gen_weapon_tables.py

Every weapon class has two dispatch tables: a 26-slot object table and a
20-slot physical-state table. Most slots hold the same functions as the foyer
model object's tables (retail 0x005362b4 and 0x00536264), which the rebuild
already has. This script reads each weapon table from the configured original
and emits, per class, the list of slots that differ:

  * a shared trivial function (return, return 0, return 1 ...) maps to the
    rebuild's existing one;
  * "mov eax, imm32; ret" in slot +0x50 becomes a size function;
  * anything else becomes a guard that stops the game and reports the retail
    address of the missing function.

The generated file builds the tables at start-up by copying the foyer tables
and applying those lists. Replace a guard by adding the recovered function to
RECOVERED below and regenerating. Nothing is executed from the original.
"""
import os
import struct

import _common
import disasm

FOYER_OBJECT = 0x005362B4
FOYER_LIFECYCLE = 0x00536264
OBJECT_SLOTS = 26
LIFECYCLE_SLOTS = 20

# Retail targets of the plain GameObject table (GAME_OBJECT_BASE_DISPATCH_
# INITIALIZER), the reference for classes that are not model objects. Slot
# +0x10 is never shared, so its entry does not matter.
GAMEOBJECT_OBJECT = [
    0x004534E0, 0x004A3010, 0x004038D0, 0x004038D0, 0x00000000, 0x00403920, 0x00403900, 0x004BA270,
    0x00403910, 0x00403910, 0x004038D0, 0x004038D0, 0x004AA790, 0x00403930, 0x00403910, 0x004038E0,
    0x00403910, 0x004038F0, 0x004A30E0, 0x00403930,
]

CLASSES = [
    ("Base", 0x005334EC, 0x0053349C),
    ("Nemesis", 0x00533898, 0x00533848),
    ("Shockwave", 0x00533B08, 0x00533AB8),
    ("ThunderBall", 0x00533ED8, 0x00533E88),
    ("Corkscrew", 0x005336B4, 0x00533664),
    ("Slizer", 0x00533C34, 0x00533BE4),
    ("Bloodhound", 0x005335E0, 0x00533590),
    ("Stealth", 0x00533DF0, 0x00533DA0),
    ("Oilslick", 0x0053396C, 0x0053391C),
    ("Icespikes", 0x005337B4, 0x00533764),
    # Not a weapon class: the sensor object the corkscrew creates. Its object
    # table has only the twenty GameObject slots.
    ("DiskSensor", 0x00533CF4, 0x00533CA4, 20),
    # The bonus game managers (BonusGameManager, one class per world). Plain
    # GameObjects: no physical state, so no second table.
    ("BonusGame", 0x00534574, None, 26),
    ("BonusSandy", 0x00534780, None, 26),
    ("BonusDino", 0x00534334, None, 26),
    ("BonusArctic", 0x005343DC, None, 26),
    ("BonusMars", 0x005346AC, None, 26),
    ("BonusXalax", 0x00534610, None, 26),
]

TRIVIAL = {
    0x004038D0: "GameObjectBaseNoOp",
    0x00479030: "GameObjectBaseNoOp",
    0x00403910: "GameObjectBaseZero",
    0x00403920: "GameObjectBaseTrue",
    0x00403930: "GameObjectBaseNoOpOneArgument",
    0x004038E0: "GameObjectBaseNoOpTwoArguments",
    0x004038F0: "GameObjectBaseZeroTwoArguments",
    0x00403900: "GameObjectBaseZeroOneArgument",
    0x004047A0: "GameObjectBaseZeroOneArgument",
}

# Retail address -> (declaration, expression) for recovered slot functions.
RECOVERED = {
    0x004954A0: ("LegoU32 __fastcall FoyerManagerGetObjectSize(GameObject*, void*);", "(void*) &FoyerManagerGetObjectSize"),
    0x004A3010: ("", "(void*) &GameObjectBaseApplyChildTransform"),
    0x004A30E0: ("", "(void*) &GameObjectBaseUpdateRegion"),
    0x004BA270: ("", "(void*) &GameObjectBaseRemove"),
    0x004AA790: ("", "(void*) &GameObjectBaseDrawChild"),
    0x004534E0: ("", "(void*) &GameObjectBaseDestroy"),
    0x00481410: ("void __fastcall InitializeWeapon(GameObject*, void*);", "(void*) &InitializeWeapon"),
    0x00481470: ("LegoU32 __fastcall UpdateWeapon(GameObject*, void*, LegoFloat);", "(void*) &UpdateWeapon"),
    0x004814b0: ("void __fastcall FireWeapon(GameObject*, void*, void*);", "(void*) &FireWeapon"),
    0x00481500: ("void __fastcall StopWeapon(GameObject*, void*);", "(void*) &StopWeapon"),
    0x00486c60: ("void __fastcall InitializeWeaponNemesis(GameObject*, void*);", "(void*) &InitializeWeaponNemesis"),
    0x0048e570: (
        "void __fastcall InitializeWeaponThunderBall(GameObject*, void*);",
        "(void*) &InitializeWeaponThunderBall",
    ),
    0x00483b20: (
        "void __fastcall InitializeWeaponCorkscrew(GameObject*, void*);",
        "(void*) &InitializeWeaponCorkscrew",
    ),
    0x0048d600: ("void __fastcall InitializeDiskSensor(GameObject*, void*);", "(void*) &InitializeDiskSensor"),
    0x0048b8d0: ("void __fastcall InitializeWeaponSlizer(GameObject*, void*);", "(void*) &InitializeWeaponSlizer"),
    0x004819f0: (
        "void __fastcall InitializeWeaponBloodhound(GameObject*, void*);",
        "(void*) &InitializeWeaponBloodhound",
    ),
    0x0048dbf0: ("void __fastcall InitializeWeaponStealth(GameObject*, void*);", "(void*) &InitializeWeaponStealth"),
    0x004889f0: ("void __fastcall InitializeWeaponOilslick(GameObject*, void*);", "(void*) &InitializeWeaponOilslick"),
    0x00485d40: (
        "void __fastcall InitializeWeaponIcespikes(GameObject*, void*);",
        "(void*) &InitializeWeaponIcespikes",
    ),
    0x00496860: (
        "void __fastcall InitializeBonusGameManager(GameObject*, void*);",
        "(void*) &InitializeBonusGameManager",
    ),
    0x00489b60: ("void __fastcall InitializeWeaponShockwave(GameObject*, void*);", "(void*) &InitializeWeaponShockwave"),
    0x00496E70: ("LegoU32 __fastcall UpdateBonusGameManager(GameObject*, void*, LegoU32);", "(void*) &UpdateBonusGameManager"),
    # Bonus game manager teardown. The six deleting destructors (base and one per
    # world) only restore their class's table before ~GameObject, so they map to
    # the shared GameObjectBaseDestroy.
    0x00496E10: ("void __fastcall RemoveBonusGameManager(GameObject*, void*);", "(void*) &RemoveBonusGameManager"),
    0x00499450: ("void __fastcall DrawSandyBonusGame(GameObject*, void*);", "(void*) &DrawSandyBonusGame"),
    0x00498070: ("void __fastcall ReleaseBonusGameTextures(GameObject*, void*);", "(void*) &ReleaseBonusGameTextures"),
    0x00496730: ("", "(void*) &GameObjectBaseDestroy"),
    0x004954C0: ("", "(void*) &GameObjectBaseDestroy"),
    0x004956A0: ("", "(void*) &GameObjectBaseDestroy"),
    0x00498440: ("", "(void*) &GameObjectBaseDestroy"),
    0x004982E0: ("", "(void*) &GameObjectBaseDestroy"),
    0x00498610: ("", "(void*) &GameObjectBaseDestroy"),
    # Weapon drafts, 2026-11-29: base, slizer, oilslick, icespikes.
    0x00451BE0: ("void __fastcall CarDisplayModelRemove(GameObject*, void*);", "(void*) &CarDisplayModelRemove"),
    0x004BA130: ("extern void* const g_getSecondaryRenderZero;", "g_getSecondaryRenderZero"),
    0x00473140: ("", "(void*) &GameObjectBaseZero"),
    0x0048D9F0: ("", "(void*) &GameObjectBaseZero"),
    0x0048DA00: ("", "(void*) &GameObjectBaseZero"),
    0x00486A80: ("", "(void*) &GameObjectBaseTrue"),
    0x00485D30: ("LegoFloat __fastcall GetWeaponFlashTimeOne(GameObject*, void*);", "(void*) &GetWeaponFlashTimeOne"),
    0x00485F90: ("void __fastcall RemoveWeaponWithTexture(GameObject*, void*);", "(void*) &RemoveWeaponWithTexture"),
    0x00488B00: ("void __fastcall GiveDroppedWeaponToRacer(GameObject*, void*, void*);", "(void*) &GiveDroppedWeaponToRacer"),
    0x00488BB0: ("LegoU32 __fastcall UpdateOilslick(GameObject*, void*, LegoFloat);", "(void*) &UpdateOilslick"),
    0x00488D60: ("void __fastcall DrawOilslick(GameObject*, void*);", "(void*) &DrawOilslick"),
    0x00488B20: ("void __fastcall FireOilslick(GameObject*, void*);", "(void*) &FireOilslick"),
    0x00488B70: ("void __fastcall StopOilslick(GameObject*, void*);", "(void*) &StopOilslick"),
    0x00486080: ("LegoU32 __fastcall UpdateIceSpikes(GameObject*, void*, LegoFloat);", "(void*) &UpdateIceSpikes"),
    0x004864C0: ("void __fastcall DrawIceSpikes(GameObject*, void*);", "(void*) &DrawIceSpikes"),
    0x00485FB0: ("void __fastcall FireIceSpikes(GameObject*, void*);", "(void*) &FireIceSpikes"),
    0x00486030: ("void __fastcall StopIceSpikes(GameObject*, void*);", "(void*) &StopIceSpikes"),
    0x00486A20: ("LegoU32 __fastcall IceSpikesLifecycleContact(PhysicalLifecycleState*, void*, struct CollisionContact*);", "(void*) &IceSpikesLifecycleContact"),
    0x0048C060: ("LegoU32 __fastcall UpdateWeaponSlizer(GameObject*, void*, LegoFloat);", "(void*) &UpdateWeaponSlizer"),
    0x0048BA20: ("void __fastcall RemoveWeaponSlizer(GameObject*, void*);", "(void*) &RemoveWeaponSlizer"),
    0x0048C740: ("LegoU32 __fastcall IntegrateWeaponSlizerMotion(GameObject*, void*);", "(void*) &IntegrateWeaponSlizerMotion"),
    0x0048C540: ("LegoU32 __fastcall ApplyWeaponSlizerForces(GameObject*, void*);", "(void*) &ApplyWeaponSlizerForces"),
    0x0048C340: ("void __fastcall DrawWeaponSlizer(GameObject*, void*);", "(void*) &DrawWeaponSlizer"),
    0x0048BAA0: ("void __fastcall GiveWeaponSlizerToRacer(GameObject*, void*, void*);", "(void*) &GiveWeaponSlizerToRacer"),
    0x0048BAE0: ("void __fastcall FireWeaponSlizer(GameObject*, void*);", "(void*) &FireWeaponSlizer"),
    0x0048BF10: ("void __fastcall StopWeaponSlizer(GameObject*, void*);", "(void*) &StopWeaponSlizer"),
    0x0048DA20: ("LegoU32 __fastcall WeaponSlizerLifecycleIntegrate(PhysicalLifecycleState*, void*);", "(void*) &WeaponSlizerLifecycleIntegrate"),
    0x0048DA30: ("LegoU32 __fastcall WeaponSlizerLifecycleApplyForces(PhysicalLifecycleState*, void*);", "(void*) &WeaponSlizerLifecycleApplyForces"),
    0x0048C8F0: ("LegoU32 __fastcall WeaponSlizerLifecycleIsIdle(PhysicalLifecycleState*, void*, LegoU32);", "(void*) &WeaponSlizerLifecycleIsIdle"),
    0x0048C880: ("void __fastcall WeaponSlizerLifecycleContact(PhysicalLifecycleState*, void*, struct CollisionContact*, LegoU32);", "(void*) &WeaponSlizerLifecycleContact"),
    # Corkscrew, disk sensor, bloodhound.
    0x00483AD0: ("LegoFloat __fastcall GetWeaponCorkscrewSlot0x54Value(GameObject*, void*);", "(void*) &GetWeaponCorkscrewSlot0x54Value"),
    0x00483AE0: ("GameObject* __fastcall DestroyWeaponCorkscrew(GameObject*, void*, LegoU32);", "(void*) &DestroyWeaponCorkscrew"),
    0x00484A60: ("LegoU32 __fastcall UpdateWeaponCorkscrew(GameObject*, void*, LegoFloat);", "(void*) &UpdateWeaponCorkscrew"),
    0x004845B0: ("void __fastcall RemoveWeaponCorkscrew(GameObject*, void*);", "(void*) &RemoveWeaponCorkscrew"),
    0x004857B0: ("LegoU32 __fastcall IntegrateWeaponCorkscrewMotion(GameObject*, void*);", "(void*) &IntegrateWeaponCorkscrewMotion"),
    0x00485520: ("LegoU32 __fastcall ApplyWeaponCorkscrewForces(GameObject*, void*);", "(void*) &ApplyWeaponCorkscrewForces"),
    0x00485110: ("void __fastcall DrawWeaponCorkscrew(GameObject*, void*);", "(void*) &DrawWeaponCorkscrew"),
    0x004846C0: ("void __fastcall GiveWeaponCorkscrew(GameObject*, void*, void*);", "(void*) &GiveWeaponCorkscrew"),
    0x00484750: ("void __fastcall FireWeaponCorkscrew(GameObject*, void*);", "(void*) &FireWeaponCorkscrew"),
    0x00484960: ("void __fastcall StopWeaponCorkscrew(GameObject*, void*);", "(void*) &StopWeaponCorkscrew"),
    0x004859E0: ("LegoU32 __fastcall WeaponCorkscrewLifecycleIntegrate(PhysicalLifecycleState*, void*);", "(void*) &WeaponCorkscrewLifecycleIntegrate"),
    0x004859F0: ("LegoU32 __fastcall WeaponCorkscrewLifecycleApplyForces(PhysicalLifecycleState*, void*);", "(void*) &WeaponCorkscrewLifecycleApplyForces"),
    0x00485990: ("LegoU32 __fastcall WeaponCorkscrewLifecycleCollide(PhysicalLifecycleState*, void*, struct CollisionContact*);", "(void*) &WeaponCorkscrewLifecycleCollide"),
    0x00485980: ("void __fastcall WeaponCorkscrewLifecycleContact(PhysicalLifecycleState*, void*, LegoU32, LegoU32);", "(void*) &WeaponCorkscrewLifecycleContact"),
    0x00485A00: ("GameObject* __fastcall WeaponCorkscrewLifecycleDestroy(PhysicalLifecycleState*, void*, LegoU32);", "(void*) &WeaponCorkscrewLifecycleDestroy"),
    0x0048D5C0: ("GameObject* __fastcall DestroyDiskSensor(GameObject*, void*, LegoU32);", "(void*) &DestroyDiskSensor"),
    0x0048D6C0: ("LegoU32 __fastcall DiskSensorLifecycleCollide(PhysicalLifecycleState*, void*, struct CollisionContact*);", "(void*) &DiskSensorLifecycleCollide"),
    0x0048DA10: ("GameObject* __fastcall DiskSensorLifecycleDestroy(PhysicalLifecycleState*, void*, LegoU32);", "(void*) &DiskSensorLifecycleDestroy"),
    0x004819E0: ("LegoFloat __fastcall GetWeaponBloodhoundSlot0x54Value(GameObject*, void*);", "(void*) &GetWeaponBloodhoundSlot0x54Value"),
    0x00482100: ("void __fastcall RemoveWeaponBloodhound(GameObject*, void*);", "(void*) &RemoveWeaponBloodhound"),
    0x00482180: ("void __fastcall GiveWeaponBloodhound(GameObject*, void*, void*);", "(void*) &GiveWeaponBloodhound"),
    0x004821D0: ("void __fastcall FireWeaponBloodhound(GameObject*, void*);", "(void*) &FireWeaponBloodhound"),
    0x00482380: ("void __fastcall StopWeaponBloodhound(GameObject*, void*);", "(void*) &StopWeaponBloodhound"),
    0x00482400: ("LegoU32 __fastcall UpdateWeaponBloodhound(GameObject*, void*, LegoFloat);", "(void*) &UpdateWeaponBloodhound"),
    0x004828F0: ("LegoU32 __fastcall ApplyWeaponBloodhoundForces(GameObject*, void*);", "(void*) &ApplyWeaponBloodhoundForces"),
    0x004829A0: ("LegoU32 __fastcall IntegrateWeaponBloodhoundMotion(GameObject*, void*);", "(void*) &IntegrateWeaponBloodhoundMotion"),
    0x00482B00: ("void __fastcall DrawWeaponBloodhound(GameObject*, void*);", "(void*) &DrawWeaponBloodhound"),
    0x004834C0: ("LegoU32 __fastcall GetWeaponBloodhoundTarget(GameObject*, void*, struct LegoRacer**);", "(void*) &GetWeaponBloodhoundTarget"),
    0x00483460: ("void __fastcall WeaponBloodhoundLifecycleContact(PhysicalLifecycleState*, void*, struct CollisionContact*, LegoU32);", "(void*) &WeaponBloodhoundLifecycleContact"),
    0x00483510: ("LegoU32 __fastcall WeaponBloodhoundLifecycleIntegrate(PhysicalLifecycleState*, void*);", "(void*) &WeaponBloodhoundLifecycleIntegrate"),
    0x00483520: ("LegoU32 __fastcall WeaponBloodhoundLifecycleApplyForces(PhysicalLifecycleState*, void*);", "(void*) &WeaponBloodhoundLifecycleApplyForces"),
    # Nemesis, shockwave, stealth, thunderball.
    0x0048E020: ("void __fastcall FireDeployableWeapon(GameObject*, void*, void*);", "(void*) &FireDeployableWeapon"),
    0x00486C40: ("LegoFloat __fastcall GetWeaponNemesisDuration(GameObject*, void*);", "(void*) &GetWeaponNemesisDuration"),
    0x00487690: ("void __fastcall RemoveWeaponNemesis(GameObject*, void*);", "(void*) &RemoveWeaponNemesis"),
    0x00487730: ("void __fastcall DeployWeaponNemesis(GameObject*, void*);", "(void*) &DeployWeaponNemesis"),
    0x00487860: ("void __fastcall StopWeaponNemesis(GameObject*, void*);", "(void*) &StopWeaponNemesis"),
    0x004878B0: ("LegoU32 __fastcall UpdateWeaponNemesis(GameObject*, void*, LegoFloat);", "(void*) &UpdateWeaponNemesis"),
    0x00487E20: ("LegoU32 __fastcall ApplyWeaponNemesisForces(GameObject*, void*);", "(void*) &ApplyWeaponNemesisForces"),
    0x004882E0: ("void __fastcall QueueWeaponNemesisDraw(GameObject*, void*);", "(void*) &QueueWeaponNemesisDraw"),
    0x00488890: ("LegoU32 __fastcall ApplyWeaponNemesisLifecycleForces(PhysicalLifecycleState*, void*);", "(void*) &ApplyWeaponNemesisLifecycleForces"),
    0x00489B50: ("LegoFloat __fastcall GetWeaponShockwaveDuration(GameObject*, void*);", "(void*) &GetWeaponShockwaveDuration"),
    0x0048A1E0: ("void __fastcall RemoveWeaponShockwave(GameObject*, void*);", "(void*) &RemoveWeaponShockwave"),
    0x0048A260: ("void __fastcall DeployWeaponShockwave(GameObject*, void*);", "(void*) &DeployWeaponShockwave"),
    0x0048A2B0: ("void __fastcall StopWeaponShockwave(GameObject*, void*);", "(void*) &StopWeaponShockwave"),
    0x0048A2F0: ("LegoU32 __fastcall UpdateWeaponShockwave(GameObject*, void*, LegoFloat);", "(void*) &UpdateWeaponShockwave"),
    0x0048A650: ("void __fastcall QueueWeaponShockwaveDraw(GameObject*, void*);", "(void*) &QueueWeaponShockwaveDraw"),
    0x0048DB90: ("LegoFloat __fastcall GetWeaponStealthDuration(GameObject*, void*);", "(void*) &GetWeaponStealthDuration"),
    0x0048DBB0: ("GameObject* __fastcall DestroyWeaponStealth(GameObject*, void*, LegoU32);", "(void*) &DestroyWeaponStealth"),
    0x0048DFE0: ("void __fastcall RemoveWeaponStealth(GameObject*, void*);", "(void*) &RemoveWeaponStealth"),
    0x0048E030: ("void __fastcall DeployWeaponStealth(GameObject*, void*);", "(void*) &DeployWeaponStealth"),
    0x0048E090: ("void __fastcall StopWeaponStealth(GameObject*, void*);", "(void*) &StopWeaponStealth"),
    0x0048E120: ("LegoU32 __fastcall UpdateWeaponStealth(GameObject*, void*, LegoFloat);", "(void*) &UpdateWeaponStealth"),
    0x0048E3A0: ("void __fastcall WeaponStealthProcessMessage(GameObject*, void*, const CharBuffer24*, void*);", "(void*) &WeaponStealthProcessMessage"),
    0x0048E460: ("GameObject* __fastcall DestroyWeaponStealthLifecycle(PhysicalLifecycleState*, void*, LegoU32);", "(void*) &DestroyWeaponStealthLifecycle"),
    0x0048E520: ("LegoFloat __fastcall GetWeaponThunderBallDuration(GameObject*, void*);", "(void*) &GetWeaponThunderBallDuration"),
    0x0048E530: ("GameObject* __fastcall DestroyWeaponThunderBall(GameObject*, void*, LegoU32);", "(void*) &DestroyWeaponThunderBall"),
    0x0048EFC0: ("void __fastcall RemoveWeaponThunderBall(GameObject*, void*);", "(void*) &RemoveWeaponThunderBall"),
    0x0048F060: ("void __fastcall FireWeaponThunderBall(GameObject*, void*, void*);", "(void*) &FireWeaponThunderBall"),
    0x0048F0D0: ("void __fastcall DeployWeaponThunderBall(GameObject*, void*);", "(void*) &DeployWeaponThunderBall"),
    0x0048F190: ("void __fastcall StopWeaponThunderBall(GameObject*, void*);", "(void*) &StopWeaponThunderBall"),
    0x0048F1D0: ("LegoU32 __fastcall UpdateWeaponThunderBall(GameObject*, void*, LegoFloat);", "(void*) &UpdateWeaponThunderBall"),
    0x0048FBF0: ("void __fastcall QueueWeaponThunderBallDraw(GameObject*, void*);", "(void*) &QueueWeaponThunderBallDraw"),
    0x0048FC80: ("void __fastcall DrawWeaponThunderBall(GameObject*, void*, LegoU32);", "(void*) &DrawWeaponThunderBall"),
    0x0048FD20: ("GameObject* __fastcall DestroyWeaponThunderBallLifecycle(PhysicalLifecycleState*, void*, LegoU32);", "(void*) &DestroyWeaponThunderBallLifecycle"),
}


def identifier(name):
    return name.replace("0x", "X")


def main():
    image = disasm.Image(_common.original_exe())

    def table(address, count):
        return [struct.unpack("<I", image.read(address + 4 * i, 4))[0] for i in range(count)]

    foyer_object = table(FOYER_OBJECT, 20)
    foyer_lifecycle = table(FOYER_LIFECYCLE, LIFECYCLE_SLOTS)
    guards = set()
    sizes = {}
    declarations = []
    blocks = []

    def entry(target, slot, reference):
        if reference is not None and slot < len(reference) and target == reference[slot]:
            return None
        if target in RECOVERED:
            declaration, expression = RECOVERED[target]
            if declaration and declaration not in declarations:
                declarations.append(declaration)
            return expression
        if target in TRIVIAL:
            return "(void*) &%s" % TRIVIAL[target]
        code = image.read(target, 6)
        if code[0] == 0xB8 and code[5] == 0xC3:
            value = struct.unpack("<I", code[1:5])[0]
            sizes[target] = value
            return "(void*) &WeaponReturn_%08x" % target
        guards.add(target)
        return "(void*) &WeaponGuard_%08x" % target

    for entry_class in CLASSES:
        name, object_table, lifecycle_table = entry_class[:3]
        object_slots = entry_class[3] if len(entry_class) > 3 else OBJECT_SLOTS
        ident = identifier(name)
        if lifecycle_table is None:
            lines = ["// Class %s: object table 0x%08x (plain GameObject)." % (name, object_table)]
            reference = GAMEOBJECT_OBJECT
        else:
            lines = ["// Class %s: object table 0x%08x, physical-state table 0x%08x." % (name, object_table, lifecycle_table)]
            reference = foyer_object
        lines.append("static const WeaponSlotOverride g_weapon%sObjectOverrides[] = {" % ident)
        for slot, target in enumerate(table(object_table, object_slots)):
            expression = entry(target, slot, reference)
            if expression is not None:
                lines.append("\t{0x%02x, %s}, // 0x%08x" % (slot * 4, expression, target))
        lines.append("\t{0xff, NULL}")
        lines.append("};")
        lines.append("WeaponObjectDispatch g_weapon%sObjectDispatch;" % ident)
        if lifecycle_table is not None:
            lines.append("static const WeaponSlotOverride g_weapon%sLifecycleOverrides[] = {" % ident)
            for slot, target in enumerate(table(lifecycle_table, LIFECYCLE_SLOTS)):
                expression = entry(target, slot, foyer_lifecycle)
                if expression is not None:
                    lines.append("\t{0x%02x, %s}, // 0x%08x" % (slot * 4, expression, target))
            lines.append("\t{0xff, NULL}")
            lines.append("};")
            lines.append("PhysicalLifecycleDispatch g_weapon%sLifecycleDispatch;" % ident)
        blocks.append("\n".join(lines))

    out = []
    out.append("// Generated by tools/fork/gen_weapon_tables.py from the retail dispatch tables.")
    out.append("// Do not edit by hand: add recovered functions to RECOVERED in that script")
    out.append("// and regenerate.")
    out.append("//")
    out.append("// Each weapon class's two dispatch tables are built at start-up from the foyer")
    out.append("// model object's tables plus the overrides listed here. Retail has them as")
    out.append("// constant data, so none of these tables is labelled.")
    out.append('#include "game/weapons/weapontables.h"')
    out.append("")
    out.append('#include "game/objects/gameobjectdispatch.h"')
    out.append('#include "game/objects/gamemanager.h"')
    out.append('#include "scene/objects/foyermodelrender.h"')
    out.append("")
    out.append("#include <string.h>")
    out.append("")
    out.append("extern const PhysicalLifecycleDispatch g_foyerModelLifecycleDispatch;")
    out.append("extern const GameObjectDispatchView g_gameObjectBaseDispatch;")
    out.append("__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress);")
    for declaration in declarations:
        out.append(declaration)
    out.append("")
    out.append("// One stop marker per missing slot function; the number is its retail address.")
    out.append("#define WEAPON_GUARD(p_address)                                                                                \\")
    out.append("\tstatic void __fastcall WeaponGuard_##p_address(void*, void*)                                                 \\")
    out.append("\t{                                                                                                          \\")
    out.append("\t\tReportUnfinishedFunction(0x##p_address);                                                                 \\")
    out.append("\t}")
    for target in sorted(guards):
        out.append("WEAPON_GUARD(%08x)" % target)
    out.append("#undef WEAPON_GUARD")
    out.append("")
    out.append("// Slot +0x50 of each object table returns the class's size in bytes.")
    for target in sorted(sizes):
        out.append("static LegoU32 __fastcall WeaponReturn_%08x(void*, void*)" % target)
        out.append("{")
        out.append("\treturn 0x%x;" % sizes[target])
        out.append("}")
    out.append("")
    out.append("struct WeaponSlotOverride {")
    out.append("\tLegoU8 m_offset; // 0xff ends the list")
    out.append("\tvoid* m_function;")
    out.append("};")
    out.append("")
    out.append("\n\n".join(blocks))
    out.append("")
    out.append("static void BuildWeaponDispatch(")
    out.append("\tWeaponObjectDispatch* p_object,")
    out.append("\tconst void* p_base,")
    out.append("\tconst WeaponSlotOverride* p_objectOverrides,")
    out.append("\tPhysicalLifecycleDispatch* p_lifecycle,")
    out.append("\tconst WeaponSlotOverride* p_lifecycleOverrides")
    out.append(")")
    out.append("{")
    out.append("\tmemcpy(p_object->m_slots, p_base, 20 * sizeof(void*));")
    out.append("\tfor (; p_objectOverrides->m_offset != 0xff; p_objectOverrides++) {")
    out.append("\t\tp_object->m_slots[p_objectOverrides->m_offset / 4] = p_objectOverrides->m_function;")
    out.append("\t}")
    out.append("\tif (p_lifecycle == NULL) {")
    out.append("\t\treturn;")
    out.append("\t}")
    out.append("\t*p_lifecycle = g_foyerModelLifecycleDispatch;")
    out.append("\tfor (; p_lifecycleOverrides->m_offset != 0xff; p_lifecycleOverrides++) {")
    out.append("\t\tp_lifecycle->m_slots[p_lifecycleOverrides->m_offset / 4] =")
    out.append("\t\t\t(void(__cdecl*)()) p_lifecycleOverrides->m_function;")
    out.append("\t}")
    out.append("}")
    out.append("")
    out.append("struct WeaponDispatchStartup {")
    out.append("\tWeaponDispatchStartup()")
    out.append("\t{")
    for entry_class in CLASSES:
        name = entry_class[0]
        ident = identifier(name)
        plain = entry_class[2] is None
        out.append("\t\tBuildWeaponDispatch(")
        out.append("\t\t\t&g_weapon%sObjectDispatch," % ident)
        out.append("\t\t\t%s," % ("&g_gameObjectBaseDispatch" if plain else "&g_foyerModelRenderDispatch"))
        out.append("\t\t\tg_weapon%sObjectOverrides," % ident)
        out.append("\t\t\t%s," % ("NULL" if plain else "&g_weapon%sLifecycleDispatch" % ident))
        out.append("\t\t\t%s" % ("NULL" if plain else "g_weapon%sLifecycleOverrides" % ident))
        out.append("\t\t);")
    out.append("\t}")
    out.append("};")
    out.append("static WeaponDispatchStartup g_weaponDispatchStartup;")
    out.append("")

    path = os.path.join(_common.SRC, "game", "weapons", "weapontables.cpp")
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(out))

    header = []
    header.append("#ifndef LR2_WEAPONTABLES_H")
    header.append("#define LR2_WEAPONTABLES_H")
    header.append("")
    header.append("// Generated by tools/fork/gen_weapon_tables.py; see weapontables.cpp.")
    header.append('#include "decomp.h"')
    header.append('#include "physics/dynamics/physicallifecycle.h"')
    header.append('#include "types.h"')
    header.append("")
    header.append("// A weapon's object table: the twenty GameObject slots, then +0x50 (object")
    header.append("// size) and five weapon slots through +0x64.")
    header.append("struct WeaponObjectDispatch {")
    header.append("\tvoid* m_slots[%d];" % OBJECT_SLOTS)
    header.append("};")
    header.append("DECOMP_SIZE_ASSERT(WeaponObjectDispatch, 0x%x);" % (OBJECT_SLOTS * 4))
    header.append("")
    for entry_class in CLASSES:
        name = entry_class[0]
        ident = identifier(name)
        header.append("extern WeaponObjectDispatch g_weapon%sObjectDispatch;" % ident)
        if entry_class[2] is not None:
            header.append("extern PhysicalLifecycleDispatch g_weapon%sLifecycleDispatch;" % ident)
    header.append("")
    header.append("#endif // LR2_WEAPONTABLES_H")
    header.append("")
    header_path = os.path.join(_common.ROOT, "LEGO Racers 2", "include", "game", "weapons", "weapontables.h")
    with open(header_path, "w", newline="\n") as f:
        f.write("\n".join(header))
    print("%d guards, %d size functions" % (len(guards), len(sizes)))


if __name__ == "__main__":
    main()
