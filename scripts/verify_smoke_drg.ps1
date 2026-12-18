<#
.SYNOPSIS
  End-to-end verification of dist\DGR_InitSmoke_P.pak in the real Deep Rock Galactic client (FSD-Win64-Shipping.exe).
  Backs up mods_P.pak, integrates DGR_InitSmoke_P.pak via MINT CLI, attaches temporary silent UE4SS log observer,
  launches DRG with steam_appid.txt=548430 and -nohmd, verifies LVL_SpaceRig load, InitSpacerig_C spawn,
  PrintString("[DGR_MOD] InitSpacerig_C spawned in SpaceRig!"), vanilla BP_SpaceRig_Bartender_C intact, and 0 crashes.
  Always cleans up temporary files and restores mods_P.pak with SHA256 verification.
#>
[CmdletBinding()]
param(
    [string]$DRGRoot = 'C:\Program Files (x86)\Steam\steamapps\common\Deep Rock Galactic',
    [int]$TimeoutSeconds = 90
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$PakPath = Join-Path $RepoRoot 'dist\DGR_InitSmoke_P.pak'
$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_smoke_test.log'

if (-not (Test-Path $PakPath)) { throw "Smoke pak not found: $PakPath. Run build_smoke_pak.ps1 first." }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_smoke_drg.ps1.'
}

$DstDwmapi = Join-Path $BinDir 'dwmapi.dll'
$DstUe4ss = Join-Path $BinDir 'ue4ss'
$DstSteamAppId = Join-Path $BinDir 'steam_appid.txt'
$HadSteamAppId = Test-Path $DstSteamAppId
if (Test-Path $DstDwmapi) { throw "Refusing to overwrite existing $DstDwmapi" }

$BackupPak = Join-Path $env:TEMP ("drg_mods_P_backup_{0}.pak" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
$HadModsPak = Test-Path $ModsPak
$BackupHash = $null
$StartTime = Get-Date
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)

if ($HadModsPak) {
    Copy-Item $ModsPak $BackupPak -Force
    $BackupHash = (Get-FileHash $BackupPak -Algorithm SHA256).Hash
    Write-Host "Backed up mods_P.pak -> $BackupPak (SHA256: $BackupHash)"
}

