# Controlador personal de horno deshidratador ESP32

## Alcance y forma de trabajar

Contexto confirmado por el usuario: proyecto personal en banco, sin horno real ni carga
conectados. No se conectara al horno hasta que el usuario este satisfecho con el firmware.
Recordar este contexto y no repetir advertencias de desconectar un horno inexistente.
Las protecciones del firmware siguen vigentes. El usuario prueba 33 C con ciclo activo:
no interrumpir esa prueba sin orden de carga. El usuario autorizo y se ejecuto la carga
USB 1.5.1 y 1.5.2 con fase activa: conservar fase/ajustes/contador y no ejecutar PARAR como
preparacion de la actualizacion. Esa prueba de banco forma parte del flujo solicitado.

Un solo controlador, un solo firmware. Debian headless, Arduino CLI oficial, Git,
Makefile, Bash y tests C++ nativos. No PlatformIO, IDE, servidor, nube, CI remoto,
perfiles de banco/produccion ni infraestructura adicional. Leer fuentes y pruebas
antes de cambiar comportamiento; preservar funcionalidades verificadas. Implementar,
compilar y probar; no limitarse a recomendaciones. No refactorizar por estetica.
No cargar firmware, reiniciar ni modificar el horno fisico sin una orden explicita de
carga. Las pruebas de PC no son pruebas fisicas. No simular resultados de hardware.

## Arquitectura y hardware inmutables

- `Horno/Horno.ino`: unico propietario de Oven, NVS termica, LCD y salida GPIO.
- `Oven.h`: control puro sin Arduino. `CycleStorage.h`: migracion y almacenamiento
  verificable, compatible con Preferences y doble de prueba.
- `Input.cpp`: tarea FreeRTOS prioridad 2, ESPRotary y Button2 por callbacks,
  FIFO de 128 eventos ordenados. No sustituir por polling lento/posicion redondeada.
- `Display.cpp`: LCD diferencial (texto ASCII e icono WiFi custom en CGRAM 1), 50 ms durante
  interaccion / 200 ms reposo,
  foco fijo `>` y bloque parpadeante al editar. Temperatura/horas se editan solo
  en la principal (timeout de borrador 30 s). CONFIG sin titulo: Reloj RTC fila 1,
  WiFi fila 2, Tiempo a la izquierda de fila 3 y version corta v<cfg::VERSION>
  alineada a la derecha de fila 3; [Volver] en fila 4. En el selector Tiempo usar
  cursor LCD subrayado para preservar las 20 letras de Hora de finalizacion. Sin pagina Estado ni ajustes duplicados. Toda pantalla secundaria retorna a principal tras 5 s sin
  interaccion, cancelando borradores/confirmaciones sin acciones. No cerrar el AP
  por timeout de pantalla: mantiene sus 5 min independientes. Icono WiFi columna 19 (ultima, alineado a la derecha), CONFIG columnas 9..16.
  Reloj abajo a la derecha, H:MM 24 h sin cero inicial; fallas/RESET SENSOR legibles.
- `OvenNetwork.cpp`: tarea independiente, snapshots/colas/atomicos; nunca toca Oven,
  LCD ni GPIO. Operaciones bloqueantes de red quedan fuera del control.
- `OtaGate`: exclusion atomica ciclo/OTA, reservada por control desde el arranque.
- WROOM-32 NodeMCU clasico de 38 pines; flash 4 MB confirmada por USB el 2026-11-28.
  LCD 20x4 I2C 0x27, DS3231 0x68, DS18B20 tres hilos, rele Arduino 5 V, HLK-5M05.
  LCD/RTC/DS18B20 a 3.3 V; pull-up DS18B20 aproximadamente 5 kohm.

| Senal | GPIO |
|---|---:|
| SDA / SCL | 21 / 22 |
| Encoder A / B / SW | 19 / 18 / 17 |
| DS18B20 DQ | 16 |
| Rele IN | 23 |

`ENC_STEPS=4`, `ENC_SIGN=1`, `RELAY_ACTIVE_LOW=false`. No cambiar cableado.
Rele unico para resistencia de 500 W/220 V y ventilador conjuntamente. No inventar
GPIO de ventilador, buzzer ni otros perifericos. El estado mostrado es la orden al
GPIO, no una medicion de contactos. OFF antes de pinMode y en toda falla.

## Control y seguridad

Temperatura 20-80 C en pasos de 1, duracion 1-99 h en pasos de 1; defaults 60 C/8 h
solo sin registros previos. Ajustes durante marcha no reinician tiempo. Contador
empieza al primer cruce del objetivo, usa resta unsigned de millis() tolerante a
rollover, sin sumar apagon por RTC. Acortar horas a lo ya transcurrido finaliza;
alargar extiende. Done no se reactiva solo: requiere inicio explicito.

