# Pruebas de la migracion 1.5.0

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
