<#
.SYNOPSIS
  Compiles FSDEditor with DGRImportSession3Commandlet, imports all Pre-Session 3 SubUV atlases,
  sprites, combat audio (Ogg Vorbis on cook), and 24 DataTables into UE 4.27.2 (FSD-Template),
  cooks WindowsNoEditor (0 errors), packs a test media .pak to measure real pak budget (<=430 MB total, <=375 MB SubUV),
  and renders real UE 4.27.2 D3D11 previews.
#>
[CmdletBinding()]
param(
    [string]$UE4Root = 'C:\Program Files\Epic Games\UE_4.27',
    [switch]$SkipBuild,
    [switch]$SkipImport,
    [switch]$SkipCook,
    [switch]$SkipPack
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$TemplateDir = Join-Path $RepoRoot 'FSD-Template'
$UProject = Join-Path $TemplateDir 'FSD.uproject'
$UECmd = Join-Path $UE4Root 'Engine\Binaries\Win64\UE4Editor-Cmd.exe'
$BuildBat = Join-Path $UE4Root 'Engine\Build\BatchFiles\Build.bat'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'

if (-not (Test-Path $UECmd)) { throw "UE 4.27.2 not found at $UECmd" }
if (-not (Test-Path $UProject)) { throw "FSD-Template not found at $UProject" }

# 1. Sync Editor commandlet sources & Build.cs dependencies
$CmdSrcDir = Join-Path $PSScriptRoot 'editor'
$CmdDstDir = Join-Path $TemplateDir 'Source\FSDSDKEditor\Private'
Copy-Item (Join-Path $CmdSrcDir 'DGRImportSession2Commandlet.h') $CmdDstDir -Force
Copy-Item (Join-Path $CmdSrcDir 'DGRImportSession2Commandlet.cpp') $CmdDstDir -Force
Copy-Item (Join-Path $CmdSrcDir 'DGRImportSession3Commandlet.h') $CmdDstDir -Force
Copy-Item (Join-Path $CmdSrcDir 'DGRImportSession3Commandlet.cpp') $CmdDstDir -Force

$BuildCsPath = Join-Path $TemplateDir 'Source\FSDSDKEditor\FSDSDKEditor.Build.cs'
$BuildCsContent = @'
using UnrealBuildTool;

public class FSDSDKEditor : ModuleRules {
    public FSDSDKEditor(ReadOnlyTargetRules Target) : base(Target) {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new string[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "AudioEditor", "BlueprintGraph", "Kismet", "KismetCompiler",
            "AssetTools", "AssetRegistry", "Json", "ImageWrapper", "RenderCore", "RHI"
        });
    }
}
'@
Set-Content -Path $BuildCsPath -Value $BuildCsContent -Encoding UTF8

if (-not $SkipBuild) {
    Write-Host '=== Building FSDEditor (with DGRImportSession3Commandlet) ==='
    & $BuildBat FSDEditor Win64 Development $UProject -WaitMutex -NoHotReload
    if ($LASTEXITCODE -ne 0) { throw "FSDEditor build failed with exit code $LASTEXITCODE" }
}

if (-not $SkipImport) {
    Write-Host '=== Running DGRImportSession3 commandlet ==='
    $ImportLog = Join-Path $TemplateDir 'Saved\Logs\dgr_session3_import.log'
    & $UECmd $UProject -run=DGRImportSession3 -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$ImportLog"
    if ($LASTEXITCODE -ne 0) { throw "DGRImportSession3 commandlet failed with exit code $LASTEXITCODE. See $ImportLog" }
}

if (-not $SkipCook) {
    Write-Host '=== Cooking WindowsNoEditor (encoding Ogg Vorbis audio & DXT5 SubUV atlases) ==='
    $CookLog = Join-Path $TemplateDir 'Saved\Logs\dgr_session3_cook.log'
    & $UECmd $UProject -run=Cook -targetplatform=WindowsNoEditor -iterate -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$CookLog" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "UE 4.27.2 Cook failed with exit code $LASTEXITCODE. See $CookLog" }
}

