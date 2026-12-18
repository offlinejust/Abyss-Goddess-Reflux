#!/usr/bin/env python3
"""
Read-only round-trip verifier for generated Lloyd data-only override assets.
Re-parses every generated .uasset/.uexp via UAssetGUI tojson in a temporary directory
and verifies every patched field + repak packaging viability.
"""

import argparse
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from build_lloyd_overrides import (
    LLOYD_TALK_CUES,
    PARTICLE_POUR,
    SHOUT_ORDERING_LLOYD_INDICES,
    SHOUT_TIPPING,
    run_cmd,
)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description="Verify data-only Lloyd overrides via UAssetGUI round-trip.")
    parser.add_argument(
        "--overrides-dir",
        default=str(repo_root / "dist" / "overrides_lloyd"),
        help="Directory containing FSD/Content/... override files",
    )
    args = parser.parse_args()

    uassetgui_exe = repo_root / "tools" / "UAssetGUI" / "UAssetGUI.exe"
    repak_exe = repo_root / "tools" / "repak" / "repak.exe"
    overrides_dir = Path(args.overrides_dir)

    if not overrides_dir.is_dir():
        raise FileNotFoundError(f"Overrides directory not found: {overrides_dir}")

    all_assets = (
        [SHOUT_TIPPING]
        + list(SHOUT_ORDERING_LLOYD_INDICES.keys())
        + LLOYD_TALK_CUES
        + [PARTICLE_POUR]
    )

    errors: list[str] = []
    verified_disabled = 0
    verified_enabled = 0

    with tempfile.TemporaryDirectory(prefix="dgr_verify_lloyd_") as tmp_str:
        tmp_dir = Path(tmp_str)
        for idx, rel_uasset in enumerate(all_assets):
            uasset_path = overrides_dir / Path(rel_uasset)
            uexp_path = uasset_path.with_suffix(".uexp")
            if not uasset_path.is_file() or not uexp_path.is_file():
                errors.append(f"Missing pair for {rel_uasset}")
                continue

            json_path = tmp_dir / f"{idx:02d}_{uasset_path.stem}.json"
            run_cmd(
                [str(uassetgui_exe), "tojson", str(uasset_path), str(json_path), "VER_UE4_27"],
                f"verify tojson {rel_uasset}",
            )
            with open(json_path, "r", encoding="utf-8") as f:
                data = json.load(f)

            if rel_uasset == SHOUT_TIPPING:
                entries = next(
                    (p["Value"] for p in data["Exports"][0]["Data"] if p.get("Name") == "Entries"),
                    None,
                )
                if entries != []:
                    errors.append(f"{rel_uasset}: expected empty Entries, got len={len(entries) if isinstance(entries, list) else entries}")

            elif rel_uasset in SHOUT_ORDERING_LLOYD_INDICES:
                expected_disabled = set(SHOUT_ORDERING_LLOYD_INDICES[rel_uasset])
                entries = next(
                    (p["Value"] for p in data["Exports"][0]["Data"] if p.get("Name") == "Entries"),
                    None,
                )
                if not isinstance(entries, list) or len(entries) == 0:
                    errors.append(f"{rel_uasset}: invalid or empty Entries")
                    continue
                for i, entry in enumerate(entries):
                    fields = {f.get("Name"): f for f in entry.get("Value", [])}
                    enabled_val = fields.get("Enabled", {}).get("Value", True)
                    text_str = str(fields.get("Text", {}).get("CultureInvariantString") or "")
                    if i in expected_disabled:
                        if enabled_val is not False:
                            errors.append(f"{rel_uasset}[{i}]: expected Enabled=False, got {enabled_val}")
                        else:
                            verified_disabled += 1
                    else:
                        if enabled_val is not True:
                            errors.append(f"{rel_uasset}[{i}]: expected Enabled=True, got {enabled_val}")
                        elif "lloyd" in text_str.lower():
                            errors.append(f"{rel_uasset}[{i}]: enabled entry still mentions Lloyd: {text_str!r}")
                        else:
                            verified_enabled += 1

            elif rel_uasset in LLOYD_TALK_CUES:
                cue_exp = next(
                    (e for e in data["Exports"] if e.get("ObjectName", "").endswith("_Cue")),
                    data["Exports"][0],
                )
                vm = next(
                    (p.get("Value") for p in cue_exp.get("Data", []) if p.get("Name") == "VolumeMultiplier"),
                    None,
                )
                if vm is None or abs(float(vm)) > 1e-6:
                    errors.append(f"{rel_uasset}: expected VolumeMultiplier=0.0, got {vm}")

            elif rel_uasset == PARTICLE_POUR:
                pour_exp = next(
                    (e for e in data["Exports"] if e.get("ObjectName") == "P_Bartender_Pour"),
                    None,
                )
                if pour_exp is None:
                    errors.append(f"{rel_uasset}: P_Bartender_Pour export not found")
                    continue
                emitters = next(
                    (p.get("Value") for p in pour_exp.get("Data", []) if p.get("Name") == "Emitters"),
                    None,
                )
                if emitters != []:
                    errors.append(f"{rel_uasset}: expected Emitters=[], got {emitters}")

        # Verify repak pack into temporary .pak succeeds and contains all 50 files
        if not errors:
            tmp_pak = tmp_dir / "test_lloyd_overrides_P.pak"
            run_cmd(
                [str(repak_exe), "pack", "--version", "V11", "--mount-point", "../../../", str(overrides_dir), str(tmp_pak)],
                "repak test pack",
            )
            proc = subprocess.run(
                [str(repak_exe), "list", str(tmp_pak)],
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
            )
            if proc.returncode != 0:
                errors.append(f"repak list failed: {proc.stderr}")
            else:
                listed = {line.strip() for line in proc.stdout.splitlines() if line.strip()}
                expected_files = set()
                for rel_uasset in all_assets:
                    expected_files.add(rel_uasset)
                    expected_files.add(rel_uasset[:-len(".uasset")] + ".uexp")
                missing = expected_files - listed
                extra = listed - expected_files
                if missing:
                    errors.append(f"Missing in test pak: {sorted(missing)[:5]}")
                if extra:
                    errors.append(f"Unexpected files in test pak: {sorted(extra)[:5]}")

    if errors:
        for err in errors:
            print(f"VERIFY_ERROR: {err}", file=sys.stderr)
        return 1

    print(
        f"LLOYD_OVERRIDES_VERIFY_PASS: verified_assets={len(all_assets)} "
        f"ordering_disabled={verified_disabled} ordering_preserved_enabled={verified_enabled} "
        f"cues_muted={len(LLOYD_TALK_CUES)} tipping_cleared=1 pour_cleared=1 pak_files=50"
    )
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print(f"LLOYD_OVERRIDES_VERIFY_FAIL: {exc}", file=sys.stderr)
        sys.exit(1)
