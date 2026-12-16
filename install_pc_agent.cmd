@echo off
setlocal
if /i "%~1"=="uninstall" goto uninstall

net session >nul 2>&1
if errorlevel 1 (
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)

set "DIR=%ProgramData%\WOLBotAgent"
if not exist "%DIR%" mkdir "%DIR%"

powershell -NoProfile -Command "$t=[IO.File]::ReadAllText('%~f0'); $i=$t.LastIndexOf('#---PS1---'); if($i -lt 0){ exit 1 }; $s=$t.Substring($i+10).TrimStart(); [IO.File]::WriteAllText('%DIR%\agent.ps1',$s,(New-Object Text.UTF8Encoding($false)))"
if errorlevel 1 (
  echo Failed to write agent file to %DIR%.
  pause
  exit /b 1
)

schtasks /Create /TN "WOLBotAgent" /TR "powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"%DIR%\agent.ps1\"" /SC ONSTART /RU SYSTEM /RL HIGHEST /F >nul
if errorlevel 1 (
  echo Failed to create scheduled task WOLBotAgent.
  pause
  exit /b 1
)

netsh advfirewall firewall delete rule name="WOLBotAgent UDP" >nul 2>&1
netsh advfirewall firewall add rule name="WOLBotAgent UDP" dir=in action=allow protocol=UDP localport=8766 profile=any >nul

schtasks /End /TN "WOLBotAgent" >nul 2>&1
schtasks /Run /TN "WOLBotAgent" >nul

echo.
echo WOLBotAgent installed and started.
echo It listens on UDP port 8766 and handles shutdown/reboot by MAC address.
echo Log file: %DIR%\agent.log
echo To remove: run this file with the argument uninstall
echo.
pause
exit /b 0

:uninstall
net session >nul 2>&1
if errorlevel 1 (
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -ArgumentList 'uninstall' -Verb RunAs"
  exit /b
)
schtasks /End /TN "WOLBotAgent" >nul 2>&1
schtasks /Delete /TN "WOLBotAgent" /F >nul 2>&1
netsh advfirewall firewall delete rule name="WOLBotAgent UDP" >nul 2>&1
if exist "%ProgramData%\WOLBotAgent" rmdir /s /q "%ProgramData%\WOLBotAgent"
echo WOLBotAgent removed.
pause
exit /b 0

#---PS1---
$ErrorActionPreference = 'Stop'
$Token = 'wolbot-agent-key'
$Port = 8766
$Dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$Log = Join-Path $Dir 'agent.log'

function Write-Log([string]$msg) {
  $line = (Get-Date -Format 'yyyy-MM-dd HH:mm:ss') + ' ' + $msg
  try { Add-Content -Path $Log -Value $line -Encoding UTF8 } catch {}
}

Write-Log "Agent starting, UDP port $Port"
$udp = New-Object System.Net.Sockets.UdpClient
$udp.Client.SetSocketOption([System.Net.Sockets.SocketOptionLevel]::Socket, [System.Net.Sockets.SocketOptionName]::ReuseAddress, $true)
$udp.Client.Bind((New-Object System.Net.IPEndPoint([System.Net.IPAddress]::Any, $Port)))
Write-Log "Agent started"

while ($true) {
  try {
    $ep = New-Object System.Net.IPEndPoint([System.Net.IPAddress]::Any, 0)
    $data = $udp.Receive([ref]$ep)
    $text = [System.Text.Encoding]::ASCII.GetString($data).Trim()
    $parts = $text -split '\s+'
    if ($parts.Count -lt 4 -or $parts[0] -ne 'WOLBOT1') { continue }
    $action = $parts[1].ToUpper()
    $mac = ($parts[2] -replace '[:-]', '').ToUpper()
    $tok = $parts[3]
    if ($tok -ne $Token) { Write-Log "Rejected: bad token from $($ep.Address)"; continue }
    if ($action -ne 'SHUTDOWN' -and $action -ne 'REBOOT' -and $action -ne 'STATUS') { continue }
    $mine = @()
    try {
      $mine = Get-NetAdapter -ErrorAction SilentlyContinue | ForEach-Object { ($_.MacAddress -replace '-', '').ToUpper() }
    } catch {}
    if ($mine -notcontains $mac) { Write-Log "Ignored: MAC $mac is not on this PC"; continue }
    if ($action -eq 'STATUS') {
      $up = 0
      try { $up = [int]((Get-Date) - (Get-CimInstance Win32_OperatingSystem).LastBootUpTime).TotalMinutes } catch {}
      $reply = [System.Text.Encoding]::ASCII.GetBytes("OK STATUS $up")
      [void]$udp.Send($reply, $reply.Length, $ep)
      continue
    }
    $reply = [System.Text.Encoding]::ASCII.GetBytes("OK $action")
    [void]$udp.Send($reply, $reply.Length, $ep)
    Write-Log "$action accepted from $($ep.Address), exec in 1s"
    Start-Sleep -Milliseconds 1000
    if ($action -eq 'SHUTDOWN') {
      & shutdown.exe /s /t 0
    } else {
      & shutdown.exe /r /t 0
    }
  } catch {
    Write-Log ("Error: " + $_.Exception.Message)
    Start-Sleep -Milliseconds 500
  }
}
