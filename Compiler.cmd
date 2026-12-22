@echo off
setlocal
pushd "%~dp0"
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS exit /b 1
call "%VS%\Common7\Tools\VsDevCmd.bat" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
rc /nologo /fo app.res app.rc
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /EHsc /utf-8 /O1 /MT /GS /guard:cf /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /Fe:"Pause GTAO.exe" app.cpp app.res user32.lib gdi32.lib advapi32.lib shell32.lib comdlg32.lib ole32.lib ntdll.lib /link /SUBSYSTEM:WINDOWS /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /CETCOMPAT /guard:cf /DEPENDENTLOADFLAG:0x800 /OPT:REF /OPT:ICF /MANIFEST:EMBED /MANIFESTUAC:"level='asInvoker' uiAccess='false'"
if errorlevel 1 exit /b 1
popd
