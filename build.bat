@echo off
setlocal
cd /d "%~dp0"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSDIR="
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR set "VSDIR=%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools"
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || (echo vcvars64 not found & exit /b 1)

if not exist bin mkdir bin
cl /nologo /utf-8 /W4 /O1 /Os /GS- /GR- /EHs-c- /Zl /Gy /Oi /DNDEBUG /c src\main.cpp /Fobin\main.obj || exit /b 1
rc /nologo /fo bin\app.res src\app.rc || exit /b 1
link /nologo bin\main.obj bin\app.res /OUT:bin\TaskbarCenter.exe /ENTRY:EntryPoint /SUBSYSTEM:WINDOWS /NODEFAULTLIB ^
  /OPT:REF /OPT:ICF /MANIFEST:NO /DYNAMICBASE /NXCOMPAT /EMITPOGOPHASEINFO /DEBUG:NONE ^
  kernel32.lib user32.lib shell32.lib advapi32.lib ole32.lib oleaut32.lib oleacc.lib uuid.lib || exit /b 1
for %%F in (bin\TaskbarCenter.exe) do echo Built bin\TaskbarCenter.exe (%%~zF bytes)
