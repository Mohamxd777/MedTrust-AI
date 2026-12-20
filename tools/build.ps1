param(
    [ValidateSet('MediTrustBand', 'OLED_Diagnostic', 'Sensor_Diagnostic', 'Motor_Voltage_Test')]
    [string]$Sketch = 'MediTrustBand',
    [switch]$Upload,
    [string]$Port,
    [string]$Cli,
    [string]$Config,
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $Cli) {
    $found = Get-Command arduino-cli -ErrorAction SilentlyContinue
    if ($found) { $Cli = $found.Source }
    else { $Cli = Join-Path $env:LOCALAPPDATA 'Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe' }
}
if (-not (Test-Path -LiteralPath $Cli)) { throw "Arduino CLI not found: $Cli" }
if (-not $Config) {
    $candidate = Join-Path $env:USERPROFILE '.arduinoIDE\arduino-cli.yaml'
    if (Test-Path -LiteralPath $candidate) { $Config = $candidate }
}
$common = @()
if ($Config) { $common += @('--config-file', $Config) }
$sketchPath = Join-Path $repoRoot $Sketch
$buildPath = Join-Path (Join-Path $repoRoot 'build') $Sketch
& $Cli @common compile --fqbn esp32:esp32:esp32 --build-path $buildPath $sketchPath
if ($LASTEXITCODE -ne 0) { throw 'Firmware compilation failed; nothing was uploaded.' }
if ($Upload) {
    if (-not $Port) {
        $ports = @(& $Python -c "from serial.tools import list_ports; print('\n'.join(p.device for p in list_ports.comports() if p.vid==0x10C4 and p.pid==0xEA60))")
        if ($LASTEXITCODE -ne 0) { throw 'Port enumeration failed; install requirements.txt or pass -Port.' }
        $ports = @($ports | Where-Object { $_ -and $_.Trim() })
        if ($ports.Count -ne 1) { throw 'Expected one ESP32 CP210x USB port. Reconnect it or pass -Port COMxx.' }
        $Port = $ports[0].Trim()
    }
    & $Cli @common upload --fqbn 'esp32:esp32:esp32:UploadSpeed=115200' --port $Port --input-dir $buildPath $sketchPath
    if ($LASTEXITCODE -ne 0) { throw 'Upload failed; the previous firmware may have been interrupted.' }
}
