"""Generate LEGO Racers 2/src/game/weapons/weapontables.cpp from the original.

    python tools/fork/gen_weapon_tables.py

Every weapon class has two dispatch tables: a 26-slot object table and a
20-slot physical-state table. Most slots hold the same functions as the foyer
model object's tables (retail 0x005362b4 and 0x00536264). This script reads
each weapon table from the configured original and writes every slot out as
constant data, as retail has them:

  * a slot equal to the foyer table's uses the foyer function (FOYER_OBJECT_
    NAMES, FOYER_LIFECYCLE_NAMES below, in the order of foyermodelrender.cpp);
  * a recovered function (RECOVERED) or shared trivial function (TRIVIAL)
    maps to the rebuild's;
  * "mov eax, imm32; ret" in slot +0x50 becomes a size function;
  * anything else becomes a guard that stops the game and reports the retail
    address of the missing function (none are left).

Slots whose function the rebuild can only reach through a pointer variable
(RUNTIME) are stored at start-up. Replace a guard by adding the recovered
function to RECOVERED and regenerating. Nothing is executed from the original.
"""
import os
import struct

import _common
import disasm

FOYER_OBJECT = 0x005362B4
FOYER_LIFECYCLE = 0x00536264
OBJECT_SLOTS = 26
LIFECYCLE_SLOTS = 20

# The foyer model object's tables in the rebuild (foyermodelrender.cpp), slot
# by slot. A weapon slot equal to retail's foyer slot uses these.
FOYER_OBJECT_NAMES = [
    "DestroyFoyerModelRenderObject", "GameObjectBaseApplyChildTransform", "GameObjectBaseNoOp",
    "GameObjectBaseNoOp", "InitializeFoyerModelRenderObject", "GameObjectBaseTrue",
    "GameObjectBaseZeroOneArgument", "CarDisplayModelRemove", "IntegrateFoyerModelRenderMotion",
    "ApplyFoyerModelRenderForces", "GameObjectBaseNoOp", "GameObjectBaseNoOp", "GameObjectBaseDrawChild",
    "GameObjectBaseNoOpOneArgument", "GameObjectBaseZero", "GameObjectBaseNoOpTwoArguments",
    "GameObjectBaseZero", "GameObjectBaseZeroTwoArguments", "GameObjectBaseUpdateRegion",
    "UpdateFoyerModelRenderRegion",
]
FOYER_LIFECYCLE_NAMES = [
    "IsLifecycleActive", "GetLifecycleParentValue", "GameObjectBaseTrue", "CarDisplayLifecycleCopyTargetData",
    "GameObjectBaseNoOpOneArgument", "GetLifecyclePosition", "GetLifecycleRotation", "GetLifecycleOrientation",
    "SetLifecyclePosition", "SetLifecycleOrientation", "GetLifecycleParent", "IntegrateFoyerLifecycleMotion",
    "ApplyFoyerLifecycleForces", "GameObjectBaseZeroOneArgument", "GameObjectBaseNoOpOneArgument",
    "GameObjectBaseNoOpTwoArguments", "CaptureLifecycleTransform", "GetCapturedLifecycleTransform",
    "DestroyFoyerLifecycleOwner", "ClearLifecycleMotion",
]

