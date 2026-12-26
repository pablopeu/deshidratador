# Configurar recetas por Telegram

## Recorrido con botones

El teclado habitual del bot agrega **Subprogramas** y **Programas**. Se conserva
Estado, Iniciar/Detener/Resumir, Temp +/-1 y +/-5, Horas +/-1 y Ayuda. El asistente usa mensajes
de texto y teclados de respuesta; no requiere botones inline ni otra API.

Para guardar una letra:

1. Subprogramas: muestra A-J y sus valores actuales.
2. Elegir letra, ingresar temperatura entera (20-80 C) y horas enteras (1-99).
3. Revisar el resumen y pulsar Guardar. Cancelar descarta el borrador.

Para un programa:

1. Programas: muestra P01-P10, sus nombres y cantidad de pasos.
2. Elegir programa y Editar pasos. Las letras agregan al final; Quitar ultimo
   elimina el ultimo paso del borrador. Una secuencia escrita, por ejemplo
   A-B-A-C, reemplaza el borrador completo y conserva el nombre.
3. Revisar muestra cada letra con temperatura/horas y el total de mantenimiento;
   Guardar confirma. Debe haber entre uno y veinte pasos con letras existentes.
4. Nombre permite escribir un nombre y revisar su adaptacion antes de Guardar.
5. Seleccionar prepara ese programa, solo con ciclo inactivo y sin fallas.
   Nunca inicia: /iniciar es una orden separada.
6. Borrar pide confirmacion; no se permite borrar el programa seleccionado ni
   letras usadas por otro programa. El atajo /borrar A permite borrar una letra.

Las ediciones vencen tras **5 minutos** sin mensajes del asistente. Cancelar o
/cancelar descartan. /start sale al teclado principal. Estado y Detener permanecen
accesibles; Detener siempre conserva prioridad, incluso si el borrador vencio.
Durante un borrador el texto suelto Iniciar o Resumir no actua: puede ser un nombre.
Para iniciar o retomar desde el asistente se requieren los comandos explicitos
/iniciar y /resumir.
Los nombres iguales a botones reservados, como Estado o Detener, se pueden
asignar mediante /nombre P01 ESTADO o /nombre P01 DETENER.

Cada mensaje del asistente indica que respuestas acepta en esa etapa. Un rechazo
repite lo recibido y las opciones; en la confirmacion solo espera Guardar o
Cancelar. Pulsar Revisar dos veces muestra la misma confirmacion. Si un atajo
reemplaza un borrador con cambios, la respuesta avisa que se descarta. Al guardar
se informa que se guardo y vuelve el teclado principal. Un programa sin pasos no se
puede seleccionar; el bot indica como editarlo.

## Atajos

| Mensaje | Resultado |
| --- | --- |
| `/sub A 80 2` | Prepara A: 80 C, 2 h y pide Guardar. |
| `/programa P01 A-B-A-C` | Prepara la secuencia completa y pide Guardar. |
| `/nombre P01 Piñas secas` | Muestra el nombre adaptado `PINAS SE` y pide Guardar. |
| `/nombre P01 -` | Quita el nombre, con confirmacion. |
| `/usar P01` | Selecciona P01; no inicia ni cambia un ciclo activo. |
| `/manual` | Recupera el modo y ajustes manuales, solo inactivo y sin fallas. |
| `/borrar P01` o `/borrar A` | Pide Guardar para confirmar el borrado. |
| `/programas` / `/subprogramas` | Consultan la biblioteca y abren el asistente. |
| `/cancelar` | Descarta el borrador. |

Se aceptan letras minusculas y separadores guion, coma o espacio en la secuencia.
Temperaturas, horas, identificadores y cantidad de pasos se validan completos;
un token extra no se interpreta como otro comando. No hay inicio implicito.

## Nombres y LCD

El nombre admite hasta **8 caracteres ASCII**. Se convierte a mayusculas, se
adaptan tildes y eñes, se eliminan controles/simbolos no soportados y se compactan
espacios. Se admiten letras A-Z, numeros, espacios, guion y guion bajo. Se muestra
el resultado exacto antes de guardarlo. Un texto sin caracteres utiles se rechaza;
`-` permite quitarlo. Se puede nombrar un programa todavia vacio.

La copia en RAM reserva nueve bytes, incluido el terminador NUL; la codificacion
persistida usa ocho bytes y valida el relleno. Los nombres se muestran en la
lista, la cabecera de entrada, Ejecucion y Estado de Telegram. El boton principal
conserva P01-P10, porque tiene cinco columnas. La revision conserva Aplicar P01.

La lista dispone de 19 caracteres despues del foco y la cabecera de 20. Si entra,
se muestra pasos completo; de otro modo usa p.:

```text
>P01 FRUTAS 20 pasos
>P01 ABCDEFGH 20 p.
```

El segundo ejemplo conserva las ocho letras. No se recorta el nombre para hacer
lugar a la palabra pasos. Se comprueban longitudes 0-8 y cuentas 0, 1 y 20, mas
recorridos reales de Display.cpp por lista, entrada, revision y ejecucion activa.

El mockup ofrece **Nombre desde Telegram · simulado** para probar estos textos
sobre las pantallas. No envia mensajes al bot ni ejecuta el protocolo Telegram.

## Concurrencia y control

Se mantiene la autorizacion de chat/remitente privado, IDs int64_t, TLS con CA y
ventana de antiguedad de mensajes de 90 s. La red solo recibe copias de biblioteca
y estado por colas. Nunca toca Oven, NVS, LCD ni GPIO.

Cada borrador conserva la revision con la que empezo. Si otro mensaje o el encoder
cambia la biblioteca, se descarta el borrador con aviso. Control vuelve a validar
revision, payload, referencias y limites justo antes de escribir: un cambio entre
la consulta y Guardar tampoco puede pisar datos nuevos. Las ordenes en cola
siguen venciendo a los tres segundos. La espera de respuesta queda acotada a dos
segundos en red; ante respuesta incierta se consulta la biblioteca antes de repetir.

El control comparte la validacion de encoder/Telegram y escribe la biblioteca en
una sola operacion verificada. Las ediciones de biblioteca, incluidos los nombres,
no alteran los pasos congelados, fase ni contador del ciclo activo. Antes del
proximo inicio se debe volver a seleccionar si cambio la biblioteca. El reconocimiento
general, reloj, vista de tiempo y portal siguen siendo locales; /reanudar (alias /reiniciar) y /reset_sensor solo
admiten SensorFault recuperado estable. OTA conserva su
exclusion con cualquier ciclo, incluidas esperas termicas.

Las respuestas incluyen una copia de biblioteca, sin credenciales. Los buffers
grandes de respuesta y asistente pertenecen solo a red y se reservan fuera del
stack para dejar espacio a TLS; las colas conservan tamanos acotados.

## Memoria no volatil y compatibilidad

Biblioteca nueva: **horno-prog/library-v2**, 1020 bytes little endian, esquema/magic
2 y checksum FNV-1a; agrega ocho bytes de nombre por cada programa a los 940 bytes
anteriores. run-v2 sigue en **320 bytes**, sin modificar Record, contador, pasos
congelados ni la migracion termica existente.

Prioridad por existencia: library-v2 > library-v1 > biblioteca vacia. Si existe v2
corrupto, no se rescata una biblioteca antigua. Si falta v2, se valida v1, se
importan todas las letras/secuencias y su revision, se agregan nombres vacios y se
escribe/relee v2 antes de permitir calor. v1 no se borra ni se reescribe. Sin ambas
claves no se inventan recetas ni se escribe hasta el primer guardado.

Una escritura fallida o interrumpida bloquea con falla de memoria; una escritura
completa cuya relectura fallo puede validarse al siguiente arranque. La corrupcion
de la clave prioritaria nunca permite fallback. La migracion es idempotente.

**Firmware <=1.6.1 desconoce library-v2**: puede mostrar una biblioteca v1 obsoleta.
Cambiar la rama Git no cambia el ESP32 ni convierte NVS. Una eventual degradacion
requiere preparar explicitamente datos compatibles; no borrar NVS. El limite ya
documentado de run-v2 para firmware <=1.5.5 tambien sigue vigente.

## Verificacion y pendiente

Pruebas y build de esta entrega se registran en [PRUEBAS](PRUEBAS.md).
El ESP32 no esta conectado a este Debian. No se envian comandos al bot real ni
se afirma una prueba de Telegram/hardware a partir del parser o del navegador.

## Recuperación automática y reactivación remota

La falla inválida o vencida corta la resistencia y se guarda con la fase
suspendida, el contador y el índice. Si el registro identifica el ciclo, tres
conversiones frescas por debajo de 83 °C, separadas al menos 800 ms durante al
menos dos segundos, habilitan reanudar automáticamente. El tiempo en falla y
apagado queda fuera del contador. El LCD muestra REVISANDO / ESPERE. Esto
también aplica después de un reinicio normal con un ciclo suspendido válido.

Una lectura inválida, vencida o de 83 °C o más reinicia la confirmación.
A 85 °C se enclava sobretemperatura. Un reinicio anormal con ciclo activo o
suspendido bloquea por sistema. Se conserva el mínimo OFF de 10 segundos y
el guardado verificado antes de permitir calor. Las fallas recuperadas aparecen
en el recuento de `/estado` y del aviso periódico.

