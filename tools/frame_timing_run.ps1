param(
    [Parameter(Mandatory = $true)][string]$ExePath,
    [Parameter(Mandatory = $true)][string]$TfRoot,
    [Parameter(Mandatory = $true)][string]$DemoPath,
    [Parameter(Mandatory = $true)][string]$OutPrefix,
    [ValidateSet('pacing', 'startup')][string]$Mode = 'pacing',
    [string]$Quality = 'low-memory',
    [switch]$CheckSeek
)

$ErrorActionPreference = 'Stop'
Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class ProbeWindow {
    public delegate bool Visitor(IntPtr window, IntPtr unused);
    [StructLayout(LayoutKind.Sequential)]
    public struct Rect { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool EnumWindows(Visitor visitor, IntPtr unused);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr wnd, out uint pid);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr wnd, StringBuilder name, int size);
    [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr wnd);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr wnd, out Rect rect);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr wnd, uint msg, IntPtr wparam, IntPtr lparam);
    public static IntPtr Find(int pid) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((wnd, unused) => {
            uint owner;
            GetWindowThreadProcessId(wnd, out owner);
            if (owner != pid) return true;
            var name = new StringBuilder(100);
            GetClassName(wnd, name, name.Capacity);
            if (name.ToString() != "TF2DemoNativeRenderer") return true;
            found = wnd;
            return false;
        }, IntPtr.Zero);
        return found;
    }
}
'@

$tracePath = "$OutPrefix.trace"
$iniPath = "$OutPrefix.ini"
$uiIniPath = "$OutPrefix-ui.ini"
$csvPath = "$OutPrefix.csv"
$stdoutPath = "$OutPrefix.stdout"
$stderrPath = "$OutPrefix.stderr"

foreach ($f in @($tracePath, $iniPath, $uiIniPath, $csvPath, $stdoutPath, $stderrPath)) {
    if (Test-Path $f) { Remove-Item $f -Force }
}

