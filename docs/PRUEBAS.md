# Pruebas del proyecto

## Ejecutado localmente el 2026-11-28

- ZIP original: SHA-256 `f53633a39d65544ea2df28fe650607c0216d4fededddbd2dbc69eecd2f6cfdc5`, coincide.
- Cinco suites originales antes de modificar: 29 PASS con g++ C++17,
  `-Wall -Wextra -Werror`, pthread donde corresponde.
- Compilacion baseline v1.4.8: 1.271.867 bytes de programa; RAM estatica 55.696 bytes.
  Baseline versionado con claves extraidas a Secrets.h y log de clave retirado; sin
  cambios de logica. ZIP original intacto, exclusivamente local.
- `make setup` ejecutado dos veces con exito y versiones identicas; bibliotecas
  aisladas del sketchbook general. No se instalo otro core ni se actualizo a ESP32 4.x.
- `make test`: seis suites, 40 PASS. Control termico, lockout, primer cruce,
  cambios durante marcha, extension/reduccion de horas, Done, sensor/stale/reset,
  rollover, recuperacion sin sumar apagon, LCD diferencial, foco/edicion/timeout,
  confirmacion local, estado WiFi/AP, STA retry, Telegram privado/frescura/int64_t,
  y exclusion OTA/start con 100.000 intentos por hilo.
- Nueva suite NVS: prioridad cycle/debug/legado/defaults, ambos legados coexistiendo,
  limites historicos, todas las fases, fallas enclavadas, checksum/magic/tamano/
  limites corruptos, claves vacias, sin fallback, segundo arranque e idempotencia.
  Cortes simulados antes/despues de escribir, escritura corta, lectura corrupta y
  falso exito de escritura. Politica de reset/watchdog no se omite al migrar.
  Es un doble de Preferences en PC, no prueba de atomicidad fisica de NVS.
- `make build`: compilacion ESP32 real. CLI 1.5.1; core esp32:esp32 3.3.12;
  FQBN `esp32:esp32:esp32:PartitionScheme=min_spiffs`; dependencias en toolchain.lock.
  Programa: 1.272.939 bytes segun linker. Aplicacion real `build/Horno.ino.bin`:
  **1.273.088 bytes / 1.966.080 = 64,75 %** del slot. RAM estatica 55.696 /
  327.680 bytes (16,997 %); quedan 271.984 bytes segun resumen del compilador.
- Tabla binaria compilada comprobada: app0 offset 0x10000, app1 0x1F0000,
  ambos tamano 0x1E0000; SPIFFS 128 KiB. No se modificaron particiones fisicas.
- LCD de markub3327 commit `0d5fcee8aa5d89b276e8f3c77ca3c7983ac5d7c6` elegido
  por el compilador. Metadata `architectures=all` genera advertencia del CLI;
  se conservo sin parchear. La compilacion termina correctamente.
- WiFiManager 2.0.17 revisado: callback del servidor antes del registro de rutas;
  WebServer del core conserva el primer handler que coincide. Se mantienen bloqueos
  /update HTTP_ANY y /u HTTP_POST con callback de upload vacio. Falta prueba HTTP fisica.
- Scripts Bash comprobados con `bash -n`; Python con `py_compile`; `git diff --check`.
- Auditoria de secretos: gitleaks 8.30.1 oficial descargado con checksum verificado,
  mas comprobacion de claves locales conocidas, patrones, archivos, indice e historial
  completo con `make secrets`. No publicar logs, fuentes privadas ni binarios.
- Descubrimiento USB/mDNS real: CP2102 en /dev/ttyUSB0 y enlace estable
  `/dev/serial/by-id/usb-Silicon_Labs_CP2102_USB_to_UART_Bridge_Controller_0001-if00-port0`.
  El usuario agrego pablo a dialout; comprobado acceso lectura/escritura con `sg dialout`
  sin abrir el puerto en esa comprobacion inicial. Host horno-esp32.local resuelve
  por mDNS; no fijar su IP.

## Carga USB y arranque ejecutados por orden del usuario el 2026-11-28

- Identificado ESP32-D0WD-V3 revision 3.1, cristal 40 MHz y flash fisica 4 MB.
- Leida la tabla instalada antes de escribir: coincide exactamente con la compilada.
  NVS en 0x9000/0x5000, app0/app1 de 0x1E0000 bytes. No se leyeron ni publicaron
  credenciales ni volcados completos de flash.
- `sg dialout -c 'make usb PORT=/dev/serial/by-id/usb-Silicon_Labs_CP2102_USB_to_UART_Bridge_Controller_0001-if00-port0'`:
  compilacion y carga correctas; esptool verifico hashes de bootloader, particiones,
  boot_app0 y aplicacion. La region NVS no fue borrada ni sobrescrita por el cargador.
- Captura serie a 115200 tras carga y nuevo reset EN/RTS: banner HORNO v1.5.0,
  fuente canonica 0, PARADO, temperatura objetivo 60 C, duracion 8 h, contador 0 ms;
  motivo reset 1. Lecturas reales del sensor aproximadamente 30.25-30.31 C.
- Estado serie: sensorOK=1, RTC=1, NVS=1, WDT=1; WiFi se reconecto con IP LAN y
  ArduinoOTA se anuncio. Telegram getUpdates respondio HTTP 200 sin mensajes pendientes.
  No se enviaron ordenes al bot ni se inicio un ciclo para esta comprobacion.
- Los registros serie crudos se conservan exclusivamente en .local/ ignorado por Git,
  con permisos privados. La documentacion contiene solo el resumen saneado.

No se ejecuto OTA ni ensayo termico, de rele/contactos, potencia o corte de alimentacion.
El nivel OFF del GPIO procede de la inicializacion del firmware; no se midieron contactos
fisicos. El segundo arranque confirma la lectura del registro canonico, pero no valida
cada camino de migracion en hardware ni demuestra atomicidad ante cortes reales.

## Antecedentes reportados por el usuario

En versiones previas: LCD a 3.3 V, RTC, DS18B20 responde a temperatura, encoder rapido
y ambos sentidos, WiFi/OTA Windows, reset local de falla, Telegram con ID correcto y
respuesta HTTP, rele ON con objetivo 40 °C y ambiente ~25 °C, fin de ciclo observado,
y reconexion WiFi tras update. No equivalen a validacion completa de v1.4.8 ni 1.5.0.

## Banco pendiente — ejecutar con cargas de 220 V desconectadas

- [x] Confirmar flash fisica 4 MB y particiones actuales antes de primera carga.
- [x] Carga USB Linux explicita, hashes verificados y banner serie 1.5.0; queda PARADO.
- [ ] Comprobar OFF fisico del rele al boot/reset.
- [x] Segundo arranque lee cycle valido: PARADO, 60 C, 8 h, contador 0 ms.
- [ ] Verificar ajustes/fase/contador migrados, legados intactos y segundo arranque.
- [ ] OTA Linux inactivo: conserva ajustes y NVS WiFi/token/chat; clave incorrecta e
      interrupcion no alteran NVS. Rechazo OTA en ciclo activo sin detenerlo;
      inicio rechazado durante transferencia y progreso LCD con salida OFF.
- [ ] Rutas /update y /u rechazadas en portal; portal manual, timeout/cierre y retorno STA.
- [ ] A ambiente ~25 °C iniciar a 35/40 °C, esperar 10 s y comprobar ON fisico.
      Bajar a 20 °C: OFF inmediato; subir: nuevo lockout de 10 s.
      Probar histeresis tocando sensor y contador al primer cruce.
- [ ] Corte en Preheat y Running: conserva ajustes/contador, no suma apagon, retoma segun
      causa de reset y espera sensor/protecciones. Repetir despues de migrar.
- [ ] Desconexion sensor, lectura stale y RESET local fresco <83 °C, sin inicio automatico.
      Sobretemperatura por test nativo/metodo seguro; no energizar cargas para provocarla.
- [ ] Fin de ciclo con rele OFF, aviso y parametros conservados; nuevo inicio explicito.
      Reducir/aumentar horas y editar temperatura durante marcha sin reiniciar contador.
- [ ] Router desconectado/reconectado: ciclo intacto, STA/bot recuperados y LAN real LCD.
- [ ] Bot: estado/ajustes/inicio/parada, respuestas y aviso de fin; rechazar terceros,
      grupos y mensajes antiguos. RESET y portal siguen exclusivamente locales.
- [ ] Antes de conectar 220 V: driver/polaridad/OFF fisico durante reset, contactos NO
      dimensionados, fusible, termostato independiente, gabinete, tierra y ventilacion.
      Sin uso desatendido/arranque remoto con potencia hasta validar protecciones.

Registrar fecha, firmware, resultado y observaciones al ejecutar cada ensayo. No marcar
casillas basandose en pruebas nativas ni antecedentes de otras versiones.

## Revision 1.5.1 — recuperacion y reporte de ajustes

El usuario informo que, antes de la primera carga USB, la temperatura elegida no era
60 C y al actualizar aparecio 60 C. El log disponible contiene solo el segundo arranque,
con cycle a 60 C/8 h; no se capturo el registro previo ni la fuente del primer arranque.
Por eso NO esta demostrada la conservacion de su ajuste anterior ni la causa de esa
regresion. La afirmacion anterior de conservacion de todos los ajustes se corrige:
solo se verificaron esos valores de arranque y la reconexion WiFi/Telegram.

Contexto confirmado: proyecto personal en banco, sin horno conectado. El usuario
configura 33 C e inicia el ciclo en 1.5.0. Durante la preparacion inicial no se
reinicio, flasheo ni abrio USB, para no interrumpir su prueba. La orden posterior
de carga y su resultado fisico se registran abajo.

- Corregida una incompatibilidad concreta de 1.5.0: ESP_RST_SW bloqueaba una fase
  activa, aunque ArduinoOTA utiliza ese reset al terminar una actualizacion.
  1.5.1 permite la recuperacion tras reset software, ademas de POWERON/BROWNOUT/EXT.
  Watchdog/panic y causas desconocidas siguen bloqueando una fase activa.
- Corregida la suma parcial de tiempo de arranque antes de la primera lectura valida:
  ese primer tick conserva el contador guardado y el siguiente vuelve a acumular.
- Prueba nativa a 33 C y 7 h con fase Preheat/Running y tiempo no redondo: preserva
  fase, ajustes, transcurrido y restante tras corte o reinicio de firmware; sensor
  fresco y lockout siguen siendo necesarios para solicitar ON.
- Nuevos logs: existencia de cycle/record-debug/record antes de restaurar, uso explicito
  de defaults si no hay ninguno, y telemetria de ajustes/transcurrido/restante.
- No se modifica el formato Record, namespace ni claves. No se vuelve a importar
  un legado sobre cycle valido ni se hardcodea 33 C como ajuste inicial.
- En un corte/reset abrupto se recupera el ultimo checkpoint escrito, hasta 30 s antes.
  No se validaron todavia en hardware los nuevos caminos de recuperacion.

Validacion de 1.5.1: `make test` termino con 41 PASS; `make build` compilo para
el FQBN fijado. Programa segun linker 1.273.319 bytes; aplicacion binaria 1.273.472 /
1.966.080 bytes (64,77 % del slot). RAM estatica 55.696 bytes. No se cargo esta
revision al ESP32 en esa etapa; la carga fisica posterior se registra en la seccion
siguiente. El caso Running con tiempo distinto de cero sigue siendo nativo.
OTA sigue limitado a reposo en esta revision: permitir una actualizacion activa
requiere coordinar checkpoint y pausa de control antes de la transferencia, no
basta con eliminar OtaGate. Esta revision modifica la recuperacion del registro,
sin abrir una segunda via de actualizacion durante marcha.

## Carga y recuperacion fisica 1.5.1 el 2026-11-28

Por nueva orden expresa del usuario se reviso el estado y se cargo 1.5.1 por USB,
con el ciclo de banco activo y sin horno conectado. No se envio PARAR ni se cambiaron
setpoints para preparar la carga.

- Revision previa: 41 PASS nativos, compilacion ESP32 y tabla/slot correctos; auditoria
  de archivos, indice e historial completo sin secretos detectados.
- Captura previa sin reset: CALENTANDO, sensor alrededor de 30.38 C; dos checkpoints
  confirmaron `T=33 H=8 transcurrido=0 ms` en NVS.
- Arduino CLI oficial y receta fijada del core. Se cambio solo la accion posterior
  a `no-reset` para abrir primero el monitor y capturar el primer arranque con EN/RTS;
  no se alteraron offsets, particiones, erase ni datos NVS. Esptool verifico hashes.
  El flasher del core reutilizo referencias para bootloader/tabla sin cambios.
- Banner HORNO v1.5.1. Fuente canonica 0, CALENTANDO, 33 C, 8 h, contador 0 ms.
  Comparacion automatica del ultimo checkpoint previo con el registro restaurado:
  fase, temperatura, horas y contador identicos. Restante mostrado por telemetria:
  28.800.000 ms (8 h).
- Claves presentes reportadas: cycle=1, record-debug=0, record=1. El canonico valido
  tuvo prioridad y no se volvio a importar record. No se leyo el contenido del legado.
- sensorOK=1, RTC=1, NVS=1, WDT=1; reconexion WiFi, Telegram polling HTTP 200 y envio
  de aviso confirmado por HTTP. Salida solicitada OFF durante el lockout y ON despues
  de 10 s con temperatura inferior al objetivo. No se midieron contactos fisicos.
- Al final hubo una orden LOCAL posterior al arranque: `Action::Temp`, valor 32,
  aceptada y persistida. Se mantuvo esa nueva edicion del usuario; no se forzo 33 C.
- Logs completos privados en .local/ ignorado por Git. No se publicaron credenciales,
  direcciones identificadoras del dispositivo ni capturas crudas.

Este ensayo valida recuperacion de PRECALENTAMIENTO activo con contador cero. No
valida todavia Running con tiempo distinto de cero ni un corte real de alimentacion;
esos casos siguen cubiertos por pruebas nativas y pendientes de ensayo fisico.

## Revision 1.5.2 — CONFIG, reloj RTC e icono WiFi

- Icono conectado: bitmap exacto aportado por el usuario, CGRAM 1, escrito una vez
  al inicializar; `-` desconectado y `A` AP siguen diferenciados. Refresco diferencial.
- CONFIG reemplaza WiFi en la principal y desplaza tres filas: Temperatura, Duracion,
  WiFi, Reloj RTC, Estado, Volver y Version al final desde cfg::VERSION. No abre AP
  por entrar. Conserva los ajustes rapidos de temperatura/horas en la principal.
- Reloj local H:MM de 24 horas en la esquina inferior derecha; sin cero inicial en
  la hora. Fecha/hora editables en CONFIG > Reloj RTC, con Guardar/Volver y timeout.
  Se mantienen RESET SENSOR y fallas legibles; RTC invalido muestra --:--.
- RTC sigue UTC; interfaz UTC-3. Calendario validado, ajuste DS3231 releido y modo
  manual guardado en `horno/rtc-manual` para que NTP no lo deshaga. NTP del sistema
  sigue activo para TLS/Telegram. Action::SetClock es exclusivamente local.
- `make test`: 51 PASS, incluidos bitmap, estados WiFi, scroll/version, navegacion,
  edicion/cancelacion, calendario/bisiestos, 2038, UTC/local, formato y politica NTP.
- `make build`: programa 1.276.799 bytes; aplicacion 1.276.944 / 1.966.080 bytes
  (64,95 %). RAM estatica 55.728 bytes. FQBN y dependencias fijadas sin cambios.
- No se modifica Record ni se usa RTC para contar tiempo del ciclo. Las nuevas
  pruebas de edicion/guardado desde menu son nativas; no prueban pulsaciones fisicas.

Carga fisica 1.5.2 por USB completada el mismo dia:

- Receta Arduino CLI oficial con final no-reset y monitor abierto antes de EN/RTS.
  Hashes verificados; NVS conservada, sin erase-all. Banner HORNO v1.5.2.
- Captura previa: EN MARCHA, 29 C, 8 h y checkpoint observado 1.080.014 ms.
  Al reset se recupero un checkpoint posterior de 1.110.015 ms (18 min 30 s), sin
  volver a defaults ni reiniciar el contador. Se comprobo fase/ajustes identicos,
  contador sin retroceso respecto del checkpoint capturado y restante consistente.
  Tras arrancar siguio acumulando con millis(), sin sumar transferencia/arranque.
- RTC valido, hora local inicial 17:02, modo automatico previo conservado. Sensor,
  RTC, NVS y watchdog sanos. El editor y bitmap se validaron con LCD nativo; no se
  dispone de captura visual ni se simularon pulsaciones fisicas para ajustar RTC.
