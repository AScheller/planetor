# Hold the camera, frame time, seed and all other settings constant.
$ErrorActionPreference='Stop'
New-Item -ItemType Directory -Force build | Out-Null
function Get-SeasonFrame([string]$scene,[string]$parameter,[string]$value){
    $rows=Get-Content "Examples/$scene.ini"
    if($parameter){$rows=$rows -replace "^$parameter .*","$parameter $value"}
    $rows | Set-Content build/season-check.ini -Encoding ascii
    $app=Start-Process -FilePath '.\Planetor.exe' -ArgumentList '--capture --width 960 --scene build/season-check.ini' -WindowStyle Hidden -PassThru -Wait
    if($app.ExitCode -ne 0){throw (Get-Content Planetor.log -Raw)}
    return (Get-FileHash build/scene.bmp).Hash
}
foreach($example in 'Autumn','Winter','Outcrop'){
    $baseline=Get-SeasonFrame $example
    $settings=switch($example){
        Autumn { @{startDay=14;startUTC=3;tilt=0;broadleaf=0;leafSize=.55;crownSpread=.7;shrubCover=0} }
        Winter { @{leafFall=0;seasonHeat=.2} }
        Outcrop { @{slabMix=1;stoneRound=1;stoneBreak=0;bedSpacing=1;stoneMoss=0;chipSize=0;stoneBurial=.32;outcropGain=0} }
    }
    foreach($key in $settings.Keys){
        if($baseline -eq (Get-SeasonFrame $example $key $settings[$key])){throw "No visible effect for $key"}
        Write-Output "$example changed with $key"
    }
}
