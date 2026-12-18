#!/usr/bin/env python3
"""
Builds data-only overrides for vanilla Lloyd assets directly from FSD-WindowsNoEditor.pak
using repak + UAssetGUI (UE 4.27).

Overrides produced (25 assets = 50 files .uasset/.uexp):
  - 1 Shout_TippingLloyd.uasset: Entries = []
  - 13 Shout_Ordering*.uasset: Enabled = False strictly on the 19 entries mentioning "Lloyd"
  - 10 LloydTalk/*_Cue.uasset: VolumeMultiplier = 0.0
  - 1 P_Bartender_Pour.uasset: Emitters = []
"""

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

DEFAULT_DRG_PAK = r"C:\Program Files (x86)\Steam\steamapps\common\Deep Rock Galactic\FSD\Content\Paks\FSD-WindowsNoEditor.pak"

SHOUT_TIPPING = "FSD/Content/Character/Shouts/NewJan2021/Shout_TippingLloyd.uasset"

SHOUT_ORDERING_LLOYD_INDICES = {
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingArkenstout.uasset": [1],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingBackbreakerStout.uasset": [3],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingBlacklockLager.uasset": [3],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingBlackreachBlonde.uasset": [3],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingBronzeheadBitter.uasset": [2],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingBurningLove.uasset": [1, 3],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingCanaryDew.uasset": [2, 4],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingGenericBeer.uasset": [1, 3],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingMaltRockbearer.uasset": [4],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingMinersLament.uasset": [1, 2, 3],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingPotsOGold.uasset": [2],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingToothgrinder.uasset": [4],
    "FSD/Content/Character/Shouts/SpaceRig/Bar/Shout_OrderingTunnelRat.uasset": [1, 4],
}

LLOYD_TALK_CUES = [
    "FSD/Content/Audio/SFX/LloydTalk/LloydHereYouGo_Cue.uasset",
    "FSD/Content/Audio/SFX/LloydTalk/LloydIdle02A_1_Cue.uasset",
    "FSD/Content/Audio/SFX/LloydTalk/LloydIdle03A_1_Cue.uasset",
    "FSD/Content/Audio/SFX/LloydTalk/LloydIdle03A_2_Cue.uasset",
    "FSD/Content/Audio/SFX/LloydTalk/LloydIdle03A_3_Cue.uasset",
    "FSD/Content/Audio/SFX/LloydTalk/LloydIdle03A_4_Cue.uasset",
    "FSD/Content/Audio/SFX/LloydTalk/LloydIdle03A_5_Cue.uasset",
    "FSD/Content/Audio/SFX/LloydTalk/LloydNoMore_Cue.uasset",
    "FSD/Content/Audio/SFX/LloydTalk/LloydPourA_1_Cue.uasset",
    "FSD/Content/Audio/SFX/LloydTalk/LloydWhatWillItBe_Cue.uasset",
]

PARTICLE_POUR = "FSD/Content/LevelElements/Spacerig/Bar/Bartender/P_Bartender_Pour.uasset"


def run_cmd(args: list[str], desc: str) -> None:
    proc = subprocess.run(
        args,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"{desc} failed (exit={proc.returncode}):\nSTDOUT: {proc.stdout}\nSTDERR: {proc.stderr}"
        )


def ensure_name_map(asset_json: dict, name: str) -> None:
    name_map = asset_json.get("NameMap")
    if isinstance(name_map, list) and name not in name_map:
        name_map.append(name)


def patch_tipping_shout(asset_json: dict) -> int:
    export0 = asset_json["Exports"][0]
    for prop in export0.get("Data", []):
        if prop.get("Name") == "Entries":
            entries = prop.get("Value", [])
            old_len = len(entries)
            if old_len > 0 and isinstance(entries[0], dict):
                dummy = dict(entries[0])
                dummy["Value"] = []
                prop["DummyStruct"] = dummy
            prop["Value"] = []
            return old_len
    raise RuntimeError("Shout_TippingLloyd: 'Entries' property not found")


