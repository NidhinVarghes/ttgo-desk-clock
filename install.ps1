# Desk clock installer for Windows: flashes the clock and stores your eduroam login on it.
#   irm https://raw.githubusercontent.com/NidhinVarghes/ttgo-desk-clock/main/install.ps1 | iex
# The password goes only over the USB cable to the clock; it is not sent anywhere else.
& {
$ErrorActionPreference = 'Stop'
$Repo = 'NidhinVarghes/ttgo-desk-clock'; $Branch = 'main'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$ProgressPreference = 'SilentlyContinue'
$work = Join-Path $env:TEMP ('desk-clock-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Force $work | Out-Null
function Say($t) { Write-Host "`n$t" -ForegroundColor Yellow }
function Fail($t) { Write-Host "`n$t" -ForegroundColor Red; Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue; throw 'stopped' }
function Get-ClockPorts {
  Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match '\(COM\d+\)' -and $_.Name -match 'CP210|CH34|CH91|USB.?Serial|USB-SERIAL|UART' } |
    ForEach-Object { [void]($_.Name -match '\((COM\d+)\)'); [pscustomobject]@{ Port = $Matches[1]; Name = $_.Name } }
}
function ToHex($s) { if (-not $s) { return '' }; -join ([Text.Encoding]::UTF8.GetBytes($s) | ForEach-Object { $_.ToString('x2') }) }

Say '1/4  Plug the clock into this computer (USB cable that carries data).'
$ports = @()
for ($i = 0; $i -lt 45 -and $ports.Count -eq 0; $i++) { $ports = @(Get-ClockPorts); if ($ports.Count -eq 0) { Start-Sleep 2 } }
if ($ports.Count -eq 0) { Start-Process 'https://www.wch-ic.com/downloads/CH343SER_ZIP.html'; Fail 'No clock found. Try another USB cable (many only carry power). Otherwise install the driver from the page that just opened (unzip, run the setup, INSTALL) and run this again.' }
$port = $ports[0].Port
if ($ports.Count -gt 1) {
  for ($i = 0; $i -lt $ports.Count; $i++) { Write-Host "  $($i+1)) $($ports[$i].Name)" }
  $port = $ports[[int](Read-Host 'Which one is the clock?') - 1].Port
}
Write-Host "Clock on $port"

Say '2/4  Your login (stored only on the clock)'
$user = Read-Host 'eduroam username (e.g. name@uos.de)'
while ($true) {
  $p1 = [Net.NetworkCredential]::new('', (Read-Host 'eduroam password' -AsSecureString)).Password
  $p2 = [Net.NetworkCredential]::new('', (Read-Host 'password again  ' -AsSecureString)).Password
  if ($p1 -and $p1 -eq $p2) { break }; Write-Host 'Not the same (or empty), please again.'
}
$p2 = $null
$topic = Read-Host 'ntfy topic for notifications (Enter = none)'
$splash = Read-Host 'word on the start screen (Enter = CLOCK)'

Say '3/4  Downloading and installing the firmware (about 1 minute)'
$rel = Invoke-RestMethod 'https://api.github.com/repos/espressif/esptool/releases/latest' -Headers @{ 'User-Agent' = 'desk-clock' }
$asset = $rel.assets | Where-Object { $_.name -like '*windows-amd64.zip' } | Select-Object -First 1
if (-not $asset) { Fail 'Could not find the esptool download.' }
Invoke-WebRequest $asset.browser_download_url -OutFile "$work\esptool.zip" -UseBasicParsing
Expand-Archive "$work\esptool.zip" "$work\esptool" -Force
$esptool = (Get-ChildItem "$work\esptool" -Recurse -Filter esptool.exe | Select-Object -First 1).FullName
Invoke-WebRequest "https://raw.githubusercontent.com/$Repo/$Branch/desk_clock_firmware.bin" -OutFile "$work\fw.bin" -UseBasicParsing
& $esptool --chip esp32 --port $port --baud 921600 write-flash 0x0 "$work\fw.bin"
if ($LASTEXITCODE -ne 0) {
  Write-Host 'Retrying slower. If it fails again: hold the LEFT button on the clock while it starts.'
  & $esptool --chip esp32 --port $port --baud 115200 write-flash 0x0 "$work\fw.bin"
  if ($LASTEXITCODE -ne 0) { Fail 'Flashing failed.' }
}

Say '4/4  Sending your login to the clock'
$line = "CFG1 edu|$(ToHex $user)||$(ToHex $p1)|$(ToHex $topic)|$(ToHex $splash)`n"
$p1 = $null
Start-Sleep 2
$sp = New-Object System.IO.Ports.SerialPort $port, 115200, 'None', 8, 'One'
$sp.DtrEnable = $false; $sp.RtsEnable = $false
$sp.Open()
$got = ''; $ok = $false
for ($i = 0; $i -lt 20 -and -not $ok; $i++) {
  $sp.Write($line); Start-Sleep -Milliseconds 1500
  $got += $sp.ReadExisting()
  if ($got -match 'CFG-OK') { $ok = $true }
  elseif ($got -match '(CFG-ERR \w+)') { $sp.Close(); Fail "The clock refused the login: $($Matches[1])" }
}
$sp.Close(); $line = $null
Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
if (-not $ok) { Fail 'The clock did not answer. Unplug it, plug it in again and run this again.' }
Say 'Done. The clock restarts and joins eduroam. From now on it connects by itself whenever it has power.'
Write-Host 'After a password change: run the same command again.'
}
