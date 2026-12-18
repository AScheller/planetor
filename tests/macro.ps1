# Exercise all eight macro parameters with fixed solar time, pose and seed.
$ErrorActionPreference='Stop'
New-Item -ItemType Directory -Force build | Out-Null
function Get-MacroFrame([string]$scene,[string]$key,[string]$value){
    $rows=Get-Content "Examples/$scene.ini"
    if($key){$rows=$rows -replace "^$key .*","$key $value"}
    $rows | Set-Content build/macro-check.ini -Encoding ascii
    $app=Start-Process -FilePath '.\Planetor.exe' -ArgumentList '--capture --width 960 --scene build/macro-check.ini' -WindowStyle Hidden -PassThru -Wait
    if($app.ExitCode -ne 0){throw (Get-Content Planetor.log -Raw)}
    return (Get-FileHash build/scene.bmp).Hash
}
foreach($example in 'Bark','Granite','Undergrowth','Duff'){
    $baseline=Get-MacroFrame $example
    if($baseline -ne (Get-MacroFrame $example)){throw "Unstable frame in $example"}
    $settings=switch($example){
        Bark { @{clearance=3;barkScale=1.8;macroRange=5} }
        Granite { @{scanWeight=0;detailDepth=0} }
        Undergrowth { @{bladeLength=.61;veinGain=0} }
        Duff { @{floorDebris=0} }
    }
    foreach($key in $settings.Keys){
        if($baseline -eq (Get-MacroFrame $example $key $settings[$key])){throw "No visible effect for $key"}
        Write-Output "$example changed with $key"
    }
}
