# Controlador personal de horno deshidratador ESP32

## Alcance y forma de trabajar

Contexto confirmado por el usuario: proyecto personal en banco, sin horno real ni carga
conectados. No se conectara al horno hasta que el usuario este satisfecho con el firmware.
Recordar este contexto y no repetir advertencias de desconectar un horno inexistente.
El 2026-11-30 el usuario confirma que el ESP32 no esta conectado a este Debian;
compilara desde otra computadora. Las entregas 1.6.x/1.7.x se verifican en PC, sin carga.
Las protecciones del firmware siguen vigentes. El usuario prueba 33 C con ciclo activo:
no interrumpir esa prueba sin orden de carga. El usuario autorizo y se ejecuto la carga
USB 1.5.1 y 1.5.2 con fase activa: conservar fase/ajustes/contador y no ejecutar PARAR como
preparacion de la actualizacion. Esa prueba de banco forma parte del flujo solicitado.
El 2026-12-04 el usuario vuelve a conectar el ESP32 a Debian y autoriza cargar 1.8.0.
Carga USB ejecutada con `sg dialout`: pablo pertenece a dialout en la configuracion,
pero la sesion del agente no tiene el grupo activo. Usar ese metodo antes de pedir
cambiar permisos/propietario del dispositivo. Arranque observado EN MARCHA, 28 C/10 h,
contador continuando; conservar esos ajustes. Sin PARAR ni borrado general de NVS.
En la continuacion autorizada se cargo 1.9.0 por el mismo puerto y metodo: arranque
CALENTANDO 28 C/10 h, contador 0 ms como el checkpoint previo, sensor/RTC/NVS/WDT OK,
HISTERESIS sin sintonizar. No se inicio autotune ni se instalaron ganancias sinteticas.
Por orden posterior "subila al esp32" se cargo 1.9.1 por USB: mismo estado antes
y despues, CALENTANDO 28 C/10 h y contador 0 ms; sensor/RTC/NVS/WDT OK. Sin PARAR.

Un solo controlador, un solo firmware. Debian headless, Arduino CLI oficial, Git,
Makefile, Bash y tests C++ nativos. No PlatformIO, IDE, servidor, nube, CI remoto,
perfiles de banco/produccion ni infraestructura adicional. Excepcion explicita del
usuario 2026-12-02: publicar documentacion y mockup estaticos en GitHub Pages,
rama gh-pages separada, sin workflows propios ni CI remoto de firmware. Fuente
editable en mockup/, exportacion local scripts/export-pages.py a build/pages;
solo HTML/CSS/JS publicos, sin credenciales, firmware ni conexion al ESP32. Leer fuentes y pruebas
antes de cambiar comportamiento; preservar funcionalidades verificadas. Implementar,
compilar y probar; no limitarse a recomendaciones. No refactorizar por estetica. No aplicar impeccable en este repositorio salvo nueva
orden expresa; el usuario aclaro el 2026-12-04 que no corresponde a esta sesion.
No cargar firmware, reiniciar ni modificar el horno fisico sin una orden explicita de
carga. Las pruebas de PC no son pruebas fisicas. No simular resultados de hardware.

## Arquitectura y hardware inmutables

- `Horno/Horno.ino`: unico propietario de Oven, NVS termica, LCD y salida GPIO.
- `Oven.h`: control puro sin Arduino. `CycleStorage.h`: migracion v1; `RunStorage.h`: ejecucion v2,
  `ProgramStorage.h`: biblioteca. Almacenamiento verificable con Preferences y doble nativo.
- `Input.cpp`: tarea FreeRTOS prioridad 2, ESPRotary y Button2 por callbacks,
  FIFO de 128 eventos ordenados. No sustituir por polling lento/posicion redondeada.
