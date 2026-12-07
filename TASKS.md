# Tareas de Last Descent

Cola de trabajo para Claude Code. `/siguiente-tarea` coge la primera tarea sin marcar de "Pendientes", la hace y la mueve a "Hechas".

Cómo escribir una tarea:
- Una tarea = un cambio que se puede probar en el editor.
- Pon valores concretos cuando los tengas (daño, segundos, radio...).
- Añade "Hecho cuando:" con lo que tiene que pasar para darla por terminada.
- Si una tarea necesita que la pruebes tú en el editor, márcala con `[manual]` y Claude preparará lo que pueda y te dirá qué comprobar.

## Pendientes
- [ ] El arco de la puerta de la habitación del tesoro debe ser amarillo, para señalizarla al jugador. Además, crea un modelo 3D sencillo en Blender de un candado para ponerlo en la puerta, y señalizar que está cerrada.


## Más adelante (no hacer todavía)

- Esquema de controles definitivo para PC.
- Diferenciar fuego y veneno (ahora los dos hacen daño continuo).
- Paleta de color, música y efectos definitivos.
- [ ] [manual] Ajuste de balance: con los datos de la telemetría de 5 partidas, ajustar vida de enemigos, cantidad de enemigos por sala y daño de armas para que una partida completa dure entre 10 y 20 minutos.
- [ ] [manual] Perfilado en hardware real: preparar comandos `stat unit` / `stat fps` y un perfil de Unreal Insights para la sala con más enemigos, y apuntar aquí los cuellos de botella encontrados.

## Hechas

