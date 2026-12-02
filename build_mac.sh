#!/bin/bash
# Compila e instala "Decade Oct" (AU + VST3) en tu Mac.
# Uso: abre Terminal en esta carpeta y ejecuta:   bash build_mac.sh
set -e
cd "$(dirname "$0")"

echo "== 1/5 Comprobando herramientas"
if ! xcode-select -p >/dev/null 2>&1; then
  echo "Faltan las Command Line Tools de Xcode. Se abrirá el instalador;"
  echo "cuando termine, vuelve a ejecutar este script."
  xcode-select --install
  exit 1
fi
CMAKE="$(command -v cmake || true)"
if [ -z "$CMAKE" ]; then
  # CMake portable dentro de esta carpeta (no instala nada en el sistema)
  CMAKE="$PWD/.tools/CMake.app/Contents/bin/cmake"
  if [ ! -x "$CMAKE" ]; then
    echo "   Descargando CMake portable..."
    mkdir -p .tools
    curl -fL --progress-bar -o .tools/cmake.tgz \
      https://github.com/Kitware/CMake/releases/download/v3.31.6/cmake-3.31.6-macos-universal.tar.gz
    tar -xzf .tools/cmake.tgz -C .tools --strip-components=1
    rm -f .tools/cmake.tgz
  fi
fi
echo "   cmake: $CMAKE"

echo "== 2/5 Descargando JUCE 8 (solo la primera vez)"
if [ ! -f JUCE/CMakeLists.txt ]; then
  rm -rf JUCE
  git clone --depth 1 --branch 8.0.10 https://github.com/juce-framework/JUCE.git JUCE
fi

ARCH="$(uname -m)"   # x86_64 en Mac Intel
echo "== 3/5 Configurando ($ARCH)"
"$CMAKE" -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="$ARCH"

echo "== 4/5 Compilando (tarda unos minutos la primera vez)"
"$CMAKE" --build build --config Release -j"$(sysctl -n hw.ncpu)"

echo "== 5/5 Instalando y firmando (firma local ad-hoc)"
AU="$HOME/Library/Audio/Plug-Ins/Components/Decade Oct.component"
VST3="$HOME/Library/Audio/Plug-Ins/VST3/Decade Oct.vst3"
for P in "$AU" "$VST3"; do
  if [ -d "$P" ]; then
    xattr -cr "$P" || true
    codesign --force --deep -s - "$P"
    echo "  OK: $P"
  fi
done

# refresca la caché de Audio Units y valida
killall -9 AudioComponentRegistrar >/dev/null 2>&1 || true
echo
echo "Validando el AU con auval..."
if auval -v aufx Dc10 Csro | tail -3; then :; fi
echo
echo "Listo. Abre LUNA (o reinícialo) y busca 'Decade Oct' (fabricante: Casero)."
echo "Si no aparece: borra ~/Library/Application Support/Universal Audio/workspace/AUPlug-Ins.json y reabre LUNA."
