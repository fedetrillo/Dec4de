# ZURR4 Denoise

Reductor de ruido espectral de la serie ZURR4, hecho para quitar el ruido fijo que aparece al grabar guitarras en casa (por ejemplo, el tono de ~8 kHz con bandas laterales).

- Formatos: **AU** y **VST3**, binario universal (Apple Silicon e Intel), macOS 11 o superior.
- Funciona en **LUNA** y **Ableton Live**. Aparece como fabricante **ZURR4**, plugin **Denoise**.

## 1. Compilar e instalar (una sola vez)

1. Descomprime la carpeta.
2. Abre **Terminal**, escribe `bash ` (con espacio), arrastra `build_mac.sh` a la ventana y pulsa Intro.
3. El script comprueba las Command Line Tools de Xcode y CMake (con Homebrew lo instala solo), descarga JUCE, compila y copia el plugin a `~/Library/Audio/Plug-Ins/`.

**Ableton:** Preferencias → Plug-Ins → activa Audio Units y/o VST3 de sistema → **Rescan**.
**LUNA:** reinícialo para que reescanee.

## 2. Uso

1. Insértalo el **primero** de la cadena de la guitarra.
2. Guitarra conectada, con el volumen y la pastilla con los que grabarás, **sin tocar** → **LEARN NOISE** → 3–5 s → **STOP & SAVE**.
3. La huella aparece en ámbar en el analizador y los tonos detectados se etiquetan (p. ej. `8.0k`). El piloto PRINT se enciende.
4. Ajustes de partida:
   | Control | Qué hace | Inicio |
   |---|---|---|
   | **REDUCTION** | Cuánto se baja el ruido de fondo | 15–20 dB |
   | **THRESHOLD** | Margen sobre la huella antes de dejar pasar; más alto = más limpio pero puede comerse colas | 4–8 dB |
   | **SMOOTHING** | Evita el sonido "metálico/agua" | 40–60 % |
   | **TONES** | Profundidad extra sólo en los tonos fijos | +10–20 dB |
   | **OUTPUT** | Ganancia de salida | 0 dB |
5. **DELTA**: oyes sólo lo que se elimina. Debe sonar a ruido o pitido, **no a guitarra**; si oyes notas, baja THRESHOLD o REDUCTION.
6. El medidor **GR** muestra la reducción media. La huella se guarda con la sesión; **CLEAR** la borra. Doble clic en un mando lo devuelve a su valor por defecto.

## 3. Latencia

Añade **2048 muestras** (~46 ms a 44,1 kHz). LUNA y Ableton la compensan al reproducir, pero si te monitorizas en directo a través del plugin notarás retraso: lo ideal es grabar limpio y ponerlo después.

## 4. Logo

Los rótulos ZURR4 y DENOISE se dibujan con la fuente **Anton**. Si quieres usar tu archivo de logo exacto, guárdalo como `Resources/zurra_logo.svg` (o `.png`, mejor en blanco o claro con fondo transparente) y vuelve a ejecutar `build_mac.sh`: se incrusta automáticamente en la barra superior.

Si tus otros plugins ZURR4 usan otro código de fabricante, cámbialo en `CMakeLists.txt` (`PLUGIN_MANUFACTURER_CODE`) para que aparezcan agrupados.

## 5. Archivos

- `Source/SpectralDenoiser.h` – motor (aprendizaje, detección de tonos, puerta espectral).
- `Source/PluginProcessor.*` – parámetros y guardado de la huella en la sesión.
- `Source/PluginEditor.*` – interfaz estilo ZURR4.
- `Resources/fonts/` – Anton y Fira Sans (licencia SIL Open Font, incluida).
- `Tests/` – pruebas (`cmake -B build -DZURRA_TESTS=ON`).
