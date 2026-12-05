---
name: siguiente-tarea
description: Implementa la siguiente tarea pendiente de TASKS.md, la verifica, hace commit y la marca como hecha.
disable-model-invocation: true
---

Haz exactamente una tarea de `TASKS.md`, la primera sin marcar de la sección "Pendientes". Si me pasas un texto como argumento ($ARGUMENTS), haz la tarea que coincida con ese texto en lugar de la primera.

1. Lee `TASKS.md` y elige la tarea. Si no queda ninguna en "Pendientes", dímelo y para.
2. Si la tarea es ambigua o le falta un valor que no puedes deducir del código ni de `Docs/`, pregúntame antes de tocar nada.
3. Si la tarea es grande (varios sistemas o más de unos 5 archivos), propón primero un plan breve y espera mi visto bueno.
4. Implementa la tarea siguiendo `CLAUDE.md`. No toques nada que la tarea no pida.
5. Compila con el comando de `CLAUDE.md`. Si falla, arréglalo. Si la tarea toca lógica cubierta por tests, lanza los tests `ZombieEscape.`.
6. Si la tarea está marcada `[manual]` o necesita que la pruebe en el editor, dime en una lista corta qué tengo que comprobar.
7. Mueve la tarea de "Pendientes" a "Hechas" en `TASKS.md`, con una línea de lo que se hizo.
8. Haz un commit con todos los cambios de la tarea y un mensaje corto en español.
9. Para. No empieces la siguiente tarea. Termina con un resumen de 3 o 4 líneas: qué cambió, qué archivos, y qué debo probar.
