# La Bagarre — KAHFA × Dahu Sonore

Pédale virtuelle gratuite (AU / VST3) pour la sortie de l'album *La Bagarre* de KAHFA.
Trois effets en série : **OCTAVE** (−1 / −2, mono ou poly) → **FUZZ** (ARC / CRADE, avec CRACHAT) → **SHIMMER** (+12 / +24).

## Télécharger une version compilée
Onglet **Actions** › dernière compilation réussie › section *Artifacts* : `LaBagarre-Mac` ou `LaBagarre-Windows`.
Les instructions d'installation sont dans le fichier LISEZ-MOI du zip.

## Compiler soi-même
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
JUCE 8 est téléchargé automatiquement.

## Organisation
- `Source/dsp/` — le son : `Octave.h`, `Fuzz.h`, `Shimmer.h`, chaîne complète dans `Engine.h`
- `Source/Presets.h` — les 4 presets d'usine
- `Source/PluginProcessor.*` — paramètres et traitement
- `Source/PluginEditor.*` — interface (maquette validée du 26.11.2026)
- `Assets/` — images de l'interface et police Anton (OFL)
- `Tools/Render.cpp` — outil de test qui rend des fichiers WAV (`-DLB_BUILD_RENDER=ON`)
