#!/usr/bin/env python3
"""
Pre-Session 3 SubUV Atlas Builder (SPEC.md §4.1, §9.2).
Builds:
  1. 54 combat Fam .mp4 clips -> 512x512 @ 15 fps RGBA SubUV PNG atlases (ChromaKey + Despill + Alpha-bleed).
  2. 7 two-layer combat Fam PaperFlipbooks (152 composite frames) -> 512x512 RGBA SubUV PNG atlases (Back + Front).
  3. 28 combat VFX/Ghost/Banner/RabbitSmoke PaperFlipbooks -> 256x256 @ <=15 fps RGBA SubUV PNG atlases.

Max atlas page size is capped at 4096x4096 (8x8 @ 512px = 64 frames/page, <=16 MB VRAM in BC7/DXT5).
Outputs:
  - assets_src/media_build/subuv/{fam_mp4,fam_pf,vfx_pf}/*.png
  - assets_src/data/subuv_manifest.json
  - assets_src/data/chromakey_report.json
"""
import argparse
import concurrent.futures
import glob
import json
import math
import os
import subprocess
import sys
import time
from pathlib import Path

import numpy as np
from PIL import Image

REPO_ROOT = Path(__file__).resolve().parents[2]
EXTRACTED_RAW = REPO_ROOT / "extracted" / "raw" / "PUKEY_GODDESS_SHOT_TRICK" / "Content" / "Bacchus"
EXTRACTED_JSON = REPO_ROOT / "extracted" / "json" / "PUKEY_GODDESS_SHOT_TRICK" / "Content" / "Bacchus"
EXTRACTED_TEX = REPO_ROOT / "extracted" / "textures" / "PUKEY_GODDESS_SHOT_TRICK" / "Content" / "Bacchus"

OUT_SUBUV = REPO_ROOT / "assets_src" / "media_build" / "subuv"
OUT_DATA = REPO_ROOT / "assets_src" / "data"

# 7 combat two-layer Fam PaperFlipbooks (SPEC.md §4.1, §9.2; excludes 3 story DA_FamAnim_Event_010_00..02)
FAM_TWOLAYER_PF = [
    ("PF_FAM_PUKE_A_01", "Art/Character/Fam/Animation/PF_FAM_PUKE_A_01/PF_FAM_PUKE_A_01_BACK.json",
     "Art/Character/Fam/Animation/PF_FAM_PUKE_A_01/PF_FAM_PUKE_A_01_FRONT.json", "DA_FamAnim_Puke_00"),
    ("PF_FAM_PUKE_A_02", "Art/Character/Fam/Animation/PF_FAM_PUKE_A_02/PF_FAM_PUKE_A_02_BACK.json",
     "Art/Character/Fam/Animation/PF_FAM_PUKE_A_02/PF_FAM_PUKE_A_02_FRONT.json", "DA_FamAnim_Puke_01"),
    ("PF_FAM_STANDBY_A_TYPEC_02", "Art/Character/Fam/Animation/PF_FAM_STANDBY_A_TYPEC_02/PF_FAM_STANDBY_A_TYPEC_02_BACK.json",
     "Art/Character/Fam/Animation/PF_FAM_STANDBY_A_TYPEC_02/PF_FAM_STANDBY_A_TYPEC_02_FRONT.json", "DA_FamAnim_Idle_C_02"),
    ("FP_FAM_RESULT_A_TYPEA_01", "Art/Character/Fam/Animation/FP_FAM_RESULT_A_TYPEA_01_BACK.json",
     "Art/Character/Fam/Animation/FP_FAM_RESULT_A_TYPEA_01_FRONT.json", "DA_FamAnim_Result_A_01"),
    ("FP_FAM_RESULT_A_TYPEB_01", "Art/Character/Fam/Animation/FP_FAM_RESULT_A_TYPEB_01_BACK.json",
     "Art/Character/Fam/Animation/FP_FAM_RESULT_A_TYPEB_01_FRONT.json", "DA_FamAnim_Result_B_01"),
    ("FP_FAM_RESULT_A_TYPEC_01", "Art/Character/Fam/Animation/FP_FAM_RESULT_A_TYPEC_01_BACK.json",
     "Art/Character/Fam/Animation/FP_FAM_RESULT_A_TYPEC_01_FRONT.json", "DA_FamAnim_Result_C_01"),
    ("PF_FAM_WIN_A_TYPEA", "Art/Character/Fam/Animation/PF_FAM_WIN_A_TYPEA/PF_FAM_WIN_A_TYPEA_BACK.json",
     "Art/Character/Fam/Animation/PF_FAM_WIN_A_TYPEA/PF_FAM_WIN_A_TYPEA_FRONT.json", "DA_FamAnim_Win_00"),
]

