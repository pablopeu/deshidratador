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

La biblioteca empieza vacía. PRG abre el selector de programas guardados con su
nombre y horas; si no hay ninguno, muestra SIN PROGRAMAS y Biblioteca/Volver.
Biblioteca conserva Subprogramas, Programas, Ayuda Programas y Volver.
La principal usa dos columnas: Real y Pas/Res/Fin a la izquierda, Obj/Dur a la
derecha. La tercera fila reúne `[INICIO][CFG][PRG]` y el indicador WiFi; `[Pxx]`
reemplaza a `[PRG]` solo durante precalentamiento/marcha de un programa.
El pie identifica `Pxx PARADO` antes de iniciar.

Creá A/B/C desde PRG > Biblioteca > Subprogramas y confirmá con Guardar. Después
creá P01 desde Biblioteca > Programas, agregá A-B-A-C y guardá. Para usarlo:
PRG > P01 > Elegir P01 > INICIO. La revisión muestra nombre, total y pasos;
Volver o timeout no cambian la selección. PRG conserva el foco del seleccionado.
Durante marcha ofrece Ejecución, Biblioteca y Volver. Volver a manual aparece
inactivo tanto en PRG como dentro de Biblioteca > Programas.

Ayuda Programas explica el recorrido dentro del propio LCD. Las cuatro filas
se usan para texto, sin título ni pie. Girar desplaza una línea; pulsar vuelve
al menú y el timeout regresa a la principal. Los nombres de opciones y comandos
se muestran en video invertido y sus explicaciones en texto normal; el resaltado
acompaña al texto al desplazarlo. CFG también
muestra Reloj RTC, WiFi, PID-Autotune y Tiempo a la izquierda, sin corchetes; versión,
Ayuda y Volver alineados a la derecha en filas 2, 3 y 4.
Su ayuda explica Reloj RTC, WiFi y los modos Pas/Res/Fin.

El botón Cargar ejemplo A-B-A-C prepara A=2 h/80 °C, B=3 h/50 °C y C=4 h/60 °C,
con P01 ya guardado. Solicita confirmación porque reemplaza los datos del mockup.
Empezar de cero borra únicamente esa memoria del navegador.

Todo el arbol PRG, sus editores y ayuda vencen a los veinte segundos sin
interaccion. CFG y sus pantallas conservan cinco segundos. Pausar timeout permite
explorarlos despacio; al desmarcarlo vuelve el comportamiento propuesto. Al
vencer, el foco se conserva en el botón de origen de la principal (CFG o
PRG/Pxx), también desde las ayudas y subpantallas. El banco virtual ajusta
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
de configuración con la nueva fila Ayuda/Volver. La versión visible 1.9.11 corresponde a la rama de desarrollo `feature/control-ssr`;
main conserva firmware 1.7.8; por orden del usuario se publica el sitio 1.9.11
como versión en desarrollo sin fusionar firmware.

La UI está escrita en JavaScript para explorar el diseño sin compilar. No ejecuta
Display.cpp/Oven.h ni implementa las transacciones binarias de NVS, lectura física
del sensor, watchdog, tareas FreeRTOS, Telegram o exclusión OTA. Sus resultados
no verifican firmware ni hardware. El registro v2 y la migracion se implementan y prueban en C++
por separado; el mockup no verifica esas transacciones fisicas.

## Editor de ayudas

La pestaña Editor de ayudas tambien se abre con `/#ayudas` en la URL del
servidor. Permite editar por separado Ayuda Programas y Ayuda de CFG.

El area de escritura y el LCD muestran veinte caracteres por fila. Al llegar
al borde el texto continua en la siguiente; Enter fuerza un salto. La regla
de veinte columnas y el contador de la fila ayudan a ajustar cada renglon.
Seleccionar letras y pulsar Texto invertido o Texto normal aplica ese formato
sin ocupar columnas. Sin seleccion, los botones eligen el formato para escribir.
Deshacer/Rehacer incluye texto y formato; tambien Ctrl+Z y Ctrl+Shift+Z.

La vista previa usa las cuatro filas completas. Sigue al cursor o se puede
desplazar con su deslizador/botones. Ver en simulador abre esa ayuda con los
textos editados para probar el encoder y su timeout. El editor no vence por
inactividad ni modifica recetas o fase; el contador simulado sigue funcionando.

Los borradores se guardan automaticamente en este navegador y origen, en
`horno.ui.ayudas.v1`, separado de la memoria del ciclo. Se conserva la ultima
ayuda seleccionada. Las tildes se normalizan a ASCII y se informa la adaptacion;
los archivos importados se validan antes de reemplazar datos.