- `Display.cpp`: LCD diferencial ASCII, icono WiFi CGRAM 1 inicializado una vez;
  50 ms al interactuar / 200 ms reposo, foco fijo `>` y bloque al editar.
  Ajustes manuales solo en principal, borrador 30 s. Tercera fila:
  [INICIO][CFG][PRG] o [Pxx] en marcha, inicio/parar/reset cols 0..7, CFG 8..12,
  PRG/Pxx 13..17, WiFi en 19. CFG sin titulo, desde 1.9.2: Reloj RTC fila 1, WiFi fila 2,
  PID-Autotune fila 3 y Tiempo fila 4, todos a la izquierda y sin corchetes;
  version corta a la derecha fila 2, Ayuda fila 3 y Volver fila 4, tambien sin
  corchetes; foco inmediatamente antes del texto. Tiempo conserva cursor subrayado
  y texto completo en su selector. PID-Autotune y sus subpantallas tienen timeout de 15 s y borradores
  que solo aplica Guardar; cerrar el menu no cancela autotune.
  Vista de lectura durante Preheat/Running tras 30 s sin actividad local: temperatura
  real con un decimal y c minuscula de segmentos en dos filas, sin circulo ni unidad
  de texto normal; su barra superior queda mas baja y la base coincide con los digitos;
  datos restantes abajo. Primer evento completo
  del encoder solo vuelve a principal conservando foco, sin acciones. Idle, fallas, lectura invalida y OTA recuperan principal; Done admite el aviso FIN; no tapa menus ni borradores.
  LargeTemperature.h: cinco segmentos propios CGRAM 2..6, inicializados una vez; no usar 0
  ni redefinir WiFi en 1. LargeFinish.h reutiliza esos segmentos y agrega una diagonal
  CGRAM 7 inicializada una vez para FIN de dos filas, centrado en filas 2/3 y cols 4..15.
  Solo una transicion activa->Done lo habilita; no restaura avisos en reboot.
  Primer giro/pulsacion cierra sin emitir acciones, no reaparece hasta otro ciclo completo.
  No tapa menus/borradores, fallas, lectura invalida, autotune ni OTA; interactuar
  con un menu reconoce el aviso pendiente. Sin tocar Oven, NVS, contador ni cooldown.
  Mismo refresco diferencial, sin cambios de control/NVS.
  Principal adoptada: Real/tiempo a la izquierda y Obj/Dur a la derecha; sin Est.
  PRG lista solo programas guardados con nombre y horas; revision con Elegir Pxx,
  total y pasos. Elegir no inicia; Pxx PARADO identifica la seleccion preparada.
  Biblioteca conserva Subprogramas, Programas, Ayuda Programas, Volver; todo PRG tiene
  timeout de 20 s. CFG y demas secundarias: 5 s, excepto PID-Autotune y sus subpantallas (15 s). Timeout descarta borradores sin
  acciones y devuelve foco al boton de origen. No cierra AP: 5 min independientes.
  Ayudas: cuatro filas de texto, girar desplaza una linea, pulsar vuelve; nombres
  en mayusculas en LCD (el video invertido es solo del mockup HTML).
  Sin pagina Estado ni ajustes manuales duplicados. Reloj abajo a la derecha,
  H:MM 24 h sin cero inicial; fallas/RESET SENSOR legibles.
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
| Ventilador: rele IN existente | 23 |
| Resistencia: SSR Hirelay HSR-1DA4810 IN | 4 |