# Slot functions the rebuild keeps static in another file (so that the
# linker does not fold them); that file exports a pointer, stored at start-up.
RUNTIME = {
    0x004BA130: ("extern void* const g_getSecondaryRenderZero;", "g_getSecondaryRenderZero"),
}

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
    # The bonus game managers (BonusGameManager) are not generated: their
    # retail tables have 36 slots, so bonusgamemanager.cpp defines them.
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
    0x00486c60: ("void __fastcall WeaponNemesisInitialiseObject(GameObject*, void*);", "(void*) &WeaponNemesisInitialiseObject"),
    0x0048e570: (
        "void __fastcall WeaponThunderBallInitialiseObject(GameObject*, void*);",
        "(void*) &WeaponThunderBallInitialiseObject",
    ),
    0x00483b20: (
        "void __fastcall InitializeWeaponCorkscrew(GameObject*, void*);",
        "(void*) &InitializeWeaponCorkscrew",
    ),
    0x0048d600: ("void __fastcall InitializeDiskSensor(GameObject*, void*);", "(void*) &InitializeDiskSensor"),
    0x0048b8d0: ("void __fastcall InitializeWeaponSlizer(GameObject*, void*);", "(void*) &InitializeWeaponSlizer"),
    0x004819f0: (
        "void __fastcall WeaponBloodhoundInitialiseObject(GameObject*, void*);",
        "(void*) &WeaponBloodhoundInitialiseObject",
    ),
    0x0048dbf0: ("void __fastcall InitializeWeaponStealth(GameObject*, void*);", "(void*) &InitializeWeaponStealth"),
    0x004889f0: ("void __fastcall WeaponOilslickInitialiseObject(GameObject*, void*);", "(void*) &WeaponOilslickInitialiseObject"),
    0x00485d40: (
        "void __fastcall WeaponIcespikesInitialiseObject(GameObject*, void*);",
        "(void*) &WeaponIcespikesInitialiseObject",
    ),
    0x00489b60: ("void __fastcall InitializeWeaponShockwave(GameObject*, void*);", "(void*) &InitializeWeaponShockwave"),
    # Weapon drafts, 2026-11-29: base, slizer, oilslick, icespikes.
    # A jump to CarDisplayModelRemove (0x004bcef0); checkpoints.cpp recovers it.
    0x00451BE0: ("void __fastcall RemoveThePits(GameObject*, void*);", "(void*) &RemoveThePits"),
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


def object_type(entry_class):
    if len(entry_class) > 3 and entry_class[3] != OBJECT_SLOTS:
        return "WeaponSensorObjectDispatch", entry_class[3]
    return "WeaponObjectDispatch", OBJECT_SLOTS


