# Visual Style Guide: Tactile 3D Isometric Diorama (*Tunic*-Inspired — Unreal Engine 5)

## 1. Core Visual Identity
- **Aesthetic Pillar:** Hand-crafted miniature tabletop diorama—sunlit toy architecture sculpted from matte painted clay, smooth wood, and plush felt.
- **Spatial Language:** Grid-aligned architectural blocks (beveled cliff faces, ruined limestone slabs, crisp vertical walls) contrasted against soft, rounded foliage clusters and expressive hero silhouettes.
- **Readability Rule:** Warm, sun-drenched focal paths and high-saturation primary actors set against cool teal-indigo shadows.

## 2. Camera & Framing (`UCameraComponent` / `USpringArmComponent`)
- **Rig Setup:** `USpringArmComponent` with `bDoCollisionTest = false` (handle occlusion via material dithering instead of camera snap) and `bEnableCameraLag = true` (`CameraLagSpeed = 6.0`–`8.0`).
- **Angle & Lens:** Pitch `-38°` to `-42°`, Yaw `45°`, narrow `FieldOfView = 26°`–`32°` to flatten perspective into a structured isometric-hybrid framing.
- **Tilt-Shift Miniature DoF (Post Process Volume):**
  - `DepthOfFieldFocalDistance`: Bound dynamically at runtime to the player's distance from the camera.
  - `DepthOfFieldFstop`: `2.0`–`2.8` (creates soft blur on extreme top/bottom foreground and background edges without blurring the active gameplay arena).
  - `DepthOfFieldSensorWidth`: `36.0` (keep bokeh clean and non-distracting).

## 3. Color Palette (sRGB Hex -> Linear in Materials)
*Always enter hex values in Unreal's sRGB color picker so they convert properly to Linear space. Never use pure `#000000` or `#FFFFFF`.*
- **Directional Sunlight (`UDirectionalLightComponent`):** Warm Cream `#FFF1D0` (`Intensity: 6.0–8.0 lux`, `Temperature: 5600K` if using temperature).
- **Sky / Shadow Fill (`USkyLightComponent`):** Cool Teal-Indigo `#3E5C76` (`Intensity: 1.2–1.6`, `RealTimeCapture = false` with a stylized warm/cool gradient cubemap, or `LowerHemisphereColor = #2B3A55`).
- **Lush Terrain & Foliage:**
  - Sunlit Grass Tips: `#9EF01A` / `#7CB518`
  - Midtone Turf: `#4C956C`
  - Shaded Moss: `#2C6E49`
- **Architecture & Stone:**
  - Warm Limestone (Lit): `#D8CFC0` | Shaded Stone Face: `#7D8597`
  - Ancient Obsidian / Dungeon Trim: `#1E222D`
- **Water & Sacred Magic:**
  - Shallow Water: `#48CAE4` -> Deep Water: `#0077B6`
  - Arcane Glow (Shrines, Glyphs, Potions): `#00F5D4` (cyan-mint) or `#FF006E` (magenta-ruby)
- **Hero & Gameplay Accents:**
  - Hero Focal: `#38B000` (tunic emerald) / `#E85D04` (fox amber) + `#FFF8EB` (cream)
  - Enemy / Hazard Telegraph: `#E63946`

