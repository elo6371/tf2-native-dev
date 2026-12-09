# settings-panel-drive.ps1 -- open the product's owned settings dialog with the
# real Ctrl+, hotkey, click named checkboxes, and close it.
#
# WHY POSTED MESSAGES AND A SYNTHESISED MODIFIER
#   The claim under test is the product's own hotkey path (WM_KEYDOWN ->
#   isSettingsPanelOpenHotkey -> openSettingsPanel) and its own checkbox path
#   (BM_CLICK -> WM_COMMAND -> applyCheckboxToggle -> saveSettings). PostMessage
#   to the product's window exercises exactly those; no parallel test API is
#   added. PostMessage does NOT update the target thread's key state, so
#   GetKeyState(VK_CONTROL) would read 0 for a posted Ctrl+, and the chord would
#   arrive as a bare comma. AttachThreadInput + SetKeyboardState publishes the
#   modifier in the shared input state before the key is posted and keeps it down
#   until the dialog exists (the product queues keys while its load phase blocks
#   the pump). The previous state is restored and the threads detached after.
#
# OUTPUT (key=value, one per line, ASCII)
#   drive.found / drive.pid / drive.hwnd / drive.dialog / drive.dialogMs
#   drive.clicked / drive.click.<id> / drive.closed / drive.elapsedMs
#   DRIVE=PASS or DRIVE=FAIL reason=...
param(
  [string]$ProcessName = "tf2_demo_native",
  [Parameter(Mandatory = $true)][string]$CommandLineMatch,
  [Parameter(Mandatory = $true)][string]$Out,
  [string]$Controls = "",
  [int]$TimeoutSeconds = 150,
  [int]$SettleMs = 4000,
  [int]$ClickGapMs = 300,
  [switch]$OpenViaMenuCommand,
  [switch]$EscapeClose,
  [switch]$QuitMain
)

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using System.Text;

public static class SettingsPanelDrive {
  public delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr lParam);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", SetLastError = true)] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
  [DllImport("user32.dll", SetLastError = true)] public static extern IntPtr SendMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
  [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
  [DllImport("user32.dll", SetLastError = true)] public static extern bool AttachThreadInput(uint a, uint b, bool f);
  [DllImport("user32.dll")] public static extern bool GetKeyboardState(byte[] s);
  [DllImport("user32.dll")] public static extern bool SetKeyboardState(byte[] s);

  public const uint WM_KEYDOWN = 0x0100, WM_KEYUP = 0x0101, WM_CLOSE = 0x0010;
  public const uint WM_COMMAND = 0x0111;
  public const int SettingsCommand = 4141;
  public const uint BM_CLICK = 0x00F5, BM_GETCHECK = 0x00F0;
  public const int VK_CONTROL = 0x11, VK_OEM_COMMA = 0xBC, VK_ESCAPE = 0x1B;

  public static IntPtr FindMainWindow(uint pid) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, l) => {
      uint p; GetWindowThreadProcessId(h, out p);
      if (p == pid) {
        var cls = new StringBuilder(128); GetClassName(h, cls, 128);
        if (cls.ToString() == "TF2DemoNativeRenderer") { found = h; return false; }
      }
      return true;
    }, IntPtr.Zero);
    return found;
  }

  public static IntPtr FindDialog(uint pid) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, l) => {
      uint p; GetWindowThreadProcessId(h, out p);
      if (p == pid) {
        var cls = new StringBuilder(128); GetClassName(h, cls, 128);
        if (cls.ToString() == "TF2DemoPlayerSettingsDialog") { found = h; return false; }
      }
      return true;
    }, IntPtr.Zero);
    return found;
  }

  private static uint selfTid, targetTid;
  private static bool attached, held;
  private static byte[] saved;

  public static bool AttachCtrl(IntPtr hWnd) {
    uint pid; targetTid = GetWindowThreadProcessId(hWnd, out pid);
    selfTid = GetCurrentThreadId();
    if (targetTid == 0 || targetTid == selfTid) { return false; }
    attached = AttachThreadInput(selfTid, targetTid, true);
    if (!attached) { return false; }
    saved = new byte[256];
    if (!GetKeyboardState(saved)) { Release(); return false; }
    byte[] working = (byte[])saved.Clone();
    working[VK_CONTROL] = 0x80;
    if (!SetKeyboardState(working)) { Release(); return false; }
    held = true;
    return true;
  }

  public static bool ModifierVisible() {
    byte[] st = new byte[256];
    if (!GetKeyboardState(st)) { return false; }
    return (st[VK_CONTROL] & 0x80) != 0;
  }

  public static void Release() {
    if (held && saved != null) { SetKeyboardState(saved); }
    held = false; saved = null;
    if (attached) { AttachThreadInput(selfTid, targetTid, false); }
    attached = false;
  }
}
"@

