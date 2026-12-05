# Deshidratador ESP32 — guía de uso

**[Mapa de funcionamiento y simulador LCD](https://pablopeu.github.io/deshidratador/)**

Este controlador permite mantener una temperatura durante un tiempo y encadenar
varios pasos en un mismo ciclo. Se maneja con la perilla giratoria y su botón;
también podés consultar y controlar el ciclo desde Telegram.

**Esta guía describe 1.9.2 en desarrollo, rama `feature/control-ssr`.** `main` conserva el firmware estable 1.7.8. El sitio público documenta esta pre-release 1.9.2 por orden del usuario; no instala firmware. Podés ver la versión instalada entrando
en **CFG**, a la derecha de la segunda fila. Las fuentes están en la
[release de desarrollo v1.9.2](https://github.com/pablopeu/deshidratador/releases/tag/v1.9.2).

Los mockups LCD se generan con Display.cpp de esta versión y sus caracteres CGRAM,
incluidos foco y cursor. Son ejemplos con datos ilustrativos, no fotografías ni
mediciones del horno. Para regenerarlos: `python3 scripts/render-readme.py`.

![Pantalla principal en modo manual](docs/imagenes/principal.svg)

## Encontrá lo que necesitás

- [Primer uso: perilla y pantalla](#primer-uso-perilla-y-pantalla)
- [Hacer un ciclo manual](#hacer-un-ciclo-manual)
- [Crear subprogramas y combinarlos](#crear-subprogramas-y-combinarlos)
- [Seguir, detener y cambiar un programa](#seguir-detener-y-cambiar-un-programa)
- [Configurar reloj, WiFi y tiempo mostrado](#configurar-reloj-wifi-y-tiempo-mostrado)
- [Usar Telegram](#usar-telegram)
- [Qué pasa al cortar la alimentación o ante una falla](#qué-pasa-al-cortar-la-alimentación-o-ante-una-falla)
- [Probar la interfaz y editar las ayudas en el navegador](#probar-la-interfaz-y-editar-las-ayudas-en-el-navegador)
- [Preguntas frecuentes](#preguntas-frecuentes)
- [Notas técnicas: instalación, firmware, memoria y pruebas](#notas-técnicas)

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
conservan sus plazos; esta vista no los tapa mientras están abiertos. Al parar,
finalizar o detectar una falla aparece automáticamente la principal normal.

Los [mockups navegables](mockup/lectura.html) muestran manual, precalentamiento,
programa y espera de bajada con los mismos segmentos usados por el firmware.
En la red local del banco: [ver ejemplos y probar la transición](http://192.168.68.117:8136/lectura.html).

### Cuánto tiempo queda abierto cada menú

El regreso automático por inactividad sirve para volver a ver el ciclo. Cada
giro o pulsación renueva el tiempo disponible.

| Pantalla | Sin tocar la perilla durante… | Qué sucede |
| --- | --- | --- |
| PRG/Pxx y sus listas, editores, ayudas y ejecución | **20 segundos** | Vuelve a la principal; descarta lo que todavía no guardaste. |
| CFG y sus pantallas, incluida su ayuda | **5 segundos** | Vuelve a la principal; descarta borradores. |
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
Al completar el tiempo aparece el estado finalizado y se apaga la salida.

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

### Enfriamiento al finalizar

Al terminar un ciclo manual o el último paso de un programa aparece **ENFRIANDO**.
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

No hay un ganador comprobado para este horno: todavía falta la integración y
validación térmica. Mi criterio de prueba es **histéresis como referencia, luego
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

1. Entrá a **CFG > PID-Autotune > Modo** y elegí **Histeresis**.
2. Seleccioná **Guardar control**. Se confirma y verifica la escritura; guardar no inicia.
3. Volvé a la principal, elegí objetivo y duración y usá **INICIO** cuando corresponda.

No necesita autotune. Si antes había una calibración guardada, pasar a histéresis
la conserva y permite volver a PI/PID sin repetir el ensayo. Sin una calibración
válida guardada, el equipo usa histéresis por defecto; no inventa ganancias.

#### Qué significa PI* o PID*

**El asterisco marca un modo elegido que todavía no coincide con el confirmado.**
`PI*` es un borrador; no modifica la regulación hasta pulsar **Guardar control**.
Volver o el timeout de cinco segundos descartan la elección sin guardar. La
selección del menú se llama **PI calibrado** o **PID calibrado**; no existe un
modo diferente llamado PI*.

![PI elegido pero todavía sin guardar](docs/imagenes/control-borrador.svg)

#### Preparar una sintonía real

El autotune necesita observar cómo calienta y enfría el horno real. En el banco
actual, sin horno, no sirve para obtener parámetros: puede terminar **SIN RESPUESTA**.
Los resultados de las plantas artificiales de las pruebas nunca se cargan como
calibración del equipo.

Cuando esté integrado, usá una disposición representativa de bandejas, ventilación,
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
5. Para la primera prueba, elegí **Modo > PI calibrado**; al abrir el menú después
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
media debe ser al menos 1 °C y el período estar entre 20 y 1.800 segundos.
Estos son criterios del algoritmo, no ajustes accesibles desde el encoder.

| Mensaje o situación | Qué significa y qué hacer |
| --- | --- |
| **SIN RESPUESTA** | No observó una subida de al menos 1 °C en tres minutos desde el inicio. Revisá la respuesta térmica y las conexiones antes de repetir; no se corrige eligiendo PID. |
| **TIEMPO AGOTADO** | Llegó a 45 minutos totales o a 15 minutos sin cambiar de tramo de calentamiento/enfriamiento. Puede que el sistema no cruce la banda con suficiente rapidez. |
| **SIN ESTABILIDAD** | Las oscilaciones no cumplen los criterios de amplitud/período. Revisá cambios de carga, corrientes de aire y posición/ruido del sensor. |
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
termine, entrá en **Modo > PID calibrado** y pulsá **Guardar control**. Después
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
cancelan la confirmación. Parar cancela **todo el ciclo**; un nuevo INICIO
empieza desde el primer paso, no desde donde lo detuviste.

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

Si había un ciclo activo y una lectura correcta menor de 83 °C de hasta 5 segundos
de antigüedad, se abre una ventana de **5 segundos desde el primer fallo**.
El LCD muestra **REVISANDO** y **ESPERE**, con la salida OFF. Si dentro de ese plazo
se obtienen **tres conversiones válidas y frescas, menores de 83 °C**, separadas
al menos 800 ms y durante al menos dos segundos, el ciclo **se retoma solo**.
Conserva fase, contador, paso y ajustes congelados. El tiempo en falla no se suma.
Se genera un aviso de recuperación automática, sin garantizar entrega.

Si vence la ventana, no había una lectura correcta reciente o la falla estaba
ya guardada al reiniciar, queda esperando al operador. Sigue monitoreando al
sensor; al confirmar su recuperación envía un aviso una vez por enclavamiento/
arranque, sin iniciar el ciclo. En el LCD queda RESET SENSOR al volver la lectura.
Una nueva lectura inválida reinicia la confirmación, pero no extiende los 5 segundos.

Desde Telegram:

- **`/reanudar`** (alias `/reiniciar`) retoma el ciclo identificado. **Si llevaba
  7 de 8 horas, queda una hora**. En programas sigue el mismo paso con la copia
  congelada, aunque se haya editado la biblioteca. No suma falla, apagado ni arranque.
- **`/reset_sensor`** reconoce exclusivamente la falla de sensor recuperado
  estable y deja **PARADO**, sin iniciar. Descarta la posibilidad de reanudar ese
  ciclo; el contador no se borra hasta pedir un nuevo inicio.
- **`/iniciar`**, después del RESET, comienza un ciclo **nuevo desde cero** y desde
  el primer paso. Para conservar el trabajo cumplido, usar `/reanudar`.
- **`/detener`** cancela también una reanudación pendiente, automática o manual;
  si había falla, sigue apagado hasta reconocerla.

Para el mensaje **Sin ciclo a retomar**, enviar `/reset_sensor` y, cuando confirme
PARADO, `/iniciar` para empezar de nuevo. `00:00` no prueba que hubiera un ciclo
activo. Una falla guardada con firmware <=1.7.5 no contiene la fase interrumpida:
no se puede deducir ni recuperar un contador ya borrado. Los ciclos activos
anteriores se migran conservando sus datos. El RESET local sigue dejando parado.

Las dos vías de reanudación y el RESET remoto verifican sensor estable, NVS/watchdog
y reserva OTA, y guardan/releen el resultado antes de permitir calor. Se conserva
el bloqueo OFF→ON de 10 s: retomar el contador no significa encendido inmediato.
**85 °C enclava sobretemperatura inmediata**, incluso durante la observación.
Sobretemperatura sigue requiriendo RESET local; memoria/sistema no se reconocen
con estas órdenes. Una falla guardada no vuelve a abrir la ventana automática al
reiniciar el ESP32: necesita orden explícita.

La ayuda del bot está en **Ayuda**, `/ayuda` o `/help`, incluso durante un borrador.

## Usar Telegram

El bot del proyecto es **[@deshidratabot](https://t.me/deshidratabot)**.
Una vez configurado en el equipo, abrí su chat privado y enviá `/start`:
vas a recibir el estado y el teclado de control. Solo acepta al usuario
privado autorizado en la configuración.

| Mensaje o botón | Qué hace |
| --- | --- |
| `/start` | Muestra el estado y el teclado. No inicia el ciclo. |
| `/estado` o **Estado** | Consulta temperatura, fase, tiempo y, si corresponde, programa y paso. |
| `/iniciar` o **Iniciar** | Arranca el modo que dejaste seleccionado desde el control o Telegram: manual o P01–P10. |
| `/detener` o **Detener** | Cancela todo el ciclo, incluida una reanudación pendiente por sensor. |
| `/reanudar` o `/reiniciar` | Tras SensorFault recuperado estable, retoma fase, contador y paso guardados. |
| `/reset_sensor` | Reconoce solo el sensor recuperado estable, descarta reanudar y deja PARADO; después `/iniciar` empieza de cero. |
| `/temp 60` | Cambia el objetivo manual a 60 °C; admite 20–80. |
| `/time 8` | Cambia la duración manual a 8 horas; admite 1–99. |
| **Temp +1 / Temp -1** | Sube o baja un grado en manual. |
| **Horas +1 / Horas -1** | Sube o baja una hora en manual. |
| **Subprogramas** / **Programas** | Abren el asistente para consultar y configurar recetas. |
| **Ayuda**, `/ayuda` o `/help` | Muestra comandos y cómo salir de RESET SENSOR, sin cerrar el borrador. |

En modo programado, /temp y /time se rechazan para conservar los pasos
elegidos. Las letras, secuencias y selección se pueden preparar con la perilla
o con el asistente de Telegram. El reconocimiento general de fallas, el portal, el reloj y la
vista de tiempo siguen siendo locales. `/reanudar` (alias `/reiniciar`) y `/reset_sensor` son las excepciones
para la falla de sensor recuperado estable.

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
programa use. No se puede borrar el programa seleccionado.

El borrador del asistente vence tras **5 minutos**. **Cancelar**, `/cancelar` o
`/start` salen de la edición sin guardar. Si el encoder u otra edición cambian
la biblioteca mientras tanto, el bot pide consultar y revisar de nuevo para no
pisar esos cambios. Los ciclos activos conservan su copia de pasos aunque edites
las recetas: seleccioná nuevamente el programa antes del próximo inicio.

**Estado y Detener** siguen disponibles durante el asistente. El texto suelto
**Iniciar** dentro de un borrador no arranca; para iniciar desde ahí usá la orden
explícita **/iniciar**. Si querés un nombre que coincida con un botón reservado,
como Estado, podés usar `/nombre P01 ESTADO`.

El bot responde si la orden fue aceptada o rechazada y muestra el estado.
Puede enviar avisos de cambios de fase y finalización, pero una falla de red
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
Un ciclo finalizado no vuelve a empezar solo.

### Entender los mensajes de error

Una falla deja la salida apagada. Que vuelva a aparecer una lectura de temperatura
no significa que se haya reconocido la falla.

| Mensaje o situación | Qué hacer |
| --- | --- |
| Error de sensor o lectura `ERR` | Revisar la lectura y la conexión del sensor. La falla queda retenida. |
| `RESET SENSOR`, con lectura normal | El sensor volvió a responder. Durante los primeros 5 s puede retomar automáticamente; después, /reanudar retoma el ciclo guardado. /reset_sensor reconoce y deja parado. |
| `EXCESO TEMP` | Se alcanzó el límite de protección de 85 °C. Esperar a que la lectura sea válida y menor de 83 °C antes de reconocer. |
| Error de memoria | Resolver el problema de guardado antes de intentar iniciar. No borrar la memoria para ocultar el error. |
| Error de sistema tras un reinicio anormal | Revisar la causa del reinicio; un ciclo activo no se retoma automáticamente tras watchdog, panic o una causa desconocida. |

![Sensor recuperado con RESET pendiente](docs/imagenes/reset-sensor.svg)

Cuando corresponde reconocer la falla y el sensor está fresco y por debajo de
83 °C, elegí **RESET** en la principal y confirmá **Sí**. El equipo queda parado;
**no arranca por reconocer el error**. Hace falta un INICIO explícito.
Si el RESET se rechaza o persiste un error de memoria/sistema, necesitás revisar
el diagnóstico técnico. Las excepciones remotas son `/reanudar` y `/reset_sensor` para SensorFault
recuperado estable; la sobretemperatura sigue siendo exclusivamente local.

## Diagrama de funcionamiento completo

El [mapa de flujo](mockup/flujo.html) documenta estados, arranque y memoria,
configuración, programas, recuperación del sensor, Telegram, OTA y bloqueos sin
RESET de usuario. Se puede consultar en el [sitio público de GitHub Pages](https://pablopeu.github.io/deshidratador/)
o en la [red local](http://192.168.68.117:8136/flujo.html), enlazado desde el simulador.
Elegí un tema y pulsá un nodo para leer sus condiciones y salidas. Tiene zoom,
descarga SVG y una tabla de recuperación de los ocho estados. Está basado en
v1.9.2 en esta rama; es documentación, sin conexión con el ESP32. La página pública
se publica desde esta rama como versión en desarrollo, sin fusionar firmware con main.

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
[Herramienta de práctica local](#herramienta-de-práctica-local).

## Preguntas frecuentes

| Duda | Explicación |
| --- | --- |
| No veo PRG o Biblioteca. | Revisá la versión en CFG. Esta guía describe 1.9.2; el firmware anterior tiene otros menús. |
| El contador está en cero, aunque ya inicié. | Todavía puede estar esperando alcanzar la temperatura del primer paso. Las horas cuentan después. |
| El tiempo total no coincide con las 11 h del ejemplo. | Las 11 h son solo mantenimiento; faltan las esperas para subir o bajar la temperatura. |
| Guardé P01: ¿cómo lo uso? | Entrá a PRG > P01 > Elegir P01. El pie muestra P01 PARADO; INICIO comienza el ciclo. PRG pasa a P01 mientras corre. |
| No puedo cambiar temperatura en P01. | Esos campos muestran el paso y son de lectura. Editá su letra para una futura ejecución o volvé a manual con el ciclo inactivo. |
| Volví a un menú y desaparecieron mis cambios. | El borrador venció o saliste sin Guardar. En la principal basta confirmar cada número; en letras, programas y reloj hace falta Guardar. |
| ¿Por qué el calefactor no se enciende inmediatamente? | Puede estar esperando una lectura válida, el bloqueo de encendido de 10 s o que baje la temperatura. Revisá el estado y la temperatura medida. |
| Fin muestra `--:--`. | Hace falta reloj válido y mantenimiento en marcha; en combinado también tiene que ser el último paso. |
| El LCD salió de WiFi, pero Horno-Setup sigue visible. | Es lo previsto: la pantalla vence a los 5 s y la red temporal tiene hasta 5 min. |
| El sensor volvió a medir y sigue RESET SENSOR. | Tras vencer la ventana automática, /reanudar conserva el ciclo; /reset_sensor deja parado para iniciar uno nuevo. |
| ¿Los cambios del editor HTML ya están en el equipo? | Quedan en el navegador. El archivo exportado requiere una actualización posterior del firmware. |

---

## Notas técnicas

A partir de acá se conserva la referencia de instalación, compilación, carga,
persistencia e historial. La versión 1.7.8 incluye Telegram y nombres en
`main`, tras integrar la etapa que se desarrollo desde 1.6.1. Las fuentes de cada
entrega quedan fijadas en su tag; la integracion conserva el firmware de v1.7.8.

### Herramienta de práctica local

En una copia de `feature/control-ssr` o del tag `v1.9.2`, con Python 3 disponible:

```sh
make mockup
```

El script muestra la URL LAN para abrirla desde un navegador de la misma red.
El editor también se abre agregando `/#ayudas` a esa URL. Solo se sirve la carpeta
`mockup/`, no la raíz del proyecto. Detalle y pruebas en
[README del mockup](https://github.com/pablopeu/deshidratador/blob/main/mockup/README.md).
Las capturas del editor se hicieron con un perfil de navegador aislado y los
textos predeterminados. Los SVG de este README reproducen filas obtenidas del
renderizador C++ `Display.cpp` con el LCD de prueba; sus datos son ejemplos.

### Alcance y referencia del proyecto

Controlador personal de horno: LCD 20x4, encoder, DS18B20, DS3231, SSR para
la resistencia y relé independiente para el ventilador. Un solo firmware, temperatura 20-80 °C y duracion 1-99 h por paso.
Incluye diez subprogramas A-J y diez programas P01-P10 de hasta veinte pasos.
Proyecto personal actualmente en banco, sin horno conectado hasta que el usuario
valide el firmware. Conserva el control local, Telegram y ArduinoOTA. Reglas de mantenimiento y pinout en
[AGENTS.md](https://github.com/pablopeu/deshidratador/blob/main/AGENTS.md); resultados y banco pendiente en [PRUEBAS](https://github.com/pablopeu/deshidratador/blob/main/docs/PRUEBAS.md).

Version 1.9.0 incorpora PI/PID calibrado, autotune local y guardado transaccional.
Conserva las salidas y cooldown de 1.8.0, la histéresis como modo sin calibración
y la recuperación de sensor de 1.7.8. La ayuda explica observación, RESET y ciclo nuevo. Se mantienen temperatura grande, principal de dos columnas y selector PRG. En `main` se conserva: [asistente Telegram, nombres y migración](docs/TELEGRAM_PROGRAMAS.md).
Los programas combinados se incorporaron en 1.6.0: [diseño de subprogramas y ciclos](https://github.com/pablopeu/deshidratador/blob/main/docs/PLAN_PROGRAMAS.md)
y [mockup de LCD/encoder para navegador](https://github.com/pablopeu/deshidratador/blob/main/mockup/README.md). `make mockup` muestra
su URL en la red local, sin compilar ni comunicarse con el ESP32.

### Salidas de esta rama

| Función | GPIO | Señal activa |
| --- | --- | --- |
| Relé existente del ventilador | **23** | HIGH |
| Nuevo SSR Hirelay HSR-1DA4810 de la resistencia | **4** | HIGH |

GPIO 4 está del mismo lado de conexiones que el sensor y encoder en el NodeMCU
WROOM-32 de 38 pines. Las demás conexiones se conservan. Ventilador ON antes de
permitir calor; resistencia OFF antes de apagar ventilador. Son órdenes GPIO,
no mediciones de giro, corriente o contactos.

El [plan y contrato de control](docs/PLAN_CONTROL_SSR.md) documenta las etapas.
1.9.0 agrega PI/PID y autotune y ya fue cargado por USB en el banco autorizado.
Arrancó en histéresis, sin calibración, conservando 28 °C/10 h y precalentamiento.
1.9.1 reorganiza únicamente CFG y ya fue cargado por USB autorizado; arranque
comprobado en banco, conservando fase y ajustes.
1.9.2 renombra/reordena PID-Autotune, actualiza todas las ilustraciones y esta guía
y ya está cargado por USB autorizado: mismo precalentamiento, 28 °C/10 h y contador
guardado. Sensor/RTC/NVS/watchdog correctos, sin autotune iniciado.
La integración térmica sigue pendiente; las ganancias de simulación no se instalan.

### Preparar Debian

Herramientas: git, curl, ca-certificates, g++, make, python3, unzip y avahi-utils.
Si faltan: `sudo apt install git curl ca-certificates unzip build-essential make python3 python3-venv python3-serial avahi-utils`.
No ejecutar Arduino CLI como root. CLI en `~/.local/bin` (agregar esa ruta al PATH para
uso interactivo si falta); los scripts ya la incluyen.

```sh
make setup
# Solo en una copia nueva: copiar y completar las claves AP/OTA vigentes, sin publicarlas.
cp -n Horno/Secrets.example.h Horno/Secrets.h
chmod 600 Horno/Secrets.h
make test
make build
make ports
```

En esta maquina Secrets.h ya esta preparado con las claves originales; no reemplazarlo.
No hay que volver a ingresar token/chat de Telegram: siguen en NVS. En otra placa, el
portal WiFi > Config. permite configurarlos; campos vacios conservan los valores.
El segundo campo identifica a TU usuario de Telegram, no al bot.

Dependencias exactas en [toolchain.lock](toolchain.lock): CLI 1.5.1, ESP32 3.3.12,
ESP Rotary 2.2.1, Button2 2.7.0, OneWire 2.3.8, DallasTemperature 4.0.6,
RTClib 2.1.4, Adafruit BusIO 1.17.4, WiFiManager 2.0.17,
AsyncTelegram2 2.3.4, ArduinoJson 7.4.3 y LiquidCrystal_I2C 2.0.0 de markub3327
(commit fijado). BusIO y ArduinoJson cubren las dependencias transitivas del proyecto.
`make setup` instala versiones fijadas y es idempotente; no toca configuracion ajena,
no carga firmware. El CLI existente debe coincidir con el lock; si falta, descarga la
release oficial verificando checksum. Bibliotecas del proyecto en `.arduino/sketchbook`.

FQBN: `esp32:esp32:esp32:PartitionScheme=min_spiffs`. En el core elegido se llama
Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS), con dos slots de 1.966.080 bytes.
La descripcion vieja de 190 KB no coincide con esta tabla. No usar Huge APP.
Flash de 4 MB confirmada por USB y tabla fisica verificada el 2026-11-28. OTA no
cambia la tabla de particiones fisica. La version 1.5.0 fue cargada por USB y su
arranque PARADO comprobado por serie; ver resultados en PRUEBAS.md.

### Primera carga y uso

Para una carga USB autorizada, elegir el puerto real mostrado por
`make ports` (preferir `/dev/serial/by-id/`). Si hay varios, indicarlo explicitamente.
Los puentes USB genericos requieren PORT incluso cuando hay uno solo.
En este banco sin horno se conserva el ciclo activo si asi se autoriza la carga;
no ejecutar PARAR como preparacion ni borrar NVS. La carga de 1.9.0 y su arranque
se registran en [PRUEBAS](docs/PRUEBAS.md); futuras cargas requieren orden explícita.

```sh
make usb PORT=/dev/ttyUSB0
make monitor PORT=/dev/ttyUSB0
```

Cerrar monitor antes de USB. Si ya se agrego el grupo desde otra ventana y esta
sesion sigue sin acceso, usar `sg dialout -c 'make usb PORT=/dev/ttyUSB0'` o iniciar
una sesion nueva. Si falta acceso, revisar `stat /dev/ttyUSB0` e `id`;
solo si el grupo del puerto es dialout: `sudo usermod -aG dialout "$USER"` y nueva sesion.
No usar chmod 777. En SSH, el USB debe estar conectado al Debian.

OTA en la misma LAN, horno inactivo y portal cerrado:

```sh
make ota HOST=horno-esp32.local
# Sin mDNS: make ota HOST=IP_REAL
# Varias interfaces: OTA_LOCAL_IP=IP_LAN_DEBIAN make ota HOST=IP_REAL
# Puerto TCP de retorno opcional: OTA_LOCAL_PORT=puerto
```

Pide clave oculta; tambien acepta OTA_PASSWORD desde el entorno. No poner claves
literales en comandos guardados ni activar trazas Bash. El script resuelve IPv4 y usa
el espota.py del core fijado; Linux debe aceptar la conexion TCP de retorno, ademas del
UDP 3232 al ESP32. Revisar rutas, firewall y aislamiento de clientes. No se intenta
USB como alternativa ni se detiene un ciclo para actualizar. El firmware bloquea OTA
durante precalentamiento/marcha/cooldown y bloquea inicio mientras actualiza.

`build/Horno.ino.bin` es la aplicacion para OTA; no enviar merged.bin.
`make build` muestra flash/RAM y comprueba la tabla de particiones compilada.
Los artefactos contienen claves y quedan excluidos de Git. `make clean` elimina solo
`build/` y `build-baseline/`, sin tocar flash, NVS, secretos ni toolchain.
El monitor serie funciona por USB a 115200; OTA no proporciona monitor remoto.

LCD: girar navega, pulsar edita/confirma; parada local con confirmacion. RESET local
solo con sensor fresco y <83 °C, queda parado. La tercera fila muestra
`[INICIO][CFG][PRG]` e indicador WiFi; durante un ciclo combinado, PRG cambia a Pxx.
Los ajustes manuales de temperatura/horas siguen en la principal (borrador 30 s).

PRG lista programas guardados; Biblioteca abre Subprogramas, Programas, Ayuda Programas
y Volver. Crear una letra A-J,
editar temperatura/horas y Guardar. Despues crear P01-P10, Agregar paso y elegir
letras (ejemplo A-B-A-C). Guardar; PRG > Pxx > Elegir Pxx lo prepara e INICIO arranca.
Guardar nunca arranca. Las cuatro filas de ayuda se desplazan con el encoder;
pulsar vuelve. Todo el arbol PRG tiene timeout de **20 s** sin interaccion.

Cada paso espera alcanzar su temperatura antes de contar. Si debe bajar, la
resistencia permanece OFF y el ventilador ON hasta cruzar el objetivo. A=2h/80°C, B=3h/50°C y C=4h/60°C hacen A-B-A-C de 11h de mantenimiento,
mas esperas termicas. Al iniciar se copia la secuencia completa; editar la
biblioteca no cambia ese ciclo. PARAR cancela todo y otro INICIO vuelve a A.
En combinado los campos son de lectura; Volver a manual aparece en PRG y dentro de
Biblioteca > Programas cuando esta inactivo, recuperando los ajustes manuales anteriores.
Una edicion de biblioteca exige volver a seleccionar antes del proximo inicio.

CFG muestra Reloj RTC, WiFi, PID-Autotune y Tiempo a la izquierda, sin corchetes; a la
derecha, versión en fila 2, Ayuda en fila 3 y Volver en fila 4. CFG y sus subpantallas
conservan timeout de **5 s**. Cada retorno conserva el foco de origen en la
principal; los timeouts descartan borradores sin guardar ni ejecutar acciones.
El AP conserva sus 5 minutos independientes. En el LCD las opciones de ayuda
se destacan en mayusculas: el driver actual no ofrece el video invertido del mockup.

CONFIG > Tiempo elige Transcurrido (`Pas:HH:MM`, valor original), Cuenta regresiva
(`Res:HH:MM`, redondeada hacia arriba al minuto) u Hora de finalizacion (`Fin:H:MM`). El selector
abre en el modo actual y el cursor subrayado marca la opcion, sin recortar el texto; pulsar una opcion aplica y guarda la preferencia en
`horno/time-view`. Volver/timeout no guardan. No cambia fase, ajustes ni contador.
La hora de fin usa RTC local mas el tiempo restante, solo EN MARCHA con RTC valido.
En combinado Pas/Res son del paso actual y Fin global se muestra solo al contar
el ultimo paso; no se conoce la duracion de las esperas termicas anteriores.
Durante precalentamiento, parado, finalizado o falla muestra `--:--`; no se inventa
cuanto tardara en precalentar. `F+1:` indica el dia siguiente, `F+2:` dos dias despues,
etc. El resto se sigue calculando desde millis(), nunca desde la hora de fin.


CONFIG > WiFi > Config. abre manualmente Horno-Setup durante hasta 5 min en
192.168.4.1; al cerrar vuelve a STA. El icono WiFi personalizado, alineado en la ultima columna, indica conexion STA
con IP; `-` desconectado y `A` portal activo. El retorno de la pantalla a los 5 s
no cierra el portal AP; conserva su timeout independiente de 5 min.

CONFIG > Reloj RTC permite ajustar fecha, hora y minutos con el encoder. Pulsar para
editar un campo, girar y pulsar para confirmarlo; Guardar escribe y verifica el RTC.
Volver o timeout cancelan sin tocarlo. El reloj aparece abajo a la derecha en la
principal: `9:05`, `18:05`, `0:05`, sin cero inicial en la hora; `--:--` si es invalido.
La interfaz usa hora local de Buenos Aires (UTC-3); DS3231 conserva UTC. Tras guardar,
modo manual persistente en `horno/rtc-manual` evita que NTP deshaga el ajuste. NTP
sigue corrigiendo el reloj del sistema para TLS/Telegram. Ajustar el RTC no cambia
fase, duracion ni contador del ciclo, que usa millis().

Telegram conserva @deshidratabot y /start, /estado, /iniciar, /detener, /reanudar, /reiniciar, /reset_sensor, /temp N,
/time N y teclado. Solo usuario/remitente privado autorizado y mensajes recientes.
Requiere hora RTC/NTP valida y TLS. La perdida de WiFi no detiene el control.
/iniciar ejecuta el modo seleccionado; /detener cancela todo. /estado informa
programa, paso y mantenimiento pendiente. /temp y /time se rechazan en modo
programado; la biblioteca se crea/edita con encoder o Telegram autorizado.

### Persistencia y recuperacion

Registro canonico `horno/run-v2`: 320 bytes little endian y checksum FNV-1a,
incluye el Record v1 intacto (28 bytes), modo, ajustes manuales, pasos congelados,
indice y contador. Desde 1.7.6 el contenedor tiene formato **3** y usa la palabra
antes reservada para la fase suspendida (0: ninguna, 1: precalentamiento, 2: marcha).
Se conserva la clave y el tamaño; Record, enum de fases y magic no cambian.
El formato 2 se migra con escritura/relectura verificada, sin rescate de legados
si la clave existente está corrupta. Una falla antigua no obtiene una fase inventada.
**Firmware <=1.7.5 rechaza el formato 3**: no degradar sin preparar datos compatibles.
Biblioteca `horno-prog/library-v2`: 1020 bytes, con ocho bytes de nombre por
programa, una escritura completa y verificada por Guardar/Borrar, sin reescribirla
en checkpoints. Si falta v2 se migra library-v1 (940 bytes), se conservan letras,
secuencias y revision y se escriben nombres vacios con relectura verificada.
Una v2 existente corrupta bloquea sin fallback; v1 no se borra. Firmware <=1.6.1
desconoce la biblioteca nueva: no degradar sin preparar datos compatibles.

Prioridad `run-v2` > `cycle` > `record-debug` > `record` > defaults. Si falta v2,
se aplica la migracion anterior y se promueve a un ciclo manual v2 verificado,
conservando fase, ajustes, contador y fallas. Activos del `record` historico
siguen importandose parados; no se borran claves. Un canonico corrupto bloquea
sin rescatar datos obsoletos. Biblioteca ausente significa letras/programas vacios.
WiFi, `horno-net/token`, `chat`, `time-view` y `rtc-manual` conservan sus formatos.

Una transicion escribe juntos el siguiente paso, ajustes y contador cero antes
de permitir calor. Los checkpoints siguen cada 30 s. Un corte puede repetir
trabajo no confirmado, nunca se promete ejecucion exactamente una vez.
**No degradar a <=1.5.5 sin preparacion explicita**: ese firmware no conoce v2 y
podria recuperar un cycle antiguo. Cambiar de rama Git no convierte la NVS.

Tras POWERON/BROWNOUT/reset externo o reinicio software (incluido firmware nuevo),
un ciclo activo conserva temperatura, horas, fase y contador guardados. El restante
se calcula desde la duracion y ese contador. Espera sensor valido y protecciones antes
de retomar; nunca suma apagon, transferencia ni arranque. Un corte/reset abrupto puede
perder hasta los 30 s del checkpoint no escrito. Watchdog/panic o causa desconocida
bloquean el ciclo activo; no confundir un reset USB con corte de alimentacion. Un ciclo finalizado
necesita nuevo inicio explicito. ERROR SENSOR apaga y se guarda inmediatamente:
con ciclo activo y lectura correcta reciente, tiene una ventana de 5 s para retomar
tras tres lecturas frescas <83 C durante 2 s. Vencida la ventana o tras reboot con
falla guardada, espera orden: /reanudar conserva tiempo/paso; /reset_sensor deja
Idle sin iniciar, como RESET local. ERROR MEMORIA/SISTEMA requiere diagnostico: guardar logs privados,
revisar NVS/watchdog y resolver la causa; no borrar flash ni credenciales como primer
recurso. Solo SensorFault recuperado estable admite reanudacion o reconocimiento remoto; no hay reset remoto general
ni reformateo automatico.

### Compilar esta release en otra computadora

Usar el tag completo, no copiar solamente Horno.ino: necesita todos los headers,
Display.cpp e Input/OvenNetwork del mismo tag. main conserva Telegram, nombres y
recuperación de sensor de 1.7.8; PI/PID y autotune están en esta rama y tag 1.9.0.

```sh
git clone https://github.com/pablopeu/deshidratador.git
cd deshidratador
git switch --detach v1.9.2
make setup
# Traer por un canal privado el Horno/Secrets.h vigente; no publicarlo.
chmod 600 Horno/Secrets.h
make test
make build
```

Secrets.h no esta en GitHub ni en los archivos de fuentes de la release. Si se
parte de Secrets.example.h, completar las claves AP/OTA vigentes; vacias no
compilan. Token/chat y credenciales WiFi permanecen en la NVS del ESP32, no se
solicitan otra vez. El ESP32 volvió a conectarse a Debian y recibió 1.8.0 y luego
1.9.0 por USB autorizado. Se comprobó el arranque de 1.9.0 en banco, en histéresis
y sin iniciar autotune. La corrección de CFG 1.9.1 también se cargó y verificó
posteriormente por orden del usuario. La 1.9.2 también está instalada y verificada
en banco, con la nueva organización de CFG. Las futuras cargas requieren orden explícita
y puerto correcto.

### Historial y publicacion

Para futuras entregas seguir el [runbook de sincronización](docs/RUNBOOK_ENTREGAS.md):
ayudas, README y mapa antes del tag; publicación y verificación de GitHub Pages
después de la release. La ayuda instalada en el equipo requiere cargar ese firmware.


[Notas historicas](https://github.com/pablopeu/deshidratador/blob/v1.7.8/docs/HISTORIA.md) archivadas, saneadas y potencialmente obsoletas.
Tag v1.4.8 preserva la logica original; se extrajeron claves antes del primer commit y
se elimino su impresion serie. ZIP original verificado y prompt quedan solo locales.
Tag v1.5.0 identifica la primera migracion. La revision 1.5.1 permite recuperar
tras reinicio software y excluye todo el tiempo de arranque del contador. No cambia
layout, claves ni limites NVS; un registro valido a 33 C conserva ese valor.
La version 1.5.1 fue cargada por USB por orden del usuario, con ciclo activo en
banco: se compararon antes/despues 33 C, 8 h, Preheat y contador cero, todos identicos.
El restante recuperado fue 8 h; no se sumaron transferencia ni arranque. La carga
1.5.2 tambien recupero Running con contador distinto de cero (18 min 30 s), 29 C y
8 h; ver resultados y limites de las pruebas fisicas en PRUEBAS.md.

Cada nueva entrega del INO lleva nueva version, tag y release GitHub con fuentes,
tras tests/build. No se adjuntan binarios ni ZIP locales.

Antes de publicar: `make secrets` (requiere gitleaks oficial). Revisa archivos/indice,
todos los blobs alcanzables y valores de claves locales, ademas del escaner general.
No publicar ZIP, binarios, Secrets.h, prompt privado, logs ni volcados NVS.
No se cargara firmware por el mero hecho de compilar o publicar en GitHub.

La carga USB y el arranque estan comprobados; siguen pendientes los ensayos termicos
y la medicion OFF fisica del rele. Ver el checklist antes de conectar potencia. El montaje necesita fusible, termostato independiente, tierra,
gabinete y contactos NO adecuados. Este hardware no confirma rele soldado, ventilador
averiado ni sensor congelado con lectura plausible.
