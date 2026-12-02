# DIC4DE — preamp Decade + fuzz + octavador + room + cab

Plugin AU / VST3 para uso propio. Mono → estéreo.

## Cadena de señal

```
Entrada ─► Input ─┬─► [Octavador PRE] ─► Preamp Decade (4x oversampling) ─► [Octavador POST] ─► Altavoz ─► Room ─► Output
                  └─ detector de tono (siempre sobre la señal limpia) ─────────────┘
```

## Controles

| Sección | Control | Qué hace |
|---|---|---|
| Amplificador | INPUT | Ganancia de entrada (0 dB = 1 V de pico en el circuito, como LiveSPICE). Sube si tu interfaz entra baja. |
| | PRE GAIN | El potenciómetro doble original: ganancia de la 1ª etapa + nivel de entrada al tone stack. |
| | SATURATION | El "canal" Saturation: Q1 conecta C7 (22 µF) a masa → red en T con ~20 dB más de ganancia y los diodos D5/D6 recortando. |
| | LOW / MID / HIGH | Tone stack del Decade (L 250k log, M 50k, H 250k), modelado componente a componente. |
| | POST GAIN | Volumen final, después del clamp de diodos D7/D8. |
| | OUTPUT | Nivel de salida del plugin. |
| Octavador | POSICIÓN | PRE: las octavas entran al Decade y se saturan con él (octave fuzz). POST: se suman limpias tras el ampli, igualadas a su nivel. |
| | DIRECTO | Nivel de la guitarra sin octavar. |
| | -2 / -1 / +1 OCT | Volumen de cada voz. |
| | TRACKING | Límite superior del filtro del detector. Bájalo si notas glitches en notas graves; súbelo para tocar en trastes altos. |
| | TONO OCT | Paso bajo de las voces octavadas. |
| Altavoz + Room | ALTAVOZ | Sin altavoz (para usar tu propio cab/IR después), 8" Decade (ecualización aproximada interna) o un IR externo (.wav/.aif). |
| | ROOM / TAMAÑO | Reverb de habitación pequeña (FDN de 8 líneas), de cabina a sala. |

El octavador es **monofónico** (como un OC-2): ideal para riffs y notas sueltas. Con acordes hace "glitches", que a veces molan.

## Instalar en tu Mac (Intel) para LUNA

1. Abre **Terminal**, arrastra esta carpeta a la ventana después de escribir `cd ` y pulsa Enter.
2. Ejecuta: `bash build_mac.sh`
   - Si te pide las *Command Line Tools* de Xcode, acepta, espera a que terminen y vuelve a ejecutarlo.
   - Necesita **CMake** (`brew install cmake` si tienes Homebrew, o el instalador de cmake.org).
3. Abre LUNA → inserta **Decade Oct** (fabricante *Casero*) en una pista de guitarra.
   - LUNA usa AU en Mac. El VST3 también se instala, pero en LUNA viene desactivado por defecto.
   - Si no aparece: borra `~/Library/Application Support/Universal Audio/workspace/AUPlug-Ins.json` y reabre LUNA.

## Cómo está hecho

- `Source/dsp/CircuitStage.h` — solver de circuitos en tiempo real (análisis nodal + método K: la parte lineal se resuelve exacta, los diodos y op-amps por Newton con 2–3 incógnitas).
- `Source/dsp/DecadePreamp.h` — el preamp, componente a componente, desde el esquema LiveSPICE `Peavey Decade (Preamp section).schx` (github.com/MARKTHERENCE/LiveSPICE-MK-Circuits, GPLv3).
- `Source/dsp/Octaver.h` — flip-flops estilo OC-2 para -1/-2, rectificación para +1, estimador YIN que guía el filtro del detector y bloquea disparos dobles.
- `Source/dsp/Room.h` — reverb FDN.
- `tests/` — verificación: `ac_reference.py` resuelve el netlist original en AC (independiente) y `test_preamp.cpp` comprueba que el modelo coincide (±0,02 dB); `render_test.cpp` renderiza demos.

Simplificaciones: modelo AC (polarización a 11 V tratada como masa de señal, op-amps recortando simétricamente a ±10,5 V); Q1 modelado como interruptor; la etapa de potencia no está en el esquema, así que el "altavoz" es una ecualización aproximada o tu IR.

Licencias: JUCE (AGPLv3/comercial) y el esquema (GPLv3) no te limitan para uso propio. Si algún día lo distribuyes, revísalas.

Fuentes incluidas (Resources/fonts): Anton, Archivo Narrow e Inter, todas con licencia SIL Open Font License 1.1 (Google Fonts).