- WiFi tuvo un rechazo de autenticacion inicial (razon 202) y luego se recupero
  con la politica de reintento existente. Telegram polling HTTP 200 y avisos con
  confirmacion HTTP. No se borraron ni pidieron credenciales.
- En la captura posterior hubo ordenes locales aceptadas Stop, Start, Stop. Cada
  una se persistio; el Start explicito inicio contador cero como corresponde. No
  fueron acciones del cargador ni una regresion de recuperacion. No se revirtieron.
- Sigue pendiente la prueba fisica de Guardar hora/fecha desde encoder y su retencion
  con bateria; calendario, UTC/local, cancelacion y politica manual/NTP tienen tests.
  Registros completos privados en .local/, excluidos de Git.

## Revision 1.5.3 — CONFIG reducido y retorno por inactividad

- CONFIG contiene solo Reloj RTC, WiFi, Volver y la version al final. Se eliminaron
  paginas/controles duplicados de temperatura, duracion y estado. Temperatura y
  horas se editan en la principal, donde el estado permanece como informacion.
- Toda pantalla secundaria vuelve a la principal a los 5 s sin giro/pulsacion:
  CONFIG, WiFi, reloj y confirmaciones. No se emiten comandos ni se guardan borradores
  por timeout. La actividad renueva el plazo; tolera rollover de millis().
- El portal AP no se cierra por volver de pantalla: mantiene sus 5 min independientes.
  La edicion de temperatura/horas en la propia principal conserva su timeout de 30 s.
- `make test`: 55 PASS, incluidos limite antes/despues de 5 s, actividad/rollover,
  descarte de reloj, portal abierto, cancelacion de parada y menu/version reducidos.
- `make build`: programa 1.276.007 bytes; aplicacion 1.276.160 / 1.966.080 (64,91 %).
  RAM estatica 55.720 bytes. Sin cambios de toolchain, NVS, reloj UTC/local ni control.

Carga USB 1.5.3 completada: hashes verificados y banner correcto. Comparacion del
checkpoint previo con la restauracion: CALENTANDO, 35 C, 8 h y 0 ms identicos; no
se enviaron ordenes de parada ni se cambiaron ajustes para cargar. Sensor/RTC/NVS/
watchdog sanos, WiFi reconectado, Telegram polling HTTP 200 y aviso confirmado.
Salida solicitada ON tras lockout con sensor ~30.5 C, sin medicion de contactos.
Los ensayos de menu/timeout son nativos; la carga y recuperacion son fisicas por USB.
Logs crudos exclusivamente locales, sin publicarlos.

## Revision 1.5.4 — distribucion de CONFIG y modos de tiempo

- CONFIG sin titulo: Reloj RTC fila 1, WiFi fila 2, Tiempo a la izquierda de fila 3,
  Volver a la derecha de fila 3 y version fija en fila 4. Icono WiFi en columna 19
  (ultima), sin dejar el guion previo duplicado. Mantiene timeout de 5 s.
- Tiempo ofrece Transcurrido, Cuenta regresiva y Hora de fin. Marca modo actual con
  asterisco y guarda solo al pulsar; Volver/timeout no guardan. Preferencia uint8_t
  en `horno/time-view`, default transcurrido, con escritura/lectura verificadas.
- `Pas:` conserva formato anterior; `Res:` satura a cero y redondea al minuto superior.
  `Fin:` usa RTC local mas restante solo EN MARCHA con RTC valido. F+N identifica
  dias posteriores. Precalentamiento/parado/finalizado/falla o RTC invalido: --:--.
  No cambia el contador, la fase, los setpoints ni el formato Record.
- `make test`: 61 PASS. Casos nuevos: layout/cursor/columnas, preferencia/confirmacion/
  cancelacion, countdown y limites, fin a medianoche/anio y hasta 99 h, UTC/local,
  corrupcion de preferencia y fallas de escritura/lectura. Suites previas conservadas.
- Compilacion real: programa 1.276.855 bytes; aplicacion 1.277.008 / 1.966.080 bytes
  (64,95 %), RAM estatica 55.712 bytes. FQBN y dependencias fijadas sin cambios.
- Telegram conserva su teclado de botones. Se revisaron las fuentes oficiales
  https://core.telegram.org/bots/api#keyboardbutton y https://core.telegram.org/bots/widgets:
  no hay sliders nativos en ese teclado; Mini Apps/widgets requieren otra interfaz
  e integracion. No se modifico el receptor ni se agrego infraestructura web.

Carga USB 1.5.4 completada: hashes verificados, banner correcto y modo de tiempo
inicial 0 (transcurrido), compatible con la instalacion anterior sin preferencia.
Comparacion antes/despues identica: CALENTANDO, 32 C, 8 h y 0 ms. Sensor, RTC, NVS y
watchdog sanos. WiFi reconecto; el primer aviso Telegram fallo y una captura posterior
confirmo polling HTTP 200 repetido. No se asume entrega del aviso sin confirmacion.
Los ensayos de layout y preferencias son nativos; no se simularon pulsaciones fisicas
ni se altero la preferencia del usuario para probar. Logs completos privados en .local/.

## Revision 1.5.5 — version corta y texto completo del modo de tiempo

- CONFIG: v<cfg::VERSION> alineada a la derecha de fila 3, [Volver] en fila 4.
  La version deja de llevar la palabra Version; Tiempo conserva su lugar izquierdo.
- Selector renombrado a Hora de finalizacion (20 columnas ASCII). Cursor LCD
  subrayado para seleccionar sin sustituir letras ni ocupar una columna extra.
  Abre en la preferencia actual; seleccion/confirmacion/Volver/timeout se conservan.
- `make test`: 61 PASS. Casos de layout, version dinamica, ultima letra visible y
  cursor se adaptaron; sigue la cobertura de modos, almacenamiento y temporizacion.
- Compilacion: programa 1.276.863 bytes; aplicacion 1.277.008 / 1.966.080 (64,95 %),
  RAM estatica 55.712 bytes. Solo presentacion/version; sin cambios del control ni NVS.

Carga USB 1.5.5 con hashes verificados y banner correcto. Restauracion comparada con
checkpoint previo: CALENTANDO, 32 C, 8 h, 0 ms identicos. RTC/sensor/NVS/watchdog sanos;
WiFi conectado y Telegram polling HTTP 200, envio de aviso confirmado por HTTP.
Despues del arranque hubo una edicion local a 28 C: paso a EN MARCHA al estar la
lectura por encima del nuevo objetivo, con contador avanzando. No se revirtio esa
edicion ni se atribuye el cambio de fase a la carga. Logs completos solo en .local/.

## Version 1.6.0 — 2026-11-30 — verificacion en PC

El ESP32 no esta conectado a este Debian. No se ejecuto carga, reset, monitor
serie ni ensayo fisico para esta entrega. Los resultados siguientes son nativos
con dobles de Preferences/LCD, y una compilacion real para el ESP32 fijado.

- [x] Suite original reproducida antes de modificar el control.
- [x] `make test`: diez ejecutables C++, 76 grupos PASS. Incluye las suites previas,
      biblioteca, ejecucion combinada, migracion y recorridos reales del codigo Display.
- [x] `node --test tests/mockup.test.cjs`: once pruebas del prototipo HTML.
- [x] AddressSanitizer y UndefinedBehaviorSanitizer en test_programs y test_program_display,
      sin hallazgos, incluyendo insercion/quita de pasos, borrado y nuevos recorridos.
- [x] MAN y sus editores/ayuda/ejecucion: 20 s; CFG: 5 s; foco de origen conservado,
      borradores sin acciones al vencer. Chrome tambien comprobo los timeouts reales.
- [x] Encoder nativo: crear A=80 C/2 h, B=50 C/3 h, C=60 C/4 h; guardar A-B-A-C,
      insertar/quitar en borrador, seleccionar e iniciar. Cambios no emitidos hasta Guardar.
- [x] A-B-A-C completo: espera pasiva 80->50 C sin contar, repeticion de A congelada
      aunque cambie la biblioteca, 11 h de mantenimiento, Done y reinicio explicito.
- [x] Registros little endian: biblioteca 940 bytes y ejecucion 320 bytes; checksum
      detecta alteracion en cada byte. Limites, referencias, campos fuera de longitud,
      falsos exitos, escrituras cortas y lecturas de verificacion distintas rechazados.
- [x] Prioridad v2/cycle/debug/legado/defaults, promocion idempotente a manual conservando
      33 C, fase, horas, contador y fallas. Canonico corrupto nunca rescata datos obsoletos.
- [x] Corte simulado antes/durante/despues de transicion: nunca mezcla indice/contador;
      snapshot anterior puede repetir tiempo no confirmado, escritura incompleta bloquea.
- [x] Recuperacion Running con sensor frio conserva contador; espera recuperada reevalua
      subir/bajar desde lectura fresca; primer tick no suma arranque. Rollover probado.
- [x] Watchdog/panic bloquean por fase guardada, incluso si restore termina la duracion
      o la migracion de record historico lo deja parado; reinicio software permitido.
- [x] Stale, sobretemperatura y RESET local permanecen enclavados/seguros entre pasos.
      Acciones locales rechazadas por lista positiva remota; autorizacion Telegram,
      reintento STA y carreras de OtaGate conservan sus suites previas.
- [x] Fin global visible solo contando el ultimo paso con RTC valido; 1980 h de total
      representadas en 64 bits sin desborde. No se predice calentamiento/enfriamiento.
- [x] `make build`: ESP32 3.3.12 y FQBN/lock sin cambios; ambos slots de 1966080 bytes
      verificados. Aplicacion OTA 1288992 bytes (65,56 %); RAM estatica 57192 bytes,
      quedan 270488 bytes antes de asignaciones dinamicas. Version 1.6.0 sincronizada.
- [x] `make secrets`: claves locales conocidas, patrones, indice e historial completo
      revisados con gitleaks; sin hallazgos. Publicacion solo de fuentes.

El LCD de caracteres usa nombres en mayusculas en las ayudas; no ofrece el video
invertido que muestra el prototipo HTML. No se agregaron perifericos ni cambios de GPIO.

Pendiente con hardware, solo bajo orden explicita de carga/prueba:

- [ ] Cargar 1.6.0 desde el otro equipo, con Horno/Secrets.h privado y toolchain del lock.
- [ ] Verificar LCD/encoder reales, cuatro filas de ayuda, editores y menus con 20/5 s.
- [ ] Confirmar persistencia de biblioteca y fase/paso/contador reales ante reset autorizado.
- [ ] Ensayar subidas/bajadas termicas y salida compartida cuando corresponda al montaje.
- [ ] Medir latencia/ocupacion NVS con biblioteca completa y checkpoints frente a sensor/WDT.
- [ ] Confirmar Telegram y bloqueo OTA durante todo el combinado, incluida espera de bajada.

No se adjuntan binarios ni secretos a la release. El firmware <=1.5.5 desconoce
run-v2: no degradar sin preparar explicitamente registros compatibles inactivos.

## Version 1.6.1 — 2026-11-30 — ayudas e integracion en main

Entrega solicitada por el usuario: integrar `feature/programas-combinados` en
`main`, conservar los textos exportados a Horno/HelpText.h y publicar nueva release.
El ESP32 sigue sin estar conectado a este Debian; no se ejecuto carga, reset,
monitor serie ni prueba fisica.

- [x] Suite anterior reproducida en un worktree aislado, antes de cambiar fuentes:
      diez ejecutables C++, 76 grupos PASS. Con la ayuda subida, la unica asercion
      desactualizada esperaba el encabezado anterior; se actualizo al nuevo texto.
- [x] Ayudas recibidas conservadas: 32 filas de Programas y 26 de CFG, ASCII y ancho
      maximo de 20 caracteres. Mismos timeouts y desplazamiento de cuatro filas.
- [x] `make test`: diez ejecutables y 76 grupos PASS con los textos nuevos.
- [x] `node --test tests/mockup.test.cjs tests/help-editor.test.cjs`: 17 pruebas PASS.
- [x] Mockup sincronizado con los mismos textos y saltos del firmware; version 1.6.1
      visible. Chrome verifica igualdad de ambas ayudas, editor, tema recordado,
      borrador conservado al recargar y movil de 390 px sin desborde ni errores JS.
      Pruebas con perfil aislado: no se modifica la memoria del navegador del usuario.
- [x] `make build` con el lock vigente: aplicacion OTA 1289328 / 1966080 bytes
      (65,58 %), ambos slots verificados. RAM estatica 57192 bytes; 270488 libres
      antes de asignaciones dinamicas. Version.h y encabezado del INO sincronizados.
- [x] Mockups del README actualizados a 1.6.1 desde el renderizador C++ con LCD doble;
      captura del editor con textos predeterminados nuevos. No son pruebas fisicas.
- [x] `make secrets`: archivos e indice, claves locales conocidas e historial completo
      con gitleaks, sin hallazgos antes de publicar.

Se conservan NVS, biblioteca, registros, control, protecciones, GPIO y credenciales.
Siguen pendientes las comprobaciones fisicas de la seccion 1.6.0; la carga desde el
otro equipo debera usar ahora el tag v1.6.1 completo y Secrets.h privado vigente.

## Version 1.7.0 — 2026-11-30 — Telegram y nombres de programas

Etapa aislada en `feature/programas-telegram`, desde main 1.6.1, por orden del
usuario. Main conserva 1.6.1. El ESP32 no esta conectado a este Debian: no hubo
carga, reset, monitor serie ni mensajes de prueba al bot real.

- [x] Antes de modificar: 76 grupos C++ y 17 pruebas JavaScript de 1.6.1 aprobados.
- [x] `make test`: once ejecutables y **85 grupos PASS**. La nueva suite comprueba
      asistentes/atajos, guardado explicito, seleccion sin inicio, cancelacion y
      timeout 5 min, rollover, orden Detener prioritaria y nombre Iniciar sin arranque.
- [x] Nombres ASCII 0-8, tildes/eñes, UTF-8 incompleto, simbolos y controles, NUL y
      relleno invalidos; guardas de buffer intactas. Secuencias de 20 pasos aceptadas
      y 21 rechazadas, sin modificar parcialmente el borrador.
- [x] Validacion comun de encoder/Telegram: revision obsoleta rechazada, letras en uso
      y programa seleccionado protegidos, edicion activa conserva pasos congelados,
      nombre conservado al editar secuencia local y lista positiva remota explicita.
- [x] Migracion library-v1 (940 bytes) a library-v2 (1020), misma revision/letras/pasos
      y nombres vacios; guardado/relectura, idempotencia y prioridad por existencia.
      Corrupcion, escritura parcial/fallida y falsa confirmacion no habilitan fallback.
      Un fallo no expone la candidata parcialmente decodificada al LCD/red.
      run-v2 sigue en 320 bytes y conserva sus pruebas anteriores.
- [x] LCD nativo: nombre de ocho letras y veinte pasos en lista, entrada, revision y
      ejecucion; todas las longitudes 0-8 con 0/1/20 pasos entran en ancho 19/20.
      Se conserva el nombre y se abrevia pasos a p. solo cuando hace falta.
- [x] AddressSanitizer y UndefinedBehaviorSanitizer en test_telegram_programs y
      test_program_display, sin hallazgos.
- [x] JSON de los ocho teclados del asistente validado; cada uno entra en su buffer
      y conserva Detener. Mensajes y payloads acotados; espera de red solo en su tarea.
- [x] `node --test tests/mockup.test.cjs tests/help-editor.test.cjs`: **18 pruebas**.
      Compatibilidad con memorias de navegador anteriores sin nombres, normalizacion,
      persistencia y pantallas de veinte columnas.
- [x] Chrome aislado: panel de nombre, vista previa de saneado, botones, nombre completo
      en lista/entrada con veinte pasos, recarga conserva nombre/secuencia, Enter en
      entrada de texto no pulsa el encoder, movil 390 px sin desborde y editor de
      ayudas operativo, sin errores JavaScript. No se modifica el navegador del usuario.
- [x] `make build`, toolchain/FQBN/particiones del lock: aplicacion OTA
      **1297824 / 1966080 bytes (66,01%)**; RAM estatica **60880 bytes**, quedan
      **266800 bytes** antes de asignaciones dinamicas. Ambos slots OTA verificados.
      Version.h, encabezado del INO y version del mockup sincronizados a 1.7.0.
- [x] `make secrets`: archivos, indice y valores de claves locales conocidos, mas
      historial completo con gitleaks; sin hallazgos antes de publicar.
