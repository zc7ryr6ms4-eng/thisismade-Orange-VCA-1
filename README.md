# thisismade Orange VCA-1

Ein **Class-A-VCA-Kompressor mit nachgeschaltetem Limiter** als **VST3**- und **CLAP**-Plugin, gebaut mit **JUCE 8** (C++17).
Regelverhalten und Wertebereiche orientieren sich an den veröffentlichten Daten des Focusrite Red 3
(1994, TEC Award 1995), das Aussehen am thisismade-Design von VCA-1 und CDP-2.

![thisismade Orange VCA-1 – Oberfläche](data/thisismade-Orange-VCA-1.png)

*Bild der Plugin-Oberfläche, direkt aus dem Plugin-Code gerendert (`ovca_tests --snapshot`).*

## Bedienung

| Element | Funktion |
|---|---|
| **01 THRESHOLD** −24 … +12 dBu | Einsatzpunkt des Kompressors. 0 VU = +4 dBu = −18 dBFS. |
| **02 RATIO** | 1.5 / 2 / 3 / 5 / 7 / 10, geschaltet wie am Vorbild. |
| **03 MAKEUP** 0 … +20 dB | Aufholverstärkung hinter dem Kompressor. |
| **04 ATTACK** 0,3 … 90 ms | stufenlos. |
| **05 RELEASE** 0,1 … 4 s | stufenlos. |
| **06 AUTO RELEASE** | Programmabhängig: je tiefer die Regelung, desto länger die Rückstellzeit. Der Release-Regler ist dann ohne Wirkung. |
| **07 COMPRESSOR in** | Kompressor ein/aus. |
| **08 LIMITER in**, **09 LIMIT THRESHOLD** 0 … +18 dBu | Eigene Limiter-Stufe hinter Kompressor und Makeup. Legt den höchsten Ausgangspegel fest. |
| **10 S/C HPF** off … 185 Hz | Hochpass (12 dB/Okt.) im Steuerweg, damit Bässe weniger pumpen. |
| **11 MIX** dry … wet | Parallelkompression. Bei weniger als 100 % gilt die Limiter-Decke nur für den bearbeiteten Anteil. |
| **12 OVERSAMPLING** off / 2x / 4x | Rechnet intern mit höherer Abtastrate; die Latenz wird dem Host gemeldet. |
| **13 STEREO link l/r** | Ein: beide Kanäle werden gleich geregelt (lauterer Kanal bestimmt). Aus: jeder Kanal regelt für sich. |
| **14 SIDECHAIN external key** | Der Kompressor folgt dem Sidechain-Eingang des Plugins. Der Limiter folgt immer dem Nutzsignal. |
| **15 METERS** | „gain change“: Zeiger zeigen die Pegelreduktion von 0 VU abwärts. Aus: Eingangspegel, 0 VU = +4 dBu, mit „+14 dB“ = +14 dBu. |
| **VU-Meter L / R** | Zeigerinstrumente mit VU-Skala, je eine Limit-Anzeige. |
| **undo / redo, a / b, Presets** | Schritte zurück/vor, zwei Einstellungen vergleichen, 22 Werkspresets. |

Doppelklick auf einen Regler setzt ihn zurück. Sind Kompressor und Limiter beide aus, läuft das Signal bitgenau durch.

## Technik

- **Ein Stellglied, zwei Steuerwege:** Der Kompressor und der Limiter erzeugen getrennte Steuergrößen, die
  zusammen eine Verstärkung einstellen. Das ergibt echte Kompression mit anschließendem Limiting statt
  einer Kompression, die bei hoher Ratio in Limiting übergeht.
- **Kompressor:** Feed-forward, Spitzenwert-Detektor (Anstieg sofort, Abfall 20 ms), Kennlinie mit weichem
  Knie (10 dB), Attack und Release als Zeitkonstanten im dB-Bereich.
- **Limiter:** Verhältnis ∞:1, Attack sofort, Release 0,1 s. Ohne Oversampling wird die Decke von keinem
  Abtastwert überschritten.
- **Auto-Release:** Rückstellzeit = 0,1 s + 0,15 s je dB Regelung, höchstens 4 s.
- **Stellglied:** nahezu linear, Klirrfaktor unter 0,004 % bei +20 dBu. Kein Rauschen.
- **Anzeige:** Eingangspegel mit VU-Trägheit (99 % nach 300 ms).
- Mono und Stereo, optionaler Sidechain-Bus, Oversampling mit Polyphasen-IIR-Halbbandfiltern.

### Was aus den Herstellerdaten stammt und was nicht

Aus Datenblatt und Handbuch des Vorbilds übernommen: Reglerbereiche (Threshold, Ratio-Stufen, Attack, Release,
Makeup), Spitzenwert-Regelung, weiches Knie, getrennte Limiter-Stufe hinter dem Kompressor, programmabhängiges
Auto-Release, Stereo-Kopplung, Key-Eingang, Meter-Umschaltung und die Klirrfaktor-Obergrenzen
(0,02 % / 0,006 % / 0,004 % bei 0 / +10 / +20 dBu).