`ENC_STEPS=4`, `ENC_SIGN=1`, `FAN_ACTIVE_LOW=false`, `HEATER_ACTIVE_LOW=false`.
Por orden del usuario 2026-12-04, rama feature/control-ssr: el rele existente
conserva GPIO 23 y controla solo el ventilador; el SSR Hirelay HSR-1DA4810 controla
la resistencia de 500 W/220 V desde GPIO 4, en el mismo lateral de conexiones.
No reasignar el resto ni agregar perifericos. El estado mostrado es la orden al
GPIO, no medicion de contactos/flujo. Ambas salidas OFF antes de pinMode.
Ventilador continuo en Preheat/Running, incluso sin calor y en bajadas.
Al finalizar manual/ultimo paso (tambien por acortar horas): SSR OFF y cooldown
hasta <=35 C por 30 s continuos con sensor fresco o maximo 20 min. Invalida/stale/
>35 C/hueco reinician estabilidad, no el maximo. SensorFault durante cooldown
conserva ventilacion acotada sin fase para reanudar ni calor. Otras fallas cortan
ambas salidas. PARAR tambien cancela cooldown; no abre cooldown por una parada
anticipada. Nuevo INICIO explicito puede interrumpir cooldown con todas las
protecciones, sin soltar la reserva Control. OTA espera ciclo/cooldown y ambas
salidas OFF. Cooldown es RAM, sin nuevo enum/layout NVS ni tiempo de mantenimiento;
Done restaurado abre una nueva ventana acotada desde el arranque, sin calor.
Contrato PI/PID y autotune en docs/PLAN_CONTROL_SSR.md. 1.9.4 instalado conserva los
modos calibrados en esta rama; sin calibracion conserva histeresis y lockout de 10 s.
PC y arranque USB verificados; pruebas termicas reales pendientes por cuatro dias.
Futuras cargas siguen requiriendo orden explicita.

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
=> SensorFault y OFF inmediatos, guardando contador/paso y fase suspendida.
>=85 C => Overheat enclavada, tambien durante SensorFault/observacion.
Orden del usuario 2026-12-02: implementar recuperacion automatica y reactivacion
remota completas. Con ciclo activo y ultima lectura correcta <83 C de hasta 5 s,
se abre observacion de 5 s desde el primer fallo (REVISANDO/ESPERE en LCD). Tres
conversiones frescas <83 C, separadas >=800 ms y durante >=2 s, antes de vencer,
retoman automaticamente fase, contador, paso, serial y copia congelada. OFF->ON
sigue bloqueado 10 s. La lectura anterior nunca habilita calor. Invalida/stale/83 C
reinician confirmacion, nunca extienden ventana. La ventana es solo RAM; reboot
de una falla guardada exige orden explicita, aunque conserve la fase suspendida.
Vencida/no elegible: monitorea, notifica recuperacion una vez por enclavamiento/
arranque y espera orden. /reanudar (alias /reiniciar) retoma el ciclo identificado;
/reset_sensor reconoce SOLO SensorFault recuperado estable y deja Idle sin iniciar,
como RESET local. Descarta fase suspendida, conserva contador hasta un nuevo
/iniciar explicito. Sin origen no adivinar: reset_sensor y luego iniciar permiten
ciclo nuevo remoto. PARAR cancela tambien ciclo suspendido/observacion sin reconocer
la falla. No valida revision al reanudar la copia congelada; nuevo inicio si.
Reanudaciones automatica/remota y RESET remoto comprueban NVS/watchdog y reserva OTA;
guardan/releen el resultado antes de permitir GPIO. Las fallas de sobretemperatura,
memoria y sistema no se reconocen remotamente. NVS/watchdog fallidos mantienen OFF.
Mostrar RESET SENSOR cuando la lectura vuelva y se requiera intervencion.

Control SSR 1.9.0: sin calibracion confirmada usa HISTERESIS; PI/PID solo con
Ku/Pu validos guardados. Ventana 2 s, integral con anti-windup y derivada filtrada
sobre medicion. Inhibicion 10 s al iniciar/rearmar, cambiar objetivo/paso y salir
de bajada; no imponer 10 s entre pulsos PI/PID. HISTERESIS conserva bloqueo 10 s.
Todo fallo/corte absoluto 85 C, sensor fresco, NVS/watchdog y reserva OTA siguen
independientes del regulador. Contador y congelado de programas no cambian.
Autotune solo local, CFG > PID-Autotune y confirmacion No/SI; Idle/Done sin cooldown/falla,
sensor estable y objetivo 30..75 C al menos 2 C mayor que lectura. Excitacion
0/100 %, banda +/-0.5 C; descarta primer periodo y exige cuatro estables (25 %),
amplitud >=1 C y periodos 20..1800 s. Limites: objetivo+8 C o 83 C; 3 min sin
respuesta de 1 C; 15 min sin cambiar rama; 45 min total. Aborta por sensor/falla,
PARAR o /detener; nunca contar horas, cambiar identidad/copia ni retomar ensayo
tras reboot. Resultado RAM hasta Guardar, modos PI/PID conservadores Tyreus-Luyben;
las ganancias sinteticas no se instalan. Guardar no inicia y excluye OTA durante
escritura/verificacion. Mientras sintoniza, control acepta consultas, detener y la recuperacion visual /pantalla;
no hay nuevas ordenes remotas de calibracion. Cooldown auxiliar al terminar ensayo.
Configuracion en horno: control-a/control-b (40 bytes, LE, generacion, metodo,
FNV-1a) y control-head (24 bytes, banco/generacion). Escribir/releer banco inactivo,
luego marcador y lectura completa. Sin marcador no hay calibracion confirmada;
bancos sueltos son staging, no se usan. Marcador/banco activo corrupto bloquean
StorageFault sin fallback. Corrupcion del marcador durante commit bloquea; no
prometer rescate. RunStorage/Phase/layout existentes no se modifican.

