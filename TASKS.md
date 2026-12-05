# Tareas de Last Descent

Cola de trabajo para Claude Code. `/siguiente-tarea` coge la primera tarea sin marcar de "Pendientes", la hace y la mueve a "Hechas".

Cómo escribir una tarea:
- Una tarea = un cambio que se puede probar en el editor.
- Pon valores concretos cuando los tengas (daño, segundos, radio...).
- Añade "Hecho cuando:" con lo que tiene que pasar para darla por terminada.
- Si una tarea necesita que la pruebes tú en el editor, márcala con `[manual]` y Claude preparará lo que pueda y te dirá qué comprobar.

## Pendientes

- [ ] Objetos pasivos: contrastar los diez objetos de `Tools/Python/setup_phase56_assets.py` con el documento de diseño y ajustarlos a esta lista: Botas de corredor (más velocidad), Chaleco táctico (más vida máxima), Cargador ampliado (más munición máxima), Gatillo ligero (más cadencia), Mira telescópica (más alcance), Balas huecas (más daño), Vacuna experimental (inmunidad al veneno), Imán de chatarra (atrae munición y monedas), Adrenalina (cura algo de vida al matar a un jefe), Placa de la suerte (más probabilidad de armas raras). Hecho cuando: los diez Data Assets coinciden con la lista y compila.
- [ ] Animar las piernas del personaje correctamente, según se mueva hacia adelante, hacia atrás o hacia los lados.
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