- [x] Buffers grandes de red fuera del stack. El objeto compilado fija 2144 bytes
      de marco para la tarea de red (entry 0x860), con stack reservado de 12288.
      Esto no mide el maximo anidado de TLS ni reemplaza su comprobacion fisica.

Pendiente en el equipo, bajo orden de carga/prueba:

- [ ] Cargar v1.7.0 completo con Secrets.h vigente, conservando NVS y fase/contador.
- [ ] Telegram real: asistentes, teclados, confirmaciones, nombres de ocho letras,
      rechazos de chat/fecha y reconexion; confirmar entrega de respuestas.
- [ ] Migracion NVS real, corte/reset autorizado y recuperacion de la biblioteca
      y ciclo activo; sin borrar v1 ni credenciales.
- [ ] Edicion simultanea por encoder/bot y edicion durante ciclo; bloqueo de inicio
      ante OTA y conservacion de los pasos congelados.
- [ ] LCD/encoder fisicos: nombre completo, abreviatura y cuatro filas sin desborde.
- [ ] Heap/stack maximos durante TLS, watchdog y latencia NVS, junto a las pruebas
      termicas y de rele pendientes anteriores.

Firmware <=1.6.1 desconoce library-v2; una degradacion requiere preparar datos
compatibles explicitamente. Las pruebas de PC no autorizan una carga ni sustituyen
las comprobaciones fisicas pendientes.

## Version 1.7.1 — 2026-12-01 — Principal clara y selector PRG

Se mantiene aislada en `feature/programas-telegram`; main conserva 1.6.1.
Se adopta por orden del usuario la principal de dos columnas y PRG en lugar
de MAN. El ESP32 no esta conectado a este Debian: verificaciones de PC.

- [x] Antes de modificar: `make test` completo y 18 pruebas JavaScript de 1.7.0.
- [x] `make test`: once ejecutables C++ aprobados, incluidas migracion,
      corrupcion/prioridades, control termico, autorizacion Telegram y carreras OTA.
- [x] UI nativa: edicion Obj/Dur en columnas 16–17 sin cambiar limites ni contador,
      LCD diferencial, WiFi/CGRAM, RTC, Pas/Res/Fin y fallas completas conservados.
- [x] PRG enumera solo programas guardados, incluye posiciones no consecutivas,
      nombre de ocho caracteres y total de 1980 h; revision con titulo/total/pasos.
      Elegir deja Idle sin arrancar; INICIO explicito cambia PRG a Pxx en marcha.
- [x] Revisión/Volver y timeout de 20 s no seleccionan ni escriben. El foco vuelve
      a PRG y al reabrir se enfoca el seleccionado. Volver a manual recupera ajustes.
      Durante marcha solo se ofrece Ejecucion/Biblioteca/Volver en el acceso directo.
- [x] Revision de biblioteca capturada al revisar y conservada en SelectProgram;
      rechazo Changed muestra Revisar programa. La validacion de control no cambia.
- [x] Creacion A/B/C y A-B-A-C, insercion/quita sin guardar, rechazo de guardado,
      borrado con revision actual, veinte pasos y lectura -55 C sin truncar el objetivo.
- [x] AddressSanitizer y UndefinedBehaviorSanitizer sobre test_program_display,
      sin hallazgos.
- [x] `node --test tests/mockup.test.cjs tests/help-editor.test.cjs`: 21 pruebas.
- [x] Chrome headless contra URL LAN: crear A/B/C y A-B-A-C con controles visibles,
      nombrar FRUTAS, elegir desde PRG, revision/cancelacion sin escritura,
      seleccion Idle, inicio P01, Ejecucion y lectura de la ayuda actualizada.
      Vista movil 390 px sin desborde y sin errores JavaScript.
- [x] HelpText.h y ayuda predeterminada del mockup: filas identicas, ASCII y ancho
      maximo 20. Los borradores de ayuda del navegador siguen teniendo prioridad.
- [x] `make build` con toolchain/FQBN del lock y dos slots de 1966080 bytes:
      aplicacion OTA **1298672 / 1966080 bytes (66,05%)**;
      RAM estatica **60888 bytes**, quedan **266792 bytes** antes de asignaciones
      dinamicas. Version.h, encabezado del INO y mockup sincronizados a 1.7.1.
- [x] `make secrets`: archivos/indice, valores de claves locales conocidos e
      historial completo con gitleaks, sin hallazgos antes de publicar.

Mockup de revision servido en `http://192.168.68.117:8136/`, exclusivamente la
carpeta mockup. HTTP 200 verificado; rutas privadas fuera de esa carpeta no se
sirven. La ayuda se lee desde PRG > Biblioteca > Ayuda Programas o en la pestana
Editor de ayudas > Ayuda Programas · PRG. No se modifican esquemas NVS ni control.

Pendiente en el equipo, bajo orden de carga/prueba:

- [ ] Cargar 1.7.1 conservando memoria y fase/contador.
- [ ] Comprobar LCD/encoder fisicos: legibilidad de columnas, selector con varios
      programas, revision desplazable, PRG/Pxx, regreso a manual y timeouts.
- [ ] Repetir las comprobaciones fisicas de control, NVS, red, Telegram y OTA que
      siguen pendientes en las versiones anteriores.

## Version 1.7.2 — 2026-12-02 — Temperatura grande por inactividad

Etapa aislada en `feature/programas-telegram`; main conserva 1.6.1. El usuario
solicita lectura real con dos filas de altura tras 30 s sin actividad del encoder,
y regreso a la principal actual con cualquier giro o pulsacion.

- [x] Antes de modificar: once ejecutables C++ y 21 pruebas JavaScript de 1.7.1.
- [x] `make test`: trece ejecutables aprobados, incluidos control, recuperacion,
      migracion/corrupcion NVS, autorizacion Telegram y carreras OTA anteriores.
- [x] LargeTemperature.h puro: todos los digitos, decimal y signo, limites -55/125 C,
      NaN/infinito rechazados sin escrituras, filas inferiores y terminadores intactos.
      Ningun segmento usa NUL ni CGRAM 1. Seis patrones 2–7 y WiFi 1 creados una vez.
- [x] UI nativa: 29999 ms no activa; 30000 ms activa respetando refresco. Temperatura
      actual cambia diferencialmente; contador/ajustes no cambian por esta vista.
      Primer evento completo de giro/pulsacion solo vuelve con foco conservado;
      el segundo puede editar o abrir confirmacion de parada. Ningun despertar
      emite comandos. La resta unsigned soporta rollover de millis.
- [x] Nuevo ciclo dispone de 30 s completos; los menus conservan su timeout y
      foco. No se tapa un borrador ni una respuesta pendiente. Stop/Done y todas
      las fallas recuperan principal; lectura invalida y OTA tienen prioridad.
- [x] Combinado: paso 20/20, BAJA durante enfriamiento pasivo, objetivo/horas,
      Pas/Res/Fin, RTC invalido y WiFi conectado/desconectado/AP. Fin conserva
      la restriccion de Running del ultimo paso y RTC valido.
- [x] AddressSanitizer y UndefinedBehaviorSanitizer en test_reading_display,
      sin hallazgos.
- [x] `node --test tests/mockup.test.cjs tests/help-editor.test.cjs tests/reading-view.test.cjs`:
      26 pruebas aprobadas. Patrones y tabla de digitos del mockup y C++ identicos.
- [x] Chrome headless, URL LAN: avance de reloj del navegador comprueba entrada
      automatica a 30 s; botones de giro/pulsacion despiertan sin accion. Cuatro
      casos de galeria con 80 celdas, vista movil 390 px sin desborde. Simulador
      completo: elegir/iniciar P01, entrar a lectura, despertar sin parar/abrir menu,
      sobretemperatura simulada recupera principal y salida simulada OFF.
      Sin errores JavaScript y sin modificar memoria del navegador del usuario.
- [x] `make build`, toolchain y dos slots de 1966080 bytes del lock: aplicacion OTA
      **1299856 / 1966080 bytes (66,11%)**; RAM estatica **60888 bytes**, quedan
      **266792 bytes** antes de asignaciones dinamicas. Version runtime, encabezado
      y mockup sincronizados a 1.7.2.
- [x] `make secrets`: archivos/indice, claves locales conocidas e historial completo
      con gitleaks sin hallazgos antes de publicar.

Galeria servida en `http://192.168.68.117:8136/lectura.html`; simulador completo
en la raiz del mismo servidor, exclusivamente carpeta mockup. HTTP 200 comprobado.
Mockups SVG en docs/imagenes/lectura-manual.svg, lectura-programa.svg y
lectura-bajada.svg. Son segmentos dibujables por el LCD, no fotografias ni pruebas
fisicas. El texto y formato de las ayudas se mantienen como en 1.7.1.

Pendiente en el equipo, bajo orden explicita:

- [ ] Cargar 1.7.2 preservando registros, ajustes y fase/contador.
- [ ] Confirmar legibilidad real de los segmentos, decimal/signo y salto entre
      filas, junto al icono WiFi; comprobar el despertar con el encoder fisico.
- [ ] Repetir las pruebas fisicas de control, NVS, Telegram, red y OTA pendientes.

## Version 1.7.3 — 2026-12-02 — Unidad C grande

Por pedido del usuario, la C de la vista de lectura ocupa dos filas y el mismo
ancho de tres columnas que un digito. Se retiran circulo de grados y C pequena.
El decimal se aproxima a sus digitos para centrar el conjunto y conservar el
rango completo dentro de veinte columnas. Etapa aislada en feature/programas-telegram.

- [x] Antes de modificar: trece ejecutables C++ y 26 pruebas JavaScript de 1.7.2.
- [x] `make test` completo: trece ejecutables aprobados; `node --test
      tests/mockup.test.cjs tests/help-editor.test.cjs tests/reading-view.test.cjs`:
      26 pruebas aprobadas. La C coincide en ambas filas, sin caracter C normal
      ni patron de grados; -55.0 y 125.0 entran sin truncar y filas inferiores intactas.
- [x] Cinco patrones CGRAM 2–6; la C reutiliza tres de ellos. WiFi sigue en 1,
      solo inicializado una vez; no se carga CGRAM 7. Tabla C y segmentos iguales
      en mockup y firmware.
- [x] AddressSanitizer/UndefinedBehaviorSanitizer en test_large_temperature,
      sin hallazgos.
- [x] Chrome headless contra la galeria LAN: C de dos filas y ausencia de circulo
      y C pequena; despertar conserva principal. Los cuatro ejemplos entran a
      320 px sin desborde ni errores JavaScript. Mockups SVG actualizados.
- [x] `make build` con lock/particiones: aplicacion OTA
      **1299888 / 1966080 bytes (66,12%)**; RAM estatica **60888 bytes**, quedan
      **266792 bytes** antes de asignaciones dinamicas. Versiones sincronizadas a 1.7.3.
- [x] `make secrets`: archivos/indice, claves locales conocidas e historial completo
      con gitleaks sin hallazgos antes de publicar.

Galeria levantada en `http://192.168.68.117:8136/lectura.html`. No cambia el texto
de ayuda, control, contador, timeout/despertar ni NVS. Pruebas de PC, sin carga
al ESP32. Pendiente, bajo orden explicita: legibilidad del conjunto y C en LCD fisico.

## Version 1.7.4 — 2026-12-02 — c minuscula de segmentos

La unidad de lectura pasa a c minuscula: barra superior a altura de x, mas baja
que la de los digitos, y base alineada. Reutiliza los mismos cinco patrones y
conserva espacio, centrado, decimal, WiFi y datos inferiores.

- [x] Baseline 1.7.3: trece ejecutables C++ y 26 pruebas JavaScript aprobados.
- [x] `make test` completo y las 26 pruebas JavaScript aprobados. El dibujo de c
      minuscula se verifica expresamente en C++/JavaScript y coincide entre ambos.
- [x] Chrome headless, galeria LAN: forma minuscula comprobada en ambas filas,
      despertar normal y cuatro casos a 320 px sin desborde ni errores JavaScript.
- [x] `make build`: aplicacion OTA **1299888 / 1966080 bytes (66,12%)**;
      RAM estatica **60888 bytes**, quedan **266792 bytes** antes de asignaciones
      dinamicas. Toolchain, dos slots y versiones 1.7.4 verificados.
- [x] `make secrets` e historial completo con gitleaks sin hallazgos antes de publicar.

Galeria y tres SVG actualizados. Se mantiene feature/programas-telegram, sin
fusion a main. Sin cambios de control, NVS, ayuda ni comportamiento de la vista.
Pruebas de PC; sin carga al ESP32. Legibilidad fisica pendiente bajo orden explicita.

## Version 1.7.5 — 2026-12-02 — Reiniciar desde Telegram tras fallo de sensor

Esta version interpreto incorrectamente reiniciar como comenzar un ciclo nuevo.
El usuario corrigio esa interpretacion: ver 1.7.6 abajo. En 1.7.5 /reiniciar reconoce
SensorFault recuperado estable y comienza de cero, sin retomar contador ni paso.
Mantiene el enclavamiento inmediato; la propuesta de filtrar fallos durante 5 s
no se implementa en esta entrega. Etapa aislada en feature/programas-telegram.

- [x] Baseline 1.7.4: trece ejecutables C++ y 26 pruebas JavaScript aprobados.
- [x] `make test`: catorce ejecutables C++ aprobados; las 26 pruebas JavaScript
      anteriores siguen pasando. Se mantienen migracion/corrupcion/prioridad,
      control termico, recuperacion, UI y carreras de reserva OTA anteriores.
- [x] Sensor monitoreado mientras esta enclavado: tres conversiones validas <83 C,
      separadas al menos 800 ms y durante 2 s, confirman recuperacion. Invalida,
      vencida o >=83 C reinician la confirmacion. Conversiones rapidas duplicadas
      no habilitan reinicio. Rollover probado. Tras reboot se requieren muestras nuevas.
- [x] Aviso de recuperacion una vez por enclavamiento/arranque, sin auto-start,
      sin repetir por tick ni por cada buena lectura. Perdida/recuperacion posterior
      dentro del mismo enclavamiento no genera tormenta de avisos.
- [x] Reinicio manual/programado: conserva ajustes y pasos, contador cero e indice
      cero; escribe/relee Idle y luego nuevo activo bajo reserva OTA, antes de ON.
      Se conserva el bloqueo OFF->ON de 10 s y el rechazo de ordenes repetidas.
- [x] Ambas escrituras verificadas: fallo, parcial, falsa confirmacion con dato
      anterior y lectura corrupta mantienen OFF con StorageFault. Biblioteca
      modificada, NVS/watchdog no sanos y OTA rechazan antes de reconocer la falla.
- [x] >=85 C promueve SensorFault a Overheat, que sigue exigiendo RESET local.
      Ninguna otra fase/falla admite /reiniciar. Acknowledge y portal siguen fuera
      de la lista positiva remota; solo se agrega RestartSensorCycle.
- [x] Parser exacto /reiniciar o Reiniciar ciclo; se conserva autorizacion por
      chat/remitente int64_t, fecha valida/ventana de 90 s y vencimiento en cola.
      Texto suelto no se ejecuta dentro de un borrador; /reiniciar explicito si.
- [x] AddressSanitizer y UndefinedBehaviorSanitizer en test_sensor_restart,
      sin hallazgos.
- [x] `make build`: aplicacion OTA **1301312 / 1966080 bytes (66,19%)**;
      RAM estatica **60888 bytes**, quedan **266792 bytes** antes de asignaciones
      dinamicas. Toolchain, dos slots y versiones 1.7.5 verificados.
- [x] Aviso de 93 bytes cabe en Notice de 100. Enum/layout de fases, run-v2 y
      biblioteca no cambian. Logs de reinicio y recuperacion no dependen de verbose.
- [x] `make secrets`: archivos/indice, claves locales e historial completo con
      gitleaks sin hallazgos antes de publicar.

Sin carga al ESP32 ni mensajes de prueba al bot real. El mockup no reproduce
el nuevo protocolo remoto ni la doble transaccion NVS: se verifican en C++.
Como en las versiones anteriores, si falla guardar un enclavamiento no se puede
garantizar conservarlo tras otro reset; no se promete recuperacion de esa falla.

Pendiente bajo orden explicita:

- [ ] Sensor fisico desconectado/recuperado, latencia y aviso Telegram real.
- [ ] /reiniciar real con usuario autorizado, rechazo de mensajes viejos/ajenos,
      nueva falla antes de procesar y confirmacion de envio de respuestas.
- [ ] Reinicio manual/programado en equipo, corte en cada escritura verificada,
      interaccion con OTA y comprobaciones fisicas anteriores.

