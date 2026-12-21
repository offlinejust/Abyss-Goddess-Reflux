#!/usr/bin/env python3
"""
Deterministic static integrity checker for DRG x Drunken Goddess Reflux (PLAN.md §1.4).
Invoked automatically by scripts/build_dgr_pak.ps1 on every build with --stage N (N in 1..5).
Fails with exit code 1 on any violation within the scope of stage N.
"""
import argparse
import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
EDITOR_DIR = REPO_ROOT / "scripts" / "editor"
SCRIPTS_DIR = REPO_ROOT / "scripts"

LEGACY_FILES = [
    "DGRBuildSession4Commandlet.h",
    "DGRBuildSession4Commandlet.cpp",
    "DGRBuildSession5Commandlet.h",
    "DGRBuildSession5Commandlet.cpp",
    "DGRBuildSession6Commandlet.h",
    "DGRBuildSession6Commandlet.cpp",
    "DGRBuildSession7Commandlet.h",
    "DGRBuildSession7Commandlet.cpp",
    "DGRBuildPassedOutManager.h",
    "DGRBuildSession7Systems.h",
]

STAGE1_TABLES = [
    "DT_DGR_FamAnims",
    "DT_DGR_FamMouthTable",
    "DT_DGR_Loc_Bar_Femme",
    "DT_DGR_FamAnimChooser",
]

STAGE2_TABLES = [
    "DT_DGR_Drinks",
    "DT_DGR_DeckTemplates",
    "DT_DGR_PlayerLevelStatus",
    "DT_DGR_SkillCards",
    "DT_DGR_FamTricks",
    "DT_DGR_GameLevels",
    "DT_DGR_MainGameRule",
    "DT_DGR_Flipbooks",
]

STAGE2_COMBAT_RPCS = [
    "Server_PlayBoard",
    "Server_ProceedToSelectGlass",
    "Server_UseTrickCard",
    "Server_SelectGlass",
    "Server_RerollBoard",
    "Server_StandUp",
    "Server_AcceptSuggestedRule",
    "Server_RerollSuggestedRule",
    "Server_StopCoinFlip",
]

STAGE3_LOC_TABLES = [
    "DT_DGR_Loc_Battle",
    "DT_DGR_Loc_Drink",
    "DT_DGR_Loc_Trick",
    "DT_DGR_Loc_FamRule",
    "DT_DGR_Loc_UI",
    "DT_DGR_Loc_System",
    "DT_DGR_Loc_Help",
]

STAGE4_TABLES = [
    "DT_DGR_Souls",
    "DT_DGR_Loc_Bar_Souls",
    "DT_DGR_Loc_SoulsSkill",
    "DT_DGR_Loc_Item",
    "DT_DGR_Loc_BarTalk",
]


def read_editor_sources() -> dict[Path, str]:
    sources: dict[Path, str] = {}
    for ext in ("*.h", "*.cpp"):
        for p in sorted(EDITOR_DIR.glob(ext)):
            sources[p] = p.read_text(encoding="utf-8", errors="ignore")
    return sources