Histeresis +/-2 C, conservar demanda en banda; precalentamiento pide calor por debajo
del objetivo. OFF inmediato, bloqueo OFF->ON de 10 s incluso al arrancar. Nunca
forzar GPIO ni quitar protecciones para diagnosticar. DS18B20 12 bits, conversion
asincrona 800 ms, periodo 1000 ms, timeout 3000 ms. Lectura invalida/desconectada/stale
=> SensorFault enclavada. >=85 C => Overheat enclavada. RESET solo local, sensor
fresco y <83 C; queda Idle sin iniciar. Mostrar RESET SENSOR si se recupera la lectura
pero sigue enclavada la falla. NVS/watchdog fallidos mantienen salida OFF.

`SERIAL_VERBOSE` solo modifica logs periodicos, nunca control, limites, NVS, red,
watchdog ni seguridad. Conservar version, fallas, transiciones de rele y eventos de red
con verbose false. No agregar selectores de comportamiento DEBUG/produccion.

## Persistencia y recuperacion

Namespace `horno`, Record de siete uint32_t (28 bytes), magic `0x484F5201`, FNV-1a.
Fase persistida en orden: Idle=0, Preheat=1, Running=2, Done=3, SensorFault=4,
Overheat=5, StorageFault=6, SystemFault=7. No alterar layout, enum o magic sin migracion.

Prioridad estricta por existencia: `cycle` > `record-debug` (20-80 C) > `record`
(historico 40-80 C) > defaults. Clave existente vacia/corrupta bloquea con falla de
memoria, sin fallback. Debug importa ajustes/fase/contador/falla integramente. Activo
de `record` antiguo importa ajustes pero queda Idle con contador cero; preservar fallas
y Done. No borrar legados. Migrar escribiendo `cycle` y leyendo/validando igualdad
antes de permitir calor; una vez canonico, ignorar legados. Guardar transiciones y
ajustes inmediatamente y checkpoint cada 30 s activo; toda escritura se relee.

POWERON/BROWNOUT/reset externo y reinicio software (incluido firmware nuevo) retoman
fase activa, tras lectura valida y lockout. El primer tick con sensor valido conserva
exactamente el tiempo guardado; el contador retoma desde ese instante. Running sigue contador aunque haya enfriado; Preheat espera objetivo.
No sumar tiempo apagado ni de arranque. Puede perderse hasta un checkpoint de 30 s
no guardado antes del corte/reset; no prometer exactitud al segundo. RTC solo hora,
diagnostico y TLS. Watchdog/panic y causas no reconocidas con fase activa bloquean con SystemFault,
aunque se haya migrado. Un reinicio software normal ya no se trata como falla. No confundir reset USB con corte electrico.
Si falla guardar un enclavamiento, no puede garantizarse recuperarlo tras otro reset;
resolver memoria antes de energizar. Nunca borrar flash/NVS para facilitar pruebas.

TimeDisplay.h presenta transcurrido, cuenta regresiva (ceil al minuto) u hora local
estimada de fin. Preferencia `horno/time-view` uint8_t: 0 transcurrido (default),
1 restante, 2 fin; escritura/lectura verificadas, invalido vuelve a default sin tocar
Record. Action::SetTimeView es solo local. Modo no cambia Oven ni su contador. Hora
fin solo con Phase::Running y RTC valido: RTC ahora + restante, indicador F+N para
dias siguientes. Preheat/Idle/Done/fallas muestran --:-- en ese modo, sin fingir un
fin conocido del precalentamiento. Res no se desborda al completar/acortar duracion.

RTC se guarda en UTC, UI/editor en Buenos Aires UTC-3 (LOCAL_UTC_OFFSET_SECONDS).
CONFIG > Reloj RTC edita hora/minuto/fecha y solo aplica al Guardar con lectura de
verificacion; Volver/timeout descartan. Action::SetClock es solo local, payload minutos
UTC para evitar overflow 2038. `horno/rtc-manual` (bool) conserva modo manual y evita
que RTC se sobreescriba desde NTP; NTP del sistema sigue para TLS. Sin RTC no se edita;
RTC invalido muestra --:--. Clock no altera Oven/contador ni layout Record. RtcClock.h
contiene validacion de calendario, formato y conversion comprobables en PC.

Preservar namespace `horno-net`, `token` y `chat` con formatos actuales (chat guardado
como texto, parseado a int64_t); preservar credenciales WiFi. No hardcodear token/IDs.
No solicitar token otra vez, no imprimir secretos ni volcados privados.

