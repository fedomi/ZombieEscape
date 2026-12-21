# Last Descent (proyecto ZombieEscape)

Roguelike de acción con vista cenital y ambientación de zombies, hecho en Unreal Engine 5.3 con C++. Cinco niveles por partida, muerte permanente y ningún progreso guardado entre partidas. El plan técnico está en `Docs/TDD-00.md` y la cola de trabajo en `TASKS.md`.

## Estructura

- `Source/ZombieEscape/` es un único módulo de runtime, organizado por carpetas de funcionalidad: `Core`, `Player`, `Weapons`, `Enemies`, `Items`, `Levels`, `UI`.
- Los includes son relativos a la raíz del módulo (por ejemplo `#include "Levels/DungeonLayout.h"`), porque `ZombieEscape.Build.cs` añade `ModuleDirectory` a los include paths.
- Los datos de armas y objetos son Data Assets (`UWeaponData`, `UPassiveItemData`). Sus valores se crean con los scripts de `Tools/Python/`, no a mano.
- `Content/` tiene assets binarios (.uasset/.umap). No los edites directamente: si hace falta crear o cambiar un asset, hazlo con un script de Python del editor en `Tools/Python/` y ejecútalo con `ue_remote.py`.

## Compilar

Con el editor cerrado (o con Live Coding desactivado):

```
"D:\Program Files\Epic Games\UE_5.3\Engine\Build\BatchFiles\Build.bat" ZombieEscapeEditor Win64 Development -Project="D:\Gamedev Projects\Unreal Engine\ZombieEscape\ZombieEscape.uproject" -WaitMutex
```

Si el editor está abierto con Live Coding, no lances Build.bat: avisa de que hay que compilar con Ctrl+Alt+F11 en el editor.

## Ejecutar scripts en el editor abierto

```
python Tools/Python/ue_remote.py --file Tools/Python/<script>.py
```

Requiere el editor abierto y Remote Execution activado en Project Settings > Plugins > Python.

## Blender (MCP)

`.mcp.json` conecta el servidor MCP de Blender (`mcp-for-blender`, lanzado con `python -m uv tool run`, telemetría desactivada) para crear assets. Necesita Blender 5.3 abierto con el addon conectado: barra lateral del visor 3D (N) > MCP for Blender > Connect to MCP server. El addon se instala con `Tools/Blender/install_blender_mcp_addon.py` (ver su cabecera). Los modelos hechos en Blender se exportan a FBX en `SourceArt/` y se importan con un script de `Tools/Python/`, como el resto de assets.

## Tests

Hay tests de automatización con el prefijo `ZombieEscape.` (por ejemplo `ZombieEscape.Dungeon.Layout`). Para lanzarlos sin abrir el editor:

```
"D:\Program Files\Epic Games\UE_5.3\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Gamedev Projects\Unreal Engine\ZombieEscape\ZombieEscape.uproject" -ExecCmds="Automation RunTests ZombieEscape;Quit" -unattended -nullrhi -nosplash
```

Si una tarea toca lógica pura (generación de mazmorras, cálculos de estadísticas), añade o amplía un test.

## Convenciones

- Todas las decisiones visuales se tomarán bajo los criterios definidos en `STYLE.md`
- Los modelos 3D que se creen en Blender siguen `ASSETS.md` (mismo tipo de low poly, atlas y paleta que los assets de Synty).
- Código, nombres y comentarios en inglés; documentación (`TASKS.md`, `Docs/`) en español.
- Estilo de código de Epic: prefijos `A`/`U`/`F`/`E`, `UPROPERTY`/`UFUNCTION` con `Category`.
- Valores de diseño ajustables como `UPROPERTY(EditDefaultsOnly)` o en Data Assets, nunca números mágicos en el código.
- Decisiones de diseño fijas: dos ranuras de arma; el arma sustituida desaparece; estadísticas de arma = daño, cadencia y alcance; efectos = fuego, veneno y empuje.
- Un commit por tarea, con un mensaje corto en español que diga qué cambia.
