# Run from the project root after building Planetor.exe. Captures use build/.
$ErrorActionPreference = 'Stop'
function Invoke-PlanetorCapture([string]$options) {
    $app = Start-Process -FilePath '.\Planetor.exe' -ArgumentList "--capture --width 800 $options" -WindowStyle Hidden -PassThru -Wait
    if ($app.ExitCode -ne 0) { throw (Get-Content Planetor.log -Raw) }
}
function Get-PlanetorSceneHash([string[]]$lines) {
    Set-Content -LiteralPath 'build/physics.ini' -Value $lines -Encoding ascii
    Invoke-PlanetorCapture '--scene build/physics.ini'
    return (Get-FileHash -LiteralPath 'build/scene.bmp').Hash
}
# Freeze the same instant, camera, sample pattern and weather in each pair.
Invoke-PlanetorCapture ''
$cases = @{
    3 = @{ roughness='0.22'; wetness='0.9'; repose='27'; driftLoad='2' }
    4 = @{ limbLoad='1.85'; stiffness='2.9' }
    5 = @{ ior='1.59'; gravity='3.7' }
}
foreach ($view in 3,4,5) {
    $lines = (Get-Content "build/view$view.ini") -replace '^clock .*','clock 2.5 1 0'
    $reference = Get-PlanetorSceneHash $lines
    if ((Get-PlanetorSceneHash $lines) -ne $reference) { throw "Non-repeatable view $view" }
    foreach ($pair in $cases[$view].GetEnumerator()) {
        $key = $pair.Key
        $variant = $lines -replace "^$key .*","$key $($pair.Value)"
        if ((Get-PlanetorSceneHash $variant) -eq $reference) { throw "No visible effect for $key" }
        Write-Output "View $view changed with $key"
    }
}
