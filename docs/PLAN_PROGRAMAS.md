# Subprogramas y ciclos combinados

Implementados en 1.6.0. Integrados en `main` por orden del usuario en 1.6.1,
con los textos de ayuda exportados desde el editor HTML.

La etapa 1.7.0 se desarrolla aislada en `feature/programas-telegram` y agrega
[edicion por Telegram y nombres](TELEGRAM_PROGRAMAS.md). Las restricciones de
Telegram/localidad y el formato library-v1 descritos para 1.6.0 mas abajo
se amplian con esa etapa; run-v2 y el control termico conservan su formato.

La version 1.6.0 implementa una biblioteca de diez subprogramas A–J, cada uno con
temperatura y horas, y diez programas P01–P10 que encadenan esas letras. El modo
manual conserva su funcionamiento. Todo se configura con giros y pulsaciones
cortas del encoder, sin teléfono ni gestos nuevos.

Trabajo aislado en `feature/programas-combinados`, desde `main` en `5fed178`
(firmware 1.5.5). El [mockup HTML local](../mockup/README.md) permite probar
esta interfaz con encoder virtual, sin compilar. La implementacion y pruebas
nativas estan incluidas; la validacion fisica queda pendiente, sin ESP32
conectado a este Debian en esta entrega.

## Capacidad y significado de los programas

| Elemento | Capacidad implementada |
| --- | --- |
| Subprogramas | A–J, diez posiciones fijas |
| Temperatura por subprograma | 20–80 °C, pasos de 1 °C |
| Duración por subprograma | 1–99 horas, pasos de 1 hora |
| Programas combinados | P01–P10, diez posiciones fijas |
| Pasos por programa | 1–20, con repeticiones y orden libre |
| Identificación | Letras y números; sin editor de nombres en esta versión |

Las posiciones vacías se muestran como `vacio`; no contienen recetas de fábrica.
Al crear una se ofrecen los ajustes manuales actuales como borrador. La posición
solo queda definida al elegir Guardar y verificar la escritura.

Ejemplo solicitado:

| Subprograma | Duración | Objetivo |
| --- | --- | --- |
| A | 2 h | 80 °C |
| B | 3 h | 50 °C |
| C | 4 h | 60 °C |

P01 = A-B-A-C tiene cuatro pasos y **11 horas de mantenimiento**, más las esperas
para alcanzar cada objetivo. A se ejecuta dos veces completas. Los veinte pasos
permiten hasta 1980 horas de mantenimiento; el límite de 99 horas se conserva
para cada paso y para el modo manual.

Un programa guardado contiene referencias a letras. Si mañana se cambia A, el
próximo inicio de P01 utiliza el nuevo A. Al iniciar se copian todos los valores
resueltos al registro de ejecución: modificar la biblioteca durante la marcha
no modifica ese ciclo, ni siquiera la segunda aparición de A.

## Cómo transcurre un ciclo combinado

Cada paso tiene dos momentos: esperar el objetivo y contar su duración. Se
mantiene un único controlador térmico y la histéresis actual de ±2 °C.

1. Al entrar en un paso se ponen sus ajustes y su contador en cero. Con una
   lectura fresca se determina si hay que subir o bajar hasta el objetivo.
2. Si la lectura está por debajo, se calienta y se espera el primer cruce
   `actual >= objetivo`. Si está por encima, se mantiene la salida OFF y se
   espera `actual <= objetivo`. Si coincide, puede comenzar el mantenimiento.
3. Al alcanzar el objetivo comienza el contador de ese paso. Desde entonces
   sigue contando aunque la temperatura oscile, como el ciclo actual.
4. Al completar el tiempo se prepara y persiste el paso siguiente. Solo al
   completar el último se pasa a Done y se anuncia el fin del programa.

Así, de A a B se apaga la salida y se espera que baje a 50 °C antes de contar
las tres horas. El relé compartido apaga resistencia y ventilador juntos:
el descenso es pasivo y no tiene duración predecible. De B a A se vuelve a
esperar 80 °C. Dos pasos consecutivos con igual objetivo siguen siendo pasos
distintos y conservan sus contadores y checkpoints.

No se añade pausa, salto de paso, rampa térmica ni repetición infinita en esta
primera implementación. PARAR cancela el programa completo con la confirmación
local actual; otro INICIO comienza desde el paso uno. Done tampoco se reactiva
solo. RESET térmico queda Idle y exige un nuevo inicio explícito.