## Version 1.7.6 — 2026-12-02 — Reanudar conserva el trabajo cumplido

Corrige la interpretacion de 1.7.5: el usuario pide continuar el ciclo interrumpido,
no comenzar uno nuevo. /reanudar y el alias /reiniciar conservan fase, contador,
indice, serial y pasos congelados; siete horas de ocho dejan una pendiente.
No se suma falla/apagon/arranque. /iniciar sigue siendo un ciclo nuevo; RESET local
sigue reconociendo y dejando Idle. Enclavamiento inmediato sin filtro de 5 s.

- [x] Baseline 1.7.5: catorce ejecutables C++ y 26 pruebas JavaScript aprobados.
- [x] `make test`: quince ejecutables C++; `node --test tests/*.test.cjs`:
      26 pruebas aprobadas. Control termico, UI, prioridad/corrupcion de registros,
      autorizacion Telegram y exclusion OTA conservan las verificaciones anteriores.
- [x] Reanudacion manual/programada: contador de siete horas sobre ocho, mismo
      paso y copia congelada incluso tras editar biblioteca. Preheat conserva
      espera y direccion de subida/bajada; Running no vuelve a esperar objetivo.
      Primera evaluacion dt=0, siguiente segundo suma solo ese segundo. Acortar
      duracion por debajo del contador termina sin comenzar un ciclo nuevo.
- [x] Tres lecturas frescas <83 C durante >=2 s, aviso unico sin auto-start,
      lecturas invalidas/stale, rollover, >=85 C y fallas ajenas siguen protegidas.
      Reinicio del ESP32 exige muestras nuevas. Orden repetida no borra contador.
- [x] Reserva OTA y NVS/watchdog antes de reanudar; una escritura/relectura del
      ciclo retomado antes de permitir GPIO. Fallo, escritura parcial, confirmacion
      falsa con bytes anteriores y lectura corrupta dejan StorageFault/OFF.
- [x] Contenedor `horno/run-v2` formato 3, misma clave/magic y 320 bytes. Record
      de 28 bytes y enum intactos. Palabra antes reservada guarda origen suspendido
      (0 ninguno, 1 Preheat, 2 Running). Se restaura SensorFault y su ciclo tras
      reinicio normal; watchdog/panic con ciclo suspendido bloquea SystemFault.
- [x] Migracion formato 2 -> 3 verificada, idempotente y conservando fases,
      ajustes, contador y pasos congelados. Fallos/interrupciones de migracion,
      corrupcion byte a byte, longitud invalida y metadatos incompatibles bloquean;
      no rescatan `cycle` historico. Fallas antiguas sin origen no se adivinan.
- [x] AddressSanitizer/UndefinedBehaviorSanitizer en test_sensor_restart y
      test_sensor_resume_storage, sin hallazgos.
- [x] `make build`: aplicacion OTA **1301712 / 1966080 bytes (66,21%)**;
      RAM estatica **60904 bytes**, quedan **266776 bytes** antes de asignaciones
      dinamicas. Toolchain, dos slots y version 1.7.6 verificados.
- [x] README, ayuda Telegram, documentacion tecnica y version visible del mockup
      actualizados. El mockup no emula el transporte Telegram ni la migracion NVS.

Compatibilidad: firmware <=1.7.5 rechaza el contenedor formato 3. No degradar sin
preparar datos compatibles. No se recupera un contador ya borrado al comenzar de
cero en 1.7.5. Las fallas antiguas no contienen la fase interrumpida: no admiten
reanudacion por suposicion. Activos anteriores se migran completos.

Sin carga fisica ni mensajes al bot real. Pendiente bajo orden explicita:

- [ ] Sensor fisico y entrega real del aviso de recuperacion por Telegram.
- [ ] /reanudar real, reinicio/corte durante la falla y verificacion de la hora
      restante en LCD/Telegram, tanto en manual como en un paso combinado.
- [ ] Interrupcion fisica de escritura, OTA y pruebas de hardware anteriores.

- [x] `make secrets`: archivos, indice y gitleaks sobre historial completo sin
      hallazgos antes de publicar. Mockup LAN responde HTTP en :8136.

## Version 1.7.7 — 2026-12-02 — Ayuda Telegram para RESET SENSOR

Tras el reporte Sin ciclo a retomar, el usuario solicita actualizar la ayuda.
Se aclara el comportamiento entregado; no se modifica control, persistencia,
protecciones ni acciones remotas. La causa del registro particular del usuario
no se puede confirmar sin conocer si la falla existia al actualizar o nacio
estando parado/activo. La ventana de recuperacion automatica sigue pendiente.

- [x] Baseline 1.7.6: quince ejecutables C++ y 26 pruebas JavaScript aprobados.
- [x] `make test`: quince ejecutables aprobados. `node --test tests/*.test.cjs`:
      26 pruebas aprobadas. Se reproducen verificaciones existentes de control,
      recuperacion/migracion, autorizacion Telegram, LCD y exclusion OTA.
- [x] Revision de flujo de Ayuda, /ayuda y /help: autorizacion/frescura previas,
      respuesta directa sin consulta a control, sin consumir/modificar borradores
      ni cambiar el teclado del asistente.
      Texto compartido con la respuesta de comandos desconocidos fuera del asistente.
      Limite de 4096 bytes comprobado en compilacion.
- [x] Ayuda distingue inicio nuevo, reanudacion con tiempo/paso, falta de fase
      guardada y RESET local. No deduce ciclo activo de 00:00, no inventa /reset
      remoto ni promete recuperacion automatica. La respuesta de estado sin ciclo
      indica RESET local confirmado, despues /iniciar como ciclo nuevo y Ayuda.
- [x] `make build`: aplicacion OTA **1302976 / 1966080 bytes (66,27%)**;
      RAM estatica **60904 bytes**, quedan **266776 bytes** antes de asignaciones
      dinamicas. Toolchain, dos slots y version 1.7.7 verificados.
- [x] README y documentacion Telegram actualizados; mockup conserva sus
      simulaciones, con version visible sincronizada. La ayuda del bot no se
      emula en el mockup. Ayuda LCD sin cambios.

Sin carga al ESP32 ni mensajes de prueba al bot real.

- [ ] Verificar Ayuda, /ayuda y /help con el bot real, tambien durante un borrador.
- [ ] Confirmar origen del estado reportado, pruebas fisicas y de Telegram previas.
- [x] `make secrets`: archivos, indice e historial completo con gitleaks sin
      hallazgos antes de publicar. Mockup LAN responde en :8136.

## Version 1.7.8 — 2026-12-02 — Recuperacion automatica y RESET remoto de sensor

Por orden del usuario se completa la recuperacion automatica breve y la
reactivacion remota cuando falta un ciclo identificado. Las pruebas fisicas
quedan para despues; se implementa, prueba en PC y compila sin cargar el ESP32.

- [x] Baseline 1.7.7: quince ejecutables C++ y 26 pruebas JavaScript aprobados.
- [x] `make test`: dieciseis ejecutables C++ aprobados. Se mantienen pruebas de
      control termico, migraciones/corrupcion/prioridad, UI, Telegram y carreras OTA.
- [x] `node --test tests/*.test.cjs`: 26 pruebas aprobadas. Version visible del
      mockup sincronizada; no se afirma que emule el protocolo nuevo del sensor.
- [x] Falla invalida/stale: OFF y persistencia inmediata de SensorFault con origen,
      contador y paso. Ultima lectura buena solo habilita la ventana de observacion,
      nunca el GPIO. Requiere ciclo activo, lectura previa <83 C y antiguedad <=5 s.
- [x] Ventana fija de 5 s desde el primer fallo. Tres conversiones frescas <83 C,
      separadas >=800 ms y durante >=2 s, deben confirmarse antes del vencimiento.
      Pruebas a 4999, 5000 y 5001 ms; lecturas intermitentes no extienden el plazo.
      Rollover de millis probado; muestra anterior vieja/ausente/83 C no autoriza auto.
- [x] Recuperacion automatica conserva siete horas de ocho, paso/serial y copia
      congelada. No suma espera; siguiente segundo agrega solo ese segundo. Preheat
      conserva direccion de subida/bajada; Running no vuelve a esperar objetivo.
      Reserva OTA y guarda/relee el activo antes de GPIO; conserva OFF->ON de 10 s.
- [x] Falla prolongada/restaurada: no se reanuda sola, mantiene lectura y avisa una
      vez al recuperar estabilidad. Registro guardado se decodifica/restaura sin
      reabrir observacion RAM, conservando fase suspendida/contador/indice.
- [x] /reset_sensor exacto entra en lista positiva remota; requiere SensorFault
      fresco y estable, NVS/watchdog y reserva OTA. Guarda/relee Idle, no inicia
      ni borra contador; descarta origen. Posterior Start manual/programado vuelve
      a cero y primer paso. Funciona sin origen; /reanudar sigue rechazando sin
      inventar estado. Acknowledge general y portal permanecen fuera de la lista.
- [x] /detener cancela tambien fase suspendida y autoobservacion; conserva falla
      y OFF hasta reconocer. Una recuperacion posterior no inicia ese ciclo cancelado.
- [x] OTA, hardware no sano, invalida/stale/83 C, >=85 C y otras fases/fallas no
      habilitan acciones automaticas/remotas indebidas. >=85 C promueve Overheat;
      el reconocimiento de sobretemperatura sigue siendo local.
- [x] Guardados de auto-reanudacion y RESET remoto: fallo, parcial, falsa confirmacion
      con dato anterior y relectura corrupta terminan StorageFault/OFF. Se conservan
      pruebas previas de migracion e interrupciones; formato run-v2 3/320 bytes,
      Record v1, enum y biblioteca no cambian.
- [x] LCD nativo: REVISANDO/ESPERE durante observacion, lectura ERR sin inventar
      temperatura, sin confirmacion de RESET hasta que requiera intervencion. Luego
      RESET SENSOR y confirmacion local original. No afecta contador ni reloj.
- [x] Revision de mensajes: se omite aviso de RESET transitorio durante observacion;
      se informa recuperacion automatica o fallo vencido. /estado y Ayuda distinguen
      observacion, sensor recuperado y ausencia de ciclo; /reset_sensor deja PARADO,
      /iniciar nuevo requiere seleccion vigente. Autorizacion/frescura se conservan.
- [x] AddressSanitizer/UndefinedBehaviorSanitizer en test_sensor_auto y
      test_sensor_restart, sin hallazgos.
- [x] `make build`: aplicacion OTA **1304912 / 1966080 bytes (66,37%)**;
      RAM estatica **60920 bytes**, quedan **266760 bytes** antes de asignaciones
      dinamicas. Toolchain, dos slots y version 1.7.8 verificados.
- [x] README, reglas y documentacion Telegram actualizados. Ayuda del bot accesible
      por Ayuda, /ayuda y /help, sin modificar borrador/teclado. Ayuda LCD sin cambios.

- [x] `make secrets`: archivos, indice e historial completo con gitleaks sin
      hallazgos antes de publicar. Mockup LAN responde HTTP en :8136.

No se cargaron firmwares ni se enviaron mensajes al bot real. El mockup sigue
sirviendo en LAN y conserva su simulacion anterior de fallas; REVISANDO/ESPERE se
verifican con Display.cpp nativo, no con una supuesta prueba fisica del navegador.

Pendiente fisico, a pedido del usuario:

- [ ] Falla breve real del DS18B20, recuperacion dentro de ventana, LCD y conservacion
      de contador/paso; comprobar OFF inmediato y lockout antes del nuevo ON.
- [ ] Falla prolongada, aviso real de recuperacion y /reanudar autorizado en Telegram,
      sin comenzar desde cero; repetir en precalentamiento y paso combinado.
- [ ] Caso Sin ciclo a retomar: /reset_sensor deja PARADO y posterior /iniciar inicia
      nuevo; rechazo de usuarios/mensajes viejos y sensor que vuelve a fallar.
- [ ] Reinicio/corte durante la falla, exclusion OTA real y verificaciones fisicas
      anteriores de LCD, entradas, guardado y protecciones.

## Mapa documental HTML — 2026-12-02 — Firmware de referencia 1.7.8

Se agrega mockup/flujo.html al servidor LAN existente, con enlace desde la portada.
Documenta el firmware actual; no modifica control, configuracion ni version del ESP32.

- [x] Nueve diagramas y 106 nodos: estados, arranque/migracion, ciclo/regulacion,
      sensor automatico, sensor por operador, CFG/LCD, biblioteca, red/OTA y bloqueos.
- [x] Condiciones contrastadas con Oven.h, Horno.ino, SensorRestart.h, almacenamientos,
      Display.cpp y contratos de Telegram/OTA. Tabla de los ocho estados persistidos.
      Diferencia bloqueos sin RESET de usuario de hardware necesariamente irreparable.
- [x] Chromium headless real: nueve temas, seleccion de todos los nodos y panel de
      detalles, enlaces entre temas, fragmento a nodo, navegacion por teclado,
      zoom/ajuste, descarga y apertura independiente de SVG con estilos incluidos.
      Sin errores JavaScript; recursos estaticos locales, sin CDN ni conexion al ESP32.
- [x] Vista 1660 px y movil 390 px, temas claro/oscuro. Capturas revisadas; sin desborde
      de pagina movil. Recorrido desplazable; control geometrico sin flechas que
      atraviesen nodos ajenos ni rotulos de conectores superpuestos sobre nodos.
- [x] `node --check mockup/flujo.js` y las 26 pruebas JavaScript existentes aprobados.
      HTTP LAN responde en :8136. No corresponde nueva compilacion/tag de firmware.
- [x] `make secrets`: archivos, indice e historial completo con gitleaks sin hallazgos
      antes de publicar los cambios de documentacion.

Las pruebas fisicas del firmware 1.7.8 siguen pendientes, como solicito el usuario.
El mapa no representa una ejecucion ni una lectura del dispositivo.

## GitHub Pages — 2026-12-02 — Documentacion y LCD publicos

Por orden del usuario se publica tambien el mockup LCD existente, con enlaces de
consulta entre diagramas, simulador y temperatura grande. Sin cambios de firmware.

- [x] Exportacion local con lista explicita de recursos, .nojekyll y rutas bajo
      /deshidratador/. Portada: diagrama; simulador y editor en /simulador/;
      lectura grande en /simulador/lectura.html. El acceso LAN sigue independiente.
- [x] Preview Chromium con prefijo realista: nueve temas, LCD de 80 celdas, encoder,
      inicio simulado, cruce al objetivo, editor de ayudas, lectura grande y enlaces
      de ida/vuelta. Sin recursos faltantes ni errores JavaScript. 26 pruebas JS pasan.
- [x] Sitio PUBLICO HTTPS verificado con Chromium real: respuestas correctas, nueve
      diagramas, LCD 80 celdas, inicio a Preheat y objetivo a Running simulados,
      editor de ayudas, lectura grande y enlaces contextuales. Sin errores HTTP/JS.
- [x] GitHub Pages built, gh-pages/(root), commit publico b2bb399; HTTPS obligatorio.
      Campo homepage de About apunta a https://pablopeu.github.io/deshidratador/.
      No workflows propios ni CI remoto de firmware; copia publica solo HTML/CSS/JS.
- [x] `make secrets` sobre fuentes/indice e historial completo, incluida gh-pages,
      sin hallazgos antes de publicar. main no se fusiona ni se modifica.

Estas pruebas son de la web y simulaciones del navegador, no del ESP32, sensor,
LCD real, rele ni Telegram. Las pruebas fisicas pendientes anteriores se mantienen.

## Navegacion comun y enlace README — 2026-12-02

- [x] Encabezado HORNO / MAPA DE FUNCIONAMIENTO / SIMULADOR en mapa, mockup y
      galeria, con enlaces y pagina activa indicada; sustituye el acceso superior
      Probar el simulador. Fuente CSS comun y rutas locales/publicas exportadas.
- [x] Chromium escritorio 1440 px y movil 390 px: encabezados completos, sin
      desborde horizontal. Preview con prefijo /deshidratador/ sin recursos ausentes.
- [x] Comprobacion del reloj del navegador: Idle durante 31 s no entra en lectura
      grande; ciclo iniciado, a 29,9 s conserva principal y a 30,1 s muestra grande.
      Primera pulsacion solo despierta, conserva Preheat y no abre PARAR.
      No cambia la condicion existente ni inicia automaticamente el mockup.
- [x] Las 26 pruebas JavaScript existentes siguen pasando. Solo HTML/CSS y exportacion,
      sin cambios de firmware. Enlace publico al principio de README en main y en
      feature/programas-telegram; el cambio de main solo agrega ese enlace.

## Runbook de entregas — 2026-12-02

