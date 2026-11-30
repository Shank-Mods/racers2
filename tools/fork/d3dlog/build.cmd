@echo off
rem Builds d3d8.dll (the d3dlog proxy) with the project's VC6 toolchain.
rem Usage: build.cmd [output folder]   (default: build\d3dlog under the repository)
setlocal
set HERE=%~dp0
set ROOT=%HERE%..\..\..
set VC=%ROOT%\.tools\msvc6-sp5\VC98
set OUT=%~1
if "%OUT%"=="" set OUT=%ROOT%\build\d3dlog
if not exist "%OUT%" mkdir "%OUT%"
set PATH=%VC%\Bin;%ROOT%\.tools\msvc6-sp5\Common\MSDev98\Bin;%PATH%
set INCLUDE=%ROOT%\.tools\directx8-sdk-mirror\include;%VC%\Include
set LIB=%VC%\Lib
pushd "%HERE%"
cl /nologo /O2 /MT /W3 /LD /Fo"%OUT%\d3dlog.obj" /Fe"%OUT%\d3d8.dll" d3dlog.c /link /DEF:d3d8.def user32.lib kernel32.lib
popd
