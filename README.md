# GAIA — a procedural virtual ecosystem (Unreal Engine 5.9, C++)

Inspired by James Lovelock's Gaia hypothesis and Lynn Margulis's symbiogenesis: a procedurally generated
world, flora driven by cellular automata and L-systems, and fauna that evolves (boids + neural network +
genetic algorithm), all closed into one self-regulating loop. You play one creature among the others, or
switch to AUTO mode and watch life evolve on its own.

## Running

1. Open `projgaia.uproject` (build when prompted). The `Content/Gaia/Maps/L_Gaia` level opens by default.
2. Press **Play**. `AGaiaGameMode` spawns whatever is missing: lighting, sky, post-process, flora, fauna and the
   player creature. The project also runs in an empty level with no assets (it falls back to engine shapes).

To tweak the world without code, select **GaiaWorldGenerator** in the level, pick a `Preset` (or `Custom`) and a
`Seed`, and edit the parameters: the editor preview updates live.

### Command line (demos, captures)

```
UnrealEditor.exe projgaia.uproject -game -GaiaPreset=Wetlands -GaiaSeed=42 -GaiaTimeScale=2
```

| Option | Effect |
|---|---|
| `-GaiaPreset=Archipelago\|Pangaea\|AridHighlands\|Wetlands` / `-GaiaSeed=N` | starting world (overrides the level) |
| `-GaiaTimeScale=X` | speeds up the simulation (watch several generations) |
| `-GaiaCapture=Name -GaiaShotInterval=S` | automatic screenshots in `Saved/Gaia/Captures/Name` |
| `-GaiaQuitAfter=S` | exports everything, then quits after S simulated seconds |
| `-GaiaExportPlantMeshes` | exports the L-systems as `.obj` (`Saved/Gaia/Flora/Meshes`) |
| `-GaiaExposure=EV` | exposure of the auto-spawned post-process volume |

## Controls (top-down point & click)

| Input | Action |
|---|---|
| Left-click ground (hold to keep moving) | move |
| Left-click creature / plant | select it and open its card with objective buttons: Attack / Follow / Flee, Eat / Go there |
| Right-click | quick action: attack a creature, eat a plant, move to the ground |
| Esc / S | deselect / stop |
| Mouse wheel | zoom |
| 1 / 2 / 3 or click a card | choose a mutation on level-up |
| Tab or **AUTO** button | AUTO mode: the AI plays your creature, a director camera films the ecosystem |
| + / − or x1 – x8 buttons | simulation speed |
| G / P / H | next world / export all maps / toggle help |

Readability: ground ring green = herbivore, red = carnivore, orange = omnivore, cyan = you. A **red "DANGER"** name
means the creature is much stronger than you. Hovering a target shows a tooltip with the strength ratio.

In AUTO mode the HUD shows an evolution log (births, new generations, predation, mutations, deaths), population
curves (prey / predator cycles), average fitness per generation and how each species' traits drifted since the start.
Clicking a creature locks the camera on it.

## Architecture (`Source/projgaia`)

| Folder | Classes | Role |
|---|---|---|
| Core | `UGaiaEcosystemSubsystem` | central registry (world, flora, fauna, live creatures and plants, event log) |
| Core | `GaiaTypes`, `UGaiaDefaults`, `IGaiaEdible`, `GaiaExport` | shared types, default content, "edible" interface, PNG/CSV export |
| World | `FGaiaPerlinNoise`, `FGaiaWFC`, `AGaiaWorldGenerator` | fBm + Wave Function Collapse + mesh, water, collision, export |
| Flora | `FGaiaLSystem`, `AGaiaPlant`, `AGaiaFloraManager` | L-systems, Lenia, Game of Life, coral |
| Fauna | `FGaiaGenome`, `AGaiaCreature`, `AGaiaCreatureAIController`, `AGaiaEvolutionManager` | neural network, boids, genetic algorithm |
| Gameplay | `AGaiaGameMode`, `AGaiaPlayerController`, `AGaiaPlayerCreature`, `AGaiaHUD`, `AGaiaExhibitionCamera` | controls, objectives, XP/mutations, HUD, AUTO mode |

Start-up: `AGaiaGameMode::StartPlay` ensures the environment exists, then finds or spawns the world generator, the
flora manager and the evolution manager and registers them in the subsystem; creatures and plants register
themselves when spawned. Every system talks through the subsystem instead of holding references to each other.

`AGaiaPlayerCreature` inherits from `AGaiaCreature` (same body, combat, feeding and XP) and only overrides the camera
and mutation choice. Player and NPCs issue the same orders (`CommandMoveTo`, `CommandInteract`, `CommandSteer`,
`CommandGraze`); the creature resolves the contextual action (attack or eat when in range). In AUTO mode the player
controller drives the player creature with the very same `AGaiaCreatureAIController::ThinkFor` used by NPCs.
Communication uses delegates (`OnCreatureDied`, `OnLevelUp`, `OnMutationApplied`, `OnHealthChanged`) and the
`IGaiaEdible` interface. Every class is `Blueprintable`, so a child Blueprint can swap meshes, materials and data.

## World generation

* Heightmap: fractal Perlin noise (fBm) + ridged noise + domain warping + island falloff, normalized; rendered with
  bicubic resampling.
* Moisture: a second noise field, biased by `Humidity` and altitude.
* Biomes: **Wave Function Collapse** on a tile grid (ocean, reef, beach, desert, grassland, forest, swamp, mountain,
  snow), priors from altitude/moisture and adjacency constraints (ocean → reef → beach → land, snow only touches
  mountain...). Robust fallback when WFC fails.