- [x] docs/RUNBOOK_ENTREGAS.md enlazado como obligatorio desde AGENTS.md y README,
      tanto en main como en feature/programas-telegram, sin fusionar firmware.
- [x] Define ayudas/README/mapa antes del tag, commit/push/release cuando corresponde,
      exportacion y despliegue de Pages despues, validacion del commit built y
      comprobacion de web real, README predeterminado y About → Website.
- [x] Distingue ayuda compilada de ayuda instalada; carga/pruebas fisicas requieren
      autorizacion y no forman parte automatica de publicar. Incluye cierre,
      bloqueos y reversion normal del sitio, sin forzar historial ni mover tags.
- [x] Sintaxis de ocho bloques Bash y las dos lecturas de version verificadas.
      Sincronizacion exacta del bloque documentado en repositorio/worktree temporal:
      conserva .git, elimina recurso obsoleto, copia exportacion y deja commit limpio.
      Guardia de igualdad de firmware con tag comprobada, sin publicar una prueba.
- [x] Cambios solo documentales. Sitio, firmware, ayudas y README de producto
      revisados sin modificaciones de comportamiento; no corresponde nueva release.

## Acceso GitHub en el encabezado — 2026-12-02

- [x] GITHUB apunta al repositorio desde el mapa, simulador y galeria, tanto en LAN
      como en la exportacion de Pages. Conserva las otras opciones del encabezado.
- [x] Chromium: los tres headers, escritorio 1440 px y moviles 390/320 px;
      encabezados sin desborde, enlace y texto correctos. El cuerpo del simulador
      conserva un desborde previo a 320 px; no se modifica en este cambio de navegacion.
      No cambia logica del mockup.
- [x] Ayudas, version de firmware y enlace superior del README revisados sin cambios
      necesarios. Runbook y README del mockup reflejan la nueva opcion de navegacion.
      Solo web/documentacion: no corresponde tag/release ni carga del ESP32.

## Integracion de ramas en main — 2026-12-02

Por orden explicita del usuario se integra programas-telegram en main y se retiran
las ramas de desarrollo antiguas despues de verificar su ascendencia y publicar
main. programas-combinados ya estaba integrado desde 1.6.1. gh-pages se mantiene
como rama de publicacion activa del sitio, sin fusionar sus archivos generados.

- [x] Baseline de programas-telegram antes de fusionar: dieciseis ejecutables C++
      y 26 pruebas JavaScript aprobados.
- [x] Tras resolver la fusion: dieciseis ejecutables C++ y 26 pruebas JavaScript
      aprobados. Los conflictos se limitaban a AGENTS.md y README.md; se conservan
      el runbook, enlaces y documentacion actual, actualizando la fuente a main.
- [x] `git diff v1.7.8 -- Horno` sin cambios: el firmware integrado es exactamente
      el ya publicado en v1.7.8. No se crea otro tag/release ni se modifica el INO.
- [x] `make build` real en main integrado: OTA **1304912 / 1966080 bytes (66,37%)**;
      RAM estatica **60920 bytes**, quedan **266760 bytes**. Dos slots y toolchain
      verificados, sin cargar ni reiniciar el ESP32.
- [x] README, AGENTS, runbook, guias y exportacion actualizados a main como fuente;
      enlaces activos dejan de depender de las ramas que se retiran. Las referencias
      historicas y tags publicados se conservan.

La limpieza exige que cada rama sea ancestro de main local y remoto; se usa borrado
normal, sin force, manteniendo historia y tags. Las ayudas y la logica de firmware
no cambian respecto a la release ya probada; las pruebas fisicas siguen pendientes.


## 2026-12-04 — 1.8.0, rama feature/control-ssr: salidas y cooldown

Alcance: implementación y simulación de PC, sin ESP32 conectado a este Debian.
Por orden del usuario el relé existente queda en GPIO 23 para ventilador y el
SSR Hirelay HSR-1DA4810 usa GPIO 4 para resistencia. Las pruebas térmicas reales
se posponen hasta la integración prevista dentro de cuatro días; no bloquean
las verificaciones de software.

- [x] Antes de editar: suites C++ originales y 26 tests JavaScript originales
  reproducidos sin fallas.
- [x] `make test`: 17 ejecutables nativos, 128 grupos PASS. Incluye originales
  de control, migraciones/prioridad/corrupción/interrupción/idempotencia, sensor,
  programas, LCD, STA, autorización Telegram y OtaGate concurrente.
- [x] Nuevas pruebas nativas: GPIO acordados; ventilador ON con resistencia OFF
  durante lockout/histéresis/bajada y barrera de guardado de pasos; fan ON antes
  de SSR ON y SSR OFF antes de fan OFF; NVS/watchdog/OTA inhiben salida.
- [x] Fin manual y último paso combinado abren cooldown; contador y Done intactos;
  ≤35 °C por 30 s continuos; excursión/invalidez/stale/hueco reinician estabilidad;
  corte exacto a 20 min sin extender el plazo; tolerancia a rollover de millis.
- [x] SensorFault durante cooldown no permite calor ni reanudación sin origen;
  sensor válido recuperado puede completar estabilidad sin reconocer la falla.
  PARAR y Overheat/StorageFault/SystemFault cancelan y apagan ambas salidas.
- [x] Done restaurado abre cooldown acotado sin calor, conservando NVS y contador;
  INICIO explícito sigue permitido y cancela cooldown. Reserva Control protegida
  durante ventilación y nuevo ciclo; OTA solo después de ambas salidas OFF.
- [x] LCD nativo: ENFRIANDO, PARAR confirmado, prioridad de RESET SENSOR/fallas y
  regreso a FINALIZADO. WiFi CGRAM y temperatura grande conservados.
- [x] `node --test tests/*.test.cjs`: 30/30. Cuatro pruebas nuevas de cooldown,
  salidas independientes, persistencia del contador, sensor inválido, Stop,
  memoria, sobretemperatura, inicio explícito y restauración de Done.
- [x] Planta artificial C++ de enfriamiento: ambiente 25 °C → corte a 255 s y
  33,45 °C por estabilidad; ambiente 40 °C → corte a 1200 s y 40,02 °C por límite.
  Modelo exponencial con constante 180 s, no calibrado. Estos valores no son
  mediciones ni predicciones del horno; prueban ambas condiciones de salida.
- [x] `make build` con toolchain.lock intacto: sketch 1.306.595 bytes; aplicación
  OTA 1.306.736 / 1.966.080 bytes (66,46 %); RAM global 60.944 / 327.680 bytes
  (18 %). Dos slots OTA verificados. Advertencia LCD de arquitectura ya existente.
- [x] Ayudas LCD/Telegram, README, AGENTS, plan, simulador y mapa revisados. El
  mapa agrega cooldown sin un nuevo valor Phase. RunStorage/CycleStorage,
  ProgramStorage, autorización, STA y transporte OTA revisados sin cambios de
  formato/protocolo: la separación de salidas no los requiere.
- [x] Exportación local `python3 scripts/export-pages.py`, sintaxis JS y
  `git diff --check`. El sitio de la rama sirve solo HTML/CSS/JS públicos.
- [x] Chromium sobre rutas exportadas bajo `/deshidratador/`: 80 celdas,
  SSR y ventilador separados, cooldown y fin sin cambiar contador, escritorio
  1440 px y móvil 390 px sin desborde de página, mapa de cooldown y galería;
  sin errores JavaScript/HTTP. Capturas locales en build/qa, excluidas de Git.
- [x] `make secrets`: archivos, índice, claves locales conocidas e historial
  completo; gitleaks sin hallazgos. Repetir sobre el commit final antes del push.

Publicación: esta etapa pertenece a una rama de desarrollo. `main`, su README y
GitHub Pages se revisan sin cambios: siguen representando 1.7.8 hasta integrar
explícitamente la rama. La exportación 1.8.0 se verifica localmente; no reemplaza
la web estable. Una pre-release identifica las fuentes de desarrollo, sin marcarla
como latest ni adjuntar binarios/ZIP. La ayuda instalada no cambia sin carga.

Pendiente físico (ningún ítem se marca ejecutado por simulación):

- [ ] Accionamiento eléctrico del SSR a 3,3 V, corriente de entrada y disipación.
- [ ] Pin físico GPIO 4, polaridad y OFF en reset de ambas salidas.
- [ ] Ventilación real, descensos de programa y respuesta de cooldown con carga.
- [ ] Curvas térmicas reales para revisar 35 °C / 30 s / 20 min.
- [x] Carga USB de 1.8.0 autorizada y ejecutada posteriormente; ver registro siguiente.
- [ ] Pruebas reales de LCD/bot/OTA de 1.8.0, solo por orden explícita.

PI/PID y autotune todavía no están implementados en 1.8.0. Su implementación,
pruebas sintéticas y validación física posterior están en PLAN_CONTROL_SSR.md.
Se conserva histéresis ±2 °C y bloqueo de resistencia de 10 s.


## 2026-12-04 — carga USB real de 1.8.0 y comprobación serie

El usuario conectó nuevamente el ESP32 a Debian y ordenó programarlo. El estado
sin conexión de la etapa de simulación anterior corresponde a ese momento;
esta carga posterior no incluye integración térmica del horno.

- Puerto único CP2102 en `/dev/ttyUSB0`, con enlace estable por ID utilizado por
  el script. Propietario root:dialout; pablo ya figura como miembro de dialout en
  la configuración, pero el proceso del agente no tiene ese grupo suplementario.
  Acceso verificado mediante `sg dialout`, igual que en las cargas anteriores.
  No se ejecutaron chown/chmod/usermod ni se solicitó contraseña al usuario.
- `sg dialout -c 'make usb PORT=/dev/serial/by-id/usb-Silicon_Labs_CP2102_USB_to_UART_Bridge_Controller_0001-if00-port0'`
  terminó con código 0. Compilación de las mismas fuentes del tag v1.8.0:
  aplicación OTA 1.306.736 bytes, RAM global 60.944 bytes, slots verificados.
- Esptool identificó ESP32-D0WD-V3 revisión 3.1, cristal 40 MHz. Verificó el
  bootloader y aplicación escritos, la tabla de particiones ya coincidente y
  boot_app0. La receta USB no borró ni escribió la región NVS; sin erase-all.
  Reinicio final por RTS como parte de la carga autorizada.
- Comprobación serie posterior a 115200, sin solicitar un reset adicional:
  EN MARCHA, objetivo 28 C, duración 10 h. Contador observado de 460591 a
  470594 ms; continúa avanzando. Lecturas DS18B20 de 25,00–25,06 C;
  sensorOK=1, RTC=1, NVS=1, WDT=1. No hubo captura previa del checkpoint en esta
  carga: no se afirma igualdad al milisegundo ni tiempo perdido exacto.
- Telemetría de resistencia ON y ventilador ON, cooldown=0. Es orden de salida,
  no medición eléctrica ni verificación de movimiento/contactos. GPIO compilados:
  relé existente de ventilador 23; SSR de resistencia 4.
- WiFi=0 durante la ventana observada. No se cambian credenciales, no se abre AP
  ni se envían órdenes al bot. Sin WiFi la regulación local y el contador siguen.
- No se envió PARAR, INICIAR, cambios de objetivo/duración ni reconocimiento de
  fallas. No se probó cooldown físico, potencia, corte eléctrico, LCD/encoder,
  Telegram ni OTA. Permanecen pendientes la integración y validación térmicas.
- Captura cruda guardada solo en .local/ con permisos privados y excluida de Git;
  esta documentación conserva únicamente el resumen saneado.

Fuentes del firmware idénticas al tag v1.8.0; la carga no requiere una versión
nueva. Este registro documental se agrega a la rama de desarrollo. main,
la release estable y GitHub Pages se revisan sin cambios en 1.7.8.


## 2026-12-04 — comprobación de salidas informada por el usuario

Tras cargar 1.8.0, el usuario confirma que el SSR se activa al iniciar y se apaga
al parar; usa el relé incluido como testigo. También escucha al relé mecánico
encenderse y apagarse. Se registra como comprobación funcional de ambas salidas
informada por el usuario. No implica prueba térmica, medición de corriente,
disipación, flujo de aire ni OFF durante reset. No se enviaron órdenes adicionales
al equipo para obtener este informe.


## 2026-12-04 — 1.9.0, PI/PID y autotune local: validación de PC

Desarrollo autorizado tras confirmar el usuario las dos salidas de 1.8.0.
El usuario aclara que no corresponde usar impeccable en este repositorio; no se
rediseñan estilos. Durante esta fase de PC se conservó 1.8.0 instalado, sin órdenes
al equipo/bot real. La carga USB posterior de 1.9.0 se registra abajo; la integración
térmica sigue pendiente.

- [x] Baseline antes de cambiar comportamiento: 17 ejecutables nativos / 128
  grupos PASS y 30 pruebas JS de 1.8.0 reproducidos.
- [x] `make test`: 18 ejecutables / 140 grupos PASS. Se conservan las suites de
  control, bibliotecas/migraciones/corrupción/interrupción/idempotencia, sensor,
  STA, Telegram, LCD y las 100000 carreras por hilo de OtaGate.
- [x] PI/PID: ventana SSR de 2 s, 50 % con bordes exactos, inhibición inicial,
  no cálculo repetido por la misma conversión, anti-windup, corte inmediato sobre
  objetivo, rechazo de lectura vieja y rollover uint32 de millis.
- [x] Contador al primer cruce, reanudación de sensor con 10 s de inhibición,
  cambio de objetivo sin reiniciar horas y configuración inválida bloqueada.
- [x] Autotune: inicio local explícito y sensor estable; no cambia fase/contador/
  identidad de secado; cancelación y sensor/85 C/memoria/reboot siempre OFF;
  todas las acciones nuevas rechazadas por la lista remota positiva.
- [x] Acciones compartidas entre INO y pruebas: rechazo por salud/OTA, reserva
  durante guardado, barrera de escritura/relectura del run inactivo antes de calor,
  aplicación de parámetros en RAM solo tras commit verificado y Guardar sin iniciar.
- [x] Banco NVS ausente y guardado, escrituras fallidas/parciales/falso éxito/corruptas,
  corrupción de cada byte del marcador y banco activo, staging inicial interrumpido,
  commit alternado y ausencia de fallback ante corrupción activa. Fallo de guardado
  deja los parámetros RAM anteriores y StorageFault, sin calor.
- [x] Límites de autotune: sensor inválido/hueco, objetivo+8 C/83 C, 3 min sin
  respuesta, 15 min sin poder enfriar, rechazo de amplitud inestable y 45 min
  totales con lecturas frescas. Timeout de falta de respuesta probado con rollover.
- [x] LCD nativo: CFG con SSR/Ayuda/Volver, borrador PI sin escritura, objetivo
  máximo 75 C, cursor numérico, No inicial, Sí explícito, SINTONIZANDO y PARAR.
  Timeout de secundaria no inicia/cancela el ensayo. Pantallas anteriores conservadas.
- [x] `node --test tests/*.test.cjs`: 36/36. Incluye casos de navegación de SSR,
  resultado RAM/Guardar/reboot, rechazo sin calibración, control/timeout/cancelación,
  error de configuración, algoritmo sintético y 80 celdas.
- [x] Chromium sobre exportación bajo `/deshidratador/`: escritorio 1440 y móvil
  390, sin desborde de página, sin errores JS/HTTP; confirmación/No, autotune con
  planta artificial, resultado sin aplicar, Guardar PID sin iniciar, parámetros,
  timeout, 11 diagramas y galería de 320 celdas. Capturas solo en build/qa.
- [x] SVG de CFG/menú SSR/confirmación generados de filas de Display.cpp nativo;
  son ejemplos, no fotos del equipo. Ayudas LCD/Telegram y valores del mockup,
  README, mapa, plan y AGENTS sincronizados antes del tag.
- [x] Build real con toolchain.lock sin cambios: sketch 1.315.115 bytes;
  aplicación OTA 1.315.264 / 1.966.080 bytes (66,90 %); RAM global
  61.152 / 327.680 bytes. Dos slots OTA verificados. Advertencia LCD heredada.
- [x] `node --check` de los tres JS afectados, exportador y `git diff --check`.
- [x] `make secrets`: archivos, índice, claves locales conocidas e historial
  completo; gitleaks sin hallazgos antes de publicar.

Comparación numérica obtenida de test_pid.cpp: plantas **artificiales no calibradas**,
ambiente 25 C, ganancia térmica 80 C a potencia completa, constante 240 s, sensor
cuantizado a 1/16 C, muestreo de 1 s y retardo indicado. Ensayo de mantenimiento
60 C durante una hora. Pico es sobrepaso máximo sobre 60 C; MAE es error absoluto
medio durante los últimos 1800 s. No son mediciones ni predicciones del horno.