`SERIAL_VERBOSE` solo modifica logs periodicos, nunca control, limites, NVS, red,
watchdog ni seguridad. Conservar version, fallas, transiciones de rele y eventos de red
con verbose false. No agregar selectores de comportamiento DEBUG/produccion.

## Subprogramas y programas

Diez letras A-J con 20-80 C y 1-99 h; diez programas P01-P10, 1-20 pasos,
con repeticiones. Biblioteca editable por encoder y Telegram autorizado; Guardar confirma cambios. No
borrar letras usadas ni el programa seleccionado. Ordenes locales completas,
revision validada por control; red usa lista positiva de acciones permitidas.
Al iniciar se congelan todos los pasos; editar biblioteca no altera ese ciclo.
Si cambia la revision de biblioteca, volver a seleccionar antes del proximo inicio.
Cada paso espera su objetivo: subiendo >= objetivo, bajando <= objetivo con
SSR OFF y ventilador ON. Luego cuenta sin pausas
por oscilaciones termicas. Avance sin Idle/Done intermedios ni soltar OtaGate;
apagar y guardar nuevo indice/ajustes/contador juntos antes de permitir ON.
PARAR cancela todo; nuevo INICIO vuelve al primer paso. Ultimo paso -> Done.
Manual conserva ajustes y edicion en marcha; en combinado /temp y /time se
rechazan. Volver a manual solo inactivo, desde PRG o Biblioteca > Programas. Totales uint64_t,
contador de paso uint32_t; Fin global solo en Running del ultimo paso con RTC.

## Persistencia y recuperacion

Canonico `horno/run-v2`: blob little endian de 320 bytes, magic propio, FNV-1a,
Record v1, ajustes manuales, seleccion/revision/identidad, pasos congelados e indice.
Desde 1.7.6, contenedor formato 3 (antes 2), misma clave/magic/tamano; palabra
reservada guarda fase suspendida: 0 ninguna, 1 Preheat, 2 Running, solo con
SensorFault. Record y enum intactos. Migrar formato 2 con escritura/relectura
verificada, sin fallback ante corrupcion; idempotente. Falla antigua sin origen
no admite reanudacion: no adivinar. Firmware <=1.7.5 rechaza formato 3, no degradar
sin preparar datos compatibles. Watchdog/panic con fase suspendida activa bloquea
SystemFault; reinicio normal conserva SensorFault hasta orden explicita.
Biblioteca `horno-prog/library-v2`: 1020 bytes con revision, diez letras, diez
secuencias y nombres ASCII de hasta ocho caracteres. Prioridad por existencia
v2 > v1 (940 bytes) > vacia. Migrar v1 conservando revision y verificando escritura
v2; no borrar v1 ni rescatarlo si v2 existe corrupto. Firmware <=1.6.1 desconoce
los cambios de library-v2: no degradar sin preparar datos compatibles. La biblioteca
se escribe solo al confirmar cambios, no checkpoints.
Toda escritura se relee y compara; corrupcion existente bloquea sin fallback.
Ausencia de biblioteca crea posiciones vacias en RAM, no recetas inventadas.

Namespace `horno`, Record de siete uint32_t (28 bytes), magic `0x484F5201`, FNV-1a.
Fase persistida en orden: Idle=0, Preheat=1, Running=2, Done=3, SensorFault=4,
Overheat=5, StorageFault=6, SystemFault=7. No alterar layout, enum o magic sin migracion.