# 28 other combat PaperFlipbooks (SPEC.md §4.1, §9.2)
COMBAT_VFX_PF = [
    # 9 Fam trick banners
    ("FamTrickBanner", "Art/Character/Fam/Animation/T_FAM_TRICK/DOUBLE/PF_FAM_TRICK_TYPE-BOTTLE-BOTTLE.json"),
    ("FamTrickBanner", "Art/Character/Fam/Animation/T_FAM_TRICK/DOUBLE/PF_FAM_TRICK_TYPE-BOTTLE-CARD.json"),
    ("FamTrickBanner", "Art/Character/Fam/Animation/T_FAM_TRICK/DOUBLE/PF_FAM_TRICK_TYPE-BOTTLE-RULE.json"),
    ("FamTrickBanner", "Art/Character/Fam/Animation/T_FAM_TRICK/DOUBLE/PF_FAM_TRICK_TYPE-CARD-CARD.json"),
    ("FamTrickBanner", "Art/Character/Fam/Animation/T_FAM_TRICK/DOUBLE/PF_FAM_TRICK_TYPE-RULE-CARD.json"),
    ("FamTrickBanner", "Art/Character/Fam/Animation/T_FAM_TRICK/DOUBLE/PF_FAM_TRICK_TYPE-RULE-RULE.json"),
    ("FamTrickBanner", "Art/Character/Fam/Animation/T_FAM_TRICK/PF_FAM_TRICK_TYPE-BOTTLE.json"),
    ("FamTrickBanner", "Art/Character/Fam/Animation/T_FAM_TRICK/PF_FAM_TRICK_TYPE-CARD.json"),
    ("FamTrickBanner", "Art/Character/Fam/Animation/T_FAM_TRICK/PF_FAM_TRICK_TYPE-RULE.json"),
    # 13 Ghost/Soul flipbooks
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_00_GoldKey.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_00_SilverKey.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_01_NormalTrick.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_01_SpecialTrick_050.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_01_SpecialTrick_060.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_01_SpecialTrick_070.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_01_SpecialTrick_080.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_01_SpecialTrick_090.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_01_SpecialTrick_100.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_01_SpecialTrick_110.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_02_PassiveNormal.json"),
    ("SoulGhost", "Art/Character/Ghost/Animation/PF_GHOST_A_02_PassiveSpecial.json"),
    # 5 Trick effects
    ("TrickEffect", "Art/Effect/TrickEffect/Animation/PF_TRICKEFFECT_CONFUSE_A.json"),
    ("TrickEffect", "Art/Effect/TrickEffect/Animation/PF_TRICKEFFECT_FIRE_A.json"),
    ("TrickEffect", "Art/Effect/TrickEffect/Animation/PF_TRICKEFFECT_HAMMER_A.json"),
    ("TrickEffect", "Art/Effect/TrickEffect/Animation/PF_TRICKEFFECT_SMOKE_A.json"),
    ("TrickEffect", "Art/Effect/TrickEffect/Animation/PF_TRICKEFFECT_THUNDER_A.json"),
    # 1 Rabbit smoke
    ("RabbitSmoke", "Gameplay/Search/Rabbit/PF_RabbitSmoke_Temp.json"),
]


def sanitize_ue_name(name: str) -> str:
    return name.replace("-", "_").replace(".", "_").replace(" ", "_")


