# Mockup local del LCD y encoder

Prototipo navegable del [diseño de programas](../docs/PLAN_PROGRAMAS.md).
Permite crear diez subprogramas A–J y diez programas P01–P10 de hasta veinte
pasos, seleccionarlos y recorrer una ejecución simulada. HTML/CSS/JavaScript
estáticos, sin paquetes descargados, API ni comunicación con el ESP32.

## Abrir en la red local

Desde la raíz del proyecto:

```sh
make mockup
```

El comando muestra la URL con la IP de salida LAN y puerto 8135. Se enlaza a
esa dirección, sirve exclusivamente esta carpeta y no modifica firewall,
servicios del sistema ni firmware. Ctrl+C termina ese servidor. Para elegir
otra dirección o puerto:

```sh
MOCKUP_HOST=192.168.68.117 MOCKUP_PORT=8135 make mockup
```

El equipo del navegador debe poder acceder a esa IP. No requiere compilación
Arduino ni conexión USB. El servidor es solo una herramienta de revisión de UI.

## Recorrer la propuesta

Girar: botones a ambos lados del encoder, rueda del mouse sobre el controlador
o flechas del teclado. Pulsar: centro del encoder o Enter. En celular se usan
los mismos botones. El foco mantiene `>` y los campos editables parpadean.

La biblioteca empieza vacía. Girar hasta `[MAN]` abre Subprogramas, Programas,
Ayuda Programas y Volver, en ese orden. La tercera fila reúne
`[INICIO][CFG][MAN]` y el indicador WiFi;
`[P01]` reemplaza a `[MAN]` al seleccionar un programa. H.Set queda en la segunda
fila. Crear A/B/C desde Subprogramas; cada campo se confirma pulsando
y el conjunto se guarda con Guardar. Después crear P01 desde Programas y añadir
las letras A, B, A, C. Guardar no inicia: Seleccionar → Aplicar y luego INICIO.
Con un programa seleccionado e inactivo, Programas ofrece Volver a manual.
Durante una ejecución combinada, esa lista permite consultar Ejecución.

Ayuda Programas explica el recorrido dentro del propio LCD. Las cuatro filas
se usan para texto, sin título ni pie. Girar desplaza una línea; pulsar vuelve
al menú y el timeout regresa a la principal. Los nombres de opciones y comandos
se muestran en video invertido y sus explicaciones en texto normal; el resaltado
acompaña al texto al desplazarlo. CFG también
tiene Ayuda a la izquierda de su cuarta fila y Volver alineado a la derecha.
Su ayuda explica Reloj RTC, WiFi y los modos Pas/Res/Fin.

El botón Cargar ejemplo A-B-A-C prepara A=2 h/80 °C, B=3 h/50 °C y C=4 h/60 °C,
con P01 ya guardado. Solicita confirmación porque reemplaza los datos del mockup.
Empezar de cero borra únicamente esa memoria del navegador.

Todo el arbol MAN, sus editores y ayuda vencen a los veinte segundos sin
interaccion. CFG y sus pantallas conservan cinco segundos. Pausar timeout permite
explorarlos despacio; al desmarcarlo vuelve el comportamiento propuesto. Al
vencer, el foco se conserva en el botón de origen de la principal (CFG o
MAN/P01), también desde las ayudas y subpantallas. El banco virtual ajusta
el sensor, lleva la lectura al objetivo, acelera el contador
o suma una hora. Durante espera de temperatura no se suma mantenimiento. No
se modela automáticamente la evolución térmica: el usuario mueve la lectura.

Simular reinicio guarda la ejecución simulada y recarga la página. La copia
de pasos, el índice y el contador se recuperan sin sumar tiempo de cierre.
Recargar directamente utiliza el último guardado/checkpoint disponible.
Al editar la biblioteca durante marcha, la copia de ejecución permanece fija.
El mockup también permite comprobar la falla a 85 °C y su RESET local bajo 83 °C.

## Memoria y alcance de la simulación

El guardado usa localStorage en este navegador y este origen (IP/puerto), con
la clave `horno.ui.programas.v1`. Otro navegador o una URL distinta tienen su
propia memoria. Las pantallas de WiFi y reloj son simuladas; CFG abre el menú
de configuración con la nueva fila Ayuda/Volver. La version visible 1.6.0 corresponde
a la entrega del firmware.

La UI está escrita en JavaScript para explorar el diseño sin compilar. No ejecuta
Display.cpp/Oven.h ni implementa las transacciones binarias de NVS, lectura física
del sensor, watchdog, tareas FreeRTOS, Telegram o exclusión OTA. Sus resultados
no verifican firmware ni hardware. El registro v2 y la migracion se implementan y prueban en C++
por separado; el mockup no verifica esas transacciones fisicas.

## Verificación del mockup

Sin compilar firmware, con Node disponible:

```sh
node --test tests/mockup.test.cjs
```

Las once pruebas recorren creación completa, borradores y timeout, inserción/
quita y límite de pasos, espera de bajada, copia congelada, recuperación,
confirmación de parada, fallas y presentación del LCD. También verifican foco
de origen al vencer CFG, ayudas desplazables sin escrituras y regreso a manual.
Son pruebas del prototipo.

El 2026-11-29 también se probó en Chrome headless mediante Playwright: creación
de A/B/C y P01 usando los botones visibles, selección/inicio, espera de bajada,
persistencia y reinicio, timeout sin parada, teclado, ochenta celdas y vista
móvil de 390 px sin desborde horizontal. Sin errores JavaScript. HTTP devuelve
200 en la URL LAN; rutas a Secrets.h y .git devuelven 404. No hubo carga ni
pruebas físicas del controlador.

El 2026-11-30 se verificaron en Chrome el timeout real de CFG con foco
conservado, el regreso por Volver, el nuevo orden de opciones y ambas ayudas
con desplazamiento y retorno. Sin escrituras de memoria al leer, sin errores
JavaScript y con vista móvil de 390 px sin desborde horizontal.

El 2026-11-30, junto a 1.6.0, se verifico en Chrome que MAN/subpantallas
mantiene el menu mas alla de 5 s y vuelve a los 20 s, mientras CFG conserva
5 s; ambos mantienen el foco de origen. Las once pruebas de JavaScript pasan.
El firmware real usa nombres en mayusculas en las ayudas; el video invertido
es propio del prototipo HTML, no una capacidad del driver LCD actual.
