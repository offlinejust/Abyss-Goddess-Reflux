#!/usr/bin/env python3
"""
Pre-Session 3 Sprites, Combat Audio & Data Tables Exporter (SPEC.md §4, §5, §9.2).
Produces:
  1. assets_src/media_build/sprites/{Mouth,Rabbit,Icons/Drinks,Icons/Cards,Icons/FamTricks,Icons/Coin}/*.png
  2. assets_src/data/sprites_manifest.json
  3. assets_src/data/audio_manifest.json (15 BGM + 505 Voice_Gameplay + 145 SE + 6 ME = 671; NO SearchBGM, NO Voice_Story)
  4. assets_src/data/tables/DT_DGR_*.json (12 gameplay/media DataTables + 12 combat Localization DataTables x 15 languages)
"""
import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import wave
from pathlib import Path
from PIL import Image

REPO_ROOT = Path(__file__).resolve().parents[2]
EXTRACTED_JSON = REPO_ROOT / "extracted" / "json" / "PUKEY_GODDESS_SHOT_TRICK" / "Content" / "Bacchus"
EXTRACTED_TEX = REPO_ROOT / "extracted" / "textures" / "PUKEY_GODDESS_SHOT_TRICK" / "Content" / "Bacchus"
EXTRACTED_WAV = REPO_ROOT / "extracted" / "sounds_wav" / "PUKEY_GODDESS_SHOT_TRICK" / "Content" / "Bacchus" / "Audio"

OUT_SPRITES = REPO_ROOT / "assets_src" / "media_build" / "sprites"
OUT_VOICE_24K = REPO_ROOT / "assets_src" / "media_build" / "audio" / "voice_24k"
OUT_DATA = REPO_ROOT / "assets_src" / "data"
OUT_TABLES = OUT_DATA / "tables"

# Combat BGM strictly from BattleBGMByAlcohol (L1..L4 + L5 ChallengeBGMGameLevel), NO SearchBGM
COMBAT_BGM_NAMES = [
    "bgm020-1", "bgm020-2", "bgm020-4",
    "bgm030-1", "bgm030-2", "bgm030-4",
    "bgm040-1", "bgm040-2", "bgm040-4",
    "bgm050-1", "bgm050-2", "bgm050-4",
    "bgm060_1", "bgm060_2", "bgm060_4",
]

# Excluded story & cut-mode voices per INTENT.md:
# EVE_/PAST_ (story), BAR_TALK_ ("Drink with me" cut), END_/EPILOGUE_ (endings cut), SYS_ (DGR system menus cut)
STORY_VOICE_PREFIXES = ("EVE_", "PAST_", "BAR_TALK_", "END_", "EPILOGUE_", "SYS_")

# Combat localization tables (12 tables; excludes Event, Past, EndingCall, DEMO, Trophy)
COMBAT_LOC_TABLES = [
    "BarTalk", "Bar_Femme", "Bar_Souls", "Battle", "Drink",
    "FamRule", "Help", "Item", "SoulsSkill", "System", "Trick", "UI",
]

# 15 language column names matching DGR DA_LocalizeTextData_* order
LANG_COLS = [
    "ja", "en", "zh_hans", "zh_hant", "ko", "fr", "de",
    "pl", "ru", "pt_br", "es", "es_419", "it", "tr", "th",
]

# Safe DRG visual mapping for 12 drinks (SPEC.md §5.3)
DRINK_DRG_MAP = {
    10: ("Oily Oaf Brew", "Standard"),
    20: ("Glyphid Slammer", "Standard"),
    30: ("Leaf Lover's Special", "LightVisualReset_Minus3Only"),
    40: ("Blackout Stout", "P_BlackoutAroundDwarf_SFX_NoPassout"),
    50: ("Wormhole Special", "P_BeerEffect_WormHoleTeleport_SFX_NoTeleport"),
    60: ("Blackreach Blonde", "DE_DiscoLight_6_10s"),
    70: ("Mactera Brew", "P_MacteraDrunkInsectSwarm_6_10s"),
    80: ("Flintlocke's Delight", "P_BeerEffect_Flintlocks_Trail_NoImpulse"),
    90: ("Burning Love", "P_BeerEffect_BurningLove_AfterburnTrail_8_12s"),
    100: ("Randoweisser", "DE_RandoWeisser_NoBuff"),
    110: ("Malt Rockbearer", "CustomScale_1_25_10s"),
    120: ("Blacklock Lager", "PP_BlackLockVisualEffect_6_10s"),
}


def sanitize_ue_name(name: str) -> str:
    return re.sub(r"[^A-Za-z0-9_]", "_", name)


def load_json(path: Path):
    with open(path, "r", encoding="utf-8") as f:
        return json.load(f)


def resolve_tex_png(obj_path: str) -> Path | None:
    if not obj_path:
        return None
    rel = obj_path.replace("/Game/Bacchus/", "").split(".")[0]
    p = EXTRACTED_TEX / (rel + ".png")
    return p if p.exists() else None


