@echo off
rem Resultado: dist\LightWallpapers.exe. Con "compilar rapido" no se recompilan las escenas.
setlocal
if not defined SALIDA set SALIDA=dist\LightWallpapers.exe
cd /d "%~dp0"
set VSCMD_SKIP_SENDTELEMETRY=1
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set VS=%%i
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul || exit /b 1
if not exist build\gen mkdir build\gen
if not exist dist mkdir dist
if /i "%1"=="rapido" goto programa
for %%s in (pantalla_vs ondas_vs cosmos_fondo_vs cosmos_vs esfera_vs lluvia_vs musica_vs capa_vs particulas_vs emisor_vs objeto_vs figuras_vs solido_vs suelo_vs) do fxc /nologo /T vs_4_0 /O3 /Qstrip_debug /Qstrip_reflect /Vn g_%%s /Fh build\gen\%%s.h shaders\%%s.hlsl >nul || exit /b 1
for %%s in (video_ps ondas_fondo_ps punto_ps cosmos_fondo_ps cosmos_galaxia_ps aurora_ps esfera_fondo_ps lluvia_fondo_ps musica_ps difuso_ps velo_ps capa_ps fondo_ps degradado_ps particulas_ps efecto_ps forma_ps emisor_ps objeto_ps mezcla_ps retoque_ps figuras_ps solido_ps cielo_ps suelo_ps) do fxc /nologo /T ps_4_0 /O3 /Qstrip_debug /Qstrip_reflect /Vn g_%%s /Fh build\gen\%%s.h shaders\%%s.hlsl >nul || exit /b 1
fxc /nologo /T vs_4_0 /O3 /D SOMBRA /Qstrip_debug /Qstrip_reflect /Vn g_sombra_vs /Fh build\gen\sombra_vs.h shaders\solido_vs.hlsl >nul || exit /b 1
fxc /nologo /T vs_4_0 /O3 /D HUESOS /Qstrip_debug /Qstrip_reflect /Vn g_solido_huesos_vs /Fh build\gen\solido_huesos_vs.h shaders\solido_vs.hlsl >nul || exit /b 1
fxc /nologo /T vs_4_0 /O3 /D HUESOS /D SOMBRA /Qstrip_debug /Qstrip_reflect /Vn g_sombra_huesos_vs /Fh build\gen\sombra_huesos_vs.h shaders\solido_vs.hlsl >nul || exit /b 1
fxc /nologo /T ps_4_0 /O3 /D AMPLIA /Qstrip_debug /Qstrip_reflect /Vn g_cielo_amplia_ps /Fh build\gen\cielo_amplia_ps.h shaders\cielo_ps.hlsl >nul || exit /b 1
fxc /nologo /T ps_4_0 /O3 /D ESCALAR /Qstrip_debug /Qstrip_reflect /Vn g_video_escalar_ps /Fh build\gen\video_escalar_ps.h shaders\video_ps.hlsl >nul || exit /b 1
fxc /nologo /T ps_4_0 /O3 /D REDUCIR /Qstrip_debug /Qstrip_reflect /Vn g_video_reducir_ps /Fh build\gen\video_reducir_ps.h shaders\video_ps.hlsl >nul || exit /b 1
fxc /nologo /T ps_4_0 /O3 /D IMAGEN /Qstrip_debug /Qstrip_reflect /Vn g_imagen_ps /Fh build\gen\imagen_ps.h shaders\video_ps.hlsl >nul || exit /b 1
fxc /nologo /T ps_4_0 /O3 /D IMAGEN /D ESCALAR /Qstrip_debug /Qstrip_reflect /Vn g_imagen_escalar_ps /Fh build\gen\imagen_escalar_ps.h shaders\video_ps.hlsl >nul || exit /b 1
fxc /nologo /T ps_4_0 /O3 /D IMAGEN /D REDUCIR /Qstrip_debug /Qstrip_reflect /Vn g_imagen_reducir_ps /Fh build\gen\imagen_reducir_ps.h shaders\video_ps.hlsl >nul || exit /b 1
fxc /nologo /T ps_4_0 /O3 /D FRANJAS /Qstrip_debug /Qstrip_reflect /Vn g_franjas_ps /Fh build\gen\franjas_ps.h shaders\difuso_ps.hlsl >nul || exit /b 1
rem @efectos filtro ps_4_0 filtro_ps 109
for /l %%n in (0,1,108) do fxc /nologo /T ps_4_0 /O3 /D NUM=%%n /Qstrip_debug /Qstrip_reflect /Vn g_filtro%%n /Fh build\gen\filtro%%n.h shaders\filtro_ps.hlsl >nul || exit /b 1
rem @efectos generador ps_4_0 generador_ps 39
for /l %%n in (0,1,38) do fxc /nologo /T ps_4_0 /O3 /D NUM=%%n /Qstrip_debug /Qstrip_reflect /Vn g_generador%%n /Fh build\gen\generador%%n.h shaders\generador_ps.hlsl >nul || exit /b 1
rem Escenas propias que no van en el repositorio: una carpeta con privado.h, privado.rc y sombreadores.cmd.
if defined PRIVADO call "%PRIVADO%\sombreadores.cmd" || exit /b 1
:programa
if defined PRIVADO set EXTRA=/DPRIVADO /I"%PRIVADO%"
rc /nologo %EXTRA% /fo build\fondo.res recursos\fondo.rc || exit /b 1
cl /nologo /MP4 /std:c++20 /utf-8 /permissive- /W4 /wd4324 /O2 /GL /Gw /Gy /GS /guard:cf /MT /EHs-c- /D_HAS_EXCEPTIONS=0 /DUNICODE /D_UNICODE /DNDEBUG /Ibuild %EXTRA% /Fobuild\ src\*.cpp build\fondo.res ^
 /Fe:%SALIDA% /link /MAP:build\programa.map /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /guard:cf /CETCOMPAT /DEPENDENTLOADFLAG:0x800 /MANIFEST:NO ^
 user32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib advapi32.lib dwmapi.lib wtsapi32.lib d3d11.lib dxgi.lib psapi.lib d2d1.lib dwrite.lib windowscodecs.lib mfplat.lib mfreadwrite.lib mfuuid.lib uuid.lib bcrypt.lib crypt32.lib version.lib winhttp.lib iphlpapi.lib delayimp.lib ^
 /DELAYLOAD:d3d11.dll /DELAYLOAD:d2d1.dll /DELAYLOAD:dwrite.dll /DELAYLOAD:mfplat.dll /DELAYLOAD:mfreadwrite.dll /DELAYLOAD:ole32.dll /DELAYLOAD:oleaut32.dll /DELAYLOAD:shell32.dll /DELAYLOAD:bcrypt.dll /DELAYLOAD:winhttp.dll /DELAYLOAD:crypt32.dll /DELAYLOAD:version.dll /DELAYLOAD:iphlpapi.dll || exit /b 1
echo Listo: %SALIDA%