Se conservan el sensor fresco, fallas enclavadas, corte de 85 °C, RESET local
por debajo de 83 °C, lockout OFF→ON de 10 s y corte por memoria/watchdog. Entre
pasos no se libera la reserva de ciclo de OtaGate ni se expone un Idle o Done
transitorio. Una falla tiene prioridad sobre el avance del programa.

## Acceso desde la pantalla principal

El menú de configuración conserva Reloj RTC, WiFi, Tiempo y versión; agrega
Ayuda a la izquierda y alinea Volver a la derecha de su cuarta fila.
En la principal, su botón se abrevia `[CFG]`. Desde 1.7.1 se adopta la principal
de dos columnas: lecturas y tiempo a la izquierda, Obj/Dur a la derecha.

```text
Real 25.0C  Obj>60C
Pas  00:00  Dur 08h
[INICIO][CFG][PRG] -
PARADO          9:05
```

Coordenadas base cero: objetivo en fila 0/cols 16–17; horas en fila 1/cols 16–17.
El marcador ocupa col 15. Se conserva el orden de focos temperatura → horas →
inicio/parada → CFG → PRG. Botones: INICIO/PARAR/RESET en 0–7, CFG en 8–12,
PRG/Pxx en 13–17, espacio en 18 e indicador WiFi en 19. Reloj abajo a la derecha.
Las fallas conservan texto completo, sin prefijo Est. En combinado, la primera
fila muestra `Real49.4C B02/04 50C`; entra también A20/20 y una lectura de -55 C.

PRG abre directamente los programas guardados, con nombre y horas totales de
mantenimiento; no muestra posiciones vacías. El foco inicial es el seleccionado.
Pulsar un programa abre una revisión con título/nombre, Elegir Pxx, total y
pasos desplazables. Elegir emite SelectProgram con la revisión vista y vuelve
a INICIO sin arrancar. Volver/timeout no cambian selección. La principal muestra
Pxx PARADO en el pie y PRG en el botón; solo activo pasa a Pxx.

Biblioteca abre el recorrido de creación preservado:

```text
>Subprogramas
 Programas
 [Ayuda Programas]
 [Volver]
```

Sin recetas, el selector dice SIN PROGRAMAS y ofrece Biblioteca/Volver. Durante
un ciclo dice CICLO EN MARCHA y ofrece Ejecución (si combinado), Biblioteca y
Volver; ante falla dice HORNO BLOQUEADO y conserva Biblioteca/Volver. No se cambia
selección activa. Volver a manual aparece solo inactivo, en PRG y también en
Biblioteca > Programas, recuperando los últimos ajustes manuales.

Todo PRG, biblioteca, revisión, editores, ejecución y ayudas vence a los 20 s;
CFG/demás secundarias a los 5 s. Volver o timeout descartan borradores sin
acciones y mantienen foco del botón de origen en principal. El AP mantiene su
plazo independiente. Esta revisión de UI no cambia control, datos persistidos,
autorización Telegram ni exclusión de OTA.

Ayuda Programas explica cómo crear y guardar una letra, agregarla a una
secuencia, guardar/seleccionar el programa e iniciarlo. Las cuatro filas del
LCD se usan para texto, sin título ni pie. Cada paso del encoder desplaza
una línea, con límites al inicio/final; pulsar vuelve al menú
con el foco en Ayuda Programas. Leer no guarda ni modifica la ejecución.
En el mockup, los nombres de opciones/comandos aparecen en video invertido
y la explicación en letra normal, conservando el formato al desplazar el texto.
El driver del LCD fisico no ofrece ese video invertido: el firmware destaca
los nombres en mayusculas. Ambos conservan las cuatro filas de lectura.

En manual se mantienen la edición de temperatura/horas en principal, su
timeout de 30 s y los cambios durante marcha sin reiniciar el contador.
En combinado esos campos muestran los valores del paso y no se editan;
el foco los omite. Pulsar el botón de programa permite entrar al menú y
consultar su ejecución. Los mensajes de rechazo deben explicar la causa.

AGENTS.md se actualiza para permitir
editar recetas en su editor, diferenciar esos borradores de los ajustes
manuales y documentar los nuevos botones y coordenadas de la principal,
la ayuda y la nueva cuarta fila de CFG. Se preservan timeouts, reloj, icono
WiFi y control diferencial del LCD.