- Descargar ayudas guarda ambas ayudas y su formato en `horno-ayudas.json`.
- Importar ayudas recupera ese JSON en otro navegador o computadora.
- Exportar HelpText.h descarga los arrays PROGRAM_HELP y CONFIG_HELP compatibles
  con el firmware: filas de hasta veinte caracteres y al menos cuatro filas,
  completadas con vacios si hace falta. El texto invertido se representa en
  mayusculas en ese archivo, de acuerdo al driver del LCD real.
- Restaurar esta ayuda recupera solo el tema actual; se puede deshacer.

Exportar no escribe Horno/HelpText.h, no compila, no carga el ESP32 ni modifica
el firmware publicado. El archivo descargado queda disponible para una actualizacion
posterior de los textos del firmware.

## Verificación del mockup

Sin compilar firmware, con Node disponible:

```sh
node --test tests/mockup.test.cjs tests/help-editor.test.cjs tests/reading-view.test.cjs
```

Las once pruebas recorren creación completa, borradores y timeout, inserción/
quita y límite de pasos, espera de bajada, copia congelada, recuperación,
confirmación de parada, fallas y presentación del LCD. También verifican foco
de origen al vencer CFG, ayudas desplazables sin escrituras y regreso a manual.
Son pruebas del prototipo.

Seis pruebas adicionales del editor verifican ancho, formato entre filas,
insercion/borrado con letras repetidas, ASCII, deshacer/rehacer, JSON validado,
cabecera con cuatro filas minimas y aislamiento respecto del estado termico.
En Chrome se comprobo tambien la alineacion real con formatos mezclados,
seleccion, descargas/importacion, persistencia al recargar, enlace directo,
uso de textos en CFG y vista movil sin desborde. La cabecera exportada de
prueba compila como C++17; estas pruebas no requieren compilacion Arduino.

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

El 2026-11-30, para 1.6.1, las ayudas predeterminadas se sincronizaron con
HelpText.h editado por el usuario, conservando cada salto de fila. Los borradores
guardados en cada navegador siguen teniendo prioridad; no se reemplazan al
actualizar los archivos del mockup. Version 1.6.1 visible en CFG.

## Nombres de programas (1.7.0)

El panel Nombre desde Telegram · simulado permite elegir P01-P10, escribir un
nombre y ver la adaptacion a ocho caracteres ASCII antes de aplicarla. Proba
con ABCDEFGHIJK: guarda ABCDEFGH. Abri PRG > Biblioteca > Programas y entra a P01 para
comprobar nombre completo y abreviatura p. cuando pasos no entra. El nombre
se conserva al recargar y las memorias anteriores del mockup reciben nombres
vacios sin perder recetas. No envia Telegram ni reproduce el asistente real.

La prueba JavaScript adicional verifica nombres, compatibilidad de la memoria
simulada y filas de veinte columnas; ahora son 18 pruebas junto al editor.

## Principal y selector directo (1.7.1)

La ayuda actualizada se lee en **PRG > Biblioteca > Ayuda Programas**. En la
pestaña **Editor de ayudas**, elegir **Ayuda Programas · PRG** permite leer el
texto completo y editarlo. El código equivalente está en Horno/HelpText.h.
Los borradores de ayuda de cada navegador siguen teniendo prioridad: para ver
la nueva ayuda predeterminada si hay un borrador anterior, usar **Restaurar esta
ayuda**; se conserva Deshacer. No se reemplazan recetas ni borradores propios
al abrir una nueva versión.

Las 21 pruebas JavaScript incluyen lista de programas guardados, revisión y
cancelación sin escrituras, selección sin inicio, foco del seleccionado,
PRG/Pxx, ejecución directa, regreso a manual y distribución de dos columnas.

## Temperatura grande (1.7.2)

Abrir **lectura.html** en el mismo servidor: contiene cuatro mockups con datos
independientes (manual, precalentamiento, programa y bajada) y una vista
interactiva que cambia automáticamente a los 30 segundos. Simular 30 s evita
la espera; Girar/Pulsar demuestran que el primer gesto solo despierta la principal.
La página no modifica las recetas ni las ayudas guardadas en el navegador.

El simulador completo también aplica la vista tras 30 s durante ciclo activo,
con el botón de banco **Simular 30 s sin actividad** para adelantar únicamente
la espera visual. No cambia contador, receta ni fase. Parar, finalizar o simular
una falla recupera automáticamente la principal; los menús conservan sus timeouts.