def alpha_bleed_rgb(rgb: np.ndarray, alpha: np.ndarray, iterations: int = 4) -> np.ndarray:
    """Dilate RGB from opaque/semi-opaque pixels into fully transparent pixels to avoid dark/green halos in mip/DXT."""
    out = rgb.copy()
    valid = alpha > 5
    for _ in range(iterations):
        if valid.all() or not valid.any():
            break
        # 4-neighbor average of valid pixels
        acc = np.zeros_like(out, dtype=np.float32)
        cnt = np.zeros(alpha.shape, dtype=np.float32)
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            ys = slice(max(0, dy), out.shape[0] + min(0, dy))
            xs = slice(max(0, dx), out.shape[1] + min(0, dx))
            yd = slice(max(0, -dy), out.shape[0] + min(0, -dy))
            xd = slice(max(0, -dx), out.shape[1] + min(0, -dx))
            m = valid[ys, xs]
            acc[yd, xd] += out[ys, xs] * m[..., None]
            cnt[yd, xd] += m
        fill = (~valid) & (cnt > 0)
        if not fill.any():
            break
        out[fill] = (acc[fill] / cnt[fill, None]).astype(np.uint8)
        valid[fill] = True
    return out


def chromakey_and_downscale(frame_rgb: np.ndarray, tile_size: int = 512) -> tuple[Image.Image, dict]:
    """
    Apply ChromaKey (pure green RGB~[19,255,8]) + Despill at full resolution BEFORE downscaling,
    then premultiplied-safe downscale to (tile_size, tile_size) + alpha-bleeding.
    """
    r = frame_rgb[:, :, 0].astype(np.float32)
    g = frame_rgb[:, :, 1].astype(np.float32)
    b = frame_rgb[:, :, 2].astype(np.float32)

    max_rb = np.maximum(r, b)
    g_excess = g - max_rb

    # Smooth matte: g_excess <= 24 -> opaque (1.0), g_excess >= 72 & g > 85 -> transparent (0.0)
    alpha = np.ones_like(g_excess, dtype=np.float32)
    green_cand = g > 85.0
    matte = np.clip((72.0 - g_excess) / (72.0 - 24.0), 0.0, 1.0)
    alpha = np.where(green_cand, matte, 1.0)

    # Despill: suppress green spill on any pixel where green exceeds max(R, B) and is near edge or semi-transparent
    spill_mask = (g_excess > 0.0) & ((alpha < 0.995) | (g_excess > 18.0))
    # For fully opaque pixels with slight green tint, keep natural color unless strong spill;
    # for edge pixels (alpha < 0.99), clamp G strictly to max(R, B)
    g_despilled = np.where(alpha < 0.99, np.minimum(g, max_rb), np.where(g_excess > 30.0, max_rb + (g_excess - 30.0) * 0.2, g))

    # Premultiply before resize to prevent green/background bleed
    rgb_pm = np.stack([r * alpha, g_despilled * alpha, b * alpha], axis=-1)
    rgb_pm_u8 = np.clip(np.rint(rgb_pm), 0, 255).astype(np.uint8)
    alpha_u8 = np.clip(np.rint(alpha * 255.0), 0, 255).astype(np.uint8)

    im_rgb = Image.fromarray(rgb_pm_u8, mode="RGB").resize((tile_size, tile_size), Image.Resampling.LANCZOS)
    im_a = Image.fromarray(alpha_u8, mode="L").resize((tile_size, tile_size), Image.Resampling.LANCZOS)

    rgb_s = np.asarray(im_rgb, dtype=np.float32)
    a_s = np.asarray(im_a, dtype=np.float32) / 255.0

    # Unpremultiply where alpha > 0.02
    a_safe = np.maximum(a_s, 0.02)
    rgb_unpm = np.where(a_s[..., None] > 0.02, np.clip(rgb_s / a_safe[..., None], 0.0, 255.0), 0.0)
    # Final edge despill after Lanczos ringing
    r2, g2, b2 = rgb_unpm[:, :, 0], rgb_unpm[:, :, 1], rgb_unpm[:, :, 2]
    max_rb2 = np.maximum(r2, b2)
    g2 = np.where((a_s < 0.98) & (g2 > max_rb2), max_rb2, g2)
    rgb_final = np.stack([r2, g2, b2], axis=-1).astype(np.uint8)

    # Clean tiny alpha noise
    a_final = np.where(a_s < 0.02, 0, np.clip(np.rint(a_s * 255.0), 0, 255)).astype(np.uint8)

    # Alpha bleed into transparent region for clean DXT5/BC7 compression
    rgb_final = alpha_bleed_rgb(rgb_final, a_final, iterations=4)

    # Measure residual green fringe among visible pixels (alpha > 20)
    vis = a_final > 20
    vis_cnt = int(vis.sum())
    if vis_cnt > 0:
        rf = rgb_final[:, :, 0].astype(np.int32)
        gf = rgb_final[:, :, 1].astype(np.int32)
        bf = rgb_final[:, :, 2].astype(np.int32)
        green_fringe = vis & (gf > 140) & ((gf - np.maximum(rf, bf)) > 45)
        fringe_cnt = int(green_fringe.sum())
    else:
        fringe_cnt = 0

    rgba = np.dstack([rgb_final, a_final])
    return Image.fromarray(rgba, mode="RGBA"), {"visible_px": vis_cnt, "green_fringe_px": fringe_cnt}


