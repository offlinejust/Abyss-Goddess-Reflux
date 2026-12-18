"""
UE 4.27.2 Python script (executed via UE4Editor-Cmd.exe -RenderOffscreen -ExecCmds="py ...")
Renders real D3D11 UE 4.27.2 previews of Pre-Session 3 media assets:
  - SubUV Fam Standby + real-time Mouth Overlay (from DT_DGR_FamMouthTable)
  - Longest 2-page SubUV clip T_FAM_PUKE_A_06 (Page 0 frame & Page 1 frame)
  - 2-layer composite PaperFlipbook PF_FAM_PUKE_A_01
  - Combat VFX/Ghost/Banner/RabbitSmoke SubUV flipbooks
  - Rabbit 2D billboard sprite
Also verifies DataTable loading and SoundWave OGG properties inside UE 4.27.2.
"""
import json
import os
import traceback
import unreal

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT_DIR = os.path.join(REPO_ROOT, "assets_src", "previews", "session3")
os.makedirs(OUT_DIR, exist_ok=True)


def make_transient_mic(base_mat, label, tex_path, cols, rows, frame_idx, mouth_cfg=None):
    tex = unreal.load_asset(tex_path)
    if not tex:
        unreal.log_error("DGR_S3_MISSING_TEX: " + tex_path)
        return None
    mic = unreal.new_object(unreal.MaterialInstanceConstant)
    unreal.MaterialEditingLibrary.set_material_instance_parent(mic, base_mat)
    unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mic, "SubUVTex", tex)
    unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "Cols", float(cols))
    unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "Rows", float(rows))
    unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "FrameIndex", float(frame_idx))
    unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "Brightness", 0.92)
    if mouth_cfg:
        mtex = unreal.load_asset(mouth_cfg["tex"])
        if not mtex:
            unreal.log_error("DGR_S3_MISSING_MOUTH_TEX: " + mouth_cfg["tex"])
            return None
        unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mic, "MouthTex", mtex)
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "MouthEnable", 1.0)
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "MouthPosU", float(mouth_cfg["pos_u"]))
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "MouthPosV", float(mouth_cfg["pos_v"]))
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "MouthSizeU", float(mouth_cfg["size_u"]))
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "MouthSizeV", float(mouth_cfg["size_v"]))
    else:
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mic, "MouthEnable", 0.0)
    unreal.MaterialEditingLibrary.update_material_instance(mic)
    return mic


