<#
.SYNOPSIS
  End-to-end verification of Session 4 core framework (v0.3.0) in the real Deep Rock Galactic client:
  InitSpacerig_C -> BP_DGR_GameManager_C (singleton) -> BP_DGR_PlayerBridge_C -> BP_DGR_ClientIdSave
  (PlayerKey registration) + hiding all Lloyd visual components while preserving vanilla Abyss Bar.
#>
[CmdletBinding()]
param(
    [string]$DRGRoot = 'C:\Program Files (x86)\Steam\steamapps\common\Deep Rock Galactic',
    [string]$PakPath = '',
    [int]$TimeoutSeconds = 95
)

$ErrorActionPreference = 'Stop'
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not $PakPath) { $PakPath = Join-Path $RepoRoot 'dist\DGR_Session4_P.pak' }
$MintExe = Join-Path $RepoRoot 'tools\mint\drg_mod_integration.exe'
$RepakExe = Join-Path $RepoRoot 'tools\repak\repak.exe'
$Ue4ssSrc = Join-Path $RepoRoot 'tools\ue4ss\extracted'

$BinDir = Join-Path $DRGRoot 'FSD\Binaries\Win64'
$BasePak = Join-Path $DRGRoot 'FSD\Content\Paks\FSD-WindowsNoEditor.pak'
$ModsPak = Join-Path $DRGRoot 'FSD\Content\Paks\mods_P.pak'
$FsdExe = Join-Path $BinDir 'FSD-Win64-Shipping.exe'
$CrashesDir = Join-Path $DRGRoot 'FSD\Saved\Crashes'
$OutLogCopy = Join-Path $RepoRoot 'dist\drg_session4_core.log'

if (-not (Test-Path $PakPath)) { throw "Session 4 pak not found: $PakPath" }
if (-not (Test-Path $MintExe)) { throw "MINT CLI not found: $MintExe" }
if (-not (Test-Path $FsdExe)) { throw "DRG binary not found: $FsdExe" }
if (-not (Test-Path $Ue4ssSrc)) { throw "UE4SS observer not found: $Ue4ssSrc" }
if (-not (Get-Process steam -ErrorAction SilentlyContinue)) {
    throw 'Steam is not running. Start Steam first and re-run verify_session4_core_drg.ps1.'
}

# Static regression check: verify bHideLloydVisuals has CPF_Net + CPF_RepNotify + OnRep_bHideLloydVisuals inside the cooked pak
$UAssetGuiExe = Join-Path $RepoRoot 'tools\UAssetGUI\UAssetGUI.exe'
$MetaTmp = Join-Path $env:TEMP ("dgr_s4_meta_{0}" -f (Get-Date -Format 'yyyyMMdd_HHmmss'))
try {
    New-Item -ItemType Directory -Force -Path $MetaTmp | Out-Null
    & $RepakExe unpack -i "FSD/Content/DGR_Mod/Core/BP_DGR_GameManager.*" -o $MetaTmp $PakPath | Out-Null
    $gmUasset = Join-Path $MetaTmp 'FSD\Content\DGR_Mod\Core\BP_DGR_GameManager.uasset'
    $gmJson = Join-Path $MetaTmp 'BP_DGR_GameManager.json'
    Start-Process -FilePath $UAssetGuiExe -ArgumentList 'tojson', $gmUasset, $gmJson, 'VER_UE4_27' -Wait -WindowStyle Hidden
    $gmData = Get-Content $gmJson -Raw | ConvertFrom-Json
    $hideProp = $null
    foreach ($exp in $gmData.Exports) {
        if ($exp.LoadedProperties) {
            foreach ($p in $exp.LoadedProperties) {
                if ($p.Name -eq 'bHideLloydVisuals') { $hideProp = $p; break }
            }
        }
    }
    if (-not $hideProp) { throw 'bHideLloydVisuals property not found in cooked BP_DGR_GameManager.uasset' }
    if (($hideProp.PropertyFlags -notmatch 'CPF_Net') -or ($hideProp.PropertyFlags -notmatch 'CPF_RepNotify') -or ($hideProp.RepNotifyFunc -ne 'OnRep_bHideLloydVisuals')) {
        throw "bHideLloydVisuals replication metadata invalid: Flags=$($hideProp.PropertyFlags) RepNotifyFunc=$($hideProp.RepNotifyFunc)"
    }
    Write-Host "Verified cooked BP_DGR_GameManager.bHideLloydVisuals: Flags=$($hideProp.PropertyFlags) RepNotifyFunc=$($hideProp.RepNotifyFunc)"
}
finally {
    if (Test-Path $MetaTmp) { Remove-Item $MetaTmp -Recurse -Force -ErrorAction SilentlyContinue }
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
    Write-Host "=== Integrating $PakPath via MINT CLI ==="
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $mintOut = & $MintExe integrate -f $BasePak -m $PakPath 2>&1
    $mintExit = $LASTEXITCODE
    $ErrorActionPreference = $prevEap
    $mintOut | ForEach-Object { Write-Host $_ }
    if ($mintExit -ne 0) { throw "MINT integrate failed with exit code $mintExit" }

    Copy-Item (Join-Path $Ue4ssSrc 'dwmapi.dll') $DstDwmapi -Force
    Copy-Item (Join-Path $Ue4ssSrc 'ue4ss') $DstUe4ss -Recurse -Force
    $probeModDir = Join-Path $DstUe4ss 'Mods\DGRSession4CoreObserver\Scripts'
    New-Item -ItemType Directory -Force -Path $probeModDir | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $DstUe4ss 'Mods\DGRSession4CoreObserver\enabled.txt'), '', $utf8NoBom)

    $luaCode = @'