try {
    Write-Host '=== Integrating DGR_InitSmoke_P.pak via MINT CLI ==='
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $mintOut = & $MintExe integrate -f $BasePak -m $PakPath 2>&1
    $mintExit = $LASTEXITCODE
    $ErrorActionPreference = $prevEap
    $mintOut | ForEach-Object { Write-Host $_ }
    if ($mintExit -ne 0) { throw "MINT integrate failed with exit code $mintExit" }

    $integratedList = & $RepakExe list $ModsPak
    if (-not ($integratedList -contains 'FSD/Content/DGR_Mod/InitSpacerig.uasset')) {
        throw 'InitSpacerig.uasset not found in integrated mods_P.pak'
    }
    Write-Host 'Verified FSD/Content/DGR_Mod/InitSpacerig.uasset inside mods_P.pak'

    Copy-Item (Join-Path $Ue4ssSrc 'dwmapi.dll') $DstDwmapi -Force
    Copy-Item (Join-Path $Ue4ssSrc 'ue4ss') $DstUe4ss -Recurse -Force
    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSmokeObserver\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSmokeObserver\enabled.txt'), '', $utf8NoBom)
    $luaCode = @'
print("[DGR_OBSERVER] Ready\n")
local function reportSpaceRigState(tag)
    local initActors = FindAllOf("InitSpacerig_C")
    local initCount = initActors and #initActors or 0
    print(string.format("[DGR_OBSERVER] %s InitSpacerig_C count=%d\n", tag, initCount))
    if initActors then
        for i, a in ipairs(initActors) do
            print(string.format("[DGR_OBSERVER]   InitSpacerig[%d] = %s\n", i, a:GetFullName()))
        end
    end
    local bartenders = FindAllOf("BP_SpaceRig_Bartender_C")
    print(string.format("[DGR_OBSERVER] %s BP_SpaceRig_Bartender_C count=%d\n", tag, bartenders and #bartenders or 0))
end

RegisterHook("/Script/Engine.PlayerController:ClientRestart", function(self, NewPawn)
    local world = self:get():GetWorld()
    local wname = world and world:GetFullName() or "nil"
    print(string.format("[DGR_OBSERVER] ClientRestart World=%s\n", wname))
    reportSpaceRigState("ClientRestart")
    ExecuteWithDelay(4000, function()
        reportSpaceRigState("PostDelay4s")
    end)
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContext, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_OBSERVER] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) {
        [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom)
    }
    if (Test-Path $OutLogCopy) { Remove-Item $OutLogCopy -Force }

    Write-Host '=== Launching FSD-Win64-Shipping.exe with steam_appid.txt=548430 (-nohmd -disablemodding) ==='
    $DrgProc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd','-disablemodding','-ResX=800','-ResY=600','-windowed','-nosound' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySender {
    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
}
'@ -ErrorAction SilentlyContinue

    $WM_KEYDOWN = [uint32]0x0100
    $WM_KEYUP   = [uint32]0x0101
    $VK_SPACE   = [IntPtr]0x20
    $VK_RETURN  = [IntPtr]0x0D

    $ueLog = Join-Path $DstUe4ss 'UE4SS.log'
    $marker = '[DGR_MOD] InitSpacerig_C spawned in SpaceRig!'
    $foundPrint = $false
    $foundPostDelay = $false
    $lastSkipSentAt = [datetime]::MinValue
    $skipAttempts = 0
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)

    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Seconds 2
        if (Test-Path $ueLog) {
            $fs = [System.IO.File]::Open($ueLog, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
            $sr = New-Object System.IO.StreamReader($fs)
            $txt = $sr.ReadToEnd()
            $sr.Close(); $fs.Close()
            if ($txt.Contains($marker)) { $foundPrint = $true }
            if ($txt -match 'PostDelay4s InitSpacerig_C count=[1-9]') { $foundPostDelay = $true }

            # Automatically pass LVL_StartingScreen ("Press any key") strictly after StartingScreen is ready
            if ($skipAttempts -lt 5 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $DrgProc.Refresh()
                $hwnd = $DrgProc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    Write-Host "Detected LVL_StartingScreen ready (attempt $skipAttempts) — sending Space via PostMessage..."
                    [void][Win32KeySender]::PostMessage($hwnd, $WM_KEYDOWN, $VK_SPACE, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySender]::PostMessage($hwnd, $WM_KEYUP, $VK_SPACE, [IntPtr]::Zero)
                }
            }
        }
        if ($foundPrint -and $foundPostDelay) {
            Write-Host "Verified PrintString marker and PostDelay4s InitSpacerig_C actor at $(Get-Date -Format 'HH:mm:ss')!"
            break
        }
        if ($DrgProc.HasExited) {
            Write-Warning "FSD-Win64-Shipping.exe exited early with code $($DrgProc.ExitCode)"
            break
        }
    }

    if ($DrgProc -and -not $DrgProc.HasExited) {
        $null = $DrgProc.CloseMainWindow()
        if (-not $DrgProc.WaitForExit(8000)) {
            Stop-Process -Id $DrgProc.Id -Force -ErrorAction SilentlyContinue
        }
    }
    Get-Process 'FSD-Win64-Shipping' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Seconds 2

    if (Test-Path $ueLog) {
        Copy-Item $ueLog $OutLogCopy -Force
        Write-Host "=== Observer log lines ($OutLogCopy) ==="
        Select-String -Path $OutLogCopy -Pattern 'DGR_OBSERVER|DGR_MOD|InitSpacerig|LVL_SpaceRig|BP_SpaceRig_Bartender' | ForEach-Object { Write-Host $_.Line }
    } else {
        throw "Observer log was not created at $ueLog"
    }

    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object {
            $_.LastWriteTime -gt $StartTime -and (Test-Path (Join-Path $_.FullName 'CrashContext.runtime-xml'))
        }
        if ($newCrashes) {
            throw "DRG generated crash dump(s): $($newCrashes.Name -join ', ')"
        }
    }

    $logText = Get-Content $OutLogCopy -Raw
    if (-not $foundPrint) { throw "PrintString marker '$marker' NOT found in Space Rig log." }
    if ($logText -notmatch 'LVL_SpaceRig') { throw 'LVL_SpaceRig was not confirmed in observer log.' }
    if ($logText -notmatch 'InitSpacerig_C count=[1-9]') { throw 'InitSpacerig_C actor was not confirmed in Space Rig.' }
    if ($logText -notmatch 'BP_SpaceRig_Bartender_C count=[1-9]') { throw 'Vanilla BP_SpaceRig_Bartender_C was not confirmed in Space Rig.' }

    Write-Host "DRG_SMOKE_VERIFY_PASS: LVL_SpaceRig loaded, InitSpacerig_C spawned & logged '$marker', vanilla BP_SpaceRig_Bartender_C intact, 0 crashes!"
}
finally {
    Get-Process 'FSD-Win64-Shipping' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    if (-not $HadSteamAppId -and (Test-Path $DstSteamAppId)) { Remove-Item $DstSteamAppId -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstDwmapi) { Remove-Item $DstDwmapi -Force -ErrorAction SilentlyContinue }
    if (Test-Path $DstUe4ss) { Remove-Item $DstUe4ss -Recurse -Force -ErrorAction SilentlyContinue }
    if ($HadModsPak -and (Test-Path $BackupPak)) {
        Copy-Item $BackupPak $ModsPak -Force
        $restoredHash = (Get-FileHash $ModsPak -Algorithm SHA256).Hash
        if ($restoredHash -ne $BackupHash) {
            Write-Error "CRITICAL: Restored mods_P.pak hash mismatch! Backup kept at $BackupPak"
        } else {
            Remove-Item $BackupPak -Force
            Write-Host 'Restored original mods_P.pak cleanly (SHA256 verified).'
        }
    } elseif (-not $HadModsPak -and (Test-Path $ModsPak)) {
        Remove-Item $ModsPak -Force
        Write-Host 'Removed temporary mods_P.pak.'
    }
}