def run():
    base_mat = unreal.load_asset("/Game/DGR_Mod/Media/Materials/M_DGR_FemmeBillboard_SubUV")
    if not base_mat:
        unreal.log_error("DGR_S3_MISSING_BASE_MAT")
        return

    with open(os.path.join(REPO_ROOT, "assets_src", "data", "subuv_manifest.json"), "r", encoding="utf-8") as f:
        subuv = {e["clip_id"]: e for e in json.load(f)["entries"]}
    with open(os.path.join(REPO_ROOT, "assets_src", "data", "tables", "DT_DGR_FamMouthTable.json"), "r", encoding="utf-8") as f:
        mouth_rows = {r["ClipName"]: r for r in json.load(f)}

    ok = 0
    total = 0

    def render_mi(label, tex_path, cols, rows, frame_idx, mouth_cfg=None):
        nonlocal ok, total
        total += 1
        mic = make_transient_mic(base_mat, label, tex_path, cols, rows, frame_idx, mouth_cfg)
        if not mic:
            return
        out_png = os.path.join(OUT_DIR, label + "_ue4.png")
        if unreal.DGRImportSession2Commandlet.render_asset_thumbnail(mic, out_png, 512):
            ok += 1
            unreal.log("DGR_S3_PREVIEW_OK: " + out_png)
        else:
            unreal.log_error("DGR_S3_PREVIEW_FAIL: " + label)

    # 1. Fam Standby + Mouth Overlay (LargeOpen)
    st = subuv["T_FAM_STANDBY_A_TYPEA_01"]["pages"][0]
    m0 = mouth_rows["STANDBY_A_TYPEA_01"]
    render_mi(
        "Fam_Standby_MouthOverlay",
        "/Game/DGR_Mod/Media/SubUV/FamMP4/" + st["asset_name"],
        st["cols"], st["rows"], 0,
        mouth_cfg={
            "tex": m0["LargeTexture"].split(".")[0],
            "pos_u": m0["LargePosU"], "pos_v": m0["LargePosV"],
            "size_u": m0["LargeSizeU"], "size_v": m0["LargeSizeV"],
        }
    )

    # 2. Longest 2-page clip T_FAM_PUKE_A_06 (Page 0 & Page 1)
    pk6 = subuv["T_FAM_PUKE_A_06"]["pages"]
    render_mi("Fam_Puke06_Page0_F10", "/Game/DGR_Mod/Media/SubUV/FamMP4/" + pk6[0]["asset_name"], pk6[0]["cols"], pk6[0]["rows"], 10)
    if len(pk6) > 1:
        render_mi("Fam_Puke06_Page1_F06", "/Game/DGR_Mod/Media/SubUV/FamMP4/" + pk6[1]["asset_name"], pk6[1]["cols"], pk6[1]["rows"], 6)

    # 3. 2-layer composite Fam PaperFlipbook PF_FAM_PUKE_A_01
    pk1 = subuv["PF_FAM_PUKE_A_01"]["pages"][0]
    render_mi("Fam_PF_Puke00_Composite", "/Game/DGR_Mod/Media/SubUV/FamPF/" + pk1["asset_name"], pk1["cols"], pk1["rows"], 15)

    # 4. Combat VFX PaperFlipbooks (Ghost, TrickBanner, TrickEffect, RabbitSmoke)
    for label, cid, fidx in [
        ("Vfx_PF_Ghost", "PF_GHOST_A", 4),
        ("Vfx_PF_TrickBanner", "PF_FAM_TRICK_TYPE-RULE", 10),
        ("Vfx_PF_Fire", "PF_TRICKEFFECT_FIRE_A", 8),
        ("Vfx_PF_RabbitSmoke", "PF_RabbitSmoke_Temp", 2),
    ]:
        p0 = subuv[cid]["pages"][0]
        render_mi(label, "/Game/DGR_Mod/Media/SubUV/VfxPF/" + p0["asset_name"], p0["cols"], p0["rows"], fidx)

    # 5. Rabbit 2D billboard sprite rendered via Unlit Masked material
    render_mi("Sprite_Rabbit", "/Game/DGR_Mod/Media/Sprites/Rabbit/T_DGR_GUI_Item_340pxSQ_StuffedAnimal", 1, 1, 0)

    # 6. Verify SoundWave playback/properties (BGM + Voice + SE + ME)
    audio_checks = [
        "/Game/DGR_Mod/Audio/BGM/SW_DGR_bgm020_1",
        "/Game/DGR_Mod/Audio/BGM/SW_DGR_bgm060_4",
        "/Game/DGR_Mod/Audio/Voice/SW_DGR_BAR_F_NEXTBATTLE_PHASE000_000",
        "/Game/DGR_Mod/Audio/SE/SW_DGR_CheckButton",
        "/Game/DGR_Mod/Audio/ME/SW_DGR_me001",
    ]
    audio_ok = 0
    for ap in audio_checks:
        sw = unreal.load_asset(ap)
        if sw and sw.get_editor_property("duration") > 0.0:
            dur = sw.get_editor_property("duration")
            q = sw.get_editor_property("compression_quality")
            loop = sw.get_editor_property("looping")
            unreal.log(f"DGR_S3_AUDIO_OK: {ap} dur={dur:.2f}s quality={q} loop={loop}")
            audio_ok += 1
        else:
            unreal.log_error("DGR_S3_AUDIO_FAIL: " + ap)

    # 7. Verify DataTables load cleanly
    dt_checks = [
        "DT_DGR_FamAnims", "DT_DGR_FamAnimChooser", "DT_DGR_FamMouthTable", "DT_DGR_Flipbooks",
        "DT_DGR_Drinks", "DT_DGR_SkillCards", "DT_DGR_FamTricks", "DT_DGR_Souls",
        "DT_DGR_PlayerLevelStatus", "DT_DGR_GameLevels", "DT_DGR_DeckTemplates", "DT_DGR_MainGameRule",
        "DT_DGR_Loc_Battle", "DT_DGR_Loc_Drink", "DT_DGR_Loc_UI",
    ]
    dt_ok = 0
    for dtn in dt_checks:
        dt = unreal.load_asset("/Game/DGR_Mod/Data/Tables/" + dtn)
        if dt:
            names = unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)
            unreal.log(f"DGR_S3_DT_OK: {dtn} rows={len(names)}")
            if len(names) > 0:
                dt_ok += 1
        else:
            unreal.log_error("DGR_S3_DT_FAIL: " + dtn)

    unreal.log(f"DGR_S3_VERIFICATION_DONE: previews={ok}/{total} audio={audio_ok}/{len(audio_checks)} tables={dt_ok}/{len(dt_checks)}")


if __name__ == "__main__":
    try:
        run()
    except Exception:
        unreal.log_error(traceback.format_exc())
    finally:
        unreal.SystemLibrary.execute_console_command(None, "QUIT_EDITOR")
