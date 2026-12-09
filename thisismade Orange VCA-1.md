# thisismade Orange VCA-1 – Projektdatei

Stand: 9. Dezember 2026, Version 1.1.0

## Was es ist

Class-A-VCA-Kompressor mit nachgeschaltetem Limiter als VST3- und CLAP-Plugin. Regelverhalten und Wertebereiche
folgen den veröffentlichten Daten des Focusrite Red 3 (1994), die Oberfläche dem thisismade-Design von
VCA-1 und CDP-2. Eigene digitale Umsetzung, keine Schaltungsemulation, keine Verbindung zu Focusrite.

| | |
|---|---|
| Name | thisismade Orange VCA-1 |
| Format | VST3 und CLAP, Mono und Stereo, optionaler Sidechain-Eingang |
| Systeme | Ubuntu/Linux (x86_64), Windows (x64), macOS (Intel + Apple Silicon) |
| Technik | C++17, JUCE 8.0.6, CMake |
| Lizenz | BSD 3-Clause (Quellcode); für gebaute Dateien gelten zusätzlich die JUCE-Bedingungen |
| Repository | https://github.com/zc7ryr6ms4-eng/thisismade-Orange-VCA-1 |
| Fenster | 960 × 700, nicht skalierbar |

## Signalweg

```
Eingang ──┬──────────────────────────────► Stellglied (VCA) ──► Mix ──► Ausgang
          │                                      ▲
          ├─► [Key / S/C-Hochpass] ─► Kompressor ┤  Steuergröße 1
          └─► Pegel hinter Kompressor + Makeup ─► Limiter   Steuergröße 2
```

Ein Stellglied, zwei getrennte Steuerwege: erst Kompression, dann Limiting.

## Regler und Wertebereiche

| Nr. | Regler | Bereich | Standard |
|---|---|---|---|
| 01 | Threshold | −24 … +12 dBu | 0 dBu |
| 02 | Ratio | 1.5 / 2 / 3 / 5 / 7 / 10 | 3 |
| 03 | Makeup | 0 … +20 dB | 0 dB |
| 04 | Attack | 0,3 … 90 ms | 10 ms |
| 05 | Release | 0,1 … 4 s | 0,4 s |
| 06 | Auto Release | ein / aus | aus |
| 07 | Compressor in | ein / aus | ein |
| 08 | Limiter in | ein / aus | aus |
| 09 | Limit Threshold | 0 … +18 dBu | +18 dBu |
| 10 | S/C HPF | off, 20 … 185 Hz | off |
| 11 | Mix | 0 … 100 % | 100 % |
| 12 | Oversampling | off / 2x / 4x | off |
| 13 | Stereo Link | ein / aus | ein |
| 14 | External Key | ein / aus | aus |
| 15 | Meters | gain change, +14 dB | gain change ein |

Pegelbezug: 0 VU = +4 dBu = −18 dBFS, also dBFS = dBu − 22.

## Audio-Eigenschaften

| Eigenschaft | Wert | Herkunft |
|---|---|---|
| Detektor | Spitzenwert, Anstieg sofort, Abfall 20 ms | Spitzenwert: Herstellerangabe; Abfallzeit: eigene Festlegung |
| Kennlinie | weiches Knie, 10 dB breit | weiches Knie: Herstellerangabe; Breite: eigene Festlegung |
| Ratio | sechs Stufen 1,5 bis 10 | Herstellerangabe |
| Attack / Release | 0,3–90 ms / 0,1–4 s, Zeitkonstanten im dB-Bereich | Bereiche: Herstellerangabe |
| Auto-Release | 0,1 s + 0,15 s je dB Regelung, höchstens 4 s | Prinzip: Handbuch; Zahlen: eigene Festlegung |
| Limiter | ∞:1, Attack sofort, Release 0,1 s, hinter Kompressor und Makeup | Anordnung: Herstellerangabe; Zeiten: eigene Festlegung |
| Limiter-Bereich | 0 … +18 dBu | Frontplatte; eine andere Quelle nennt −24 … +12 dB |
| Klirrfaktor | unter 0,004 % bei +20 dBu | Obergrenzen des Herstellers: 0,02 / 0,006 / 0,004 % bei 0 / +10 / +20 dBu |
| Rauschen | keines | bewusst nicht nachgebildet |
| VU-Anzeige | 99 % nach 300 ms | VU-Norm |
| Bypass | bitgenau, wenn Kompressor und Limiter aus sind | eigene Festlegung |

