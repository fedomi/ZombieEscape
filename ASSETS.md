# Guía de estilo de assets 3D (Last Descent)

Esta guía vale para cualquier modelo 3D que Claude cree en Blender para el juego. Su objetivo es que esos modelos sean del mismo tipo que los packs de Synty del proyecto:

- POLYGON Generic, en `Content/Art/Synty/Generic`.
- POLYGON City Zombies, en `Content/PolygonCityZombies`.
- POLYGON Explorer Kit, en `Content/PolygonExplorers`.

Complementa a `STYLE.md`. STYLE.md manda en la luz, la cámara, el posproceso y la UI; esta guía manda en la geometría, el color de los modelos y su exportación. Donde chocan, la sección 9 explica cómo se resuelve.

El generador de referencia es `Tools/Blender/build_boundary_models.py` y la importación se hace con `Tools/Python/setup_boundary_props.py`. Un modelo nuevo debe seguir ese mismo camino.

## 1. Qué hace Synty (medido en los archivos del proyecto)

Los datos salen de los FBX de `SourceArt/Synty/POLYGON_Generic_SourceFiles_v3/Models`, abiertos en Blender 5.3.

- **Tipo de low poly:**
  - Facetado con normales duras: en árboles, rocas, arbustos y tocones, entre el 0 % y el 4 % de las esquinas tienen normal suavizada.
  - La única excepción es la hierba fina, que sí va suavizada.
  - Siluetas sencillas y masas grandes, sin detalle tallado en la geometría.
- **Color:**
  - No usan colores de vértice ni texturas pintadas por modelo.
  - Todos los modelos de un pack comparten un atlas de paleta: `Generic_01_A.png` (4096 × 4096) en Generic, `PolygonZombie_Texture_01_A.png` (2048²) en City Zombies y `PolygonExplorers_Texture_01_A.png` (2048²) en Explorer.
  - Cada cara tiene sus UV metidas dentro de una casilla de color liso del atlas (UV casi puntuales). En Generic, entre el 53 % y el 100 % de las caras de cada modelo están así; el resto cae en zonas con textura del propio atlas.
  - Una sola capa de UV y un solo material por modelo (`Polygon_Generic_01A`, que en Unreal es `MI_Generic_01_A`).
- **Variantes de color:**
  - El atlas trae variantes (`Alts/Generic_01_B`, `_C`…) con la misma disposición.
  - Para recolorear basta con cambiar la textura del material, no el modelo.
- **Pivote:**
  - En el centro de la huella y en el suelo.
  - En la vegetación y las rocas, la base baja entre 2 y 20 cm por debajo de cero para que el modelo «muerda» el terreno.
  - Las piezas modulares (carreteras, aceras) tienen el pivote en un borde.
- **Escala:** tamaño real, con 1 unidad = 1 m en Blender = 100 cm en Unreal.
  - Pinos de 6,8 a 9,5 m.
  - Árboles de 6 a 8,6 m.
  - Rocas de 1 a 3,4 m.
  - Arbustos de 1,4 a 1,7 m de alto.
  - Personajes de unos 1,8 m.
- **LOD:** ninguno; de 52 FBX revisados, ninguno trae LOD. Synty confía en presupuestos bajos.
- **Nombres:** `SM_<Pack>_<Categoría>_<Nombre>_<NN>`, por ejemplo `SM_Gen_Env_Tree_Pine_02` o `SM_Gen_Prop_Crate_01`. Las categorías son `Env` (entorno), `Prop`, `Bld` (edificios) y `Chr` (accesorios de personaje).

### Triángulos por modelo (Synty Generic)

| Categoría | Ejemplos medidos | Triángulos |
|---|---|---|
| Árbol de copa | Tree_01–03 | 530–724 |
| Pino | Tree_Pine_01–03 | 374–559 |
| Árbol muerto | Tree_Dead_01–03 | 150–524 |
| Arbusto | Bush_01–04 | 266–400 |
| Arbusto grande | Bush_Large_01–04 | 348–1190 |
| Roca | Rock_01–09 | 86–370 |
| Tocón | Stump_01–03 | 122–246 |
| Helecho, seta, ramita | Fern, Mushroom, Twig | 28–448 |
| Prop pequeño (caja, barril) | Crate, Barrel_Wood | 220–1800 |
| Estatua | Statue_01–05 | 994–1748 |
| Acantilado | Cliff_01–02 | 298–530 |
| Edificio de fondo | Bld_Background_01–02 | 246–392 |

### Colores reales del atlas en la naturaleza (porcentaje del área de cada categoría)

| Uso | Colores (sRGB) |
|---|---|
| Copa de árbol | `#6A7B52` (lado iluminado, 53 %) · `#586644` (sombra, 40 %) |
| Pino | `#5E654A` · `#4E543D` · tronco `#554B40` |
| Arbusto | `#4E543D` · `#5E654A` |
| Roca | `#5C5B57` · `#4C4B48` |
| Tronco y tocón | `#6B5E4E` · `#574C3F` · corte de la madera `#9B835A` |
| Árbol muerto | `#39342D` |
| Seta | `#772C25` (sombrero) · `#DBC7A9` (pie) |
| Metal (barril) | `#3F4247` · madera `#635445` |
| Hierba del suelo (`Generic_Grass.png`, media) | `#52652F` |

