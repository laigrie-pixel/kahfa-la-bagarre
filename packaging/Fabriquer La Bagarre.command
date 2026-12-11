#!/bin/bash
# ─────────────────────────────────────────────────────────────
#  LA BAGARRE · KAHFA × Dahu Sonore
#  Fabrique le plugin (AU + VST3 + appli) directement sur ce Mac.
#  Double-clique sur ce fichier, puis laisse faire.
# ─────────────────────────────────────────────────────────────

WORK="$HOME/Library/Application Support/La Bagarre - fabrication"
LOG="$HOME/Desktop/La Bagarre - journal.txt"
mkdir -p "$WORK"
exec > >(tee "$LOG") 2>&1

etape() { echo; echo "━━━ $1 ━━━"; }
echec() {
  echo
  echo "✖ Ça a coincé : $1"
  echo "  Le détail est dans « La Bagarre - journal.txt » sur ton Bureau."
  echo "  Envoie ce fichier à Claude, il saura quoi faire."
  echo
  read -n 1 -s -r -p "Appuie sur une touche pour fermer…"
  exit 1
}

echo "LA BAGARRE · fabrication du plugin sur ton Mac"
echo "Ne ferme pas cette fenêtre. Compte 10 à 15 minutes la première fois."

# 1. Outils de développement Apple
etape "1/5 · Outils Apple"
if ! xcode-select -p >/dev/null 2>&1; then
  echo "Une fenêtre Apple va s'ouvrir : clique sur « Installer », puis accepte."
  xcode-select --install >/dev/null 2>&1
  echo "J'attends la fin de l'installation (ça peut prendre 5 à 10 minutes)…"
  until xcode-select -p >/dev/null 2>&1 && [ -x "$(xcode-select -p)/usr/bin/clang" ]; do
    sleep 10
  done
fi
echo "✔ Outils Apple présents : $(xcode-select -p)"

# 2. CMake (outil de construction), installé dans un coin à part
etape "2/5 · Outil de construction"
if [ ! -x "$WORK/venv/bin/cmake" ]; then
  /usr/bin/python3 -m venv "$WORK/venv" || echec "impossible de préparer Python"
  "$WORK/venv/bin/pip" install --quiet --upgrade pip cmake || echec "impossible d'installer CMake (connexion internet ?)"
fi
CMAKE="$WORK/venv/bin/cmake"
echo "✔ $("$CMAKE" --version | head -1)"

# 3. Code de la pédale (dernière version)
etape "3/5 · Code de la pédale"
if [ -d "$WORK/src/.git" ]; then
  git -C "$WORK/src" fetch --quiet origin main && git -C "$WORK/src" reset --quiet --hard origin/main \
    || echec "impossible de mettre à jour le code (connexion internet ?)"
else
  rm -rf "$WORK/src"
  git clone --quiet https://github.com/laigrie-pixel/kahfa-la-bagarre.git "$WORK/src" \
    || echec "impossible de télécharger le code (connexion internet ?)"
fi
echo "✔ Version : $(git -C "$WORK/src" log -1 --format='%h · %s' | cut -c1-80)"

# 4. Compilation (Apple Silicon + Intel)
etape "4/5 · Fabrication (le plus long)"
cd "$WORK/src" || echec "dossier introuvable"
"$CMAKE" -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" >/dev/null || echec "configuration impossible"
"$CMAKE" --build build --target LaBagarre_AU LaBagarre_VST3 LaBagarre_Standalone -j "$(sysctl -n hw.ncpu)" \
  || echec "la fabrication a échoué"
ART="$WORK/src/build/LaBagarre_artefacts/Release"
for f in "AU/La Bagarre.component" "VST3/La Bagarre.vst3" "Standalone/La Bagarre.app"; do
  [ -e "$ART/$f" ] || echec "fichier manquant : $f"
  codesign --force --deep -s - "$ART/$f" >/dev/null 2>&1
done
echo "✔ Plugin fabriqué"

# 5. Installation + paquet à partager
etape "5/5 · Installation"
mkdir -p "$HOME/Library/Audio/Plug-Ins/Components" "$HOME/Library/Audio/Plug-Ins/VST3"
rm -rf "$HOME/Library/Audio/Plug-Ins/Components/La Bagarre.component" "$HOME/Library/Audio/Plug-Ins/VST3/La Bagarre.vst3"
cp -R "$ART/AU/La Bagarre.component" "$HOME/Library/Audio/Plug-Ins/Components/"
cp -R "$ART/VST3/La Bagarre.vst3" "$HOME/Library/Audio/Plug-Ins/VST3/"
killall -9 AudioComponentRegistrar >/dev/null 2>&1
echo "✔ Installé dans tes dossiers Plug-Ins (AU + VST3)"

DIST="$WORK/dist"
rm -rf "$DIST" && mkdir -p "$DIST"
cp -R "$ART/AU/La Bagarre.component" "$ART/VST3/La Bagarre.vst3" "$ART/Standalone/La Bagarre.app" "$DIST/"
cp "packaging/LISEZ-MOI-Mac.txt" "packaging/Installer La Bagarre.pdf" "$DIST/" 2>/dev/null
rm -f "$HOME/Desktop/LaBagarre-Mac.zip"
( cd "$DIST" && ditto -c -k --sequesterRsrc . "$HOME/Desktop/LaBagarre-Mac.zip" )
echo "✔ Paquet à partager prêt : LaBagarre-Mac.zip sur ton Bureau"

sleep 2
if auval -v aufx LbGr Dahu >/dev/null 2>&1; then echo "✔ Test Audio Unit : OK"; else echo "(test Audio Unit pas concluant, relance Logic quand même)"; fi

echo
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
echo "  C'EST PRÊT. Relance Logic : Audio Units › Dahu Sonore › La Bagarre"
echo "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━"
read -n 1 -s -r -p "Appuie sur une touche pour fermer…"