## Ayuda del menú de configuración

CFG muestra las funciones existentes y dos acciones en la última fila:

```text
>Reloj RTC
 WiFi
 Tiempo       v1.6.0
[Ayuda]     [Volver]
```

Ayuda ocupa columnas 0–6 y Volver 12–19, alineado a la derecha. Son focos
independientes después de Tiempo. La ayuda explica ajuste de fecha/hora y
Guardado, estado WiFi y portal manual de cinco minutos, y los modos de tiempo
Pas/Res/Fin, incluyendo los requisitos de RTC y último paso para mostrar Fin.
Usa el mismo lector con encoder y vuelta al pulsar. Su timeout es de cinco
segundos; Ayuda Programas pertenece a PRG y tiene veinte segundos.

## Crear y guardar un subprograma con el encoder

Subprogramas abre una lista desplazable A–J y Volver, con cuatro renglones
visibles, foco fijo y desplazamiento de la ventana al llegar a un borde:

```text
>A 80C 02h
 B 50C 03h
 C 60C 04h
 D vacio
```

Pulsar A abre su editor:

```text
SUBPROGRAMA A
>Temperatura: 80C
 Horas:       02h
[Guardar]   [Volver]
```

La temperatura y las horas son focos independientes; Guardar y Volver
también. Pulsar un valor activa el bloque parpadeante, girar cambia el
borrador y pulsar confirma ese campo dentro del borrador. Guardar envía
una sola orden con ambos valores. El éxito se muestra únicamente después
de escribir, releer y comprobar igualdad. Volver o timeout descartan todo,
incluso los campos ya confirmados dentro del editor.

Un editor de posición existente tendrá además una acción Borrar mediante
desplazamiento vertical, con confirmación No/Si inicialmente en No. No se
permite borrar una letra referenciada por algún programa: se muestra, por
ejemplo, `Usado en P01`. Primero hay que quitar esa referencia o borrar el
programa. Borrar guarda una posición vacía válida y verificada.

## Crear y guardar un programa combinado

Programas abre P01–P10 y Volver en una lista desplazable. Cada fila muestra
identificador y cantidad de pasos, o `vacio`. Pulsar uno abre su ficha:

```text
P01 04 pasos
>Seleccionar
 Editar pasos
 [Volver]
```

Una posición vacía ofrece Crear en lugar de Seleccionar/Editar. Una existente
ofrece también Borrar al desplazar la lista. Borrar requiere confirmación y se
rechaza si el programa está seleccionado o es el origen del ciclo activo.

El editor muestra filas de pasos con su letra y valores actuales; al final
aparecen Agregar paso, Guardar y Volver. La ventana se desplaza conservando
el orden; nunca se usa un desplazamiento automático del texto:

```text
>01 A 80C 02h
 02 B 50C 03h
 03 A 80C 02h
 04 C 60C 04h
```

Pulsar una fila abre las acciones Cambiar letra, Insertar antes, Quitar y
Volver. Cambiar letra abre un selector: girar recorre únicamente A–J definidos
y pulsar acepta. Insertar antes usa el mismo selector. Agregar paso añade al
final. Para reordenar se quita e inserta; no se añade un gesto especial de
arrastre. Quitar un paso solo cambia el borrador; Guardar sigue siendo necesario.

Para construir A-B-A-C desde vacío:

1. Crear P01 y elegir Agregar paso → A.
2. Repetir Agregar paso → B, Agregar paso → A y Agregar paso → C.
3. Recorrer las cuatro filas para revisar sus valores.
4. Elegir Guardar; se rechazan programas vacíos o con más de veinte pasos.
5. En la ficha, elegir Seleccionar. Volver a principal y pulsar INICIO.

Guardar no selecciona ni arranca. Seleccionar muestra una revisión con P01,
la secuencia desplazable y las 11 horas de mantenimiento; Elegir Pxx selecciona
el programa y vuelve a principal. Para secuencias largas, la revisión permite
recorrer todos los pasos, sin truncar silenciosamente el contenido.

Volver desde una subpantalla conserva el borrador de su editor padre. Volver
desde el propio editor o el timeout de veinte segundos lo descartan. Confirmar
campos solo actualiza el borrador; Guardar aplica el conjunto. Si no existen letras definidas se muestra
`Cree un subprograma` y no se permite crear pasos.

