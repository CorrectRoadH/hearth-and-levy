#Requires -Version 5.1
<#
.SYNOPSIS
Package a tested Windows x64 Release without rebuilding or publishing it.
.EXAMPLE
.\game\tools\package.ps1 -Build .\build -Output ..\release-candidate
.PARAMETER Build
CMake build directory containing bin\Release, or bin\Release itself.
.PARAMETER Output
New directory for the playable folder, ZIP archive and archive checksum.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateNotNullOrEmpty()][string] $Build,
    [Parameter(Mandatory)][ValidateNotNullOrEmpty()][string] $Output
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem

function Assert-ReleaseImage([string] $Path) {
    $reader = [System.IO.BinaryReader]::new([System.IO.File]::OpenRead($Path))
    try {
        if ($reader.ReadUInt16() -ne 0x5a4d) { throw "Invalid Windows image $Path" }
        $reader.BaseStream.Position = 0x3c
        $reader.BaseStream.Position = $reader.ReadUInt32()
        if ($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne 0x8664) {
            throw "Expected an AMD64 Windows image at $Path"
        }
    } finally {
        $reader.Dispose()
    }
}

$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$bin = (Get-Item -LiteralPath $Build).FullName
if ((Split-Path -Leaf $bin) -ne 'Release') { $bin = Join-Path $bin 'bin\Release' }
$destination = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
if (Test-Path -LiteralPath $destination) { throw "Choose a new output directory. $destination already exists." }

# Allowlist the inputs. The build tree can contain tests, captures and other tools.
$inputsToShip = [ordered]@{}
foreach ($name in 'battle.exe', 'iso.dll', 'treegen.dll') {
    $path = Join-Path $bin $name
    Assert-ReleaseImage $path
    $inputsToShip[$name] = $path
}
foreach ($name in 'atelier.pack', 'company.pack', 'equipment.pack', 'grips.pack', 'settlement.pack', 'inventory.rgba') {
    $path = Join-Path $bin "art\$name"
    $source = Join-Path $root "game\art\$name"
    if ((Get-FileHash -LiteralPath $path).Hash -ne (Get-FileHash -LiteralPath $source).Hash) {
        throw "Stale runtime art $name. Rebuild the battle target before packaging."
    }
    $inputsToShip["art/$name"] = $path
}
foreach ($name in 'Lobby.cmd', 'Muster.cmd', 'Frontier.cmd', 'README.txt') {
    $inputsToShip[$name] = Join-Path $PSScriptRoot "launchers\$name"
}
$inputsToShip['licences/iso-battle.txt'] = Join-Path $root 'LICENSE'
$inputsToShip['licences/engine.txt'] = Join-Path $root 'engine\LICENSE'
$inputsToShip['licences/treegen.txt'] = Join-Path $root 'treegen\LICENSE'
$inputsToShip['licences/garments.txt'] = Join-Path $root 'game\tools\art\people\fitting\LICENSE'
foreach ($path in $inputsToShip.Values) {
    if ((Get-Item -LiteralPath $path).Length -eq 0) { throw "Empty packaging input $path" }
}

$folder = Join-Path $destination 'iso-battle'
$archive = Join-Path $destination 'iso-battle-win64.zip'
$utf8 = [System.Text.UTF8Encoding]::new($false)
New-Item -ItemType Directory -Path $destination | Out-Null
$hashes = @{}
$manifest = foreach ($item in $inputsToShip.GetEnumerator()) {
    $file = Join-Path $folder $item.Key
    [void][System.IO.Directory]::CreateDirectory([System.IO.Path]::GetDirectoryName($file))
    if ($item.Key.EndsWith('.cmd')) {
        # The repository checks out LF text. Windows command files use CRLF.
        $content = [System.IO.File]::ReadAllText($item.Value).Replace([string][char]13, '')
        [System.IO.File]::WriteAllText($file, $content.Replace([string][char]10, [Environment]::NewLine), $utf8)
    } else {
        [System.IO.File]::Copy($item.Value, $file)
    }
    $hashes[$item.Key] = (Get-FileHash -LiteralPath $file).Hash
    '{0}  {1}' -f $hashes[$item.Key].ToLowerInvariant(), $item.Key
}
$manifestFile = Join-Path $folder 'SHA256SUMS.txt'
[System.IO.File]::WriteAllLines($manifestFile, [string[]] $manifest, $utf8)
$hashes['SHA256SUMS.txt'] = (Get-FileHash -LiteralPath $manifestFile).Hash

# Write portable slash-separated names and verify the bytes read back from the ZIP.
$zip = [System.IO.Compression.ZipFile]::Open($archive, 'Create')
try {
    foreach ($name in ($hashes.Keys | Sort-Object)) {
        $source = Join-Path $folder $name
        [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $source, "iso-battle/$name")
    }
} finally {
    $zip.Dispose()
}
$zip = [System.IO.Compression.ZipFile]::OpenRead($archive)
try {
    if ($zip.Entries.Count -ne $hashes.Count) { throw 'Unexpected archive contents' }
    $bytes = 0L
    foreach ($name in $hashes.Keys) {
        $entry = $zip.GetEntry("iso-battle/$name")
        if (!$entry) { throw "Missing ZIP entry $name" }
        $stream = $entry.Open()
        try {
            if ((Get-FileHash -InputStream $stream).Hash -ne $hashes[$name]) {
                throw "Checksum mismatch for $name"
            }
            $bytes += $entry.Length
        } finally {
            $stream.Dispose()
        }
    }
} finally {
    $zip.Dispose()
}

$digest = (Get-FileHash -LiteralPath $archive).Hash.ToLowerInvariant()
[System.IO.File]::WriteAllLines("$archive.sha256", [string[]] @("$digest  iso-battle-win64.zip"), $utf8)
[pscustomobject]@{
    Folder = $folder
    Files = $hashes.Count
    Bytes = $bytes
    Archive = $archive
    ArchiveBytes = (Get-Item -LiteralPath $archive).Length
    SHA256 = $digest
}
