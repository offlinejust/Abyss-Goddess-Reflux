#!/usr/bin/env python3
"""
Deterministic static integrity checker for DRG x Drunken Goddess Reflux (PLAN.md §1.4).
Invoked automatically by scripts/build_dgr_pak.ps1 on every build with --stage N (N in 1..5).
Fails with exit code 1 on any violation within the scope of stage N.
"""
import argparse
import re
import subprocess
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
EDITOR_DIR = REPO_ROOT / "scripts" / "editor"
SCRIPTS_DIR = REPO_ROOT / "scripts"
REPAK_EXE = REPO_ROOT / "tools" / "repak" / "repak.exe"
MAX_PAK_SIZE_MB = 460.0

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
    "DGRBuildSession5Stubs.h",
    "DGRBuildSession7Stubs.h",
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

STAGE2_LOC_TABLES = [
    "DT_DGR_Loc_Battle",
    "DT_DGR_Loc_Drink",
    "DT_DGR_Loc_Trick",
    "DT_DGR_Loc_FamRule",
    "DT_DGR_Loc_UI",
    "DT_DGR_Loc_System",
    "DT_DGR_Loc_Help",
]

STAGE3_TABLES = [
    "DT_DGR_Souls",
    "DT_DGR_Loc_Bar_Souls",
    "DT_DGR_Loc_SoulsSkill",
    "DT_DGR_Loc_Item",
    "DT_DGR_Loc_BarTalk",
]


def read_editor_sources() -> dict[Path, str]:
    sources: dict[Path, str] = {}
    for ext in ("*.h", "*.cpp"):
        for p in sorted(EDITOR_DIR.rglob(ext)):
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
    manual_k2_re = re.compile(r"\bDGRBP::(?:AddCall|AddSelfCall|AddArrayCall|AddBranch|AddSequence|AddCast|AddSpawnActor|AddVarGet|AddVarSet|AddEventNode|AddCustomEvent|AddPrint|AddFunctionGraph|AddGetDataTableRow|AddBreakStruct|Connect|Exec|RequireConnect|RequireExec|SpawnNode)\s*\(")

    find_eg_whitelist = {"DGRBlueprintBuilder.h", "K2Emitter.cpp"}
    k2_dir = EDITOR_DIR / "k2"
    infra_dir = k2_dir / "infra"
    layer01_core_files = {"K2Builder.h", "K2Builder.cpp", "K2Emitter.h", "K2Emitter.cpp", "K2ControlFlow.cpp", "K2CommonOps.h"}
    legacy_line_caps = {
        "DGRVerifyCombatCommandlet.cpp": 3500,
        "DGRImportSession2Commandlet.cpp": 1100,
    }
    facade_line_caps = {
        "DGRBlueprintBuilder.h": 260,
    }
    layer_leak_include_re = re.compile(r'^\s*#\s*include\s*"(?:[^"]*/)?(?:DGRK2|DGRVerify)[^"]*\.h"')
    fn_macro_re = re.compile(r"^\s*#\s*define\s+[A-Za-z_][A-Za-z0-9_]*\s*\(")
    raw_mat_expr_re = re.compile(r"\bNewObject\s*<\s*UMaterialExpression")
    ssot_economy_write_re = re.compile(
        r'\b(?:ExtSet|Set)\s*\([^;]*TEXT\("(HellCoins|RepLiverXP|RepAlcPenalty|RepSoulsCount|RepPendingSoulsCount|RepAlcoholMax)"\)'
    )

    for path, text in sources.items():
        rel = path.relative_to(REPO_ROOT).as_posix()
        lines = text.splitlines()
        in_k2 = k2_dir in path.parents
        in_infra = infra_dir in path.parents
        is_layer01 = in_infra or (in_k2 and path.name in layer01_core_files)
        is_test_file = path.name.startswith(("DGRVerify", "K2Test", "DGRTest"))

        if path.name in facade_line_caps:
            cap = facade_line_caps[path.name]
            if len(lines) > cap:
                errors.append(f"[ALL] Facade size violation: {rel} has {len(lines)} lines (limit <= {cap})")
        else:
            cap = legacy_line_caps.get(path.name, 800)
            if len(lines) > cap:
                errors.append(f"[ALL] Anti-monolith violation: {rel} has {len(lines)} lines (limit <= {cap})")

        for idx, line in enumerate(lines, 1):
            stripped = line.strip()
            if stripped.startswith("//"):
                continue
            if is_layer01 and layer_leak_include_re.search(line):
                errors.append(f"[ALL] Layer boundary violation (Layer 0/1 includes Layer 2/tests) at {rel}:{idx}: {stripped}")
            if in_k2 and fn_macro_re.search(line):
                errors.append(f"[ALL] Forbidden function-like #define macro in k2/ at {rel}:{idx}: {stripped}")
            if in_k2 and not in_infra and raw_mat_expr_re.search(line):
                errors.append(f"[ALL] Direct UMaterialExpression construction in k2/ outside k2/infra/ (use FMaterialGraphBuilder) at {rel}:{idx}: {stripped}")
            if in_k2 and not is_test_file and not path.name.startswith("DGRK2PlayerProgress"):
                m_econ = ssot_economy_write_re.search(line)
                if m_econ:
                    errors.append(
                        f"[ALL] Economy SSOT violation (only DGRK2PlayerProgress*.cpp may write {m_econ.group(1)} on PlayerBridge) at {rel}:{idx}: {stripped}"
                    )
            if node_pos_re.search(line):
                errors.append(f"[ALL] Forbidden pixel-coordinate node search at {rel}:{idx}: {stripped}")
            if find_fg_re.search(line):
                errors.append(f"[ALL] Forbidden FindFunctionGraph (use RequireFunctionGraph/RequireEmptyFunctionGraph) at {rel}:{idx}: {stripped}")
            if find_eg_re.search(line) and path.name not in find_eg_whitelist:
                errors.append(f"[ALL] Forbidden direct FindEventGraph (use DGRBP::RequireEventGraph / FK2Emitter::RequireEventGraph) at {rel}:{idx}: {stripped}")
            if dead_dt_re.search(line):
                errors.append(f"[ALL] Dead DataTable load cast to (void) at {rel}:{idx}: {stripped}")
            if manual_k2_re.search(line):
                errors.append(f"[ALL] Forbidden manual K2 wiring (use FK2Builder) at {rel}:{idx}: {stripped}")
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