Son colores apagados, de valor medio y en parejas de luz y sombra. Los acentos saturados (setas rojas, llamas, el color de los personajes) son pocos y pequeños.

## 2. Presupuesto de triángulos para modelos nuevos

Los rangos siguen los de Synty, y un modelo que salga del rango necesita un motivo.

| Categoría | Triángulos |
|---|---|
| Árbol o pino grande (más de 4 m) | 300–750 |
| Árbol muerto | 250–550 |
| Arbusto o seto | 200–450 |
| Roca suelta | 80–400 |
| Tronco caído, tocón | 150–300 |
| Tumba, lápida, ataúd | 40–250 |
| Prop pequeño de suelo (velas, setas, calabaza) | 50–350 |
| Pieza de borde o muro modular (verja, muro, nichos) | 300–1100 |
| Edificio pequeño (cripta, caseta) | 400–1200 |
| Personaje | No se hacen: se usan los de Synty |

## 3. Forma

- **Masas:**
  - Formas grandes y legibles desde la cámara del juego (cenital, pitch −40°, yaw 45°).
  - Lo que no se ve desde arriba no lleva detalle.
- **Facetas:**
  - Caras planas con normales duras.
  - Las copas y los arbustos se hacen con esferas icosaédricas de subdivisión 2 (80 triángulos) deformadas al azar, de 3 a 6 por modelo, no con una sola esfera lisa.
  - Los pinos se hacen con 4 o 5 pisos de 12 lados, con un anillo intermedio empujado hacia fuera y el borde inferior dentado.
- **Biseles:** de 1 a 3 cm y de un solo segmento en las aristas de piedra y madera, para que la luz las marque.
- **Proporciones:** algo más gruesas que en la realidad. Troncos anchos, lápidas gruesas, barrotes de al menos 3,5 cm, para que no desaparezcan a 40 m de cámara.
- **Base:** los modelos naturales se hunden de 2 a 8 cm en el suelo; los de piedra trabajada se apoyan en un zócalo.
- **Sin:** caras ocultas grandes, geometría con agujeros abiertos a la cámara, ni detalle de menos de 2 cm.

## 4. Color y texturas

- **Atlas:**
  - Cada modelo nuevo usa el atlas de Synty Generic (`Generic_01_A.png`).
  - Cada cara lleva sus UV en el centro de una casilla de color liso, como hace Synty, y no se pinta ninguna textura propia.
  - Así el modelo comparte material, paleta y variantes con los assets de Synty.
- **Paleta:**
  - Se elige un color objetivo para cada parte y el generador busca la casilla lisa más cercana del atlas (`Atlas.uv()` en `build_boundary_models.py`).
  - En la naturaleza se usan exactamente los colores de la tabla de arriba, que son los de los árboles y rocas de Synty.
  - La paleta en uso está en la tabla de abajo.
- **Parejas de luz y sombra:** cada parte lleva un color base y otro para las caras que miran arriba o abajo (`top` y `bottom` en el generador), igual que Synty separa la copa iluminada de la sombra.
- **Acentos:** muy pocos y pequeños. Llamas `#EBA236`, setas `#772C25` y calabazas `#96532C`. El rojo de peligro `#E63946` de STYLE.md queda para enemigos y efectos.
- **Prohibido:** colores de vértice, texturas por modelo, mapas de normales, y negro o blanco puros.

| Parte | Objetivo | Casilla del atlas usada |
|---|---|---|
| Hojas, iluminadas / sombra / oscuras | `#6A7B52` / `#586644` / `#4E543D` | las mismas |
| Pino, iluminado | `#5E654A` | `#5E654A` |
| Pino del cementerio | `#3F4535` | `#384135` |
| Piedra labrada, iluminada / media / sombra | `#8E8A80` / `#77736B` / `#5E5B56` | `#8B8983` / `#77746D` / `#5C5B57` |
| Roca | `#5C5B57` / `#4C4B48` | las mismas |
| Hierro | `#3F4247` | `#3F4247` |
| Corteza / corteza oscura / corte | `#6B5E4E` / `#574C3F` / `#9B835A` | las mismas |
| Madera muerta | `#39342D` / `#554B40` | las mismas |
| Hueco de nicho | `#25221F` | `#261F1E` |
| Tierra | `#5A4A3A` | `#574C3F` |
| Cera, flores | `#DBC7A9` | `#DBC7A9` |

## 5. Materiales en Unreal

- **Modelos con atlas:**
  - Usan `MI_Generic_01_A`, la misma instancia que los modelos de Synty Generic.
  - Su material padre es `M_LD_Atlas` (en `Content/Art/Materials`). Lleva la rugosidad 0,86 y el especular 0,4 de arcilla de STYLE.md, más dos ajustes comunes: `Saturation` 1,25 y `Brightness` 1,1.
  - Cambiar esos ajustes cambia por igual a Synty y a nuestros modelos, que es lo que mantiene la homogeneidad.