def copy_sprite(src_png: Path, sub_folder: str, asset_prefix: str, sprites_map: dict) -> str:
    asset_name = f"{asset_prefix}{sanitize_ue_name(src_png.stem)}"
    dst_dir = OUT_SPRITES / sub_folder
    dst_dir.mkdir(parents=True, exist_ok=True)
    dst_path = dst_dir / f"{asset_name}.png"
    if sub_folder == "Icons/Cards":
        # Downscale card icons proportionally to width=256 (4px-aligned height for crisp DXT5)
        need_write = not dst_path.exists()
        if not need_write:
            with Image.open(dst_path) as existing:
                if existing.width > 256:
                    need_write = True
        if need_write:
            with Image.open(src_png) as im:
                im = im.convert("RGBA")
                if im.width > 256:
                    new_w = 256
                    new_h = max(4, int(round(im.height * (new_w / float(im.width)) / 4.0)) * 4)
                    im = im.resize((new_w, new_h), Image.Resampling.LANCZOS)
                im.save(dst_path, optimize=True)
    elif not dst_path.exists():
        shutil.copy2(src_png, dst_path)
    ue_pkg = f"/Game/DGR_Mod/Media/Sprites/{sub_folder}/{asset_name}"
    sprites_map[ue_pkg] = {
        "file": str(dst_path.relative_to(REPO_ROOT)).replace("\\", "/"),
        "asset_name": asset_name,
        "ue_folder": f"/Game/DGR_Mod/Media/Sprites/{sub_folder}",
        "ue_path": f"{ue_pkg}.{asset_name}",
        "category": sub_folder,
    }
    return f"{ue_pkg}.{asset_name}"


def export_fam_anims_and_chooser(subuv_manifest: dict):
    by_clip = {e["clip_id"]: e for e in subuv_manifest["entries"]}
    by_da = {e.get("da_name"): e for e in subuv_manifest["entries"] if e.get("da_name")}

    da_files = sorted(glob.glob(str(EXTRACTED_JSON / "Gameplay" / "Character" / "Fam" / "Anim" / "**" / "DA_FamAnim_*.json"), recursive=True))
    rows = []
    for fp in da_files:
        p = Path(fp)
        da_name = p.stem
        # Exclude 3 story Event_010 animations (SPEC.md §4.1)
        if "Event_010" in da_name:
            continue
        data = load_json(p)
        props = data[0].get("Properties", {})
        anim_data = props.get("FamAnimationData", props)
        ms = anim_data.get("MediaSource")
        if isinstance(ms, dict) and ms.get("ObjectPath"):
            # UMediaPlayer (MP_MainGame_Fam_00) defaults to Loop=false; only explicit Enabled loops
            mpo = anim_data.get("MediaPlayerOptions")
            loop_str = str(mpo.get("Loop", "")) if isinstance(mpo, dict) else ""
            b_looping = ("Enabled" in loop_str)
        else:
            b_looping = bool(anim_data.get("bLooping", False))

        clip_entry = None
        source_type = "MP4"
        clip_id = ""
        if isinstance(ms, dict) and ms.get("ObjectPath"):
            ms_rel = ms["ObjectPath"].replace("/Game/Bacchus/", "").split(".")[0]
            clip_id = ms_rel.split("/")[-1]
            clip_entry = by_clip.get(clip_id)
            if clip_entry is None:
                fms_json = EXTRACTED_JSON / (ms_rel + ".json")
                if fms_json.exists():
                    fp_str = load_json(fms_json)[0].get("Properties", {}).get("FilePath", "")
                    if fp_str:
                        clip_id = Path(fp_str).stem
                        clip_entry = by_clip.get(clip_id)
        if clip_entry is None and da_name in by_da:
            clip_entry = by_da[da_name]
            clip_id = clip_entry["clip_id"]
            source_type = "PaperFlipbook"
        if clip_entry is None:
            ff = anim_data.get("FlipbookFront") or anim_data.get("FrontFlipbook")
            if isinstance(ff, dict):
                ap = ff.get("AssetPathName") or ff.get("ObjectPath") or ""
                ff_name = ap.split("/")[-1].split(".")[0] if ap else ""
                for k, v in by_clip.items():
                    if ff_name.startswith(k):
                        clip_entry = v
                        clip_id = k
                        source_type = "PaperFlipbook"
                        break

        if clip_entry is None:
            raise RuntimeError(f"Could not map {da_name} to any SubUV atlas! anim_data keys={list(anim_data.keys())}")

        pages = clip_entry["pages"]
        p0 = pages[0]
        p1 = pages[1] if len(pages) > 1 else None
        ue_sub = "FamMP4" if source_type == "MP4" else "FamPF"
        p0_path = f"/Game/DGR_Mod/Media/SubUV/{ue_sub}/{p0['asset_name']}.{p0['asset_name']}"
        p1_path = f"/Game/DGR_Mod/Media/SubUV/{ue_sub}/{p1['asset_name']}.{p1['asset_name']}" if p1 else ""

        rows.append({
            "Name": da_name,
            "ClipID": clip_id,
            "SourceType": source_type,
            "bLooping": b_looping,
            "FPS": float(clip_entry["fps"]),
            "TotalFrames": int(clip_entry["total_frames"]),
            "TileSize": int(clip_entry["tile_size"]),
            "PageCount": len(pages),
            "AtlasPage0": p0_path,
            "ColsPage0": int(p0["cols"]),
            "RowsPage0": int(p0["rows"]),
            "FramesPage0": int(p0["frame_count"]),
            "AtlasPage1": p1_path,
            "ColsPage1": int(p1["cols"]) if p1 else 0,
            "RowsPage1": int(p1["rows"]) if p1 else 0,
            "FramesPage1": int(p1["frame_count"]) if p1 else 0,
        })

    # Export CT_MovieSource_Fam_V3 ChooserTable flattened rules
    ct_data = load_json(EXTRACTED_JSON / "Gameplay" / "Character" / "Fam" / "Anim" / "CT_MovieSource_Fam_V3.json")
    chooser_rows = []
    for obj in ct_data:
        if obj.get("Type") != "ChooserTable":
            continue
        table_name = obj.get("Name", "Root")
        props = obj.get("Properties", {})
        results = props.get("CookedResults") or props.get("ResultsStructs") or []
        columns = props.get("ColumnsStructs", [])
        for r_i, res in enumerate(results):
            asset_ref = ""
            res_type = "Asset"
            if isinstance(res, dict):
                if "Asset" in res and isinstance(res["Asset"], dict):
                    res_type = "Asset"
                    on = res["Asset"].get("ObjectName", "")
                    asset_ref = on.split("'")[-2] if "'" in on else res["Asset"].get("ObjectPath", "")
                elif "Chooser" in res and isinstance(res["Chooser"], dict):
                    res_type = "NestedChooser"
                    on = res["Chooser"].get("ObjectName", "")
                    asset_ref = on.split(":")[-1].rstrip("'") if ":" in on else on
            conds = []
            for col in columns:
                c_vals = col.get("RowValues") or col.get("RowValuesWithAny") or col.get("Value", {}).get("RowValues") or []
                if r_i < len(c_vals):
                    binding_info = col.get("InputValue", {}).get("Binding", {})
                    chain = list(binding_info.get("PropertyBindingChain", []))
                    ctx_idx = binding_info.get("ContextIndex", 0)
                    if not chain and binding_info.get("IsBoundToRoot", False) and ctx_idx == 0:
                        chain = ["GameplayTag"]
                    match_params = {
                        k: v for k, v in col.items()
                        if k not in ("InputValue", "RowValues", "RowValuesWithAny", "Value")
                    }
                    conds.append({
                        "binding": ".".join(chain) if chain else f"Context_{ctx_idx}",
                        "context_index": ctx_idx,
                        "match_params": match_params,
                        "value": c_vals[r_i],
                    })
            chooser_rows.append({
                "Name": f"{sanitize_ue_name(table_name)}_{r_i:02d}",
                "TableName": table_name,
                "RowIndex": r_i,
                "ResultType": res_type,
                "ResultAsset": asset_ref,
                "ConditionsJSON": json.dumps(conds, ensure_ascii=False),
            })

    return rows, chooser_rows