* Exposed parameters: `Seed`, `NoiseScale`, `Roughness`, `Octaves`, `Lacunarity`, `DomainWarp`, `AltitudeScale`,
  `SeaLevel`, `IslandFalloff`, `Humidity`, `BiomeGridResolution`.
* 4 presets: Humid Archipelago, Temperate Pangaea, Arid Highlands, Primordial Wetlands.
* Export to `Saved/Gaia/World_<preset>_<seed>/`: `heightmap_16bit.png` (Landscape-ready, scale in `params.txt`),
  `biome_mask_rgb.png` (R sand, G vegetation, B rock), `biome_preview.png`, `moisture.png`, biome CSVs.

## Flora & automata

* **Stochastic parametric 3D L-system** (turtle `F f + - & ^ \ / | [ ] L`): length/radius decay per depth,
  branching angle + jitter, tropism. 4 species: Gaia-Tree, Coral-Kelp, Mycelium, Thorn-Cactus.
* Three stacked automata on the terrain grid, painted live onto the ground:
  1. **Lenia** (moss, continuous): smooth ring kernel, Gaussian growth function (`Mu`, `Sigma`, `Dt`, radius).
     World moisture shifts `Mu`, nutrients boost growth, spores reseed.
  2. **Game of Life** (mycelium): exposed birth/survival rules, births gated by moisture; it consumes moss and
     releases nutrients when it dies (decomposition).
  3. **Coral** (stochastic): spreading and bleaching on reefs.
* The **biomass** map is the food source for the fauna; exported to `Saved/Gaia/Flora/`.

## Fauna, behaviour & evolution

* **Boids**: separation, alignment, cohesion (weighted by the Sociability gene) → Paturon herds.
* **Perceptron** 10 → 6 → 4 (energy, health, biomass, food/threat/prey proximity, relative power, neighbours) →
  eat / flee / hunt / wander drives, combined with survival rules (aggro, flee, retaliate).
* **Steady-state genetic algorithm**: well-fed creatures reproduce (crossover with a nearby mate + Gaussian
  mutation), elitist archive, tournament reintroduction when a species collapses.
  Fitness = survival + food + kills + offspring + level.
* **Gaian feedback loops**: predation (Croc, Colosse), grazing the automaton, soil fertilized by droppings and
  carcasses (moss regrows faster where animals passed), and a "Symbiotic moss" mutation (photosynthesis, a nod to
  Margulis).
* Measurement: fitness-per-generation graph in the HUD, `Saved/Gaia/Evolution/evolution_log.csv` (every death)
  and `fitness_curve.csv`.

## Creatures & progression

* Modular creatures: a shared rig (head, back, tail, legs, body slots) onto which mutation mesh parts are attached
  (`SM_Gaia_*` kit, `Parts[].Mesh` with a `Parts[].FallbackMesh`).
* XP: eating and killing → levels → 3 mutation offers drawn **semi-randomly**, weighted by play style
  (killing → offensive, taking hits → defensive, exploring → mobility, eating → symbiosis).

## Tools (`Tools/`)

| Script | Role |
|---|---|
| `gen_creature_kit.py` | generates the modular creature kit (16 pieces) as `.obj` in `SourceArt/Creatures` |
| `unreal_setup_assets.py` | in-editor: materials, kit and vegetation import, Landscape textures, FBX export, level and lighting |
| `capture_session.ps1` | automated sessions (4 worlds + 10 min of evolution): screenshots + CSV into `Docs/data` |
| `render_meshes.py` | mesh contact sheets |
| `build_dossier.py` | builds `Docs/Dossier_artistique_GAIA.pdf` (art book, in French) |

Re-run the asset setup (editor closed):

```
UnrealEditor.exe projgaia.uproject -ExecutePythonScript="<path>/Tools/unreal_setup_assets.py"
```

Content (`Content/Gaia`):

* `Materials/`: `M_GaiaTerrain` (vertex-color biomes + multi-scale detail), `M_GaiaWater`, `M_GaiaVertexColor`
  (vegetation), `M_GaiaCreature` (`Color` parameter + Fresnel rim), `M_GaiaLandscape` (RGB biome mask).
* `Meshes/Creatures/SM_Gaia_*`: modular kit, each piece fitting the engine shape it replaces (FBX in `SourceArt`).
* `Meshes/Vegetation/SM_Gaia_Plant_*`: the 4 L-system species.
* `Textures/`: `T_Gaia_Heightmap` (16-bit), `T_Gaia_BiomeMask`, `T_Gaia_Moisture`.

The code loads these assets when present (`UGaiaDefaults::LoadIfExists`) and otherwise falls back to engine shapes
and materials.

### Rebuilding a world as a Landscape

1. **Landscape > Import from File**: `Saved/Gaia/World_<preset>_<seed>/heightmap_16bit.png`
   (or `Docs/data/World_Temperate_Pangaea_2024`).
2. Scale: the `Scale X/Y` and `Scale Z` values from `params.txt` (e.g. 400 / 400 / 12.7).
3. Material: `M_GaiaLandscape`, with `SizeQuads` = heightmap resolution − 1 (127).

## Documents

* `Docs/Dossier_artistique_GAIA.pdf`: art book (references, concept, process, screenshots, critical review), in French.
* `Docs/data/`: fitness curve, death log, reference world exports.
* `Docs/img/`: screenshots and contact sheets.

## Note

The `VisualStudioTools` plugin is disabled in the `.uproject`: installed in `Engine/Plugins`, it prevented
UnrealBuildTool from building (rules missing from the precompiled engine).
