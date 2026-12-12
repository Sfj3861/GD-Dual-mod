# GD Dual

Mod experimental de Geometry Dash para Android64.

## Compatibilidad

- Geometry Dash Android 2.2091.
- Geode v6.1.0.
- Android64.
- ID del mod: `sfj3861.gddual`.

## Configuracion

- Interruptor general **Activar**, habilitado por defecto.
- Hasta 30 parejas configurables de IDs.
- La primera pareja empieza con los valores de prueba `12345 -> 67890`.
- Opciones preparadas para elegir la pantalla tactil, alternar las pantallas y enviar acciones a ambas.

## Estado real de la implementacion

La presentacion actual usa un solo `PlayLayer` y una `CCRenderTexture`. Por eso, las dos mitades todavia muestran la misma escena y no constituyen dos partidas independientes.

El mod puede detectar una de las 30 parejas y solicitar la descarga del nivel alternativo. **Todavia no crea una segunda instancia independiente de `PlayLayer` ni muestra ese nivel en la mitad izquierda.**

Tampoco estan implementados aun:
- Division global desde el menu de inicio del juego.
- Redireccion tactil entre dos instancias de juego.
- Alternancia funcional de la pantalla que recibe los toques.
- Adaptacion independiente de las zonas tactiles de cada instancia.

Las opciones de configuracion de esas funciones son preparatorias y no deben confundirse con funciones ya operativas.

## Arquitectura pendiente

Para mostrar dos niveles distintos se necesita una segunda instancia aislada del nivel, con renderizado y ciclo de vida independientes. Tambien hay que separar el procesamiento de entrada para que las pulsaciones no interfieran entre instancias.

## Rendimiento y pruebas

El objetivo es medir si el sistema puede mantener 90 FPS en el dispositivo. No es una garantia. Una compilacion correcta en GitHub Actions no demuestra que el mod funcione en el juego; requiere pruebas en Geometry Dash Android.