| Retardo | Histéresis: pico / MAE | PI: pico / MAE | PID: pico / MAE |
| --- | --- | --- | --- |
| 12 s | 4,41 / 2,04 C | 2,12 / 0,52 C | 1,61 / 0,43 C |
| 25 s | 6,54 / 3,01 C | 2,44 / 1,12 C | 2,44 / 0,91 C |

El autotune sintético obtuvo Ku/Pu 24,109/64 s y 13,835/112,5 s respectivamente.
Se prueban en RAM del test; **no están en defaults ni se guardan en el ESP32**.
Otra receta artificial 80→50→80 C, con ganancia 75, constante 320 s, cambio de
ambiente 25→28 C y ruido ±0,125 C, completa los tres pasos con contador, copia
congelada, ventilación en bajada, barrera de persistencia y cooldown final.

RunStorage/Record/Phase, formatos y prioridad de migraciones, ProgramStorage,
Input, STA y transporte/autorización Telegram/OTA se revisan sin cambios de
layout/protocolo: sus pruebas originales siguen pasando. El controlador admite
calor fuera del ciclo solo por el permiso auxiliar de autotune local protegido;
ese permiso nunca se persiste ni se retoma por reboot.

Por orden posterior del usuario se ejecuta el runbook para publicar también README
y gh-pages: sitio 1.9.0 identificado como versión en desarrollo, desde el commit
fuente de feature/control-ssr. main conserva firmware 1.7.8 y su README recibe una
nota/enlace que distingue la guía estable del sitio de desarrollo. No se integra
firmware. Primer despliegue verificado built en `4de9d2d`, con las tres rutas
públicas HTTP 200 y hashes de mapa/UI/control iguales a la exportación.
El cierre documental posterior vuelve a exportarse y verificarse con su commit fuente.
La carga posterior de 1.9.0 también instala las ayudas compiladas; su navegación
en LCD y bot real sigue sin comprobarse.

Pendientes físicos: comprobar menús y pulsos PI/PID en banco con calibración válida,
y medir respuesta/sintonizar el horno real cuando se integre.
Ninguno de esos pendientes se marca ejecutado por simulación. No se requiere una
prueba adicional del usuario para cerrar esta implementación de software.


## 2026-12-04 — carga USB de 1.9.0 y arranque real en banco

Continuación de la programación autorizada; el usuario confirma que el ESP32 sigue
conectado a Debian. Banco sin horno ni carga térmica. No se enviaron PARAR, INICIO,
órdenes de autotune ni cambios de ajustes para actualizar.

- [x] Puerto inequívoco CP2102 por `/dev/serial/by-id/`, con acceso `sg dialout`,
      sin cambiar permisos del dispositivo ni identidad/grupos globales.
- [x] `make usb PORT=...` terminó con código 0. Aplicación de las fuentes de
      v1.9.0: 1.315.264 bytes, dos slots de 1.966.080 bytes y RAM global 61.152.
      esptool verificó hashes; bootloader y particiones coincidentes. No se borró
      flash/NVS. Reinicio RTS propio de la carga autorizada.
- [x] Antes: telemetría y checkpoint `CALENTANDO`, 28 C/10 h, contador 0 ms.
      Después: misma fase, ajustes y contador observado; restante 36.000.000 ms.
      No se afirma precisión temporal superior al checkpoint guardado.
- [x] Serie pasiva a 115200: sensorOK=1, RTC=1, NVS=1, WDT=1; WiFi=0.
      Resistencia ordenada ON, ventilador ordenado ON y cooldown=0.
      Son órdenes GPIO observadas por telemetría, no medidas de contactos/corriente.
- [x] Control `HISTERESIS potencia=100.0% tune=SIN SINTONIZAR`.
      No se guardaron ganancias artificiales ni se inició un autotune real.
- [x] Logs completos privados en `.local/`; firmware idéntico al tag v1.9.0.
      Esta anotación documental no cambia versión, binario ni tag.

Esto comprueba carga y arranque; las pruebas sintéticas de PI/PID no se convierten
por ello en una validación térmica física. No se requiere otra prueba del usuario
para cerrar el desarrollo de software. Quedan para la integración del horno la
sintonía, respuesta térmica y validación del cooldown. LCD, bot y OTA reales no se
probaron durante esta carga.


## 2026-12-04 — 1.9.1: distribución de CFG

Cambio pedido por el usuario: Reloj RTC, WiFi, Tiempo y SSR a la izquierda, sin
corchetes; versión a la derecha en fila 2, Ayuda en fila 3 y Volver en fila 4.
Se trasladan también sus focos del encoder. No cambia el control, NVS ni red.

- [x] Baseline original reproducido: 18 ejecutables nativos / 140 grupos PASS,
      36 pruebas JS antes de modificar.
- [x] Misma suite completa aprobada después del cambio. Se adaptan las comprobaciones
      existentes de distribución, navegación circular, acceso a ayuda y SSR,
      retorno y timeout, sin agregar pruebas que dupliquen el renderizado.
- [x] Compilación ESP32: sketch 1.315.119 bytes, aplicación 1.315.264 / 1.966.080
      (66,90 %), RAM global 61.152 / 327.680. Dos slots OTA verificados.
- [x] CFG SVG regenerado desde Display.cpp nativo. Simulador y documentación reflejan
      las cuatro filas, versión 1.9.1 y focos antes del texto sin tapar letras.
- [x] Chromium sobre exportación /deshidratador/: layout exacto, 80 celdas,
      entrada SSR, borradores/confirmación/autotune sintético/Guardar sin iniciar,
      timeout, escritorio/móvil sin desborde, once diagramas y galería 320 celdas;
      sin errores JavaScript/HTTP. Sintaxis JS, exportador y diff --check aprobados.
- [x] Ayuda LCD/Telegram y acciones revisadas, sin cambios: sus explicaciones y
      permisos siguen vigentes. La ayuda contextual web de CFG sí describe el layout.

Sin carga, reset ni órdenes al ESP32/bot real en esta entrega: el equipo conserva
1.9.0 instalado y la distribución anterior. 1.9.1 requiere una nueva orden de carga.
Se publica como pre-release en feature/control-ssr; main conserva firmware 1.7.8.
README principal y Pages se actualizan según el runbook y se verifica el commit built.


## 2026-12-04 — carga USB de 1.9.1 autorizada

Por orden explícita «subila al esp32» se instala la corrección de CFG.

- [x] Puerto CP2102 único por `/dev/serial/by-id/`, acceso `sg dialout`.
      `make usb PORT=...` terminó con código 0, hashes verificados y reset RTS final.
      Firmware idéntico al tag v1.9.1; aplicación 1.315.264 bytes, RAM 61.152.
- [x] Sin PARAR, INICIO, autotune, cambios de ajustes ni borrado de NVS.
      Lectura serie pasiva antes/después: CALENTANDO, 28 C/10 h, contador 0 ms,
      restante 36.000.000 ms; sensorOK/RTC/NVS/WDT=1, WiFi=0.
- [x] Control HISTERESIS, potencia ordenada 100 %, SIN SINTONIZAR; resistencia
      y ventilador ordenados ON, cooldown=0. No se instalaron ganancias sintéticas.
- [x] Se comprobó carga y arranque, no navegación física por CFG ni contactos.
      Logs completos privados en `.local/`, sin secretos publicados.

El párrafo anterior de 1.9.1 sin cargar describe la fase de PC, previa a esta orden.
La ayuda compilada ya está instalada. Sigue pendiente la integración térmica real.
README y registro actualizados; publicación documental según runbook, sin cambiar
firmware, versión ni tag.


## 2026-12-05 — 1.9.2: PID-Autotune, guía y pantallas actuales

El usuario pide renombrar SSR y ordenar CFG como Reloj RTC, WiFi, PID-Autotune y
Tiempo; conserva versión/Ayuda/Volver a la derecha. También pide regenerar todos
los mockups del README, explicar elección y ajuste de histéresis/PI/PID y cargar
el firmware al finalizar. El ESP32 sigue conectado a Debian, en banco sin horno.

- [x] Pausa solicitada al llegar la cuota de cinco horas al 8 %, handoff guardado
      y timer hasta el reinicio de ventana. Se retomó tras confirmar la cuota nueva.
- [x] Baseline antes de modificar: 18 ejecutables nativos / 140 grupos PASS y
      36 pruebas JavaScript. Mismas suites completas aprobadas después del cambio.
- [x] Focos y retornos de PID-Autotune/Tiempo actualizados. Pulsar para salir de
      Ayuda conserva su propio foco: la siguiente pulsación abre Ayuda otra vez,
      sin entrar por error al regulador. Timeout/ciclo/persistencia no cambian.
- [x] Nombre nuevo sincronizado en ayuda LCD, Telegram, avisos y /estado; no se
      agregan comandos remotos de sintonía. Líneas LCD ASCII de hasta 20 columnas.
- [x] 29 SVG regenerados desde Display.cpp con `scripts/render-readme.py` y su
      harness nativo: todas las pantallas anteriores y ejemplos nuevos de modos,
      PI*, ensayo en curso y resultado. Filas, caracteres CGRAM, foco y cursor se
      leen del LCD virtual, sin reconstruir textos a mano. Editor de ayudas PNG
      capturado de la interfaz HTML actual en Chromium, escritorio.
- [x] Comprobadas las 27 imágenes referenciadas en README y los 29 SVG completos
      del directorio; todos corresponden a 1.9.2. Revisión visual del conjunto.
- [x] Guía de selección, histéresis fija, significado del asterisco, requisitos y
      procedimiento de autotune, guardado, abortos/cooldown, comparación PI/PID,
      parámetros y límites. Contrastada con código real y fuentes técnicas enlazadas.
      Números de las ilustraciones marcados como ejemplo, nunca calibración real.
- [x] Chromium sobre exportación /deshidratador/: orden/texto exactos de CFG,
      retornos de Tiempo/PID-Autotune/Ayuda, 80 celdas, borrador/confirmación/No,
      autotune sintético y Guardar sin iniciar; timeout, 1440/390 px sin desborde,
      once diagramas y galería 320 celdas. Sin errores JavaScript/HTTP.
- [x] `make build`: sketch 1.315.171 bytes; aplicación 1.315.312 / 1.966.080
      (66,90 %), RAM global 61.152 / 327.680. Dos slots OTA verificados.
- [x] Control térmico, SSR/fan GPIO, NVS y migraciones revisados sin cambios;
      siguen pasando sus pruebas originales. No se inicia autotune sin horno.

La carga USB y su resultado real se registran a continuación.
Publicación pre-release en feature/control-ssr, sin integrar firmware en main;
README principal y gh-pages se actualizan con el runbook y built exacto.


### Carga USB real de 1.9.2, 2026-12-05

- [x] Orden explícita del usuario al pedir estos cambios; equipo conectado a Debian.
      Puerto CP2102 único por by-id y acceso `sg dialout`, sin cambiar permisos.
- [x] `make usb PORT=...` terminó con código 0; aplicación 1.315.312 bytes,
      hashes verificados, bootloader/particiones coincidentes, reset RTS propio
      de la carga. No se borró flash ni región NVS.
- [x] Serie pasiva a 115200 antes y después: CALENTANDO, 28 C/10 h, contador 0 ms
      del checkpoint, restante 36.000.000 ms; sensorOK/RTC/NVS/WDT=1, WiFi=0.
- [x] HISTERESIS, potencia ordenada 100 %, SIN SINTONIZAR; resistencia y ventilador
      ordenados ON y cooldown=0. No son mediciones de contactos ni de corriente.
- [x] Sin PARAR, INICIO, autotune ni cambios de ajustes para actualizar. Logs completos
      privados en `.local/`. Se instala también la ayuda compilada actualizada.

Arranque y carga comprobados; navegación física de CFG, Telegram y OTA no se
probaron en esta carga. La integración térmica y sintonía del horno real siguen
pendientes. No se requiere otra prueba del usuario para cerrar esta entrega.


## 2026-12-05 — 1.9.3: estados explícitos del regulador y guía de uso

El usuario pide retirar Modo: PI* y expresar la falta de calibración con palabras;
también quitar la historia del firmware del README público.

- [x] Baseline antes de modificar: 18 ejecutables / 140 grupos PASS y 36 pruebas JS.
      Mismas suites completas aprobadas tras los cambios.
- [x] Primera opción sin prefijo ni asterisco: PI/PID Sin Calibrar si no hay
      parámetros disponibles; Sin Guardar para modo/resultado pendiente con
      parámetros disponibles; Calibrado solo confirmado. Un ensayo nuevo exige
      guardar aunque el modo coincida con el guardado. Histeresis pendiente se
      abrevia HIST. Sin Guardar para entrar completa en 19 columnas.
- [x] Selector Histeresis/PI/PID. Se prueban falta de calibración, cambio de modo
      con calibración, guardado/restauración y resultado nuevo con el mismo modo.
      Elegir sin guardar no escribe ni aplica; el rechazo sin calibración sigue vigente.
- [x] Mockup sincronizado. Chromium sobre exportación /deshidratador/ comprueba
      ambos estados Sin Calibrar/Sin Guardar, guardado sin iniciar, retornos y
      timeout, escritorio/móvil sin desborde, once grafos y galería sin errores JS/HTTP.
- [x] 30 SVG actuales desde Display.cpp, incluido ejemplo adicional de Sin Guardar;
      captura HTML actual del editor. README explica estados actuales, sin narrar
      entregas/cargas anteriores ni fases de desarrollo de funcionalidades.
- [x] Notas de compilación, pinout y compatibilidad separadas en REFERENCIA_TECNICA;
      se conservan límites de downgrade relevantes fuera de la guía de uso.
      README principal recibe la misma limpieza manteniendo sus instrucciones
      correspondientes al firmware de main; no se integra firmware nuevo.
- [x] Build ESP32: sketch 1.315.271 bytes, aplicación 1.315.424 / 1.966.080
      (66,91 %), RAM global 61.152 / 327.680. Dos slots OTA verificados.
- [x] Control, autotune, persistencia y GPIO revisados sin cambios de comportamiento.
      Se modifican presentación y documentación; ayudas/comandos revisados sin cambios.

Durante la fase de PC no se cargó firmware ni se enviaron órdenes al equipo.
La carga posterior de 1.9.3 se registra abajo. Publicación pre-release,
README y Pages según runbook; no se marca ninguna prueba física por simulación.


### Carga USB de 1.9.3, 2026-12-05

Por orden explícita «subilo/release y al esp32», con la release ya publicada:

- [x] `make usb PORT=...` por CP2102 único by-id y `sg dialout`, código 0.
      Aplicación 1.315.424 bytes y RAM global 61.152. Hashes verificados,
      bootloader/particiones coincidentes, reset RTS final. Sin erase-all ni NVS borrada.
- [x] Captura serie pasiva antes/después: CALENTANDO, 28 C/10 h, contador 0 ms
      guardado y restante 36.000.000 ms; sensorOK/RTC/NVS/WDT=1 y WiFi=1.
- [x] HISTERESIS, potencia ordenada 100 %, SIN SINTONIZAR; ventilador ordenado ON,
      cooldown=0. Son órdenes GPIO, no medidas de contactos/corriente.
- [x] Sin PARAR, INICIO, autotune ni cambios de ajustes para actualizar. Logs privados
      en `.local/`. Firmware idéntico al tag v1.9.3; este registro no cambia el binario.
- [x] README de uso y README principal revisados sin cambios: ya describen las guías
      actuales y no se añade una cronología de cargas a la documentación de usuario.
      Notas de release actualizadas con el resultado y sitio reexportado desde este cierre.

Arranque y carga reales comprobados; navegación física de LCD, bot y OTA no se
probaron en esta carga. La validación térmica real sigue pendiente de integrar el
horno. No se inicia autotune en el banco sin horno.


## 2026-12-06 — 1.9.4: FIN grande al completar el ciclo

Solicitud: FIN de la altura de los números grandes, centrado; el primer giro o
pulsación lo cierra sin otra acción y no reaparece para ese ciclo.

- [x] Baseline antes de modificar: 18 ejecutables / 140 grupos PASS y 36 pruebas JS.
- [x] Final: 18 ejecutables / 145 grupos PASS y 39 pruebas JS. Cobertura de
      primer giro/pulsación sin acciones, foco conservado, no repetición por tiempo,
      segundo gesto normal, rearme con ciclo nuevo y último paso de programa.
