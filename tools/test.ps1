param(
    [string]$Compiler,
    [string]$SensorLibrarySource
)
$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $Compiler) {
    $found = Get-Command g++ -ErrorAction SilentlyContinue
    if ($found) { $Compiler = $found.Source }
    else { $Compiler = 'C:\msys64\ucrt64\bin\g++.exe' }
}
if (-not (Test-Path -LiteralPath $Compiler)) { throw "C++ compiler not found: $Compiler" }
if (-not $SensorLibrarySource) {
    $SensorLibrarySource = Join-Path $env:USERPROFILE 'Documents\Arduino\libraries\SparkFun_MAX3010x_Pulse_and_Proximity_Sensor_Library\src'
}
$referenceSource = Join-Path $SensorLibrarySource 'spo2_algorithm.cpp'
if (-not (Test-Path -LiteralPath $referenceSource)) { throw "Installed reference algorithm not found: $referenceSource" }
$testsDir = Join-Path $repoRoot 'tests'
$buildDir = Join-Path $repoRoot 'build\tests'
New-Item -ItemType Directory -Path $buildDir -Force | Out-Null
$report = [System.Collections.Generic.List[string]]::new()
$report.Add('Software verification: ' + (Get-Date -Format o))
$report.Add('These are software tests, not human measurement accuracy validation.')
$cases = @(
    @{ Name = 'heart_rate_reading_test'; Reference = $false },
    @{ Name = 'optical_vitals_test'; Reference = $false },
    @{ Name = 'optical_signal_quality_test'; Reference = $false },
    @{ Name = 'reference_optical_algorithm_test'; Reference = $true },
    @{ Name = 'replay_optical_capture'; Reference = $true }
)
foreach ($case in $cases) {
    $source = Join-Path $testsDir ($case.Name + '.cpp')
    $exe = Join-Path $buildDir ($case.Name + '.exe')
    $arguments = @('-std=c++11', '-Wall', '-Wextra', '-I', (Join-Path $testsDir 'stubs'))
    if ($case.Reference) { $arguments += @('-I', $SensorLibrarySource) }
    $arguments += $source
    if ($case.Reference) { $arguments += $referenceSource }
    $arguments += @('-o', $exe)
    & $Compiler @arguments
    if ($LASTEXITCODE -ne 0) { throw ('Compile failed: ' + $case.Name) }
    if ($case.Name -eq 'replay_optical_capture') {
        foreach ($capture in @('sensor_finger_100hz.txt', 'sensor_second_finger_gain_test.txt')) {
            $capturePath = Join-Path $repoRoot ('diagnostics\' + $capture)
            $output = & $exe $capturePath
            if ($LASTEXITCODE -ne 0) { throw ('Replay failed: ' + $capture) }
            $report.Add('REPLAY ' + $capture)
            foreach ($line in $output) { Write-Output $line; $report.Add([string]$line) }
        }
    } else {
        $output = & $exe
        if ($LASTEXITCODE -ne 0) { throw ('Test failed: ' + $case.Name) }
        $report.Add('PASS ' + $case.Name)
        foreach ($line in $output) { Write-Output $line; $report.Add([string]$line) }
    }
}
$reportPath = Join-Path $repoRoot 'diagnostics\software_test_results.txt'
[System.IO.File]::WriteAllLines($reportPath, $report, [System.Text.UTF8Encoding]::new($false))
Write-Output ('All software tests passed. Report: ' + $reportPath)