## Información durante la marcha

En combinado la primera fila muestra letra, número de paso, objetivo y lectura.
La segunda muestra tiempo a la izquierda y Dur/horas del paso a la derecha; la tercera reúne
parada, configuración y selección de programa:

```text
Real65.0C B02/04 50C
Res  03:00  Dur 03h
[PARAR ][CFG][P01] -
ESPERA TEMP     9:05
```

`B02/04` significa subprograma B, paso 2 de 4; caben también `J20/20`.
La tercera fila mantiene los tres botones y el icono real en columna 19.
La cuarta mantiene reloj y prioridad para fallas/RESET SENSOR. En espera se
muestra ESPERA TEMP en vez de afirmar CALENTANDO cuando está enfriando.

En combinado, Pas/Res se refieren **al paso visible**. La preferencia actual
`time-view` no cambia. Fin representa el fin del programa únicamente durante
Running del último paso y con RTC válido; antes muestra `--:--`, porque todavía
puede haber esperas térmicas. En manual conserva el cálculo actual.

La lista Programas agrega una consulta Ejecución mientras haya un combinado activo, con
paso, tiempo del paso, mantenimiento acumulado y mantenimiento pendiente.
Los totales se formatean con horas de hasta cuatro cifras; se indica que el
pendiente no incluye esperas térmicas. No se inventa una hora final global.

Las listas/editor de biblioteca pueden reflejar recetas nuevas mientras el
ciclo usa su copia original. La consulta Ejecución muestra siempre esa copia
y sus valores efectivos para evitar confundirlos con la biblioteca editada.

## Integración en el código actual

| Archivo | Responsabilidad implementada |
| --- | --- |
| `ProgramTypes.h` | Limites, subprogramas, secuencias, copia de ejecucion, totales y validacion sin Arduino |
| `Oven.h` | Integrar ese estado en el único controlador, conservar camino manual y protecciones comunes |
| `ProgramStorage.h` | Serialización y lectura/escritura verificadas de la biblioteca, con doble nativo |
| `RunStorage.h` | Registro completo de ejecución v2, validación y migración desde CycleStorage |
| `CycleStorage.h` | Conservar lector y migración de formatos actuales como entrada de compatibilidad |
| `Horno.ino` | Propietario de biblioteca, Oven, NVS y GPIO; ejecutar órdenes y conciliar persistencia/salida |
| `Display.h/.cpp` | Menús, ventanas desplazables y borradores fijos; emitir órdenes completas, sin escribir NVS |
| `OvenNetwork.h/.cpp` | Extender snapshots, informe y respuestas, conservando colas y aislamiento de red |
| `TimeDisplay.h` | Formatos existentes reutilizados; Display restringe Fin al ultimo paso y presenta totales de 64 bits |

No se crea otro controlador ni una tarea de secuenciación. Los helpers puros
deciden la etapa dentro de Oven; únicamente el loop aplica el resultado al GPIO.
Avanzar no se implementa llamando a stop/start entre pasos. Primero se resuelven
protecciones, luego tiempo/avance y demanda; la conciliación conserva apagar
inmediatamente → persistir → permitir encender.

Durante el cambio de paso la salida se inhibe hasta verificar el nuevo registro,
incluso si el paso anterior pedía calor. Si eso produce un OFF, se conserva su
instante para respetar los diez segundos antes de cualquier nuevo ON. La reserva
de ciclo permanece tomada durante esa operación.

`elapsedMs` sigue siendo `uint32_t` para el paso actual, limitado a 99 h. Los
totales de programa usan `uint64_t`, porque veinte pasos de 99 h exceden los
milisegundos de 32 bits. El acumulado se obtiene sumando pasos completados y
tiempo del actual. El reloj RTC no mide duración. No se transfiere a la etapa
siguiente un excedente de tick que ocurrió antes de habilitarla.

Las órdenes de guardar una receta o secuencia necesitan más que el `int`
actual de Display::read. Se introduce un comando local de tamaño fijo con
tipo y payload completo, incluyendo revisión esperada; sin punteros a
borradores ni un evento por cada campo. La cola remota Command conserva su
contrato. El control valida límites, referencias, revisiones y origen local.

