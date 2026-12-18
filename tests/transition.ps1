# At a fixed pose, move one LOD boundary by 25 cm and count strong RGB changes.
$ErrorActionPreference='Stop'
New-Item -ItemType Directory -Force build | Out-Null
if(-not ('FrameDelta' -as [type])){
    Add-Type -TypeDefinition @"
public class FrameDelta {
    public static int Count(byte[] a, byte[] b, int threshold){
        if(a.Length != b.Length || a.Length != 1280*720*4+54)
            throw new System.Exception("Unexpected frame size");
        int hits=0;
        for(int i=54;i<a.Length;i+=4)
            for(int c=0;c<3;c++)
                if(System.Math.Abs(a[i+c]-b[i+c])>=threshold){hits++;break;}
        return hits;
    }
}
"@
}
function Get-LodFrame([string]$key,[double]$value){
    $setting=$value.ToString([Globalization.CultureInfo]::InvariantCulture)
    ((Get-Content Examples/Grove.ini) -replace "^$key .*","$key $setting") | Set-Content build/lod-check.ini -Encoding ascii
    $app=Start-Process -FilePath '.\Planetor.exe' -ArgumentList '--capture --width 1280 --scene build/lod-check.ini' -WindowStyle Hidden -PassThru -Wait
    if($app.ExitCode -ne 0){throw (Get-Content Planetor.log -Raw)}
    return ,([IO.File]::ReadAllBytes((Resolve-Path build/scene.bmp).Path))
}
foreach($key in 'macroRange','nearTrees'){
    $value=if($key -eq 'macroRange'){16.0}else{48.0}
    $before=Get-LodFrame $key $value
    for($i=0;$i -lt 4;$i++){
        $after=Get-LodFrame $key ($value+.25)
        $pixels=[FrameDelta]::Count($before,$after,24)
        Write-Output "$key $value to $($value+.25) m   $pixels pixels changed by 24 or more"
        $value+=.25
        $before=$after
    }
}
