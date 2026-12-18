"""
UE 4.27.2 Python script (executed via UE4Editor-Cmd.exe -RenderOffscreen -ExecCmds="py ...")
Renders real D3D11 UE 4.27.2 Content Browser thumbnails (512x512 PNG) of all imported
Pre-Session 2 StaticMeshes and SkeletalMeshes into assets_src/previews/ue4/.
"""

import os
import traceback
import unreal

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT_DIR = os.path.join(REPO_ROOT, "assets_src", "previews", "ue4")
os.makedirs(OUT_DIR, exist_ok=True)

ASSETS = [
    ("SM_DGR_ShotGlass",         "/Game/DGR_Mod/Art/Meshes/SM_DGR_ShotGlass"),
    ("SK_DGR_ShotGlass",         "/Game/DGR_Mod/Art/Meshes/SK_DGR_ShotGlass"),
    ("SM_DGR_Tray",              "/Game/DGR_Mod/Art/Meshes/SM_DGR_Tray"),
    ("SM_DGR_Coin",              "/Game/DGR_Mod/Art/Meshes/SM_DGR_Coin"),
    ("SM_DGR_BarCounter_Base",   "/Game/DGR_Mod/Art/Meshes/SM_DGR_BarCounter_Base"),
    ("SM_DGR_BarCounter_Lid",    "/Game/DGR_Mod/Art/Meshes/SM_DGR_BarCounter_Lid"),
    ("SM_DGR_BeerTaps",          "/Game/DGR_Mod/Art/Meshes/SM_DGR_BeerTaps"),
    ("SM_DGR_ScreenFrame",       "/Game/DGR_Mod/Art/Meshes/SM_DGR_ScreenFrame"),
    ("SK_1P_Dwarf_Rig",          "/Game/CharacterStructure/Rig/1P_Dwarf_Rig"),
    ("SK_3P_Dwarf_Rig",          "/Game/CharacterStructure/Rig/3P_Dwarf_Rig"),
]


def run():
    ok = 0
    for name, path in ASSETS:
        asset = unreal.load_asset(path)
        if not asset:
            unreal.log_error("DGR_UE4_PREVIEW_MISSING: " + path)
            continue
        out_png = os.path.join(OUT_DIR, name + "_ue4.png")
        if unreal.DGRImportSession2Commandlet.render_asset_thumbnail(asset, out_png, 512):
            ok += 1
            unreal.log("DGR_UE4_PREVIEW_OK: " + out_png)
        else:
            unreal.log_error("DGR_UE4_PREVIEW_FAIL: " + name)
    unreal.log("DGR_UE4_PREVIEWS_DONE: ok={0}/{1}".format(ok, len(ASSETS)))


if __name__ == "__main__":
    try:
        run()
    except Exception:
        unreal.log_error(traceback.format_exc())
    finally:
        unreal.SystemLibrary.execute_console_command(None, "QUIT_EDITOR")