En la versión actual, large-temperature.js usa los cinco patrones CGRAM 2–6 y la tabla de
diez dígitos de Horno/LargeTemperature.h; una prueba comprueba esa igualdad.
Los píxeles de los mockups se dibujan dentro de las ochenta celdas, sin agrandar
una tipografía del navegador. CGRAM 1 queda reservado al WiFi del usuario.

`node --test tests/mockup.test.cjs tests/help-editor.test.cjs tests/reading-view.test.cjs`
aprueba 26 pruebas: las 21 anteriores y cinco sobre vista, despertar, prioridades,
datos visibles y fidelidad de los segmentos. La ayuda de texto no cambia en 1.7.2.

## C grande (1.7.3)

La unidad C ocupa las mismas dos filas que los números. Se retiran el símbolo
de grados y la C pequeña; el conjunto se centra en las veinte columnas.
El decimal queda junto a sus dígitos para que también -55.0 C y 125.0 C entren
completos. Se usan cinco patrones CGRAM 2–6; la C reutiliza los segmentos y
CGRAM 1 sigue reservado a WiFi. La galería lectura.html y el simulador muestran
exactamente esta disposición. El texto de ayuda no cambia.

## c minúscula (1.7.4)

La unidad usa una c de segmentos: barra superior más baja que los números y base
alineada. Conserva las dos filas, sin círculo ni letra normal. Reutiliza los cinco
patrones existentes. La galería y el simulador muestran la misma forma del firmware.

## Sensor y Telegram (1.7.8)

El firmware recupera automaticamente una falla breve del sensor durante un ciclo
activo, dentro de una ventana de 5 s y tras confirmar tres conversiones frescas
<83 C durante >=2 s. Si vence, espera /reanudar para conservar el ciclo o
/reset_sensor para quedar parado; despues /iniciar comienza un ciclo nuevo.
No cambia el contador al reanudar ni permite reconocer otras fallas remotamente.

Este mockup conserva las simulaciones anteriores de fallas y RESET local; no
emula la ventana de cinco segundos, /reset_sensor ni el transporte Telegram.
Los estados REVISANDO/ESPERE y RESET se comprueban con Display.cpp nativo; la
recuperacion, persistencia, tiempos y OTA se prueban en C++. La version visible
esta sincronizada. Las pruebas fisicas quedan pendientes.

## Mapa de funcionamiento del firmware