Prioridad estricta por existencia: `run-v2` > `cycle` > `record-debug` (20-80 C) > `record`
(historico 40-80 C) > defaults. Clave existente vacia/corrupta bloquea con falla de
memoria, sin fallback. Debug importa ajustes/fase/contador/falla integramente. Activo
de `record` antiguo importa ajustes pero queda Idle con contador cero; preservar fallas
y Done. No borrar legados. Migrar escribiendo `cycle` y leyendo/validando igualdad
antes de permitir calor. Sin run-v2, importar ese resultado a modo manual v2,
escribir/releer igualdad; una vez v2, ignorar cycle y legados. No borrar ninguno.
Firmware <=1.5.5 no entiende run-v2: no degradar sin preparar registros compatibles
inactivos por orden explicita; cycle queda como fuente historica, no espejo actual.
Guardar transiciones y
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
+/-1/Ayuda. Inicio remoto directo sujeto a protecciones. TelegramPrograms implementa asistentes
y atajos para biblioteca/seleccion; borrador 5 min, revision validada en control.
Guardar no inicia; durante un borrador Iniciar suelto no arranca, /iniciar explicito si. Responder exito/rechazo;
notificar fases/fin sin repetir cada tick ni prometer entrega. Timeouts de red reintentan
sin bloquear control. Portal y reconocimiento general siguen locales. /reanudar
(alias /reiniciar) y /reset_sensor son las excepciones explicitas para SensorFault
recuperado estable; no permiten reset remoto de sobretemperatura/memoria/sistema.
Ayuda, /ayuda y /help explican observacion, reanudacion y nuevo ciclo, sin consultar
control ni alterar borradores. Sin fase suspendida, no adivinar por contador 00:00:
/reset_sensor deja parado y posterior /iniciar comienza nuevo. No hay /reset generico.

ArduinoOTA horno-esp32.local UDP 3232, solamente inactivo y AP cerrado. No detener
un ciclo para actualizar. Excluir inicio mientras OTA y viceversa; progreso LCD y ambas salidas
OFF. No comenzar OTA durante cooldown. Desde 1.9.11 el nombre mDNS permanece;
el anuncio _arduino._tcp y la escucha OTA vuelven al liberar control con ambas salidas OFF.
Bloquear rutas WiFiManager /update y /u. No abrir servicios a Internet ni desactivar
firewall. Credenciales vigentes solo en Horno/Secrets.h ignorado; ejemplo vacio versionado.
Scripts leen clave OTA por entorno o prompt oculto y no la imprimen ni exponen por argv.

## Toolchain, Git y entrega

Runbook obligatorio para cada entrega: [docs/RUNBOOK_ENTREGAS.md](docs/RUNBOOK_ENTREGAS.md).
Preparar ayudas/README/mapa antes del tag; tras commit/push/release, exportar y
verificar GitHub Pages (commit built correcto), README de rama predeterminada y
ayudas. Si no aplica un cambio, registrar revision sin cambios. Publicar fuentes
no actualiza la ayuda instalada: cargar firmware sigue requiriendo orden explicita.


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

Por orden del usuario 2026-12-02, programas-telegram queda integrado en main,
con todas las entregas hasta 1.7.8, documentacion y mockup. main es la fuente
actual de firmware y sitio; las ramas feature antiguas se eliminan solo tras
verificar su integracion y publicar main. gh-pages se conserva como rama de
publicacion activa: no se fusiona con main ni se borra durante esta limpieza.
La integracion conserva exactamente el firmware del tag v1.7.8; no es una nueva
version de firmware. Nuevos cambios de firmware siguen requiriendo version/tag/release.

La funcionalidad de `feature/programas-combinados` se integra en main por orden
explicita del usuario para la entrega 1.6.1. Cada nueva entrega que cambie el INO
incrementa Version.h y encabezado, lleva commit, push, tag vX.Y.Z y release GitHub
con fuentes. No
adjuntar binarios ni ZIP propios; GitHub genera los archivos de fuentes del tag.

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


Orden posterior del usuario 2026-12-04 para cerrar 1.9.0: aplicar runbook a README
y gh-pages. Publicar documentacion/mockup de feature/control-ssr como version en
desarrollo, actualizar nota/enlaces del README principal y verificar Pages built
correcto. main conserva firmware estable 1.7.8; esta orden no fusiona firmware ni
autoriza por si sola una carga. La continuacion de la programacion USB autorizada,
con el ESP32 confirmado conectado, instalo despues 1.9.0 y sus ayudas. Su arranque
se verifico por serie; no se comprobo la navegacion fisica de menus ni el bot real.

