# Szenenfarbe und Tiefe in CustomMaterials (D3D11)

Mit `"scene_sampling": true` kann ein Pixelshader auf die bereits gerenderte Szene zugreifen, etwa für [Lichtbrechung](DE_PS_Refraction.hlsl) oder [Hitzeflimmern](DE_PS_Heat.hlsl). In `CustomMaterials.json` den Pixelshader unter `ps` eintragen und `vs` weglassen. So bleibt der bisherige Vertexshader erhalten.

Die [Beispieldatei](DE_CustomMaterials.example.json) zeigt die Einstellung für `DE_CHAMELEON`. Die alte Schreibweise `"scene": true` funktioniert weiterhin. Pro Material nur eine der beiden Varianten verwenden. Für alle übrigen CustomMaterials ändert sich nichts.

Der Renderer reiht Weltgeometrie, instanzierte VOBs und einzelne Submeshes von Skelettmodellen in die `TransparencyQueue` ein. Wasser, Portale und Schaum an Wasserfällen behalten ihre eigenen Renderdurchläufe.

Beim Ein- und Ausblenden eines ganzen VOBs (`GetVisualAlpha()`) zeichnet der Renderer die beiden Ghost-Pässe für Tiefe und Farbe ohne den Effekt. Das gilt auch für Skelettmodelle. Sobald das Fade-Flag zurückgesetzt ist, greift der Effekt wieder.

## Pixelshader

`DE_Scene.h` einbinden und die Funktion `float4 DE_SCENE_MAIN(DE_ScenePSInput input) : SV_Target` implementieren.

Die Szenenfarbe enthält bereits Beleuchtung und Nebel. Der Shader gibt die fertige HDR-Farbe mit Alpha 1 zurück. Das Hardware-Blending ist auch bei `BLEND`, `ADD`, `MUL` und `MUL2` ausgeschaltet. Falls nötig, die Farben im Shader mischen und ausgesparte Pixel mit `clip` verwerfen.

Der Shader muss mindestens eine der folgenden Ressourcen verwenden. Eine Deklaration allein reicht nicht aus, da der HLSL-Compiler ungenutzte Ressourcen entfernt.

| HLSL-Name | Slot | Inhalt |
| --- | --- | --- |
| `DE_SceneColor` | t30 | HDR-Farbe vor dem Zeichnen der Gruppe |
| `DE_SceneDepth` | t31 | Tiefe vor dem Zeichnen der Gruppe. Bei Reversed Z liegen größere Werte näher an der Kamera. |
| `DE_SceneFrame` | b13 | Transformation vom aktuellen View-Space in den Clip-Space des vorigen Frames, Kehrwert der Framedauer und Zeit in Sekunden |

Verwendet der Shader nur `DE_SceneFrame`, entfällt das Kopieren beider Puffer. Bei Verzerrungen die Abtastkoordinaten auf den Bildbereich begrenzen und Verdeckungen durch Objekte im Vordergrund berücksichtigen.

## Texturen und Materialwerte

Für die Gothic-Texturen und Materialkonstanten `#define DE_SCENE_SURFACE` vor `#include "DE_Scene.h"` setzen. Der Renderer bindet die Daten bei jedem Draw Call. Das Material-Alpha steht in `DE_SurfaceColor.a`. In `input.diffuse` kann der Vertexshader auch andere Daten verpacken.

Im `PS_Simple`-Einstieg gibt `CUSTOM_COLOR` die fertige Farbe direkt zurück. `DE_SCENE_SURFACE` belegt dafür `t0`, `s0` und `b0`, dieselben Slots wie die Basisressourcen `TX_Texture0`, `SS_Linear` und `cbFFData` aus `PS_Simple`. Diese Basisressourcen dürfen im selben Scene-Shader nicht zusätzlich verwendet werden. Wenn der Shader beide Ressourcensätze braucht, muss die HLSL-Schnittstelle umgebaut werden.

