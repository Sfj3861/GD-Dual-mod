# GD Dual

Mod experimental para recrear en Android el funcionamiento de ClonerHack: dos niveles distintos visibles y jugables simultaneamente, controlados por una unica entrada tactil compartida.

## Compatibilidad objetivo
- Geometry Dash Android 2.2091.
- Geode v6.1.0.
- Android64.
- ID: `sfj3861.gddual`.

## Comportamiento objetivo
- Nivel original en una mitad y nivel alternativo en la otra.
- Dos simulaciones independientes, con jugadores, fisica, colisiones, camaras, progreso y estado de muerte propios.
- Una unica entrada tactil: pulsar, mantener y soltar se retransmiten a ambas simulaciones.
- La muerte o finalizacion de una partida no fuerza la de la otra.
- Hasta 30 parejas de IDs configurables.


## Alcance de la division de pantalla
La division debe aplicarse a **todo Geometry Dash desde que se abre la aplicacion**, no solamente durante un nivel. Debe seguir activa al navegar por el menu principal, listas de niveles, buscadores, perfiles, tiendas, ajustes y pantallas de pausa o resultados, siempre que esas pantallas formen parte del juego.

No se debe implementar como una division dibujada dentro del area de un nivel ni como un elemento que solo aparezca al entrar en `PlayLayer`. La presentacion dual pertenece al nivel general de la aplicacion/juego. La interfaz de cada pantalla debe reorganizarse para los dos paneles y conservar controles utilizables. Al cargar un nivel, cada panel pasa a mostrar su propia partida independiente.

Esto es un requisito de diseño pendiente, no una funcion que la version actual ya cumpla.

## Escalado visual 20/80

La configuración objetivo es **escala uniforme del 20% para la partida original y del 80% para la partida clon**. Estos porcentajes describen el tamaño de representación de cada partida respecto a su tamaño de referencia; **no** son porcentajes de ancho, columnas ni reparto del espacio de pantalla.

Los ajustes `original_scale` y `clone_scale` guardan esos valores por separado y permiten modificarlos. El valor predeterminado es 20/80. Cuando exista el renderizador dual, cada partida deberá escalarse uniformemente alrededor de su propio centro y adaptar su cámara/área visible para evitar deformar la relación de aspecto.

**Estado:** los valores ya se guardan y se leen al iniciar el mod, pero todavía no se aplican a un viewport real: el renderizador secundario sigue sin estar conectado a Geometry Dash. No se debe interpretar esta configuración como escalado visual ya funcional dentro del juego.

## Estado real
**La funcionalidad principal todavia no esta implementada.** Esta rama no debe considerarse una version jugable de GD Dual.

El codigo anterior dibujaba dos copias de una unica escena mediante `CCRenderTexture` y transformaba las coordenadas de todos los toques. Eso no creaba una segunda partida y podia alterar la interaccion de los menus. Se ha retirado ese enfoque para no seguir construyendo sobre una arquitectura incorrecta.

Actualmente se conserva:
- La configuracion de 30 parejas de IDs.
- La deteccion de la pareja correspondiente al nivel original.
- La solicitud de descarga de los datos del nivel alternativo.
- El ajuste general **Activate**.
- El ajuste preparatorio **Entrada compartida**.

Descargar un nivel no significa que se este ejecutando ni renderizando una segunda partida.

## Arquitectura necesaria
Geometry Dash Android utiliza un unico ciclo de escena y referencias globales al estado de juego. Por eso no basta con crear dos objetos `PlayLayer` y dibujarlos en dos rectangulos.

El trabajo tecnico debe resolver, en este orden:
1. **Instancia secundaria:** averiguar si el motor Android permite inicializar otro estado de gameplay sin reemplazar el estado global del nivel principal. Si no, desarrollar una simulacion secundaria propia o aislar las dependencias globales necesarias.
2. **Actualizacion independiente:** actualizar ambos estados una vez por frame, conservando temporizadores, fisica, triggers, objetos, jugadores y camaras separados.
3. **Renderizado independiente:** dibujar cada estado en su propio viewport, sin visitar recursivamente la escena activa.
4. **Bus de entrada compartida:** capturar pulsar, mantener y soltar una vez y entregarlos a ambos jugadores. Los estados de muerte y reinicio deben seguir siendo independientes.
5. **Interfaz:** adaptar controles de pausa y reinicio sin alterar las colisiones del nivel.

