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
