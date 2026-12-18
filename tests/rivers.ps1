# Run in the Planetor directory. Keep the same seed, time, and camera.
$ErrorActionPreference='Stop'
function Invoke-RiverFrame([string]$options) {
    $app=Start-Process -FilePath '.\Planetor.exe' -ArgumentList "--capture --width 960 $options" -WindowStyle Hidden -PassThru -Wait
    if($app.ExitCode -ne 0){throw (Get-Content Planetor.log -Raw)}
}
function Test-RiverSetting([int]$view,[string]$key,[string]$value){
    $ini=Get-Content "build/view$view.ini"
    $ini | Set-Content build/river-test.ini -Encoding ascii
    Invoke-RiverFrame '--scene build/river-test.ini'
    $baseline=(Get-FileHash build/scene.bmp).Hash
    if(!(Select-String -Path Planetor.log -Pattern 'loaded  outlets')){throw 'New process did not read the saved graph'}
    $ini -replace "^$key .*","$key $value" | Set-Content build/river-test.ini -Encoding ascii
    Invoke-RiverFrame '--scene build/river-test.ini'
    if((Get-FileHash build/scene.bmp).Hash -eq $baseline){throw "No visible effect for $key"}
    Write-Output "View $view changed with $key"
}
Invoke-RiverFrame '--rivers'
Test-RiverSetting 6 'riverWidth' '0.5'
Test-RiverSetting 7 'lakeSize' '0'
Test-RiverSetting 8 'rootRange' '0'