- [x] FIN ocupa filas 2/3, columnas 4..15, sin texto adicional ni cursor. Reutiliza
      CGRAM 2–5 y agrega solo diagonal 7 al inicializar; WiFi 1 y segmentos 2–6 no
      se redefinen durante el uso. Fuente nativa y mockup verificadas.
- [x] Aviso solo por transición activa→Done observada. PARAR, pasos intermedios,
      autotune y Done restaurado no generan un aviso nuevo. Ninguna marca de UI
      se guarda en NVS. Cerrar FIN no cambia contador, fase ni cooldown.
- [x] Menús/borradores no son tapados; interacción allí reconoce el aviso pendiente.
      Fallas, sensor inválido y OTA tienen prioridad y no reactivan el cartel al salir.
      Carrera fin/input antes del refresco consume exactamente un gesto.
- [x] Build real: sketch 1.315.731 bytes; aplicación 1.315.872 / 1.966.080 (66,93 %),
      RAM global 61.160 / 327.680. Dos slots OTA verificados. El primer proceso de
      build devolvió SIGTERM tras emitir el resumen completo; repetición terminó
      con código 0 y los mismos tamaños, sin modificar fuentes.
- [x] Chromium exportado /deshidratador/: FIN real por finalización simulada,
      primer gesto y no repetición, relé OFF/ventilador ON, CFG y control previos,
      escritorio/móvil sin desborde, once grafos y galería 400 celdas con ejemplo FIN.
      Sin errores JS/HTTP. Revisión visual del rótulo centrado y legible.
- [x] README, mapa, simulador, galería e ilustraciones actuales: 32 SVG desde
      Display.cpp, incluidos FIN y principal después de cerrarlo. Ayudas LCD/Telegram
      revisadas sin cambios: el cartel no agrega órdenes ni acciones de control.
- [x] Oven, migraciones, NVS, red, watchdog y GPIO revisados sin cambios. Sus pruebas
      originales permanecen aprobadas. Solo cambian presentación y reconocimiento local.

Durante la fase de PC no se cargó firmware ni se enviaron órdenes al equipo.
La carga posterior de 1.9.4 se registra abajo. La prueba de FIN completo es simulada
en PC, no en el horno real. Publicación pre-release, README y Pages según runbook.


### Carga USB de 1.9.4, 2026-12-06

Por orden explícita «cargalo en el esp32»:

- [x] Puerto CP2102 único por by-id, acceso `sg dialout`; `make usb PORT=...`
      terminó con código 0. Aplicación 1.315.872 bytes, RAM global 61.160.
      Hashes verificados, bootloader/particiones coincidentes y reset RTS final.
      Sin borrado de flash/NVS ni cambios de permisos del dispositivo.
- [x] Serie pasiva antes/después: FINALIZADO, objetivo 23 C, 10 h, contador
      36.000.000 ms y restante 0; sensorOK/RTC/NVS/WDT/WiFi=1.
      Esos ajustes y el fin ya estaban presentes antes de la carga: no se cambiaron.
- [x] Resistencia ordenada OFF y potencia 0 %, HISTERESIS, SIN SINTONIZAR.
      Ventilador inicialmente OFF; al restaurar Done se abrió el cooldown previsto.
      Captura posterior confirma ventilador ordenado OFF y cooldown=0 otra vez,
      sin enviar PARAR ni otra orden de control. Son órdenes GPIO por telemetría,
      no una medición de contactos, corriente o flujo.
- [x] Sin INICIO, autotune, edición de ajustes ni manipulación de fase/contador.
      Logs completos privados en `.local/`; fuentes Horno idénticas al tag v1.9.4.
- [x] README de uso/principal y ayudas revisados sin cambios: no se añade una
      cronología de cargas al README público. Registro y notas de release actualizados,
      sitio reexportado desde el commit documental y build de Pages verificado.

Carga y arranque reales comprobados; no se forzó una finalización ni se verificó
FIN físicamente en esta carga. El ciclo restaurado ya estaba finalizado y no debe
crear un aviso FIN nuevo. Quedan los ensayos térmicos para la integración del horno.


## 2026-12-23 — 1.9.5: recuperación local y diagnóstico por Telegram

- Pruebas nativas aprobadas con 147 bloques PASS. Se verifican confirmación y
  rechazo visible, exclusión OTA, comprobaciones de salud, guardado antes de
  liberar la fase y salidas OFF. Una escritura fallida deja ERROR MEMORIA.
- Las 39 pruebas JavaScript y Chromium sobre la exportación pasaron.
- Build ESP32 aprobado. Aplicación 1318288 de 1966080 bytes y RAM global 61328 bytes.
- Telegram recibe los diagnósticos por la cola de avisos y los muestra en /estado.
  Una falla restaurada sin diagnóstico previo indica que su causa no fue registrada.
  No se cambia el formato de NVS. La autorización de comandos remotos sigue vigente.
- Compilación y simulación en PC. El usuario hará la actualización OTA en el
  horno integrado. Entrega real de Telegram y recuperación física pendientes.

## 2026-12-23 — 1.9.6: recuperación del LCD tras la primera conmutación

En el horno integrado el usuario observó caracteres aleatorios al iniciar.
El control siguió funcionando y aceptó la parada por Telegram. El RTC siguió
normal y reiniciar el equipo recuperó el LCD.

La recuperación se programa 300 ms después del primer ON del ventilador o
calefactor del ciclo o autotune. Se agrupan flancos cercanos. Se resincroniza
el HD44780 por pasos, se repone CGRAM y se redibuja. Si una transacción I²C
falla, se corta el intento. No se llama a la inicialización de la biblioteca
en marcha. Temporización, salidas y persistencia siguen a cargo del control.

- 149 bloques nativos y 39 pruebas JavaScript aprobados. Hay cobertura de
  flancos cercanos y separados, pulsos posteriores, cancelación, rollover,
  secuencia I²C, redibujado y fallo de comunicación.
- Chromium aprobado con la exportación 1.9.6.
- Falta comprobar si el aviso visual desaparece en el horno real. La prueba
  de PC comprueba la recuperación lógica, sin reproducir la perturbación física.
- Build ESP32 aprobado. Aplicación 1.318.992 de 1.966.080 bytes y RAM global
  de 61.344 bytes. Dos slots OTA verificados.

## 2026-12-23 — 1.9.7: 15 segundos para PID-Autotune

El usuario confirmó en el horno integrado que los caracteres se alteraron al
arrancar y el LCD volvió rápidamente a mostrar texto legible por sí solo con
la 1.9.6. Observación informada por el usuario, sin instrumentación eléctrica.

PID-Autotune y sus subpantallas tienen 15 s de inactividad, incluso la
confirmación y el rechazo de una operación. CFG conserva 5 s. El vencimiento
no inicia ni cancela un ensayo. El borrador se descarta sin guardar.

- Pasaron 150 bloques de pruebas nativas y 39 de JavaScript. Se comprobó que
  la confirmación permanece abierta y vence a los 15 s sin emitir una acción.
  Los ensayos iniciados siguen activos al vencer la vista de parámetros.
- Chromium verificó la exportación y la confirmación de autotune.
- Build ESP32 aprobado. Aplicación 1.319.040 de 1.966.080 bytes y RAM global
  de 61.344 bytes. La prueba física de esta versión queda pendiente.

## 2026-12-23 — 1.9.8: recuperación del LCD desde Telegram

El comando exacto /pantalla pasa por la lista permitida y los controles de
chat, remitente y antigüedad. El loop del ESP32 solicita la resincronización y
avisa el resultado por la cola de Telegram. Se admite durante ciclos, fallas y
autotune. Se rechaza durante una transferencia OTA. La solicitud no cambia
fase, tiempo, ajustes, salidas ni NVS. Se conserva la política del sensor.

- Pasaron 150 bloques nativos y 39 pruebas JavaScript. El comando se verifica
  en la política de Telegram. El LCD diferencia recuperación completada de un
  fallo de comunicación y conserva el redibujado en la prueba de I²C.
- Chromium aprobó la exportación. Build ESP32 aprobado con aplicación de
  1.319.424 bytes y RAM global de 61.344 bytes. Dos slots OTA verificados.
- La ejecución física y la recepción por el bot real quedan pendientes.

## 2026-12-23 — 1.9.9: detalle de SIN ESTABILIDAD en Telegram

El aviso de autotune identifica el criterio que falló y muestra la medición.
El estado de Telegram conserva las cuatro parejas evaluadas de amplitud y
período mientras el resultado del ensayo siga en RAM. El primer período
transitorio queda fuera de esas cuatro parejas. Los umbrales y las protecciones
del ensayo se conservan.

- Pasaron 151 bloques nativos y 39 pruebas JavaScript. Se comprobaron una
  oscilación inestable simulada, período variable y promedios fuera de rango.
- Chromium verificó la exportación. Build ESP32 aprobado con aplicación de
  1.320.688 bytes y RAM global de 61.368 bytes. Dos slots OTA verificados.
- Queda probar la entrega del aviso por el bot real tras actualizar el horno.

## 2026-12-23 — 1.9.10: recuperar el LCD al detener y apagar el ventilador

Se programa la resincronización 300 ms después de una parada o fin de ciclo
o autotune y después de la orden OFF al ventilador, incluso al final del
enfriamiento. Las conmutaciones próximas agrupan la recuperación. Los pulsos
normales del SSR quedan fuera del disparo.

- Pasaron 151 bloques nativos, 39 pruebas JavaScript y Chromium. Se probaron
  parada simultánea, apagado posterior del ventilador y ausencia de repetición.
- Build ESP32 aprobado. Aplicación 1.320.752 de 1.966.080 bytes y RAM global
  de 61.376 bytes. Dos slots OTA verificados.
- Pendiente probar el comportamiento y los avisos Telegram en el horno real.

## 2026-12-23 — 1.9.11: resincronización del LCD y redescubrimiento de OTA

- Pasaron 151 bloques nativos y 39 pruebas JavaScript. Se comprobaron ráfagas
  del encoder, intervalo mínimo, recuperación periódica, prioridad de las
  conmutaciones, rollover y exclusión de OTA durante el enfriamiento.
- Chromium verificó los 11 diagramas, el simulador y la galería exportados.
  Ayuda LCD y `/pantalla` revisadas. Los comandos y las ayudas siguen vigentes.
- Build ESP32 aprobado. Aplicación de 1.321.824 / 1.966.080 bytes (67,23 %) y
  RAM global de 61.384 bytes. Dos slots OTA verificados.
- Pendiente verificar en el horno la resincronización y el redescubrimiento de
  OTA tras PARAR y tras fin natural con el ventilador apagado.

## 2026-12-23 — 2.0.0: integración en main

- Pasaron 151 bloques nativos y 39 pruebas JavaScript. El autotune rechaza
  amplitud media de 0,69 °C y admite 0,70 °C con período estable. Se conservan los
  criterios de estabilidad, límites térmicos y el formato persistente.
- Chromium verificó las tres vistas exportadas, diagramas, navegación, LCD y
  galería. Se regeneraron las 32 ilustraciones del README desde el firmware.
- Build ESP32 aprobado con aplicación de 1.321.840 / 1.966.080 bytes (67,23 %)
  y RAM global de 61.384 bytes. Dos slots OTA verificados.
- La última carga comprobada en el horno fue 1.9.11 por OTA desde Debiandev.
  El ESP32 confirmó la transferencia y volvió a anunciar OTA tras reiniciar.
  La carga de 2.0.0 y su validación en el horno quedan pendientes.

## 2026-12-23 — 2.0.1: estado periódico por Telegram

- 153 bloques C++ y 39 pruebas JavaScript aprobados. Se verificaron comandos
  válidos e inválidos, vencimiento del intervalo, apagado, reinicio de la espera
  con otro ciclo y desborde de millis. Chromium verificó el sitio exportado.
- Build ESP32 aprobado. Aplicación 1.323.504 / 1.966.080 bytes y RAM global de
  61.384 bytes. Dos slots OTA verificados.
- Pendiente confirmar la entrega programada en el bot y ESP32 reales.

## 2026-12-23 — 2.0.2: fallas del ciclo en el estado por Telegram

- Pasaron 154 bloques C++ y 39 pruebas JavaScript. Se verificaron episodios de
  sensor, sobretemperatura, memoria y sistema, deduplicación, conservación al
  reanudar, reinicio del recuento al empezar otro ciclo y conservación del plazo
  del aviso tras una pausa del mismo ciclo.
- Chromium verificó el sitio exportado. Build ESP32 aprobado. Aplicación de
  1.323.888 / 1.966.080 bytes (67,34 %) y RAM global de 61.416 bytes. Dos slots OTA
  verificados.
- Pendiente confirmar el resumen en el bot y ESP32 reales.

## 2026-12-23 — 2.0.3: reanudación automática tras fallas de sensor prolongadas

- Pasaron 154 bloques C++ y 39 pruebas JavaScript. Se simularon desconexiones de
  30 segundos y una hora, lecturas intermitentes, reinicio normal y por watchdog
  con una pausa guardada, cancelación por PARAR y errores de guardado al retomar.
  El ciclo recuperó su fase, paso y tiempo tras confirmar lecturas estables.
- El estado periódico conserva la cuenta de episodios sin generar un aviso
  individual de recuperación. Chromium verificó el sitio exportado.
- Build ESP32 aprobado. Aplicación de 1.323.664 / 1.966.080 bytes (67,33 %) y RAM
  global de 61.400 bytes. Dos slots OTA verificados.
- Pendiente comprobar el comportamiento en el horno y con el bot real.

## 2026-12-24 — 2.0.4: detalle de fallas y avisos

- Pasaron 155 bloques C++ y 39 pruebas JavaScript. Se verificó el decodificado
  del DS18B20, distinción de CRC y patrones de diagnóstico, conservación del
  primer síntoma por episodio, lectura vencida y temperatura de disparo.
  Las pruebas de autotune distinguen el límite total del límite por tramo.
- Chromium verificó el sitio exportado. Build ESP32 aprobado con una aplicación
  de 1.325.696 / 1.966.080 bytes (67,43 %) y RAM global de 61.496 bytes.
  Dos slots OTA verificados.
- Queda verificar con la sonda real la clasificación de pérdidas de comunicación
  y la entrega de los avisos por Telegram.

## 2026-12-24 — 2.0.5: unidad de tiempo en Telegram

- Estado y aviso periódico muestran `h` tras el tiempo transcurrido y restante,
  conservando horas:minutos. El mantenimiento pendiente de programas usa la
  misma unidad.
- Pasaron 155 bloques C++, 39 pruebas JavaScript y la revisión de la web
  exportada en Chromium. Build ESP32 aprobado. Aplicación de 1.325.712 bytes
  y RAM global de 61.496 bytes. Dos slots OTA verificados.

## 2026-12-24 — 2.0.6: relectura de CRC y carga OTA de la última versión

- Pasaron 156 bloques C++ y 39 pruebas JavaScript. Se verificaron la reutilización
  de la ROM, la relectura única por CRC, la redetección tras fallar ambos intentos
  y la protección existente ante muestras vencidas. Chromium verificó el sitio
  exportado.
- Build ESP32 aprobado con aplicación de 1.326.016 bytes y RAM global de 61.528
  bytes. Ambos slots OTA verificados. La carga y la prueba física quedan pendientes.

## 2026-12-24 — 2.0.7: recuperación del LCD ante errores I²C

- 158 bloques C++ y 39 pruebas JavaScript aprobados. El doble del PCF8574
  comprobó el redibujado diferencial, los NACK en texto y cursor, la recuperación
  con restauración de CGRAM y cursor, y el reintento espaciado. El planificador
  comprobó los plazos de conmutación, encoder, resistencia activa y reposo.
- Chromium verificó el sitio exportado. Build ESP32 aprobado con aplicación de
  1.325.008 / 1.966.080 bytes (67,39 %) y RAM global de 61.512 bytes. Dos slots OTA
  verificados.
- Queda verificar en el horno el bus compartido LCD/RTC a 50 kHz y la frecuencia
  de caracteres mezclados con las cargas reales.

## 2026-12-24 — 2.0.8: ROM fija y telemetría del DS18B20

- 161 bloques nativos y 39 pruebas JavaScript aprobados. Se verificaron un
  reintento de CRC, ROM fija tras errores, las tres etapas de presencia,
  denominadores por conmutación, pausas y últimos episodios. Se comprobó el
  formato del beacon con datos de ejemplo, incluidos los incrementos.
- Compilación ESP32: 1.328.624 / 1.966.080 bytes (67,58 %) y RAM global de
  61.872 bytes. Dos slots OTA verificados. Chromium comprobó el sitio exportado.
