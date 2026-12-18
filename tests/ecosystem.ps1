# Run in the Planetor directory. The age clock is separately tested by --self-test.
$ErrorActionPreference='Stop'
New-Item -Path build -ItemType Directory -Force | Out-Null
function Get-EcosystemFrame([string[]]$settings) {
    Set-Content build/ecosystem.ini -Value $settings -Encoding ascii
    $app=Start-Process -FilePath '.\Planetor.exe' -ArgumentList '--capture --width 800 --scene build/ecosystem.ini' -WindowStyle Hidden -PassThru -Wait
    if($app.ExitCode -ne 0){throw (Get-Content Planetor.log -Raw)}
    return (Get-FileHash build/scene.bmp).Hash
}
function Test-ParameterSet([string[]]$scene,[hashtable]$values) {
    $reference=Get-EcosystemFrame $scene
    if((Get-EcosystemFrame $scene) -ne $reference){throw 'Non-repeatable scene'}
    foreach($key in $values.Keys){
        $test=$scene -replace "^$key .*","$key $($values[$key])"
        if((Get-EcosystemFrame $test) -eq $reference){throw "No visible effect for $key"}
        Write-Output "Image changed with $key"
    }
}
Test-ParameterSet (Get-Content Examples/Watershed.ini) @{
    rainfall=4; stormSteps=6; infiltration='0.5'; evaporation='0.31'
    erodibility='0.13'; carry='0.34'; settling='0.1'; incision=0
}
$forest=(Get-Content Examples/Regrowth.ini) -replace '^standAge .*','standAge 64'
Test-ParameterSet $forest @{
    standAge=10; growthRate='0.7'; fertility='0.61'; competition='1.49'
    shadeTolerance='0.19'; phototropism='1.82'
}
Test-ParameterSet ($forest -replace '^rainfall .*','rainfall 2') @{droughtTolerance='0.95'}
