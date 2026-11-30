@echo off
REM Compila SynthGuitar para Windows y abre el Standalone.
REM Requisitos: Visual Studio 2022 (carga "Desarrollo para el escritorio con C++"), CMake y Git.
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto :err
cmake --build build --config Release || goto :err
echo.
echo Listo:
echo   Standalone: build\SynthGuitar_artefacts\Release\Standalone\SynthGuitar.exe
echo   VST3:       build\SynthGuitar_artefacts\Release\VST3\SynthGuitar.vst3
start "" "build\SynthGuitar_artefacts\Release\Standalone\SynthGuitar.exe"
exit /b 0
:err
echo Error al compilar.
pause
exit /b 1
