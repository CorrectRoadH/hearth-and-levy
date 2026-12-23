#Requires -Version 5.1
<#
.SYNOPSIS
Build all art into a separate directory and verify editable-scene round trips.
.PARAMETER BlenderCLI
Path to the BlenderCLI distribution's blender.exe.
.PARAMETER FromScenes
Export the existing editable files instead of generating scenes from code.
.PARAMETER Apply
Replace tracked output only after verifying the model packs, inventory and crest.
#>
[CmdletBinding()]
param(
  [Parameter(Mandatory)][string] $BlenderCLI,
  [string] $Output = (Join-Path $PSScriptRoot '..\..\build-art'),
  [switch] $FromScenes,
  [switch] $Apply
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$cli = (Get-Command $BlenderCLI -CommandType Application).Source
$tools = Join-Path $PSScriptRoot 'art'
$source = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\art')).Path
$target = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
if (Test-Path -LiteralPath $target) { throw "Choose a new output directory. $target already exists." }
$names = 'company', 'equipment', 'settlement', 'atelier', 'grips'
$scenes = Join-Path $source 'blender'
$roundTrip = $target
if (!$FromScenes) {
    & $cli (Join-Path $tools 'bake.py') $target
    if ($LASTEXITCODE) { throw 'Scene generation failed.' }
    $scenes = Join-Path $target 'blender'
    $roundTrip = Join-Path $target 'check'
}
$inputs = foreach ($name in $names) { Join-Path $scenes "$name.blend" }
# Validate generated scenes against the matching ordered mesh contract.
# A fresh bake may add a mesh before the checked-in manifest is updated.
$manifests = Join-Path (Split-Path -Parent $scenes) 'manifests'
& $cli (Join-Path $tools 'repack.py') $roundTrip @inputs --manifests $manifests
if ($LASTEXITCODE) { throw 'Cannot re-export all five scenes.' }
foreach ($name in $names) {
    $pack = Join-Path $target "runtime\$name.pack"
    if ((Get-Item -LiteralPath $pack).Length -lt 16) { throw "Empty pack $name" }
    if (!$FromScenes) {
        $other = Join-Path $roundTrip "runtime\$name.pack"
        if ((Get-FileHash -LiteralPath $pack).Hash -ne (Get-FileHash -LiteralPath $other).Hash) {
            throw "Re-export differs from generator for $name"
        }
    }
}
& $cli (Join-Path $tools 'inventory.py') (Join-Path $target 'runtime') $scenes
if ($LASTEXITCODE) { throw 'Inventory rendering failed.' }
$atlas = Join-Path $target 'runtime\inventory.rgba'
if ((Get-Item -LiteralPath $atlas).Length -ne 15095808) { throw 'Unexpected inventory atlas dimensions.' }
$crestArgs = @('--output', $target)
if ($FromScenes) { $crestArgs += @('--source', (Join-Path $scenes 'crest.blend')) }
& $cli (Join-Path $tools 'crest.py') @crestArgs
if ($LASTEXITCODE) { throw 'Crest rendering failed.' }
& $cli (Join-Path $tools 'crest_pixels.py') --source (Join-Path $target 'brand\crest.png') --output (Join-Path $target 'runtime\crest.rgba')
if ($LASTEXITCODE) { throw 'Crest conversion failed.' }
$crestFiles = 'blender\crest.blend', 'brand\crest.png', 'brand\crest.ico', 'runtime\crest.rgba'
foreach ($path in $crestFiles) {
    if ((Get-Item -LiteralPath (Join-Path $target $path)).Length -lt 16) { throw "Empty file $path" }
}
if ($Apply) {
    foreach ($path in $crestFiles) {
        if ($FromScenes -and $path.StartsWith('blender')) { continue }
        Copy-Item -LiteralPath (Join-Path $target $path) -Destination (Join-Path $source $path) -Force
    }
    foreach ($name in $names) {
        foreach ($path in "runtime\$name.pack", "manifests\$name.json", "blender\$name.blend") {
            if ($FromScenes -and $path.StartsWith('blender')) { continue }
            Copy-Item -LiteralPath (Join-Path $target $path) -Destination (Join-Path $source $path) -Force
        }
    }
    Copy-Item -LiteralPath $atlas -Destination (Join-Path $source 'runtime') -Force
}
Write-Output "Verified five model packs, the inventory atlas and the crest in $target"
