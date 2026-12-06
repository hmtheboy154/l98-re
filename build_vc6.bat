@echo off
rem ---------------------------------------------------------------------
rem Lines 98 v5.0 - build with the original Microsoft Visual C++ 6.0
rem toolchain.
rem
rem Usage:
rem   build_vc6.bat
rem
rem The portable VC6 tree is expected at ..\MSVC600, or set MSVC600 to
rem the directory that contains VC98\Bin\VCVARS32.BAT.  If VCVARS32.BAT
rem has already been run in this command prompt, it is not called again.
rem ---------------------------------------------------------------------
setlocal
set ROOT=%~dp0

if "%MSVCDir%"=="" goto setup
goto build

:setup
if not "%MSVC600%"=="" goto use_msvc600
set MSVC600=%ROOT%..\MSVC600

:use_msvc600
if not exist "%MSVC600%\VC98\Bin\VCVARS32.BAT" goto no_vc6
call "%MSVC600%\VC98\Bin\VCVARS32.BAT"

:build
cd /d "%ROOT%"
if not exist build\vc6 mkdir build\vc6
del /q build\vc6\*.obj 2>nul

for %%f in (src\*.cpp) do (
    echo Compiling %%f
    cl /nologo /c /O2 /MT /W3 /DWIN32 /DNDEBUG /I src /Fo"build\vc6\%%~nf.obj" "%%f"
    if errorlevel 1 goto failed
)

echo Compiling resources
rc /i src /i res /fo build\vc6\lines98.res res\lines98.rc
if errorlevel 1 goto failed

echo Linking
link /nologo /subsystem:windows /machine:I386 /out:lines98.exe ^
    build\vc6\*.obj build\vc6\lines98.res ^
    user32.lib gdi32.lib comdlg32.lib winmm.lib comctl32.lib shell32.lib advapi32.lib
if errorlevel 1 goto failed

echo Built lines98.exe with Visual C++ 6.0.
goto done

:no_vc6
echo ERROR: VC98\Bin\VCVARS32.BAT was not found.
echo Set MSVC600 to the portable VC6 directory, or run VCVARS32.BAT first.
exit /b 1

:failed
echo Build failed.
exit /b 1

:done
endlocal
