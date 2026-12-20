#!/usr/bin/env python3
"""
Read-only comprehensive verification suite for Pre-Session 3 (SPEC.md §9.2 & PLAN.md).
Verifies manifests, ChromaKey report, exact counts, exclusions (no SearchBGM / Voice_Story / CG / 2D hands),
UE 4.27.2 imported & cooked assets, real OggS headers inside cooked USoundWave packages,
real .pak size budgets (<=430 MB total media, <=375 MB SubUV), and all 9 UE 4.27.2 D3D11 previews.
"""
import json
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
DATA_DIR = REPO / "assets_src" / "data"
CONTENT_DIR = REPO / "FSD-Template" / "Content" / "DGR_Mod"
COOKED_DIR = REPO / "FSD-Template" / "Saved" / "Cooked" / "WindowsNoEditor" / "FSD" / "Content" / "DGR_Mod"
LOGS_DIR = REPO / "FSD-Template" / "Saved" / "Logs"
PREV_DIR = REPO / "assets_src" / "previews" / "session3"
DIST_DIR = REPO / "dist"


def main():
    failures = []

    def check(cond, msg):
        if not cond:
            failures.append(msg)
            print("FAIL:", msg)
        else:
            print("OK:  ", msg)

    # 1. SubUV manifest & ChromaKey report
    subuv = json.loads((DATA_DIR / "subuv_manifest.json").read_text(encoding="utf-8"))
    s = subuv["summary"]
    check(s["fam_mp4_clips"] == 54, f"fam_mp4_clips={s['fam_mp4_clips']} (expected 54)")
    check(s["fam_mp4_frames"] == 1366, f"fam_mp4_frames={s['fam_mp4_frames']} (expected 1366)")
    check(s["fam_pf_clips"] == 7, f"fam_pf_clips={s['fam_pf_clips']} (expected 7)")
    check(s["fam_pf_frames"] == 152, f"fam_pf_frames={s['fam_pf_frames']} (expected 152)")
    check(s["vfx_pf_clips"] == 28, f"vfx_pf_clips={s['vfx_pf_clips']} (expected 28)")
    check(s["total_atlas_pages"] == 92, f"total_atlas_pages={s['total_atlas_pages']} (expected 92)")
    check(s["max_green_fringe_pct"] < 0.05, f"max_green_fringe_pct={s['max_green_fringe_pct']}% (<0.05%)")

    max_dim = max(max(p["width"], p["height"]) for e in subuv["entries"] for p in e["pages"])
    check(max_dim <= 4096, f"max_atlas_dim={max_dim}px (<=4096px, peak VRAM <=16 MB)")

    puke6 = [e for e in subuv["entries"] if e["clip_id"] == "T_FAM_PUKE_A_06"]
    check(len(puke6) == 1 and puke6[0]["total_frames"] == 83 and len(puke6[0]["pages"]) == 2,
          f"T_FAM_PUKE_A_06 frames={puke6[0]['total_frames'] if puke6 else 0}, pages={len(puke6[0]['pages']) if puke6 else 0}")

    # 2. Sprites manifest (no CG/comics/2D hands)
    sprites = json.loads((DATA_DIR / "sprites_manifest.json").read_text(encoding="utf-8"))
    check(sprites["count"] == 102, f"sprites_count={sprites['count']} (expected 102)")
    sprite_names = {e["asset_name"] for e in sprites["entries"]}
    for req_sprite in (
        "T_FAM_STAND1_I_TYPEA",
        "T_FAM_STAND2_I_TYPEA",
        "T_CARD_I_99_Background",
        "Skillcard_Cardback",
        "T_BOTTLE_Aura",
    ):
        check(req_sprite in sprite_names, f"required sprite in manifest: {req_sprite}")
    bad_sprites = [e["file"] for e in sprites["entries"] if any(x in e["file"].lower() for x in ("comic", "ending", "player/media", "event_"))]
    check(len(bad_sprites) == 0, f"no story CG/comics/2D hands in sprites (bad={len(bad_sprites)})")

    # 3. Audio manifest (exact counts + exclusions)
    audio = json.loads((DATA_DIR / "audio_manifest.json").read_text(encoding="utf-8"))
    asum = audio["summary"]
    check(asum["BGM"] == 15, f"audio BGM={asum['BGM']} (expected 15)")
    check(asum["Voice_Gameplay"] == 505, f"audio Voice_Gameplay={asum['Voice_Gameplay']} (expected 505)")
    check(asum["SE"] == 145, f"audio SE={asum['SE']} (expected 145)")
    check(asum["ME"] == 6, f"audio ME={asum['ME']} (expected 6)")
    check(asum["total"] == 671, f"audio total={asum['total']} (expected 671)")
    excluded_bgm = {"bgm070", "bgm080", "bgm090", "bgm100", "bgm140"}
    found_excl_bgm = [e["asset_name"] for e in audio["entries"] if any(x in e["asset_name"].lower() for x in excluded_bgm)]
    found_story_v = [e["asset_name"] for e in audio["entries"] if e["category"] == "Voice_Gameplay" and ("_EVE_" in e["asset_name"] or "_PAST_" in e["asset_name"])]
    check(len(found_excl_bgm) == 0, f"no SearchBGM included (found={len(found_excl_bgm)})")
    check(len(found_story_v) == 0, f"no Voice_Story EVE/PAST included (found={len(found_story_v)})")

    # 4. DataTables manifest & 15 languages
    tables = json.loads((DATA_DIR / "tables_manifest.json").read_text(encoding="utf-8"))
    expected_rows = {
        "DT_DGR_FamAnims": 69, "DT_DGR_FamAnimChooser": 127, "DT_DGR_FamMouthTable": 11, "DT_DGR_Flipbooks": 28,
        "DT_DGR_Drinks": 12, "DT_DGR_SkillCards": 18, "DT_DGR_FamTricks": 19, "DT_DGR_Souls": 54,
        "DT_DGR_PlayerLevelStatus": 20, "DT_DGR_GameLevels": 5, "DT_DGR_DeckTemplates": 4, "DT_DGR_MainGameRule": 1,
    }
    check(len(tables) == 24, f"total DataTables={len(tables)} (expected 24: 12 gameplay/media + 12 loc)")
    for k, exp in expected_rows.items():
        act = tables.get(k, {}).get("row_count", -1)
        check(act == exp, f"{k} rows={act} (expected {exp})")

    # Semantic content assertions for GameLevels, SkillCards, FamTricks, FamAnimChooser
    gl_rows = {r["Name"]: r for r in json.loads((DATA_DIR / "tables" / "DT_DGR_GameLevels.json").read_text(encoding="utf-8"))}
    exp_combo = {"DA_GameLevel_01": 0.0, "DA_GameLevel_02": 0.4, "DA_GameLevel_03": 0.7, "DA_GameLevel_04": 1.0, "DA_GameLevel_05": 1.0}
    for lname, ec in exp_combo.items():
        check(abs(gl_rows[lname]["ComboChance"] - ec) < 1e-6, f"{lname} ComboChance={gl_rows[lname]['ComboChance']} (expected {ec})")

    sc_rows = {r["Name"]: r for r in json.loads((DATA_DIR / "tables" / "DT_DGR_SkillCards.json").read_text(encoding="utf-8"))}
    forced = sorted(k for k, v in sc_rows.items() if v["bForceMoveToSelectGlass"])
    check(forced == ["DA_SkillItemV2_0002", "DA_SkillItemV2_0005", "DA_SkillItemV2_0006", "DA_SkillItemV2_0009"],
          f"Forced SkillCards={forced}")

    ft_rows = {r["Name"]: r for r in json.loads((DATA_DIR / "tables" / "DT_DGR_FamTricks.json").read_text(encoding="utf-8"))}
    disabled_ft = sorted(k for k, v in ft_rows.items() if not v["bIsEnabled"])
    check(disabled_ft == ["DA_FamSkillItem_0005", "DA_FamSkillItem_0010", "DA_FamSkillItem_0016"],
          f"Disabled FamTricks={disabled_ft}")
    check(ft_rows["DA_FamSkillItem_0001"]["ChangeCost"] == 100 and ft_rows["DA_FamSkillItem_0014"]["ChangeCost"] == 300,
          f"FamTricks ChangeCost 0001={ft_rows['DA_FamSkillItem_0001']['ChangeCost']}, 0014={ft_rows['DA_FamSkillItem_0014']['ChangeCost']}")

    ch_rows = json.loads((DATA_DIR / "tables" / "DT_DGR_FamAnimChooser.json").read_text(encoding="utf-8"))
    idle0 = next(r for r in ch_rows if r["TableName"] == "Idle" and r["RowIndex"] == 0)
    idle0_conds = json.loads(idle0["ConditionsJSON"])
    idle0_bindings = [c.get("binding") for c in idle0_conds]
    check(idle0_bindings == ["GameplayTag", "AlcoholCurrent", "CurrentGameLevel", "bIsMultipleOfTenRound", "CurrentPhase"],
          f"FamAnimChooser Idle[0] bindings={idle0_bindings}")

    # Regression assertions: FamAnims bLooping (one-shot MP4s must be False, looping Idle/Standby True)
    fa_rows = {r["Name"]: r for r in json.loads((DATA_DIR / "tables" / "DT_DGR_FamAnims.json").read_text(encoding="utf-8"))}
    for oneshot in ("DA_FamAnim_Puke_02", "DA_FamAnim_Puke_05", "DA_FamAnim_Cheer_A_00", "DA_FamAnim_Drink_Strong_A_00", "DA_FamAnim_Bow_A_01", "DA_FamAnim_Shuffle_A_00", "DA_FamAnim_Suggest_A_00"):
        check(fa_rows[oneshot]["bLooping"] is False, f"{oneshot} bLooping={fa_rows[oneshot]['bLooping']} (expected False)")
    for looping in ("DA_FamAnim_Idle_A_00", "DA_FamAnim_STANDBY_A_TYPEA_01", "DA_FamAnim_Win_01", "DA_FamAnim_Idle_C_02"):
        check(fa_rows[looping]["bLooping"] is True, f"{looping} bLooping={fa_rows[looping]['bLooping']} (expected True)")
    loop_mp4_cnt = sum(1 for r in fa_rows.values() if r["SourceType"] == "MP4" and r["bLooping"])
    check(loop_mp4_cnt == 36, f"Looping MP4 FamAnims count={loop_mp4_cnt} (expected 36)")

    # Regression assertions: FamMouthTable uses TexturePosition/TextureSize (with padding) and shifted FrameOffsetY
    mt_rows = {r["ClipName"]: r for r in json.loads((DATA_DIR / "tables" / "DT_DGR_FamMouthTable.json").read_text(encoding="utf-8"))}
    m0 = mt_rows["STANDBY_A_TYPEA_01"]
    check(abs(m0["SmallPosU"] - 1864.0 / 3840.0) < 1e-6 and abs(m0["SmallSizeU"] - 116.0 / 3840.0) < 1e-6,
          f"STANDBY_A_TYPEA_01 SmallTexUV posU={m0['SmallPosU']:.6f} sizeU={m0['SmallSizeU']:.6f}")
    check(m0["SmallFrameOffsetY_CSV"].startswith("846,846,"),
          f"STANDBY_A_TYPEA_01 SmallFrameOffsetY starts with TexturePosition.Y=846")
    m03 = mt_rows["STANDBY_A_TYPEA_03"]
    check("A1_V1" in m03["SmallExtraTextures_CSV"] and "A1_V2" in m03["SmallExtraTextures_CSV"],
          f"STANDBY_A_TYPEA_03 SmallExtraTextures_CSV has V1 & V2")
    check("A2_V1" in m03["LargeExtraTextures_CSV"] and "A2_V2" in m03["LargeExtraTextures_CSV"],
          f"STANDBY_A_TYPEA_03 LargeExtraTextures_CSV has V1 & V2")
    check(len(m03["SmallFrameVariants_CSV"].split(",")) == 48 and len(m03["LargeFrameVariants_CSV"].split(",")) == 48,
          f"STANDBY_A_TYPEA_03 Small/Large FrameVariants len=48")

    # Regression assertions: Drinks special flags & AdditionalSpecialSkill
    dr_rows = {r["Name"]: r for r in json.loads((DATA_DIR / "tables" / "DT_DGR_Drinks.json").read_text(encoding="utf-8"))}
    special_dr = sorted(k for k, v in dr_rows.items() if v["bIsSpecial"])
    transform_only = sorted(k for k, v in dr_rows.items() if v["bDrawOnlyByTransform"])
    check(len(special_dr) == 8 and "DA_Drink_0050" in special_dr and "DA_Drink_0120" in special_dr, f"Special Drinks count={len(special_dr)}")
    check(transform_only == ["DA_Drink_0030", "DA_Drink_0040", "DA_Drink_0120"], f"DrawOnlyByTransform Drinks={transform_only}")
    check(dr_rows["DA_Drink_0120"]["bAlcoholFollowsBartender"] is True, "DA_Drink_0120 bAlcoholFollowsBartender=True")
    check(dr_rows["DA_Drink_0050"]["AdditionalSpecialSkill"] == "DA_SkillItemV2_0008",
          f"DA_Drink_0050 AdditionalSpecialSkill={dr_rows['DA_Drink_0050']['AdditionalSpecialSkill']}")

    loc_tables = [k for k, v in tables.items() if v["is_localization"]]
    check(len(loc_tables) == 12, f"localization tables={len(loc_tables)} (expected 12)")
    for lt in loc_tables:
        rows = json.loads((DATA_DIR / "tables" / f"{lt}.json").read_text(encoding="utf-8"))
        lang_cols = [c for c in rows[0].keys() if c != "Name"]
        check(len(lang_cols) == 15, f"{lt} languages={len(lang_cols)} (expected 15)")

    # 5. UE 4.27.2 imported & cooked assets + real OggS header in cooked SoundWaves
    subuv_uassets = list((CONTENT_DIR / "Media" / "SubUV").rglob("*.uasset"))
    sprite_uassets = list((CONTENT_DIR / "Media" / "Sprites").rglob("*.uasset"))
    audio_uassets = list((CONTENT_DIR / "Audio").rglob("*.uasset"))
    dt_uassets = list((CONTENT_DIR / "Data" / "Tables").rglob("*.uasset"))
    struct_uassets = list((CONTENT_DIR / "Data" / "Structs").rglob("*.uasset"))
    check(len(subuv_uassets) == 92, f"UE4 SubUV .uasset={len(subuv_uassets)} (expected 92)")
    check(len(sprite_uassets) == 102, f"UE4 Sprites .uasset={len(sprite_uassets)} (expected 102)")
    for rel_sp in (
        "Media/Sprites/FamStand/T_FAM_STAND1_I_TYPEA.uasset",
        "Media/Sprites/FamStand/T_FAM_STAND2_I_TYPEA.uasset",
        "Media/Sprites/Icons/Cards/T_CARD_I_99_Background.uasset",
        "Media/Sprites/Icons/Cards/Skillcard_Cardback.uasset",
        "Media/Sprites/Icons/Drinks/T_BOTTLE_Aura.uasset",
    ):
        check((CONTENT_DIR / rel_sp).exists(), f"UE4 raw sprite exists: {rel_sp}")
        check((COOKED_DIR / rel_sp).exists(), f"UE4 cooked sprite exists: {rel_sp}")
    check(len(audio_uassets) == 671, f"UE4 Audio .uasset={len(audio_uassets)} (expected 671)")
    check(len(dt_uassets) == 24, f"UE4 DataTables .uasset={len(dt_uassets)} (expected 24)")
    check(len(struct_uassets) == 13, f"UE4 UserDefinedStructs .uasset={len(struct_uassets)} (expected 13)")

    for rel_sw in [
        "Audio/BGM/SW_DGR_bgm020_1.uexp",
        "Audio/Voice/SW_DGR_BAR_F_NEXTBATTLE_PHASE000_000.uexp",
        "Audio/SE/SW_DGR_CheckButton.uexp",
        "Audio/ME/SW_DGR_me001.uexp",
    ]:
        p = COOKED_DIR / rel_sw
        raw = p.read_bytes() if p.exists() else b""
        check(b"OggS" in raw, f"Cooked {rel_sw} contains real OggS Vorbis stream (size={len(raw)} B)")

    # 6. Pak budgets & repak integrity
    total_pak = DIST_DIR / "DGR_Session3_Media_P.pak"
    subuv_pak = DIST_DIR / "DGR_Session3_SubUV_Only.pak"
    total_mb = total_pak.stat().st_size / (1024 * 1024) if total_pak.exists() else 9999.0
    subuv_mb = subuv_pak.stat().st_size / (1024 * 1024) if subuv_pak.exists() else 9999.0
    check(10.0 < total_mb <= 430.0, f"TotalMediaPak={total_mb:.2f} MB (limit <= 430 MB)")
    check(5.0 < subuv_mb <= 375.0, f"SubUVOnlyPak={subuv_mb:.2f} MB (limit <= 375 MB)")
    repak_out = subprocess.check_output([str(REPO / "tools" / "repak" / "repak.exe"), "list", str(total_pak)], text=True)
    pak_files = [l for l in repak_out.splitlines() if l.strip()]
    check(len(pak_files) >= 1800, f"repak list DGR_Session3_Media_P.pak entries={len(pak_files)} (>=1800)")

    # 7. UE 4.27.2 logs & D3D11 previews
    imp_log = (LOGS_DIR / "dgr_session3_import.log").read_text(encoding="utf-8", errors="ignore")
    cook_log = (LOGS_DIR / "dgr_session3_cook.log").read_text(encoding="utf-8", errors="ignore")
    prev_log = (LOGS_DIR / "dgr_session3_ue4_previews.log").read_text(encoding="utf-8", errors="ignore")
    check("Sprites=102" in imp_log and "Errors=0" in imp_log, "dgr_session3_import.log reports Sprites=102 and Errors=0")
    check("Success - 0 error(s)" in cook_log, "dgr_session3_cook.log reports Success - 0 error(s)")
    check("DGR_S3_VERIFICATION_DONE: previews=9/9 audio=5/5 tables=15/15" in prev_log,
          "dgr_session3_ue4_previews.log reports 9/9 previews, 5/5 audio, 15/15 tables")

    prev_pngs = sorted(PREV_DIR.glob("*_ue4.png"))
    check(len(prev_pngs) == 9, f"D3D11 preview PNGs={len(prev_pngs)} (expected 9)")
    for pp in prev_pngs:
        check(pp.stat().st_size > 20000, f"Preview {pp.name} size={pp.stat().st_size} B (>20 KB)")

    if failures:
        print(f"\nVERIFY_SESSION3_FAILED ({len(failures)} failures)")
        sys.exit(1)
    print("\nVERIFY_SESSION3_ALL_CHECKS_PASS")


if __name__ == "__main__":
    main()
