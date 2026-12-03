# Configurar recetas por Telegram — 1.7.0

Desarrollado desde main 1.6.1 e integrado en main por orden del usuario el
2026-12-02, con las mejoras hasta 1.7.8. La integracion no carga ni reinicia el equipo.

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

## Recuperacion automatica y reactivacion remota (1.7.8)

La falla invalida/stale corta y se persiste inmediatamente con fase suspendida,
contador e indice. Con ciclo activo y lectura correcta <83 C de antiguedad <=5 s,
abre observacion RAM durante 5 s desde el primer fallo. Tres conversiones frescas
<83 C, separadas >=800 ms y durante >=2 s, deben confirmarse ANTES de vencer.
Entonces retoma automaticamente fase/contador/paso/serial/copia congelada, sin
sumar espera ni apagon. El LCD muestra REVISANDO/ESPERE; no ofrece confirmacion de
RESET durante esa ventana. No usa la temperatura anterior para permitir calor.
Invalida/stale/83 C reinician confirmacion sin extender el plazo. >=85 C enclava
Overheat inmediatamente. Se conserva el bloqueo OFF->ON de 10 s.

Fuera de la ventana, o tras restaurar una falla guardada, sigue monitoreando y
notifica una vez cuando confirma recuperacion; queda esperando al operador:

- `/reanudar` y alias `/reiniciar`: conservan fase, contador, indice, serial y pasos
  congelados. Siete horas de ocho dejan una. Running sigue contando aunque enfriara;
  Preheat conserva su direccion de subida/bajada. No consulta una biblioteca editada.
- `/reset_sensor`: solo SensorFault recuperado estable. Guarda Idle y descarta la
  fase suspendida; no inicia, ni borra el contador. Luego `/iniciar` comienza un
  ciclo NUEVO desde cero y primer paso, sujeto a revision de biblioteca vigente.
  Si cambio, usar `/usar Pxx` o `/manual` tras el reconocimiento antes de iniciar.
- `/detener`: cancela tambien reanudacion suspendida/automatica; si habia falla,
  sigue SensorFault sin ciclo a retomar. Recuperar el sensor no lo inicia.

**Sin ciclo a retomar** no se deduce de 00:00: puede faltar el origen por migracion
de una falla de <=1.7.5 o porque ocurrio estando parado. No inventa estado previo.
/reset_sensor y posterior /iniciar permiten empezar nuevo sin ir al equipo.
RESET local sigue dejando Idle. Sobretemperatura requiere reconocimiento local;
memoria/sistema no admiten estos comandos.

Las tres operaciones comparten propietario de control, reserva OTA, comprobacion
NVS/watchdog y escritura/relectura del resultado antes de permitir GPIO. Si falla
el guardado, StorageFault/OFF. Mensajes privados autorizados, fecha valida/90 s y
vencimiento en cola siguen obligatorios; ninguna accion general Acknowledge entra
en la lista remota. Orden duplicada fuera de SensorFault se rechaza.

La observacion no genera aviso de RESET transitorio: si recupera, avisa reanudacion
automatica; si vence, notifica falla y luego recuperacion una vez por enclavamiento/
arranque, sin garantizar entrega. /estado distingue observacion, bloqueo y sensor
recuperado con o sin ciclo guardado.

**Ayuda**, `/ayuda` y `/help` explican todo el flujo. Responden desde red sin esperar
consulta a control ni modificar borrador/teclado. Comandos explicitos de sensor
funcionan durante el asistente; Reanudar ciclo/Reiniciar ciclo como texto, solo
fuera de borrador. Tras exito remoto de reanudacion/reset se descarta el borrador.

No cambia NVS respecto de 1.7.6: `horno/run-v2`, 320 bytes, contenedor formato 3;
palabra antes reservada guarda 0 ninguna/1 Preheat/2 Running solo con SensorFault.
Record v1, enum y magic intactos. Migracion formato 2 con escritura/relectura e
idempotencia, sin rescate de legados si la clave esta corrupta. Falla anterior sin
fase guardada no se adivina; activos anteriores conservan sus datos al migrar.
Firmware <=1.7.5 rechaza formato 3: no degradar sin preparar datos compatibles.
Reinicio normal de falla conserva origen pero no reabre ventana automatica;
watchdog/panic con ciclo suspendido bloquea SystemFault. No recupera un contador
ya borrado por un inicio nuevo anterior.
