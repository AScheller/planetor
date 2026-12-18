# All renders use a fixed simulation time. Run from the project directory.
$ErrorActionPreference='Stop'
New-Item -ItemType Directory -Force build | Out-Null
function Get-WeatherFrame([string]$scene,[string]$parameter,[string]$value){
    $rows=Get-Content "Examples/$scene.ini"
    if($parameter){$rows=$rows -replace "^$parameter .*","$parameter $value"}
    $rows | Set-Content build/weather-check.ini -Encoding ascii
    $app=Start-Process -FilePath '.\Planetor.exe' -ArgumentList '--capture --width 960 --scene build/weather-check.ini' -WindowStyle Hidden -PassThru -Wait
    if($app.ExitCode -ne 0){throw (Get-Content Planetor.log -Raw)}
    return (Get-FileHash build/scene.bmp).Hash
}
foreach($example in 'Rain','Snowfall','Thaw','Highwater'){
    $baseline=Get-WeatherFrame $example
    $settings=switch($example){
        Rain      { @{dropDensity=0;condense=0;evapRate=0} }
        Snowfall  { @{dropDensity=0;airTemp=29;precipRate=0} }
        Thaw      { @{meltRate=0} }
        Highwater { @{levelGain=0;riverLag=2} }
    }
    foreach($key in $settings.Keys){
        if($baseline -eq (Get-WeatherFrame $example $key $settings[$key])){throw "No visible effect for $key"}
        Write-Output "$example changed with $key"
    }
}
