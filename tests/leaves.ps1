# Exercise all eight leaf parameters with fixed solar time, pose and seed.
$ErrorActionPreference='Stop'
New-Item -ItemType Directory -Force build | Out-Null
function Get-LeafFrame([string]$scene,[string]$key,[string]$value){
    $rows=Get-Content "Examples/$scene.ini"
    if($key){$rows=$rows -replace "^$key .*","$key $value"}
    $rows | Set-Content build/leaf-check.ini -Encoding ascii
    $app=Start-Process -FilePath '.\Planetor.exe' -ArgumentList '--capture --width 960 --scene build/leaf-check.ini' -WindowStyle Hidden -PassThru -Wait
    if($app.ExitCode -ne 0){throw (Get-Content Planetor.log -Raw)}
    return (Get-FileHash build/scene.bmp).Hash
}
foreach($example in 'LeafLight','FernBank','Approach'){
    $baseline=Get-LeafFrame $example
    if($baseline -ne (Get-LeafFrame $example)){throw "Unstable frame in $example"}
    $settings=switch($example){
        LeafLight { @{leafBend=0;leafTwist=0;leafMargin=0;leafPigment=0;transmission=0;waxLayer=0;leafShadow=0} }
        FernBank { @{leafBend=0;leafMargin=0;veinGain=0} }
        Approach { @{lodBlend=.4;nearTrees=100;macroRange=6} }
    }
    foreach($key in $settings.Keys){
        if($baseline -eq (Get-LeafFrame $example $key $settings[$key])){throw "No visible effect for $key"}
        Write-Output "$example changed with $key"
    }
}