def check_all_stages(sources: dict[Path, str], stage: int, errors: list[str]) -> None:
    # 1. Legacy session commandlets / post-patchers must not exist
    for fname in LEGACY_FILES:
        if (EDITOR_DIR / fname).exists():
            errors.append(f"[ALL] Legacy post-patch file still exists: scripts/editor/{fname}")

    if not (EDITOR_DIR / "DGRBuildModCommandlet.cpp").exists():
        errors.append("[ALL] Missing unified commandlet: scripts/editor/DGRBuildModCommandlet.cpp")

    # 2. Forbid NodePosX/Y node searches, soft FindFunctionGraph, direct FindEventGraph, and dead (void)*DT casts
    node_pos_re = re.compile(r"\bNodePos[XY]\s*(?:==|!=|<=|>=|<|>)")
    find_fg_re = re.compile(r"\bFindFunctionGraph\b")
    find_eg_re = re.compile(r"\bFBlueprintEditorUtils::FindEventGraph\b")
    dead_dt_re = re.compile(r"\(void\)\s*[A-Za-z0-9_]*DT\b")
    req_fg_re = re.compile(r"\bRequire(?:Empty)?FunctionGraph\s*\(")

    for path, text in sources.items():
        rel = path.relative_to(REPO_ROOT).as_posix()
        lines = text.splitlines()
        for idx, line in enumerate(lines, 1):
            stripped = line.strip()
            if stripped.startswith("//"):
                continue
            if node_pos_re.search(line):
                errors.append(f"[ALL] Forbidden pixel-coordinate node search at {rel}:{idx}: {stripped}")
            if find_fg_re.search(line):
                errors.append(f"[ALL] Forbidden FindFunctionGraph (use RequireFunctionGraph/RequireEmptyFunctionGraph) at {rel}:{idx}: {stripped}")
            if find_eg_re.search(line) and path.name != "DGRBlueprintBuilder.h":
                errors.append(f"[ALL] Forbidden direct FindEventGraph (use DGRBP::RequireEventGraph) at {rel}:{idx}: {stripped}")
            if dead_dt_re.search(line):
                errors.append(f"[ALL] Dead DataTable load cast to (void) at {rel}:{idx}: {stripped}")
            if req_fg_re.search(line) and path.name != "DGRBlueprintBuilder.h":
                # Verify fail-fast return on the same or next 2 non-empty lines
                window = "\n".join(lines[idx - 1 : min(len(lines), idx + 3)])
                if "return " not in window:
                    errors.append(f"[ALL] RequireFunctionGraph without immediate fail-fast return at {rel}:{idx}")

    # 3. Forbid Synthetic Bypass in E2E script for current stage (scripts/verify_stageN_*_drg.ps1)
    e2e_scripts = sorted(SCRIPTS_DIR.glob(f"verify_stage{stage}_*_drg.ps1"))
    synthetic_patterns = [
        (re.compile(r"ByKey\s*:\s*Add\s*\("), "manual ByKey:Add() state injection"),
        (re.compile(r"Server_HandleStartOrContinueRequest\s*\("), "direct Server_HandleStartOrContinueRequest() call bypassing UI/RPC"),
        (re.compile(r"Server_HandleCashOutRequest\s*\("), "direct Server_HandleCashOutRequest() call bypassing UI/RPC"),
        (re.compile(r"Server_HandleActivateIronWill\s*\("), "direct Server_HandleActivateIronWill() call bypassing RPC"),
        (re.compile(r"Server_HandleSurrender\s*\("), "direct Server_HandleSurrender() call bypassing RPC"),
        (re.compile(r"Server_HandleStopGame\s*\("), "direct Server_HandleStopGame() call bypassing RPC"),
    ]
    for e2e_path in e2e_scripts:
        rel = e2e_path.relative_to(REPO_ROOT).as_posix()
        for idx, line in enumerate(e2e_path.read_text(encoding="utf-8", errors="ignore").splitlines(), 1):
            stripped = line.strip()
            if stripped.startswith("#") or stripped.startswith("--"):
                continue
            for pat, desc in synthetic_patterns:
                if pat.search(line):
                    errors.append(f"[ALL] Synthetic Bypass ({desc}) in {rel}:{idx}: {stripped}")


def find_loaded_datatables(sources: dict[Path, str]) -> set[str]:
    loaded: set[str] = set()
    dt_load_re = re.compile(
        r"(?:LoadObject|RequireAsset)\s*<\s*UDataTable\s*>[^;]*?(DT_DGR_[A-Za-z0-9_]+)",
        re.DOTALL,
    )
    for text in sources.values():
        for m in dt_load_re.finditer(text):
            loaded.add(m.group(1))
    return loaded


def check_stage1(sources: dict[Path, str], loaded_dts: set[str], errors: list[str]) -> None:
    for dt in STAGE1_TABLES:
        if dt not in loaded_dts:
            errors.append(f"[STAGE 1] Required DataTable not loaded via LoadObject/RequireAsset<UDataTable>: {dt}")

    bridge_text = sources.get(EDITOR_DIR / "DGRBuildPlayerBridge.h", "")
    barmenu_text = sources.get(EDITOR_DIR / "DGRBuildBarMenuPanel.h", "")
    for rpc in ("Server_RequestStartOrContinueGame", "Server_RequestCashOut"):
        if f'TEXT("{rpc}")' not in bridge_text:
            errors.append(f"[STAGE 1] BarMenuPanel RPC not declared on BP_DGR_PlayerBridge: {rpc}")
        if f'TEXT("{rpc}")' not in barmenu_text:
            errors.append(f"[STAGE 1] BarMenuPanel RPC not invoked from W_DGR_BarMenuPanel: {rpc}")