def _collect_matching_sources(sources: dict[Path, str], prefixes: tuple[str, ...]) -> tuple[set[Path], str]:
    matched_paths: set[Path] = set()
    parts: list[str] = []
    for p, txt in sources.items():
        if any(p.name.startswith(pref) for pref in prefixes):
            matched_paths.add(p)
            parts.append(txt)
    return matched_paths, "\n".join(parts)


def check_stage1(sources: dict[Path, str], loaded_dts: set[str], errors: list[str]) -> None:
    for dt in STAGE1_TABLES:
        if dt not in loaded_dts:
            errors.append(f"[STAGE 1] Required DataTable not loaded via LoadObject/RequireAsset<UDataTable>: {dt}")

    _, bridge_text = _collect_matching_sources(sources, ("DGRBuildPlayerBridge", "DGRK2PlayerBridge"))
    _, barmenu_text = _collect_matching_sources(sources, ("DGRBuildBarMenuPanel", "DGRK2BarMenuPanel"))
    for rpc in ("Server_RequestStartOrContinueGame", "Server_RequestCashOut"):
        if f'TEXT("{rpc}")' not in bridge_text:
            errors.append(f"[STAGE 1] BarMenuPanel RPC not declared on BP_DGR_PlayerBridge: {rpc}")
        if f'TEXT("{rpc}")' not in barmenu_text:
            errors.append(f"[STAGE 1] BarMenuPanel RPC not invoked from W_DGR_BarMenuPanel: {rpc}")