- Fases 0 a 6 del plan técnico (ver `Docs/TDD-00.md`), salvo el balance y el perfilado en hardware real.
- Objetos pasivos ajustados a la lista de diseño (botas, chaleco, cargador, gatillo, mira, balas huecas, vacuna, imán, adrenalina, placa de la suerte). Nuevas estadísticas de munición máxima, inmunidad al veneno, imán, vida al matar a un jefe y probabilidad de armas raras; las armas tienen rareza (Lanzallamas y Rifle tóxico son raras). Tests `ZombieEscape.Items.*`.
- Piernas del jugador animadas según la dirección de movimiento: `UPlayerAnimInstance` (C++, sin Animation Blueprint) mezcla las cuatro carreras del Animation Starter Pack (adelante, atrás, izquierda, derecha) solo en las piernas, y el resto del cuerpo sigue con la animación de antes. Test `ZombieEscape.Player.LegAnimations`.
- Brazo de la pistola levantado al disparar: mientras se dispara un arma con `bRaiseArmWhenFiring` (solo la pistola), el brazo derecho toma la pose de `Idle_Pistol` apuntando al frente, con una transición de 0,1 s. Test `ZombieEscape.Player.ArmRaise`.
- Habitaciones decoradas con los kits de Kenney (`setup_kenney_assets.py`): paredes y arcos de puerta del dungeon kit en todos los niveles, props del bosque en el nivel 1, del cementerio en el 2 y del propio dungeon kit del 3 al 5, con más props cuanto más avanzado el nivel (8 en el nivel 1, +2 por nivel). Los props respetan puertas y centro; los de boss, tienda y tesoro van solo junto a las paredes. Test `ZombieEscape.Dungeon.PropLayout`.
- Cámara fija en el centro de la habitación actual: al cambiar de habitación se desplaza en 0,35 s (`RoomCameraMoveTime`). Sin mazmorra (mapas de prueba) sigue al personaje como antes.
- Cámara un 5 % más alta (brazo de 1850 a 1942,5): ahora se ve bien la puerta superior de las habitaciones.
- Piernas al correr hacia delante con la animación estándar (`ThirdPersonRun`): las carreras del Animation Starter Pack solo se mezclan hacia los lados y hacia atrás, sincronizadas con el ciclo del cuerpo (apoyo del pie izquierdo alineado).
- Estilo toon: post-proceso `M_PP_Toon` (3 niveles de luz planos y colores pastel, ajustable en `MI_PP_Toon`) y `L_Dungeon` sin sombras, sin Lumen, sin AO ni viñeteado (`setup_toon_style.py`).
- Estilo toon con colores más vivos: sin aclarado pastel y con más saturación (`PastelAmount` 0, `Desaturation` -0,4, `Brightness` 0,9).
- Suelo de colores vivos: nuevo material `M_RoomFloor` (el cubo usaba la rejilla del motor y el tinte por tipo de sala no se veía). Las salas de combate usan el color de suelo de su tema (`FloorColor`: bosque verde, cementerio violeta, mazmorra arena) y las especiales su color de tipo (`SpecialFloorBrightness`).
- Suelo con colores apagados para que destaquen enemigos y props: colores de tema más grises (musgo, violeta grisáceo, arenisca) y salas especiales más oscuras y desaturadas (`SpecialFloorBrightness` 0,4, `SpecialFloorDesaturation` 0,5).
- MCP de Blender conectado: Blender 5.3 instalado con el addon MCP for Blender activado (`Tools/Blender/install_blender_mcp_addon.py`) y servidor `mcp-for-blender` en `.mcp.json` (con `uv`, sin telemetría). Uso explicado en `CLAUDE.md`.
- Transición entre niveles: al cruzar el portal la pantalla (HUD incluido) funde a negro en 0,6 s, se genera el siguiente nivel, se muestra «Nivel N» con su título durante 2 s (El Bosque, El Cementerio, Las Mazmorras, Las Profundidades, El Abismo) y vuelve a fundir en 0,6 s; sin control del jugador mientras tanto. Tiempos y títulos en el generador (`Dungeon|Transition`).
- Monedas amarillo brillante: material sin iluminación `M_CoinGlow` (`setup_coin_material.py`) teñido con `CoinColor`; antes el cilindro usaba la rejilla gris del motor. Al no tener iluminación, el post-proceso toon no lo apaga.
- Moneda con el modelo de Blender (`SourceArt/Coin`, importado con `setup_coin_mesh.py`) en vez del cilindro, a su tamaño de 25 cm, inclinada 30° (`CoinTilt`) y girando sobre el eje vertical: desde la cámara se ve siempre como un disco o una elipse amarilla, nunca de canto. El giro de todos los pickups pasa a ser sobre el eje vertical. A la distancia de juego la moneda ocupa unos 13 px y la estrella en relieve no se distingue.
- Moneda 1,6 veces más grande (`CoinScale`, 40 cm) y con la estrella en otro color: en Blender las caras de la estrella tienen su propia ranura de material y `ACoinPickup` las tiñe de naranja oscuro (`StarColor`) sobre el amarillo brillante. A la distancia de juego (unos 21 px) la estrella se distingue; con un material con luz no se leía.
- Fondo negro: el post-proceso toon pinta de negro todo lo que está más lejos de 1 km (`BackgroundDepth`, `BackgroundColor` en `MI_PP_Toon`), así que el cielo azul ya no se ve alrededor de las salas; la luz ambiente sigue igual.
- Objeto del jefe delante de la trampilla: el jefe ya no lo suelta al morir; el generador lo coloca 2,6 m por delante del portal (hacia la cámara) al abrir la salida (`BossRewardClass`, `BossRewardOffset`).
- Lanzallamas con llamas: nuevo proyectil `AFlameProjectile` con un modelo de llama low-poly de Blender (`SourceArt/Flame`, capa naranja y núcleo amarillo, sin iluminación) que se alarga hacia atrás, crece al avanzar (`StartScale` 0,6 → `EndScale` 1,4), parpadea y gira. `setup_flame_projectile.py` importa el modelo y se lo asigna al lanzallamas.
- Botiquín en lugar de la bola roja: modelo de Blender (`SourceArt/Medkit`, caja blanca de 40 × 30 × 20 cm con cruz roja en relieve arriba y a los lados), importado con el nuevo `setup_item_meshes.py` y teñido por ranura (`BoxColor`, `CrossColor`).
- Cámara un 10 % más lejos (brazo de 1942,5 a 2136,75) y solo la sala actual a la vista: al entrar en una sala se ocultan las demás, junto con los enemigos, objetos, proyectiles y el portal que estén fuera de ella (`bShowOnlyCurrentRoom` en el generador).
- Llaves: los enemigos sueltan una llave con un 5 % de probabilidad (`AKeyPickup`, modelo de Blender en `SourceArt/Key`, azul acero, se recoge al pasar por encima y dura toda la partida). Las puertas de la sala del tesoro quedan cerradas hasta gastar una llave: con E junto a la puerta, si la sala en la que estás no tiene enemigos vivos. El HUD muestra «Llaves: N» y un aviso junto a la puerta (necesitas una llave / elimina a los enemigos / abrir). Ajustes en el generador: `bLockTreasureRooms`, `LockedDoorReach`.
- Sin retroceso de cámara al disparar (ninguna arma): el golpe de cámara por disparo queda desactivado (`bCameraRecoilOnFire` en el personaje). La cámara solo tiembla con explosiones y golpes de jefe, y al recibir daño como antes.
- Pedestal de piedra: modelo de Blender (`SourceArt/Pedestal`, 55 cm, zócalo octogonal, columna y losa) importado con `setup_item_meshes.py`. El pedestal pasa a `APickupBase` (`SetOnPedestal`, `PedestalColor`, `PedestalItemHeight`): lo usan los objetos pasivos (tesoro, jefe, tienda) y ahora todos los artículos de la tienda, también armas, botiquines y munición.
- Sin vibración de cámara al recibir daño (`bCameraShakeOnDamage` en el personaje, desactivado): la cámara solo tiembla con explosiones y golpes de jefe.
- Luz por las puertas abiertas: al otro lado de cada puerta abierta se ve una franja de luz cálida en el suelo que se desvanece hacia el negro en 3,5 m, y dentro de la sala un brillo suave junto a la puerta; las dos parpadean despacio. Materiales `M_DoorLight` y `M_DoorLightSpill` (`setup_door_light.py`), ajustes en la sala (`Room|DoorLight`). Las puertas cerradas o con llave no tienen luz.
- Modelos de Blender para los 10 objetos pasivos (botas, chaleco, cargador ampliado, gatillo, mira, balas huecas, jeringa de la vacuna, imán de herradura, corazón con rayo, placa con trébol), la caja de munición y las armas que eran cubos (escopeta, bate con clavos, lanzallamas, rifle tóxico). Los genera `Tools/Blender/build_item_models.py` y los importa `setup_item_meshes.py`, que también da a los Data Assets el modelo y el color de cada ranura (`MeshSlotColors`). Objetos a escala 1,4 sobre el pedestal (`ItemModelScale`); las armas en el suelo se tumban de lado para que se vea su perfil (`FloorPitch`).
- Fondo negro semitransparente (60 %) detrás del aviso de interacción y de la descripción de los objetos; se oculta cuando no hay aviso (`PromptBackgroundColor` en el HUD).
- Sala del tesoro sin llave en el primer piso: sus puertas se abren como las de cualquier sala; desde el piso 2 hace falta llave (`FirstLockedTreasureLevel` en el generador).
- Dinamita con Q (LT en mando): se pone a los pies del jugador, la mecha chispea 3 s y explota con 80 de daño en 350 cm (50 % en el borde) y empuje; daña también al jugador. Se empieza con 3 y los enemigos sueltan más (5 %); el HUD muestra «Dinamita [Q]: N». Cambiar de arma pasa a Tab, la rueda del ratón y LB (`setup_dynamite_input.py`). Modelo de Blender `SourceArt/Dynamite` (tres cartuchos rojos con cintas y mecha). Ajustes en `ADynamite` y en el personaje (`StartingDynamite`).
- El Carnicero se tambalea mientras está aturdido tras chocar con una pared: el cuerpo se balancea de lado (9°) y un poco hacia delante y atrás (4°) unas 1,4 veces por segundo, entrando y saliendo suave en 0,25 s (`StunSwayAngle`, `StunSwayFrequency`, `StunSwayBlendTime` en el jefe). Vale para cualquier jefe con embestida (también la Mente Colmena).
- Trampilla en el centro de la sala del jefe: está cerrada desde el principio del nivel y, al morir el jefe, sus dos mitades giran 100° hacia abajo sobre bisagras en el borde (1 s, con aceleración) y dejan ver el agujero negro, que lleva al siguiente nivel como antes. Modelos de Blender `SourceArt/TrapdoorHalf` (media puerta de tablones con flejes de hierro y asa) y `SourceArt/TrapdoorRim` (aro de piedra), importados con `setup_item_meshes.py`. Ajustes en `ALevelExitPortal` (`OpenTime`, `OpenAngle`, colores).
- Escupitajo venenoso verde brillante: los proyectiles del escupidor y de los jefes (Paciente Cero, Mente Colmena) usan el material sin iluminación de las monedas, así que el post-proceso toon ya no los apaga (`SpitColor` en el escupidor y en el jefe, `bGlow` en los parámetros del proyectil).
