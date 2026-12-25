# Compilación, instalación y referencia técnica

Esta referencia describe el firmware de esta rama. Para manejar el controlador,
consultá la [guía de uso](../README.md). Las versiones publicadas están en
[Releases](https://github.com/pablopeu/deshidratador/releases); la evidencia de
validación y los ensayos pendientes están en [PRUEBAS](PRUEBAS.md).

## Hardware y salidas

ESP32 WROOM-32 NodeMCU de 38 pines, flash 4 MB, LCD 20x4 I2C 0x27, DS3231 0x68,
DS18B20 a tres hilos y encoder rotativo con pulsador.

| Señal | GPIO |
| --- | --- |
| SDA / SCL | 21 / 22 |
| Encoder A / B / SW | 19 / 18 / 17 |
| DS18B20 DQ | 16 |
| Relé del ventilador | 23 |
| SSR de la resistencia | 4 |

El LCD y el RTC comparten Wire a 50 kHz. El firmware comprueba las
transmisiones al PCF8574 y puede resincronizar el LCD sin reiniciar el bus.

Ambas salidas son activas HIGH. GPIO 4 pertenece al mismo lateral del NodeMCU
que las conexiones del sensor y encoder. El ventilador se ordena ON antes de
permitir calor; la resistencia se apaga antes de detener el ventilador. El
firmware informa órdenes GPIO, no mide contactos, corriente ni flujo de aire.
Pinout y contratos completos en [AGENTS.md](../AGENTS.md).

## Preparar Debian y compilar

Herramientas: Git, Bash, make, g++, Python 3, curl, ca-certificates, unzip y
avahi-utils. Arduino CLI oficial y versiones exactas de core/bibliotecas en
[toolchain.lock](../toolchain.lock). No hace falta PlatformIO ni un IDE.

```sh
make setup
# Solo en una copia nueva, preparar las claves locales sin publicarlas:
cp -n Horno/Secrets.example.h Horno/Secrets.h
chmod 600 Horno/Secrets.h
make test
node --test tests/*.test.cjs
make build
make ports
```

`make setup` es idempotente y aísla bibliotecas en `.arduino/sketchbook`; no
modifica la configuración global ni carga firmware. No reemplazar Secrets.h si
ya está preparado. Las credenciales WiFi y Telegram permanecen en NVS; los campos
vacíos del portal conservan los valores existentes. El identificador autorizado
es el del usuario de Telegram, no el del bot.

FQBN: `esp32:esp32:esp32:PartitionScheme=min_spiffs`, dos slots OTA de 1.966.080
bytes. No usar Huge APP ni erase-all. `make build` comprueba la tabla compilada y
el tamaño de aplicación. OTA no cambia la tabla física de particiones.

Para reproducir una entrega, obtener el tag completo desde Releases: el INO necesita
los headers y archivos C++ correspondientes. No mezclar archivos de entregas distintas.
Los binarios contienen claves y quedan excluidos de Git, igual que Secrets.h.

## Carga USB autorizada

Elegir el puerto real de `make ports`, preferentemente por `/dev/serial/by-id/`.
Si hay varios, especificarlo. Los puentes USB genéricos requieren puerto explícito.

```sh
make usb PORT=/dev/ttyUSB0
make monitor PORT=/dev/ttyUSB0
```

Cerrar el monitor antes de cargar. Si la cuenta pertenece a dialout pero la sesión
no tiene el grupo activo, usar `sg dialout -c 'make usb PORT=/dev/ttyUSB0'` o abrir
una sesión nueva. No ejecutar Arduino CLI como root ni cambiar permisos del puerto
a 777. El monitor funciona a 115200 baudios.

Una actualización autorizada en este banco puede conservar un ciclo activo:
no enviar PARAR ni cambiar ajustes para preparar la carga, y no borrar NVS.
El reinicio recupera el checkpoint y respeta sensor y bloqueo de encendido.
Compilar, publicar o cambiar de rama Git no autoriza por sí solo una carga.

## OTA en la LAN

Para este Debian, ver el [runbook de carga OTA](RUNBOOK_OTA_DEBIAN.md).

Solo inactivo, sin cooldown ni autotune y con portal cerrado. El nombre `horno-esp32.local` conserva su servicio mDNS durante el ciclo.
El anuncio `_arduino._tcp` y la escucha OTA se retiran mientras el control
tiene la reserva. Se restablecen con ambas salidas apagadas y el portal cerrado.

```sh
make ota HOST=horno-esp32.local
# Sin mDNS: make ota HOST=IP_REAL
# Varias interfaces: OTA_LOCAL_IP=IP_LAN_DEBIAN make ota HOST=IP_REAL
# Retorno TCP opcional: OTA_LOCAL_PORT=puerto
```

La clave se toma de OTA_PASSWORD si está en el entorno; si no, de
`cfg::OTA_PASSWORD` en `Horno/Secrets.h`, y si falta se pide de forma oculta.
`scripts/ota-latest.sh` guarda en `.local/ota-latest` la compilación de la última
release con un sello de tag, `Secrets.h` y CLI: repetir el comando no recompila si
nada cambió y un envío fallido no borra el binario.
No poner secretos en comandos guardados ni activar trazas Bash. Se usa espota.py
del core fijado. La LAN debe permitir UDP 3232 y la conexión TCP de retorno.
El script no detiene un ciclo ni intenta USB como alternativa si falla OTA.

Se envía `build/Horno.ino.bin`, nunca merged.bin. `make clean` elimina artefactos
locales de build; no toca flash, NVS, secretos ni toolchain.

## Persistencia y compatibilidad

`horno/run-v2` es un blob de 320 bytes little endian con FNV-1a. Contiene el Record
v1 intacto de 28 bytes, selección, revisión, pasos congelados, índice, contador y
fase guardada. El formato 3 utiliza esa palabra para una fase suspendida por
sensor. El formato 4 usa la misma palabra para una parada voluntaria en Idle o
SensorFault. Al consumir o descartar esa pausa, el registro vuelve al formato 3.
Se conserva el tamaño, enum y Record. El formato 2 se migra con escritura y
relectura verificadas. Un registro corrupto bloquea la recuperación.

Biblioteca `horno-prog/library-v2`: 1020 bytes, nombres de ocho caracteres,
revisionada y guardada al confirmar cambios. Una v2 existente corrupta bloquea;
si falta, se importa v1 sin borrar su clave. Biblioteca ausente significa posiciones
vacías, sin recetas inventadas.

Prioridad de ejecución: `run-v2` > `cycle` > `record-debug` > `record` > defaults.
Una clave existente corrupta bloquea sin rescatar datos antiguos. Las migraciones
conservan ajustes, fase/contador cuando el formato lo permite y fallas. WiFi,
`horno-net/token`, `chat`, `time-view` y `rtc-manual` conservan sus formatos.

La calibración usa dos bancos `control-a`/`control-b` y un marcador `control-head`:
se verifica el banco inactivo antes de confirmar el marcador. Un registro activo
corrupto bloquea; no se aplican parámetros no confirmados. No hay un borrado
remoto ni un reformateo automático para resolver una falla.

Compatibilidad que debe comprobarse antes de instalar firmware anterior:

| Firmware destino | Limitación |
| --- | --- |
| Hasta 2.0.8 | Rechaza el formato 4 de una parada voluntaria guardada. |
| Hasta 1.7.5 | Rechaza el contenedor de ejecución formato 3. |
| Hasta 1.6.1 | Desconoce library-v2 con nombres. |
| Hasta 1.5.5 | Desconoce run-v2 y podría recuperar un cycle antiguo. |

No degradar sin preparar y verificar datos compatibles por orden explícita.
Cambiar de rama o de tag no convierte la NVS.

Los checkpoints activos son cada 30 s. Tras un reset normal se recupera lo guardado
sin sumar apagado, transferencia ni arranque; puede perderse el intervalo sin guardar.
Watchdog/panic con ciclo activo bloquea con SystemFault. Las transiciones de paso
se guardan juntas antes de permitir calor. Ver [contrato de control](PLAN_CONTROL_SSR.md)
y [referencia de programas](PLAN_PROGRAMAS.md) para contratos y migraciones completos.

## Mockup, imágenes y entrega

`make mockup` muestra la URL LAN y sirve exclusivamente `mockup/`. El navegador no
se comunica con el ESP32. Detalles en [README del mockup](../mockup/README.md).
`python3 scripts/render-readme.py` regenera todas las ilustraciones LCD desde
Display.cpp; la captura HTML del editor se actualiza desde el navegador.

Para publicar, seguir el [runbook de entrega](RUNBOOK_ENTREGAS.md). Ejecutar
`make secrets` antes de cualquier push: audita archivos, índice, historial completo
y claves locales conocidas con gitleaks. No publicar binarios, ZIP propios,
Secrets.h, logs privados, credenciales ni volcados de NVS. Las releases contienen
fuentes; las ayudas instaladas cambian al cargar firmware, no al publicar la web.