$env:TF2_D2D_AUTO_DEMO = $DemoPath
$env:TF2_NATIVE_TRACE = $tracePath
$env:TF2_NATIVE_MEMORY_TRACE = '1'
$argsLine = "--ui-shell-d2d on --audio-disabled --quality $Quality --tf-root `"$TfRoot`" --settings-file `"$iniPath`" --ui-settings-file `"$uiIniPath`" --metrics-file `"$csvPath`""

$process = Start-Process -FilePath $ExePath -ArgumentList $argsLine -WindowStyle Hidden -PassThru -RedirectStandardOutput $stdoutPath -RedirectStandardError $stderrPath

function Test-TracePattern([string]$Pattern) {
    if (!(Test-Path $tracePath)) { return $false }
    try {
        $fs = [System.IO.File]::Open($tracePath, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
        try {
            $sr = New-Object System.IO.StreamReader($fs)
            try {
                while (($line = $sr.ReadLine()) -ne $null) {
                    if ($line -match $Pattern) { return $true }
                }
            } finally {
                $sr.Dispose()
            }
        } finally {
            $fs.Dispose()
        }
    } catch {
        return $false
    }
    return $false
}

function Wait-TracePattern([string]$Pattern, [int]$TimeoutSec) {
    $deadline = (Get-Date).AddSeconds($TimeoutSec)
    while ((Get-Date) -lt $deadline) {
        if ($process.HasExited) { throw "Process exited early ($($process.ExitCode)) waiting for /$Pattern/" }
        if (Test-TracePattern $Pattern) {
            return
        }
        Start-Sleep -Milliseconds 150
    }
    throw "Timed out (${TimeoutSec}s) waiting for trace /$Pattern/ in $tracePath"
}

function Find-MainWindow([int]$TimeoutSec) {
    $deadline = (Get-Date).AddSeconds($TimeoutSec)
    while ((Get-Date) -lt $deadline) {
        $wnd = [ProbeWindow]::Find($process.Id)
        if ($wnd -ne [IntPtr]::Zero) { return $wnd }
        Start-Sleep -Milliseconds 100
    }
    throw "Missing window for pid $($process.Id)"
}

function Send-Key([IntPtr]$Window, [int]$Key) {
    if (![ProbeWindow]::PostMessage($Window, 0x0100, [IntPtr]$Key, [IntPtr]1)) { throw "Cannot send key $Key" }
    $null = [ProbeWindow]::PostMessage($Window, 0x0101, [IntPtr]$Key, [IntPtr]0)
}

function Send-Click([IntPtr]$Window, [int]$X, [int]$Y) {
    $point = [IntPtr](($Y -shl 16) -bor $X)
    $null = [ProbeWindow]::PostMessage($Window, 0x0201, [IntPtr]1, $point)
    $null = [ProbeWindow]::PostMessage($Window, 0x0202, [IntPtr]0, $point)
}

try {
    Wait-TracePattern 'analysis: launcher results ready' 240
    Start-Sleep -Milliseconds 250
    $window = Find-MainWindow 20
    $rect = New-Object ProbeWindow+Rect
    $null = [ProbeWindow]::GetClientRect($window, [ref]$rect)
    $dpi = [ProbeWindow]::GetDpiForWindow($window) / 96.0
    $scale = [Math]::Min($dpi, [Math]::Min($rect.Right / 940.0, $rect.Bottom / 640.0))
    # Click "Play" button in launcher results screen
    Send-Click $window ([int](($rect.Right - 940 * $scale) / 2 + 578 * $scale)) ([int](($rect.Bottom - 640 * $scale) / 2 + 328 * $scale))

    Wait-TracePattern 'perf: firstValidWorldFrame ' 120
    if ($Mode -eq 'startup') {
        Send-Key $window 32
        $deadline = (Get-Date).AddSeconds(15)
        while ((Get-Date) -lt $deadline) {
            if (Test-TracePattern 'perf: firstArmedFrame ') {
                break
            }
            Start-Sleep -Milliseconds 150
        }
        Start-Sleep -Milliseconds 500
    } else {
        # Play briefly, switch players while playing, pause & switch, then seek roundtrip
        Start-Sleep -Milliseconds 500
        Send-Key $window 32
        Start-Sleep -Seconds 3
        $null = [ProbeWindow]::GetClientRect($window, [ref]$rect)
        $dpi = [ProbeWindow]::GetDpiForWindow($window) / 96.0
        foreach ($row in @(0, 2, 4, 6, 8, 2, 6, 0)) {
            Send-Click $window ([int]($rect.Right - 120 * $dpi)) ([int]((85 + 22 * $row) * $dpi))
            Start-Sleep -Milliseconds 500
        }
        # Pause & switch players
        Send-Key $window 32
        Start-Sleep -Milliseconds 300
        foreach ($row in @(2, 4, 6, 0)) {
            Send-Click $window ([int]($rect.Right - 120 * $dpi)) ([int]((85 + 22 * $row) * $dpi))
            Start-Sleep -Milliseconds 500
        }
        # Resume playback
        Send-Key $window 32
        Start-Sleep -Seconds 4
        if ($CheckSeek) {
            Send-Key $window 32
            Start-Sleep -Milliseconds 600
            foreach ($key in @(39, 39, 37, 37)) {
                Send-Key $window $key
                Start-Sleep -Milliseconds 700
            }
        }
    }
    $null = [ProbeWindow]::PostMessage($window, 0x0010, [IntPtr]0, [IntPtr]0)
    if (!$process.WaitForExit(15000)) { throw "Window did not close cleanly" }
    if (!(Test-Path $csvPath)) { throw "Missing metrics csv $csvPath" }
    $rows = @(Import-Csv $csvPath)
    $privatePeak = [math]::Round(($rows.private_bytes | ForEach-Object { [long]$_ } | Measure-Object -Maximum).Maximum / 1MB, 1)
    $workingPeak = [math]::Round(($rows.working_set_bytes | ForEach-Object { [long]$_ } | Measure-Object -Maximum).Maximum / 1MB, 1)
    Write-Output "RUN_DONE out=$OutPrefix rows=$($rows.Count) privatePeakMiB=$privatePeak workingPeakMiB=$workingPeak"
} finally {
    Remove-Item Env:\TF2_D2D_AUTO_DEMO -ErrorAction SilentlyContinue
    Remove-Item Env:\TF2_NATIVE_TRACE -ErrorAction SilentlyContinue
    Remove-Item Env:\TF2_NATIVE_MEMORY_TRACE -ErrorAction SilentlyContinue
    if (!$process.HasExited) { Stop-Process -Id $process.Id -Force }
    $process.Dispose()
}