| HLSL-Name | Slot | Inhalt |
| --- | --- | --- |
| `DE_DiffuseMap`, `DE_NormalMap`, `DE_FxMap` | t0, t1, t2 | Diffuse-Textur mit dem aktuellen Animationsframe, Normal- und FX-Map. Bis die Diffuse-Textur geladen ist, bleibt der Platzhalter schwarz. Fehlt eine Normal- oder FX-Map, bleibt der jeweilige Slot frei. |
| `DE_SurfaceSampler` | s0 | Standard-Sampler für CustomMaterials |
| `DE_Surface` | b0 | RGBA-Farbe des ZenGin-Materials, auf 0 bis 1 normiert |
| `DE_Material` | b2 | Werte aus `MaterialInfo`, u. a. Stärke der Normal-Map, Farbe und Rauheit |

Eigene Texturen beginnen wie bisher bei t32. Die Parameter des Pixelshaders liegen auf b10, die automatisch gesetzten Parameter auf b11. `b13` ist für `DE_SceneFrame` reserviert.

## Reihenfolge und Pufferkopien

Die sortierte `TransparencyQueue` fasst direkt aufeinanderfolgende Einträge mit gleichem `Kind`, `SubKind` und gleichem Scene-Flag zu einer Gruppe zusammen. Vor dem ersten Draw Call der Gruppe kopiert der Renderer jeden benötigten Puffer einmal auf der GPU. Die CPU liest dabei keine Bilddaten zurück.

Braucht etwa ein Shader nur die Farbe und ein zweiter nur die Tiefe, kopiert der Renderer beide Puffer. Überlappen sich zwei Effekte innerhalb der Gruppe, sieht der zweite noch das Bild ohne den ersten Effekt. Der Tiefentest läuft trotzdem gegen den aktuellen Tiefenpuffer. Auch ein einzelner Draw Call ohne `scene_sampling` trennt zwei Gruppen. In der nächsten Kopie sind die bis dahin gezeichneten Objekte enthalten.

Fehlt der zweite HDR-Puffer oder ist er mit dem aktuellen Renderziel identisch, weicht der Renderer auf eine temporäre Textur aus. Scheitert eine benötigte Farb- oder Tiefenkopie, überspringt er die Gruppe und versucht es bei der nächsten erneut. Solange der Fehler besteht, erscheint die Warnung nur einmal im Log.

## Tiefe, Schatten und Bewegung

Geometrie mit `scene_sampling` überspringt den frühen Tiefenpass und den zusätzlichen Tiefenpass für transparente Weltgeometrie.

- Im späten Durchlauf schreiben nur `NONE`, `TEST` und vollständig deckende Materialien mit `MAT_DEFAULT` in den Tiefenpuffer. Bei `TEST` muss der Shader die Pixel verwerfen, die den Alphatest nicht bestehen.
- Bei `BLEND`, `ADD`, `SUB`, `MUL`, `MUL2`, `BLEND_TEST` und teiltransparenten Materialien mit `MAT_DEFAULT` bleibt der Tiefenpuffer unverändert.
- Für statische Geometrie gelten die üblichen Schattenregeln. Bei Skelettmodellen lässt der Renderer im Schattenpass nur die Submeshes mit `scene_sampling` aus. Die übrigen werfen weiterhin Schatten.

Deferred und Forward+ speichern die Transformationen wie gewohnt nach dem Zeichnen der Hauptgeometrie. Bei Skelettmodellen mit `scene_sampling` bleibt die Pose des vorigen Frames erhalten, bis die `TransparencyQueue` abgearbeitet ist.

## Nachladen im Spiel

Der Renderthread verarbeitet Anfragen zum Nachladen zu Beginn des nächsten Frames. Shadercode, Parameter und eigene Texturen lassen sich im laufenden Spiel ändern, solange die Zuordnung der Materialien gleich bleibt.

Beim Konvertieren der Welt fließen Materialeigenschaften direkt in die Vertexdaten ein. Deshalb ist ab der ersten Materialabfrage für ein Mesh ein **Neustart des Spiels** nötig, wenn man ein Material mit `scene_sampling` hinzufügt, entfernt oder neu zuordnet. Das gilt auch, wenn man die Option nur ein- oder ausschaltet.

Ändert sich die Zuordnung beim Nachladen, schreibt der Renderer einen Hinweis ins Log und behält die bisherige Konfiguration für die gesamte Datei bei. Das gilt auch bei ungültigem JSON oder wenn ein Shader für `scene_sampling` die Prüfung nicht besteht.
