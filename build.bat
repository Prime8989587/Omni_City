@echo off
REM ============================================================================
REM  OMNI_VERSE v5.0 - Windows build script (w64devkit + Raylib)
REM
REM  Edit RAYLIB_DIR below if your Raylib / w64devkit install lives elsewhere.
REM  Produces omniverse.exe in this folder.
REM ============================================================================

setlocal

REM --- Paths (override by setting these env vars before calling build.bat) ---
if "%RAYLIB_DIR%"=="" set RAYLIB_DIR=C:\raylib\w64devkit\x86_64-w64-mingw32
if "%GPP%"==""        set GPP=C:\raylib\w64devkit\bin\g++.exe

echo Building omniverse.exe ...
"%GPP%" -O2 -std=c++17 -o omniverse.exe main.cpp ^
    -I"%RAYLIB_DIR%\include" ^
    -L"%RAYLIB_DIR%\lib" ^
    -lraylib -lopengl32 -lgdi32 -lwinmm

if %ERRORLEVEL% neq 0 (
    echo.
    echo BUILD FAILED ^(exit code %ERRORLEVEL%^)
    exit /b %ERRORLEVEL%
)

echo.
echo BUILD OK -^> omniverse.exe
echo Run it with:  omniverse.exe
endlocal
