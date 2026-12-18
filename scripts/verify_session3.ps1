<#
.SYNOPSIS
  Read-only comprehensive verification suite for Pre-Session 3 (SPEC.md §9.2 & PLAN.md).
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$PyScript = Join-Path $PSScriptRoot 'session3\verify_session3.py'
python $PyScript
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