def main():
    image = disasm.Image(_common.original_exe())

    def table(address, count):
        return [struct.unpack("<I", image.read(address + 4 * i, 4))[0] for i in range(count)]

    foyer_object = table(FOYER_OBJECT, 20)
    foyer_lifecycle = table(FOYER_LIFECYCLE, LIFECYCLE_SLOTS)
    guards = set()
    sizes = {}
    declarations = []
    runtime = []
    blocks = []

    def declare(declaration):
        if declaration and declaration not in declarations:
            declarations.append(declaration)

    def entry(target, slot, reference, names):
        # The rebuild's function for one slot, as "&Name".
        if slot < len(reference) and target == reference[slot]:
            return "&" + names[slot]
        if target in RECOVERED:
            declaration, expression = RECOVERED[target]
            declare(declaration)
            return expression.replace("(void*) ", "")
        if target in TRIVIAL:
            return "&%s" % TRIVIAL[target]
        code = image.read(target, 6)
        if code[0] == 0xB8 and code[5] == 0xC3:
            sizes[target] = struct.unpack("<I", code[1:5])[0]
            return "&WeaponReturn_%08x" % target
        guards.add(target)
        return "&WeaponGuard_%08x" % target

    def is_patched(address, count):
        return any(target in RUNTIME for target in table(address, count))

    def slots(variable, address, count, reference, names, cast):
        lines = []
        for slot, target in enumerate(table(address, count)):
            if target in RUNTIME:
                declare(RUNTIME[target][0])
                runtime.append((variable, slot, RUNTIME[target][1], target))
                lines.append(["NULL", "0x%02x: 0x%08x, stored at start-up" % (slot * 4, target)])
                continue
            expression = entry(target, slot, reference, names)
            lines.append(["%s(%s)" % (cast, expression), "0x%02x: 0x%08x" % (slot * 4, target)])
        text = []
        for index, (expression, comment) in enumerate(lines):
            prefix = "\t{" if index == 0 else "\t "
            suffix = "}" if index == len(lines) - 1 else ","
            text.append("%s%s%s // %s" % (prefix, expression, suffix, comment))
        return text

    for entry_class in CLASSES:
        name, object_table, lifecycle_table = entry_class[:3]
        type_name, object_slots = object_type(entry_class)
        ident = identifier(name)
        object_variable = "g_weapon%sObjectDispatch" % ident
        constant = "" if is_patched(object_table, object_slots) else "const "
        lines = ["// Class %s." % name]
        lines.append("// GLOBAL: LEGORACERS2 0x%08x" % object_table)
        lines.append("%s%s %s = {" % (constant, type_name, object_variable))
        lines.extend(slots(object_variable, object_table, object_slots, foyer_object, FOYER_OBJECT_NAMES, "WEAPON_SLOT"))
        lines.append("};")
        lifecycle_variable = "g_weapon%sLifecycleDispatch" % ident
        lines.append("// GLOBAL: LEGORACERS2 0x%08x" % lifecycle_table)
        lines.append("const PhysicalLifecycleDispatch %s = {" % lifecycle_variable)
        lines.extend(
            slots(lifecycle_variable, lifecycle_table, LIFECYCLE_SLOTS, foyer_lifecycle, FOYER_LIFECYCLE_NAMES, "LIFECYCLE_SLOT")
        )
        lines.append("};")
        blocks.append("\n".join(lines))

    out = []
    out.append("// Generated by tools/fork/gen_weapon_tables.py from the retail dispatch tables.")
    out.append("// Do not edit by hand: add recovered functions to RECOVERED in that script")
    out.append("// and regenerate.")
    out.append("//")
    out.append("// Each weapon class's two dispatch tables, as the constant data retail has:")
    out.append("// an object table (the twenty GameObject slots, the object size at +0x50")
    out.append("// and five weapon slots) and a physical-state table (twenty slots). Slots")
    out.append("// the weapon does not replace are the foyer model object's")
    out.append("// (foyermodelrender.cpp). Each comment gives the slot offset and the")
    out.append("// retail function.")
    out.append('#include "game/weapons/weapontables.h"')
    out.append("")
    out.append('#include "frontend/preview/cardisplay.h"')
    out.append('#include "game/objects/gameobjectdispatch.h"')
    out.append('#include "game/objects/gamemanager.h"')
    out.append('#include "scene/objects/foyermodelrender.h"')
    out.append("")
    if guards:
        out.append("__declspec(noreturn) void ReportUnfinishedFunction(LegoU32 p_originalAddress);")
    for declaration in declarations:
        out.append(declaration)
    out.append("")
    if guards:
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
    out.append("#define WEAPON_SLOT(p_function) ((void*) (p_function))")
    out.append("#define LIFECYCLE_SLOT(p_function) ((void(__cdecl*)())(p_function))")
    out.append("")
    out.append("\n\n".join(blocks))
    out.append("")
    out.append("#undef WEAPON_SLOT")
    out.append("#undef LIFECYCLE_SLOT")
    if runtime:
        out.append("")
        out.append("// The slots whose function another file exports only through a pointer.")
        out.append("struct WeaponDispatchStartup {")
        out.append("\tWeaponDispatchStartup()")
        out.append("\t{")
        for variable, slot, expression, target in runtime:
            out.append("\t\t%s.m_slots[0x%02x / 4] = %s; // 0x%08x" % (variable, slot * 4, expression, target))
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
    header.append("// The corkscrew's disk sensor is not a weapon: its object table has only")
    header.append("// the twenty GameObject slots.")
    header.append("struct WeaponSensorObjectDispatch {")
    header.append("\tvoid* m_slots[20];")
    header.append("};")
    header.append("DECOMP_SIZE_ASSERT(WeaponSensorObjectDispatch, 0x50);")
    header.append("")
    for entry_class in CLASSES:
        name, object_table = entry_class[0], entry_class[1]
        type_name, object_slots = object_type(entry_class)
        ident = identifier(name)
        constant = "" if is_patched(object_table, object_slots) else "const "
        header.append("extern %s%s g_weapon%sObjectDispatch;" % (constant, type_name, ident))
        header.append("extern const PhysicalLifecycleDispatch g_weapon%sLifecycleDispatch;" % ident)
    header.append("")
    header.append("#endif // LR2_WEAPONTABLES_H")
    header.append("")
    header_path = os.path.join(_common.ROOT, "LEGO Racers 2", "include", "game", "weapons", "weapontables.h")
    with open(header_path, "w", newline="\n") as f:
        f.write("\n".join(header))
    print("%d guards, %d size functions, %d slots stored at start-up" % (len(guards), len(sizes), len(runtime)))


if __name__ == "__main__":
    main()
