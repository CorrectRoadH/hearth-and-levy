# Stream native RGBA frames to FFmpeg. No temporary uncompressed footage on disk.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$out = Join-Path $root 'captures'
New-Item -ItemType Directory -Path $out -Force | Out-Null
function Start-CaptureProcess([string] $file, [string] $arguments, [bool] $encode) {
    $process = New-Object System.Diagnostics.Process
    $process.StartInfo.FileName = $file
    $process.StartInfo.WorkingDirectory = $root
    $process.StartInfo.Arguments = $arguments
    $process.StartInfo.UseShellExecute = $false
    $process.StartInfo.CreateNoWindow = $true
    $process.StartInfo.RedirectStandardInput = $encode
    $process.StartInfo.RedirectStandardOutput = !$encode
    [void]$process.Start()
    return $process
}

$encoder = Start-CaptureProcess (Get-Command ffmpeg.exe).Source '-hide_banner -loglevel error -y -f rawvideo -pixel_format rgba -video_size 2560x1440 -framerate 60 -i pipe:0 -an -sn -dn -c:v libx264 -preset veryfast -crf 15 -pix_fmt yuv420p -vf scale=out_color_matrix=bt709 -colorspace bt709 -color_primaries bt709 -color_trc bt709 -movflags +faststart captures/Battle-1440p60.mp4' $true
try {
    foreach ($shot in @(
        '--each 12288 --heading 0 --time 0 --frames 210 --spp 12',
        '--each 2048 --heading 1 --zoom 27 --time 1.05 --at 0 -5 --travel 0 2.8 --frames 186 --spp 20',
        '--each 256 --heading 0 --zoom 10 --time 2.3 --at 0 1 --travel 0 -0.87 --frames 186 --spp 32',
        '--each 36 --heading 1 --zoom 5.3 --time 3.5 --at 0 -1 --travel 0 .46 --frames 300 --spp 40',
        '--each 2048 --heading 7 --zoom 43 --time 13 --at 0 -4 --travel 0 2.3 --frames 198 --spp 24'
    )) {
        $game = Start-CaptureProcess (Join-Path $root 'build\bin\Release\HearthAndLevy.exe') "--size 2560 1440 --no-hud --video - $shot" $false
        try { $game.StandardOutput.BaseStream.CopyTo($encoder.StandardInput.BaseStream) }
        finally { $game.StandardOutput.Close(); $game.WaitForExit() }
        if ($game.ExitCode -ne 0) { throw "Capture failed for $shot" }
    }
}
finally { $encoder.StandardInput.Close(); $encoder.WaitForExit() }
if ($encoder.ExitCode -ne 0) { throw 'Encoding failed' }
Get-Item -LiteralPath (Join-Path $out 'Battle-1440p60.mp4')
