---
name: todas-las-tareas
description: Implementa una tras otra todas las tareas pendientes de TASKS.md, con verificación, commit y marca de hecha por cada una.
disable-model-invocation: true
---

Haz todas las tareas sin marcar de la sección "Pendientes" de `TASKS.md`, en orden. Si me pasas un texto como argumento ($ARGUMENTS), haz solo las tareas que coincidan con ese texto. Nunca toques las de "Más adelante (no hacer todavía)".

## Antes de empezar

1. Lee `TASKS.md` y haz la lista de tareas. Si no queda ninguna en "Pendientes", dímelo y para.
2. Revisa todas las tareas de golpe y junta en una sola ronda de preguntas lo que necesites saber:
   - dudas o valores que falten y no puedas deducir del código ni de `Docs/`;
   - un plan breve para cada tarea grande (varios sistemas o más de unos 5 archivos).
   Pregúntamelo todo junto, para no pararte a mitad. Si no hay nada que preguntar, empieza directamente.
3. Si el editor está abierto con Live Coding, avísame de que lo cierre antes de compilar.

## Por cada tarea, en orden

1. Implementa la tarea siguiendo `CLAUDE.md`. No toques nada que la tarea no pida.
2. Compila con el comando de `CLAUDE.md`. Si falla, arréglalo. Si la tarea toca lógica cubierta por tests, lanza los tests `ZombieEscape.`.
3. Apunta, para el resumen final, lo que tendría que comprobar en el editor (tareas `[manual]` o visuales).
4. Mueve la tarea de "Pendientes" a "Hechas" en `TASKS.md`, con una línea de lo que se hizo.
5. Haz un commit con los cambios de esa tarea y un mensaje corto en español. Un commit por tarea.
6. Pasa a la siguiente.

## Cuándo parar antes de acabar

- Si una tarea no compila o sus tests fallan y no lo consigues arreglar, deja esa tarea sin commit, revierte sus cambios y para. No sigas con las siguientes, porque pueden depender de ella.
- Si a mitad de una tarea aparece una duda nueva que cambia lo que hay que hacer, pregúntame y espera.

## Al terminar

Haz un resumen corto:
- una línea por tarea hecha, con su commit;
- las tareas que quedaron sin hacer y por qué;
- una lista única de lo que debo probar en el editor.