Orden 2026-12-04/05: renombrar menu SSR a PID-Autotune y ordenar CFG Reloj/WiFi/PID-Autotune/Tiempo, actualizar TODOS los mockups del README y guia de modos. Al terminar cargar al ESP32, que sigue conectado: orden explicita vigente para 1.9.2, sin PARAR ni alterar ajustes.

Carga USB 1.9.2 ejecutada el 2026-12-05 por esa orden: hashes verificados, CALENTANDO 28 C/10 h y contador 0 ms antes/despues, sensor/RTC/NVS/WDT OK, WiFi0. HISTERESIS sin calibrar; sin PARAR/INICIO/autotune ni borrado de NVS. Navegacion LCD fisica no comprobada. Futuras cargas requieren otra orden.

Desde 1.9.3, PID-Autotune no muestra prefijo Modo ni asterisco: PI/PID Sin Calibrar sin parametros disponibles; Sin Guardar con parametros disponibles y modo/resultado pendiente; Calibrado solo confirmado. Histeresis pendiente se abrevia HIST. Sin Guardar para entrar en 19 columnas. Selector Histeresis/PI/PID. README publico describe uso actual; historial en releases/PRUEBAS, compilacion y compatibilidad en docs/REFERENCIA_TECNICA.md. La orden posterior "subilo/release y al esp32" autorizo y completo la carga USB 1.9.3: CALENTANDO 28 C/10 h, contador 0 ms antes/despues, sensor/RTC/NVS/WDT y WiFi OK. Sin PARAR/INICIO/autotune, cambios de ajustes ni borrado de NVS. Futuras cargas requieren otra orden.

Entrega 1.9.4: FIN grande al completar manual/ultimo paso, solo visual. Por orden "cargalo en el esp32" se cargo por USB el 2026-12-06. Antes/despues FINALIZADO, T23 C/10 h, contador 36000000 ms y restante0; sensor/RTC/NVS/WDT/WiFi OK. SSR OFF. Done restaurado abrio cooldown y luego ventilador OFF/cooldown0 por telemetria, sin enviar PARAR ni modificar ajustes. No genera un FIN nuevo por reinicio. Futuras cargas requieren otra orden.


Desde 1.9.5, ERROR SISTEMA admite RESET local con watchdog, tarea de entradas,
NVS, sensor fresco/estable por debajo de 83 C y reserva de control frente a OTA.
Guardar/releer Idle antes de liberar el bloqueo. Mantener salidas OFF y exigir
nuevo INICIO. ERROR MEMORIA permanece bloqueado. Los avisos de falla y /estado
incluyen diagnóstico disponible, sin credenciales y sin persistir nueva metadata.
El horno real se integró según el usuario. La instalación de 1.9.5 la hace el
usuario por OTA. Las vistas previas y enlaces al usuario deben usar la red local.


Desde 1.9.6 el LCD se resincroniza 300 ms después del primer ON del ventilador
y del primer ON de la resistencia de cada ciclo/ensayo. Flancos cercanos se
agrupan. Secuencia HD44780 en transacciones acotadas al PCF8574, restaura CGRAM
y redibuja. No usar lcd.init() en marcha por su espera de más de un segundo.
No reiniciar Wire, RTC ni ESP32. No cambia control, persistencia ni salidas.
La eficacia contra los caracteres aleatorios queda pendiente en el horno real.

Desde 1.9.8, /pantalla autorizado y fresco solicita la recuperacion del LCD en el loop propietario. La respuesta confirma la solicitud y la cola de avisos informa exito de I2C o fallo. Se admite en ciclo, falla y autotune, incluso si NVS fallo. Durante OTA se rechaza. Sin reiniciar ESP32, RTC, fase ni ensayo. El usuario reporto ERROR SENSOR durante autotune y pidio evaluar los limites; se conservan.

Desde 1.9.9, Telegram informa causa y medicion de SIN ESTABILIDAD. /estado muestra los cuatro periodos y amplitudes evaluados. Datos solo RAM; limites de autotune intactos.

Desde 1.9.10 tambien resincronizar el LCD 300 ms despues de detener/finalizar un ciclo o ensayo y al apagar el ventilador (incluido fin de cooldown). Agrupar eventos cercanos. Observar las salidas ordenadas junto a driveOutputs, sin tratar pulsos SSR como parada.
