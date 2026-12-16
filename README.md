# Projet GAIA — écosystème virtuel procédural (Unreal Engine 5.9, C++)

Inspiré de l'hypothèse Gaïa (James Lovelock) et de la symbiogenèse (Lynn Margulis) : un monde généré
procéduralement, une flore régie par des automates cellulaires et des L-systems, une faune qui évolue
(boids + réseau de neurones + algorithme génétique), le tout bouclé en un système auto-régulé.

## Lancer

1. Ouvrir `projgaia.uproject` (compiler si demandé). Le niveau `Content/Gaia/Maps/L_Gaia` s'ouvre par défaut.
2. **Play**. Le `AGaiaGameMode` crée ce qui manque : lumière, ciel, post-process, flore, faune et créature du joueur.
   Le projet tourne aussi dans un niveau vide, sans aucun asset (repli sur les formes du moteur).

Pour régler le monde sans code : sélectionner **GaiaWorldGenerator** dans le niveau, choisir un `Preset`
(ou `Personnalisé`) et une `Seed`, modifier les paramètres : l'aperçu se met à jour dans l'éditeur.

### Ligne de commande (démo, captures)

```
UnrealEditor.exe projgaia.uproject -game -GaiaPreset=Wetlands -GaiaSeed=42 -GaiaTimeScale=2
```

| Option | Effet |
|---|---|
| `-GaiaPreset=Archipelago\|Pangaea\|AridHighlands\|Wetlands` / `-GaiaSeed=N` | monde de départ (prioritaire sur le niveau) |
| `-GaiaTimeScale=X` | accélère la simulation (observer plusieurs générations) |
| `-GaiaCapture=Nom -GaiaShotInterval=S` | captures automatiques dans `Saved/Gaia/Captures/Nom` |
| `-GaiaQuitAfter=S` | exporte tout puis quitte après S secondes simulées |
| `-GaiaExportPlantMeshes` | exporte les L-systems en `.obj` (`Saved/Gaia/Flora/Meshes`) |
| `-GaiaExposure=EV` | exposition du post-process créé automatiquement |

## Contrôles (point & clic vue de dessus)

| Entrée | Action |
|---|---|
| Clic gauche / droit (maintenu possible) | se déplacer ; sur une créature : attaquer ; sur une plante : manger |
| Molette | zoom |
| 1 / 2 / 3 | choisir une mutation lors d'une montée de niveau |
| S | stop |
| Tab | mode exposition (caméra automatique, habillage plein écran) |
| G | monde suivant (preset suivant + nouvelle graine) |
| P | exporter toutes les cartes |
| H | afficher / masquer l'aide |

Lisibilité : anneau au sol vert = herbivore, rouge = carnivore, orange = omnivore, cyan = vous.
Nom en **rouge "DANGER"** = créature bien plus forte que vous : fuyez.
Couleur des mutations : rouge offensif, brun défensif, bleu/violet mobilité, vert symbiose.

## Architecture (`Source/projgaia`)

| Dossier | Classe | Rôle |
|---|---|---|
| Core | `UGaiaEcosystemSubsystem` | registre central (monde, flore, faune, créatures, plantes) |
| Core | `GaiaTypes`, `UGaiaDefaults`, `IGaiaEdible`, `GaiaExport` | types partagés, contenu par défaut, interface « comestible », export PNG/CSV |
| World | `FGaiaPerlinNoise`, `FGaiaWFC`, `AGaiaWorldGenerator` | **Partie 1** : fBm + Wave Function Collapse + mesh + export |
| Flora | `FGaiaLSystem`, `AGaiaPlant`, `AGaiaFloraManager` | **Partie 2** : L-systems, Lenia, Jeu de la Vie, corail |
| Fauna | `FGaiaGenome`, `AGaiaCreature`, `AGaiaCreatureAIController`, `AGaiaEvolutionManager` | **Partie 3** : réseau de neurones, boids, GA |
| Gameplay | `AGaiaGameMode`, `AGaiaPlayerController`, `AGaiaPlayerCreature`, `AGaiaHUD`, `AGaiaExhibitionCamera` | contrôles, XP/mutations, HUD, mode exposition |