Las revisiones permiten rechazar un borrador antiguo en vez de pisar cambios.
Antes de Elegir Pxx/INICIO se compara la revision global de biblioteca con la
seleccionada; cualquier edicion exige volver a seleccionar antes del proximo
inicio, aunque afecte otra letra. La copia de un ciclo ya activo no cambia. La edición de
biblioteca no genera dirty del ciclo ni reinicia su contador. Una falla real
de escritura/verificación sigue inhibiendo la salida y enclavando StorageFault.

## Persistencia de la biblioteca

La biblioteca usa el namespace `horno-prog`, clave `library-v1`. Guarda un
unico blob de **940 bytes** para las diez letras y los diez programas. Se eligio
una escritura de biblioteca completa, en vez de claves por posicion, para
verificar tambien las relaciones entre recetas y programas como una unidad.
Solo se escribe al confirmar Guardar/Borrar, no durante los giros ni checkpoints.

El blob incluye magic `0x484C4201`, version 1, longitud, revision global,
veinte valores de temperatura/horas, diez cantidades y sus veinte referencias,
y checksum FNV-1a. Todos son uint32_t serializados little endian; no se escribe
padding de structs. Posicion vacia: temperatura/horas cero, o programa con
cantidad cero y referencias cero. Los campos fuera de longitud se validan a cero.

Cada escritura relee tamano y contenido completo y exige igualdad antes de
actualizar la RAM y responder exito. Borrar escribe esa posicion vacia dentro
de la biblioteca; no borra otras letras ni elimina referencias automaticamente.
Se rechaza borrar una letra usada y el programa seleccionado.

Clave ausente: biblioteca vacia en RAM, sin poblar recetas. Clave existente
vacia/truncada, checksum, version o referencias invalidas: StorageFault y OFF,
sin fabricar defaults ni recurrir a datos antiguos. Tambien se valida al
arrancar. Las claves de red, reloj y modo de tiempo conservan sus formatos.

La particion NVS actual sigue en 20 KiB compartidos (tabla en PRUEBAS).
Biblioteca de 940 bytes y ejecucion de 320 bytes, aparte de metadatos internos,
quedan dentro de los presupuestos de 1 KiB/512 bytes comprobados en compilacion.
Las escrituras fallidas y falta de espacio se tratan como error, nunca como
motivo para borrar NVS o credenciales. La ocupacion/latencia real queda para
la prueba de banco con el equipo conectado.

## Registro de ejecución y migración

No alcanza con guardar `cycle` y una clave separada para el índice del paso:
un corte entre ambas escrituras podría combinar un contador viejo con otro paso.
Se implementa un unico blob `horno/run-v2` de 320 bytes como registro autoritativo de toda
la ejecución, tanto manual como combinada.

Contiene encabezado de formato propio, versión y longitud, el Record actual
de 28 bytes sin modificar su layout/magic, modo, ajustes manuales preservados,
programa seleccionado, revision global de biblioteca e identidad de ejecucion,
cantidad e indice de paso,
letras y valores congelados de los hasta veinte pasos, sentido de espera y
checksum global. Los campos no aplicables tendrán valores canónicos validados.
La fase sigue usando exactamente los ocho valores actuales; no se inserta una
fase Enfriando en el enum persistido. En combinado, Preheat significa espera
del objetivo y el sentido adicional explica su presentación y demanda.

La compatibilidad se implementa así:

1. Si existe run-v2, leerlo completo y validarlo. Si está corrupto, bloquear;
   nunca volver a cycle ni a legados.
2. Si no existe, ejecutar la prioridad actual intacta:
   cycle → record-debug → record → defaults, con sus mismas reglas de corrupción,
   migración y tratamiento del activo histórico.
3. Construir un run-v2 manual con esos ajustes/fase/contador, escribirlo,
   releerlo y verificar igualdad antes de permitir calor. Conservar las claves
   anteriores; una vez presente run-v2, dejan de ser fuente de recuperación.
4. Mantener independiente la política de reset: POWERON/BROWNOUT/externo/software
   permiten recuperación; watchdog/panic/desconocido con ciclo activo bloquean.

La ausencia de biblioteca en una actualización crea diez posiciones vacías en
RAM para letras y diez para programas, sin poblarlas con recetas ni modificar
el ciclo manual importado. Las posiciones se materializan en NVS cuando el
usuario las guarda.

