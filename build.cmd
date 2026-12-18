@echo off
setlocal
cd /d "%~dp0"
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "DEV=%%i"
if not defined DEV exit /b 1
call "%DEV%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul || exit /b 1
if not exist build mkdir build
if /I "%1"=="materials" (
    if not exist Materials mkdir Materials
    for %%f in (build\scans\*.jpg) do ffmpeg -y -v error -i "%%f" -f rawvideo -pix_fmt rgba "build\scans\%%~nf.rgba" || exit /b 1
    cl /nologo /std:c++20 /utf-8 /EHsc /O2 /MT /Fo:build\ /Fe:build\pack.exe src\pack.cpp || exit /b 1
    build\pack.exe || exit /b 1
    exit /b 0
)
if /I "%1"=="test" (
    cl /nologo /std:c++20 /utf-8 /EHsc /O2 /fp:precise /MT /Fo:build\ /Fe:build\world_tests.exe tests\world.cpp || exit /b 1
    build\world_tests.exe || exit /b 1
    exit /b 0
)
cl /nologo /std:c++20 /utf-8 /EHsc /O2 /fp:precise /W4 /wd4244 /wd4305 /wd4267 /MT /Fo:build\ /Fe:Planetor.exe src\main.cpp /link /SUBSYSTEM:WINDOWS d3d12.lib dxgi.lib d3dcompiler.lib user32.lib gdi32.lib shell32.lib || exit /b 1
