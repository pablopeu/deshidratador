# Deshidratador ESP32 — 1.6.0

Controlador personal de horno: LCD 20x4, encoder, DS18B20, DS3231 y un rele compartido
por resistencia y ventilador. Un solo firmware, temperatura 20-80 °C y duracion 1-99 h por paso.
Incluye diez subprogramas A-J y diez programas P01-P10 de hasta veinte pasos.
Proyecto personal actualmente en banco, sin horno conectado hasta que el usuario
valide el firmware. Conserva el control local, Telegram y ArduinoOTA. Reglas de mantenimiento y pinout en
[AGENTS.md](AGENTS.md); resultados y banco pendiente en [PRUEBAS](docs/PRUEBAS.md).

Version 1.6.0 en la rama `feature/programas-combinados`: [diseño de subprogramas y ciclos](docs/PLAN_PROGRAMAS.md)
y [mockup de LCD/encoder para navegador](mockup/README.md). `make mockup` muestra
su URL en la red local, sin compilar ni comunicarse con el ESP32.

## Preparar Debian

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

## Primera carga y uso

Para una carga USB autorizada, elegir el puerto real mostrado por
`make ports` (preferir `/dev/serial/by-id/`). Si hay varios, indicarlo explicitamente.
Los puentes USB genericos requieren PORT incluso cuando hay uno solo.
En este banco sin horno se conserva el ciclo activo si asi se autoriza la carga;
no ejecutar PARAR como preparacion ni borrar NVS. Esta entrega no ejecuta carga.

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
durante precalentamiento/marcha y bloquea inicio mientras actualiza.

`build/Horno.ino.bin` es la aplicacion para OTA; no enviar merged.bin.
`make build` muestra flash/RAM y comprueba la tabla de particiones compilada.
Los artefactos contienen claves y quedan excluidos de Git. `make clean` elimina solo
`build/` y `build-baseline/`, sin tocar flash, NVS, secretos ni toolchain.
El monitor serie funciona por USB a 115200; OTA no proporciona monitor remoto.

LCD: girar navega, pulsar edita/confirma; parada local con confirmacion. RESET local
solo con sensor fresco y <83 °C, queda parado. La tercera fila muestra
`[INICIO][CFG][MAN]` e indicador WiFi; al seleccionar programa, MAN cambia a P01.
Los ajustes manuales de temperatura/horas siguen en la principal (borrador 30 s).

MAN abre Subprogramas, Programas, Ayuda Programas y Volver. Crear una letra A-J,
editar temperatura/horas y Guardar. Despues crear P01-P10, Agregar paso y elegir
letras (ejemplo A-B-A-C). Guardar, Seleccionar, Aplicar; INICIO arranca.
Guardar nunca arranca. Las cuatro filas de ayuda se desplazan con el encoder;
pulsar vuelve. Todo el arbol MAN tiene timeout de **20 s** sin interaccion.

Cada paso espera alcanzar su temperatura antes de contar. Si debe bajar, la
salida compartida permanece OFF hasta cruzar el objetivo; no hay enfriamiento
forzado. A=2h/80°C, B=3h/50°C y C=4h/60°C hacen A-B-A-C de 11h de mantenimiento,
mas esperas termicas. Al iniciar se copia la secuencia completa; editar la
biblioteca no cambia ese ciclo. PARAR cancela todo y otro INICIO vuelve a A.
En combinado los campos son de lectura; Volver a manual aparece dentro de
Programas cuando esta inactivo, recuperando los ajustes manuales anteriores.
Una edicion de biblioteca exige volver a seleccionar antes del proximo inicio.

CFG conserva Reloj RTC, WiFi, Tiempo/version y agrega `[Ayuda]     [Volver]`
en la cuarta fila, con Volver alineado a la derecha. CFG y sus subpantallas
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

Telegram conserva @deshidratabot y /start, /estado, /iniciar, /detener, /temp N,
/time N y teclado. Solo usuario/remitente privado autorizado y mensajes recientes.
Requiere hora RTC/NTP valida y TLS. La perdida de WiFi no detiene el control.
/iniciar ejecuta el modo seleccionado; /detener cancela todo. /estado informa
programa, paso y mantenimiento pendiente. /temp y /time se rechazan en modo
programado; la biblioteca se crea/edita solo localmente con el encoder.

## Persistencia y recuperacion

Registro canonico `horno/run-v2`: 320 bytes little endian y checksum FNV-1a,
incluye el Record v1 intacto (28 bytes), modo, ajustes manuales, pasos congelados,
indice y contador. Biblioteca `horno-prog/library-v1`: 940 bytes, una escritura
completa y verificada por Guardar/Borrar, sin reescribirla en checkpoints.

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
necesita nuevo inicio explicito. ERROR SENSOR requiere RESET local aunque la lectura
se recupere. ERROR MEMORIA/SISTEMA requiere diagnostico: guardar logs privados,
revisar NVS/watchdog y resolver la causa; no borrar flash ni credenciales como primer
recurso. El firmware no ofrece reset remoto de fallas ni reformateo automatico.

## Compilar esta release en otra computadora

Usar el tag completo, no copiar solamente Horno.ino: necesita todos los headers,
Display.cpp e Input/OvenNetwork del mismo tag. La rama main conserva la version anterior.

```sh
git clone https://github.com/pablopeu/deshidratador.git
cd deshidratador
git switch --detach v1.6.0
make setup
# Traer por un canal privado el Horno/Secrets.h vigente; no publicarlo.
chmod 600 Horno/Secrets.h
make test
make build
```

Secrets.h no esta en GitHub ni en los archivos de fuentes de la release. Si se
parte de Secrets.example.h, completar las claves AP/OTA vigentes; vacias no
compilan. Token/chat y credenciales WiFi permanecen en la NVS del ESP32, no se
solicitan otra vez. Este Debian no tiene ESP32 conectado; la entrega 1.6.0 no
incluye carga ni validacion fisica. Las instrucciones de carga siguen requiriendo
una orden explicita y puerto correcto.

## Historial y publicacion

[Notas historicas](docs/HISTORIA.md) archivadas, saneadas y potencialmente obsoletas.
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