S/C-Hochpass, Mix und Oversampling sind Ergänzungen, die das Vorbild nicht hat.

## Presets (22, alle eigene Einstellungen)

default · transparent mix bus · mix bus glue · mix bus punch · master gentle + limit · drum bus tight ·
drum bus smash · drum bus parallel · kick · snare crack · overheads · bass even · bass limit · lead vocal ·
vocal leveler · vocal tape safe · acoustic guitar · electric guitar bus · piano · strings soft · pump · limiter only

Eine veröffentlichte Preset-Liste des Herstellers gibt es nicht.

## Tests

| Programm | Prüfungen | Inhalt |
|---|---|---|
| `ovca_dsp_tests` | 38 | Regelkern ohne JUCE: Kennlinie, Zeiten bei 44,1 und 96 kHz, Auto-Release, Limiter-Decke, Klirrfaktor |
| `ovca_tests` | 70 | ganzes Plugin ohne Host: Pegelbezug, Kennlinie bei 44,1 / 48 / 96 kHz und mit Oversampling, Limiter, Stereo-Link, Key-Eingang, Hochpass, Mix, Blockgrößen, NaN/Inf, Presets, Zustand, A/B |
| pluginval (Stufe 5) | – | Host-Prüfung des Linux-VST3 im GitHub-Build |
| clap-validator 0.3.2 | 21 (16 bestanden, 5 übersprungen, 0 Fehler) | Prüfung des Linux-CLAP im GitHub-Build |

Nicht geprüft: Betrieb in einer DAW, Windows- und macOS-Version in einem Host, Vergleich mit einem Originalgerät.

## Dateien im Repository

| Pfad | Inhalt |
|---|---|
| `Source/Dynamics.h` | Regelkern (reines C++) |
| `Source/PluginProcessor.*` | Parameter, Oversampling, Sidechain, Anzeige, Presets, Zustand |
| `Source/PluginEditor.*` | Oberfläche, VU-Meter |
| `Source/Presets.h` | Werkspresets |
| `tests/` | Signaltests |
| `packaging/` | Debian-Paket und macOS-Installer |
| `.github/workflows/build.yml` | Build für Linux, Windows, macOS; Release über „Run workflow" mit Versionsnummer |
| `data/thisismade-Orange-VCA-1.png` | Bild der Oberfläche |

## Lieferumfang eines Release

| Datei | System | Installation |
|---|---|---|
| `thisismade-orange-vca-1_VERSION_amd64.deb` | Ubuntu / Debian | `sudo apt install ./DATEI.deb` → `/usr/lib/vst3` und `/usr/lib/clap` |
| `thisismade-Orange-VCA-1-VERSION-linux-vst3.zip` | Linux | Ordner nach `~/.vst3/` |
| `thisismade-Orange-VCA-1-VERSION-windows-vst3.zip` | Windows | nach `C:\Program Files\Common Files\VST3` |
| `thisismade-Orange-VCA-1-VERSION-macos-vst3.zip` | macOS | nach `/Library/Audio/Plug-Ins/VST3` |
| `thisismade-Orange-VCA-1-VERSION-linux-clap.zip` | Linux | Datei nach `~/.clap/` |
| `thisismade-Orange-VCA-1-VERSION-windows-clap.zip` | Windows | nach `C:\Program Files\Common Files\CLAP` |
| `thisismade-Orange-VCA-1-VERSION-macos-clap.zip` | macOS | nach `/Library/Audio/Plug-Ins/CLAP` |
| `thisismade-Orange-VCA-1-VERSION-macOS.pkg` | macOS | doppelt anklicken (ad hoc signiert, nicht notarisiert) |

## Verlauf

- 1.1.0 (9. Dezember 2026): zusätzlich als CLAP (über die clap-juce-extensions); Klang, Oberfläche und Presets unverändert.
- 1.0.0 (1. Dezember 2026): erste Fassung.

## Offene Punkte

- Probelauf in einer DAW auf allen drei Systemen
- Bereich des Limiter-Thresholds, falls verlässlichere Daten auftauchen
- macOS-Notarisierung (braucht ein Apple-Entwicklerkonto)