Al iniciar un combinado se valida la selección, reserva OtaGate y construye
la copia congelada completa. Se verifica run-v2 antes del primer permiso de
encendido. La selección de un programa no se guarda como si ya estuviera activo.

Al cambiar de paso se registra en **una escritura** el nuevo índice, objetivo,
duración, contador cero y espera correspondiente. Un corte debe dejar un
registro anterior íntegro o el nuevo íntegro; una escritura truncada/incoherente
debe bloquear, nunca mezclar campos ni saltar un paso. Si se recupera el anterior
puede repetirse tiempo no confirmado, sin prometer ejecución exactamente una vez.

Se guardan inmediatamente inicio, avance, fin, parada, ajustes manuales y fallas;
el checkpoint activo sigue cada 30 s. La biblioteca no se reescribe en checkpoints.
Un fallo de escritura impide continuar el paso y fuerza OFF. Las fallas de
almacenamiento de un enclavamiento conservan la limitación actual de recuperación
si tampoco pudo persistirse esa falla.

Al recuperar Running se conserva el índice y contador guardados; no se vuelve
a esperar la temperatura aunque haya enfriado. El primer tick con lectura válida
conserva exactamente ese contador y después retoma. Al recuperar una espera se
mantiene el paso y contador cero, y se decide de nuevo subir/bajar desde la lectura
fresca. Se excluyen apagón y arranque; puede perderse hasta el checkpoint de
30 s no guardado. No se resta ni suma tiempo mediante RTC.

## Telegram y exclusión con OTA

La creación/edición/borrado queda exclusivamente local en la primera versión.
Se conservan los comandos existentes y su autorización. `/iniciar` inicia el
modo previamente seleccionado, con respuesta que identifique manual o P01;
un rechazo informa su causa. `/detener` cancela el ciclo completo.

`/temp`, `/time` y sus botones conservan comportamiento manual. Mientras haya
selección combinada se rechazan con un mensaje que indique volver a manual o
editar la biblioteca; nunca cambian silenciosamente la receta activa. `/estado`
incluye programa, paso, letra, objetivo, espera/mantenimiento, tiempo del paso y
mantenimiento pendiente. Los rechazos requieren un motivo en Reply, no solo bool.

Se notifica inicio/avance de paso y fin de programa una vez por transición,
también cuando dos pasos tienen la misma Phase. La deduplicación incluye identidad
de ejecución e índice; no se promete entrega. Se conservan TLS, IDs int64_t,
antigüedad de mensajes y separación de tareas. Snapshot sigue siendo una copia
de tamaño fijo; no lleva referencias a Oven ni a la biblioteca mutable.

La reserva ciclo/OTA cubre espera de enfriamiento y todos los pasos. Guardar o
seleccionar desde UI se rechaza durante una transferencia OTA. El AP mantiene
su activación local y timeout independiente de cinco minutos.

## Etapas implementadas y verificacion

Las siguientes etapas se implementaron en la rama. `make test` ejecuta las
pruebas C++ anteriores y las nuevas de almacenamiento, ejecucion y Display;
las pruebas fisicas siguen pendientes en PRUEBAS.

1. **Tipos y biblioteca.** Crear validadores, formato y almacenamiento. Probar
   diez posiciones, límites 20/80 °C y 1/99 h, referencias repetidas, veinte
   pasos, vacíos, borrado usado, revisiones, tamaño/checksum/versión, escritura
   corta, falso éxito y lectura de verificación distinta.
2. **Registro v2 y migración manual.** Agregar RunStorage sin activar secuencias.
   Reproducir prioridad, corrupción sin fallback, idempotencia, corte antes/
   durante/después de promoción y conservación exacta de activo a 33 °C.
   Comprobar fallas, Done y política completa de reset. Esta etapa protege la
   recuperación existente antes de cambiar el control.
3. **Ejecución combinada.** Integrar Oven/ProgramRun. Probar A-B-A-C, subidas,
   bajadas, mismo objetivo, parada total, falla durante avance, lockout y
   recuperación en cada punto. Inyectar cortes en cada escritura de transición
   y checkpoint; nunca aceptar paso/contador mezclados. Probar congelación frente
   a edición de A y totales de 1980 h, con rollover de millis().
