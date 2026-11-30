# SynthGuitar (VST3 + Standalone, Windows) – sintetizador de guitarra tipo SY-1 / GR-300

Detecta el tono de la guitarra y lo convierte en un sintetizador con osciladores,
filtro resonante y envolvente. Dos modos de voces:

- **Mono (low latency):** detector YIN, una sola nota, ideal para solos tipo Metheny.
- **Poly (6 voices):** detector multi-tono por FFT, hasta 6 notas a la vez para acordes.
  Tiene unos 100–150 ms de latencia y puede perder notas que son octavas de otra
  (p. ej. E3 sobre E2) o equivocarse en acordes densos.

Para obtener el .exe sin instalar nada, sigue `GUIA_GITHUB.md`.
Para compilar en tu PC: instala Visual Studio 2022 (C++), CMake y Git y ejecuta `build.bat`.

## Parámetros

| Parámetro | Función |
|---|---|
| Voices | Mono / Poly |
| Mode | Lead (GR) · Square · Sub Oct · Pad · PWM |
| Octave | -1 / 0 / +1 |
| Cutoff / Resonance | Filtro paso-bajo (compartido entre voces) |
| Env Amount | Cuánto abre el filtro la dinámica de tu púa |
| Detune | Desafinación entre osciladores |
| Glide | Portamento entre notas |
| Sensitivity | Umbral de la compuerta |
| Attack / Release | Envolvente de volumen |
| Dry / Synth Level | Mezcla de guitarra y sintetizador |

## Punto de partida estilo Metheny (Mono)

Voices: Mono · Mode: Lead (GR) · Octave: 0 · Cutoff: ~1800 Hz · Resonance: 0.25 ·
Env Amount: 0.5 · Detune: 8 · Glide: 40 ms · Attack: 12 ms · Release: 250 ms ·
Dry: 0.3 · Synth: 0.8. Añade delay/reverb después del plugin.

## Limitaciones

- Con una guitarra normal la polifonía es una estimación: para seguimiento exacto de
  6 cuerdas haría falta un pastilla hexafónica (una señal por cuerda).
- Es una recreación inspirada en el pedal, no una emulación exacta del circuito.