def export_mouth_table(sprites_map: dict):
    data = load_json(EXTRACTED_JSON / "Art" / "Character" / "Fam" / "Mouth" / "DA_FamMouthTable.json")
    clips = data[0]["Properties"]["Clips"]
    rows = []
    for c in clips:
        clip_name = c["ClipName"]
        sw = int(c["SourceImageSize"]["X"])
        sh = int(c["SourceImageSize"]["Y"])
        sm = c["SmallOpen"]
        lg = c["LargeOpen"]

        sm_png = resolve_tex_png(sm["Texture"]["ObjectPath"])
        lg_png = resolve_tex_png(lg["Texture"]["ObjectPath"])
        if not sm_png or not lg_png:
            raise RuntimeError(f"Missing mouth texture for {clip_name}")
        sm_ue = copy_sprite(sm_png, "Mouth", "", sprites_map)
        lg_ue = copy_sprite(lg_png, "Mouth", "", sprites_map)

        sm_extra_ues = []
        for ex in sm.get("ExtraTextures", []):
            ex_png = resolve_tex_png(ex.get("ObjectPath", ""))
            if not ex_png:
                raise RuntimeError(f"Missing SmallOpen extra mouth texture for {clip_name}: {ex}")
            sm_extra_ues.append(copy_sprite(ex_png, "Mouth", "", sprites_map))

        lg_extra_ues = []
        for ex in lg.get("ExtraTextures", []):
            ex_png = resolve_tex_png(ex.get("ObjectPath", ""))
            if not ex_png:
                raise RuntimeError(f"Missing LargeOpen extra mouth texture for {clip_name}: {ex}")
            lg_extra_ues.append(copy_sprite(ex_png, "Mouth", "", sprites_map))

        sm_tex_pos = sm.get("TexturePosition", sm["ImagePosition"])
        sm_tex_size = sm.get("TextureSize", sm["ImageSize"])
        sm_dy = int(sm_tex_pos["Y"]) - int(sm["ImagePosition"]["Y"])
        sm_offsets = [int(y) + sm_dy for y in sm.get("FrameOffsetY", [])]

        lg_tex_pos = lg.get("TexturePosition", lg["ImagePosition"])
        lg_tex_size = lg.get("TextureSize", lg["ImageSize"])
        lg_dy = int(lg_tex_pos["Y"]) - int(lg["ImagePosition"]["Y"])
        lg_offsets = [int(y) + lg_dy for y in lg.get("FrameOffsetY", [])]

        rows.append({
            "Name": sanitize_ue_name(clip_name),
            "ClipName": clip_name,
            "SourceWidth": sw,
            "SourceHeight": sh,
            "FrameCount": int(c["FrameCount"]),
            "FrameRate": float(c["FrameRate"]),
            "SmallTexture": sm_ue,
            "SmallExtraTextures_CSV": ",".join(sm_extra_ues),
            "SmallPosU": float(sm_tex_pos["X"]) / sw,
            "SmallPosV": float(sm_tex_pos["Y"]) / sh,
            "SmallSizeU": float(sm_tex_size["X"]) / sw,
            "SmallSizeV": float(sm_tex_size["Y"]) / sh,
            "SmallFrameOffsetY_CSV": ",".join(str(x) for x in sm_offsets),
            "SmallFrameVariants_CSV": ",".join(str(int(v)) for v in sm.get("FrameVariants", [])),
            "LargeTexture": lg_ue,
            "LargeExtraTextures_CSV": ",".join(lg_extra_ues),
            "LargePosU": float(lg_tex_pos["X"]) / sw,
            "LargePosV": float(lg_tex_pos["Y"]) / sh,
            "LargeSizeU": float(lg_tex_size["X"]) / sw,
            "LargeSizeV": float(lg_tex_size["Y"]) / sh,
            "LargeFrameOffsetY_CSV": ",".join(str(x) for x in lg_offsets),
            "LargeFrameVariants_CSV": ",".join(str(int(v)) for v in lg.get("FrameVariants", [])),
        })
    return rows