No se marcara ninguno de estos puntos como implementado hasta probarlo dentro de Geometry Dash Android.

## Pruebas
Una compilacion correcta solo valida que el codigo compila. La prueba real requiere instalar el mod en Geometry Dash 2.2091 Android64 y comprobar dos niveles distintos en ejecucion simultanea.

## Investigacion del renderizado Android

La inspeccion de los headers de Geode confirma que `CCDirector::drawScene()` es el punto central del ciclo de dibujo y que `CCDirector` administra una unica escena activa. La implementacion de referencia de Cocos2d-x muestra que ese ciclo incluye actualizacion del scheduler, limpieza, visita/render de la escena, renderizado de comandos y presentacion del buffer.

Por tanto, no es correcto llamar dos veces a `drawScene()`: duplicaria la actualizacion y podria presentar dos veces el buffer. Tampoco es correcto visitar la escena desde un callback del scheduler, porque se ejecutaria fuera del tramo normal de renderizado.

La referencia de Cocos2d-x consultada no demuestra por si sola que el binario de Geometry Dash 2.2091 Android use exactamente esa implementacion. Antes de activar la division visual hay que verificar las firmas y el comportamiento del pipeline concreto de esa version y del backend Android. La division debe integrarse en el renderizado normal sin repetir la actualizacion de la escena ni el intercambio de buffers.

**Estado de esta investigacion:** se ha identificado el ciclo general y descartado el doble `drawScene()` como estrategia. Todavia no se ha implementado un viewport dual funcional ni se ha probado una division en el dispositivo.



## Base de rendimiento (v0.2.0-beta.2)

Se ha eliminado el compositor visual anterior. La version anterior copiaba el framebuffer completo a una textura y dibujaba dos copias de la misma imagen en cada frame; no era una segunda partida y añadía trabajo de GPU. La beta 0.2.0-beta.2 no instala ningun hook de renderizado por frame ni realiza copias del framebuffer. La opcion de segunda pantalla queda desactivada por defecto.

### Restriccion tecnica confirmada

En los bindings Geode 2.2091, las declaraciones de `PlayLayer::create(GJGameLevel*, bool)` y `PlayLayer::init(GJGameLevel*, bool)` no incluyen una implementacion Android64. No se debe inventar una direccion ni llamar a esas funciones suponiendo que existen en Android: hacerlo podria provocar un cierre o corromper el estado global del juego.

Por tanto, esta beta es una base limpia para medir el rendimiento de GD normal con el mod cargado, no una version con dos partidas. El siguiente paso de desarrollo requiere resolver de forma especifica la inicializacion Android64 de una segunda simulacion y aislar sus dependencias globales antes de añadir renderizado dual.


## Cambio de estrategia para Android64

La inspeccion directa de los bindings oficiales de Geode para 2.2091 permite concretar el bloqueo:
- La implementacion inline de `PlayLayer::create(GJGameLevel*, bool)` esta condicionada a Windows.
- `PlayLayer::init(GJGameLevel*, bool)` tiene direcciones para Windows, macOS e iOS, pero no para Android.
- La implementacion Android de `PlayLayer.cpp` contiene funciones auxiliares concretas, pero no proporciona una fabrica ni un inicializador alternativo para crear una segunda partida.

Esto descarta, por ahora, la via sencilla de crear un segundo `PlayLayer` usando la API publica de los bindings. No se debe intentar compensar llamando a direcciones de otras plataformas.

### Ruta elegida

