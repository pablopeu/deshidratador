# Deshidratador ESP32 — guía de uso

**[Mapa de funcionamiento y simulador LCD](https://pablopeu.github.io/deshidratador/)**

Este controlador permite mantener una temperatura durante un tiempo y encadenar
varios pasos en un mismo ciclo. Se maneja con la perilla giratoria y su botón;
también podés consultar y controlar el ciclo desde Telegram.

Esta guía corresponde a la [versión 2.0.17](https://github.com/pablopeu/deshidratador/releases/tag/v2.0.17).
La versión instalada se consulta en **CFG**, a la derecha de la segunda fila.

Los mockups LCD se generan con Display.cpp de esta versión y sus caracteres CGRAM,
incluidos foco y cursor. Son ejemplos con datos ilustrativos, no fotografías ni
mediciones del horno. Para regenerarlos: `python3 scripts/render-readme.py`.

![Pantalla principal en modo manual](docs/imagenes/principal.svg)

## Encontrá lo que necesitás

- [Primer uso: perilla y pantalla](#primer-uso-perilla-y-pantalla)
- [Hacer un ciclo manual](#hacer-un-ciclo-manual)
- [Crear subprogramas y combinarlos](#crear-subprogramas-y-combinarlos)
- [Seguir, detener y cambiar un programa](#seguir-detener-y-cambiar-un-programa)
- [Elegir histéresis, PI o PID](#elegir-histéresis-pi-o-pid)
- [Configurar reloj, WiFi y tiempo mostrado](#configurar-reloj-wifi-y-tiempo-mostrado)
- [Usar Telegram](#usar-telegram)
- [Qué pasa al cortar la alimentación o ante una falla](#qué-pasa-al-cortar-la-alimentación-o-ante-una-falla)
- [Probar la interfaz y editar las ayudas en el navegador](#probar-la-interfaz-y-editar-las-ayudas-en-el-navegador)
- [Preguntas frecuentes](#preguntas-frecuentes)
- [Instalación y documentación técnica](#instalación-y-documentación-técnica)

## Primer uso: perilla y pantalla

### Un botón y una perilla para todo

La perilla es un **encoder**: podés girarla y también presionarla como un botón.

| Lo que querés hacer | Cómo se hace |
| --- | --- |
| Elegir un campo o una opción | Girá hasta llevar el signo `>` a esa opción. |
| Entrar a un menú | Presioná la perilla sobre su nombre. |
| Cambiar un número | Presioná sobre el campo: aparece un bloque parpadeante. Girá para cambiarlo y volvé a presionar para confirmar. |
| Ver más opciones de una lista | Seguí girando: la lista se desplaza cuando no entra en las cuatro filas. |
| Salir de un menú | Elegí `Volver` y presioná. |
| Leer una ayuda | Girá para desplazar el texto, una fila por vez. Presioná para volver al menú. |

El signo `>` reemplaza un separador o el primer corchete de la opción enfocada.
Por eso `[INICIO]` puede verse como `>INICIO]`: sigue siendo el mismo botón.
En **CFG > Tiempo**, la opción se marca con un cursor subrayado para dejar
visibles todas las letras.

### Qué significa cada parte de la principal

En el ejemplo de arriba, el equipo está parado y se preparó un ciclo manual de
**8 horas a 60 °C**. El sensor está midiendo **25,0 °C**.

| Dónde mirar | Qué significa |
| --- | --- |
| `Obj 60C` | Temperatura objetivo que querés mantener. En modo manual se edita acá. |
| `Real 25.0C` | Temperatura medida por el sensor, no la temperatura elegida. |
| `Dur 08h` | Horas de mantenimiento configuradas. No incluye el tiempo inicial para llegar a la temperatura. |
| `Pas  00:00` | Tiempo de mantenimiento transcurrido. Se puede cambiar por restante u hora estimada de fin desde CFG. |
| `[INICIO]` | Arranca el ciclo seleccionado. Durante la marcha pasa a `[PARAR]`; ante una falla, a `[RESET]`. |
| `[CFG]` | Configuración de reloj, WiFi y forma de mostrar el tiempo. |
| `[PRG]` | Selector de programas guardados. Durante un ciclo combinado muestra el número activo, por ejemplo `[P01]`. Biblioteca permite crear y editar. |
| `PARADO` | Estado actual: parado, precalentando, en marcha, finalizado o una falla. |
| `9:05` abajo a la derecha | Hora local en formato de 24 horas. `--:--` indica que el reloj no tiene una hora válida. |
| Último carácter de la tercera fila | Icono WiFi personalizado con conexión; `-` sin conexión; `A` con el portal de configuración abierto. |

### Temperatura grande tras 30 segundos

Durante precalentamiento o marcha, tras **30 segundos sin tocar el encoder**,
la temperatura real ocupa las dos primeras filas con dígitos grandes y un decimal,
acompañados por una **c minúscula de segmentos**, con la parte superior más baja y
la base alineada con los números, sin símbolo de grados ni unidad de texto normal.
La vista también funciona mientras el relé descansa dentro de su ciclo normal.

![Vista de lectura con temperatura grande](docs/imagenes/lectura-manual.svg)

Las otras filas conservan modo o programa/paso, objetivo, duración, WiFi,
Pas/Res/Fin y el reloj. **CAL** significa calentando; **MANT**, mantenimiento;
**SUBE/BAJA**, espera de temperatura de un paso combinado.

**El primer giro o pulsación solo vuelve a la principal actual**, conservando el
foco: no edita, no abre un menú y no para el ciclo. El siguiente gesto funciona
normalmente. Cada actividad renueva los 30 segundos. Los menús y borradores
conservan sus plazos; esta vista no los tapa mientras están abiertos. Al parar o detectar una falla aparece automáticamente la principal normal.
Al completar todo el ciclo se muestra el aviso FIN descrito más abajo.

Los [mockups navegables](mockup/lectura.html) muestran manual, precalentamiento,
programa y espera de bajada con los mismos segmentos usados por el firmware.
También se puede abrir la galería desde el simulador local con `make mockup`.

Al empezar un ciclo o autotune, el LCD se resincroniza después del primer
encendido del ventilador y de la resistencia. También lo hace al parar o
finalizar un ciclo o autotune y al apagarse el ventilador. Espera **650 ms**
desde la última de esas conmutaciones. La pantalla puede mostrar una pausa
breve antes de volver a dibujarse. El aviso y los menús conservan su estado.
La resincronización no modifica la fase, el contador ni las salidas.
También se programa al girar o pulsar el encoder, al terminar el gesto y con al
menos 15 segundos entre recuperaciones por uso del mando. Desde la versión
2.0.15 no hay resincronización periódica (antes, cada 90 segundos con la
resistencia activada o 5 minutos apagada). Se comprobó en el horno con un ciclo
de 14 horas: sin caracteres mezclados y con cero errores de I²C. Si una
transmisión al LCD falla, el firmware solicita una resincronización de la
pantalla. Con `/debug`, `/estado` informa cuántos errores de I²C y cuántas
resincronizaciones hubo desde el arranque; conviene que los errores sigan en cero.
El LCD y el RTC comparten el bus I²C a 50 kHz.

### Cuánto tiempo queda abierto cada menú

El regreso automático por inactividad sirve para volver a ver el ciclo. Cada
giro o pulsación renueva el tiempo disponible.

| Pantalla | Sin tocar la perilla durante… | Qué sucede |
| --- | --- | --- |
| PRG/Pxx y sus listas, editores, ayudas y ejecución | **20 segundos** | Vuelve a la principal; descarta lo que todavía no guardaste. |
| PID-Autotune y sus subpantallas | **15 segundos** | Vuelve a la principal sin aplicar borradores ni cancelar un ensayo iniciado. |
| CFG, WiFi, Tiempo, Reloj RTC y Ayuda | **5 segundos** | Vuelve a la principal; descarta borradores. |
| Confirmaciones de parada o RESET | **5 segundos** | Se cancelan sin ejecutar la acción. |
| Edición de temperatura u horas en la principal | **30 segundos** | Cancela el número que todavía no confirmaste. |

Salir de una pantalla por inactividad **no detiene un ciclo**. El foco vuelve
al botón por el que entraste: CFG o PRG/Pxx. El portal WiFi tiene su propio
plazo de **5 minutos**, independiente de estos tiempos.

## Hacer un ciclo manual

El modo manual sirve para una sola combinación de temperatura y horas.
Podés elegir **20 a 80 °C**, de un grado por vez, y **1 a 99 horas**, de una hora
por vez. Al estrenar una memoria sin ajustes anteriores se proponen 60 °C y 8 h;
luego se recuperan tus valores guardados.

1. En la principal, llevá `>` a **Obj** y presioná.
2. Girá hasta la temperatura deseada y presioná para confirmarla.
3. Llevá `>` a **Dur**, presioná, elegí las horas y presioná de nuevo.
4. Revisá ambos valores. Llevá `>` a **INICIO** y presioná.

![Temperatura en edición, con el bloque sobre el número](docs/imagenes/editar-temperatura.svg)

**Confirmar un valor en la principal lo guarda; no arranca el ciclo.**
No hace falta buscar un botón Guardar para esos dos campos.

Al iniciar, primero aparece el precalentamiento. El contador de mantenimiento
empieza **cuando la lectura alcanza la temperatura objetivo por primera vez**.
Por ejemplo, 8 h a 60 °C significa llegar a 60 °C y después contar 8 h. Durante
esas 8 h el contador sigue avanzando aunque la lectura oscile alrededor del objetivo.
Al completar el tiempo aparece **FIN grande** y se apaga la resistencia.
El enfriamiento del ventilador continúa de forma independiente.

Mientras un ciclo manual está activo podés cambiar Obj y Dur con el mismo
procedimiento. Se conserva el tiempo transcurrido: si llevás las horas a un
valor que ya se cumplió, termina; si las aumentás, se extiende. Un ciclo que ya
finalizó necesita otro **INICIO**, aunque después aumentes las horas.

Para volver a este modo desde un programa seleccionado, consultá
[Volver a manual](#volver-a-manual).

## Crear subprogramas y combinarlos

Un **subprograma** es una letra con una temperatura y unas horas. Un **programa**
es una lista de esas letras, en el orden en que querés ejecutarlas.

| Elemento | Disponibles | Qué guarda |
| --- | --- | --- |
| Subprograma | **A a J**, diez letras | Una temperatura y una duración. |
| Programa combinado | **P01 a P10**, diez programas | De uno a veinte pasos, elegidos entre las letras guardadas. |

Las letras se pueden repetir. **A-B-A-C** vuelve a usar la misma configuración
de A en el tercer paso. Si necesitás dos configuraciones diferentes, guardalas
en dos letras distintas. La biblioteca empieza vacía: el ejemplo siguiente
hay que crearlo, no viene cargado como receta de fábrica.

### 1. Guardá primero las letras A, B y C

En la principal elegí **PRG > Biblioteca**. Durante un ciclo combinado el botón
se llama **P01**, P02, etc.; conserva el mismo acceso. Biblioteca mantiene el
recorrido de creación: Subprogramas primero y Programas después.

![Biblioteca, con Subprogramas antes que Programas](docs/imagenes/menu-man.svg)

1. Entrá a **Subprogramas**.
2. Elegí **A vacío** y presioná. Si ya existe A, vas a editar sus valores.
3. Presioná en **Temperatura**, elegí **80 °C** y confirmá presionando.
4. Girá a **Horas**, presioná, elegí **2 h** y confirmá.
5. Girá hasta **Guardar** y presioná. Volvés a la lista de letras.
6. Repetí el procedimiento con **B: 50 °C, 3 h** y **C: 60 °C, 4 h**.

![Editor de A con temperatura y horas](docs/imagenes/editar-subprograma.svg)

En este editor, confirmar cada número solo modifica el borrador.
**Guardar es lo que conserva el subprograma en memoria.** Volver o dejar pasar
20 segundos sin tocar la perilla descarta los cambios pendientes.

La lista queda así; las letras sin usar siguen vacías:

![Subprogramas A, B y C guardados](docs/imagenes/subprogramas.svg)

### 2. Armá P01 con la secuencia A-B-A-C

1. Desde la lista de letras, buscá **Volver** al final para regresar a Biblioteca.
2. Entrá a **Programas** y elegí **P01 vacío**.
3. Presioná **Crear**.
4. Presioná **Agregar paso**, elegí **A** y presioná.
5. Volvé a **Agregar paso** y elegí **B**. Repetí con **A** y después con **C**.
6. Revisá el orden desplazando la lista. Al final, elegí **Guardar**.

![Editor de pasos: A, B, A y C](docs/imagenes/editar-programa.svg)

El resultado guardado es **P01 · 04 pasos**. Si salís con Volver o pasan 20 s sin usar la perilla antes de Guardar,
se pierde ese borrador y se conserva la versión guardada anteriormente.

![Lista de programas con P01 guardado](docs/imagenes/programas.svg)

### 3. Elegilo para ejecutar y luego iniciá

Desde la principal, **PRG** abre directamente los programas guardados: no mezcla
posiciones vacías con recetas disponibles ni obliga a pasar por el editor.
Cada fila muestra Pxx, su nombre de hasta ocho caracteres y las horas de
mantenimiento. Estas horas no incluyen las esperas de temperatura.

![Selector de programas guardados por nombre y horas](docs/imagenes/elegir-programa.svg)

1. Entrá a **PRG** y elegí el programa, por ejemplo **P01**.
2. Revisá su nombre, **Total: 11h** y los pasos desplazando la lista.
3. Volvé a **Elegir P01** y presioná. Queda preparado, sin iniciar.
4. La principal muestra **P01 PARADO** en el pie; el botón sigue siendo **PRG**.
5. Elegí **INICIO** cuando quieras empezar. El botón pasa a **P01** durante
   el precalentamiento y la marcha.

![Revisión del programa y opción Elegir P01](docs/imagenes/revisar-programa.svg)

**Volver** o el timeout de 20 segundos durante la revisión conservan la selección
anterior. Al volver a PRG, el foco queda en el programa seleccionado.
**Biblioteca** abre los editores existentes. Si no hay programas, se muestra
**SIN PROGRAMAS** con acceso a Biblioteca. Durante un ciclo, el selector ofrece
**Ejecución**, Biblioteca y Volver; para cambiar el programa hay que detenerlo.

**Guardar no inicia. Elegir tampoco inicia. INICIO arranca desde el primer paso.**

Para crear: **PRG > Biblioteca > Subprogramas > Guardar letras > Programas >
Crear > Agregar pasos > Guardar**. Para usar una receta guardada:
**PRG > Pxx > Elegir Pxx > INICIO**. La ficha del editor conserva Seleccionar
como acceso a la misma revisión.

## Seguir, detener y cambiar un programa

### Qué sucede durante A-B-A-C

| Paso | Letra | Primero espera… | Después mantiene… |
| --- | --- | --- | --- |
| 1 | A | Llegar a 80 °C | 2 h a 80 °C |
| 2 | B | Bajar hasta 50 °C | 3 h a 50 °C |
| 3 | A | Volver a 80 °C | 2 h a 80 °C |
| 4 | C | Bajar hasta 60 °C | 4 h a 60 °C |

Son **11 horas de mantenimiento más el tiempo de las esperas térmicas**.
El comienzo de cada paso espera su objetivo antes de contar sus horas.
Cuando tiene que bajar, se apaga la resistencia y el ventilador sigue encendido
hasta alcanzar el objetivo. El tiempo de esa espera no cuenta como mantenimiento.

![Segundo paso del programa, esperando bajar a 50 grados](docs/imagenes/programa-en-marcha.svg)

En esta pantalla, `B02/04` quiere decir **letra B, paso 2 de 4**. `50C` es el
objetivo y `Real65.0C` la lectura actual. `Dur 03h` corresponde a B, y
`Res  03:00` indica que todavía quedan sus tres horas de mantenimiento:
aún está esperando llegar a 50 °C. Pas y Res siempre corresponden al **paso actual**.

Para consultar el avance general, entrá a **P01 > Ejecución**. Esa opción aparece mientras está activo
un ciclo combinado. Permite recorrer el paso actual y los tiempos de mantenimiento
del conjunto; las esperas térmicas no se suman como horas de mantenimiento.

### Al completar: FIN grande

Al terminar el ciclo manual o el **último paso** de un programa, aparece **FIN**
del tamaño de los números grandes, centrado en la pantalla.

![FIN grande centrado al completar el ciclo](docs/imagenes/fin-ciclo.svg)

El **primer giro o pulsación** quita el cartel y vuelve a la principal, conservando
el foco. Ese gesto no edita, no inicia otro ciclo ni cancela el enfriamiento.
Después de cerrarlo, **FIN no vuelve a aparecer para ese ciclo**, aunque pase tiempo
sin interactuar. Solo se habilita otra vez cuando se completa un ciclo nuevo.

No aparece entre pasos, al pulsar PARAR ni al finalizar autotune. No tapa menús,
borradores, fallas ni OTA; interactuar en un menú también descarta el aviso pendiente.
Un ciclo ya finalizado que se restaura al reiniciar no vuelve a mostrar este cartel.

### Enfriamiento al finalizar

Al terminar un ciclo manual o el último paso de un programa comienza el enfriamiento.
Después de cerrar FIN, la principal muestra **ENFRIANDO** mientras siga ventilando.
La resistencia queda apagada y el ventilador continúa hasta medir **35 °C o menos
durante 30 segundos continuos**, con un máximo de **20 minutos**. No suma tiempo
al ciclo ni cambia el contador terminado. También se aplica si acortás las horas
a lo ya transcurrido.

Si falla el sensor, mantiene ventilación hasta confirmar la temperatura o alcanzar
el máximo; la resistencia sigue apagada y la falla queda enclavada. Llegar al
límite de tiempo **no confirma que haya enfriado a 35 °C**. Sobretemperatura,
memoria o sistema apagan ambas salidas. Son valores iniciales aceptados para
simulación, pendientes de validación térmica real.

**PARAR** (con confirmación) o `/detener` cancela también el enfriamiento y apaga
ambas salidas. Una parada anticipada no abre cooldown. `/iniciar` permite comenzar
un ciclo nuevo durante cooldown, sujeto a las protecciones habituales; no retoma
el ciclo terminado. OTA permanece bloqueada mientras ventila.

Después de un reinicio con Done guardado repite una ventana acotada de ventilación
desde ese arranque. No reconstruye el enfriamiento anterior ni vuelve a calentar.

### Elegir histéresis, PI o PID

Entrá a **CFG > PID-Autotune**. El nombre del menú reúne los tres modos y la
calibración automática; **autotune es un ensayo temporal**, no un cuarto modo
para secar. El modo confirmado se aplica tanto al ciclo manual como a los pasos
de programas. La calibración es única para el equipo: no hay una distinta por
receta, paso o temperatura.

![Opciones de PID-Autotune](docs/imagenes/control-ssr.svg)

| Modo | Qué hace | Cuándo elegirlo en este proyecto | Qué hay que ajustar |
| --- | --- | --- | --- |
| **Histéresis** | Enciende y apaga con una banda fija de ±2 °C y conserva la demanda dentro de ella. | Para empezar sin calibración, comparar resultados o cuando la oscilación observada ya sea aceptable para el proceso. | Solo objetivo y duración del ciclo; la banda y los 10 s de bloqueo no se editan desde el menú. |
| **PI** | La parte proporcional responde a la diferencia con el objetivo; la integral acumula el error para corregir una desviación sostenida. | Es la primera opción que propongo probar después del autotune. Permite evaluar la mejora sin añadir el término derivativo. | Autotune real, elegir PI y **Guardar control**. |
| **PID** | Añade a PI una corrección por la velocidad de cambio de la temperatura medida, con filtro. | Para comparar con PI si queda un sobrepaso o una recuperación que querés mejorar. Conservarlo solo si la curva real resulta mejor y estable. | Puede reutilizar la calibración guardada: elegir PID y **Guardar control**. |

La elección depende de la respuesta térmica y del proceso. Como criterio de prueba: **histéresis como referencia, luego
PI y después PID si hace falta**. La derivada puede responder al ruido del sensor;
el filtro reduce ese efecto, pero no garantiza que PID mejore a PI. La explicación
general de P, I y D está en [MathWorks](https://www.mathworks.com/discovery/pid-control.html),
y la del ruido y filtrado de derivada en su [video sobre filtrado PID](https://www.youtube.com/watch?v=7dUVdrs1e18).

![Selector de los tres modos](docs/imagenes/control-modos.svg)

#### Cómo funciona la histéresis y cómo seleccionarla

Con objetivo **60 °C**, durante mantenimiento pide encender a **58 °C o menos**
y apaga a **62 °C o más**. Entre esos valores mantiene la demanda anterior.
Durante precalentamiento pide calor por debajo del objetivo. Siempre respetan
las protecciones y el bloqueo de diez segundos antes de volver a encender.

La banda describe los umbrales de decisión, **no promete que la temperatura física
quede entre 58 y 62 °C**: la inercia puede hacerla seguir subiendo después del corte.
El SSR facilita la conmutación, pero no elimina esa inercia.

Para usar este modo, con el ciclo parado:

1. Entrá a **CFG > PID-Autotune**, pulsá la primera opción y elegí **Histeresis**.
2. Seleccioná **Guardar control**. Se confirma y verifica la escritura; guardar no inicia.
3. Volvé a la principal, elegí objetivo y duración y usá **INICIO** cuando corresponda.

No necesita autotune. Si antes había una calibración guardada, pasar a histéresis
la conserva y permite volver a PI/PID sin repetir el ensayo. Sin una calibración
válida guardada, el equipo usa histéresis por defecto; no inventa ganancias.

#### Qué indica la primera opción del menú

La primera línea de **PID-Autotune** muestra el modo elegido y su estado. Pulsala
para elegir **Histeresis**, **PI** o **PID**; después usá **Guardar control** para
confirmar. El texto indica si hay calibración disponible y si la elección está confirmada.

| Texto | Significado y siguiente paso |
| --- | --- |
| **PI Sin Calibrar** / **PID Sin Calibrar** | No hay una calibración válida disponible. Primero ejecutar autotune y guardar su resultado; no se puede activar PI/PID sin él. |
| **PI Sin Guardar** / **PID Sin Guardar** | Ya hay parámetros disponibles, pero el modo elegido o el resultado nuevo del ensayo todavía no está confirmado. Pulsar **Guardar control** para aplicarlo. |
| **PI Calibrado** / **PID Calibrado** | Modo y parámetros confirmados. Guardar no inicia un ciclo. |
| **Histeresis** | Control por banda fija, sin necesidad de calibración. |
| **HIST. Sin Guardar** | Se eligió histéresis o hay un resultado nuevo pendiente de confirmar; guardar aplica la elección. Se abrevia solo para que el estado entre completo en la fila. |

![PI elegido sin calibración disponible](docs/imagenes/control-borrador.svg)

![PI con parámetros disponibles y pendiente de guardar](docs/imagenes/control-sin-guardar.svg)

**Sin calibrar y sin guardar son estados distintos.** Una calibración guardada
permite cambiar entre PI y PID sin repetir el ensayo; elegir el nuevo modo sigue
requiriendo Guardar. Un resultado nuevo de autotune también requiere Guardar aunque
se conserve el mismo modo. Volver o 15 segundos sin interacción descartan la
selección de modo, sin aplicarla; el resultado del ensayo permanece en RAM.

#### Preparar una sintonía real

El autotune necesita observar cómo calienta y enfría el horno real. Sin un horno que responda térmicamente, no se obtienen parámetros útiles: el ensayo
puede terminar **SIN RESPUESTA**.
Los resultados de las plantas artificiales de las pruebas nunca se cargan como
calibración del equipo.

Usá una disposición representativa de bandejas, ventilación,
carga y posición del sensor, y mantenela durante el ensayo. Anotá la condición
para poder repetir la comparación. Una calibración con una disposición puede no
servir igual después de cambiar resistencia, sensor, ventilación o carga.

Antes de iniciar:

- El ciclo debe estar **parado**, sin falla, sin cooldown y sin OTA.
- Debe haber lecturas válidas y frescas: al menos tres conversiones separadas por
  800 ms, que cubran dos segundos y estén por debajo de 83 °C. Esto confirma
  continuidad del sensor; no exige una temperatura completamente inmóvil.
- Elegí **Objetivo tune** entre **30 y 75 °C**, próximo al uso que querés evaluar y
  al menos **2 °C por encima** de la lectura actual. Si está demasiado caliente,
  esperá a que enfríe. El objetivo del ensayo no cambia el del ciclo preparado.

#### Procedimiento de autotune y guardado

1. Entrá a **CFG > PID-Autotune** y ajustá **Objetivo tune**. El límite de 75 °C
   pertenece a la sintonía; el objetivo normal de secado conserva su rango 20–80 °C.
2. Elegí **Iniciar autotune**. La confirmación empieza en **No**: girá a **Sí** y pulsá.
   El ensayo aplica calor y mantiene el ventilador; no inicia un programa ni cuenta
   horas de mantenimiento.

![Confirmación de autotune, inicialmente en No](docs/imagenes/autotune-confirmar.svg)

3. La principal muestra **SINTONIZANDO** y el tiempo del ensayo. Puede encender y
   apagar la resistencia varias veces: busca oscilaciones alrededor del objetivo.
   El timeout de los menús vuelve a principal sin cancelar el ensayo.

![Ensayo en curso, sin contar horas de secado](docs/imagenes/autotune-en-marcha.svg)

4. Al terminar, entrá otra vez a **CFG > PID-Autotune > Ver parametros**.
   **LISTO: GUARDAR** indica un resultado válido todavía en RAM. Si aparece una
   causa de aborto, consultá la tabla siguiente: no hay un ajuste nuevo para guardar.
5. Para la primera prueba, pulsá la primera opción y elegí **PI**; al abrir el menú después
   de una primera sintonía lista se propone PI. Revisá los parámetros y pulsá
   **Guardar control**. La escritura y relectura de NVS deben terminar correctamente.
6. Guardar confirma modo y calibración y **no inicia** el ciclo. Volvé a la principal,
   verificá objetivo y duración y usá **INICIO** explícitamente para probar la regulación.
   Si sigue el cooldown del ensayo, podés esperar su fin; un nuevo INICIO explícito
   puede interrumpirlo bajo las protecciones habituales.

![Resultado ilustrativo pendiente de guardar](docs/imagenes/autotune-listo.svg)

**Los números de esta imagen son un ejemplo didáctico del renderizado, no una
calibración del horno ni valores para copiar.** El resultado real depende de su curva.

El resultado del ensayo queda disponible en RAM aunque expire el menú, hasta que
se guarde, se reemplace por otro ensayo o se reinicie. Un reinicio no retoma el
autotune ni recupera un resultado sin guardar. La calibración ya confirmada sí
persiste; un registro activo corrupto bloquea con error de memoria, sin rescatar
silenciosamente otro banco.

#### Qué hace el ensayo y cuándo aborta

El autotune ordena 0/100 % de resistencia alrededor de una banda de **±0,5 °C**.
Descarta el primer período transitorio y evalúa cuatro períodos completos: amplitud
y período deben mantenerse dentro del 25 % de sus respectivos promedios. La amplitud
media debe ser al menos 0,7 °C y el período estar entre 20 y 1.800 segundos.
Estos son criterios del algoritmo, no ajustes accesibles desde el encoder.

| Mensaje o situación | Qué significa y qué hacer |
| --- | --- |
| **SIN RESPUESTA** | No observó una subida de al menos 1 °C en tres minutos desde el inicio. Revisá la respuesta térmica y las conexiones antes de repetir; no se corrige eligiendo PID. |
| **TIEMPO AGOTADO** | Llegó a 45 minutos totales o a 15 minutos sin cambiar de tramo de calentamiento/enfriamiento. Puede que el sistema no cruce la banda con suficiente rapidez. |
| **SIN ESTABILIDAD** | El aviso de Telegram indica qué criterio falló y el valor medido. En `/estado` se pueden consultar la amplitud y el período de los cuatro ciclos evaluados. |
| **LIMITE TEMPERATURA** | Alcanzó objetivo+8 °C o 83 °C. Se corta el ensayo; el enclavamiento general de sobretemperatura a 85 °C sigue siendo independiente. |
| **FALLO DE SENSOR** | Lectura inválida, ausente o discontinuidad de conversiones. No guarda un resultado nuevo; resolver la lectura antes de repetir. |
| **PARAR** o `/detener` | Cancela el ensayo y las salidas. El botón **Cancelar / parar** del menú también permite cancelarlo. No confirma una calibración. |
| Error al guardar | No aplica el nuevo ajuste en RAM sin escritura verificada. Una falla de memoria mantiene las protecciones; no reintentar energizar para ignorarla. |

Al completar normalmente o abortar por límite térmico, tiempo, falta de respuesta
o inestabilidad, se corta la resistencia y se abre el cooldown acotado del
ventilador. Una falla de sensor o crítica aplica su política de seguridad. Una
parada explícita cancela también el cooldown.

#### Cómo comparar PI y PID sin repetir innecesariamente el autotune

Con una calibración guardada, el firmware calcula los coeficientes de ambos modos.
Para pasar de PI a PID, pará el ciclo de prueba de forma explícita o esperá a que
termine, elegí **PID** desde la primera opción de PID-Autotune y pulsá
**Guardar control**. Después
iniciá otro ciclo. Para volver a PI, repetí la selección y el guardado. No se puede
cambiar el modo confirmado durante un ciclo activo; el borrador por sí solo no actúa.

Compará con la misma temperatura, condición inicial, bandejas y carga. Observá:

- El máximo sobrepaso después de llegar por primera vez al objetivo.
- Cuánto tarda en asentarse y qué oscilación mantiene después.
- Si queda una diferencia sostenida respecto del objetivo.
- Cómo se recupera ante los cambios que realmente tendrá el proceso.

El control dispone de potencia de calentamiento **0–100 %**, no de refrigeración
activa. En una bajada de programa, la resistencia queda apagada y el ventilador
continúa; PI o PID no pueden exigir enfriamiento adicional al disponible.
No cambies de modo por ver solo el primer pico: registrá también el mantenimiento.
Si PI ya cumple lo que necesitás, podés conservarlo. Si PID mejora las mediciones
sin oscilación problemática, guardalo. Si ninguno resulta adecuado, podés volver
a histéresis y revisar la configuración térmica antes de repetir la sintonía.

Repetí autotune cuando las condiciones cambien de forma relevante o la calibración
no represente el uso. Repetirlo requiere que termine el cooldown y que vuelva a
cumplirse la condición de temperatura inicial. El ajuste no se adapta solo durante
un ciclo; tampoco hay autotune ni edición de ganancias por Telegram.

#### Qué muestran Kp, Ti y Td

**Ver parametros** muestra el modo del borrador, Kp, Ti y Td, el objetivo usado para
calibrar y la ventana SSR de 2 s. Con un resultado nuevo listo muestra ese resultado;
en otro caso, la calibración confirmada. No es un editor manual de números.

| Parámetro | Interpretación en este firmware |
| --- | --- |
| **Kp** | Puntos porcentuales de potencia por cada °C de error proporcional. |
| **Ti** | Tiempo integral en segundos. La contribución integral corrige el error persistente y tiene protección para no acumular una demanda que empeore la saturación. |
| **Td** | Tiempo derivativo en segundos; en PI vale cero. PID usa la pendiente filtrada de la medición, para evitar un salto derivativo al cambiar el objetivo. |
| **SSR %** | Potencia calculada/ordenada, no una medición eléctrica. 25 % corresponde aproximadamente a 0,5 s ON por ventana de 2 s, sujeto a cortes y protecciones. El ventilador no sigue estos pulsos. |

Para quien quiera revisar el cálculo: del ensayo se estiman Ku y Pu; se aplican
**Tyreus–Luyben**, PI: `Kp=Ku/3,2`, `Ti=2,2·Pu`; PID: `Kp=Ku/2,2`,
`Ti=2,2·Pu`, `Td=Pu/6,3`. La [tabla de Michigan Technological University](https://pages.mtu.edu/~tbco/cm416/zn.html)
documenta esos factores. La implementación concreta está en
[SsrControl.h](Horno/SsrControl.h) y [Autotune.h](Horno/Autotune.h).
No hace falta calcular ni ingresar estos valores a mano.

PI/PID conservan sensor fresco, corte general de 85 °C, NVS/watchdog y exclusión
OTA. Los diez segundos de inhibición se aplican al arranque, nuevo ciclo,
cambio de objetivo/paso y recuperación; los pulsos de cada ventana no esperan
diez segundos entre sí. Además se corta de inmediato al alcanzar objetivo+2 °C,
sin garantizar ausencia de sobrepaso por inercia. Estas protecciones no alteran el
inicio del contador al primer cruce del objetivo ni la copia congelada de un programa.

### Detener un ciclo

En la principal, elegí **PARAR**. Se abre esta confirmación:

![Confirmación para detener, con No seleccionado inicialmente](docs/imagenes/parar.svg)

Girá a **Sí** y presioná para detener. **No** o 5 segundos sin interacción
cancelan la confirmación. **PARAR** y **Detener** de Telegram apagan las salidas y
guardan el paso, la fase y el tiempo exacto. Mientras está **PARADO**, el contador
queda quieto. Desde Telegram, **`/resumir`** o el botón **Resumir** retoma ese ciclo incluso después
de apagar, reiniciar o actualizar el ESP32.

Si estaba contando, continúa desde el tiempo guardado aunque haya enfriado.
Si todavía esperaba llegar a la temperatura del paso, vuelve a esperar ese objetivo.
**INICIO** o **`/iniciar`** arrancan un ciclo nuevo desde cero. Cambiar la
temperatura o duración manual, o elegir otro modo o programa, descarta la pausa.
Solo se pueden resumir ciclos detenidos con firmware que ya guarde esta pausa.

### Editar o borrar recetas

Para cambiar una letra, entrá a **PRG/Pxx > Biblioteca > Subprogramas > letra**, modificá
los valores y elegí **Guardar**. Los programas que usan esa letra tomarán los
nuevos valores cuando vuelvas a seleccionarlos.

Para cambiar una secuencia, entrá a **Programas > P01 > Editar pasos**.
Al presionar sobre un paso podés elegir **Cambiar letra**, **Insertar antes**
o **Quitar paso**. **Agregar paso** añade uno al final. Terminá con **Guardar**.
Podés guardar hasta veinte pasos por programa.

Al comenzar un ciclo, el equipo guarda una copia de todos sus pasos.
**Editar la biblioteca durante la marcha no cambia la ejecución que ya empezó.**
Después de cualquier cambio de biblioteca, volvé a elegir el programa desde
**PRG > Pxx > Elegir Pxx** antes del próximo INICIO, incluso si modificaste otra letra o programa.
Si aparece **Revisar programa**, ese es el recorrido que tenés que repetir.

**Borrar** aparece al seguir girando en el editor de una letra existente o en
el menú de un programa guardado; pide confirmación. No se puede borrar una
letra usada por un programa: quitá primero sus referencias o borrá ese programa.
Tampoco se puede borrar el programa seleccionado.

### Volver a manual

Con el ciclo inactivo, entrá a **PRG** y elegí **Volver a manual**. También
se conserva esa opción dentro de Biblioteca > Programas. Se recuperan los últimos ajustes manuales de temperatura
y horas. El botón de la principal muestra PRG. Elegir el modo no arranca un ciclo.

### Leer las ayudas del propio equipo

**PRG/Pxx > Biblioteca > Ayuda Programas** recuerda cómo crear las letras y armar una secuencia.
**CFG > Ayuda** explica las opciones de configuración. Las cuatro filas se usan
para texto, sin título ni pie: girá para leer y presioná para volver.
Si dejás de interactuar, vuelve a la principal a los 20 s en PRG o 5 s en CFG.
En el LCD real los nombres de opciones se destacan en **mayúsculas**; en el mockup HTML se
ven con letras invertidas.

## Configurar reloj, WiFi y tiempo mostrado

Entrá a **CFG** desde la principal. El menú no tiene un título que ocupe una fila:

![CFG con reloj, WiFi, tiempo, versión, Ayuda y Volver](docs/imagenes/cfg.svg)

A la izquierda aparecen **Reloj RTC**, **WiFi**, **PID-Autotune** y **Tiempo**, una opción
por fila, sin corchetes. A la derecha se alinean la versión en la segunda fila,
**Ayuda** en la tercera y **Volver** en la cuarta. PID-Autotune abre los modos y la calibración del regulador.
Recordá que CFG vuelve a la principal tras **5 segundos** sin usar la perilla.

### Ajustar fecha y hora

Entrá a **CFG > Reloj RTC**. RTC es el reloj del equipo, que conserva la fecha y
la hora. La pantalla usa la hora local de **Buenos Aires, UTC-3**, en formato de
24 horas.

![Editor del reloj con fecha, hora, Guardar y Volver](docs/imagenes/reloj.svg)

1. Elegí la hora, presioná, girá al valor correcto y presioná para confirmarlo.
2. Hacé lo mismo con los minutos y, si hace falta, día, mes y año.
3. Elegí **Guardar** para aplicar todo al reloj.

El orden de navegación es hora, minutos, día, mes, año, Guardar y Volver.
Confirmar un campo no escribe todavía el reloj. **Volver o el regreso automático
descartan todo el ajuste pendiente.** Al guardar manualmente, el equipo conserva
esa elección y no la reemplaza con la sincronización de Internet.

Si dice **Reloj (sin RTC)**, no se puede editar un reloj ausente. Si la hora no
es válida, la principal muestra `--:--`. Ajustar el reloj no cambia las horas
ni el avance de un ciclo.

### Conectar a tu red WiFi

Entrá a **CFG > WiFi**. La pantalla muestra si está conectado y, cuando tiene
conexión, la dirección IP real dentro de tu red.

![Estado WiFi sin conexión](docs/imagenes/wifi.svg)

Para configurar o cambiar la red:

1. Elegí **Config.** y presioná. Se abre una red local llamada **Horno-Setup**.
2. Desde el teléfono o la computadora, conectate a Horno-Setup con la clave
   del equipo. Si avisa que esa red no tiene Internet, mantené la conexión.
3. Abrí **http://192.168.4.1** en el navegador si el portal no aparece solo.
4. En el portal, elegí tu red WiFi, ingresá su contraseña y guardá.
5. Volvé a conectarte a tu red habitual. Revisá **CFG > WiFi** para confirmar
   que aparezcan CONECTADO y una IP de esa red.

![Portal local abierto, con Horno-Setup y su dirección](docs/imagenes/portal.svg)

El portal permanece abierto hasta **5 minutos**. También podés cerrarlo desde
**CFG > WiFi > Cerrar AP**. AP es la red temporal de configuración.
El regreso del LCD a la principal después de 5 segundos **no cierra esa red**.
El portal se abre solo cuando lo pedís; perder WiFi no lo abre automáticamente.
Al salir, el controlador intenta recuperar su conexión habitual.

El puerto OTA de `horno-esp32.local` vuelve a anunciarse después de **PARAR** o,
si el ciclo terminó por sí solo, cuando se apaga el ventilador del enfriamiento.
Si el IDE tarda en mostrarlo, consultá la IP del equipo en **CFG > WiFi** para
distinguir la conexión WiFi del descubrimiento del puerto OTA.

El portal también permite configurar Telegram: **Token Telegram** y
**ID de TU usuario de Telegram (no del bot)**. En un equipo ya configurado,
los campos vacíos conservan los datos existentes: no hace falta cargarlos
otra vez por una actualización. La clave de Horno-Setup y las credenciales
son privadas y no están publicadas en este repositorio.

El control de temperatura y el contador siguen funcionando aunque se pierdan
WiFi o Internet. Telegram y las notificaciones necesitan recuperar la conexión.

### Elegir qué tiempo ver

Entrá a **CFG > Tiempo**, girá hasta la opción y presioná para aplicarla.
La elección se guarda y vuelve a usarse después de reiniciar.

![Selector de tiempo con sus tres opciones completas](docs/imagenes/tiempo.svg)

| Opción | En la principal | Cómo leerlo |
| --- | --- | --- |
| Transcurrido | `Pas:01:30` | Ya se contó 1 h 30 min de mantenimiento. |
| Cuenta regresiva | `Res:06:30` | Faltan 6 h 30 min de mantenimiento, redondeando hacia arriba al minuto. |
| Hora de finalización | `Fin:18:05` | Hora local estimada de fin, si ya se puede calcular. |

Cambiar esta vista no cambia el ciclo ni su duración. Volver o salir por
inactividad sin elegir una opción conserva la vista anterior.

**¿Cuándo se puede calcular Fin?** En manual, cuando ya alcanzó la temperatura y
está contando. En un programa combinado, **cuando está contando el último paso**.
Antes se muestra `--:--`: todavía no se sabe cuánto van a tardar las esperas para
subir o bajar de temperatura. También necesita un reloj válido.

Por ejemplo, en A-B-A-C no hay una hora global de fin durante A, B ni el segundo A.
Cuando C alcanza 60 °C y empiezan sus 4 horas, ya puede estimarse el final.
`F+1:` indica mañana; `F+2:`, dentro de dos días. Parado, precalentando,
finalizado o con falla, la vista Fin muestra `--:--`.

### Recuperar el sensor y reactivar el ciclo

Ante una lectura inválida o vencida, la salida se apaga inmediatamente y se guarda
la falla con el contador y el paso interrumpidos. La última lectura correcta
**nunca se usa para permitir calor**.

Si había un ciclo activo identificado, el LCD muestra **REVISANDO / ESPERE**
y el horno sigue tomando muestras. Cuando confirma **tres conversiones frescas,
menores de 83 °C**, separadas al menos 800 ms y durante al menos dos segundos,
**retoma el mismo ciclo automáticamente**, incluso tras una espera larga o un
reinicio normal. Conserva fase, contador, paso y ajustes congelados. Las lecturas
inválidas, vencidas o de 83 °C o más reinician la confirmación. Los episodios
recuperados quedan en el aviso periódico y en `/estado`.

Si no hay un ciclo suspendido (estaba parado, terminó o en enfriamiento), el horno
sigue monitoreando y **vuelve solo a PARADO** al confirmar las mismas tres lecturas
estables, sin iniciar nada. Conserva una parada voluntaria guardada para `/resumir`
y el enfriamiento en curso. El LCD muestra **ERROR SENSOR** sin lectura válida y
**REVISANDO / ESPERE** mientras confirma. Por Telegram no se avisa si se recupera en
menos de un minuto; si la falla dura más, avisa una vez y otra al volver. Con
`/debug` informa cada episodio en el acto.

Desde Telegram:

- **`/reanudar`** (alias `/reiniciar`) retoma el ciclo identificado. **Si llevaba
  7 de 8 horas, queda una hora**. En programas sigue el mismo paso con la copia
  congelada, aunque se haya editado la biblioteca. No suma falla, apagado ni arranque.
- **`/reset_sensor`** reconoce en el acto la falla de sensor recuperado estable
  y deja **PARADO**, sin esperar la confirmación automática. Descarta la fase
  suspendida por la falla; sin ciclo suspendido la recuperación ya es automática.
  Si el usuario ya había detenido el ciclo, conserva su avance para `/resumir`.
- **`/iniciar`**, después de la recuperación o del RESET, comienza un ciclo **nuevo
  desde cero** y desde el primer paso. Para conservar el trabajo cumplido, usar
  `/reanudar`.
- **`/detener`** cancela la recuperación automática y guarda el avance como
  parada voluntaria. Si sigue en falla, `/resumir` requiere que el sensor vuelva
  a estar estable.

Para el mensaje **Sin ciclo a retomar**, enviar `/reset_sensor` y, cuando confirme
PARADO, `/iniciar` para empezar de nuevo. `00:00` no prueba que hubiera un ciclo
activo. Si no existe una fase suspendida identificada, no se puede deducir ni recuperar
un contador ya borrado.

Las vías de reanudación y el RESET remoto verifican sensor estable, NVS/watchdog
y reserva OTA, y guardan/releen el resultado antes de permitir calor. Se conserva
el bloqueo OFF→ON de 10 s: retomar el contador no significa encendido inmediato.
**85 °C enclava sobretemperatura inmediata**, incluso durante la observación.
Sobretemperatura y ERROR SISTEMA requieren RESET local. ERROR MEMORIA requiere resolver la causa. Tras un reinicio anormal con un ciclo activo o suspendido, ERROR SISTEMA
bloquea también la reanudación automática.

La ayuda del bot está en **Ayuda**, `/ayuda` o `/help`, incluso durante un borrador.

## Usar Telegram

El bot del proyecto es **[@deshidratabot](https://t.me/deshidratabot)**.
Una vez configurado en el equipo, abrí su chat privado y enviá `/start`:
vas a recibir el estado y el teclado de control. Solo acepta al usuario
privado autorizado en la configuración.

| Mensaje o botón | Qué hace |
| --- | --- |
| `/start` | Muestra el estado y el teclado. No inicia el ciclo. |
| `/estado` o **Estado** | Consulta temperatura, fase, tiempo, fallas del ciclo, intervalo de avisos y, si corresponde, programa y paso. |
| `/debug` | Activa o desactiva el detalle técnico al final de los informes. Se recuerda tras un reinicio. |
| `/b1`, `/b2`, `/b3` | Envía el estado cada 1, 2 o 3 horas durante un ciclo. Admite de `/b1` a `/b99`. |
| `/b0` | Desactiva el estado periódico. |
| `/pantalla` | Resincroniza el LCD y redibuja la vista. La respuesta confirma la solicitud y un aviso informa el resultado de la comunicación I²C. |
| `/iniciar` o **Iniciar** | Arranca el modo que dejaste seleccionado desde el control o Telegram: manual o P01–P10. |
| `/detener` o **Detener** | Apaga las salidas, guarda el avance y cancela la reanudación automática por sensor. |
| `/resumir` o **Resumir** | Retoma el ciclo detenido con su fase, contador y paso guardados. |
| `/reanudar` o `/reiniciar` | Tras SensorFault recuperado estable, retoma fase, contador y paso guardados. |
| `/reset_sensor` | Reconoce el sensor recuperado estable y deja PARADO. Descarta la fase suspendida por la falla; sin ciclo suspendido la recuperación es automática. |
| `/temp 60` | Cambia el objetivo manual a 60 °C; admite 20–80. |
| `/time 8` | Cambia la duración manual a 8 horas; admite 1–99. |
| **Temp +5 / Temp -5** | Sube o baja cinco grados en manual. |
| **Temp +1 / Temp -1** | Sube o baja un grado en manual. |
| **Horas +1 / Horas -1** | Sube o baja una hora en manual. |
| `/subprogramas` o **Subprogramas** | Lista las letras A–J y abre el asistente para consultar y configurar recetas. |
| `/programas` o **Programas** | Lista P01–P10 y abre el asistente para consultar y configurar recetas. |
| `/sub A 80 2` | Prepara la letra A a 80 °C y 2 h. Pide confirmar con **Guardar**. |
| `/programa P01 A-B-A-C` | Prepara esa secuencia de pasos para P01. Pide confirmar con **Guardar**. |
| `/nombre P01 FRUTAS` | Prepara el nombre del programa; `-` lo quita. Pide confirmar con **Guardar**. |
| `/usar P01` | Deja seleccionado el programa. No inicia el ciclo. |
| `/borrar A` o `/borrar P01` | Borra una letra o un programa. Pide confirmar con **Guardar**. |
| `/manual` | Vuelve al modo manual. No inicia el ciclo. |
| `/cancelar` o **Cancelar** | Descarta el borrador del asistente sin guardar. |
| **Ayuda**, `/ayuda` o `/help` | Muestra comandos y cómo seguir ante una falla de sensor, sin cerrar el borrador. |

El informe de estado usa palabras simples: resistencia, ventilador y reloj, y con
un programa a qué paso va. Mientras espera temperatura se ve así:

```text
Estado: ESPERANDO TEMPERATURA
Temperatura: 61.3 C / objetivo 65 C
Programa: P01 MANZANA, paso 1 de 3 (A: 65 C, 1 h)
Lleva calentando: 01:02 h. El tiempo del paso empieza a contar al llegar a 65 C.
Resistencia: Encendida
Ventilador: Encendido
Reloj: OK
```

En marcha muestra `Duracion`, `Transcurrido` y `Restante` en horas y minutos, por
ejemplo `11:57 h` y `02:03 h` para un ciclo de 14 horas. Las esperas de temperatura
no cuentan para el ciclo. El detalle técnico (control, diagnóstico, fallas por tipo
y telemetría de la sonda) aparece solo con `/debug`, que cierra con el tiempo desde
el arranque y la versión instalada.

En modo programado, /temp y /time se rechazan para conservar los pasos
elegidos. Los botones **Temp** también ajustan un ciclo manual en marcha, como
`/temp`, sin reiniciar el tiempo; un paso que deje el objetivo fuera de 20–80 °C
se rechaza. Las letras, secuencias y selección se pueden preparar con la perilla
o con el asistente de Telegram. El reconocimiento general de fallas, el portal, el reloj y la
vista de tiempo siguen siendo locales. `/reanudar` (alias `/reiniciar`) y `/reset_sensor` son las excepciones
para la falla de sensor recuperado estable.

El intervalo queda guardado para futuros ciclos. La espera empieza al iniciar el
ciclo o al cambiar el intervalo durante la marcha. Los avisos periódicos se
envían en precalentamiento y durante el ciclo, y cesan al parar, finalizar o
entrar en falla. El enfriamiento conserva sus propios avisos de inicio y fin.
Si no hay conexión, el bot puede enviar un estado actual al volver la red,
si el ciclo sigue activo.

El aviso periódico y `/estado` muestran el total de fallas del ciclo y la
cantidad por tipo: sensor, sobretemperatura, memoria y sistema. Una falla
enclavada cuenta una vez. Si el ciclo se reanuda tras una falla de sensor,
conserva el recuento y el plazo del aviso. Un ciclo nuevo empieza el recuento de cero. Tras reiniciar el ESP32,
se conserva en el resumen el episodio de sensor que quedó guardado con
el ciclo suspendido.

Los episodios de sensor se agrupan por el primer síntoma detectado: bus sin
respuesta, sonda sin identificar, respuesta en ceros, CRC incorrecto, muestra
vencida, lectura fuera de rango o patrones compatibles con reinicio de la sonda
o alimentación insuficiente. Un episodio restaurado puede quedar sin clasificar.
El detalle describe lo que observó el controlador. Para atribuirlo a la sonda,
al cable o a su alimentación hace falta comprobar el montaje.

Un CRC incorrecto admite una sola relectura de la misma conversión antes de
considerarla inválida. El beacon y `/estado` muestran esos CRC recuperados en
un contador aparte, sin contarlos como pausas del ciclo.

El ESP32 busca la sonda al arrancar y conserva su ROM durante toda la sesión.
Si detecta una sonda distinta, lo registra y avisa por Telegram. Si al arrancar
la sonda no responde, usa la última ROM que pudo guardar. Si todavía no tiene
una ROM guardada, hace falta reiniciar con la sonda conectada para identificarla.

El beacon compara el acumulado del ciclo con el intervalo desde el último aviso
entregado. Incluye intentos, fallos, CRC recuperados, cantidad de pausas y tiempo
total en pausa. Separa las pérdidas de presencia al pedir conversión, antes de
leer y después de leer. Para cada encendido y apagado del SSR y del ventilador,
cuenta lecturas correctas al primer intento, CRC recuperados y fallos dentro
de los **250 ms** siguientes. Una lectura puede coincidir con dos conmutaciones.
También cuenta los intentos fuera de esas ventanas y muestra la hora local,
duración y antigüedad de cada conmutación en los dos últimos episodios.
Las estadísticas de diagnóstico se mantienen en RAM.

Al terminar el enfriamiento, Telegram indica el motivo, cuánto duró y la
temperatura final si tiene una lectura fresca. En sobretemperatura, el
diagnóstico distingue la temperatura del disparo de la lectura actual.
El autotune distingue el límite de 45 minutos del ensayo del límite de
15 minutos por tramo y, si falta respuesta, muestra la subida máxima medida.

### Crear letras desde Telegram

1. Pulsá **Subprogramas** en el teclado del bot, o enviá `/subprogramas`.
2. Elegí una letra **A–J**. El bot muestra las que ya están guardadas.
3. Ingresá la temperatura, por ejemplo **80**, y luego las horas, por ejemplo **2**.
4. Revisá el resumen y pulsá **Guardar**. **Cancelar** descarta el borrador.

Para hacerlo más rápido, `/sub A 80 2` prepara lo mismo y pide confirmar con
Guardar. Repetí para B y C. Esto guarda recetas; no inicia un ciclo.

### Crear, nombrar y elegir un programa desde Telegram

1. Pulsá **Programas** o enviá `/programas`. Elegí **P01–P10**.
2. Pulsá **Editar pasos**. Tocá letras para agregarlas al final, o escribí una
   secuencia completa como **A-B-A-C** para reemplazar la actual. **Quitar ultimo**
   elimina el último paso del borrador.
3. Pulsá **Revisar**, comprobá cada temperatura/duración y elegí **Guardar**.
4. Volvé a **Programas > P01 > Nombre** y escribí el nombre deseado. El bot muestra
   cómo queda adaptado; **Guardar** lo confirma. Podés nombrar incluso un programa vacío.
5. Elegí **Seleccionar** para dejarlo preparado. Cuando corresponda, **/iniciar**
   arranca el ciclo; seleccionar y guardar nunca lo arrancan.

El nombre admite **hasta 8 caracteres**, adaptados a mayúsculas ASCII. Las tildes
se quitan y la ñ se convierte en N; se admiten números, espacios, guion y guion
bajo. Por ejemplo, **Piñas secas** queda **PINAS SE**. Los símbolos incompatibles
se eliminan y el resultado se muestra antes de guardarlo. Usá **-** para quitar el nombre.

En la lista y al entrar al programa se muestra junto a P01. Si falta espacio,
**pasos** se abrevia a **p.**, conservando todas las letras del nombre. En la
principal sigue apareciendo P01 porque ese botón ocupa cinco columnas.

![Programas con nombre de ocho caracteres y abreviatura de pasos](docs/imagenes/programas-nombre.svg)

![Entrada al programa conservando el nombre completo](docs/imagenes/entrada-programa-nombre.svg)

Atajos equivalentes:

```text
/programa P01 A-B-A-C
Guardar
/nombre P01 FRUTAS
Guardar
/usar P01
/iniciar
```

`/manual` recupera el modo manual cuando está inactivo y sin falla. **Borrar** o
`/borrar P01` pide confirmación; `/borrar A` permite quitar una letra que ningún
programa use. No se puede borrar el programa seleccionado. `/usar` y **Seleccionar**,
como `/manual`, solo se aceptan con el horno inactivo y sin falla. El número de
programa se puede escribir `P01`, `P1` o `1`.

El borrador del asistente vence tras **5 minutos**. **Cancelar**, `/cancelar` o
`/start` salen de la edición sin guardar. Si el encoder u otra edición cambian
la biblioteca mientras tanto, el bot pide consultar y revisar de nuevo para no
pisar esos cambios. Los ciclos activos conservan su copia de pasos aunque edites
las recetas: seleccioná nuevamente el programa antes del próximo inicio.

**Estado y Detener** siguen disponibles durante el asistente. El texto suelto
**Iniciar** o **Resumir** dentro de un borrador no actúa; para iniciar o retomar
desde ahí usá la orden explícita **/iniciar** o **/resumir**. Si querés un nombre que
coincida con un botón reservado, como Estado, podés usar `/nombre P01 ESTADO`.

Cada mensaje del asistente dice qué respuesta se acepta en ese paso. Si no entiende
algo, responde qué recibió y repite las opciones; por ejemplo, en la confirmación
solo espera **Guardar** o **Cancelar**. Pulsar **Revisar** dos veces muestra la misma
confirmación. Si un atajo (`/sub`, `/programa`, `/nombre`, `/usar`, `/borrar` o
`/manual`) reemplaza un borrador con cambios sin guardar, el bot avisa que se
descarta. Al guardar, confirma qué guardó y vuelve el teclado principal. Un programa
sin pasos no se puede seleccionar.

El bot responde si la orden fue aceptada o rechazada y muestra el estado.
Si la rechaza, explica el motivo, el rango o la condición que falta (por ejemplo,
temperatura de 20 a 80 °C, horas de 1 a 99, horno parado y sin falla, o sensor
estable) y qué hacer para seguir. Puede enviar avisos de cambios de fase y finalización, pero una falla de red
puede impedir que lleguen. **Si no recibís respuesta, consultá Estado antes
de repetir una orden.** El equipo rechaza mensajes antiguos y necesita una
hora válida para aceptar órdenes; si informa un problema de hora, revisá el
reloj y la conexión. No ejecuta una cola de órdenes viejas al reconectarse.

## Qué pasa al cortar la alimentación o ante una falla

### Recuperación de un ciclo

Al volver la alimentación o tras un reinicio normal, el equipo recupera el ciclo
guardado: modo, paso, objetivo, duración y contador. Primero espera una lectura
válida del sensor y las protecciones de arranque. **No cuenta como trabajo el
tiempo que estuvo apagado ni el tiempo de arranque.**

Durante la marcha se guarda un punto de recuperación cada 30 segundos y también
al cambiar de fase o de paso. Un corte repentino puede hacer perder hasta esos
30 segundos no guardados. Si estaba contando mantenimiento, recupera ese contador
aunque se haya enfriado; si estaba esperando la temperatura, sigue esperando.
Un ciclo finalizado sigue **FINALIZADO** y puede repetir el enfriamiento con
la resistencia apagada. Un reinicio por watchdog, excepción o causa desconocida
con ciclo activo o suspendido queda en **ERROR SISTEMA**.

### Entender los mensajes de error

Una falla apaga la resistencia. Que vuelva a aparecer una lectura de temperatura
no significa que se haya reconocido la falla.

| Mensaje o situación | Qué hacer |
| --- | --- |
| Error de sensor o lectura `ERR` (`ERROR SENSOR`) | No hay lectura válida. La salida queda apagada y el muestreo continúa; al confirmar lecturas estables se recupera solo. Revisar la lectura y la conexión del sensor. |
| `REVISANDO` / `[ESPERE]` | El sensor está confirmando tres lecturas frescas menores de 83 °C. Con ciclo suspendido lo retoma; `/detener` cancela esa reanudación. Sin ciclo, vuelve solo a PARADO sin iniciar. |
| `EXCESO TEMP` | Se alcanzó el límite de protección de 85 °C. Esperar a que la lectura sea válida y menor de 83 °C antes de reconocer. |
| Error de memoria | Resolver el problema de guardado antes de intentar iniciar. No borrar la memoria para ocultar el error. |
| `ERROR SISTEMA` | Consultá el diagnóstico en Telegram. Elegí **RESET > Sí** en el LCD. Si las comprobaciones pasan, queda **PARADO** con los ajustes guardados. |

![Sensor recuperado confirmando lecturas](docs/imagenes/revisando-sensor.svg)

Con una falla de sensor no hace falta tocar RESET: el horno se recupera solo. Para
**EXCESO TEMP** o **ERROR SISTEMA**, cuando la lectura está fresca y por debajo de
83 °C, elegí **RESET** en la principal y confirmá **Sí**. El equipo queda parado;
**no arranca por reconocer el error**. Hace falta un INICIO explícito.
Para ERROR SISTEMA, el RESET comprueba watchdog, encoder, memoria, sensor
estable por debajo de 83 °C y disponibilidad del control frente a OTA. Si se rechaza,
el LCD indica el motivo. Con Telegram configurado, los bloqueos que requieren
intervención generan un aviso y su diagnóstico aparece en `/estado`. Una falla
de sensor recuperada automáticamente figura en el recuento del ciclo. Un bloqueo
guardado por una versión anterior puede carecer de causa original. Las excepciones
remotas son `/reanudar` y `/reset_sensor` para SensorFault recuperado estable; la
sobretemperatura se reconoce desde el LCD.

## Diagrama de funcionamiento completo

El [mapa de flujo](mockup/flujo.html) documenta estados, arranque y memoria,
configuración, programas, recuperación del sensor, Telegram, OTA y bloqueos sin
RESET de usuario. Se puede consultar en el [sitio público de GitHub Pages](https://pablopeu.github.io/deshidratador/)
o iniciarlo en la red local con `make mockup`, enlazado desde el simulador.
Elegí un tema y pulsá un nodo para leer sus condiciones y salidas. Tiene zoom,
descarga SVG y una tabla de recuperación de los ocho estados. Está basado en
el funcionamiento del controlador; es documentación, sin conexión con el ESP32.

## Probar la interfaz y editar las ayudas en el navegador

El mockup permite practicar los menús con una perilla virtual **sin compilar**.
Abrí el [simulador LCD público](https://pablopeu.github.io/deshidratador/simulador/)
o la [galería de temperatura grande](https://pablopeu.github.io/deshidratador/simulador/lectura.html).
El editor de ayudas está dentro del simulador. Los cambios y recetas de prueba
se guardan en tu navegador. El diagrama y las pantallas tienen enlaces entre sí.

También funciona en una computadora de la red local; abrí la URL que muestre quien lo
inició. La dirección del mockup pertenece a esa computadora y es distinta de
`192.168.4.1`, que se usa para configurar el WiFi del equipo.

En la pestaña **Simulador**, girá con los botones, la rueda del mouse o las flechas
del teclado. Presioná el centro de la perilla o Enter. En el teléfono usá los
botones de giro y pulsación. **Pausar timeout** permite recorrer despacio los
menús; desmarcalo para probar los plazos reales de la interfaz.

**Cargar ejemplo A-B-A-C** prepara las letras y P01 en el simulador, previa
confirmación porque reemplaza sus datos. Los controles de banco virtual permiten
mover la temperatura leída, llevarla al objetivo y acelerar el tiempo. La temperatura
no evoluciona sola: la ajustás con esos controles. **Simular reinicio** permite
ver cómo se recupera la ejecución simulada.

### Editor de ayudas

La pestaña **Editor de ayudas** permite preparar los textos de Ayuda Programas y
Ayuda de CFG viendo cómo van a ocupar las veinte columnas del LCD.

![Editor de ayudas con ancho de veinte caracteres y vista previa de cuatro filas](docs/imagenes/editor-ayudas.png)

1. Elegí la ayuda que querés editar.
2. Escribí en el área de veinte caracteres de ancho. Al llegar al borde continúa
   en la fila siguiente; Enter fuerza un salto. Las tildes se adaptan a ASCII.
3. Seleccioná el nombre de una opción y pulsá **Texto invertido**. Dejá su explicación
   en **Texto normal**. Sin selección, los botones eligen el formato para lo que escribas.
4. Mirá el LCD de cuatro filas y desplazalo para revisar el resto. Podés usar
   **Deshacer/Rehacer**, también con Ctrl+Z y Ctrl+Shift+Z.
5. Pulsá **Ver en simulador** para recorrer esa ayuda con el encoder virtual.
6. Usá **Descargar ayudas** para conservar ambas ayudas en un archivo JSON;
   **Importar ayudas** permite llevarlas a otra computadora o navegador.

Los borradores se guardan automáticamente **en ese navegador y esa dirección**.
Otro navegador o una URL distinta tienen su propia memoria. Exportá el JSON
para conservar una copia transportable. La pestaña del editor no tiene timeout.

**Exportar HelpText.h** descarga un archivo para una futura actualización del
firmware. El resaltado invertido se convierte en mayúsculas, que es lo que admite
el LCD actual. Descargar ese archivo no reemplaza por sí solo los textos del
ESP32: todavía hay que integrarlo en el código, compilar y cargar una nueva versión.

El mockup guarda recetas y ayudas en el navegador. **No se comunica con el ESP32**
ni modifica el ciclo real. Las pruebas virtuales no son pruebas físicas del equipo.
Las instrucciones para iniciarlo están al final, en
[Instalación y documentación técnica](#instalación-y-documentación-técnica).

## Preguntas frecuentes

| Duda | Explicación |
| --- | --- |
| ¿Dónde veo la versión instalada? | En CFG, a la derecha de la segunda fila. |
| El contador está en cero, aunque ya inicié. | Todavía puede estar esperando alcanzar la temperatura del primer paso. Las horas cuentan después. |
| El tiempo total no coincide con las 11 h del ejemplo. | Las 11 h son solo mantenimiento; faltan las esperas para subir o bajar la temperatura. |
| Guardé P01: ¿cómo lo uso? | Entrá a PRG > P01 > Elegir P01. El pie muestra P01 PARADO; INICIO comienza el ciclo. PRG pasa a P01 mientras corre. |
| No puedo cambiar temperatura en P01. | Esos campos muestran el paso y son de lectura. Editá su letra para una futura ejecución o volvé a manual con el ciclo inactivo. |
| Volví a un menú y desaparecieron mis cambios. | El borrador venció o saliste sin Guardar. En la principal basta confirmar cada número; en letras, programas y reloj hace falta Guardar. |
| ¿Por qué el calefactor no se enciende inmediatamente? | Puede estar esperando una lectura válida, el bloqueo de encendido de 10 s o que baje la temperatura. Revisá el estado y la temperatura medida. |
| Fin muestra `--:--`. | Hace falta reloj válido y mantenimiento en marcha; en combinado también tiene que ser el último paso. |
| El LCD salió de WiFi, pero Horno-Setup sigue visible. | Es lo previsto: la pantalla vence a los 5 s y la red temporal tiene hasta 5 min. |
| El sensor volvió a medir y aparece REVISANDO. | Está confirmando tres lecturas frescas <83 °C durante 2 s. Con ciclo suspendido lo retoma; sin ciclo vuelve solo a PARADO sin iniciar. |
| ¿Los cambios del editor HTML ya están en el equipo? | Quedan en el navegador. El archivo exportado requiere una actualización posterior del firmware. |

---

## Instalación y documentación técnica

Para compilar, instalar por USB/OTA o consultar pinout, almacenamiento y compatibilidad,
ver la [referencia técnica](docs/REFERENCIA_TECNICA.md) y el
[runbook para carga OTA desde Debian](docs/RUNBOOK_OTA_DEBIAN.md). Para practicar sin equipo,
ejecutá `make mockup` y consultá el [README del simulador](mockup/README.md).

Las fuentes publicadas están en [Releases](https://github.com/pablopeu/deshidratador/releases).
Los resultados de pruebas se mantienen en [PRUEBAS](docs/PRUEBAS.md) y el proceso
de publicación en el [runbook de entrega](docs/RUNBOOK_ENTREGAS.md).