- Pendiente verificar en el horno el reemplazo de sonda detectado en arranque
  y las estadísticas reales por Telegram.

## 2026-12-24 — 2.0.9: `/resumir`, reanudar un ciclo detenido

- 164 bloques nativos y 39 pruebas JavaScript aprobados. Se verificó que una
  parada manual o de programa conserve fase, contador, índice y pasos congelados
  tras un reinicio normal, y que al retomar el registro vuelva al formato 3.
  También los
  rechazos por reserva OTA, lectura vencida, guardado fallido y ciclo inexistente,
  y que Detener durante una interrupción de sensor cancele la reanudación
  automática sin perder el avance.
- Una sonda adicional, no versionada, comprobó PARAR durante la barrera de paso
  de un programa, la caída del sensor y los 85 °C estando parado, el mínimo OFF
  de 10 s al retomar, el formato 4 con datos incoherentes, un reinicio con
  parada guardada, el desborde de `millis()` y el RESET local tras una falla con
  parada manual.
- Compilación ESP32: 1.329.392 / 1.966.080 bytes (67,62 %) y RAM global de
  61.896 bytes. Dos slots OTA verificados. Chromium comprobó el sitio exportado
  bajo `/deshidratador/`: CFG con v2.0.9, simulador, autotune sintético, FIN,
  galería, once grafos y la tabla de estados con `/resumir`, en 1440 y 390 px
  sin desborde ni errores JS/HTTP.
- Ayuda LCD revisada sin cambios: «PARAR cancela todo» sigue siendo cierto en el
  equipo, que no ofrece reanudación local; `/resumir` es solo de Telegram.
- Pendiente verificar en el horno y con el bot real: Detener y luego `/resumir`
  conservando tiempo y paso, también tras un reinicio o una actualización OTA,
  y el aviso «Ciclo detenido guardado» en `/estado`.

## 2026-12-24 — 2.0.10: teclado de Telegram con Resumir y Temp ±5

- 165 bloques nativos y 39 pruebas JavaScript aprobados. Se agregó el bloque de
  botones de temperatura: solo acepta `Temp +1`, `Temp -1`, `Temp +5` y `Temp -5`.
  El asistente de recetas comprobó que esos textos no entran al borrador y que
  llega intacto hasta Guardar; `/resumir` y el texto `Resumir` se aceptan juntos.
- Se validó el JSON del teclado principal: trece botones en cinco filas, con
  Resumir a la derecha de Detener y Temp -5 / Temp +5 alrededor de los ±1, dentro
  del búfer de 512 bytes.
- Compilación ESP32: 1.329.616 / 1.966.080 bytes (67,63 %) y RAM global de
  61.896 bytes. Dos slots OTA verificados. Chromium comprobó el sitio exportado
  bajo `/deshidratador/` con `v2.0.10` en CFG: veinte columnas por fila, simulador,
  autotune sintético, FIN, galería, once grafos y la tabla de estados, en 1440 y
  390 px sin desborde ni errores JS/HTTP.
- Sin cambios en control, persistencia ni protecciones. Ayuda LCD revisada sin
  cambios: el teclado de Telegram no aparece en el LCD.
- Pendiente verificar en el horno y con el bot real: la disposición nueva del
  teclado, Resumir tras Detener, Temp ±5 con un ciclo manual en marcha y el
  rechazo de un paso que deje el objetivo fuera de 20–80 °C.

## 2026-12-24 — 2.0.11: asistente de Telegram que dice qué espera

- 166 bloques nativos y 39 pruebas JavaScript aprobados. El bloque nuevo del
  asistente comprobó que cada pedido anuncia las respuestas aceptadas (letra,
  temperatura 20–80, horas 1–99, programa P01–P10, menú, nombre, pasos y
  confirmación), que un texto no entendido repite lo recibido y las opciones de esa
  etapa sin mencionar campos de otras, que Revisar dos veces en la confirmación
  repite el mismo resumen, que un atajo avisa el borrador descartado (subprograma,
  pasos o nombre), que un programa vacío no se selecciona, que los atajos mal
  formados muestran su formato y que tras Guardar se informa qué se guardó y vuelve
  el teclado principal.
- Se reprodujo con el código del asistente la secuencia informada (cargar A-B-C,
  Revisar, un texto suelto y `/nombre`): ahora cada respuesta indica opciones y la
  confirmación empieza con «Vas a guardar este programa:».
- Compilación ESP32: 1.332.368 / 1.966.080 bytes (67,77 %) y RAM global de
  61.896 bytes. Dos slots OTA verificados. Chromium comprobó el sitio exportado
  bajo `/deshidratador/` con `v2.0.11` en CFG, en 1440 y 390 px sin desborde ni
  errores JS/HTTP.
- Sin cambios en control, persistencia ni protecciones. La ayuda LCD no cambia.
- Pendiente verificar en el horno y con el bot real: los textos nuevos del
  asistente, el aviso por borrador descartado y la vuelta al teclado principal tras
  Guardar.

## 2026-12-24 — 2.0.12: rechazos de Telegram con rango, motivo y paso siguiente

- 167 bloques nativos y 39 pruebas JavaScript aprobados. El bloque nuevo comprobó los
  textos de rechazo del bot: temperatura 20–80, horas 1–99 y pasos ±1/±5 con el valor
  actual; modo programa con `/manual`; inicio rechazado por ciclo activo, falla de
  sensor, sobretemperatura, sistema, falta de lectura fresca, biblioteca cambiada o
  watchdog; detener sin ciclo (también con parada guardada); `/resumir`, `/reanudar` y
  `/reset_sensor` con su estado (enfriamiento, sensor inestable, sensor recuperado,
  parada manual, sin ciclo); `/pantalla` y OTA; biblioteca (cambio, uso, vacío, rango)
  y autotune. Un motivo sin detalle conserva `rejectText`, que sigue compartido con el
  LCD de 20 columnas.
- El control de inicio diferencia ahora los motivos (biblioteca, memoria, watchdog,
  ciclo/falla, lectura vencida, reserva ocupada) y la respuesta incluye si hay una OTA
  en curso.
- Compilación ESP32: 1.336.192 / 1.966.080 bytes (67,96 %) y RAM global de 61.896
  bytes. Dos slots OTA verificados. Chromium comprobó el sitio exportado bajo
  `/deshidratador/` con `v2.0.12` en CFG, en 1440 y 390 px sin desborde ni errores
  JS/HTTP.
- Sin cambios en el conteo, la persistencia ni las protecciones. La ayuda LCD no
  cambia.
- Pendiente verificar en el horno y con el bot real: los textos de rechazo de órdenes
  sueltas (rango, condición y paso siguiente).

## 2026-12-24 — 2.0.13: recuperación del sensor sin ciclo y espera de temperatura

- 180 bloques nativos y 39 pruebas JavaScript aprobados. Bloques nuevos: una falla de
  sensor estando parado vuelve a Idle sola tras tres lecturas frescas <83 °C durante
  2 s, con NVS y reserva OTA y guardado verificado; OTA o hardware no sano bloquean
  sin limpiar la falla; guardado fallido deja StorageFault con salidas OFF; se
  conserva una parada voluntaria guardada y `/resumir`; en finalizado con
  enfriamiento el ventilador sigue acotado sin calor; con ciclo suspendido manda la
  reanudación del ciclo; sobretemperatura sigue enclavada; un SensorFault restaurado
  se recupera tras confirmar. El LCD comprobó ERROR SENSOR sin lectura, REVISANDO con
  `[ESPERE]` durante la confirmación y que no ofrece diálogo de RESET para SensorFault
  (sigue para EXCESO TEMP y ERROR SISTEMA).
- Tiempo de espera de temperatura: se probó en manual, en programa por paso (subida y
  bajada), tras parar y retomar, tras reinicio sin sumar apagado/arranque, con
  desborde de millis, durante SensorFault y sin alterar el contador ni la fase
  guardados.
- Compilación ESP32: 1.336.704 / 1.966.080 bytes (67,99 %) y RAM global de 61.896
  bytes. Dos slots OTA verificados. Chromium comprobó el sitio exportado bajo
  `/deshidratador/` con `v2.0.13` y la tabla de estados actualizada.
- Ayuda de Telegram, README, AGENTS, TELEGRAM_PROGRAMAS, mapa y simulador
  actualizados (el LCD ya no muestra RESET SENSOR; la ilustración pasó a
  `revisando-sensor.svg`).
- Pendiente verificar en el horno y con el bot real: la recuperación sola con el
  horno parado, la línea de tiempo de espera en `/estado` y el aviso de recuperación.

## 2026-12-24 — 2.0.14: informe de estado llano y `/debug`

- 188 bloques nativos y 39 pruebas JavaScript aprobados. El bloque nuevo del informe
  comprobó, con el código real, el texto de cada situación: ciclo manual en marcha
  sin siglas ni líneas técnicas; programa esperando subir o bajar la temperatura con
  «Lleva calentando/enfriando hh:mm» y cuándo empieza a contar; calentamiento manual;
  programa en marcha con tiempo del paso y mantenimiento pendiente; parado con ciclo
  guardado, finalizado y enfriando; sin lectura ni reloj; autotune; cada falla con su
  indicación simple; fallas del ciclo solo como total salvo tipos mixtos; truncado
  seguro del texto. `/debug` solo acepta el texto exacto.
- El bloque técnico (fase interna, GPIOs, regulador, RTC/OTA, diagnóstico, fallas por
  tipo, telemetría de sonda y autotune) conserva el formato anterior y solo se agrega
  con `/debug`; la preferencia se guarda y relee en `horno-net/debug-report`.
- Compilación ESP32: 1.339.552 / 1.966.080 bytes (68,13 %) y RAM global de 61.896
  bytes. Dos slots OTA verificados. Chromium comprobó el sitio exportado bajo
  `/deshidratador/` con `v2.0.14` y los nodos del mapa que mencionan `/debug`.
- Sin cambios en control, persistencia térmica ni protecciones. LCD sin cambios.
- Pendiente verificar con el bot real: el informe normal, `/debug` alternando y que
  se recuerde tras un reinicio.

## 2026-12-25 — 2.0.15: prueba de campo sin resincronización periódica del LCD

- 188 bloques nativos y 39 pruebas JavaScript aprobados. `LcdRecovery` ya no
  dispara por tiempo: se comprobó que ni 90 s de resistencia activa ni una hora
  de ciclo la disparan, que los pulsos del SSR no la rearman y que siguen
  actuando el primer ON de cada salida, parar/finalizar, el apagado del
  ventilador de enfriamiento y el gesto del encoder (15 s entre recuperaciones),
  con desborde de millis.
- Diagnóstico nuevo en RAM: `Display` cuenta las transmisiones fallidas y las
  resincronizaciones completadas; `/debug` los informa. Se comprobó con el doble
  del bus que un NACK en la recuperación, un NACK de trama y un NACK de cursor
  suman un error cada uno y que cada secuencia completa suma una
  resincronización.
- Compilación ESP32: 1.339.648 / 1.966.080 bytes (68,14 %) y RAM global de
  61.904 bytes. Dos slots OTA verificados. Chromium comprobó el sitio exportado
  con `v2.0.15`.
- Es una prueba de campo pedida por el usuario para saber si el bus a 50 kHz
  resuelve por sí solo los caracteres mezclados. Sin control, persistencia ni
  protecciones modificados.
- Pendiente en el horno (no ejecutado; resuelto en «Prueba de campo del LCD:
  confirmada»): un ciclo completo mirando el LCD, sobre todo con la resistencia
  conmutando, y leer en `/debug` los errores de I²C y las resincronizaciones. Sin caracteres mezclados y cero errores:
  confirmado. Sin caracteres mezclados pero con errores: el bus sigue fallando y
  lo arregla la recuperación por error. Con caracteres mezclados: restaurar la
  resincronización periódica.

## 2026-12-25 — scripts de OTA: reutilizar la compilación y no volver a pedir la clave

- `scripts/ota-latest.sh` conserva `.local/ota-latest` con la compilación de la última
  release y un sello de tag, `Secrets.h` y CLI. Comprobado en Debiandev con
  `--build-only`: la primera corrida compiló v2.0.15 en 1 min 6 s; la segunda
  reutilizó el binario en 1,5 s; modificar `Secrets.h` forzó recompilar y al
  restaurarlo recompiló y dejó la caché válida otra vez. No se envió nada al horno.
- `scripts/ota.py` toma la clave OTA de `OTA_PASSWORD`, si no de `Horno/Secrets.h`
  y solo si falta la pide de forma oculta; se probó la precedencia y la
  decodificación de escapadas del literal sin imprimir el valor.
- Se retiró el registro de un worktree temporal varado de una corrida anterior
  interrumpida.

## 2026-12-26 — 2.0.16: avisos de sensor sin ciclo solo con `/debug`

- 189 bloques nativos y 39 pruebas JavaScript aprobados. Nuevo bloque
  `IdleFaultNotice`: sin `/debug` no avisa si la falla se recupera antes de 60 s; si
  persiste, avisa una vez al cumplirse el minuto y otra al volver; con `/debug` avisa
  al entrar y al volver; cierre al salir de SensorFault; desborde de millis dentro
  del plazo.
- Corrección de la recuperación sin ciclo (defecto de 2.0.13): exigía tomar la
  reserva de control, que durante el enfriamiento ya es del control, y por eso
  esperaba a que terminara el enfriamiento. Ahora solo exige que no haya OTA en
  curso. Se comprobó que recupera con la reserva en poder del control y que la OTA
  en curso la bloquea sin limpiar la falla.
- Se replicó con las funciones reales el registro del usuario: falla de sonda durante
  el enfriamiento sin `/debug` vuelve a PARADO en segundos con 0 mensajes y el
  ventilador sigue; con `/debug`, 2 mensajes; falla breve en parado, 0 mensajes;
  falla persistente, aviso al minuto y aviso al volver; OTA en curso con `/debug`,
  aviso de que volverá solo y luego el de recuperación.
- Compilación ESP32: 1.340.176 / 1.966.080 bytes (68,16 %) y RAM global de 61.920
  bytes. Dos slots OTA verificados. Chromium comprobó el sitio exportado con
  `v2.0.16`.
- Sin cambios en el control térmico, la persistencia ni las protecciones.

## 2026-12-26 — Prueba de campo del LCD (2.0.15) y cierre del informe de debug

- Ejecutado por el usuario en el horno: un ciclo de 14 h con la 2.0.15, sin
  resincronización periódica, sin caracteres mezclados en el LCD.
- Los contadores de ese arranque no se conservaron: el `/estado` con `/debug` llegó
  después de un reinicio (`LCD: 0 errores; 1 resincronización`, que es la del
  arranque, y `Sensor en el ciclo: 0 intentos`, es decir, ningún ciclo desde ese
  arranque). La confirmación numérica queda para el próximo ciclo: leer `/estado`
  con `/debug` antes de reiniciar o actualizar.
- 2.0.17: el bloque de debug termina con el tiempo desde el arranque (para saber
  desde cuándo cuentan los contadores de sensor y LCD) y la versión de firmware
  instalada. Se comprobó el formato con el código real compilado aparte, para más
  y menos de una hora de arranque. Compilación ESP32 aprobada: aplicación de
  1.340.608 / 1.966.080 bytes (68,19 %) y RAM global de 61.920 bytes; dos slots OTA
  verificados. 189 bloques nativos y 39 pruebas JavaScript aprobados. Chromium
  comprobó el sitio exportado con `v2.0.17`. Sin cambios en el control.

## 2026-12-26 — Prueba de campo del LCD: confirmada

- Reporte del usuario con `/debug` en el último aviso periódico del ciclo de 14 h
  (13:50 h transcurridas), producido por el firmware 2.0.15 sin resincronización
  periódica: `LCD: 0 errores de I2C; 12 resincronizaciones desde el arranque`, con
  39.428 intentos de sensor, unas 11 h desde ese arranque (la 2.0.15 se cargó a
  mitad del ciclo y se retomó). El usuario no vio caracteres mezclados.
- Las 12 resincronizaciones son coherentes con eventos previstos y ninguna con un
  error de transmisión: arranque, retoma del ciclo, las cuatro pausas de sensor
  (suspensión y retoma) y gestos del mando.
- Conclusión: el bus a 50 kHz alcanza por sí solo. La resincronización periódica
  queda retirada de forma definitiva y los contadores de `/debug` quedan como
  vigilancia.
- Sensor en ese tramo: 4 fallos de presencia antes de leer en 39.428 intentos,
  ninguno con conmutación de salidas en los 250 ms anteriores; cada pausa duró
  3 s y el ciclo se reanudó solo.
