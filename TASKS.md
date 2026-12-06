# Tareas de Last Descent

Cola de trabajo para Claude Code. `/siguiente-tarea` coge la primera tarea sin marcar de "Pendientes", la hace y la mueve a "Hechas".

Cómo escribir una tarea:
- Una tarea = un cambio que se puede probar en el editor.
- Pon valores concretos cuando los tengas (daño, segundos, radio...).
- Añade "Hecho cuando:" con lo que tiene que pasar para darla por terminada.
- Si una tarea necesita que la pruebes tú en el editor, márcala con `[manual]` y Claude preparará lo que pueda y te dirá qué comprobar.

## Pendientes
- [ ] Importar y utilizar assets localizados en /Content/Kenney/ para poblar las habitaciones. Son environment props mayormente, de paredes, puertas, árboles, etc. Utiliza los assets de /kenney_mini-forest_1.0/ para el primer nivel, y los de /kenney_graveyard_kit_5.0/ para el segundo. Utiliza los assets de /kenney_modular-dungeon-kit_1.0/ para las paredes de cada habitación en todos los niveles.
- [ ] La cámara no seguirá al personaje, sino que apuntará al centro de la habitación en curso. Cuando se cambie de habitación, la camará hará un movimiento rápido hacia su nueva posición.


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