def check_stage2(sources: dict[Path, str], loaded_dts: set[str], errors: list[str]) -> None:
    for dt in STAGE2_TABLES:
        if dt not in loaded_dts:
            errors.append(f"[STAGE 2] Required combat DataTable not loaded: {dt}")

    bridge_text = sources.get(EDITOR_DIR / "DGRBuildPlayerBridge.h", "")
    for rpc in STAGE2_COMBAT_RPCS:
        if f'TEXT("{rpc}")' not in bridge_text:
            errors.append(f"[STAGE 2] Combat RPC missing on BP_DGR_PlayerBridge: {rpc}")

    # Every *ByKey TMap that is read (Map_Find / Map_Keys) must have at least one runtime writer (Map_Add)
    raw_text = "\n".join(sources.values())
    all_text = re.sub(r"/\*.*?\*/", "", raw_text, flags=re.DOTALL)
    all_text = re.sub(r"//[^\n]*", "", all_text)
    bykey_vars = set(re.findall(r'AddVariable\([^,]+,\s*TEXT\("([A-Za-z0-9_]*ByKey)"\)', all_text))
    for var in sorted(bykey_vars):
        has_read = False
        has_write = False
        # Track every C++ variable holding AddVarGet(..., TEXT("<var>")) and check connected Map_* calls within its scope block
        for m in re.finditer(rf'AddVarGet\([^,]+,\s*TEXT\("{re.escape(var)}"\)', all_text):
            # Look ahead up to 1200 chars (multiple C++ statements separated by ';') within the same function block
            window = all_text[m.start() : m.start() + 1200]
            # Limit to before the next AddFunctionGraph to avoid crossing into an unrelated function
            next_fn = window.find("AddFunctionGraph(")
            if next_fn != -1:
                window = window[:next_fn]
            # Check if this map variable's pin is actually passed into TargetMap of a Map_Find/Map_Keys/Map_Add call
            if re.search(rf'FindPin\(TEXT\("{re.escape(var)}"\)\)[^;\n]*?TargetMap', window):
                # Inspect the Map_* calls in this window that wire TargetMap
                for cm in re.finditer(r'UK2Node_CallFunction\*\s+(\w+)\s*=\s*DGRBP::AddCall\([^;]+TEXT\("(Map_(?:Find|Keys|Add))"\)', window):
                    call_ptr, op = cm.group(1), cm.group(2)
                    if re.search(rf'FindPin\(TEXT\("{re.escape(var)}"\)\)\s*,\s*{re.escape(call_ptr)}->FindPin\(TEXT\("TargetMap"\)\)', window):
                        if op in ("Map_Find", "Map_Keys"):
                            has_read = True
                        elif op == "Map_Add":
                            has_write = True
        # Also recognize DGRPlayerProgressSSOT::WireMapAdd / WireMapFind inline wrappers
        if re.search(rf'WireMapFind\([^,]+,\s*TEXT\("{re.escape(var)}"\)', all_text):
            has_read = True
        if re.search(rf'WireMapAdd\([^,]+,\s*TEXT\("{re.escape(var)}"\)', all_text):
            has_write = True
        if has_read and not has_write:
            errors.append(f"[STAGE 2] Read-only *ByKey TMap without runtime Map_Add writer: {var}")


def check_stage3(sources: dict[Path, str], loaded_dts: set[str], errors: list[str]) -> None:
    for dt in STAGE3_LOC_TABLES:
        if dt not in loaded_dts:
            errors.append(f"[STAGE 3] Required combat localization DataTable not loaded: {dt}")

    bridge_path = EDITOR_DIR / "DGRBuildPlayerBridge.h"
    bridge_text = sources.get(bridge_path, "")
    declared_rpcs = set(re.findall(r'(?:AddCustomEvent\([^,]+,\s*|AddBridgeRpc\(\s*)TEXT\("(Server_[A-Za-z0-9_]+)"\)', bridge_text))
    other_text = "\n".join(txt for p, txt in sources.items() if p != bridge_path)
    for rpc in sorted(declared_rpcs):
        if rpc == "Server_RegisterClientId":
            continue  # called internally by PlayerBridge::TryInitLocalClient
        if f'TEXT("{rpc}")' not in other_text:
            errors.append(f"[STAGE 3] Declared Server RPC on BP_DGR_PlayerBridge has no UI/gameplay caller: {rpc}")


def check_stage4(sources: dict[Path, str], loaded_dts: set[str], errors: list[str]) -> None:
    for dt in STAGE4_TABLES:
        if dt not in loaded_dts:
            errors.append(f"[STAGE 4] Required intermission/soul DataTable not loaded: {dt}")
    if len(loaded_dts) < 24:
        errors.append(f"[STAGE 4] Expected all 24 DT_DGR_* DataTables loaded, found {len(loaded_dts)}")


def main() -> int:
    parser = argparse.ArgumentParser(description="DRG-DGR-Mod static integrity checker")
    parser.add_argument("--stage", type=int, required=True, choices=[1, 2, 3, 4, 5],
                        help="Target implementation stage profile (1..5)")
    args = parser.parse_args()

    sources = read_editor_sources()
    loaded_dts = find_loaded_datatables(sources)
    errors: list[str] = []

    check_all_stages(sources, args.stage, errors)
    if args.stage >= 1:
        check_stage1(sources, loaded_dts, errors)
    if args.stage >= 2:
        check_stage2(sources, loaded_dts, errors)
    if args.stage >= 3:
        check_stage3(sources, loaded_dts, errors)
    if args.stage >= 4:
        check_stage4(sources, loaded_dts, errors)

    if errors:
        print(f"CHECK_DGR_INTEGRITY_FAIL (stage={args.stage}, errors={len(errors)}):", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1

    print(f"CHECK_DGR_INTEGRITY_PASS (stage={args.stage}, editor_files={len(sources)}, loaded_dt={len(loaded_dts)})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