def check_stage2(sources: dict[Path, str], loaded_dts: set[str], errors: list[str]) -> None:
    for dt in STAGE2_TABLES:
        if dt not in loaded_dts:
            errors.append(f"[STAGE 2] Required combat DataTable not loaded: {dt}")
    for dt in STAGE2_LOC_TABLES:
        if dt not in loaded_dts:
            errors.append(f"[STAGE 2] Required combat localization DataTable not loaded: {dt}")

    bridge_paths, bridge_text = _collect_matching_sources(sources, ("DGRBuildPlayerBridge", "DGRK2PlayerBridge"))
    for rpc in STAGE2_COMBAT_RPCS:
        if f'TEXT("{rpc}")' not in bridge_text:
            errors.append(f"[STAGE 2] Combat RPC missing on BP_DGR_PlayerBridge: {rpc}")

    # Every declared Server_* RPC on BP_DGR_PlayerBridge must have a real UI/gameplay caller
    declared_rpcs = set(
        re.findall(
            r'(?:AddCustomEvent\([^,]+,\s*|BeginCustomEvent\(\s*|AddBridgeRpc\(\s*|AddServerRpc\(\s*)TEXT\("(Server_[A-Za-z0-9_]+)"\)',
            bridge_text,
        )
    )
    other_text = "\n".join(txt for p, txt in sources.items() if p not in bridge_paths)
    for rpc in sorted(declared_rpcs):
        if rpc in ("Server_RegisterClientId", "Server_ConfirmEntryPaid"):
            if (
                not re.search(rf'(?:AddSelfCall\([^,]+,\s*|SelfCall\(\s*)TEXT\("{re.escape(rpc)}"\)', bridge_text)
                and f'TEXT("{rpc}")' not in other_text
            ):
                errors.append(f"[STAGE 2] Internal Bridge RPC has no caller: {rpc}")
            continue
        if f'TEXT("{rpc}")' not in other_text:
            errors.append(f"[STAGE 2] Declared Server RPC on BP_DGR_PlayerBridge has no UI/gameplay caller: {rpc}")

    # Every *ByKey TMap that is read (Map_Find / Map_Keys / MapTryGet / MapKeys) must have at least one runtime writer (Map_Add / MapAdd)
    raw_text = "\n".join(sources.values())
    all_text = re.sub(r"/\*.*?\*/", "", raw_text, flags=re.DOTALL)
    all_text = re.sub(r"//[^\n]*", "", all_text)
    bykey_vars = set(
        re.findall(r'(?:AddVariable\([^,]+,\s*|AddVar\([^,]+,\s*|AddMapVar\([^,]+,\s*)TEXT\("([A-Za-z0-9_]*ByKey)"\)', all_text)
    )
    for var in sorted(bykey_vars):
        has_read = False
        has_write = False
        for m in re.finditer(rf'AddVarGet\([^,]+,\s*TEXT\("{re.escape(var)}"\)', all_text):
            window = all_text[m.start() : m.start() + 1200]
            next_fn = window.find("AddFunctionGraph(")
            if next_fn != -1:
                window = window[:next_fn]
            if re.search(rf'FindPin\(TEXT\("{re.escape(var)}"\)\)[^;\n]*?TargetMap', window):
                for cm in re.finditer(r'UK2Node_CallFunction\*\s+(\w+)\s*=\s*DGRBP::AddCall\([^;]+TEXT\("(Map_(?:Find|Keys|Add))"\)', window):
                    call_ptr, op = cm.group(1), cm.group(2)
                    if re.search(rf'FindPin\(TEXT\("{re.escape(var)}"\)\)\s*,\s*{re.escape(call_ptr)}->FindPin\(TEXT\("TargetMap"\)\)', window):
                        if op in ("Map_Find", "Map_Keys"):
                            has_read = True
                        elif op == "Map_Add":
                            has_write = True
        if re.search(rf'WireMapFind\([^,]+,\s*TEXT\("{re.escape(var)}"\)', all_text):
            has_read = True
        if re.search(rf'WireMapAdd\([^,]+,\s*TEXT\("{re.escape(var)}"\)', all_text):
            has_write = True
        if re.search(rf'(?:MapTryGet|MapKeys|MapGet(?:Int|Bool|Str)?)\s*\([^;]*?TEXT\("{re.escape(var)}"\)', all_text):
            has_read = True
        if re.search(rf'MapAdd\s*\([^;]*?TEXT\("{re.escape(var)}"\)', all_text):
            has_write = True
        if has_read and not has_write:
            errors.append(f"[STAGE 2] Read-only *ByKey TMap without runtime Map_Add writer: {var}")