## 4. Materials & Shaders (`M_Master_Diorama`)
Create a single parameterized Master Material (`M_Master_Diorama`) and drive assets via `MaterialInstanceConstant`:
- **Clay / Painted Toy PBR Defaults:**
  - `Roughness`: `0.78–0.92` across stone, wood, terrain, and cloth for broad, soft specular roll-off.
  - `Specular`: `0.35–0.45` (slightly below Unreal's `0.5` default to avoid plastic highlights).
  - `Metallic`: `0.0` on matte world surfaces; `0.75–0.85` (`Roughness: 0.30`) strictly on gold coins, keys, blades, and brass mechanisms.
- **Triplanar / World-Space Gradient Dirt & Moss:** Blend subtle top-down (`WorldAlignedBlend` on Z-normal) moss/sunlight tinting and bottom-up grounded darkening so modular blocks unify seamlessly.
- **Foliage & Stylized Grass (`M_Master_Foliage`):**
  - `ShadingModel`: `TwoSidedFoliage` with warm yellow-green `SubsurfaceColor` (`#80B918`).
  - **Plush Normals:** Point mesh vertex normals upward `(0, 0, 1)` or blend with a spherical normal proxy so bushes look soft and rounded rather than faceted.
  - **Player Grass Bending:** Drive a `MaterialParameterCollection` (`MPC_WorldInteraction`) with `PlayerWorldPosition` (`Vector`) to bend grass vertices radially away from the player in `WorldPositionOffset`.
- **Camera Occlusion Dither:** Include a `DitherTemporalAA` opacity mask node driven by a `SphereMask` around the camera-to-player ray so foreground walls/trees fade cleanly when blocking the hero.
- **Stylized Water (`M_Master_Water`):**
  - `Translucent` or `SingleLayerWater` shading model using `DepthFade` (`FadeDistance: 80–150`) to blend shallow `#48CAE4` into deep `#0077B6`, plus crisp white foam (`#F8F9FA`) where `DistanceToNearestSurface` < `25.0`.

## 5. Lighting & Post Process Volume (`APostProcessVolume`, `bUnbound = true`)
- **Shadows:** Enable Virtual Shadow Maps (`VSM`) or soft `CascadedShadowMaps` with `ContactShadowLength = 0.08–0.15` on the Directional Light so miniature props feel firmly planted on the ground.
- **Dappled Forest Light:** Use a `LightFunctionMaterial` on the Directional Light in wooded areas to project soft, slowly drifting leaf-canopy shadows.
- **Ambient Occlusion (Crucial for Diorama Scale):**
  - `AmbientOcclusionIntensity`: `0.75–0.90`
  - `AmbientOcclusionRadius`: `35.0–60.0` (tighter radius emphasizes tabletop contact crevices).
- **Color Grading & Tone Mapping:**
  - `Slope`: `0.95`, `Toe`: `0.60`, `Shoulder`: `0.22` (soft highlight roll-off so sunlit limestone doesn't blow out).
  - `ColorGainShadows`: Subtle cool teal push `(R: 0.92, G: 0.98, B: 1.06)`.
  - `ColorGainHighlights`: Subtle warm cream push `(R: 1.04, G: 1.01, B: 0.94)`.
- **Bloom & Exposure:**
  - `AutoExposureMethod`: `Manual` (lock exposure so camera pans across bright stone and dark ruins don't strobe).
  - `BloomMethod`: `Standard`, `BloomIntensity`: `0.35`, `BloomThreshold`: `1.2` (triggers only on emissive runes/lanterns).
- **Atmospheric Fog (`AExponentialHeightFog`):**
  - Subtle `FogDensity = 0.002–0.005`, `FogInscatteringColor = #A8DADC` (day) or `#1D3557` (dusk), `StartDistance = 1500.0` so immediate gameplay space stays crystal clear.

## 6. UI (`UMG`) & Diegetic Manual Look
- **HUD:** Minimalist UMG widgets using `SB` (Scale Box) + `Border` with rounded corners, dark slate backing (`#181D27` at `0.85` alpha), and crisp vector icons.
- **In-Game Guidebook / Menus:** Style pause/map screens like physical printed manual pages—warm paper background (`#F4EFE6`), dark ink borders (`#22252A`), gold/crimson accents, and custom geometric rune widgets.

## 7. Strict Guardrails for Claude Code
- **NO** `AutoExposure` histogram/basic defaults (always lock `Manual` exposure in `PostProcessVolume`).
- **NO** noisy photorealistic Megascans textures, high-frequency normal maps, or gritty grunge decals.
- **NO** pitch-black unlit shadows (`LowerHemisphereIsBlack` on `SkyLight` must be `false`).
- **NO** Lumen/emissive neon overload—keep `EmissiveColor` values below `1.0` on standard materials and `2.5–5.0` only on sacred/magic focal actors.