def patch_ordering_shout(asset_json: dict, disable_indices: list[int], rel_path: str) -> tuple[int, int]:
    export0 = asset_json["Exports"][0]
    entries_prop = None
    for prop in export0.get("Data", []):
        if prop.get("Name") == "Entries":
            entries_prop = prop
            break
    if entries_prop is None:
        raise RuntimeError(f"{rel_path}: 'Entries' property not found")

    entries = entries_prop.get("Value", [])
    total = len(entries)
    disabled_count = 0

    for idx in disable_indices:
        if idx < 0 or idx >= total:
            raise RuntimeError(f"{rel_path}: index {idx} out of range (total={total})")

    for idx, entry in enumerate(entries):
        fields = entry.get("Value", [])
        text_prop = next((f for f in fields if f.get("Name") == "Text"), None)
        text_str = ""
        if text_prop is not None:
            text_str = str(text_prop.get("CultureInvariantString") or "")

        enabled_prop = next((f for f in fields if f.get("Name") == "Enabled"), None)
        if idx in disable_indices:
            if "lloyd" not in text_str.lower():
                raise RuntimeError(
                    f"{rel_path}[{idx}]: expected 'Lloyd' in CultureInvariantString, got {text_str!r}"
                )
            if enabled_prop is not None:
                enabled_prop["Value"] = False
            else:
                ensure_name_map(asset_json, "Enabled")
                ensure_name_map(asset_json, "BoolProperty")
                fields.insert(
                    0,
                    {
                        "$type": "UAssetAPI.PropertyTypes.Objects.BoolPropertyData, UAssetAPI",
                        "Name": "Enabled",
                        "ArrayIndex": 0,
                        "PropertyGuid": None,
                        "IsZero": False,
                        "PropertyTagFlags": "None",
                        "PropertyTypeName": None,
                        "PropertyTagExtensions": "NoExtension",
                        "Value": False,
                    },
                )
            disabled_count += 1
        else:
            if "lloyd" in text_str.lower():
                raise RuntimeError(
                    f"{rel_path}[{idx}]: unexpected 'Lloyd' in non-disabled entry: {text_str!r}"
                )

    return total, disabled_count


def patch_sound_cue(asset_json: dict, rel_path: str) -> float:
    cue_export = None
    for exp in asset_json.get("Exports", []):
        if exp.get("ObjectName", "").endswith("_Cue"):
            cue_export = exp
            break
    if cue_export is None:
        cue_export = asset_json["Exports"][0]

    data = cue_export.get("Data", [])
    for prop in data:
        if prop.get("Name") == "VolumeMultiplier":
            old_val = float(prop.get("Value", 1.0))
            prop["Value"] = 0.0
            return old_val

    ensure_name_map(asset_json, "VolumeMultiplier")
    ensure_name_map(asset_json, "FloatProperty")
    data.append(
        {
            "$type": "UAssetAPI.PropertyTypes.Objects.FloatPropertyData, UAssetAPI",
            "Name": "VolumeMultiplier",
            "ArrayIndex": 0,
            "PropertyGuid": None,
            "IsZero": False,
            "PropertyTagFlags": "None",
            "PropertyTypeName": None,
            "PropertyTagExtensions": "NoExtension",
            "Value": 0.0,
        }
    )
    return 1.0


def patch_particle_pour(asset_json: dict) -> int:
    for exp in asset_json.get("Exports", []):
        if exp.get("ObjectName") == "P_Bartender_Pour":
            for prop in exp.get("Data", []):
                if prop.get("Name") == "Emitters":
                    old_len = len(prop.get("Value", []))
                    prop["Value"] = []
                    return old_len
    raise RuntimeError("P_Bartender_Pour: 'Emitters' property not found")