def check_stage3(sources: dict[Path, str], loaded_dts: set[str], errors: list[str]) -> None:
    for dt in STAGE3_TABLES:
        if dt not in loaded_dts:
            errors.append(f"[STAGE 3] Required intermission/soul DataTable not loaded: {dt}")
    if len(loaded_dts) < 24:
        errors.append(f"[STAGE 3] Expected all 24 DT_DGR_* DataTables loaded, found {len(loaded_dts)}")


def check_stage4(sources: dict[Path, str], loaded_dts: set[str], errors: list[str]) -> None:
    if len(loaded_dts) < 24:
        errors.append(f"[STAGE 4] Expected all 24 DT_DGR_* DataTables loaded, found {len(loaded_dts)}")


def check_pak_contents(pak_path: Path, stage: int, errors: list[str]) -> None:
    if not pak_path.exists():
        errors.append(f"[PAK] File not found: {pak_path}")
        return
    if not REPAK_EXE.exists():
        errors.append(f"[PAK] repak.exe not found: {REPAK_EXE}")
        return

    size_mb = pak_path.stat().st_size / (1024.0 * 1024.0)
    if size_mb > MAX_PAK_SIZE_MB:
        errors.append(f"[PAK] Size {size_mb:.2f} MB exceeds budget <= {MAX_PAK_SIZE_MB:.0f} MB")

    list_res = subprocess.run([str(REPAK_EXE), "list", str(pak_path)], capture_output=True, text=True)
    if list_res.returncode != 0:
        errors.append(f"[PAK] repak list failed: {list_res.stderr.strip()}")
        return
    entries = {ln.strip().replace("\\", "/") for ln in list_res.stdout.splitlines() if ln.strip()}

    # Core required entries
    for req in (
        "FSD/Content/DGR_Mod/InitSpacerig.uasset",
        "FSD/Content/DGR_Mod/InitSpacerig.uexp",
        "FSD/AssetRegistry.bin",
        "FSD/Content/GameElements/Bar/BP_IntoxicationComponent.uasset",
        "FSD/Content/Character/States/BP_PassedOut.uasset",
    ):
        if req not in entries:
            errors.append(f"[PAK] Missing required entry: {req}")

    # Verify InitSpacerig_C inside packed AssetRegistry.bin
    if "FSD/AssetRegistry.bin" in entries:
        get_res = subprocess.run([str(REPAK_EXE), "get", str(pak_path), "FSD/AssetRegistry.bin"], capture_output=True)
        if get_res.returncode != 0 or b"InitSpacerig_C" not in get_res.stdout:
            errors.append("[PAK] FSD/AssetRegistry.bin does not contain InitSpacerig_C registration")

    # Forbid leaked vanilla editor stubs or transient K2Tests assets
    for stub in ("BP_DrinksBox", "BP_SpaceRig_Bartender", "UI_Bar_OrderMenu", "UI_Bar_OrderMenu_Preview", "ITM_TopBar_Resources", "BP_JukeBox", "BP_PlayerController_SpaceRig", "HUD_Subtitles", "UI_Subtitle", "HUD_SpaceRig"):
        leaked = [e for e in entries if e.endswith(f"/{stub}.uasset") and "DGR_Mod" not in e]
        if leaked:
            errors.append(f"[PAK] Leaked vanilla stub in pak: {leaked[0]}")
    leaked_k2_tests = [e for e in entries if e.startswith("FSD/Content/DGR_Mod/K2Tests/")]
    if leaked_k2_tests:
        errors.append(f"[PAK] Leaked transient K2Tests asset in pak: {leaked_k2_tests[0]}")

    # Check Lloyd data-only overrides count (>= 25 files under Content/Character/Shouts or Content/Audio/...)
    override_count = sum(
        1 for e in entries
        if e.endswith(".uasset")
        and not e.startswith("FSD/Content/DGR_Mod/")
        and e not in (
            "FSD/Content/GameElements/Bar/BP_IntoxicationComponent.uasset",
            "FSD/Content/Character/States/BP_PassedOut.uasset",
        )
    )
    if override_count < 25:
        errors.append(f"[PAK] Expected >= 25 Lloyd data-only override assets, found {override_count}")

    if stage >= 2:
        for req in (
            "FSD/Content/DGR_Mod/UI/W_DGR_PlayerHUD.uasset",
            "FSD/Content/DGR_Mod/Core/BPFL_DGR_Localization.uasset",
            "FSD/Content/DGR_Mod/Media/Sprites/FamStand/T_FAM_STAND1_I_TYPEA.uasset",
            "FSD/Content/DGR_Mod/Media/Sprites/FamStand/T_FAM_STAND2_I_TYPEA.uasset",
        ):
            if req not in entries:
                errors.append(f"[PAK STAGE 2] Missing required asset: {req}")
        for prefix in (
            "FSD/Content/DGR_Mod/Media/Sprites/Icons/",
            "FSD/Content/DGR_Mod/Media/SubUV/FamPF/",
            "FSD/Content/DGR_Mod/Media/SubUV/VfxPF/",
            "FSD/Content/DGR_Mod/Audio/ME/",
            "FSD/Content/DGR_Mod/Audio/SE/",
            "FSD/Content/DGR_Mod/Audio/Voice/",
        ):
            if not any(e.startswith(prefix) and e.endswith(".uasset") for e in entries):
                errors.append(f"[PAK STAGE 2] Missing media directory contents (rebuild with -IncludeMedia): {prefix}")

    if stage >= 3:
        if not any(e.startswith("FSD/Content/DGR_Mod/Media/Sprites/Rabbit/") and e.endswith(".uasset") for e in entries):
            errors.append("[PAK STAGE 3] Missing Rabbit sprites under Media/Sprites/Rabbit/")

    if stage >= 4:
        dt_in_pak = sum(1 for e in entries if e.startswith("FSD/Content/DGR_Mod/Data/Tables/DT_DGR_") and e.endswith(".uasset"))
        if dt_in_pak < 24:
            errors.append(f"[PAK STAGE 4] Expected 24 DT_DGR_* tables in pak, found {dt_in_pak}")
        fam_mp4 = sum(1 for e in entries if e.startswith("FSD/Content/DGR_Mod/Media/SubUV/FamMP4/") and e.endswith(".uasset"))
        if fam_mp4 < 54:
            errors.append(f"[PAK STAGE 4] Expected >= 54 FamMP4 SubUV atlases in pak, found {fam_mp4}")


def main() -> int:
    parser = argparse.ArgumentParser(description="DRG-DGR-Mod static and post-pack integrity checker")
    parser.add_argument("--stage", type=int, required=True, choices=[1, 2, 3, 4],
                        help="Target implementation stage profile (1..4)")
    parser.add_argument("--pak", type=str, default="",
                        help="Optional path to packaged .pak for post-pack validation")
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
    if args.pak:
        check_pak_contents(Path(args.pak), args.stage, errors)

    if errors:
        print(f"CHECK_DGR_INTEGRITY_FAIL (stage={args.stage}, errors={len(errors)}):", file=sys.stderr)
        for err in errors:
            print(f"  - {err}", file=sys.stderr)
        return 1

    print(f"CHECK_DGR_INTEGRITY_PASS (stage={args.stage}, editor_files={len(sources)}, loaded_dt={len(loaded_dts)})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