4. **Encoder y LCD.** Agregar foco y editores con los stubs actuales. Probar
   recorrido completo para crear A/B/C y P01, inserción/quita, listas largas,
   Guardar frente a Volver, vencimiento a 20 s en PRG y 5 s en CFG, cero comandos
   accidentales y mensajes de éxito únicamente con respuesta del control.
   Probar conservación del foco de origen, las dos ayudas desplazables sin
   escrituras, y Ayuda/Volver como focos independientes en la cuarta fila de CFG.
   Mantener refresco diferencial, cursor, reloj, fallas, WiFi y CONFIG; verificar
   ancho real de veinte columnas y navegación en ambos sentidos.
5. **Integración local/red.** Extender comandos/snapshots/respuestas. Probar
   cambios de biblioteca durante marcha, revisiones obsoletas, rechazo remoto
   de acciones locales, comandos manuales, notices sin repetición y carreras
   Start/avance/OTA. Conservar tests de autorización Telegram y reintento STA.
6. **Entrega.** Ejecutar make test y make build con el lock actual; documentar
   flash/RAM, dos slots OTA de 1966080 bytes y tamaño de aplicación. Actualizar
   README, AGENTS y checklist PRUEBAS, incrementar Version.h y encabezado de
   Horno.ino en la entrega de firmware. Ejecutar make secrets antes de publicar.
   La carga necesita una orden explícita; el plan y los builds no la autorizan.

Los escenarios físicos futuros se agregan como pendientes a PRUEBAS: persistir
A/B/C, armar P01 con encoder, comprobar secuencia y esperas, recuperar paso y
contador ante reset autorizado, verificar bloqueo OTA durante todo el programa y
medir la latencia de escrituras con la biblioteca completa frente al servicio
del sensor y watchdog.
No se marcan realizados a partir de simulaciones nativas.

## Integracion en main y versiones anteriores

El usuario solicito integrar la rama `feature/programas-combinados` en `main`
para la entrega 1.6.1. Cambiar a main ya no recupera el firmware 1.5.5: main
incluye los programas, el editor HTML y las ayudas actualizadas. El tag v1.6.0
conserva la primera entrega aislada; v1.6.1 fija la integracion y los nuevos textos.

Cambiar de rama Git y cambiar el firmware cargado son operaciones distintas.
El firmware <=1.5.5 desconoce run-v2 y podria recuperar un cycle antiguo. Antes
de una eventual degradacion habra que preparar, con orden explicita, ambos registros
en estado inactivo y verificar que cycle represente ajustes/fallas vigentes.
No borrar NVS ni cargar una version antigua sobre una ejecucion combinada para
intentar deshacer la prueba.

## Verificación de la base

El 2026-11-29 se ejecutaron make test y make build sobre el firmware 1.5.5
sin cambios de fuentes: tests aprobados y build ESP32 correcto. Aplicación OTA
1277008 / 1966080 bytes (64,95 %); variables globales 55712 / 327680 bytes.
Estos valores son la base de comparacion. Los resultados de 1.6.0 se documentan
en [PRUEBAS](PRUEBAS.md).
No se cargó firmware ni se hicieron pruebas físicas en esta entrega.

## Vista de lectura 1.7.2

Ciclo activo, principal sin borrador y 30 s sin actividad local: temperatura real
con un decimal en filas 0–1. Segmentar dígitos reutiliza patrones; no requiere
invertir texto arbitrario. Patrones propios en CGRAM 2–7, cargados una vez junto
al WiFi de 1. La técnica se investigó en el [hilo del usuario](https://forum.arduino.cc/t/large-alphanumeric-on-lcd/8946/10).

Fila 2: MAN/objetivo/horas, o Pxx/letra/índice/cantidad/objetivo/horas; WiFi en 19.
Fila 3: Pas/Res/Fin, valor, CAL/MANT/SUBE/BAJA y reloj derecho. Fin mantiene sus
restricciones: solo Running, RTC válido y último paso combinado.

Primer evento local consume todo su delta o pulsación para volver a principal
con el foco existente, sin comando. Los siguientes eventos operan normalmente.
Cada actividad renueva el plazo; un ciclo nuevo dispone de 30 s completos.
Los menús, su timeout y los borradores se conservan. Idle/Done/fallas, sensor
inválido y OTA quitan esta vista. La resta unsigned sigue tolerando rollover.
No se escribe NVS ni se modifica Oven, GPIO, contador, red o exclusión OTA.
