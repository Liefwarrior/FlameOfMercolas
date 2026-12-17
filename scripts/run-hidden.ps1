<#
  run-hidden.ps1 -- start a program on its own Windows desktop, so its window
  never lands on yours.

  Every granadad.exe drive opens a real window for its shutter (the Windows
  build has no headless backend), and a dozen shots in a row means a dozen
  windows stealing focus from whatever you're playing. This makes a second
  desktop called "granadad-shots", starts the program there, waits, and
  copies its exit code back. Nothing shows up on your screen. Frames come out
  byte-identical to a normal run.

  Fails closed: if the desktop can't be made, nothing gets launched.

    $env:GRANADAD_CONTENT_DIR = 'C:\repositories\<tree>\content'
    pwsh -NoProfile -File scripts\run-hidden.ps1 -Exe <tree>\dist\granadad.exe `
         -Arguments:'--smoke=0 --hold --screenshot=C:\shots\a.png' -Log C:\shots\a.log

  Use -Arguments: with the colon when the string starts with a dash, or pwsh
  eats it. The program runs from its own folder, stdout and stderr go to -Log,
  and the environment is inherited (so set GRANADAD_CONTENT_DIR first).
  verify-windows.ps1 boots the game once, so run the whole script through
  this too, under pwsh (never Windows PowerShell 5.1).
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [string]$Arguments = '',
    [Parameter(Mandatory = $true)][string]$Log,
    [int]$TimeoutSec = 240
)
$ErrorActionPreference = 'Stop'

if (-not ('GranadadHiddenDesk' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class GranadadHiddenDesk {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct STARTUPINFO {
        public int cb; public string lpReserved; public string lpDesktop; public string lpTitle;
        public int dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
        public short wShowWindow, cbReserved2;
        public IntPtr lpReserved2, hStdInput, hStdOutput, hStdError;
    }
    [StructLayout(LayoutKind.Sequential)]
    public struct PROCESS_INFORMATION { public IntPtr hProcess, hThread; public int dwProcessId, dwThreadId; }
    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr CreateDesktop(string name, IntPtr device, IntPtr devmode, int flags, uint access, IntPtr sa);
    [DllImport("user32.dll", SetLastError = true)]
    public static extern bool CloseDesktop(IntPtr h);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern bool CreateProcess(string app, string cmd, IntPtr pa, IntPtr ta, bool inherit,
        uint flags, IntPtr env, string cwd, ref STARTUPINFO si, out PROCESS_INFORMATION pi);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern uint WaitForSingleObject(IntPtr h, uint ms);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern bool GetExitCodeProcess(IntPtr h, out uint code);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern bool CloseHandle(IntPtr h);
}
'@
}

$exePath = (Resolve-Path -LiteralPath $Exe).Path
$logPath = [System.IO.Path]::GetFullPath($Log)
$logDir = Split-Path -Parent $logPath
if ($logDir -and -not (Test-Path -LiteralPath $logDir)) { New-Item -ItemType Directory -Force -Path $logDir | Out-Null }
$cwd = Split-Path -Parent $exePath

$GENERIC_ALL = [uint32]0x10000000
$CREATE_NO_WINDOW = [uint32]0x08000000
$desk = [GranadadHiddenDesk]::CreateDesktop('granadad-shots', [IntPtr]::Zero, [IntPtr]::Zero, 0, $GENERIC_ALL, [IntPtr]::Zero)
if ($desk -eq [IntPtr]::Zero) {
    throw "run-hidden: could not create the hidden desktop (error $([Runtime.InteropServices.Marshal]::GetLastWin32Error())) -- launching nothing"
}

try {
    $si = New-Object GranadadHiddenDesk+STARTUPINFO
    $si.cb = [Runtime.InteropServices.Marshal]::SizeOf($si)
    $si.lpDesktop = 'granadad-shots'
    $pi = New-Object GranadadHiddenDesk+PROCESS_INFORMATION
    $cmdLine = "cmd.exe /d /c `"`"$exePath`" $Arguments > `"$logPath`" 2>&1`""
    $ok = [GranadadHiddenDesk]::CreateProcess($env:ComSpec, $cmdLine, [IntPtr]::Zero, [IntPtr]::Zero, $false,
        $CREATE_NO_WINDOW, [IntPtr]::Zero, $cwd, [ref]$si, [ref]$pi)
    if (-not $ok) {
        throw "run-hidden: CreateProcess failed (error $([Runtime.InteropServices.Marshal]::GetLastWin32Error()))"
    }
    try {
        $wait = [GranadadHiddenDesk]::WaitForSingleObject($pi.hProcess, [uint32]($TimeoutSec * 1000))
        if ($wait -ne 0) {
            # Timed out: take down cmd.exe and everything it started.
            & taskkill.exe /PID $pi.dwProcessId /T /F | Out-Null
            Write-Output "run-hidden: timed out after $TimeoutSec s, killed the tree"
            exit 124
        }
        $code = [uint32]0
        [void][GranadadHiddenDesk]::GetExitCodeProcess($pi.hProcess, [ref]$code)
        Write-Output "run-hidden: exit=$code log=$logPath"
        exit [int]$code
    } finally {
        [void][GranadadHiddenDesk]::CloseHandle($pi.hThread)
        [void][GranadadHiddenDesk]::CloseHandle($pi.hProcess)
    }
} finally {
    [void][GranadadHiddenDesk]::CloseDesktop($desk)
}
