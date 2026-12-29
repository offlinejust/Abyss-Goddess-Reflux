<#
.SYNOPSIS
  Compiles FSDEditor with DGRImportSession2Commandlet, imports all Pre-Session 2 FBX meshes & animations
  into UE 4.27.2 (FSD-Template), renders real UE 4.27.2 preview PNGs, and cooks WindowsNoEditor (0 errors).
#>
[CmdletBinding()]
param(
    [string]$UE4Root = 'C:\Program Files\Epic Games\UE_4.27',
    [switch]$SkipBuild,
    [switch]$SkipCook
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$TemplateDir = Join-Path $RepoRoot 'FSD-Template'
$UProject = Join-Path $TemplateDir 'FSD.uproject'
$UECmd = Join-Path $UE4Root 'Engine\Binaries\Win64\UE4Editor-Cmd.exe'
$BuildBat = Join-Path $UE4Root 'Engine\Build\BatchFiles\Build.bat'

if (-not (Test-Path $UECmd)) { throw "UE 4.27.2 not found at $UECmd" }
if (-not (Test-Path $UProject)) { throw "FSD-Template not found at $UProject" }

# 1. Sync Editor commandlet sources & Build.cs dependencies
$CmdSrcDir = Join-Path $PSScriptRoot 'editor'
$CmdDstDir = Join-Path $TemplateDir 'Source\FSDSDKEditor\Private'
Copy-Item (Join-Path $CmdSrcDir 'DGRImportSession2Commandlet.h') $CmdDstDir -Force
Copy-Item (Join-Path $CmdSrcDir 'DGRImportSession2Commandlet.cpp') $CmdDstDir -Force

$BuildCsPath = Join-Path $TemplateDir 'Source\FSDSDKEditor\FSDSDKEditor.Build.cs'
$BuildCsContent = @'
using UnrealBuildTool;

public class FSDSDKEditor : ModuleRules {
    public FSDSDKEditor(ReadOnlyTargetRules Target) : base(Target) {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new string[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "BlueprintGraph", "Kismet", "KismetCompiler",
            "AssetTools", "AssetRegistry", "Json", "ImageWrapper", "RenderCore", "RHI"
        });
    }
}
'@
Set-Content -Path $BuildCsPath -Value $BuildCsContent -Encoding UTF8

if (-not $SkipBuild) {
    Write-Host '=== Building FSDEditor (with DGRImportSession2Commandlet) ==='
    & $BuildBat FSDEditor Win64 Development $UProject -WaitMutex -NoHotReload
    if ($LASTEXITCODE -ne 0) { throw "FSDEditor build failed with exit code $LASTEXITCODE" }
}

Write-Host '=== Running DGRImportSession2 commandlet ==='
$ImportLog = Join-Path $TemplateDir 'Saved\Logs\dgr_session2_import.log'
& $UECmd $UProject -run=DGRImportSession2 -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$ImportLog"
if ($LASTEXITCODE -ne 0) { throw "DGRImportSession2 commandlet failed with exit code $LASTEXITCODE. See $ImportLog" }

if (-not $SkipCook) {
    Write-Host '=== Cooking WindowsNoEditor (verifying all Session 2 assets cook cleanly) ==='
    $CookLog = Join-Path $TemplateDir 'Saved\Logs\dgr_session2_cook.log'
    & $UECmd $UProject -run=Cook -targetplatform=WindowsNoEditor -iterate -unattended -nop4 -nosplash -nullrhi -stdout -FullStdOutLogOutput -abslog="$CookLog" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "UE 4.27.2 Cook failed with exit code $LASTEXITCODE. See $CookLog" }
}

Write-Host '=== Rendering real UE 4.27.2 D3D11 previews ==='
$PrevScript = (Join-Path $PSScriptRoot 'editor\render_ue4_previews.py').Replace('\', '/')
$PrevLog = Join-Path $TemplateDir 'Saved\Logs\dgr_session2_ue4_previews.log'
& $UECmd $UProject -RenderOffscreen -unattended -nop4 -nosplash -ExecCmds="py $PrevScript" -abslog="$PrevLog"
if ($LASTEXITCODE -ne 0) { throw "UE 4.27.2 preview render failed with exit code $LASTEXITCODE. See $PrevLog" }

Write-Host 'SESSION_2_UE4_IMPORT_AND_COOK_PASS'