## Red, Telegram y OTA

WiFi activo en todas las fases, sin ahorro, auto-reconnect y reintento cada 30 s sin IP.
Perdida de WiFi no modifica rele ni tiempo. AP exclusivamente por CONFIG > WiFi > Config. local:
Horno-Setup, 192.168.4.1, timeout 5 min; nunca automatico ni al finalizar. Restaurar STA
al salir/guardar, sin borrar credenciales. Mostrar IP LAN real conectado; SIN CONEXION
sin IP desconectado; IP portal solo con AP activo. Indicadores WiFi: icono custom del usuario conectado, `-` desconectado, `A` AP.
El bitmap WiFi ocupa CGRAM 1 (no 0/NUL) y se inicializa una vez en Display::begin.

Bot existente @deshidratabot: conservar HTTPS getUpdates con offset, diagnostico de
webhook/conflicto y AsyncTelegram2 para identificacion/envio confirmado. TLS con CA,
nunca setInsecure(). Autorizar usuario y remitente del chat privado por ID int64_t;
rechazar antiguedad >90 s y reloj invalido, UTC RTC/NTP. Mantener /start, /estado,
/iniciar, /detener, /temp N, /time N y teclado Estado/Iniciar/Detener/Temp +/-1/Horas
+/-1/Ayuda. Inicio remoto directo sujeto a protecciones. Responder exito/rechazo;
notificar fases/fin sin repetir cada tick ni prometer entrega. Timeouts de red reintentan
sin bloquear control. RESET y portal solo locales.

ArduinoOTA horno-esp32.local UDP 3232, solamente inactivo y AP cerrado. No detener
un ciclo para actualizar. Excluir inicio mientras OTA y viceversa; progreso LCD y rele
OFF. Bloquear rutas WiFiManager /update y /u. No abrir servicios a Internet ni desactivar
firewall. Credenciales vigentes solo en Horno/Secrets.h ignorado; ejemplo vacio versionado.
Scripts leen clave OTA por entorno o prompt oculto y no la imprimen ni exponen por argv.

## Toolchain, Git y entrega

`make setup` fija toolchain.lock, aislando bibliotecas en .arduino/sketchbook y usando
los paquetes instalados del CLI. No modificar configuracion global, actualizar en cada
build ni instalar cores ajenos. Core ESP32 3.x/IDF5; usar exactamente las versiones del
lock. LCD exclusivamente markub3327 en commit fijado; no fork homonimo. Includes de
librerias externas con URL adyacente. Cuatro espacios, llaves Allman, comentarios en
espanol, respetar Horno/.clang-format. Version runtime unica en Version.h, encabezado
breve sincronizado de Horno.ino. Incrementar version en entregas de firmware.

`make build` compila y verifica dos slots de 1966080 bytes y binario de aplicacion.
FQBN `esp32:esp32:esp32:PartitionScheme=min_spiffs`; no Huge APP ni erase-all.
`make test`, `make ports`, `make usb PORT=...`, `make ota HOST=...`, `make monitor PORT=...`,
`make clean`. Upload solo por orden explicita. En este banco sin horno, una orden
de cargar con ciclo activo autoriza el reinicio conservando su registro; no aplicar
una parada que destruya la fase que se quiere probar. USB puerto explicito o
unico inequívoco; nunca arbitrario. OTA solo aplicacion, no merged.bin ni SPIFFS;
sin fallback a USB ni parar ciclo. OTA_LOCAL_IP/PORT para conexion TCP de retorno.

Git main local y remoto solicitado por el usuario: https://github.com/pablopeu/deshidratador.
No modificar identidad global ni sobreescribir historial del usuario. Baseline v1.4.8
saneado antes del primer commit; ZIP original intacto y prompt privado excluidos.
Commit por etapas y tag final solo tras tests/build. Antes de publicar correr
`make secrets`: claves locales conocidas + patrones + gitleaks sobre historial completo.
No publicar binarios, ZIP, configs locales, logs privados ni Secrets.h.

Definicion de terminado: tests originales reproducidos antes de modificar; migracion
con prioridad/corrupcion/idempotencia/interrupcion probada; control termico, UI, STA,
autorizacion Telegram y carreras OTA probados; build real y tamano documentados,
scripts operativos y docs actuales. Checklist fisico en docs/PRUEBAS.md, marcar solo lo
realmente ejecutado. Informar bloqueos exactos de hardware/permisos/conectividad y
completar resto. No afirmar carga o pruebas fisicas sin realizarlas.
