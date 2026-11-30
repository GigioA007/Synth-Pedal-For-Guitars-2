# SynthGuitar (VST3 + Standalone, Windows) – sintetizador de guitarra tipo SY-1 / GR-300

Detecta el tono de la guitarra y lo convierte en un sintetizador. Para obtener el .exe sin
instalar nada, sigue `GUIA_GITHUB.md`.

## Voces

- **Mono:** detector YIN, una sola nota, baja latencia (solos tipo Metheny).
- **Poly:** detector multi-tono por FFT, hasta 6 notas (acordes). ~100–150 ms de latencia.

## Modos de sonido (9 modos × 9 variaciones = 81 sonidos)

| Mode | Qué es | Qué cambia cada variación (1–9) |
|---|---|---|
| LEAD | Osciladores tipo GR-300 | combinaciones de ondas, octavas, quinta, sub, detune |
| SQR | Pulsos / cuadradas | anchos de pulso y mezclas |
| SUB | Con octava inferior | tipo y nivel del sub |
| PAD | Colchones lentos | ataque, detune, brillo |
| PWM | Modulación de ancho de pulso | velocidad y profundidad del LFO |
| PNO | Piano / teclas (FM) | Grand, Rhodes, Wurlitzer, campana, clavinet, honky-tonk, suave, marimba, cristal |
| STR | Cuerdas (ensemble) | ensemble, violines, chelos, swell, sintético, cálido, octavas, orquesta, coro |
| ORG | Órgano de tiradores | Jazz, Gospel, Pleno, Flauta, Suave, Rock, Brillante, Iglesia, Leslie |
| SEQ | Secuenciador | pulso 1/8, pulso 1/16, octavas, arpegio de quinta, ascenso, trance gate, con puntillo, descendente, caos |

El secuenciador usa el knob **Tempo** (0–10 = 40–240 BPM) y arranca con cada nota nueva.

## Controles

| Control | Función |
|---|---|
| Input | 1 = solo canal 1, 2 = solo canal 2, 1+2 = suma (útil con ASIO de varias entradas) |
| Voices / Mode / Variation / Octave | Ver arriba |
| Sensitivity | Umbral de la compuerta: 0 = solo púas fuertes, 10 = casi cualquier señal (rango muy amplio) |
| Detune | Desafinación entre osciladores |
| Cutoff / Resonance / Env Amount | Filtro paso-bajo y cuánto lo abre tu púa |
| Tone | Paso-bajo final del sintetizador (pequeño, a la derecha de Cutoff) |
| Glide | Portamento |
| Attack / Release | Envolvente de volumen |
| Saturation + switch | Saturación asimétrica estilo analógico/vintage; el switch la activa |
| Comp (switch) | Compresor de entrada estilo GR-300 (sustain más parejo), antes de todo lo demás |
| Power (switch) | ON / OFF general (OFF = silencio) |
| Dry / Synth Level | Mezcla de guitarra y sintetizador |

Los valores aparecen como `0.00`–`10.00` solo mientras mueves un knob. Doble clic = valor por defecto.

## Compilar

Sin instalar nada: `GUIA_GITHUB.md` (GitHub compila por ti).
En tu PC: Visual Studio (C++), CMake y Git, y ejecuta `build.bat`.

## Limitaciones

- Con una guitarra normal la polifonía es una estimación (puede omitir notas que son octavas de otra).
- Es una recreación inspirada en pedales de este tipo, no una emulación exacta de ningún circuito.
