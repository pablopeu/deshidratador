# Configurar recetas por Telegram — 1.7.0

Desarrollo en `feature/programas-telegram`, desde main 1.6.1. La rama main se
conserva hasta una nueva orden de fusion. No se carga firmware en esta entrega.

## Recorrido con botones

El teclado habitual del bot agrega **Subprogramas** y **Programas**. Se conserva
Estado, Iniciar/Detener, Temp +/-1, Horas +/-1 y Ayuda. El asistente usa mensajes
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
Durante un borrador el texto suelto Iniciar no arranca: puede ser un nombre.
Para iniciar desde el asistente se requiere el comando explicito /iniciar.
Los nombres iguales a botones reservados, como Estado o Detener, se pueden
asignar mediante /nombre P01 ESTADO o /nombre P01 DETENER.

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
general, reloj, vista de tiempo y portal siguen siendo locales; /reanudar (alias /reiniciar) solo
admite SensorFault recuperado estable. OTA conserva su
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

## Reanudación explícita tras recuperación del sensor (1.7.6)

`/reanudar` y su alias `/reiniciar` retoman el ciclo interrumpido por SensorFault:
misma fase, contador, índice, serial y pasos congelados. Siete horas de ocho dejan
una hora pendiente; no se suma el tiempo en falla, apagado ni arranque. Preheat
continúa esperando objetivo con su dirección de subida/bajada; Running cuenta
incluso si enfrió. No se vuelve a seleccionar ni se usa una biblioteca modificada.
`/iniciar` conserva su significado: ciclo nuevo, contador cero y primer paso.

Requiere chat privado/remitente autorizado, fecha dentro de ventana y orden no
vencida; tres conversiones frescas <83 C, separadas al menos 800 ms y durante
al menos 2 s. El aviso único de recuperación no inicia ni garantiza entrega.
`/estado` informa recuperación y si existe un ciclo para retomar. RESET local
reconoce y deja Idle; sobretemperatura y reconocimiento general siguen locales.

La reserva OTA cubre restauración de fase y escritura/relectura del ciclo retomado,
sin Idle intermedio. NVS/watchdog y bloqueo OFF→ON de 10 s siguen vigentes.
El texto Reanudar ciclo o Reiniciar ciclo se acepta solo fuera de un borrador;
los comandos explícitos funcionan durante el asistente. Una orden duplicada no
reinicia el contador: fuera de SensorFault se rechaza. La entrega conserva el
corte y enclavamiento inmediato; no implementa la propuesta de espera automática
de 5 s ni recuperación automática.

`horno/run-v2` conserva 320 bytes y magic, con **contenedor formato 3**: la palabra
reservada guarda la fase suspendida (0 ninguna, 1 Preheat, 2 Running), válida solo
con SensorFault. El Record de 28 bytes y enum no cambian. Se migra formato 2 con
escritura/relectura, sin borrar legados ni rescatar una clave corrupta; la siguiente
carga no vuelve a escribir. Una falla anterior sin fase guardada no se reanuda por
suposición. Activos anteriores conservan fase/contador/pasos al migrar.
Firmware <=1.7.5 rechaza el nuevo formato: no degradar sin preparar datos compatibles.
Un reinicio normal conserva la falla y la fase suspendida; watchdog/panic con un
ciclo suspendido bloquea por SystemFault. No se recupera un contador que 1.7.5 ya
haya puesto en cero por una orden explícita.

## Ayuda de Telegram y diagnostico de RESET SENSOR (1.7.7)

**Ayuda**, `/ayuda` y `/help` muestran los comandos y el flujo de recuperacion.
Se responden desde red, sin esperar una consulta a control ni cerrar/modificar
un borrador, manteniendo autorizacion y antiguedad del mensaje. Comandos
desconocidos fuera del asistente muestran la misma ayuda.

La ayuda distingue `/iniciar` (nuevo ciclo) de `/reanudar` y `/reiniciar` (retomar
un ciclo suspendido guardado). Recuperar el sensor no reconoce ni inicia solo.
La ventana automatica de cinco segundos sigue pendiente: no se cambia control.

**Sin ciclo a retomar** significa que falta la fase suspendida; puede corresponder
a una falla migrada de una version anterior a 1.7.6 o una falla estando parado.
No permite confirmar cual fue la causa ni deducirla del contador 00:00. En esa
situacion, la respuesta indica pulsar RESET en el equipo y confirmar: queda Idle.
Luego `/iniciar` permite un ciclo nuevo. No existe `/reset` remoto, ni se agregan
acciones o permisos remotos. La ayuda y los mensajes no recuperan datos ausentes.