Héritage : `AGaiaPlayerCreature` hérite de `AGaiaCreature` (même corps, combat, alimentation, XP) et ne
surcharge que la caméra et le choix des mutations. Le joueur et les PNJ donnent les mêmes ordres
(`CommandMoveTo`, `CommandInteract`, `CommandSteer`, `CommandGraze`) ; la créature déclenche l'action
contextuelle (attaque à portée, manger à portée). La communication passe par des delegates
(`OnCreatureDied`, `OnLevelUp`, `OnMutationApplied`, `OnHealthChanged`) et l'interface `IGaiaEdible`.
Toutes les classes sont `Blueprintable` : un Blueprint enfant peut remplacer meshes, matériaux et données.

## Partie 1 — Génération du monde

* Heightmap : bruit de Perlin fractal (fBm) + crêtes (ridged) + distorsion de domaine + effet île, normalisé.
* Humidité : second bruit, biaisé par `Humidity` et l'altitude.
* Biomes : **Wave Function Collapse** sur une grille de tuiles (océan, récif, plage, désert, prairie, forêt,
  marais, montagne, neige) ; a priori issus de l'altitude/humidité, contraintes de voisinage
  (océan → récif → plage → terres, la neige ne touche que la montagne...). Repli robuste en cas d'échec.
* Paramètres exposés (≥ 5) : `Seed`, `NoiseScale` (échelle), `Roughness` (rugosité), `Octaves`, `Lacunarity`,
  `DomainWarp`, `AltitudeScale` (altitude), `SeaLevel`, `IslandFalloff`, `Humidity`, `BiomeGridResolution`.
* 4 presets : Archipel humide, Pangée tempérée, Hautes terres arides, Marécages primordiaux.
* Export `Saved/Gaia/World_<preset>_<seed>/` : `heightmap_16bit.png` (importable en Landscape, l'échelle
  est donnée dans `params.txt`), `biome_mask_rgb.png` (R sable, G végétation, B roche — pour un Landscape
  Material à 3 couches), `biome_preview.png`, `moisture.png`, `biomes_per_vertex.csv`, `biomes_wfc_grid.csv`.

## Partie 2 — Flore & automates

* **L-system paramétrique stochastique 3D** (tortue F f + - & ^ \ / | [ ] L) : longueur/rayon décroissants
  par profondeur, angle de branchement + jitter, tropisme. 4 espèces : Arbre-Gaïa, Corail-Algue, Mycélium, Cactus.
* Trois automates superposés sur la grille du terrain, peints en direct sur le sol :
  1. **Lenia** (mousse, continu) : noyau annulaire lisse, fonction de croissance gaussienne (`Mu`, `Sigma`, `Dt`,
     rayon). L'humidité du monde décale `Mu` ; les nutriments boostent la croissance ; spores = régénération.
  2. **Jeu de la Vie** (mycélium) : seuils de naissance/survie exposés, naissance seulement si humidité ≥ seuil ;
     contamine la mousse ; à sa mort libère des nutriments (décomposition).
  3. **Corail** (stochastique) : propagation / blanchissement sur les récifs.
* Carte de **biomasse** = nourriture de la partie 3 ; export `Saved/Gaia/Flora/`.

## Partie 3 — Faune, comportement & évolution

* **Boids** : séparation, alignement, cohésion (pondérés par le gène Sociabilité) → troupeaux de Pâturons.
* **Perceptron** 10 → 6 → 4 (énergie, PV, biomasse, proximité nourriture/menace/proie, puissances relatives,
  voisins) → envies manger / fuir / chasser / errer, combiné à des règles de survie (aggro, fuite, riposte).
* **Algorithme génétique** (steady-state) : reproduction quand bien nourri (croisement avec un partenaire
  proche + mutation gaussienne), archive élitiste, réintroduction par tournoi si une espèce s'effondre.
  Fitness = survie + nourriture + chasse + descendance + niveau.