def main() -> int:
    repo_root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description="Build data-only overrides for vanilla Lloyd assets.")
    parser.add_argument("--base-pak", default=DEFAULT_DRG_PAK, help="Path to FSD-WindowsNoEditor.pak")
    parser.add_argument(
        "--out-dir",
        default=str(repo_root / "dist" / "overrides_lloyd"),
        help="Output root directory (will contain FSD/Content/...)",
    )
    args = parser.parse_args()

    repak_exe = repo_root / "tools" / "repak" / "repak.exe"
    uassetgui_exe = repo_root / "tools" / "UAssetGUI" / "UAssetGUI.exe"
    base_pak = Path(args.base_pak)
    out_dir = Path(args.out_dir)

    if not repak_exe.is_file():
        raise FileNotFoundError(f"repak.exe not found at {repak_exe}")
    if not uassetgui_exe.is_file():
        raise FileNotFoundError(f"UAssetGUI.exe not found at {uassetgui_exe}")
    if not base_pak.is_file():
        raise FileNotFoundError(f"Base DRG pak not found at {base_pak}")

    all_assets = (
        [SHOUT_TIPPING]
        + list(SHOUT_ORDERING_LLOYD_INDICES.keys())
        + LLOYD_TALK_CUES
        + [PARTICLE_POUR]
    )

    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory(prefix="dgr_lloyd_overrides_") as tmp_str:
        tmp_dir = Path(tmp_str)
        raw_dir = tmp_dir / "raw"
        json_dir = tmp_dir / "json"
        raw_dir.mkdir()
        json_dir.mkdir()

        # 1. Unpack all 25 vanilla assets (.uasset + .uexp)
        for rel_uasset in all_assets:
            glob_pat = rel_uasset[:-len(".uasset")] + ".*"
            run_cmd(
                [str(repak_exe), "unpack", "-i", glob_pat, "-o", str(raw_dir), str(base_pak)],
                f"repak unpack {glob_pat}",
            )

        # 2. Convert to JSON, patch, and convert back to .uasset/.uexp
        stats = {"tipping_cleared": 0, "ordering_disabled": 0, "cues_muted": 0, "pour_emitters_cleared": 0}
        for idx, rel_uasset in enumerate(all_assets):
            src_uasset = raw_dir / Path(rel_uasset)
            if not src_uasset.is_file():
                raise FileNotFoundError(f"Unpacked asset missing: {src_uasset}")

            json_path = json_dir / f"{idx:02d}_{src_uasset.stem}.json"
            run_cmd(
                [str(uassetgui_exe), "tojson", str(src_uasset), str(json_path), "VER_UE4_27"],
                f"UAssetGUI tojson {rel_uasset}",
            )

            with open(json_path, "r", encoding="utf-8") as f:
                asset_json = json.load(f)

            if rel_uasset == SHOUT_TIPPING:
                stats["tipping_cleared"] = patch_tipping_shout(asset_json)
            elif rel_uasset in SHOUT_ORDERING_LLOYD_INDICES:
                _, disabled = patch_ordering_shout(
                    asset_json, SHOUT_ORDERING_LLOYD_INDICES[rel_uasset], rel_uasset
                )
                stats["ordering_disabled"] += disabled
            elif rel_uasset in LLOYD_TALK_CUES:
                patch_sound_cue(asset_json, rel_uasset)
                stats["cues_muted"] += 1
            elif rel_uasset == PARTICLE_POUR:
                stats["pour_emitters_cleared"] = patch_particle_pour(asset_json)
            else:
                raise RuntimeError(f"Unhandled asset: {rel_uasset}")

            patched_json_path = json_dir / f"{idx:02d}_{src_uasset.stem}_patched.json"
            with open(patched_json_path, "w", encoding="utf-8") as f:
                json.dump(asset_json, f, ensure_ascii=False)

            dst_uasset = out_dir / Path(rel_uasset)
            dst_uasset.parent.mkdir(parents=True, exist_ok=True)
            run_cmd(
                [str(uassetgui_exe), "fromjson", str(patched_json_path), str(dst_uasset)],
                f"UAssetGUI fromjson {rel_uasset}",
            )
            dst_uexp = dst_uasset.with_suffix(".uexp")
            if not dst_uasset.is_file() or not dst_uexp.is_file():
                raise RuntimeError(f"Expected output files missing for {rel_uasset}")

    print(
        f"LLOYD_OVERRIDES_BUILD_PASS: assets={len(all_assets)} "
        f"tipping_cleared={stats['tipping_cleared']} "
        f"ordering_disabled={stats['ordering_disabled']} "
        f"cues_muted={stats['cues_muted']} "
        f"pour_emitters_cleared={stats['pour_emitters_cleared']} "
        f"out={out_dir}"
    )
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print(f"LLOYD_OVERRIDES_BUILD_FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
