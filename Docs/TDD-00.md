# Last Descent: plan técnico de implementación en Unreal Engine

El juego se construye en siete fases, de un personaje que dispara en una sala vacía a una partida completa de cinco niveles. Cada fase termina con algo jugable antes de pasar a la siguiente.

## Fase 0: Preparación del proyecto

- [x] Crear el proyecto en Unreal Engine 5 con plantilla en blanco (C++).
- [x] Configurar control de versiones (Github).
- [x] Definir la estructura de carpetas: Core, Player, Weapons, Enemies, Items, Levels, UI, Art, Audio.
- [x] Importar los modelos low poly existentes y revisar escala, pivotes y colisiones.
- [x] Activar Enhanced Input y crear las acciones básicas: mover, apuntar, disparar, cambiar arma, interactuar.

## Fase 1: Personaje y cámara

- [x] Crear la clase del jugador (Character) con el modelo del avatar neutro.
- [x] Cámara cenital fija con Spring Arm, sin rotación con el personaje.
- [x] Movimiento en ocho direcciones independiente de la dirección de apuntado.
- [x] Apuntado con teclas de dirección o botones ABXY del mando.
- [x] Componente de vida reutilizable (HealthComponent) con daño, curación y muerte.
- [x] Pantalla de muerte provisional que reinicia la partida.

**Hito:** el personaje se mueve y apunta en una sala de prueba.

## Fase 2: Sistema de armas

- [x] Clase base de arma con estadísticas: daño, cadencia y alcance (definidas en Data Assets).
- [x] Disparo por proyectil o por trazado (line trace), según el arma.
- [x] Inventario de dos ranuras con cambio de arma.
- [x] Recogida de armas del suelo: la nueva sustituye a la activa y la anterior desaparece.
- [x] Sistema de efectos secundarios: fuego, veneno y empuje, como componentes aplicables al enemigo.
- [x] Sistema de munición.
- [x] Crear tres o cuatro armas de prueba (pistola, escopeta, cuerpo a cuerpo, una con efecto).

**Hito:** el jugador recoge, cambia y dispara armas distintas.

## Fase 3: Enemigos

- [x] Clase base de zombie con HealthComponent y AI Controller.
- [x] Behavior Tree base: detectar al jugador, perseguir y atacar cuerpo a cuerpo.
- [x] Zombie básico (lento).
- [x] Zombie corredor (rápido, poca vida).
- [x] Zombie tanque (lento, mucha vida).
- [x] Zombie que escupe (ataque a distancia, mantiene la distancia).
- [x] Zombie explosivo (explota al morir o al acercarse).
- [x] Configurar NavMesh dinámico para salas generadas.
- [x] Soltar botín al morir (munición, monedas, a veces armas).

**Hito:** una sala de combate con los cinco tipos de zombie.

## Fase 4: Generación de mazmorras

- [x] Diseñar salas prefabricadas (Level Instances o Blueprints) del mismo tamaño, con puertas en los cuatro lados.
- [x] Algoritmo de generación por cuadrícula a partir de una semilla aleatoria:
  - [x] Colocar la sala inicial en el centro de la cuadrícula.
  - [x] Añadir salas vecinas al azar hasta alcanzar entre 8 y 12 salas por nivel.
  - [x] Calcular la distancia de cada sala a la inicial.
  - [x] Asignar la sala más alejada como sala del jefe.
  - [x] Asignar tesoro, tienda y secreta entre las salas sin salida.
  - [x] El resto de salas son de combate.
- [x] Instanciar las salas en el mundo según la cuadrícula generada.
- [x] Tapar con pared las puertas que no conectan con otra sala.
- [x] Permitir fijar la semilla para repetir la misma mazmorra al depurar.
- [x] Puertas que se cierran al entrar en una sala de combate y se abren al limpiarla.
- [x] Minimapa básico de salas visitadas.
- [x] Transición al siguiente nivel tras derrotar al jefe.
- [x] Escalado de dificultad por nivel (cantidad y tipo de enemigos).

**Hito:** se recorre un nivel generado de principio a fin.

## Fase 5: Objetos pasivos, tienda y jefes

- [x] Sistema de modificadores de estadísticas del jugador (se acumulan durante la partida).
- [x] Implementar los diez objetos pasivos del documento de diseño como Data Assets. (Diseño provisional: el documento de diseño no está en el repositorio.)
- [x] Moneda de la partida y tienda funcional.
- [x] Jefe 1: El Carnicero (carga y aturdimiento).
- [x] Jefe 2: La Madre de la Horda (invocación de oleadas).
- [x] Jefe 3: El Paciente Cero (charcos de veneno).
- [x] Jefe 4: El Coloso (armadura y punto débil).
- [x] Jefe 5: La Mente Colmena (fases que combinan ataques anteriores).

**Hito:** una partida completa de cinco niveles con jefes.

## Fase 6: Bucle roguelike, interfaz y pulido

- [x] Gestor de partida (GameMode/GameInstance): inicio, muerte, victoria y reinicio completo sin guardar progreso.
- [x] Interfaz con UMG: vida, armas equipadas, munición, monedas, objetos pasivos y minimapa.
- [x] Menú principal, pausa y pantalla de fin de partida.
- [x] Feedback de combate: retroceso de cámara, destellos al recibir daño, partículas con Niagara.
- [x] Música y efectos de sonido.
- [ ] Ajuste de balance para que una partida dure entre 10 y 20 minutos. (Primera pasada de valores hecha; falta medir con partidas reales.)
- [x] Optimización y empaquetado para PC. (Build Shipping Win64 verificada; perfilado en hardware real pendiente.)

**Hito:** prototipo completo jugable de Last Descent.

## Pendientes que dependen del diseño

- Esquema de controles para PC.
- Valores concretos de armas, efectos y objetos. Los diez objetos pasivos actuales (Content/Items/Data, definidos en Tools/Python/setup_phase56_assets.py) son provisionales hasta contrastarlos con el documento de diseño.
- Paleta de color, música y efectos de sonido.