La siguiente implementacion debe ser una **simulacion secundaria ligera dentro del mismo proceso**:
1. Mantener el `PlayLayer` original como partida principal.
2. Cargar los datos del nivel alternativo sin cambiar la escena activa.
3. Construir una representacion secundaria propia, reutilizando recursos graficos compartidos cuando sea posible.
4. Añadir progresivamente movimiento, colisiones y mecanicas necesarias.
5. Dibujarla en un viewport separado y retransmitirle la entrada tactil.

La primera prueba funcional sera cargar y representar un nivel alternativo distinto sin abrir otro proceso de GD. No se habilitara la segunda pantalla hasta que esa prueba sea real. La simulacion completa de triggers y fisica se desarrollara despues; no se afirmara que existe mientras solo se rendericen objetos estaticos.

El codigo de arranque ahora registra la estrategia elegida y rechaza explicitamente la opcion de segunda pantalla si todavia no existe una simulacion independiente. No instala hooks por frame ni copia el framebuffer.



## Renderizador secundario Cocos2d (beta experimental)

Se ha añadido `SecondaryRenderBridge` y un nodo Cocos2d persistente en el notification node del director:
- Lee directamente el segundo estado de `DualSimulationPair`; no copia el framebuffer ni visita la escena activa por segunda vez.
- Avanza el par de simulaciones una vez por actualización del nodo y dibuja el jugador, bloques y hazards que reconoce el prototipo.
- Aplica `clone_scale` como escala uniforme del nodo completo, centrada en la ventana.
- Dibuja el estado de muerte/finalización de la simulación secundaria de forma independiente.
- La entrada compartida se expone mediante `SecondaryRenderBridge::setJumpHeld`.

**Límite de integración actual:** `loadDecodedLevels(original, clone)` requiere que otro componente le entregue las dos cadenas de objetos ya decodificadas. La descarga/decodificación del nivel alternativo y los hooks de entrada táctil todavía no llaman a ese puente. Por ello, instalar el nodo no muestra una segunda partida automáticamente y esta versión no debe considerarse aún una experiencia dual jugable. El renderizador representa geometría simplificada del subconjunto que actualmente entiende `SecondarySimulation`, no todos los objetos/efectos de Geometry Dash.

## Prototipo de simulacion independiente (14-12-2026)

Se ha añadido `src/dual/SecondarySimulation.hpp/.cpp`, una primera implementacion de dos estados de gameplay aislados dentro del mismo proceso:
- Cada simulacion mantiene su propio jugador, velocidad vertical, reloj, camara, progreso, colisiones, muerte y finalizacion.
- `DualSimulationPair` distribuye la misma entrada de salto a ambos estados, pero no comparte sus resultados ni su fisica.
- La actualizacion usa paso fijo de 1/120 s y limita el tiempo acumulado tras pausas.
- El parser inicial acepta la cadena de objetos de un nivel **ya descomprimida** y reconoce bloques estandar (ID 1), pinchos (IDs 8 y 39) y sierras (ID 88).

**Limites importantes de este prototipo:** aun no interpreta la cadena comprimida/base64 que almacena Geometry Dash; tampoco implementa triggers, portales, orbes, pads, modos de juego, dual mode, efectos, musica, objetos personalizados ni renderizado. Todavia no esta conectado al ciclo de juego de GD ni a la descarga/seleccion de la segunda ID. Por tanto, esto es un nucleo de simulacion aislado que ya puede mantener dos estados distintos, no una version jugable de dos niveles dentro de Geometry Dash.

### Siguiente integracion necesaria

1. Resolver con el binario Android64 2.2091 la ruta segura para obtener los datos decodificados del nivel alternativo.
2. Conectar la descarga y el ciclo de vida del nivel alternativo sin reemplazar el `PlayLayer` principal.
3. Completar colisiones y mecanicas de GD, empezando por cubo y objetos basicos.
4. Crear el renderizador del segundo viewport y enlazar la entrada tactil compartida.
5. Probar en dispositivo y medir rendimiento antes de activar `second_view`.

La opcion de segunda pantalla sigue siendo experimental y no se presenta como funcional mientras falten esos puentes.