Sin un ciclo suspendido (parado, finalizado o en cooldown), el horno sigue
monitoreando y al confirmar la recuperación vuelve solo a Idle (PARADO), sin
iniciar, con guardado verificado y siempre que no haya OTA en curso. Sin `/debug`
solo avisa si la falla supera un minuto, y entonces también al volver; con `/debug`
informa cada episodio en el acto. El LCD muestra
ERROR SENSOR sin lectura y REVISANDO / ESPERE al confirmar, sin pedir RESET.
Se mantienen los comandos del operador:

- `/reanudar` y alias `/reiniciar`: conservan fase, contador, indice, serial y pasos
  congelados. Siete horas de ocho dejan una. Running sigue contando aunque enfriara;
  Preheat conserva su direccion de subida/bajada. No consulta una biblioteca editada.
- `/reset_sensor`: solo SensorFault recuperado estable. Guarda Idle y descarta la
  fase suspendida; no inicia, ni borra el contador. Sin ciclo suspendido la
  recuperación ya es automática y este comando solo la reconoce en el acto. Luego `/iniciar` comienza un
  ciclo NUEVO desde cero y primer paso, sujeto a revision de biblioteca vigente.
  Si cambio, usar `/usar Pxx` o `/manual` tras el reconocimiento antes de iniciar.
- `/detener`: cancela la recuperacion automatica y guarda el avance como parada
  voluntaria. Mientras espera, mantiene el contador y las salidas apagadas.
- `/resumir`: retoma una parada voluntaria con la fase, contador, indice y pasos
  congelados, incluso tras reiniciar. Si habia falla de sensor, requiere
  lecturas estables. Un nuevo inicio, otro programa o un cambio manual a
  temperatura o duracion descarta la pausa.

**Sin ciclo a retomar** no se deduce de 00:00: puede faltar el origen por migracion
de una falla de <=1.7.5 o porque ocurrio estando parado. No inventa estado previo.
/reset_sensor y posterior /iniciar permiten empezar nuevo sin ir al equipo.
Sobretemperatura y ERROR SISTEMA requieren RESET local;
memoria/sistema no admiten estos comandos.

El informe de estado usa palabras simples (Resistencia, Ventilador, Reloj) e
indica cuanto lleva esperando temperatura sin contar el ciclo. `/debug` activa o
desactiva el bloque tecnico al final de los informes; se recuerda tras un reinicio.

Un rechazo de Telegram explica el motivo, el rango o la condicion que falta y como
seguir: temperatura 20-80 C, horas 1-99, horno parado y sin falla, sensor estable,
autotune en curso, OTA en curso, biblioteca cambiada o ciclo detenido inexistente.
El LCD conserva sus textos cortos de 20 columnas.

Las operaciones de reanudacion y reconocimiento comparten propietario de control, reserva OTA, comprobacion
NVS/watchdog y escritura/relectura del resultado antes de permitir GPIO. Si falla
el guardado, StorageFault/OFF. Mensajes privados autorizados, fecha valida/90 s y
vencimiento en cola siguen obligatorios; ninguna accion general Acknowledge entra
en la lista remota. Orden duplicada fuera de SensorFault se rechaza.

Una recuperación automática queda en el recuento de `/estado` y del aviso
periódico. Cuando no hay ciclo suspendido, se conserva el aviso de sensor
recuperado una vez por enclavamiento.

**Ayuda**, `/ayuda` y `/help` explican todo el flujo. Responden desde red sin esperar
consulta a control ni modificar borrador/teclado. Comandos explicitos de sensor
funcionan durante el asistente; Reanudar ciclo/Reiniciar ciclo como texto, solo
fuera de borrador. Tras exito remoto de reanudacion/reset se descarta el borrador.

Se conserva `horno/run-v2` de 320 bytes. En formato 3, la palabra de fase guarda
0 ninguna/1 Preheat/2 Running para una suspension por SensorFault. En formato 4
guarda la fase de una parada voluntaria. Firmware hasta 2.0.8 rechaza formato 4.
Record v1, enum y magic intactos. Migracion formato 2 con escritura/relectura e
idempotencia, sin rescate de legados si la clave esta corrupta. Falla anterior sin
fase guardada no se adivina; activos anteriores conservan sus datos al migrar.
Firmware <=1.7.5 rechaza formato 3: no degradar sin preparar datos compatibles.
Reinicio normal de falla conserva el origen para retomar automáticamente;
watchdog/panic con ciclo suspendido bloquea SystemFault. No recupera un contador
ya borrado por un inicio nuevo anterior.