def export_vfx_flipbooks(subuv_manifest: dict):
    rows = []
    for e in subuv_manifest["entries"]:
        if not e["category"].startswith("VFX_"):
            continue
        p0 = e["pages"][0]
        rows.append({
            "Name": sanitize_ue_name(e["clip_id"]),
            "FlipbookID": e["clip_id"],
            "Category": e["category"],
            "AtlasTexture": f"/Game/DGR_Mod/Media/SubUV/VfxPF/{p0['asset_name']}.{p0['asset_name']}",
            "Cols": int(p0["cols"]),
            "Rows": int(p0["rows"]),
            "FrameCount": int(e["total_frames"]),
            "FPS": float(e["fps"]),
            "OrigWidth": int(e["orig_width"]),
            "OrigHeight": int(e["orig_height"]),
        })
    return rows


def export_gameplay_tables_and_icons(sprites_map: dict):
    # 1. Rabbit & Coin sprites
    for rel, sub in [
        ("Art/Prop/Skill/Texture/GUI_Item_340pxSQ_StuffedAnimal.png", "Rabbit"),
        ("Gameplay/Search/Rabbit/T_RabbitMemo_Temp.png", "Rabbit"),
    ]:
        p = EXTRACTED_TEX / rel
        if p.exists():
            copy_sprite(p, sub, "T_DGR_", sprites_map)
    for coin_png in sorted(glob.glob(str(EXTRACTED_TEX / "Art" / "Prop" / "CoinFlip" / "Texture" / "T_COINFLIP_I_1212" / "*.png"))):
        copy_sprite(Path(coin_png), "Icons/Coin", "", sprites_map)

    # 2. Drinks (12)
    drink_rows = []
    for fp in sorted(glob.glob(str(EXTRACTED_JSON / "Gameplay" / "MainGame" / "Drink" / "DA_Drink_*.json"))):
        p = Path(fp)
        props = load_json(p)[0]["Properties"]
        did = int(props["DrinkID"])
        icon_ue = ""
        if isinstance(props.get("Icon"), dict):
            png = resolve_tex_png(props["Icon"].get("ObjectPath", ""))
            if png:
                icon_ue = copy_sprite(png, "Icons/Drinks", "", sprites_map)
        dn = props.get("DrinkName", {})
        drg_beer, drg_vfx = DRINK_DRG_MAP.get(did, ("Oily Oaf Brew", "Standard"))
        add_sp = props.get("AdditionalSpecialSkill")
        add_sp_name = ""
        if isinstance(add_sp, dict) and add_sp.get("ObjectPath"):
            add_sp_name = add_sp["ObjectPath"].split("/")[-1].split(".")[0]
        drink_rows.append({
            "Name": p.stem,
            "DrinkID": did,
            "LocTable": dn.get("TableId", ""),
            "LocKey": dn.get("Key", ""),
            "Alcohol": int(props.get("Alcohol", 0)),
            "TP": int(props.get("TP", 0)),
            "bIsSpecial": bool(props.get("bIsSpecial", False)),
            "bDrawOnlyByTransform": bool(props.get("bDrawOnlyByTransform", False)),
            "bAlcoholFollowsBartender": bool(props.get("bAlcoholFollowsBartender", False)),
            "bIgnorePerGlassAlcoholEffects": bool(props.get("bIgnorePerGlassAlcoholEffects", False)),
            "AdditionalSpecialSkill": add_sp_name,
            "IconTexture": icon_ue,
            "DRGBeerName": drg_beer,
            "DRGVisualEffect": drg_vfx,
            "AdditionalSkillsJSON": json.dumps(props.get("AdditionalSkills", []), ensure_ascii=False),
            "RawPropsJSON": json.dumps(props, ensure_ascii=False),
        })

    # 3. Skill Cards (DA_SkillItemV2_*, 18)
    card_rows = []
    for fp in sorted(glob.glob(str(EXTRACTED_JSON / "Gameplay" / "MainGame" / "SkillItem" / "DA_SkillItemV2_*.json"))):
        p = Path(fp)
        props = load_json(p)[0]["Properties"]
        icon_r = ["", "", "", ""]
        if isinstance(props.get("Icon"), dict):
            png = resolve_tex_png(props["Icon"].get("ObjectPath", ""))
            if png:
                icon_r[0] = copy_sprite(png, "Icons/Cards", "", sprites_map)
        # Extract rank icons from SkillDataMap
        for entry in props.get("SkillDataMap", []):
            val = entry.get("Value", {})
            icons = val.get("Icons", [])
            for idx, ic in enumerate(icons[:4]):
                if isinstance(ic, dict) and ic.get("ObjectPath"):
                    png = resolve_tex_png(ic["ObjectPath"])
                    if png:
                        icon_r[idx] = copy_sprite(png, "Icons/Cards", "", sprites_map)
        for i in range(1, 4):
            if not icon_r[i]:
                icon_r[i] = icon_r[0]
        force_move = bool(props.get("bForceMoveToSelectGlass", False)) or any(
            bool(entry.get("Value", {}).get("bForceMoveToSelectGlass", False))
            for entry in props.get("SkillDataMap", [])
        )
        rreq = props.get("RankRequiredAlcohol", [])
        inm = props.get("ItemName", {})
        card_rows.append({
            "Name": p.stem,
            "SkillItemID": int(props.get("SkillItemID", 0)),
            "LocTable": inm.get("TableId", ""),
            "LocKey": inm.get("Key", ""),
            "RandomDrawRate": int(props.get("RandomDrawRate", 0)),
            "RequiredAlcohol": int(props.get("RequiredAlcohol", 0)),
            "RankReqR1": int(rreq[0]) if len(rreq) > 0 else int(props.get("RequiredAlcohol", 0)),
            "RankReqR2": int(rreq[1]) if len(rreq) > 1 else int(props.get("RequiredAlcohol", 0)),
            "RankReqR3": int(rreq[2]) if len(rreq) > 2 else int(props.get("RequiredAlcohol", 0)),
            "RankReqR4": int(rreq[3]) if len(rreq) > 3 else int(props.get("RequiredAlcohol", 0)),
            "bRequiresUnopenedGlass": bool(props.get("bRequiresUnopenedGlass", False)),
            "bForceMoveToSelectGlass": force_move,
            "IconR1": icon_r[0],
            "IconR2": icon_r[1],
            "IconR3": icon_r[2],
            "IconR4": icon_r[3],
            "RawPropsJSON": json.dumps(props, ensure_ascii=False),
        })

    # Preload GameLevels to resolve FamSkill ChangeCost and L4 combos for L5+ (SPEC.md §5.1, §5.2)
    level_props_list = []
    fam_skill_change_cost = {}
    for i in range(1, 6):
        lp = load_json(EXTRACTED_JSON / "Gameplay" / "MainGame" / "Level" / f"DA_GameLevel_0{i}.json")[0]["Properties"]
        level_props_list.append((i, lp))
        for item in lp.get("FamSkillItems", []):
            ap = item.get("SkillItem", {}).get("AssetPathName", "")
            si_name = ap.split("/")[-1].split(".")[0] if ap else ""
            if si_name and "ChangeCost" in item:
                fam_skill_change_cost[si_name] = int(item["ChangeCost"])

    # 4. Fam Tricks (DA_FamSkillItem_0001..0019, excluding empty DA_FamSkillItem_Deck)
    fam_trick_rows = []
    for fp in sorted(glob.glob(str(EXTRACTED_JSON / "Gameplay" / "MainGame" / "SkillItem" / "FamSkill" / "DA_FamSkillItem_*.json"))):
        p = Path(fp)
        if p.stem == "DA_FamSkillItem_Deck":
            continue
        props = load_json(p)[0]["Properties"]
        icon_ue = ""
        if isinstance(props.get("Icon"), dict):
            png = resolve_tex_png(props["Icon"].get("ObjectPath", ""))
            if png:
                icon_ue = copy_sprite(png, "Icons/FamTricks", "", sprites_map)
        inm = props.get("ItemName", {})
        fam_trick_rows.append({
            "Name": p.stem,
            "SkillItemID": int(props.get("SkillItemID", 0)),
            "bIsEnabled": bool(props.get("bIsEnabled", True)),
            "CutInCategory": str(props.get("CutInCategory", "")),
            "LocTable": inm.get("TableId", ""),
            "LocKey": inm.get("Key", ""),
            "ChangeCost": int(fam_skill_change_cost.get(p.stem, props.get("ChangeCost", 0))),
            "IconTexture": icon_ue,
            "RawPropsJSON": json.dumps(props, ensure_ascii=False),
        })

    # 5. Souls (DA_Soul_*, 54)
    soul_rows = []
    for fp in sorted(glob.glob(str(EXTRACTED_JSON / "Gameplay" / "MainGame" / "Soul" / "DA_Soul_*.json"))):
        p = Path(fp)
        props = load_json(p)[0]["Properties"]
        sid = str(props.get("SoulID", p.stem))
        sn = props.get("SoulName", {})
        dm = props.get("DescriptionMain", {})
        ds = props.get("DescriptionSub", {})
        fb_ref = ""
        if isinstance(props.get("IconFlipbook"), dict):
            ap = props["IconFlipbook"].get("AssetPathName", "")
            fb_ref = ap.split("/")[-1].split(".")[0] if ap else ""
        is_silver_gold = ("Silver01" in p.stem or "Gold01" in p.stem)
        is_cursed = ("Ice0" in p.stem)
        is_lust = ("Lust0" in p.stem)
        price = 0 if is_silver_gold else int(props.get("RequiredCoin", 10 if is_cursed else 50))
        weight = 10 if is_silver_gold else int(props.get("DrawWeight", 10))
        soul_rows.append({
            "Name": p.stem,
            "SoulID": sid,
            "LocNameTable": sn.get("TableId", ""),
            "LocNameKey": sn.get("Key", ""),
            "LocDescMainTable": dm.get("TableId", ""),
            "LocDescMainKey": dm.get("Key", ""),
            "LocDescSubTable": ds.get("TableId", ""),
            "LocDescSubKey": ds.get("Key", ""),
            "Price": price,
            "DrawWeight": weight,
            "IconFlipbookID": fb_ref,
            "bIsSilverOrGold": is_silver_gold,
            "bIsCursed": is_cursed,
            "bIsLust": is_lust,
            "RawPropsJSON": json.dumps(props, ensure_ascii=False),
        })

    # 6. PlayerLevelStatus (20 rows)
    pls = load_json(EXTRACTED_JSON / "Gameplay" / "MainGame" / "DT_PlayerLevelStatus.json")[0]["Rows"]
    pls_rows = []
    for k, v in sorted(pls.items(), key=lambda kv: int(kv[0])):
        pls_rows.append({
            "Name": f"Level_{int(k):02d}",
            "Level": int(k),
            "XPToThisLevel": int(v.get("XPToThisLevel", 0)),
            "XPToThisLevelHard": int(v.get("XPToThisLevelHard", 0)),
            "AlcoholMax": int(v.get("AlcoholMax", 15)),
            "TrickCount": int(v.get("TrickCount", 0)),
            "HandLimit": int(v.get("HandLimit", 2)),
            "LP": int(v.get("LP", 0)),
            "SoulCapacity": int(v.get("SoulCapacity", 3)),
            "SoulVariety": int(v.get("SoulVariety", 7)),
        })

    # 7. GameLevels (DA_GameLevel_01..05; L5+ uses L4 combos & ComboChance=1.0 per SPEC.md §5.1)
    l4_combos = level_props_list[3][1].get("FamSkillCombos", [])
    gl_rows = []
    for i, props in level_props_list:
        raw_combo = props.get("FamSkillComboBaseChance")
        combo_chance = 1.0 if i >= 5 else (float(raw_combo) if raw_combo is not None else 0.0)
        combos = l4_combos if (i >= 5 and not props.get("FamSkillCombos")) else props.get("FamSkillCombos", [])
        gl_rows.append({
            "Name": f"DA_GameLevel_0{i}",
            "LevelIndex": i,
            "RerollCostBase": int(props.get("RerollCostBase", i * 10)),
            "ComboChance": combo_chance,
            "RoundsJSON": json.dumps(props.get("Rounds", []), ensure_ascii=False),
            "BattleBGMJSON": json.dumps(props.get("BattleBGMByAlcohol", []), ensure_ascii=False),
            "FamSkillItemsJSON": json.dumps(props.get("FamSkillItems", []), ensure_ascii=False),
            "ComboPairsJSON": json.dumps(combos, ensure_ascii=False),
            "RawPropsJSON": json.dumps({k: v for k, v in props.items() if k not in ("SearchBGM",)}, ensure_ascii=False),
        })

    # 8. DeckTemplates (DA_DeckTemplate00..03)
    dt_rows = []
    for fp in sorted(glob.glob(str(EXTRACTED_JSON / "Gameplay" / "MainGame" / "Deck" / "DA_DeckTemplate*.json"))):
        p = Path(fp)
        props = load_json(p)[0]["Properties"]
        dt_rows.append({
            "Name": p.stem,
            "Rate": int(props.get("Rate", 0)),
            "StrongDrinkCount": int(props.get("StrongDrinkCount", 0)),
            "WeakDrinkCount": int(props.get("WeakDrinkCount", 0)),
        })

    # 9. MainGameRule + Fam AI
    mgr_props = load_json(EXTRACTED_JSON / "Gameplay" / "MainGame" / "DA_MainGameRule.json")[0]["Properties"]
    ai_json = load_json(EXTRACTED_JSON / "Gameplay" / "Character" / "Fam" / "DA_Fam_SelectGrassAlgorithm.json")
    mgr_rows = [{
        "Name": "Default",
        "HardFamAlcoholMaxMultiplier": float(mgr_props.get("HardModifiers", {}).get("FamAlcoholMaxMultiplier", 1.5)),
        "BaseLevel1AlcoholMax": 15,
        "EntryCostCredits": 500,
        "EntryGrantHellCoins": 100,
        "MaxHellCoins": 999,
        "FamIdleSoberDelaySec": 15.0,
        "FamIdleSoberRatePctPerSec": 2.0,
        "WipeCountdownSec": 10.0,
        "SurrenderDelaySec": 10.0,
        "RabbitSpawnChance": 0.30,
        "RabbitRewardCoins": 50,
        "RawMainGameRuleJSON": json.dumps(mgr_props, ensure_ascii=False),
        "FamSelectGlassAIJSON": json.dumps(ai_json, ensure_ascii=False),
    }]

    return {
        "DT_DGR_Drinks": drink_rows,
        "DT_DGR_SkillCards": card_rows,
        "DT_DGR_FamTricks": fam_trick_rows,
        "DT_DGR_Souls": soul_rows,
        "DT_DGR_PlayerLevelStatus": pls_rows,
        "DT_DGR_GameLevels": gl_rows,
        "DT_DGR_DeckTemplates": dt_rows,
        "DT_DGR_MainGameRule": mgr_rows,
    }