Write-Host '=== Rendering real UE 4.27.2 D3D11 Pre-Session 3 previews ==='
$PrevScript = (Join-Path $PSScriptRoot 'editor\render_session3_previews.py').Replace('\', '/')
$PrevLog = Join-Path $TemplateDir 'Saved\Logs\dgr_session3_ue4_previews.log'
& $UECmd $UProject -RenderOffscreen -unattended -nop4 -nosplash -ExecCmds="py $PrevScript" -abslog="$PrevLog"
if ($LASTEXITCODE -ne 0) { throw "UE 4.27.2 preview render failed with exit code $LASTEXITCODE. See $PrevLog" }
$PrevLogText = Get-Content $PrevLog -Raw
if ($PrevLogText -notmatch 'DGR_S3_VERIFICATION_DONE: previews=9/9 audio=5/5 tables=15/15') {
    throw "UE 4.27.2 preview/verification did not report full PASS! See $PrevLog"
}

if (-not $SkipPack) {
    Write-Host '=== Packing cooked DGR_Mod media into dist/DGR_Session3_Media_P.pak (budget check) ==='
    $CookedDGR = Join-Path $TemplateDir 'Saved\Cooked\WindowsNoEditor\FSD\Content\DGR_Mod'
    if (-not (Test-Path $CookedDGR)) { throw "Cooked DGR_Mod not found at $CookedDGR" }
    $StageDir = Join-Path $RepoRoot 'dist\stage_s3'
    if (Test-Path $StageDir) { Remove-Item $StageDir -Recurse -Force }
    $DstContent = Join-Path $StageDir 'FSD\Content\DGR_Mod'
    New-Item -ItemType Directory -Path $DstContent -Force | Out-Null
    Copy-Item (Join-Path $CookedDGR '*') $DstContent -Recurse -Force

    # Pack full media pak with Zlib compression (standard DRG mod pak)
    $OutPak = Join-Path $RepoRoot 'dist\DGR_Session3_Media_P.pak'
    if (Test-Path $OutPak) { Remove-Item $OutPak -Force }
    & $RepakExe pack --compression Zlib $StageDir $OutPak
    if ($LASTEXITCODE -ne 0) { throw "repak failed with exit code $LASTEXITCODE" }

    # Also pack SubUV-only pak to measure exact compressed SubUV budget (<=375 MB)
    $StageSubUV = Join-Path $RepoRoot 'dist\stage_s3_subuv'
    if (Test-Path $StageSubUV) { Remove-Item $StageSubUV -Recurse -Force }
    $DstSubUV = Join-Path $StageSubUV 'FSD\Content\DGR_Mod\Media\SubUV'
    New-Item -ItemType Directory -Path $DstSubUV -Force | Out-Null
    Copy-Item (Join-Path $CookedDGR 'Media\SubUV\*') $DstSubUV -Recurse -Force
    $OutSubUVPak = Join-Path $RepoRoot 'dist\DGR_Session3_SubUV_Only.pak'
    if (Test-Path $OutSubUVPak) { Remove-Item $OutSubUVPak -Force }
    & $RepakExe pack --compression Zlib $StageSubUV $OutSubUVPak
    if ($LASTEXITCODE -ne 0) { throw "repak SubUV failed with exit code $LASTEXITCODE" }

    $TotalMB = [math]::Round((Get-Item $OutPak).Length / 1MB, 2)
    $SubUVMB = [math]::Round((Get-Item $OutSubUVPak).Length / 1MB, 2)
    Write-Host "PAK_BUDGET: TotalMediaPak=${TotalMB} MB (limit <= 430 MB), SubUVOnlyPak=${SubUVMB} MB (limit <= 375 MB)"

    Remove-Item $StageDir -Recurse -Force
    Remove-Item $StageSubUV -Recurse -Force

    if ($SubUVMB -gt 375) { throw "SubUV pak budget exceeded: ${SubUVMB} MB > 375 MB" }
    if ($TotalMB -gt 430) { throw "Total media pak budget exceeded: ${TotalMB} MB > 430 MB" }
}

Write-Host 'SESSION_3_UE4_IMPORT_COOK_AND_VERIFY_PASS'
