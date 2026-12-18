# 🌍 Planetor

[![VibeCodingPraxis](https://img.shields.io/badge/Showcase-vibecodingpraxis.de-2dd4bf?style=for-the-badge)](https://vibecodingpraxis.de)
[![KI-Servicehaus](https://img.shields.io/badge/Supported%20by-ki--servicehaus.de-1e293b?style=for-the-badge)](https://ki-servicehaus.de)
[![Build & Test](https://img.shields.io/github/actions/workflow/status/AScheller/planetor/ci.yml?style=for-the-badge&label=CI%20Build%20%26%20Tests)](https://github.com/AScheller/planetor/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-7ee8c9?style=for-the-badge)](LICENSE)
[![C++20 / DirectX 12](https://img.shields.io/badge/C%2B%2B20-DirectX%2012%20%7C%20HLSL-0f766e?style=for-the-badge)](#renderer)

> **Ein Praxisprojekt von [vibecodingpraxis.de](https://vibecodingpraxis.de)** – entwickelt als reales Architektur- und Engineering-Showcase dafür, was mit strukturiertem Vibe Coding und KI-gestützter Softwareentwicklung jenseits einfacher Prototypen möglich ist.  
> Begleitet und unterstützt von **[ki-servicehaus.de](https://ki-servicehaus.de)** (*a. scheller edv-beratung* – praxisnahe KI-Integration, KI-Agenten & Automatisierung für Unternehmen).

**Planetor** ist eine eigenständige, prozedurale Welt in echter Erdgröße (**Radius 6.371 km**) für Windows x64 – komplett geschrieben in **C++20, DirectX 12 und HLSL**, **ohne Unreal Engine, Unity, Nanite oder Lumen**. Vom Orbit mit Rayleigh-Atmosphäre bis hinunter zu einzelnen 21-Vertex-Blättern mit Lichtdurchlass läuft die gesamte Simulation in Echtzeit mit **83–100 FPS** (1080p auf einer GeForce GTX 1080).

---

## 🎬 Demo-Video: Features & Engineering-Herausforderungen

https://github.com/user-attachments/assets/07b40ee6-fdb5-4af6-91eb-39974b2db315

*Direkt hier im Browser abspielbar · Alternativ: [Volle HD-Version herunterladen (`docs/planetor-demo.mp4`, 35 MB)](docs/planetor-demo.mp4)*

Das Video zeigt die 7 wichtigsten Meilensteine – jeweils mit **Feature** und der dahinterstehenden **technischen Herausforderung**:

| Kapitel | Feature-Highlight | Gelöste Engineering-Herausforderung |
| :--- | :--- | :--- |
| **01 · Orbit bis Küste** | Prozedurale Erde (6.371 km Radius), Rayleigh-Atmosphäre, volumetrische Wolken & Ozean-Wellen | Double-Precision-Kamera & Reversed-Z-Depth verhindern Z-Fighting über 7 Größenordnungen |
| **02 · Hydrologie & Wasserkreislauf** | Globales Fluss- & Seensystem (393.216 Zellen), 6.144-Säulen-Wasserkreislauf & Hochwasser | Priority-Flooding nahtlos über 6 Cube-Face-Grenzen & regionale Pegel-Simulation in Echtzeit |
| **03 · Wetter & Jahreszeiten** | Regen, Schneefall, Schmelze, 4 Jahreszeiten & echte NOAA-Sonnenstandsgleichungen (23,44°) | Eine gekoppelte Welt-Uhr steuert Sonnenwinkel, Verdunstung, Schneelast & Laubfärbung |
| **04 · Wachstum & Erosion** | 115 Jahre Waldwachstum im Zeitraffer, Wurzelkonkurrenz & 256 × 256-Sturm-Erosion | Asynchrones CPU-Catchment-Solving + GPU-Altersauswertung ohne Frame-Drops |
| **05 · Makro & Einzelblätter** | 21-Vertex-Blattgeometrie, Blattadern, Lichtdurchlass & 2K-CC0-Materialscans (42,7 MiB) | Prozedurale L-System-Botanik + kamerafolgende 1024²-Schattenkarte auf 12 m Radius |
| **06 · Waldflug & LOD (v12)** | 83–100 FPS auf GTX 1080 (1080p) bei 36–96 m/s Fluggeschwindigkeit & adaptiver Auflösung | 8-Phasen-Temporal-LOD-Maske reduziert Geometrie-Popping von v8 auf v12 um >95 % |
| **07 · Live-Editor (176 Regler)** | 22 Settings-Seiten als frei verschiebbare & zoombare Fenster (100–300 %) | Gecachte Fenster-Texturen drücken UI-Redraw im Flug von 17,4 ms auf < 1 ms |

---

## 💡 Über das Projekt: [vibecodingpraxis.de](https://vibecodingpraxis.de) & [ki-servicehaus.de](https://ki-servicehaus.de)

**Planetor** entstand im Rahmen von **[vibecodingpraxis.de](https://vibecodingpraxis.de)** als anspruchsvolles Real-World-Experiment: Wie weit kommt man mit diszipliniertem, KI-gestütztem Engineering, wenn man über 12 Iterationen (v1 bis v12) hinweg saubere Architektur, automatisierte CPU-/GPU-Tests, reproduzierbare Benchmarks und messbare Qualitätssicherung konsequent durchzieht?

- 🚀 **[vibecodingpraxis.de](https://vibecodingpraxis.de)** – Im Mittelpunkt stehen reale Praxisprojekte, erprobte Architektur-Muster, Prompting- & Verifikations-Workflows sowie ehrliche Einblicke in Herausforderungen und Grenzen moderner KI-Softwareentwicklung.
- 🏢 **[ki-servicehaus.de](https://ki-servicehaus.de)** – Dahinter steht **Andreas Scheller** (*a. scheller edv-beratung*): pragmatische KI-Beratung, KI-Agenten und Workflow-Automatisierung für den Mittelstand, Handwerk, Praxen und Kanzleien.

---

## ⚡ Schnellstart & Download

### Option A: Fertige Windows-Version herunterladen (ohne Compiler)
👉 **[Neuestes Release (`v13.2`) auf GitHub herunterladen](https://github.com/AScheller/planetor/releases/latest)** – ZIP entpacken und `Planetor.exe` direkt starten (Windows x64 mit DirectX-12-GPU).

### Option B: Selbst bauen (PowerShell)
1. **Voraussetzungen:** Windows x64, DirectX-12-fähige GPU, Visual Studio C++ x64 Build Tools & Windows SDK.
2. **Bauen & starten:**
   ```powershell
   .\build.cmd
   .\Planetor.exe
   ```
3. **Selbsttest & Benchmarks:**
   ```powershell
   .\build.cmd test
   Start-Process .\Planetor.exe -ArgumentList '--self-test' -Wait -WindowStyle Hidden
   Get-Content .\Planetor.log
   ```

### Neu in Version 13 – 13.2 (Wasser-Overhaul, Usability, DX12 & Stabilität)
- **Neuer physikalischer Wasser-Shader (v13.2, 127,8 FPS @ 1080p auf GTX 1080):**
  - **Beer-Lambert-Tiefenabsorption & Flachwasser-Kaustiken:** Durchscheinendes Küsten- & Flussbett mit animierten Kaustiken, abgedunkeltem nassem Strandsaum und feiner, mehrstufiger Brandungs-Schaumstruktur statt klobiger Schaum-Blobs.
  - **10 breitbandige, domain-gewarpte Trochoiden-Wellen + 3-Oktaven-Mikro-Ripples:** Beseitigt Karo-/Waffelmuster, ergänzt „Cat's Paws“-Windfelder auf Seen, gerichtete Fluss-Ripples und Wind-Whitecaps auf dem Ozean.
  - **Fresnel-Energieerhaltung, 2-Lobe-GGX-Glitzern, Subsurface-Scattering & Schatten auf Wasser:** Realistisches Durchleuchten von Wellenkämmen im Gegenlicht, physikalische Himmels-/Wolkenreflexionen, SSR mit 4-Schritt-Binärverfeinerung für scharfe Baum-/Bergspiegelungen sowie echte Sonnen-/Geländeschatten aufs Wasser.
- **Ein-Klick-Szenenwechsel (`< | Scenes | >` im Header, `Ctrl + E` & `[` / `]`):** Sichtbare Vor-/Zurück-Buttons direkt im Editor-Header sowie ein rechts angedockter **Scenes-Browser**, der beim Anklicken aller 28 Beispiele aus `Examples/` **offen bleibt**, sodass man die gesamte Welt live daneben durchklicken kann.
- **`Ctrl + F` – Parameter-Suche:** Durchsucht alle 176 Regler über 22 Seiten live und springt per Klick/Enter direkt zur passenden Seite (`Shift+Klick` öffnet als schwebendes Fenster).
- **`?` / `Ctrl + H` – Shortcut-Hilfe:** Zweispaltige In-App-Übersicht aller Flug-, Editor- und v13-Tastenkürzel.
- **`Ctrl + Z` / `Ctrl + Y` & `Ctrl + Shift + R`:** 64-stufiges Undo/Redo für Parameteränderungen sowie Ein-Klick-Reset der aktiven Seite.
- **`Alt + Enter` & sanfteres Fluggefühl:** Borderless-Fullscreen-Modus sowie geschmeidiges Damping für WASD/Q/E-Flugbewegungen.
- **DirectX-12- & Stabilitäts-Upgrades:** Automatische High-Performance-GPU-Auswahl (`IDXGIFactory6::EnumAdapterByGpuPreference`) für Hybrid-Laptops, parallele Shader-Kompilierung beim Kaltstart, `R11G11B10_FLOAT`-Lighting-Buffer gegen Sky-Banding und sanftes `maxPatches`-LOD-Cap bei extremen Settings.

---

## 📄 Lizenz

Dieses Projekt steht unter der **[MIT-Lizenz](LICENSE)** (`Copyright (c) 2026 Andreas Scheller`).  
Die enthaltenen 2K-Materialscans in `Materials/woodland.bc` stammen von [Poly Haven](https://polyhaven.com/license) und stehen unter **CC0 1.0** (Details und Quellen siehe [Materials/SOURCES.md](Materials/SOURCES.md)).

---

## Technical Documentation & Reference

A standalone, procedural Earth-sized world for Windows x64, written in C++20 and HLSL. Run **Planetor.exe** with **shaders**, **Materials** and **Examples** beside it. The optional **cache** directory contains compiled shader bytecode. The app compiles missing shaders on startup and rebuilds the cache after a shader source change. It requires a hardware DirectX 12 adapter and writes the log and captures beside the executable.

The sea-level radius is 6,371,000 metres. Continents, climate, terrain, water, cloud patterns and forest stands come from the seed. Geography is fictional. Seed 1847 opens in orbit.

## Independent editor windows

Choose a settings page and click **Open window** or press **F1**. Alternatively, right-click or Shift-click a settings tab. Try **Trees** and **Light**. Each of the 22 pages can have one floating window inside the Planetor viewport. Opening a page again brings it to the front. Settings are shared with the main editor and update the same world.

| Interaction | Result |
| --- | --- |
| Drag the title or dotted grip | Move just that window |
| Drag an edge or corner | Resize it without changing font size |
| Ctrl + wheel over a window, or its − / + buttons | Zoom that window |
| F2 or Ctrl + Plus / Minus | Change zoom in the focused window |
| Click the percentage or press Ctrl + 0 | Reset zoom to 100% |
| Wheel in a short window, drag its scroll bar, or Page Up / Page Down | Scroll through its controls |
| Shift + wheel over a slider | Fine adjustment |
| X or Ctrl + W | Close the focused additional window |
| F3 | Restore the focused window's size and position, keeping zoom |
| Ctrl + F3 | Close additional windows and reset the layout |
| H or Tab | Hide or restore the entire interface |

The topmost window under the pointer receives the click. Zoom ranges from 100% to 300%, limited by available width. The main editor starts at 150% or the Windows DPI scale if higher. The layout, stacking order, zoom and scroll positions are saved in `Planetor-UI.ini` beside the executable. Older layouts still load. The wheel outside the panels controls flight altitude.

For a reproducible three-window capture run the following command from the installation directory. The output is `build/scene.bmp`.

```powershell
.\Planetor.exe --capture --scene Examples/Grove.ini --width 1920 --leaf --ui-scale 150 --panel 20 24 318 680 --tool 2 1490 24 312 342 125 --tool 4 1390 490 336 342 150
```

The `--panel x y width height` option places the main window. Repeat `--tool page x y width height zoom` for other pages. Page indices start at zero. Positions are in screen pixels inside the viewport. Dimensions are unscaled units and zoom is a percentage. A panel spans at least 288 units and at most 960 physical pixels horizontally. The height is capped at its content height. Captures start with the main panel at 100% unless overridden.

## Explore

| Input | Action |
| --- | --- |
| 1 through 5 | Orbit, orbital horizon, alpine ridge, forest, coastal sunset |
| 6, 7, 8 | Jump to a river bend, lake shore or a nearby trunk |
| 9 | Load Outcrop and open the geology controls |
| F4 | Cycle through LeafLight, FernBank and Approach. Save the current scene first. |
| I | Open the leaf geometry, shading and transition settings |
| F11 | Load the next close-up and open Macro. Each example replaces the current scene. |
| M | Open the eight macro settings without moving |
| F10 | Load Spring, Summer, Autumn, Winter or Night. These examples replace the current scene. |
| Y / P / O | Open Year, Flora or Geo |
| Z | Toggle a global climate map. Try this in orbit using 1. |
| Home | Set local solar noon at the camera and enable solar motion |
| J / K | Show Rivers or Roots |
| C / L | Show Cycle or Water with local readings |
| F8 | Load Rain, Snowfall, Thaw or Highwater in sequence. Save current work first. |
| T | Start or stop the looping 20-second tour |
| Left drag | Spin the globe from orbit, steer at lower altitudes |
| Right drag or arrow keys | Steer at any altitude |
| Mouse wheel outside the panel | Change altitude with automatic horizon tilt until manually steered |
| W A S D | Move along the local tangent plane |
| Q / E | Descend / ascend |
| Shift / Ctrl | Fast / precise movement |
| N | Generate another seed |
| R | Restore the starting planet and orbit |
| H or Tab | Show or hide the controls |
| Space | Freeze or resume weather, waves and tour time |
| F5 / F9 | Save / load the selected scene slot |
| B / G | Open Erosion or Growth |
| V | Cycle through natural color, moisture and runoff, and bed change |
| F6 | Cycle through Regrowth, Watershed, Trail, Grove, Dawn, Cloudbreak, Summit, Amber, Glacier, Squall and Woodland |
| F7 | Toggle adaptive scene resolution and native resolution |
| F12 | Save the current view as a BMP, including visible controls |
| Esc | Exit |

## Planet editor

Click a panel, then drag a track. When the entire panel fits, the wheel changes the value under the pointer. Hold Shift for smaller increments at any zoom. Right-click a parameter to restore its default. Click a number or the seed to type a replacement, then press Enter or Esc. Press Space to pause while editing a still frame.

Use the Slot button to cycle through five local files named `Planetor-1.ini` through `Planetor-5.ini`. **Save overwrites the selected slot.** Each scene includes its seed, camera, clock, pause state, automatic tilt and all 176 controls, the regional growth state and the global water cycle. Files are saved in version 9. Version 2 through 8 files open with defaults for the controls added since then. F6 loads a separate example into the editor. Save your current work first. Views 1 to 8 keep the global solar clock, so a jump can take you to the night side. Home sets local noon. Older examples open with manual lighting. New terrain can remove a biome completely.

| Panel | Controls |
| --- | --- |
| Land | Sea level, vertical scale, continent frequency, coast distortion, ridge uplift, gully depth, roughness, mesh detail |
| Rock | Snow line, snow retention, snow patches, soil moisture, rock layering, stone relief, beach height, polar ice |
| Trees | Density, height, crown width, tree line, clearings, needle density, autumn color, wind sway |
| Cloud | Coverage, base altitude, layer depth, optical density, cell size, turbulence, high wisps, ray-march samples |
| Light | Local sun elevation and azimuth, intensity, sky fill, indirect light, shadows, cloud shadows, contact shading |
| Air | Rayleigh scattering, aerosols, valley mist, haze height, wind speed and heading, simulation rate, solar drift |
| Sea | Wave strength, wavelength and speed, sun glint, reflection, ocean brightness, coastal shallows and foam |
| Lens | Exposure, contrast, saturation, warmth, bloom, vignette, vertical field of view, flight speed |
| Floor | Grass density, height and dryness, stone density and size, understory light, bark brightness, leaf transmission |
| Sky | Light shafts, ground mist, cloud evolution and edge detail, storm darkness, solar disc, stars, sunset warmth |
| Physics | Water refractive index, wave gravity, rock roughness, surface wetness, slope limit for snow, wind deposits, branch load, wood stiffness |
| Erosion | Rain per step, rain steps, infiltration, evaporation, erodibility, sediment capacity, deposition and relief response |
| Growth | Stand age, years per second, growth rate, fertility, root competition, shade tolerance, light response and drought tolerance |
| Rivers | Source area, annual runoff multiplier, channel width, meander, floodplain width, lake extent, minimum basin depth, current speed |
| Roots | Spread, thickness, burial depth, fork probability, water seeking, bank retention, erosion exposure, draw range |
| Cycle | Model hours per second, equatorial temperature, lapse rate, marine humidity, evaporation, condensation, precipitation, snow point |
| Water | Snowmelt, soil storage, groundwater delay, channel and lake retention, level response, tidal range, particle density |
| Year | Solar clock, starting day and UTC, axial tilt, season speed, seasonal temperature range, climate contrast and night exposure |
| Flora | Broadleaf fraction, spread, cluster size, bud break, leaf fall, shrub cover, litter and near branch distance |
| Geo | Slab fraction, weathering, fracture relief, bedding interval, moss, fragment size, burial and boulder clusters |

### Leaf inspection and transitions

Use **F4** for a sunlit shrub, a fern, or a wider view along the approach route. The presets replace the current scene. **I** opens the settings at your current position. **M** adjusts the fine geometry radius, leaf length and vein strength. Use **P** to change the distance at which detailed crowns give way to silhouettes.

| Leaf setting | What to look for |
| --- | --- |
| Arch / droop | Curvature from the petiole to the tip, including the bend of grass and fern pinnae |
| Blade twist | Rotation about the midrib and response to movement |
| Edge serration | Small teeth along the margin, filtered when they become smaller than a pixel |
| Pigment variation | Local mottling and small marks that stay attached as leaves move |
| Through light | Yellow-green transmission when looking at a leaf from the shaded side |
| Wax sheen | Broad highlights on the illuminated side, modified by surface moisture |
| Leaf shadows | Shadow strength from close foliage. Zero skips the additional pass. |
| LOD overlap | Fraction of the transition range used for geometric blending and gradual crown replacement |

The index grid in `src/botany.h` reuses 21 vertices per blade to draw 24 triangles across six spans. Leaf veins and fine noise use local coordinates. The shader interpolates a curved normal for each blade, storing incidence and cuticle sheen in the material buffer. A 1024² shadow map covers 12 metres around the eye in light space. It follows the camera in whole texel steps and fades near the perimeter. Grass and fern geometry use the same grid within six and eight metres respectively, limited by the fine geometry setting. The contact and shadow maps remain approximations.

Detailed stems converge onto the coarse trunk chords. Distant trees and branch silhouettes share a complementary screen-space mask during the transition. The branch atlas interpolates adjacent mip levels. Shrubs and ferns retain their identity through the ground-cover range. The coarser shapes can still show through at oblique angles. A fast pan can reveal the screen-space pattern or a change in coverage.

Use `--capture --scene Examples/LeafLight.ini --leaf --ui --width 1440` for a still. The export `--leaf-frames --width 1600` produces 480 native frames at 30 fps under `build/leaves`. Allow 2.77 GB. The first two segments last four seconds each. The final eight seconds travel 17 m through the forest. Encode with `ffmpeg -framerate 30 -i build/leaves/%04d.bmp -c:v libx264 -crf 15 -pix_fmt yuv420p leaves.mp4`.

### Close flight and surface detail

Press **F11** for the bark, understory, rocks, forest floor and grove in sequence. Save current work before switching. Hold Ctrl while moving for a slower inspection. Use Q and E for height. **M** opens Macro at any position. The example cameras fly at 0.19× speed and allow a 65 cm minimum clearance. The global default is 1.25 m. Clearance follows terrain and water, so the camera can pass through branches and rocks.

| Macro control | Effect |
| --- | --- |
| Min. altitude | Minimum distance above ground or water, 0.48–3 m |
| Fine geometry | Radius for finer trunks, folded blades, grass and subdivided rocks, 5–28 m |
| Surface maps | Blend scanned color and relief into procedural surfaces |
| Micro relief | Control relief offsets and normal strength |
| Leaf length | Change individual leaf and needle length |
| Leaf veins | Adjust the midrib and secondary veins of leaves and fern fronds |
| Twigs / litter | Increase fallen material in the scanned floor blend |
| Bark scale | Stretch or compress the vertical bark pattern |

The high detail path uses 21 radial segments, seven stem sections and individual leaves folded around their midrib. Compiled shoots supply the attachment points. The coarser branch atlas remains underneath larger crowns. Close rocks gain nine smaller faces per original face above a projected radius of 45 pixels. A 256 × 256 camera-local contact map darkens soil under plants, rocks and trunks. Relief is a shading approximation. Leaf and grass edges can still look flat, and the distance transitions can be visible.

The renderer rejects trees outside both camera and shadow projections. A conservative crown bound includes branches near the frame edges. The main shadow pass uses branch silhouettes. A second local pass covers nearby grass, fern fronds and individual leaves. The climate map skips forest placement. Regional placement, root generation, weather and hydrology still use cached neighbourhoods or global fields to keep turns and seasonal changes consistent. The camera test does not remove every object hidden behind another surface.

The four 2K scans use 42.7 MiB of block-compressed texture data. See [source links and build notes](Materials/SOURCES.md) for the [Poly Haven CC0 materials](https://polyhaven.com/license). No download is needed at runtime.

For a still, run `Planetor.exe --capture --scene Examples/Bark.ini --close --ui --width 1440`. Use `--macro-frames --width 1600` for 600 frames in `build/macro` at 30 fps. Allow about 3.46 GB. Encode with `ffmpeg -framerate 30 -i build/macro/%04d.bmp -c:v libx264 -crf 16 -pix_fmt yuv420p macro.mp4`.

### Sun, seasons and climate

Start in orbit and press **Z**. Deep blue indicates water, white polar terrain, lavender alpine, pale blue tundra, teal boreal, ochre dry, green temperate, lime subtropical and dark green tropical terrain. The categories describe an artistic model of latitude, altitude, moisture and regional variation. Z hides vegetation and replaces terrain lighting so the zones are readable on both sides of the globe.

Press **F10** for five matching forest cameras on the southern hemisphere. Summer occurs near January. Winter uses stronger seasonal cooling and a six-hour wet start to build up snow. These examples are separate starting states. To see the seasons change continuously in one scene, set Year → Solar clock to 1, Season speed to 360 and Cycle → Model time to 1 h/s. One annual cycle then takes about 24 seconds. Use **Space** to hold a frame and drag Start day or Start UTC. Existing water stores persist when you change the date.

At Season speed 1 the year has 365 days, each with 24 model hours. The same clock advances the sun and the water cycle. The default 0.28 h/s gives a day of about 86 real seconds. Season speed advances the orbital phase independently for time lapse. At 0, the season stays fixed through the day. The Earth setting uses 23.44° tilt. The direction, equation of time and solar declination follow the [NOAA solar equations](https://gml.noaa.gov/grad/solcalc/solareqns.PDF). Local solar time includes longitude and the equation of time. Day length uses a geometric horizon. Leap years, atmospheric refraction, terrain horizon corrections to the readout and lunar phases are omitted. A blue ambient term keeps night scenes legible.

Each water column samples its own sun angle, with seasonal heat delayed after the solstice and smaller swings near oceans. Moist equatorial air, dry subtropics, elevation and local seed variation influence storage and vegetation. Bud break, day length, drought and seasonal cooling control the canopy. When Growth → Years per second is active, each column accumulates growth lost to cold, darkness and water stress. F5 saves this history. Editing stand age resets the growth deficit. Short-term changes leave established woody branches in place. The model approximates biological responses for visual continuity.

### Compiled plants and rocks

**P** adjusts living plants. Use **9** for an exposed boulder field and **O** for the material and shape settings. The Floor panel still sets stone density and size. Lower Branch detail to reduce close geometry while flying.

* `src/botany.h` compiles bud, internode, fork and spray transitions to tapered strips. Eight variants each of conifers, hardwoods and shrubs share a GPU buffer. Individual plants vary in size, rotation, crown spread, light response and age. Wind, branch sag and seasonal color are evaluated in the shader. Distant trees use crossed silhouettes with filtered foliage masks. Tips and leaves still use textured surfaces, which can be visible at grazing angles.
* A second state machine shapes 24 rock templates through fracture planes and weathering. The shader adds mineral bands, moss, chips, snow and changes in surface wetness. These are geometric approximations. The engine does not simulate geological time or individual stone impacts.
* The 4,208 records occupy about 197 KiB. `cache/specimens-v3.bin` contains the compiled templates and a checksum. The program recreates a missing or damaged file on startup. Change the cache version in `src/botany.h` after editing compiler rules. The 2,048 × 2,048 branch texture atlas is generated once per launch.
* For a still use `--capture --scene Examples/Autumn.ini --width 1440 --year --ui`. Other panel flags include `--flora`, `--geo` and `--zones`. The command `--season-frames --width 1440` exports 840 frames at 30 fps including the five forest scenes, rocks and a day in orbit. Allow about 3.92 GB. Encode with `ffmpeg -framerate 30 -i build/seasons/%04d.bmp -c:v libx264 -crf 16 -pix_fmt yuv420p seasons.mp4`.

### Water cycle

Press **F8** to open a rainy forest. **C** shows ground temperature, rain, snowfall and evaporation in millimetres of water per model hour. **L** shows changes in river, lake and sea levels relative to the generated terrain, soil saturation and snow water equivalent (SWE). Level changes are regional estimates, even if the camera is over dry land. Space freezes both weather and motion. Set Model time to zero to keep wind, waves and falling particles animated while storage stays fixed. At high simulation rates the solver limits itself to three five-minute steps per rendered frame.

* Try lowering Equator temp. in Rain, then letting snow build up. Raise it again to melt the stored snow. Snow point controls the transition over a 3.2 °C band. Melt is measured in millimetres of water per positive degree per model day, scaled by sunlight. The existing snow line and polar ice settings provide a persistent background layer.
* In Highwater, decrease Level response to zero to compare the same river at its reference stage. Channel lag and Lake lag control how long reservoirs hold water. Wind, solar elevation, tree density and the Erosion panel's infiltration control also enter the water budget. Rain / snow detail changes particle count independently of water mass. A value of zero skips particle rendering.
* A version 6 save includes the clock, fractional step, ocean balance and 6,144 atmospheric and surface water columns. F5 saves the current state and F9 resumes it. The four example files use a short **spin** instruction with cold and current-temperature hours to prepare repeatable starting conditions. Changing the seed or rebuilding global drainage after a change to relief starts a new water cycle.

**Model scale.** Each column aggregates 8 × 8 nodes from the drainage graph. Wind moves vapour and cloud water between columns with area correction. A prescribed marine humidity boundary exchanges water with the ocean reservoir. Condensation depends on temperature and vapour capacity. Precipitation drains liquid above a threshold. Four elevation bands store snow at 0, 1,300, 2,900 and 5,100 metres. Rain and melt infiltrate soil, recharge groundwater and feed lake and river reservoirs. Outflows follow aggregated connections weighted by upstream catchment area. The ocean balance and an idealised semidiurnal tide shift coastal water. Local rain and melt modulate wetness on the existing flow paths. The detailed erosion grid remains an accelerated terrain model with its own storm settings.

**Rendering limits.** The atmosphere atlas updates on simulation steps. It drives cloud coverage and snow across the globe. Local droplets and flakes are instanced inside a 32 m box and tested against scene depth. Wet surfaces, branch load, soil moisture, visibility and ripples respond to the current conditions. Water levels use regional storage-to-height coefficients and move the visible water surface within the generated banks. The geometric adjustment fades between 40 and 120 km from the camera. The model approximates weather and flooding at regional scale. It does not predict individual watersheds, simulate breaking waves or solve detailed floodplain hydraulics.

### Rivers, lakes and roots

Press **6** and **J**. Set **Headwater area** higher to keep only large rivers. Reduce **Annual runoff** to narrow channels and suppress small tributaries. The value in km² represents equivalent contributing area, weighted by climate. Change **Meander** and **Floodplain width** to reshape the valley. **Current speed** advects the river ripples. Press **6** again after major edits to relocate to a visible channel.

Press **7** for a lake. **Lake extent** scales the region in which the surrounding relief can flood up to the spill elevation. Set it to zero to disable lakes. Increasing **Min. basin depth** filters shallow depressions. If the seed and current settings produce no suitable site, the shortcut returns to orbit.

Press **8**, then **K**. Look at how roots emerge at the trunk and fork along the surface. Increase **Burial depth** to cover roots and increase **Erosion exposure** to reveal more in eroded soil. Set **Root draw range** to zero to switch off root meshes. The fine-root moisture and competition model still operates. **Root spread** affects both the surface geometry and the size of the resource footprint. **Bank retention** reduces erosion in likely wooded riparian areas.

### Persistence and simulation scale

* `Worlds/drain-v2-<seed>-<relief key>.bin` is a checksummed, roughly 6 MiB drainage graph. Each terrain shape and seed has its own file, including the seven relief inputs that determine elevation. A missing or invalid file triggers reconstruction. In a read-only directory the graph remains in memory. Keep the **Worlds** folder when moving a planet. Scene files store the controls, clock and position. Water styling, annual runoff and root parameters can change without rewriting drainage topology.
* `src/rivers.h` routes across 393,216 cells on a six-face sphere. Priority flooding assigns an outlet to each land cell. Spill heights and catchment area are accumulated on an acyclic network. Multiple cells can belong to the same lake. Local channels interpolate the global gradients with procedural meanders, banks and shallow water. Global cells are tens of kilometres across. Small tributaries, individual shoreline contours and tree roots are reconstructed when needed. The version 6 scene file stores regional water amounts separately from this static graph.
* A spatial index limits lookups to nearby reaches. The compute shader caches height, slopes, relative depth, moisture influence and current direction per terrain sample. The coarsest orbital patches omit sub-grid water detail. `shaders/riverbed.hlsli` also drives CPU ground queries and vegetation placement. Local runoff responds to the modified bed. A river moistens its margins even when the local rain simulation is off.
* `src/roots.h` generates nearby branching surface roots from the stand seed, growth, soil and terrain. Modules for moisture uptake and bank protection use aggregate footprints and canopy likelihood. Fine underground strands are not meshed. A background worker refreshes visible woody roots after movement or age changes. The renderer culls distant and off-screen segments. The storm solver can use a slightly different local grid at cube-face boundaries, while the global graph crosses those boundaries.
* Optional offline map export requires Python with NumPy and Pillow. Use `python tests/atlas.py Worlds/drain-v2-1847-6455511419012400243.bin drainage.png` after opening the default planet. This diagram exaggerates stream widths, plots flooded cells as blue dots, and uses the default runoff and lake thresholds. Python is unnecessary for normal gameplay.

### Try the growth and erosion examples

Press **F6** once for **Regrowth**. The stand starts at six years and advances by six years per second at the default clock rate. Press **G** to see the settings. Press **Space** to freeze time and drag **Stand age** to compare ages at exactly the same camera position. Set **Years per second** to zero to hold the age while wind and waves continue. Age stops at 220 years. Start over by moving the age slider to the left.

Press **F6** again for **Watershed**. Press **B** for the storm controls. Change **Rain steps** or **Rain per step** to recalculate the local storm. Set either to zero for the unmodified bed. Setting **Relief response** to zero keeps the moisture simulation active while disabling changes in elevation. The original **Land → Gully depth** controls the underlying procedural relief.

Press **V** once for a map of root-zone moisture and accumulated flow. Ochre is dry, green is wet and cyan marks concentrated runoff. Press **V** again for net change in bed height. Orange shows excavation, cyan shows deposition and neutral gray shows little change. Press **V** a third time to return to the natural view. The Erosion panel shows bed change in metres and the relative soil moisture directly below the camera. The overlays fade at the edge of the local simulation.

### How the models interact

* `src/basin.h` solves a discrete storm on a 256 × 256 grid on the active cube face. The grid pitch is 16 m in cube coordinates, with smaller ground spacing towards face edges. The local window spans up to about 4 km. The bed perturbation fades with altitude between 5 and 13.5 km above sea level. The underlying planet remains available at every distance.
* Each step adds rain, removes infiltration and evaporation, and routes runoff to lower neighbours using hydraulic head. Flow carries suspended sediment. The local transport capacity depends on flux and slope. Excess material settles. Erosion is accelerated and bounded by local relief. Infiltration and evaporation are fractions per step. Storm duration is expressed in model steps. Rates and terrain response are artistic controls, without calibration to a real watershed.
* A two-cell halo per step ensures matching results in the overlapping interior of successive windows on a face. Moving windows reuse source elevations. The CPU updates the catchment asynchronously during flight. The renderer uses the same displacement for terrain, the camera, shadows and plant roots. Changes appear once the solve finishes. Scene loads and explicit location jumps may pause briefly. Face boundaries can change the local drainage pattern. The local storm runs on top of the persistent global drainage system.
* `src/growth.h` evaluates seed establishment, moisture stress, sediment, slope, temperature with latitude and altitude, and the influence of nearby competitors on roots and light. Trees use a stable genetic seed and staggered recruitment times. `shaders/growth.hlsli` evaluates relative height as `(1 − exp(−0.043 × growing years × site quality × growth rate))^1.5`. The tallest neighbours affect the direction of crown growth. Moist sites also support fern-like ground cover. Competition uses estimated potential heights. The model approximates a conifer stand and approximates below-ground resource competition without tracking yearly carbon budgets or multi-generation succession.
* Age changes are evaluated on the GPU. The CPU recomputes sites when resources, species tolerances or placement change. Edits replace the current storm or growth conditions. Scrubbing the age is reversible, and saving stores the current model inputs and age.

Select **Physics** beside the title. To compare the same view at different settings, pause with Space. Try view 5 for water, view 3 for snow and view 4 for tree crowns. Resume time for wave and wind changes.

* Water combines seven wave components. Angular frequency follows the deep-water dispersion relation `ω² = g k`. The unpolarized Fresnel reflectance uses the refracted angle and the water index. Ripples change the shading normal. Regional sea level changes with stored water and the tide.
* The ground uses a GGX highlight with Smith masking. Wetness darkens exposed ground and makes the reflection narrower. Slope limits snow retention, with extra accumulation in sheltered areas depending on the wind. Fresh snow accumulates over this background and melts as temperatures rise.
* Branches follow a spiral around the trunk. The sag of each tip scales with the cube of relative branch length and the ratio of load to stiffness. Wind pressure scales with squared speed up to a limit. These tree controls use relative units.
* Ground mist uses the integral of a local exponential density along each viewing ray. Sunlight shafts sample the nearby shadow map.

Changing **Air → Solar drift**, **Sun elevation** or **Sun azimuth** switches to manual lighting. For a manually animated sunset set **Air → Solar drift** to a negative value. The light sweeps between −30° and 90° and reverses at the limits. A rate of zero freezes elevation. **Simulation rate** controls weather, water and solar movement. **Cloud → Volume samples** trades image smoothness for speed. For faster interaction, lower **Land → Mesh detail** and reduce the window size. Dense vegetation and shadow passes cost more than the orbital views.

## Flight performance

Adaptive rendering is enabled during interactive flight. The GPU timer controls scene resolution with a target of roughly 60 frames per second. The panel shows the current linear scale. The overlay and final temporal reconstruction stay at the window resolution. Press F7 or launch with `--native` for full resolution. The slider settings are preserved. Standalone captures and video exports use native resolution.

Run the repeatable flight benchmark from PowerShell. Use `--adaptive` to test adaptive resolution. Omit that flag for native resolution. Default samples are 60 per route. Use `--view 4` to run the forest route alone.

```powershell
Start-Process .\Planetor.exe -ArgumentList '--benchmark --width 1920 --samples 240' -Wait -WindowStyle Hidden
Get-Content .\Planetor.log
```

The benchmark takes five warm-up frames per route. It measures the flight update, interface and scene preparation, command submission and GPU completion, without presentation or file readback. The GPU stage columns are milliseconds, with tile baking and uploads included in the shadow interval. Display sync, changing views, first-time shader compilation and background load can affect interactive performance. Frame exports use a fixed time step and do not measure throughput.

### Forest rendering and frame times in version 12

Grass, shrub and tree detail changes use a coverage mask across eight temporal phases. The detailed shoots keep their physical length. Near and distant crown representations share prevailing growth direction, tilt and branch deformation. The overlap widens with camera movement. The main and local shadow maps keep their coverage pattern fixed to avoid a flashing shadow under a stationary sun.

A half-float in the material buffer stores direct exposure and sky aperture separately for foliage. The lighting pass combines these with green bounce, transmission and a soft reflection on exposed shoots. Close leaves have vein relief. Ground moisture now breaks up the uniformity of the scanned litter and bark weathers at raised edges. The renderer averages four blocker separations to set the sun shadow filter radius. The air scattering pass blends a second set of samples over 22–46 metres to avoid switching all its sample locations in one frame.

Each extra window uses a cached image and its own GPU buffer. Moving one changes its placement without re-rasterizing its contents. The final pass draws these windows at output resolution after temporal filtering. The GPU smoke test exercises overlap, input focus, resizing, scroll position, closing, restoring a layout and pipelined redraws.

Run `tests/transition.ps1` from the project directory for a fixed-camera test in Grove. The script moves one boundary in four 25 cm steps at 1280 × 720. It counts pixels with a change of at least 24 in any 8-bit RGB channel. The largest count for the fine geometry boundary fell from 100 in v11 to 18 in v12. The largest count for the branch boundary fell from 40 to 27. This measures a specific pose. Some foliage shimmer and silhouette changes remain, particularly on rapid turns. Mean frame-to-frame channel change in the stationary GPU test rose from 0.816 to 0.928 on the 0–255 scale.

The following measurements used a GeForce GTX 1080 with a 1920 × 1080 output, the main editor at 150%, Trees at 125% and Light at 150%. Each route ran for 240 measured frames after warm-up. The adaptive mode is the default in interactive flight.

| Forward travel | Native FPS | Native P99 | Native max | Adaptive FPS, two runs | Slowest adaptive frame |
| --- | ---: | ---: | ---: | ---: | ---: |
| 36 m/s | 93.86 | 12.24 ms | 12.65 ms | 99.11 / 95.29 | 13.23 ms |
| 64 m/s | 83.66 | 13.79 ms | 18.21 ms | 97.75 / 99.76 | 12.79 ms |
| 96 m/s | 91.07 | 12.45 ms | 13.34 ms | 96.28 / 99.43 | 12.25 ms |

One of 720 native flight frames exceeded 16.67 ms. All 1,440 adaptive flight frames and 720 adaptive close-up frames stayed within that budget. Per-route average linear render scale for adaptive flight ranged from 89.98% to 100%. The close-ups averaged 95.44–149.69 FPS. Individual frame times on a live desktop can differ. The measurements exclude monitor presentation and scene startup.

```powershell
Start-Process .\Planetor.exe -ArgumentList '--benchmark --fast --adaptive --width 1920 --samples 240 --ui-scale 150 --panel 20 24 318 680 --tool 2 1490 24 312 342 125 --tool 4 1390 490 336 342 150' -Wait -WindowStyle Hidden
Get-Content .\Planetor.log
```

Omit `--adaptive` for native resolution. Replace `--fast` with `--leaves` for close-ups. The logs are in `Benchmarks/v12-*.log`.

### Rendering and flight in version 11

Crown shapes vary by compiled specimen. Their branching patterns and height profiles range from a dominant leader to spreading forks. The close branches and individual leaves share these attachment points. The existing controls for crown width, growth, foliage, transmission, shadows and indirect light still apply. The renderer estimates a penumbra from the separation between shadow casters and receivers in the sun depth texture. The Solar disc setting also controls the width of that penumbra. A sky and ground lighting model adds reflected soil and leaf colour to shaded trunks. Small screen-space samples approximate local occlusion and indirect light. Distant trees still use intersecting planes.

The HUD has separate texture and screen coordinates. A drag updates the screen offset and the composition shader uses the same bounds for the panel and precipitation. The CPU no longer scans every pixel to generate transparency. During flight the text renderer updates visible telemetry separately from fixed controls. The benchmark includes peak scene update, UI painting and GPU times in milliseconds. These costs overlap and their peaks can come from different frames.

The active window's input and render thread runs one Windows priority step above normal. The process priority and the worker threads are unchanged. Motion integration smooths short timing variations and limits the effect of a single stall on travel. At sustained lower frame rates the camera adapts to the new frame interval. A large isolated stall can reduce the distance travelled during that interval. Simulation time and FPS counters still use wall time. Benchmark routes follow prescribed poses and do not test manual flight input.

The fixed-view transition test changed at most 100 pixels for nearby detail and 40 pixels for the tree transition at a 24/255 channel threshold. The v10 figures were 86 and 11. The new geometry affects this test. Branch attachment points now use the same trunk centreline at every level of detail. Individual silhouettes can still change in motion.

**GTX 1080 measurements at 1920 × 1080.** Each run used 240 measured frames per route at 150% panel zoom. The table shows throughput with screen presentation disabled, as in the v10 benchmark.

| Forward travel | Native FPS | Native P95 | Native max | Adaptive FPS | Adaptive P95 | Adaptive max | Adaptive linear scale |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 36 m/s | 92.78 | 12.21 ms | 13.03 ms | 98.82 | 11.33 ms | 12.20 ms | 97.78% |
| 64 m/s | 84.13 | 12.95 ms | 14.13 ms | 96.84 | 11.63 ms | 12.72 ms | 90.64% |
| 96 m/s | 87.51 | 12.71 ms | 13.32 ms | 101.44 | 11.18 ms | 12.56 ms | 90.05% |

None of the 720 native fast frames, 1,440 adaptive fast frames across two runs or 720 adaptive close-up frames exceeded 16.67 ms in the final tests. Peak UI painting time across the first adaptive flight dropped from 17.39 ms in an instrumented v10 run to 0.93 ms in v11. The tests cover the warmed-up paths with the editor visible. A run before the scheduling change reached 51.47 ms under background load, recorded in `v11-before-scheduling-fast.log`. Scheduling, display sync, scene loading and background load can still cause stalls. Conditions varied between runs.

The raw stage samples are summarized in `Benchmarks/v10-trace.log`, `v11-fast.log`, `v11-fast-adaptive.log`, `v11-fast-repeat.log` and `v11-leaves-adaptive.log`. Use `--benchmark --fast --adaptive --width 1920 --samples 240 --ui-scale 150`. Replace `--fast` with `--leaves` for the close-ups.

### Fast forest flight in version 10

Use `--benchmark --fast --adaptive --width 1920 --samples 240` to replay the same three four-second paths through Grove. Route numbers 29, 30 and 31 follow 144, 256 and 384 metres of forward travel with lateral turns. Their nominal heights above smoothed terrain are 6.5, 29 and 45 metres. Use `--fast-frames --width 1280` to export the paths to `build/fast` at 60 samples per second. The export writes 720 BMP files, about 2.5 GiB at this size.

The renderer records one frame while the previous frame runs on the GPU. Each in-flight command list has its own allocator, descriptors and upload storage. A fence limits the queue to one previous frame. The timing loop drains the final submission. Use `--serial` in benchmarks to disable overlap. Adaptive resolution now reserves additional headroom up to 100 m above the ground.

Ground plants and stones keep their positions in a rolling cache of metre cells. A simulation edit invalidates cached placement. Crown lighting follows the sun across both detailed branches and distant silhouettes. The Leaf light overlap setting widens gradually during fast motion. Near the forest floor, a local crown cover texture reduces ambient skylight under trees even when they are behind the camera. The existing occlusion, floor light, bounce and leaf transmission controls adjust the effect.

**GTX 1080 flight measurements.** The final 1920 × 1080 runs used 240 frames per path with `--ui-scale 150`. The v9 reference uses the same camera paths with the original 100% panel and serial submission. The test excludes VSync, screen presentation and initial loading. These are sample runs. Individual frames can still miss the display deadline.

| Forward speed | v9 native FPS | v10 native FPS | v10 native P95 | v10 adaptive FPS | v10 adaptive P95 | Adaptive linear scale |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 36 m/s | 79.48 | 86.39 | 12.98 ms | 97.88 | 12.74 ms | 91.71% |
| 64 m/s | 61.62 | 69.72 | 15.51 ms | 89.60 | 12.42 ms | 82.85% |
| 96 m/s | 64.01 | 72.31 | 14.76 ms | 94.73 | 12.42 ms | 82.66% |

Across the three routes, 114 of 720 native frames exceeded 16.67 ms on v9 and zero did on v10. The slowest v10 native frame took 16.37 ms. Adaptive mode reduced over-budget frames from 36 to two, with a worst frame of 20.97 ms. See `Benchmarks/v9-fast*.log` and `Benchmarks/v10-fast*.log`. The separate v10 close-up run in `Benchmarks/v10-leaves-adaptive.log` had two frames over budget in 720. The video export uses a fixed time step and full internal resolution.

**Transition check.** At the fixed Grove viewpoint and 1280 × 720, the largest number of pixels with a channel change of at least 24/255 across the four 25 cm test steps fell from 158 to 86 for `macroRange` and from 468 to 11 for `nearTrees`. See `Benchmarks/v9-transition.log` and `Benchmarks/v10-transition.log`. The two crown representations now use complementary samples over an eight-frame sequence. The sun pass keeps a fixed mask. The wind phase is tied to planet coordinates across stand changes. The test measures boundary sensitivity at one pose. Fast camera motion, thin leaves and disocclusions may still reveal individual transitions.

### GTX 1080 measurements for version 9

Run `--benchmark --leaves --width 1920 --samples 240` with and without `--adaptive`. The table uses 240 measured frames per route at 1920 × 1080 output. Adaptive flight reserves headroom for CPU submission and GPU time variation within 28 m of the ground. The linear scale column is an average. P95 is the frame time at the 95th percentile.

| Route | Native fps | Native P95 | Native max | Adaptive fps | Adaptive P95 | Adaptive max | Linear scale |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 26 LeafLight | 117.71 | 11.16 ms | 14.86 ms | 117.61 | 11.34 ms | 19.46 ms | 100% |
| 27 FernBank | 127.02 | 10.72 ms | 40.19 ms | 136.02 | 8.82 ms | 11.39 ms | 100% |
| 28 Approach | 78.92 | 15.93 ms | 19.87 ms | 86.92 | 14.60 ms | 15.60 ms | 93.74% |

The final adaptive run had one frame over 16.67 ms out of 720. Native rendering had seven. The two `Benchmarks/v9-leaves*.log` files include per-pass times and over-budget counts. The `v9-initial-*.log` runs before adjusting the adaptive controller include a 49.55 ms native outlier. Native rendering bypasses this controller. Run-to-run variation and scene loading can still produce stalls. These benchmarks exclude display synchronization. The 17 m benchmark path runs in four simulated seconds. The video traverses the same path in eight seconds.

**Transition comparison.** `tests/transition.ps1` renders the Grove camera at 1280 × 720, with time, seed and viewpoint fixed. It changes each distance threshold in four 25 cm steps, then counts pixels where an RGB channel changed by at least 24 out of 255. This measures sensitivity to the distance setting at one viewpoint. It does not measure flicker during motion. The logs are in `Benchmarks/v8-transition.log` and `Benchmarks/v9-transition.log`.

| Setting swept | v8 peak changed pixels | v9 peak changed pixels |
| --- | ---: | ---: |
| Fine geometry, 16–17 m | 1,594 | 158 |
| Branch detail, 48–49 m | 3,046 | 468 |

The transition spreads the changes across several steps. For example, the branch test in version 8 has three steps with zero strong changes followed by a single change of 3,046 pixels. The corresponding version 9 counts are 468, 422, 411 and 383.

The five existing Macro routes averaged 79.98–148.37 fps at native resolution. The longer-range forest view 4 averaged 79.39 fps. Logs are available in `Benchmarks/v9-macro.log` and `Benchmarks/v9-flight.log`.

### GTX 1080 measurements for version 8

Run `--benchmark --macro --width 1920 --samples 240`. The two `Benchmarks/v8-macro*.log` runs each sampled 1,200 moving frames after warm-up. Adaptive mode maintained 100% scale. The rightmost columns show the last frame of each route. Counts include conservative camera bounds, so an occluded tree may still be submitted.

| Route | Native fps | Native P95 | Native max | Adaptive fps | Camera candidates / placed | Detailed trees |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 21 Bark | 100.14 | 13.10 ms | 14.39 ms | 99.39 | 6,163 / 26,787 | 12 |
| 22 Undergrowth | 89.43 | 14.41 ms | 15.51 ms | 89.33 | 4,827 / 26,707 | 13 |
| 23 Granite | 86.78 | 14.59 ms | 15.74 ms | 87.34 | 2,502 / 15,280 | 5 |
| 24 Duff | 149.39 | 9.69 ms | 21.65 ms | 158.49 | 36 / 26,707 | 12 |
| 25 Grove | 88.20 | 14.45 ms | 15.82 ms | 88.57 | 7,465 / 26,707 | 15 |

The existing forest flight (`--benchmark --view 4 --width 1920 --samples 240`) averaged 87.78 fps with a 14.48 ms P95. See `Benchmarks/v8-flight.log`. These short runs use the supplied scenes. Higher densities, longer draw distances and movement into cold terrain caches can produce slower frames.

### GTX 1080 measurements for version 7

Use `--benchmark --seasons --width 1920 --samples 240`. The two logs in `Benchmarks/v7-seasons*.log` use the same six flight paths with active water, canopy and solar updates. Both runs rendered at 100% linear scale throughout. Small differences come from normal timing variation.

| Flight | Native mean FPS | Native P95 | Native slowest | Adaptive mean FPS | Adaptive P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 15 Spring | 90.76 | 14.51 ms | 20.24 ms | 87.26 | 14.51 ms |
| 16 Summer | 86.36 | 15.14 ms | 21.41 ms | 88.62 | 14.36 ms |
| 17 Autumn | 86.12 | 14.40 ms | 17.39 ms | 87.25 | 14.25 ms |
| 18 Winter | 93.26 | 13.45 ms | 14.80 ms | 89.74 | 14.64 ms |
| 19 Night | 97.41 | 13.45 ms | 16.16 ms | 98.47 | 13.02 ms |
| 20 Outcrop | 93.08 | 13.58 ms | 17.45 ms | 98.57 | 13.30 ms |

### GTX 1080 measurements for version 6

Add `--cycle` to the benchmark command above. Each 1920 × 1080 route contains 240 measured frames, four seconds of simulated flight, active water transport and the weather panel. The logs in `Benchmarks/v6-cycle-*.log` contain native and adaptive results. The adaptive run stayed at full resolution, so differences between runs reflect timing variation.

| Flight | Native mean FPS | Native P95 | Native slowest | Adaptive mean FPS | Adaptive P95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 11 Rain | 97.93 | 15.27 ms | 43.03 ms | 113.92 | 11.55 ms |
| 12 Snowfall | 106.20 | 12.24 ms | 14.53 ms | 113.37 | 11.70 ms |
| 13 Thaw | 113.33 | 11.54 ms | 13.63 ms | 119.78 | 11.28 ms |
| 14 Highwater | 107.90 | 11.98 ms | 18.78 ms | 115.55 | 11.10 ms |

Use `--cycle-frames --width 1440` to export the four scenes at 30 frames per second to `build/cycle`. For a single frame with the controls, use `--capture --scene Examples/Snowfall.ini --ui --climate --width 1440`. Use `--water` for the levels panel.

### GTX 1080 measurements for version 5

The following runs used 1920 × 1080, native resolution, 240 measured frames per route. The logs are in `Benchmarks/v5*.log`. Include `--rivers` to benchmark routes 6, 7 and 8. Measurements exclude scene jumps, initial generation, loading and presentation. F7 toggles adaptive rendering, enabled by default for interactive flight.

| Flight | Mean FPS | 95th percentile frame time | Slowest frame |
| --- | ---: | ---: | ---: |
| 1 Orbit | 85.03 | 14.89 ms | 16.56 ms |
| 2 Horizon | 70.73 | 17.03 ms | 19.05 ms |
| 3 Alpine | 122.08 | 11.16 ms | 12.14 ms |
| 4 Forest | 89.57 | 14.32 ms | 16.30 ms |
| 5 Sunset | 133.25 | 9.84 ms | 13.50 ms |
| 6 River | 107.05 | 11.78 ms | 16.56 ms |
| 7 Lake | 118.86 | 11.04 ms | 12.42 ms |
| 8 Roots | 133.34 | 9.20 ms | 13.70 ms |

### Previous measurements for version 4

Each route has 240 measured frames at 1920 × 1080. Use `--ecosystem` (routes 9 and 10 in version 5) with the benchmark command to fly through the growing stand and across the watershed. The regrowth test varies age from 6 to 115 years while moving the camera. The watershed test travels approximately 1.17 km across the local grid. The logs are in `Benchmarks/v4*.log`.

| Route | Native FPS | 95th percentile frame time | Slowest frame |
| --- | ---: | ---: | ---: |
| 1 Orbit | 96.11 | 12.86 ms | 17.43 ms |
| 2 Horizon | 99.16 | 12.75 ms | 23.99 ms |
| 3 Alpine | 122.35 | 10.82 ms | 12.35 ms |
| 4 Forest | 91.88 | 13.77 ms | 16.08 ms |
| 5 Sunset | 137.23 | 9.64 ms | 11.75 ms |
| 6 Regrowth | 83.80 | 20.22 ms | 46.64 ms |
| 7 Watershed | 165.54 | 7.69 ms | 11.03 ms |

A separate run in adaptive mode stayed at 100% render scale in both ecosystem tests. Regrowth measured 101.26 FPS with a 12.49 ms 95th percentile frame time. Watershed measured 164.26 FPS with an 8.09 ms 95th percentile. The difference between runs at the same scale illustrates timing variability. These are measurements from one machine. More demanding settings, screen presentation and scene changes can reduce performance.

## Build and verify

Install the Visual Studio C++ x64 build tools and Windows SDK. Run these commands from the project directory in PowerShell.

```powershell
.\build.cmd
.\build.cmd test
Start-Process .\Planetor.exe -ArgumentList '--self-test' -Wait -WindowStyle Hidden
Get-Content .\Planetor.log
```

Run `.\tests\leaves.ps1` for repeated close-up frames and parameter checks. Run `.\tests\transition.ps1` to quantify changes when shifting the geometry boundary with a stationary camera. The CPU suite also verifies blade triangle indices. The window test opens the leaf settings and all three F4 scenes.

Run `.\tests\macro.ps1` for repeated renders of the close-ups and individual checks of the eight Macro controls. The self-test also loads all five scenes using F11.

Run `.\tests\seasons.ps1` for render tests of sun, vegetation and all eight geology sliders. The CPU suite verifies reproducible compiled specimens, solar direction, day length, polar night, seasonal changes and growth limitation.

Run `.\tests\cycle.ps1` for render comparisons of the weather examples. The CPU suite checks water balance, transfer by wind, fixed time stepping, phase changes and water levels. The window test checks F8, pause and restoration of saved reservoirs.

Run `.\tests\physics.ps1` from the project directory for repeatability and image change tests of the eight Physics controls. This rewrites the numbered view captures and the scene capture inside `build`.

Run `.\tests\rivers.ps1` to verify disk reload and compare frames with different channel widths, lake extent and root draw range. CPU tests check drainage paths, cube-face crossings, disk consistency, channel and lake presence, and root forks.

Run `.\tests\ecosystem.ps1` for render comparisons of the storm and growth controls at a fixed time. The window test also checks the year rate and pause. CPU tests check sediment conservation, matching overlapping cells, the dry bed, reuse of source elevations, rain intensity, competition, drought and age.

The CPU tests cover seed repeatability, index bounds, elevation limits, camera frames, metre-scale movement and terrain selection. The GPU test exercises the Win32 controls, a swap-chain resize, capture readback, changing the seed and reproducing a frame byte for byte on the same machine.

## Render and replay

```powershell
.\Planetor.exe --scene Examples\Regrowth.ini --growth
.\Planetor.exe --scene Examples\Watershed.ini --map 1
.\Planetor.exe --seed 7919 --view 3
.\Planetor.exe --scene Examples\Amber.ini
Start-Process .\Planetor.exe -ArgumentList '--capture --width 1440 --scene Planetor-1.ini' -Wait -WindowStyle Hidden
Start-Process .\Planetor.exe -ArgumentList '--capture --width 1920 --ui' -Wait -WindowStyle Hidden
Start-Process .\Planetor.exe -ArgumentList '--tour-frames' -Wait -WindowStyle Hidden
ffmpeg -framerate 24 -i build/tour/%04d.bmp -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart tour.mp4
```

A single scene capture writes `build/scene.bmp`. Without a scene file, capture saves the corresponding parameter files and renders all five presets into `build/view1.bmp` through `build/view5.bmp`. Add `--view 1` through `--view 8` for one view, or `--rivers` for views 6 through 8. Omit `--ui` for a clean image. Put `--width` after the capture flag. The optional tour export writes 480 numbered BMP files under `build/tour` and uses about 1.77 GB at the default 1280 × 720. FFmpeg is only needed to encode the frames into a video.

For a 10-second time lapse run `--growth-frames --ui`. This renders 300 frames covering stand ages 0 to 115 in `build/growth`. To encode them use `ffmpeg -framerate 30 -i build/growth/%04d.bmp -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart growth.mp4`.

For a closer look, `--flight-frames` renders 900 frames into `build/flight` at 60 samples per second. Allow 3.32 GB for the BMPs at the default resolution. Encode with the same FFmpeg command using `-framerate 60 -i build/flight/%04d.bmp`.

## Renderer

* `src/world.h` generates a seeded 3D lattice and selects quadtree patches on six cube faces. The camera, patch anchors and tree placement use double precision. Terrain is projected relative to the camera with radial displacement and reversed floating-point depth. The finest tiles can resolve sub-metre vertex spacing near the viewer.
* `shaders/terrain.hlsli` defines the shared CPU and GPU elevation function. A warped continental field, mountain belts, ridge cascades and small-scale cuts drive elevation. Near-field surface normals use additional terrain evaluations.
* `src/device.h` owns the DirectX 12 swap chain, pipelines, descriptors, resource transitions, upload and capture buffers. `shaders/planet.hlsl` draws terrain and instanced vegetation, shades the surface from depth and material buffers, integrates atmospheric scattering and cloud cover, then applies edge smoothing, highlight bloom and the controls.
* `src/controls.h` implements the panel and mouse and keyboard interaction. `src/main.cpp` handles startup, navigation presets and the tour.

* `shaders/parameters.inc` provides defaults, ranges and shared names for the C++ editor and HLSL constant buffer. `src/editor.h` validates the full scene file before applying it.
* `shaders/forest.hlsli` constructs tapered trunks and paired branch fans near the viewer, crossed layers for farther trees, grass blades and stones. A 1024 × 1024 depth pass supplies local sun shadows and shaft visibility.
* `shaders/clouds.hlsli` marches a spherical cloud volume near the surface and transitions to a thinner representation at orbital distance.

* `src/residency.h` reuses elevations and tangent slopes across frames and both geometry passes. The compute shader fills newly requested tiles. The nearest patches interpolate a shared cube lattice to reduce single-precision stepping. A terrain edit or seed change invalidates the tile cache.
* `src/bough.h` constructs a deterministic atlas of twigs and needles with six reduced-resolution levels. Vegetation placement runs from camera and settings snapshots on background workers during flight.
* The renderer integrates the cloud layer at half width and half height below the cloud base. It reprojects the previous frame using the camera displacement and log depth, rejects occluded samples, and blends subpixel coverage over time. Offline stills use eight samples. The panel is drawn after filtering.

All rendering runs in the custom engine. Indirect lighting, contact shadows and water reflections sample visible geometry in screen space. Off-screen objects cannot contribute to those traces. Fast motion can still reveal cloud grain, foliage shimmer or temporal trails. Vegetation instances are local, and simplified branch shapes and detail transitions can be visible in motion. Erosion, atmospheric effects and wind are procedural approximations. The quadtree uses skirts to cover seams. This implementation has no Unreal Engine, Nanite or Lumen dependency.