Abrir **flujo.html** en el mismo servidor del mockup (por ejemplo,
http://192.168.68.117:8136/flujo.html). El enlace tambien esta en la portada.

Documenta 1.9.11 en once diagramas, incluidos ventilador/cooldown y PI/PID/autotune: vista general, arranque
y memoria, ciclo/regulacion, recuperacion automatica del sensor, intervencion
por Telegram/RESET, configuracion/LCD, programas/biblioteca, red/OTA y fallas.
Cada nodo tiene condiciones, salidas y archivos fuente; los nodos con enlace
permiten pasar al tema correspondiente. Incluye zoom, desplazamiento, navegacion
por teclado, enlaces a un nodo mediante fragmento y exportacion del diagrama SVG.
La seccion de fallas incluye los ocho estados persistidos y sus salidas permitidas.

StorageFault y SystemFault se describen como bloqueos sin reconocimiento desde
interfaz, no como hardware necesariamente irreparable: requieren diagnostico y
correccion. No promete que un reinicio o borrar memoria los resuelva.

Es documentacion estatica local, sin dependencias de Internet ni conexion al ESP32.
No reemplaza ni altera la simulacion de ui.js. Los archivos son flujo.html,
flujo.css y flujo.js; al cambiar el firmware hay que revisar sus condiciones,
recorridos y version indicada. No genera una nueva entrega de firmware.

## Sitio publico de GitHub Pages

- [Diagrama de funcionamiento](https://pablopeu.github.io/deshidratador/).
- [Simulador LCD y editor de ayudas](https://pablopeu.github.io/deshidratador/simulador/).
- [Temperatura grande](https://pablopeu.github.io/deshidratador/simulador/lectura.html).

La portada publica es el diagrama. Los nodos de ciclo, configuracion y programas
enlazan al simulador; el nodo de lectura grande abre su galeria. El mockup tiene
accesos al flujo del ciclo, programas y protecciones, y la galeria vuelve al nodo
que explica su comportamiento. Los enlaces no envian acciones ni cambian el estado
del mockup; la memoria de prueba queda en el navegador de cada visitante.

Se prepara con `python3 scripts/export-pages.py`, que copia una lista explicita
de recursos a build/pages, adapta sus enlaces para el prefijo del repositorio y
genera .nojekyll. El servidor LAN conserva sus rutas. La rama gh-pages contiene
solo la copia publica; las fuentes editables siguen en mockup/. Detalles de
publicacion y actualizacion: [GITHUB_PAGES](../docs/GITHUB_PAGES.md).

Mapa, simulador y galeria comparten el encabezado **HORNO / MAPA DE FUNCIONAMIENTO /
SIMULADOR / GITHUB**, con la pagina actual indicada y acceso al repositorio. site-nav.css conserva el estilo comun;
la exportacion adapta sus enlaces y publica esta hoja de estilo en la raiz del sitio.
La lectura grande sigue requiriendo ciclo activo, principal y 30 s sin actividad;
cargar un navegador con el mockup parado no inicia un ciclo ni la lectura grande.


## Salidas separadas y cooldown (1.8.0)

SSR representa la resistencia (GPIO 4); VENT representa el relé del ventilador
(GPIO 23). Ventilador continuo durante Preheat/Running. Al finalizar manual o
último paso, ENFRIANDO: SSR OFF y ventilador hasta ≤35 °C durante 30 s continuos
o máximo 20 min. PARAR cancela ambos; un nuevo inicio explícito comienza otro ciclo.
Done restaurado repite una ventana acotada. Sensor inválido durante cooldown
conserva ventilación hasta el límite; no reanuda calor. Sobretemperatura o fallo
de guardado cancelan ambas salidas. El tiempo del ciclo terminado no cambia.

La temperatura del navegador se cambia manualmente con el deslizador: no es un
modelo térmico calibrado. Las pruebas C++ incluyen una planta artificial para
comprobar las dos salidas del cooldown y la política real de GPIO/OTA; el navegador
no verifica niveles eléctricos ni las carreras entre tareas. 1.8.0 solo separaba las salidas; PI/PID y autotune se agregan en 1.9.0; ver
[plan](../docs/PLAN_CONTROL_SSR.md).


## PI/PID y autotune (1.9.0)

Desde 1.9.2, CFG incluye PID-Autotune a la izquierda en la tercera fila y Tiempo
en la cuarta; versión en la
segunda, Ayuda en la tercera y Volver en la cuarta se alinean a la derecha,
sin corchetes. PID-Autotune permite elegir un modo
como borrador, ajustar objetivo 30–75 °C, confirmar autotune, revisar parámetros
y Guardar control sin iniciar. En PID-Autotune, el timeout de 15 s descarta borradores y no cancela
un ensayo iniciado. PARAR confirmado o Cancelar / parar termina el ensayo.

ssr-control.js modela PI/PID y autotune en JavaScript para probar navegación y
respuesta con lecturas artificiales. El deslizador mueve el sensor simulado;
no estima automáticamente la respuesta del horno ni obtiene ganancias reales.
La velocidad del contador conserva subpasos para conversiones; Avanzar hora no
salta el algoritmo PI/PID/autotune. Las pruebas C++ usan el controlador y las
transacciones que compila el ESP32; la web no emula NVS, watchdog ni FreeRTOS.

Un resultado queda en RAM hasta Guardar, sin tocar horas/identidad del ciclo.
El guardado del navegador no comprueba las transacciones de bancos físicos.
Reboot no retoma autotune. Sin calibración se usa histéresis; campos de control
persistidos inválidos bloquean la simulación en vez de inventar ganancias.

Las ilustraciones LCD del README se regeneran desde Display.cpp mediante
`python3 scripts/render-readme.py`; las filas, CGRAM, cursor y foco se obtienen
del firmware actual. No dependen de localStorage ni de un ESP32. El editor de
ayudas es una captura actual de la interfaz HTML.

La primera opción de PID-Autotune indica Sin Calibrar, Sin Guardar o Calibrado,
según la disponibilidad de parámetros y la confirmación. No se usa asterisco ni
prefijo Modo. El selector ofrece Histeresis, PI y PID. Un resultado nuevo del
ensayo requiere guardar aunque no cambie el modo.

## Aviso FIN

Al completar manual o el último paso aparece FIN grande centrado en las dos filas
centrales. Primer giro o pulsación lo reconoce sin acciones ni cambios de foco;
no vuelve para el mismo ciclo, tampoco al restaurar Done. Un ciclo nuevo lo rearma.
No tapa menús/borradores/fallas y el cooldown sigue independiente. Se reutilizan
CGRAM 2–5 y se agrega una diagonal en 7, sin redefinir WiFi ni segmentos existentes.
La galería incluye un ejemplo interactivo de FIN.

La resincronización física del LCD por conmutaciones, encoder o intervalo
corresponde al firmware. El simulador y la galería muestran la vista que se redibuja.