- **Suelo de los niveles al aire libre:**
  - Usa `M_LD_Ground`, la hierba de Synty (`T_Generic_Grass`, junto al resto del contenido de Synty) repetida en coordenadas de mundo cada 9 m.
  - Cada tema la tiñe con `FloorColor` (sala) y `BoundaryGroundColor` (exterior).
- **Nada de metal salvo en los objetos de oro y las armas:** son las únicas excepciones de STYLE.md y tienen sus propios materiales.

## 6. Pivote, orientación y escala

- 1 unidad de Blender = 1 m. El FBX se exporta con `apply_unit_scale` y Unreal lo recibe en centímetros.
- **Pivote:** centro de la huella, en el suelo (z = 0), menos el hundimiento de la base.
- **Piezas de borde** (vallas, muros, setos, tumbas en fila): se modelan a lo largo de X con la cara que da a la sala hacia −Y, porque la sala las gira.
- **Escala en el juego:**
  - Los props de sala de Synty se usan reducidos (árboles entre 0,40 y 0,55, rocas y arbustos entre 0,30 y 0,55) para que quepan en salas de 16 m.
  - Los modelos propios se hacen ya a escala de juego: pinos del borde de 3,7 a 6 m, lápidas de 1 a 1,4 m y una cripta de 3,5 m.

## 7. Nombres y carpetas

- **Blender:** cada modelo tiene una función en `Tools/Blender/build_boundary_models.py`, que se registra en `MODELS` con su nombre, su hundimiento y su semilla.
- **Archivos fuente:** `SourceArt/Boundary/SM_<Nombre>.fbx`, más un `.blend` de conjunto.
- **Unreal:** `/Game/Art/Boundary/SM_<Nombre>`, importado por script, nunca a mano.
- **Nombre:** `SM_<Nombre>` en inglés y en PascalCase, con sufijo `_A`/`_B` para variantes (`Pine_A`, `RoundTree_B`). Si un modelo nuevo forma parte de una familia de Synty, se sigue su categoría en el nombre.

## 8. Exportación e importación

- **Blender (FBX):**
  - Solo mallas.
  - `mesh_smooth_type="FACE"`, que da normales duras.
  - `apply_unit_scale=True`.
  - `path_mode="STRIP"`.
  - Sin animación.
  - Una capa de UV y un hueco de material llamado `MI_Generic_01_A`.
- **Unreal** (`setup_boundary_props.py`):
  - Importa normales.
  - Ignora colores de vértice.
  - No importa materiales.
  - Asigna `MI_Generic_01_A`.
  - Pone colisión simple de caja.
  - Combina las mallas.
- **LOD:** ninguno, como Synty. Si algún día hace falta, se usarían LOD automáticos de Unreal.

## 9. Diferencias con STYLE.md y cómo se resuelven

| Tema | STYLE.md | Synty / esta guía | Resolución |
|---|---|---|---|
| Saturación de la paleta | Verdes vivos (`#9EF01A`, `#4C956C`) | Verdes apagados (`#6A7B52`) | Los modelos usan los colores de Synty para casar con los personajes y props. El toque vivo de STYLE.md sale de la luz cálida y del ajuste común `Saturation` 1,25 de `M_LD_Atlas`, igual para todos. |
| Piedra caliza | `#D8CFC0` | El atlas no tiene esa piedra clara | Piedra `#8B8983`, la más cercana dentro del rango de valores de Synty; bajo el sol cálido se ve como caliza clara. Con `#D8CFC0` las tumbas se quemaban a blanco. |
| Normales «mullidas» del follaje | Normales hacia arriba y `TwoSidedFoliage` | Facetado duro | Se sigue a Synty (facetado) para que todos los modelos casen. Queda como posible mejora para todo el follaje a la vez. |
| `M_Master_Diorama` único | Un material maestro | Atlas y material de Synty | `M_LD_Atlas` es el maestro de los modelos con atlas y aplica los valores de arcilla de STYLE.md. |
| Escala | No la fija | Tamaño real | Synty se reduce en las salas y los modelos propios se hacen a escala de juego (sección 6). |

## 10. Checklist antes de dar un modelo por bueno

- [ ] Está en `build_boundary_models.py`, se genera sin abrir Blender (`blender -b ... -- <Nombre>`) y sale en `SourceArt/Boundary`.
- [ ] Sus triángulos están dentro del rango de su categoría (sección 2); el generador los imprime.
- [ ] Todas las caras son planas (normales duras) y no hay caras ocultas grandes.
- [ ] Cada cara tiene sus UV en una casilla lisa del atlas, sin colores de vértice ni texturas propias.
- [ ] Los colores salen de la tabla de la sección 4, o de su misma familia si son nuevos.
- [ ] El pivote está en el centro de la huella y en el suelo; las piezas de borde van a lo largo de X con el frente hacia −Y.
- [ ] Mide lo que debe a escala de juego, comparado con el personaje de 1,8 m.
- [ ] Se importa con `setup_boundary_props.py`, usa `MI_Generic_01_A` y tiene colisión si bloquea.
- [ ] Se ha revisado en una captura del juego junto a assets de Synty, con la cámara del juego.
