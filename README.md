# VozTrap — cadena vocal todo-en-uno para reggaetón y trap (VST3)

Autotune (PSOLA) · Armonías de 3 voces ajustadas a la escala · EQ · De-esser · Compresor ·
Delay sincronizado con ping-pong y ducking · Reverb FDN · Asistente de voz · 9 presets.

Cadena: entrada → autotune + armonías → EQ → de-esser → compresor → delay/reverb → salida.
Latencia fija ~31 ms (el DAW la compensa). Pensado para pistas vocales (la detección de tono es monofónica).

## Compilar (Windows / macOS / Linux)
Necesitas CMake 3.22+ y un compilador C++17 (Visual Studio 2022, Xcode o g++).

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVOZTRAP_BUILD_TESTS=OFF
    cmake --build build --config Release --target VozTrap_VST3

El `.vst3` queda en `build/VozTrap_artefacts/Release/VST3/`.
- Windows: copia la carpeta `VozTrap.vst3` a `C:\Program Files\Common Files\VST3\`
- macOS: `~/Library/Audio/Plug-Ins/VST3/`

JUCE se descarga solo (necesita internet la primera vez). Sin compilar en tu PC:
sube la carpeta a un repositorio de GitHub y el workflow `.github/workflows/build.yml` te genera
los .vst3 de Windows y macOS (pestaña Actions → artefactos).

## Pruebas
`dsp_test` (motor DSP con voz sintética) y `VozTrapTest` (todos los presets, mono/estéreo, estado, asistente).

## Licencia
JUCE es AGPLv3 o licencia comercial: si vas a vender el plugin necesitas la licencia comercial de JUCE.