* **Relations gaïennes** : prédation (Croc, Colosse), broutage de l'automate, fertilisation du sol par
  les déjections et les carcasses (la mousse repousse mieux là où les animaux sont passés), mutation
  « Mousse symbiotique » (photosynthèse — clin d'œil à Margulis).
* Mesure : courbe de fitness par génération dans le HUD (comparaison 1ʳᵉ / dernière génération),
  `Saved/Gaia/Evolution/evolution_log.csv` (chaque mort) et `fitness_curve.csv`.

## Axe Unreal

* Créatures modulaires : rig commun (emplacements tête, dos, queue, pattes, corps) sur lesquels se greffent
  les morceaux de mesh des mutations (kit `SM_Gaia_*`, champ `Parts[].Mesh`, repli `Parts[].FallbackMesh`).
* Système d'XP : manger et tuer → niveaux → 3 mutations proposées, tirées de façon **semi-aléatoire**
  (pondérées par le style de jeu : tuer → offensif, encaisser → défensif, explorer → mobilité, manger → symbiose).
* IA : aggro / fuite / riposte, attaque à portée, manger à portée, brouter.

## Assets et outils (`Tools/`)

| Script | Rôle |
|---|---|
| `gen_creature_kit.py` | génère le kit modulaire de créatures (16 pièces) en `.obj` dans `SourceArt/Creatures` |
| `unreal_setup_assets.py` | dans l'éditeur : matériaux, import du kit et de la végétation, textures Landscape, export FBX, niveau |
| `capture_session.ps1` | sessions automatiques (4 mondes + 10 min d'évolution) : captures + CSV dans `Docs/data` |
| `render_meshes.py` | planches d'illustration des meshs pour le dossier |
| `build_dossier.py` | génère `Docs/Dossier_artistique_GAIA.pdf` |

Relancer la mise en place des assets (éditeur fermé) :

```
UnrealEditor.exe projgaia.uproject -ExecutePythonScript="<chemin>/Tools/unreal_setup_assets.py"
```

Contenu (`Content/Gaia`) :

* `Materials/` : `M_GaiaTerrain` (couleurs de biomes par sommet), `M_GaiaVertexColor` (végétation),
  `M_GaiaCreature` (paramètre `Color` + liseré Fresnel), `M_GaiaLandscape` (masque RGB des biomes).
* `Meshes/Creatures/SM_Gaia_*` : kit modulaire, chaque pièce dans le volume de la forme du moteur qu'elle remplace.
  FBX dans `SourceArt/Creatures/FBX`.
* `Meshes/Vegetation/SM_Gaia_Plant_*` : les 4 espèces L-system (FBX dans `SourceArt/Vegetation/FBX`).
* `Textures/` : `T_Gaia_Heightmap` (16 bits), `T_Gaia_BiomeMask` (R sable/désert, G végétation, B roche/neige), `T_Gaia_Moisture`.

Le code charge ces assets s'ils existent (`UGaiaDefaults::LoadIfExists`) et retombe sinon sur les formes et
matériaux du moteur.

### Recréer le monde en Landscape

1. Mode **Landscape > Import from File** : `Saved/Gaia/World_<preset>_<seed>/heightmap_16bit.png`
   (ou `Docs/data/World_Pangee_temperee_2024`).
2. Échelle : valeurs `Scale X/Y` et `Scale Z` indiquées dans `params.txt` (ex. 400 / 400 / 12.7).
3. Matériau : `M_GaiaLandscape` ; paramètre `SizeQuads` = résolution de la heightmap - 1 (127).

## Documents

* `Docs/Dossier_artistique_GAIA.pdf` : dossier artistique (références, concept, process, captures, réflexion critique).
* `Docs/data/` : courbe de fitness, journal des morts, exports des mondes de référence.
* `Docs/img/` : captures et planches.

## Note

Le plugin `VisualStudioTools` est désactivé dans le `.uproject` : installé dans `Engine/Plugins`, il empêchait
UnrealBuildTool de compiler (règles absentes de l'engine précompilé).