$start = [Environment]::TickCount
$deadline = (Get-Date).AddSeconds($TimeoutSeconds)
$lines = New-Object System.Collections.Generic.List[string]

# The process is pinned by a command-line fragment unique to this run (its own
# --capture-frame path). A run that died before the helper started matches
# nothing and fails here instead of driving a foreign product.
$proc = $null
$needle = $CommandLineMatch.Replace([char]92, [char]47)
while ((Get-Date) -lt $deadline) {
  $match = Get-CimInstance Win32_Process -Filter "Name='$ProcessName.exe'" -ErrorAction SilentlyContinue |
    Where-Object { $_.CommandLine -and $_.CommandLine.Replace([char]92, [char]47).Contains($needle) } |
    Select-Object -First 1
  if ($match) {
    $proc = Get-Process -Id $match.ProcessId -ErrorAction SilentlyContinue
    if ($proc) { break }
  }
  Start-Sleep -Milliseconds 200
}
if (-not $proc) {
  $lines.Add("DRIVE=FAIL reason=process-not-found match=$CommandLineMatch")
  $lines | Set-Content -Path $Out -Encoding ASCII
  exit 2
}
$lines.Add("drive.found=1")
$lines.Add("drive.pid=$($proc.Id)")

$hwnd = [IntPtr]::Zero
while ((Get-Date) -lt $deadline) {
  if ($proc.HasExited) { break }
  $hwnd = [SettingsPanelDrive]::FindMainWindow([uint32]$proc.Id)
  if ($hwnd -ne [IntPtr]::Zero) { break }
  Start-Sleep -Milliseconds 100
}
if ($hwnd -eq [IntPtr]::Zero) {
  $lines.Add("DRIVE=FAIL reason=no-main-window")
  $lines | Set-Content -Path $Out -Encoding ASCII
  exit 1
}
$lines.Add("drive.hwnd=$($hwnd.ToInt64())")

# The window is created before the load phase finishes; posting into a pump that
# is not running yet just queues the key, which is why the modifier is held until
# the dialog proves the key was dispatched.
if ($SettleMs -gt 0) { Start-Sleep -Milliseconds $SettleMs }
if (-not $proc.HasExited -and $OpenViaMenuCommand) {
  [void][SettingsPanelDrive]::PostMessage($hwnd, [SettingsPanelDrive]::WM_COMMAND,
    [IntPtr][SettingsPanelDrive]::SettingsCommand, [IntPtr]::Zero)
} elseif (-not $proc.HasExited) {
  $modsOk = [SettingsPanelDrive]::AttachCtrl($hwnd)
  $lines.Add("drive.ctrlAttached=$(if ($modsOk) { 1 } else { 0 })")
  [void][SettingsPanelDrive]::PostMessage($hwnd, [SettingsPanelDrive]::WM_KEYDOWN,
    [IntPtr][SettingsPanelDrive]::VK_OEM_COMMA, [IntPtr]1)
  Start-Sleep -Milliseconds 60
  [void][SettingsPanelDrive]::PostMessage($hwnd, [SettingsPanelDrive]::WM_KEYUP,
    [IntPtr][SettingsPanelDrive]::VK_OEM_COMMA, [IntPtr]1)
}

$dialog = [IntPtr]::Zero
while ((Get-Date) -lt $deadline) {
  if ($proc.HasExited) { break }
  $dialog = [SettingsPanelDrive]::FindDialog([uint32]$proc.Id)
  if ($dialog -ne [IntPtr]::Zero) { break }
  Start-Sleep -Milliseconds 100
}
if ($dialog -eq [IntPtr]::Zero) {
  $lines.Add("DRIVE=FAIL reason=no-dialog")
  $lines | Set-Content -Path $Out -Encoding ASCII
  [SettingsPanelDrive]::Release()
  if ($QuitMain -and -not $proc.HasExited) {
    [void][SettingsPanelDrive]::PostMessage($hwnd, [SettingsPanelDrive]::WM_CLOSE,
      [IntPtr]::Zero, [IntPtr]::Zero)
  }
  exit 1
}
$lines.Add("drive.dialog=$($dialog.ToInt64())")
$lines.Add("drive.dialogMs=$([Environment]::TickCount - $start)")
[SettingsPanelDrive]::Release()

