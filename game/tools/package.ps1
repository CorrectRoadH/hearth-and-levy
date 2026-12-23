#Requires -Version 5.1
<#
.SYNOPSIS
Package a tested Windows x64 Release without rebuilding or publishing it.
.DESCRIPTION
Runs package.cmake, which also makes the Linux package.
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
$from = (Get-Item -LiteralPath $Build).FullName.TrimEnd('\')
if ((Split-Path -Leaf $from) -eq 'Release') { $from = Split-Path -Parent (Split-Path -Parent $from) }
$to = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output).TrimEnd('\')
& cmake -D "Build=$from" -D "Output=$to" -P (Join-Path $PSScriptRoot 'package.cmake')
if ($LASTEXITCODE) { throw 'Packaging failed.' }