def export_localization_tables() -> dict:
    loc_tables = {}
    for tname in COMBAT_LOC_TABLES:
        fp = EXTRACTED_JSON / "Text" / f"DA_LocalizeTextData_{tname}.json"
        data = load_json(fp)[0]["Properties"]
        langs = data["Languages"]
        assert len(langs) == 15, f"Expected 15 languages in {tname}, got {len(langs)}"
        rows = []
        seen_keys = set()
        for item in data["LocalizeTexts"]:
            key = item["Key"]
            if key in seen_keys:
                continue
            seen_keys.add(key)
            texts = item["Texts"]
            row = {"Name": key}
            for i, col in enumerate(LANG_COLS):
                row[col] = texts[i] if i < len(texts) else ""
            rows.append(row)
        loc_tables[f"DT_DGR_Loc_{tname}"] = rows
    return loc_tables


def build_audio_manifest() -> dict:
    entries = []

    def add_wav(wav_path: Path, category: str, ue_sub: str, quality: int, looping: bool):
        if not wav_path.exists():
            raise RuntimeError(f"Missing audio file: {wav_path}")
        with wave.open(str(wav_path), "rb") as wf:
            sr = wf.getframerate()
            sw = wf.getsampwidth()
            ch = wf.getnchannels()
            nframes = wf.getnframes()
            dur = nframes / float(sr) if sr else 0.0
        asset_name = f"SW_DGR_{sanitize_ue_name(wav_path.stem)}"
        entries.append({
            "file": str(wav_path.relative_to(REPO_ROOT)).replace("\\", "/"),
            "asset_name": asset_name,
            "ue_folder": f"/Game/DGR_Mod/Audio/{ue_sub}",
            "ue_path": f"/Game/DGR_Mod/Audio/{ue_sub}/{asset_name}.{asset_name}",
            "category": category,
            "compression_quality": quality,
            "b_looping": looping,
            "sample_rate": sr,
            "channels": ch,
            "bits": sw * 8,
            "duration_sec": round(dur, 3),
        })

    # 1. Combat BGM (15) - Ogg Vorbis Q28 stereo (spatialized jukebox background music)
    for name in COMBAT_BGM_NAMES:
        add_wav(EXTRACTED_WAV / "BGM" / f"{name}.wav", "BGM", "BGM", quality=28, looping=True)

    # 2. Voice_Gameplay (269 active combat/bar Femme lines; resampled to 24 kHz mono, Ogg Q25)
    OUT_VOICE_24K.mkdir(parents=True, exist_ok=True)
    voice_wavs = sorted((EXTRACTED_WAV / "Voice").glob("*.wav"))
    for w in voice_wavs:
        if w.name.startswith(STORY_VOICE_PREFIXES):
            continue
        dst_wav = OUT_VOICE_24K / w.name
        if not dst_wav.exists() or dst_wav.stat().st_mtime < w.stat().st_mtime:
            subprocess.run(
                ["ffmpeg", "-y", "-v", "error", "-i", str(w), "-ac", "1", "-ar", "24000", "-c:a", "pcm_s16le", str(dst_wav)],
                check=True,
            )
        add_wav(dst_wav, "Voice_Gameplay", "Voice", quality=25, looping=False)

    # 3. SE (145: 141 root + 4 Footstep)
    se_wavs = sorted((EXTRACTED_WAV / "SE").rglob("*.wav"))
    for w in se_wavs:
        add_wav(w, "SE", "SE", quality=40, looping=False)

    # 4. ME (6)
    me_wavs = sorted((EXTRACTED_WAV / "ME").glob("*.wav"))
    for w in me_wavs:
        add_wav(w, "ME", "ME", quality=45, looping=False)

    summary = {
        "BGM": sum(1 for e in entries if e["category"] == "BGM"),
        "Voice_Gameplay": sum(1 for e in entries if e["category"] == "Voice_Gameplay"),
        "SE": sum(1 for e in entries if e["category"] == "SE"),
        "ME": sum(1 for e in entries if e["category"] == "ME"),
        "total": len(entries),
    }
    return {"summary": summary, "entries": entries}


