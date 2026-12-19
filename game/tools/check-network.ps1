#Requires -Version 5.1
<#
.SYNOPSIS
Run the native LAN tests as separate host and guest processes on TCP loopback.
.EXAMPLE
.\game\tools\check-network.ps1 -Build .\build
#>
[CmdletBinding()]
param([Parameter(Mandatory)][string] $Build)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$buildPath = (Get-Item -LiteralPath $Build).FullName
$bin = Join-Path $buildPath 'bin\Release'
$logs = Join-Path $buildPath ('network-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $logs | Out-Null
Write-Output "Host and guest logs in $logs"

function Test-GameConnection([string] $Program, [string] $Scenario = '') {
    $exe = (Get-Item -LiteralPath (Join-Path $bin "test_$Program.exe")).FullName
    $prefix = if ($Scenario) { "$Program-$($Scenario.TrimStart('-'))" } else { $Program }
    $hostLog = Join-Path $logs "$prefix-host.log"
    $hostErrors = Join-Path $logs "$prefix-host.err"
    $guestLog = Join-Path $logs "$prefix-guest.log"
    $guestErrors = Join-Path $logs "$prefix-guest.err"

    # Let Windows assign a free port. Wait for this host's handshake instead
    # of probing the socket, which would consume the guest's connection.
    $server = Start-Process -FilePath $exe -ArgumentList "$Scenario host 0".Trim() -PassThru -WindowStyle Hidden -WorkingDirectory $bin -RedirectStandardOutput $hostLog -RedirectStandardError $hostErrors
    $client = $null
    try {
        $timer = [Diagnostics.Stopwatch]::StartNew()
        do {
            if ($server.HasExited -or $timer.Elapsed.TotalSeconds -gt 12) {
                throw "Could not start $prefix host"
            }
            Start-Sleep -Milliseconds 50
            $line = Get-Content -LiteralPath $hostLog -First 1
        } until ($line -match '^LISTENING ([1-9][0-9]{0,4})$')
        $port = [int]$Matches[1]
        $client = Start-Process -FilePath $exe -ArgumentList "$Scenario guest $port".Trim() -PassThru -WindowStyle Hidden -WorkingDirectory $bin -RedirectStandardOutput $guestLog -RedirectStandardError $guestErrors
        if (!$server.WaitForExit(120000) -or !$client.WaitForExit(120000)) {
            throw "Timed out during $prefix"
        }
        if ($server.ExitCode -or $client.ExitCode) {
            throw "$prefix failed with host exit $($server.ExitCode) and guest exit $($client.ExitCode)"
        }
        Write-Output "Passed $prefix on 127.0.0.1 port $port"
    } catch {
        foreach ($path in $hostErrors, $guestErrors) {
            if (Test-Path -LiteralPath $path) { Get-Content -LiteralPath $path -Tail 8 }
        }
        throw
    } finally {
        foreach ($child in $client, $server) {
            if ($null -eq $child) { continue }
            if (!$child.HasExited) { $child.Kill(); $child.WaitForExit() }
            $child.Dispose()
        }
    }
}

Test-GameConnection town_network
Test-GameConnection civic_network
foreach ($case in 'melee', 'bow', 'shield', 'death') { Test-GameConnection encounter $case }
Test-GameConnection raid
Test-GameConnection raid '--direct'
Test-GameConnection war_network
Test-GameConnection war_network '--settle'