print("[DGR_S4_OBS] Ready\n")

local function inspectSpaceRig(tag)
    local inits = FindAllOf("InitSpacerig_C")
    local gms = FindAllOf("BP_DGR_GameManager_C")
    local bridges = FindAllOf("BP_DGR_PlayerBridge_C")
    local bars = FindAllOf("BP_SpaceRig_Bartender_C")
    local boxes = FindAllOf("BP_DrinksBox_C")

    print(string.format("[DGR_S4_OBS] %s InitSpacerig=%d GameManager=%d PlayerBridge=%d Bartender=%d DrinksBox=%d\n",
        tag,
        inits and #inits or 0,
        gms and #gms or 0,
        bridges and #bridges or 0,
        bars and #bars or 0,
        boxes and #boxes or 0))

    if gms and #gms >= 1 then
        local gm = gms[1]
        local ok, cnt = pcall(function() return gm.LloydHiddenCount end)
        print(string.format("[DGR_S4_OBS] %s GM.LloydHiddenCount=%s\n", tag, ok and tostring(cnt) or "err"))
    end

    if bars and #bars >= 1 then
        local bar = bars[1]
        local lloydNames = {
            "BartenderMesh", "Hat_Anniversary", "Hat_BeachParty", "Hat_Easter",
            "Hat_Halloween_Witch", "Hat_LunarFestival", "Hat_Oktoberfest", "Hat_Xmas",
            "SM_XmasCapStandalone", "SK_Moustache_Rig_A_003", "SupporterParticleSystem",
            "Cable1", "Cable2", "Cable3", "Cable1End", "Cable2End", "Cable3End"
        }
        local hiddenOk = 0
        local visibleFail = 0
        for _, cname in ipairs(lloydNames) do
            local ok, comp = pcall(function() return bar[cname] end)
            if ok and comp and comp:IsValid() then
                local okH, isHid = pcall(function() return comp.bHiddenInGame end)
                local okV, isVis = pcall(function() return comp.bVisible end)
                if (okH and isHid) or (okV and not isVis) then
                    hiddenOk = hiddenOk + 1
                else
                    visibleFail = visibleFail + 1
                    print(string.format("[DGR_S4_OBS] %s LLOYD_STILL_VISIBLE: %s (hid=%s vis=%s)\n",
                        tag, cname, tostring(isHid), tostring(isVis)))
                end
            end
        end
        local okMenu, menuMesh = pcall(function() return bar.Mesh_Menu end)
        local menuIntact = false
        if okMenu and menuMesh and menuMesh:IsValid() then
            local okH, isHid = pcall(function() return menuMesh.bHiddenInGame end)
            menuIntact = (okH and not isHid)
        end
        print(string.format("[DGR_S4_OBS] %s LloydComponents hiddenOk=%d visibleFail=%d menuIntact=%s\n",
            tag, hiddenOk, visibleFail, tostring(menuIntact)))
    end
end

RegisterHook("/Script/Engine.PlayerController:ClientRestart", function(self, NewPawn)
    local world = self:get():GetWorld()
    local wname = world and world:GetFullName() or "nil"
    print(string.format("[DGR_S4_OBS] ClientRestart World=%s\n", wname))
    if string.find(wname, "LVL_SpaceRig") then
        ExecuteWithDelay(4000, function()
            inspectSpaceRig("PostDelay4s")
        end)
    end
end)

RegisterHook("/Script/Engine.KismetSystemLibrary:PrintString", function(Context, WorldContext, InString)
    local s = InString:get():ToString()
    print(string.format("[DGR_S4_OBS] PrintString: %s\n", s))
end)
'@
    [System.IO.File]::WriteAllText((Join-Path $probeModDir 'main.lua'), $luaCode, $utf8NoBom)

    if (-not $HadSteamAppId) {
        [System.IO.File]::WriteAllText($DstSteamAppId, '548430', $utf8NoBom)
    }
    if (Test-Path $OutLogCopy) { Remove-Item $OutLogCopy -Force }

    Write-Host '=== Launching FSD-Win64-Shipping.exe (-nohmd -disablemodding) ==='
    $DrgProc = Start-Process -FilePath $FsdExe -WorkingDirectory $BinDir -ArgumentList '-nohmd','-disablemodding','-ResX=800','-ResY=600','-windowed','-nosound' -PassThru

    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class Win32KeySenderS4 {
    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
}
'@ -ErrorAction SilentlyContinue

    $WM_KEYDOWN = [uint32]0x0100
    $WM_KEYUP   = [uint32]0x0101
    $VK_SPACE   = [IntPtr]0x20

    $ueLog = Join-Path $DstUe4ss 'UE4SS.log'
    $done = $false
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

            if ($txt -match 'PostDelay4s LloydComponents hiddenOk=') {
                $done = $true
                break
            }

            if ($skipAttempts -lt 5 -and ($txt -match 'StartingScreen - No Invite') -and ($txt -notmatch 'LVL_SpaceRig') -and (((Get-Date) - $lastSkipSentAt).TotalSeconds -ge 4)) {
                $DrgProc.Refresh()
                $hwnd = $DrgProc.MainWindowHandle
                if ($hwnd -ne [IntPtr]::Zero) {
                    $skipAttempts++
                    $lastSkipSentAt = Get-Date
                    Write-Host "Detected LVL_StartingScreen ready (attempt $skipAttempts) — sending Space..."
                    [void][Win32KeySenderS4]::PostMessage($hwnd, $WM_KEYDOWN, $VK_SPACE, [IntPtr]::Zero)
                    Start-Sleep -Milliseconds 120
                    [void][Win32KeySenderS4]::PostMessage($hwnd, $WM_KEYUP, $VK_SPACE, [IntPtr]::Zero)
                }
            }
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

    if (-not (Test-Path $ueLog)) { throw "Observer log not created at $ueLog" }
    Copy-Item $ueLog $OutLogCopy -Force
    Write-Host "=== Observer log lines ($OutLogCopy) ==="
    Select-String -Path $OutLogCopy -Pattern 'DGR_S4_OBS|DGR_MOD' | ForEach-Object { Write-Host $_.Line }

    if (Test-Path $CrashesDir) {
        $newCrashes = Get-ChildItem $CrashesDir -Directory | Where-Object {
            $_.LastWriteTime -gt $StartTime -and (Test-Path (Join-Path $_.FullName 'CrashContext.runtime-xml'))
        }
        if ($newCrashes) {
            throw "DRG generated crash dump(s): $($newCrashes.Name -join ', ')"
        }
    }

    $logText = Get-Content $OutLogCopy -Raw
    if (-not $done) { throw 'Timed out waiting for PostDelay4s inspection in LVL_SpaceRig.' }
    if ($logText -notmatch 'PostDelay4s InitSpacerig=[1-9]\d* GameManager=1 PlayerBridge=[1-9]\d* Bartender=1 DrinksBox=4') {
        throw 'Core actor counts did not match expected (InitSpacerig>=1, GameManager=1, PlayerBridge>=1, Bartender=1, DrinksBox=4).'
    }
    if ($logText -notmatch '\[DGR_MOD\] Registered PlayerKey=.+_[0-9A-Fa-f]{32}') {
        throw 'PlayerKey registration via BP_DGR_ClientIdSave + Server_RegisterClientId not confirmed.'
    }
    if ($logText -notmatch 'PostDelay4s LloydComponents hiddenOk=17 visibleFail=0 menuIntact=true') {
        throw 'Lloyd visual hiding verification failed (expected hiddenOk=17 visibleFail=0 menuIntact=true).'
    }

    Write-Host 'DRG_SESSION4_CORE_VERIFY_PASS: InitSpacerig=OK, GameManager=1, PlayerBridge>=1, PlayerKey=registered, LloydHidden=17/17, MenuIntact=true, DrinksBox=4, Crashes=0!'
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