$clicked = 0
foreach ($token in $Controls.Split(",")) {
  if ($token.Trim() -eq "") { continue }
  $id = 0
  if (-not [int]::TryParse($token.Trim(), [ref]$id)) {
    $lines.Add("DRIVE=FAIL reason=bad-control token=$token")
    $lines | Set-Content -Path $Out -Encoding ASCII
    exit 2
  }
  $btn = [SettingsPanelDrive]::GetDlgItem($dialog, $id)
  if ($btn -eq [IntPtr]::Zero) {
    $lines.Add("DRIVE=FAIL reason=control-not-found id=$id")
    $lines | Set-Content -Path $Out -Encoding ASCII
    exit 1
  }
  [void][SettingsPanelDrive]::SendMessage($btn, [SettingsPanelDrive]::BM_CLICK, [IntPtr]::Zero, [IntPtr]::Zero)
  $check = [SettingsPanelDrive]::SendMessage($btn, [SettingsPanelDrive]::BM_GETCHECK, [IntPtr]::Zero, [IntPtr]::Zero)
  $lines.Add("drive.click.$id=$($check.ToInt64())")
  ++$clicked
  if ($ClickGapMs -gt 0) { Start-Sleep -Milliseconds $ClickGapMs }
}
$lines.Add("drive.clicked=$clicked")

# Close through the dialog's own Close button so the WM_COMMAND path is the one
# the user takes; -EscapeClose posts Esc instead so the product's real modal
# pump (IsDialogMessage -> WM_COMMAND IDCANCEL) is the path under test. Fall
# back to WM_CLOSE only if the control is missing.
if ($EscapeClose) {
  [void][SettingsPanelDrive]::PostMessage($dialog, [SettingsPanelDrive]::WM_KEYDOWN,
    [IntPtr][SettingsPanelDrive]::VK_ESCAPE, [IntPtr]1)
  Start-Sleep -Milliseconds 60
  [void][SettingsPanelDrive]::PostMessage($dialog, [SettingsPanelDrive]::WM_KEYUP,
    [IntPtr][SettingsPanelDrive]::VK_ESCAPE, [IntPtr]1)
  $lines.Add("drive.escape=1")
} else {
  $close = [SettingsPanelDrive]::GetDlgItem($dialog, 4405)
  if ($close -ne [IntPtr]::Zero) {
    [void][SettingsPanelDrive]::SendMessage($close, [SettingsPanelDrive]::BM_CLICK, [IntPtr]::Zero, [IntPtr]::Zero)
  } else {
    [void][SettingsPanelDrive]::PostMessage($dialog, [SettingsPanelDrive]::WM_CLOSE, [IntPtr]::Zero, [IntPtr]::Zero)
  }
}

$closed = 0
while ((Get-Date) -lt $deadline) {
  if ($proc.HasExited -or -not [SettingsPanelDrive]::IsWindow($dialog)) { $closed = 1; break }
  Start-Sleep -Milliseconds 100
}
$lines.Add("drive.closed=$closed")
$lines.Add("drive.elapsedMs=$([Environment]::TickCount - $start)")
if ($closed -ne 1) {
  $lines.Add("DRIVE=FAIL reason=dialog-not-closed")
  $lines | Set-Content -Path $Out -Encoding ASCII
  exit 1
}

# Optional: close the product's main window as well, so a run whose only claim is
# the toggle side effect does not have to play the whole demo to exit.
if ($QuitMain -and -not $proc.HasExited) {
  [void][SettingsPanelDrive]::PostMessage($hwnd, [SettingsPanelDrive]::WM_CLOSE, [IntPtr]::Zero, [IntPtr]::Zero)
  $lines.Add("drive.quitMain=1")
}

$lines.Add("DRIVE=PASS")
$lines | Set-Content -Path $Out -Encoding ASCII
exit 0