def export_extra_bar_and_combat_sprites(sprites_map: dict):
    """Export non-combat standing Femme sprites and missing combat card/drink sprites (PLAN.md Stage 1)."""
    # 1. Standing Femme sprites (2220x4312 -> 1024x1988, 4px-aligned for DXT5/BC7, crisp up close)
    stand_dir = EXTRACTED_TEX / "Art" / "Character" / "Fam" / "Texture" / "T_FAM_STAND"
    for fname in ("T_FAM_STAND1_I_TYPEA.png", "T_FAM_STAND2_I_TYPEA.png"):
        src_png = stand_dir / fname
        if not src_png.exists():
            raise RuntimeError(f"Missing standing Femme sprite: {src_png}")
        asset_name = sanitize_ue_name(src_png.stem)
        dst_dir = OUT_SPRITES / "FamStand"
        dst_dir.mkdir(parents=True, exist_ok=True)
        dst_path = dst_dir / f"{asset_name}.png"
        with Image.open(src_png) as im:
            im = im.convert("RGBA").resize((1024, 1988), Image.LANCZOS)
            im.save(dst_path, optimize=True)
        ue_pkg = f"/Game/DGR_Mod/Media/Sprites/FamStand/{asset_name}"
        sprites_map[ue_pkg] = {
            "file": str(dst_path.relative_to(REPO_ROOT)).replace("\\", "/"),
            "asset_name": asset_name,
            "ue_folder": "/Game/DGR_Mod/Media/Sprites/FamStand",
            "ue_path": f"{ue_pkg}.{asset_name}",
            "category": "FamStand",
        }

    # 2. Missing combat card backs & drink aura sprite
    extra_copies = [
        (EXTRACTED_TEX / "Art" / "Prop" / "Card" / "T_CARD_I_99_Background.png", "Icons/Cards"),
        (EXTRACTED_TEX / "Art" / "Prop" / "Skill" / "Texture" / "Card" / "Skillcard_Cardback.png", "Icons/Cards"),
        (EXTRACTED_TEX / "Art" / "Prop" / "Drink" / "Texture" / "T_BOTTLE_Aura.png", "Icons/Drinks"),
    ]
    for src_png, sub_folder in extra_copies:
        if not src_png.exists():
            raise RuntimeError(f"Missing combat sprite: {src_png}")
        copy_sprite(src_png, sub_folder, "", sprites_map)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--overwrite-loc", action="store_true",
                        help="Overwrite existing DT_DGR_Loc_*.json from extracted raw DGR data (WARNING: discards manual RU fixes)")
    args = parser.parse_args()

    OUT_TABLES.mkdir(parents=True, exist_ok=True)
    subuv_path = OUT_DATA / "subuv_manifest.json"
    if not subuv_path.exists():
        raise RuntimeError(f"Run build_subuv_atlases.py first! Missing {subuv_path}")
    subuv_manifest = load_json(subuv_path)

    sprites_map = {}

    fam_anim_rows, chooser_rows = export_fam_anims_and_chooser(subuv_manifest)
    mouth_rows = export_mouth_table(sprites_map)
    vfx_fb_rows = export_vfx_flipbooks(subuv_manifest)
    gameplay_tables = export_gameplay_tables_and_icons(sprites_map)
    export_extra_bar_and_combat_sprites(sprites_map)
    loc_tables = export_localization_tables()
    audio_manifest = build_audio_manifest()

    all_tables = {
        "DT_DGR_FamAnims": fam_anim_rows,
        "DT_DGR_FamAnimChooser": chooser_rows,
        "DT_DGR_FamMouthTable": mouth_rows,
        "DT_DGR_Flipbooks": vfx_fb_rows,
        **gameplay_tables,
        **loc_tables,
    }

    tables_manifest = {}
    for tname, rows in all_tables.items():
        out_f = OUT_TABLES / f"{tname}.json"
        if tname.startswith("DT_DGR_Loc_") and out_f.exists() and not args.overwrite_loc:
            existing_rows = load_json(out_f)
            row_cnt = len(existing_rows)
        else:
            with open(out_f, "w", encoding="utf-8") as f:
                json.dump(rows, f, indent=2, ensure_ascii=False)
            row_cnt = len(rows)
        tables_manifest[tname] = {
            "file": str(out_f.relative_to(REPO_ROOT)).replace("\\", "/"),
            "row_count": row_cnt,
            "is_localization": tname.startswith("DT_DGR_Loc_"),
        }

    with open(OUT_DATA / "tables_manifest.json", "w", encoding="utf-8") as f:
        json.dump(tables_manifest, f, indent=2, ensure_ascii=False)

    sprites_list = sorted(sprites_map.values(), key=lambda x: x["ue_path"])
    with open(OUT_DATA / "sprites_manifest.json", "w", encoding="utf-8") as f:
        json.dump({"count": len(sprites_list), "entries": sprites_list}, f, indent=2, ensure_ascii=False)

    with open(OUT_DATA / "audio_manifest.json", "w", encoding="utf-8") as f:
        json.dump(audio_manifest, f, indent=2, ensure_ascii=False)

    print(f"[Export] Sprites: {len(sprites_list)}")
    print(f"[Export] Audio: {json.dumps(audio_manifest['summary'])}")
    print(f"[Export] Tables: {len(all_tables)} (total rows={sum(len(r) for r in all_tables.values())})")
    for k, v in sorted(tables_manifest.items()):
        print(f"  {k}: {v['row_count']} rows")


if __name__ == "__main__":
    main()