def choose_grid(num_frames: int, tile_size: int, max_dim: int = 4096) -> tuple[int, int]:
    max_cols = max_dim // tile_size
    max_rows = max_dim // tile_size
    assert num_frames <= max_cols * max_rows
    cols = min(max_cols, math.ceil(math.sqrt(num_frames)))
    rows = math.ceil(num_frames / cols)
    # Tighten cols if we can reduce wasted cells
    while cols > 1 and (cols - 1) * rows >= num_frames and rows <= max_rows:
        cols -= 1
    return cols, rows


def pack_frames_to_pages(frames: list[Image.Image], base_name: str, out_dir: Path, tile_size: int, max_dim: int = 4096) -> list[dict]:
    out_dir.mkdir(parents=True, exist_ok=True)
    max_per_page = (max_dim // tile_size) * (max_dim // tile_size)
    pages_meta = []
    num_pages = math.ceil(len(frames) / max_per_page)
    for page_idx in range(num_pages):
        chunk = frames[page_idx * max_per_page:(page_idx + 1) * max_per_page]
        cols, rows = choose_grid(len(chunk), tile_size, max_dim)
        atlas = Image.new("RGBA", (cols * tile_size, rows * tile_size), (0, 0, 0, 0))
        for i, im in enumerate(chunk):
            c = i % cols
            r = i // cols
            atlas.paste(im, (c * tile_size, r * tile_size))
        alpha_max = int(np.asarray(atlas)[:, :, 3].max())
        if alpha_max == 0:
            raise RuntimeError(f"Generated atlas {base_name} page {page_idx} is completely transparent (max_alpha=0)!")
        suffix = f"_P{page_idx}" if num_pages > 1 else ""
        fname = f"{sanitize_ue_name(base_name)}{suffix}.png"
        fpath = out_dir / fname
        atlas.save(fpath, format="PNG", compress_level=6)
        pages_meta.append({
            "file": str(fpath.relative_to(REPO_ROOT)).replace("\\", "/"),
            "asset_name": f"T_DGR_SubUV_{sanitize_ue_name(base_name)}{suffix}",
            "cols": cols,
            "rows": rows,
            "frame_count": len(chunk),
            "width": cols * tile_size,
            "height": rows * tile_size,
        })
    return pages_meta


def process_one_mp4(mp4_path: Path, tile_size: int = 512, target_fps: int = 24) -> tuple[dict, dict]:
    stem = mp4_path.stem
    probe = json.loads(subprocess.check_output([
        "ffprobe", "-v", "error", "-select_streams", "v:0",
        "-show_entries", "stream=width,height,r_frame_rate,nb_frames,duration",
        "-of", "json", str(mp4_path)
    ], text=True))["streams"][0]
    w, h = int(probe["width"]), int(probe["height"])
    dur_s = float(probe.get("duration") or 0.0)
    eff_fps = target_fps
    if dur_s > 0.0 and dur_s * eff_fps > 124.0:
        eff_fps = max(15, int(124.0 // dur_s))

    cmd = [
        "ffmpeg", "-v", "error", "-i", str(mp4_path),
        "-vf", f"fps={eff_fps}",
        "-f", "rawvideo", "-pix_fmt", "rgb24", "-"
    ]
    raw = subprocess.check_output(cmd)
    frame_bytes = w * h * 3
    n_frames = len(raw) // frame_bytes
    if n_frames == 0:
        raise RuntimeError(f"0 frames decoded from {mp4_path}")

    frames = []
    tot_vis = 0
    tot_fringe = 0
    for i in range(n_frames):
        arr = np.frombuffer(raw, dtype=np.uint8, offset=i * frame_bytes, count=frame_bytes).reshape((h, w, 3))
        im, stat = chromakey_and_downscale(arr, tile_size=tile_size)
        frames.append(im)
        tot_vis += stat["visible_px"]
        tot_fringe += stat["green_fringe_px"]

    pages = pack_frames_to_pages(frames, stem, OUT_SUBUV / "fam_mp4", tile_size=tile_size)
    fringe_ratio = (tot_fringe / tot_vis) if tot_vis > 0 else 0.0

    manifest_entry = {
        "clip_id": stem,
        "category": "FamMP4",
        "source_path": str(mp4_path.relative_to(REPO_ROOT)).replace("\\", "/"),
        "orig_width": w,
        "orig_height": h,
        "tile_size": tile_size,
        "fps": eff_fps,
        "total_frames": n_frames,
        "pages": pages,
    }
    chroma_entry = {
        "clip_id": stem,
        "frames": n_frames,
        "visible_px": tot_vis,
        "green_fringe_px": tot_fringe,
        "green_fringe_pct": round(fringe_ratio * 100.0, 5),
    }
    return manifest_entry, chroma_entry


def resolve_sprite_texture(sprite_obj_path: str) -> Path | None:
    """Resolve PaperSprite ObjectPath -> PNG path in extracted/textures."""
    if not sprite_obj_path:
        return None
    rel = sprite_obj_path.replace("/Game/Bacchus/", "").split(".")[0]
    sprite_json = EXTRACTED_JSON / (rel + ".json")
    if not sprite_json.exists():
        raise RuntimeError(f"Sprite JSON not found: {sprite_json}")
    with open(sprite_json, "r", encoding="utf-8") as f:
        data = json.load(f)
    for obj in data:
        props = obj.get("Properties", {})
        src = props.get("BakedSourceTexture") or props.get("SourceTexture")
        if isinstance(src, dict) and src.get("ObjectPath"):
            tex_rel = src["ObjectPath"].replace("/Game/Bacchus/", "").split(".")[0]
            png_path = EXTRACTED_TEX / (tex_rel + ".png")
            if png_path.exists():
                return png_path
            raise RuntimeError(f"Sprite texture PNG not found: {png_path}")
    raise RuntimeError(f"No BakedSourceTexture/SourceTexture in {sprite_json}")


def load_flipbook_frames(pf_rel: str) -> tuple[float, list[Path | None]]:
    with open(EXTRACTED_JSON / pf_rel, "r", encoding="utf-8") as f:
        data = json.load(f)
    props = data[0]["Properties"]
    fps = float(props.get("FramesPerSecond", 15.0))
    kfs = props.get("KeyFrames", [])
    expanded = []
    cache = {}
    for kf in kfs:
        sp = kf.get("Sprite")
        obj_path = sp.get("ObjectPath") if isinstance(sp, dict) else None
        if obj_path not in cache:
            cache[obj_path] = resolve_sprite_texture(obj_path)
        run = int(kf.get("FrameRun", 1))
        for _ in range(max(1, run)):
            expanded.append(cache[obj_path])
    return fps, expanded


def process_twolayer_pf(entry: tuple[str, str, str, str], tile_size: int = 512) -> dict:
    clip_id, back_rel, front_rel, da_name = entry
    fps_b, frames_b = load_flipbook_frames(back_rel)
    fps_f, frames_f = load_flipbook_frames(front_rel)
    n = max(len(frames_b), len(frames_f))
    if n == 0:
        raise RuntimeError(f"0 frames in {clip_id}")

    # Determine canvas size from first non-null texture
    canvas_size = (1920, 1080)
    for p in frames_b + frames_f:
        if p is not None:
            with Image.open(p) as im0:
                canvas_size = im0.size
            break

    img_cache: dict[Path, Image.Image] = {}

    def get_img(p: Path | None) -> Image.Image:
        if p is None:
            return Image.new("RGBA", canvas_size, (0, 0, 0, 0))
        if p not in img_cache:
            im = Image.open(p).convert("RGBA")
            if im.size != canvas_size:
                im = im.resize(canvas_size, Image.Resampling.LANCZOS)
            img_cache[p] = im
        return img_cache[p]

    out_frames = []
    for i in range(n):
        pb = frames_b[i] if i < len(frames_b) else (frames_b[-1] if frames_b else None)
        pf = frames_f[i] if i < len(frames_f) else (frames_f[-1] if frames_f else None)
        comp = Image.alpha_composite(get_img(pb), get_img(pf))
        # Premultiplied-safe downscale to tile_size x tile_size
        arr = np.asarray(comp, dtype=np.float32)
        a = arr[:, :, 3] / 255.0
        rgb_pm = np.clip(np.rint(arr[:, :, :3] * a[..., None]), 0, 255).astype(np.uint8)
        a_u8 = np.clip(np.rint(arr[:, :, 3]), 0, 255).astype(np.uint8)
        im_rgb = Image.fromarray(rgb_pm, "RGB").resize((tile_size, tile_size), Image.Resampling.LANCZOS)
        im_a = Image.fromarray(a_u8, "L").resize((tile_size, tile_size), Image.Resampling.LANCZOS)
        rgb_s = np.asarray(im_rgb, dtype=np.float32)
        a_s = np.asarray(im_a, dtype=np.float32) / 255.0
        rgb_unpm = np.where(a_s[..., None] > 0.02, np.clip(rgb_s / np.maximum(a_s[..., None], 0.02), 0, 255), 0).astype(np.uint8)
        a_fin = np.where(a_s < 0.02, 0, np.clip(np.rint(a_s * 255.0), 0, 255)).astype(np.uint8)
        rgb_fin = alpha_bleed_rgb(rgb_unpm, a_fin, iterations=3)
        out_frames.append(Image.fromarray(np.dstack([rgb_fin, a_fin]), "RGBA"))

    pages = pack_frames_to_pages(out_frames, clip_id, OUT_SUBUV / "fam_pf", tile_size=tile_size)
    return {
        "clip_id": clip_id,
        "da_name": da_name,
        "category": "FamPaperFlipbook",
        "source_path": back_rel,
        "orig_width": canvas_size[0],
        "orig_height": canvas_size[1],
        "tile_size": tile_size,
        "fps": fps_b,
        "total_frames": len(out_frames),
        "pages": pages,
    }


def process_vfx_pf(entry: tuple[str, str], tile_size: int = 256, max_fps: float = 15.0) -> dict:
    subcat, pf_rel = entry
    clip_id = Path(pf_rel).stem
    orig_fps, raw_frames = load_flipbook_frames(pf_rel)
    if not raw_frames:
        raise RuntimeError(f"0 frames in {pf_rel}")

    # Resample to <=15 fps if orig_fps > 15
    if orig_fps > max_fps + 0.1:
        dur = len(raw_frames) / orig_fps
        new_n = max(1, int(round(dur * max_fps)))
        sampled = [raw_frames[min(len(raw_frames) - 1, int(round(i * (len(raw_frames) - 1) / max(1, new_n - 1))))] for i in range(new_n)]
        out_fps = max_fps
    else:
        sampled = raw_frames
        out_fps = orig_fps

    canvas_size = (256, 256)
    for p in sampled:
        if p is not None:
            with Image.open(p) as im0:
                canvas_size = im0.size
            break

    cache: dict[Path, Image.Image] = {}
    out_frames = []
    for p in sampled:
        if p is None:
            out_frames.append(Image.new("RGBA", (tile_size, tile_size), (0, 0, 0, 0)))
            continue
        if p not in cache:
            im = Image.open(p).convert("RGBA")
            arr = np.asarray(im, dtype=np.float32)
            a = arr[:, :, 3] / 255.0
            rgb_pm = np.clip(np.rint(arr[:, :, :3] * a[..., None]), 0, 255).astype(np.uint8)
            a_u8 = np.clip(np.rint(arr[:, :, 3]), 0, 255).astype(np.uint8)
            im_rgb = Image.fromarray(rgb_pm, "RGB").resize((tile_size, tile_size), Image.Resampling.LANCZOS)
            im_a = Image.fromarray(a_u8, "L").resize((tile_size, tile_size), Image.Resampling.LANCZOS)
            rgb_s = np.asarray(im_rgb, dtype=np.float32)
            a_s = np.asarray(im_a, dtype=np.float32) / 255.0
            rgb_unpm = np.where(a_s[..., None] > 0.02, np.clip(rgb_s / np.maximum(a_s[..., None], 0.02), 0, 255), 0).astype(np.uint8)
            a_fin = np.where(a_s < 0.02, 0, np.clip(np.rint(a_s * 255.0), 0, 255)).astype(np.uint8)
            rgb_fin = alpha_bleed_rgb(rgb_unpm, a_fin, iterations=3)
            cache[p] = Image.fromarray(np.dstack([rgb_fin, a_fin]), "RGBA")
        out_frames.append(cache[p])

    pages = pack_frames_to_pages(out_frames, clip_id, OUT_SUBUV / "vfx_pf", tile_size=tile_size)
    return {
        "clip_id": clip_id,
        "category": f"VFX_{subcat}",
        "source_path": pf_rel,
        "orig_width": canvas_size[0],
        "orig_height": canvas_size[1],
        "tile_size": tile_size,
        "fps": out_fps,
        "total_frames": len(out_frames),
        "pages": pages,
    }


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--workers", type=int, default=max(2, (os.cpu_count() or 4) - 1))
    parser.add_argument("--only", type=str, default="", help="Comma-separated clip_ids to test subset")
    parser.add_argument("--skip-mp4", action="store_true", help="Reuse existing FamMP4 entries from subuv_manifest.json")
    parser.add_argument("--only-vfx-banners", action="store_true", help="Rebuild only 9 VFX_FamTrickBanner atlases and keep other entries")
    args = parser.parse_args()

    only_set = set(x.strip() for x in args.only.split(",") if x.strip())
    t0 = time.time()
    OUT_DATA.mkdir(parents=True, exist_ok=True)

    manifest_entries = []
    chroma_entries = []

    if args.only_vfx_banners:
        with open(OUT_DATA / "subuv_manifest.json", "r", encoding="utf-8") as f:
            prev_m = json.load(f)
        manifest_entries = [e for e in prev_m["entries"] if e["category"] != "VFX_FamTrickBanner"]
        with open(OUT_DATA / "chromakey_report.json", "r", encoding="utf-8") as f:
            chroma_entries = json.load(f)["clips"]
        banner_entries = [e for e in COMBAT_VFX_PF if e[0] == "FamTrickBanner"]
        print(f"[SubUV] Rebuilding only {len(banner_entries)} VFX_FamTrickBanner atlases @ 512px...")
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as ex:
            futs = [ex.submit(process_vfx_pf, e, 512, 24.0) for e in banner_entries]
            for fut in concurrent.futures.as_completed(futs):
                manifest_entries.append(fut.result())
        print(f"  VFX_FamTrickBanner rebuild done: {len(banner_entries)}")
    elif args.skip_mp4:
        with open(OUT_DATA / "subuv_manifest.json", "r", encoding="utf-8") as f:
            prev_m = json.load(f)
        manifest_entries = [e for e in prev_m["entries"] if e["category"] == "FamMP4"]
        with open(OUT_DATA / "chromakey_report.json", "r", encoding="utf-8") as f:
            chroma_entries = json.load(f)["clips"]
        print(f"[SubUV] Reusing {len(manifest_entries)} existing FamMP4 entries.")
    else:
        mp4_paths = sorted(Path(p) for p in glob.glob(str(EXTRACTED_RAW / "Movie" / "Fam" / "**" / "*.mp4"), recursive=True))
        if only_set:
            mp4_paths = [p for p in mp4_paths if p.stem in only_set]

        print(f"[SubUV] Processing {len(mp4_paths)} Fam MP4 clips (workers={args.workers})...")
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as ex:
            futs = {ex.submit(process_one_mp4, p): p for p in mp4_paths}
            done = 0
            for fut in concurrent.futures.as_completed(futs):
                m, c = fut.result()
                manifest_entries.append(m)
                chroma_entries.append(c)
                done += 1
                if done % 10 == 0 or done == len(mp4_paths):
                    print(f"  MP4 progress: {done}/{len(mp4_paths)} (last={m['clip_id']}, frames={m['total_frames']}, fringe={c['green_fringe_pct']}%)")

    if not only_set and not args.only_vfx_banners:
        print(f"[SubUV] Processing {len(FAM_TWOLAYER_PF)} two-layer Fam PaperFlipbooks...")
        for e in FAM_TWOLAYER_PF:
            m = process_twolayer_pf(e, tile_size=512)
            manifest_entries.append(m)
            print(f"  FamPF: {m['clip_id']} -> {m['total_frames']} frames ({len(m['pages'])} page)")

        print(f"[SubUV] Processing {len(COMBAT_VFX_PF)} combat VFX/Soul/Banner PaperFlipbooks...")
        with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as ex:
            futs = [
                ex.submit(
                    process_vfx_pf,
                    e,
                    512 if e[0] == "FamTrickBanner" else 256,
                    24.0,
                )
                for e in COMBAT_VFX_PF
            ]
            for fut in concurrent.futures.as_completed(futs):
                m = fut.result()
                manifest_entries.append(m)
        print(f"  Combat VFX/Soul/Banner PF done: {len(COMBAT_VFX_PF)}")

    manifest_entries.sort(key=lambda x: (x["category"], x["clip_id"]))
    chroma_entries.sort(key=lambda x: x["clip_id"])

    tot_mp4_frames = sum(e["total_frames"] for e in manifest_entries if e["category"] == "FamMP4")
    tot_fampf_frames = sum(e["total_frames"] for e in manifest_entries if e["category"] == "FamPaperFlipbook")
    tot_vfx_frames = sum(e["total_frames"] for e in manifest_entries if e["category"].startswith("VFX_"))
    max_fringe = max((c["green_fringe_pct"] for c in chroma_entries), default=0.0)
    tot_pages = sum(len(e["pages"]) for e in manifest_entries)

    manifest = {
        "summary": {
            "fam_mp4_clips": sum(1 for e in manifest_entries if e["category"] == "FamMP4"),
            "fam_mp4_frames": tot_mp4_frames,
            "fam_pf_clips": sum(1 for e in manifest_entries if e["category"] == "FamPaperFlipbook"),
            "fam_pf_frames": tot_fampf_frames,
            "vfx_pf_clips": sum(1 for e in manifest_entries if e["category"].startswith("VFX_")),
            "vfx_pf_frames": tot_vfx_frames,
            "total_atlas_pages": tot_pages,
            "max_green_fringe_pct": max_fringe,
        },
        "entries": manifest_entries,
    }

    if not only_set:
        with open(OUT_DATA / "subuv_manifest.json", "w", encoding="utf-8") as f:
            json.dump(manifest, f, indent=2, ensure_ascii=False)
        with open(OUT_DATA / "chromakey_report.json", "w", encoding="utf-8") as f:
            json.dump({"max_green_fringe_pct": max_fringe, "clips": chroma_entries}, f, indent=2, ensure_ascii=False)

    print(f"[SubUV] Done in {time.time() - t0:.1f}s. Summary: {json.dumps(manifest['summary'])}")


if __name__ == "__main__":
    main()