Eigene Festlegungen, weil dazu nichts veröffentlicht ist: Kniebreite, Zeitkonstanten des Auto-Release,
Release des Limiters, Abfallzeit des Detektors, der Bereich des Limiter-Thresholds (0 … +18 dBu nach der
Frontplatte; eine andere Quelle nennt −24 … +12 dB) und alle Presets. S/C-Hochpass, Mix und Oversampling
sind Ergänzungen, die das Vorbild nicht hat.

Das ist eine eigene digitale Umsetzung nach veröffentlichten Daten, **keine Schaltungsemulation** und nicht
gegen ein Originalgerät vermessen. Dieses Projekt steht in keiner Verbindung zu Focusrite; der Name wird nur
genannt, um das Vorbild zu bezeichnen.

## Tests

| Datei | Inhalt |
|---|---|
| `tests/DspTests.cpp` | 38 Prüfungen des Regelkerns ohne JUCE: Kennlinie je Ratio, Attack- und Release-Zeiten bei 44,1 und 96 kHz, Auto-Release, Limiter-Decke, Klirrfaktor |
| `tests/Tests.cpp` | 70 Prüfungen des ganzen Plugins ohne Host: Pegelbezug, Kennlinie bei drei Abtastraten und mit Oversampling, Limiter, Stereo-Link, Key-Eingang, Hochpass, Mix, Blockgrößen, ungültige Eingangswerte, Presets, Zustand, A/B |

```bash
g++ -std=c++17 -O2 tests/DspTests.cpp -o dsp_tests && ./dsp_tests

cmake -B build -DCMAKE_BUILD_TYPE=Release -DOVCA_BUILD_TESTS=ON
cmake --build build --target ovca_tests
build/ovca_tests_artefacts/Release/ovca_tests
```

## Dateien

| Datei | Inhalt |
|---|---|
| `Source/Dynamics.h` | Regelkern: Kennlinie, Kompressor, Limiter, Stellglied (reines C++) |
| `Source/PluginProcessor.*` | Parameter, Oversampling, Sidechain, Anzeige, Presets, Zustand |
| `Source/PluginEditor.*` | Oberfläche (960 × 700), VU-Meter, Regler, Tasten |
| `Source/Presets.h` | Werkspresets |
| `packaging/build-deb.sh`, `packaging/build-macos.sh` | bauen Debian-Paket und macOS-Installer |
| `.github/workflows/build.yml` | baut und prüft VST3 und CLAP für Linux, Windows und macOS |

## Bauen

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE 8.0.6 und die [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) (für CLAP) werden
dabei automatisch geladen. Die Plugins liegen danach unter
`build/thisismadeOrangeVCA1_artefacts/Release/VST3/thisismade Orange VCA-1.vst3` und
`build/thisismadeOrangeVCA1_artefacts/Release/CLAP/thisismade Orange VCA-1.clap`.

Linux braucht vorher:
`sudo apt install libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libfontconfig1-dev`

## Installieren

Fertige Dateien liegen unter [**Releases**](../../releases/latest); Zwischenstände als Artefakte unter **Actions**.

| System | Artefakt | Installation |
|---|---|---|
| Ubuntu / Debian | `thisismade-Orange-VCA-1-ubuntu-deb` | `sudo apt install ./thisismade-orange-vca-1_*_amd64.deb` → `/usr/lib/vst3` und `/usr/lib/clap` |
| Linux ohne Paket | `thisismade-Orange-VCA-1-linux-vst3`, `thisismade-Orange-VCA-1-linux-clap` | Ordner `thisismade Orange VCA-1.vst3` nach `~/.vst3/`, Datei `thisismade Orange VCA-1.clap` nach `~/.clap/` kopieren |
| Windows | `thisismade-Orange-VCA-1-windows-vst3`, `thisismade-Orange-VCA-1-windows-clap` | nach `C:\Program Files\Common Files\VST3` bzw. `C:\Program Files\Common Files\CLAP` kopieren |
| macOS (Intel + Apple Silicon) | `thisismade-Orange-VCA-1-macos-pkg` | `.pkg` doppelt anklicken → `/Library/Audio/Plug-Ins/VST3` und `/CLAP` |
| macOS ohne Installer | `thisismade-Orange-VCA-1-macos-vst3`, `thisismade-Orange-VCA-1-macos-clap` | nach `/Library/Audio/Plug-Ins/VST3` bzw. `/Library/Audio/Plug-Ins/CLAP` kopieren |

macOS: Das Plugin ist ad hoc signiert, aber nicht von Apple notarisiert. Blockiert macOS den Installer:
Systemeinstellungen → Datenschutz & Sicherheit → „Dennoch öffnen“.

## Lizenz

Der Quellcode von thisismade Orange VCA-1 steht unter der [BSD-3-Clause-Lizenz](LICENSE).

Das Plugin wird mit JUCE 8 gebaut. JUCE selbst steht unter AGPLv3 oder einer kommerziellen JUCE-Lizenz;
für die fertig gebauten Plugin-Dateien gelten deshalb zusätzlich die Bedingungen von JUCE.
