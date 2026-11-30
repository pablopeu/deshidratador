# Archivo historico anterior a la migracion Linux

Este documento conserva las notas recibidas con v1.4.8. Contiene contradicciones entre
versiones y comandos obsoletos: no es una guia operativa. Las claves fueron omitidas.
La referencia vigente es el README raiz y AGENTS.md. No borrar flash/NVS para recuperar
una falla sin un procedimiento especifico que preserve credenciales y registros.

---

# Horno v1.4.8 DEBUG — persistencia y recuperacion

- DEBUG y producción guardan temperatura, duración, fase y tiempo acumulado en NVS: al confirmar cambios, transiciones y cada 30 s durante un ciclo. Registros independientes `horno/record-debug` y `horno/record`. El registro de producción no se modifica en DEBUG.
- Primera instalación desde v1.4.7 DEBUG: los cambios de banco no estaban guardados y no pueden recuperarse. Si existe un registro de producción válido, se copian sus valores, sin reanudar un ciclo activo antiguo; se conservan fallas enclavadas. Si no existe se usan los valores de fábrica. Después se guarda el registro propio de banco.
- Recuperación tras corte, brownout o reset externo: se retoma fase/tiempo guardados sin sumar el tiempo sin alimentación. Hasta 30 s de tiempo desde el último checkpoint pueden perderse. No se activa el relé sin lectura válida, watchdog, NVS y tiempo mínimo de apagado. Watchdog, panic y otros resets inesperados mantienen la falla de sistema. OTA se bloquea durante ciclos activos, como antes; actualizar con horno parado o finalizado. No borrar NVS ni cambiar particiones. No cambiar de modo mientras haya un ciclo activo guardado.
- WiFi y Telegram como en v1.4.7. Se aclara la etiqueta del ID autorizado. Prueba de banco exclusivamente sin cargas de 220 V.
- Las secciones históricas siguientes pueden describir el antiguo DEBUG sin persistencia; queda sustituido por lo indicado aquí.

---

# Horno v1.4.7 DEBUG — conexión WiFi permanente

- El WiFi no depende del estado del ciclo. Se mantiene STA conectada, sin ahorro de energía, y se reintenta con las credenciales guardadas cada 30 s de desconexión si el auto-reconnect no funciona. El AP sigue siendo exclusivamente manual.
- Al cerrar el portal se restablecen STA y auto-reconnect. Se registran motivo de desconexión, pérdida de IP, reintentos y nueva IP. No se borra NVS ni se modifica el control térmico, Telegram u OTA.
- Prueba de banco: sin cargas de 220 V, apagar el router, esperar la pérdida de WiFi, encenderlo y verificar la reconexión y `/estado`. Repetir con horno parado y durante un ciclo. Confirmar que no aparece Horno-Setup automáticamente.
- Pruebas de PC: política de reconexión y regresión; no se ha compilado para ESP32 ni probado la conexión real en este entorno.

---

# Horno v1.4.6 DEBUG — prueba de relé

**Esta compilación activa físicamente el relé. Probar exclusivamente sin cargas de 220 V.**

- DEBUG_BENCH=true, DEBUG_RELAY_ENABLE=true: permite INICIO y control real de GPIO23, tanto local como desde el chat autorizado. No fuerza el relé ni deshabilita protecciones. El modo de banco no reanuda ciclos tras reset ni guarda sus ajustes/tiempos de prueba en el registro de producción. Se conserva la excepción de RESET local de fallas térmicas ya guardadas.
- Temperatura de banco 20–80 °C; producción 40–80 °C. La validación del registro persistente sigue exigiendo el rango de producción. Histéresis ±2 °C, corte absoluto 85 °C, intervalo mínimo de apagado 10 s y bloqueo OTA durante ciclo activo sin cambios.
- Con ambiente 24,8 °C, ajustar a 27 °C e iniciar. El relé enciende; al calentar el sensor a 27 °C comienza el temporizador; a 29 °C se apaga; a 25 °C o menos enciende de nuevo tras el intervalo mínimo. [RELE] registra las transiciones reales. Para probar STOP, confirmar PARAR localmente o usar /detener.
- Telegram: corregir el Chat ID en el portal de configuración según el ID de remitente autorizado por el propietario. No se modifica ni se sobrescribe el ID existente automáticamente. Se mantienen la autorización y la protección contra mensajes antiguos. Se amplía el timeout HTTP de recepción a 8 s (conexión 5 s) y se imprime el texto del error de transporte. La comunicación real aún requiere pruebas.
- No cambiar particiones ni borrar flash al actualizar por OTA. GPIO, credenciales, formato NVS y contraseñas sin cambios.
- Las secciones siguientes documentan revisiones anteriores; las indicaciones de relé inhibido y rango DEBUG de 40–80 °C de esas revisiones no aplican a la v1.4.6.

---

# Diagnostico Telegram - v1.4.5 DEBUG

- Recepcion por Bot API getUpdates mediante HTTPClient + ArduinoJson, cada 2 s. AsyncTelegram2 sigue identificando el bot y enviando respuestas. Solo hay un consumidor de getUpdates. TLS con CA y NTP, sin imprimir el token.
- `[TG API] webhook=NO pendientes=N`: diagnostico inicial. Si indica ACTIVO, el webhook debe retirarse explicitamente antes de poder recibir por polling; no se elimina de manera automatica. HTTP 409 tambien puede indicar otro consumidor de mensajes.
- `[TG POLL] HTTP 200 OK; sin mensajes pendientes`: la consulta funciono, pero Telegram no envio un mensaje. `[TG API] update=...` indica una actualizacion recibida. El offset avanza aun cuando el mensaje no este autorizado. `[TG RX]`, `[TG CMD]` y `[TG TX]` conservan su funcion.
- La autorizacion sigue siendo por chat privado y remitente, con ID de 64 bits y ventana de 90 s. El rele permanece inhibido; no se modifican NVS, GPIO, OTA ni control termico. El signo `+` junto a WiFi significa conectado; `-` desconectado; `A` AP activo.
- No compilado para ESP32 ni probado contra Telegram en este entorno. Validar por OTA y enviar `/estado` tras el arranque. No compartir el token.

---

# Diagnostico Telegram y sensor - v1.4.4 DEBUG

- OTA conserva WiFi, token y chat en NVS. No borrar flash. Rele inhibido.
- En Telegram enviar `/estado` y `/start` tras reiniciar. El monitor serie a 115200 muestra `[TG]` con el nombre del bot, ID autorizado y epoch UTC; `[TG RX]` con tipo, IDs y edad; `[TG CMD]` con aceptacion; `[TG TX]` con resultado HTTP. No imprime el token.
- El envio usa una conexion TLS independiente y `sendMessage(..., true)` para esperar la respuesta de Telegram. Los avisos tienen tres intentos como maximo. No se relajan autorizacion ni antiguedad.
- Si hay temperatura valida y falla de sensor enclavada, LCD muestra `RESET SENSOR`. Elegir `[RESET]` y confirmar `[Si]`. No se elimina el enclavamiento automaticamente. `[RESET]` indica resultado. Si reaparece, enviar `[NVS]`, `[DS]`, `[FALLA NUEVA]` y `[RESET]`.
- Conversion DS18B20: 800 ms (margen sobre 750 ms). Mantiene limites termicos y timeout.
- Pruebas PC: control, OTA, LCD y politica Telegram. No se ha compilado ni probado el transporte Telegram en ESP32 en este entorno.

---

# Diagnóstico temporal v1.4.4 DEBUG

Indicador de foco fijo `>` en todas las pantallas; bloque parpadeante al editar un número. Se elimina el subrayado. El encabezado de `Horno.ino` identifica la versión. No cambia la lógica térmica ni la persistencia. 19 pruebas de PC superadas; falta validar en el ESP32.

Cambios v1.4.2:

- WiFi abre una pantalla de estado con la IPv4 real de la red. Foco inicial `[Volver]`. Sólo `[Config.]` abre Horno-Setup. La IP `192.168.4.1` aparece únicamente cuando el portal está activo. Cierra al guardar WiFi correctamente, al guardar parámetros con STA conectada, al salir o a los cinco minutos.
- Telegram: en Horno-Setup, opción `Setup / Parameters`, introducir el token de BotFather y el ID numérico del chat privado. NVS namespace `horno-net`, claves `token` y `chat`. No se borran al actualizar por OTA o USB sin borrado completo de flash. Campos vacíos conservan los valores previos. Se registra el resultado de almacenamiento sin imprimir el token ni el chat ID. Tras guardar, cerrar AP si aún está abierto y enviar `/start` al bot.
- ERROR SENSOR: una lectura válida no borra el enclavamiento. Seleccionar `[RESET ]`, pulsar, elegir `[Si]`, pulsar. Si la lectura es fresca y está por debajo de 83 °C, queda PARADO. Si existía una falla térmica persistida, incluso DEBUG guarda sólo ese reconocimiento en el registro original, conservando los ajustes y sin activar el relé. Si la falla vuelve a aparecer, enviar log completo desde el arranque y `[FALLA NUEVA]`.
- Se mantiene el modo de banco: no hay calentamiento ni inicio de ciclo. 18 pruebas de PC superadas (control, bloqueo OTA, interfaz y reconocimiento de falla persistida); la red real y la compilación ESP32 aún requieren verificación en banco.

Cambio v1.4.1: clave fija `[CLAVE LOCAL OMITIDA]` para el AP Horno-Setup, configurable en `Config.h` (`AP_PASSWORD`). La clave aleatoria previa en NVS se ignora. Se conservan las credenciales de red y Telegram, OTA y los cambios de encoder/LCD de v1.4. El rele sigue inhibido.

Cargar por USB sin 220 V conectado. `DEBUG_BENCH=true` impide activar la salida y aceptar INICIO; no escribe el registro térmico en NVS (salvo reconocimiento local explícito de una falla térmica previamente persistida) ni retoma ciclos activos. Mantiene los intervalos originales (800 ms de conversion, periodo 1000 ms), las librerias, LCD y GPIO para reproducir la falla. La tarea de red esta activa por defecto; repetir con `DEBUG_NETWORK=false` si falla. El portal/red pueden conservar sus propios ajustes de NVS. El log de UI cuenta flancos observados por polling, no todos los flancos fisicos. Abrir monitor a 115200 y reiniciar, girar lentamente y pulsar. No usar esta compilacion como firmware de produccion.

# Horno ESP32 — v1.3

Firmware Arduino modular para LCD 20×4, un encoder con pulsador, DS18B20, RTC DS3231, relé electromecánico y Telegram. El ventilador y la resistencia comparten la misma orden de salida. El programa es un prototipo de firmware: no está certificado para control de calefacción ni validado con hardware real.

## Versión 1.3 — GPIO de un solo lado

Todos los GPIO de control quedan en el lado derecho del NodeMCU de 38 pines, visto desde arriba con antena arriba y USB abajo. LCD y RTC a 3,3 V, sin conversor de nivel, tras la prueba satisfactoria del LCD del usuario. Se actualiza la URL de LiquidCrystal_I2C. No cambia la lógica, OTA ni el formato NVS. Ver plano adjunto.

## Versión 1.2 — legibilidad y diagnóstico

Reformateo de todos los fuentes y pruebas con sangría de cuatro espacios, llaves en líneas separadas, parámetros agrupados y comentarios de mantenimiento en español. Se conserva la lógica de v1.1, los GPIO, los textos LCD, las URLs de GitHub, la contraseña OTA y el formato NVS. Se incluye `.clang-format` para futuras ediciones.

## Versión 1.1 — OTA

Se incorpora ArduinoOTA (incluida en el core ESP32), con nombre `horno-esp32`, puerto 3232 y contraseña `[CLAVE LOCAL OMITIDA]`. La contraseña es configurable en `Config.h`; mantener el servicio en una LAN de confianza, sin redirección de puertos. ArduinoOTA convencional no cifra ni firma el firmware por sí solo.

## Instalación

1. Extraer el ZIP y abrir `Horno/Horno.ino` en Arduino IDE 2.
2. Instalar el paquete **esp32 by Espressif Systems**, rama 3.x, y seleccionar **ESP32 Dev Module**. Este proyecto usa el watchdog de ESP-IDF 5 (no es compatible directamente con core 2.x).
3. Instalar desde Library Manager: ESPRotary y Button2 (Lennart Hennigs); RTClib (Adafruit, aceptar Adafruit BusIO); OneWire (Paul Stoffregen); DallasTemperature (Miles Burton); LiquidCrystal I2C ([Martin Kubovčík / Frank de Brabander](https://github.com/markub3327/LiquidCrystal_I2C), API `init`, `backlight`, `cursor`, `blink`); WiFiManager (tzapu); AsyncTelegram2 (cotestatnt, aceptar su dependencia ArduinoJson). Se revisaron las interfaces públicas; no hay una matriz de versiones compiladas y verificadas.
4. Seleccionar un esquema de particiones con dos slots OTA. En una placa de 4 MB se recomienda `Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)` si está disponible; no seleccionar `Huge APP (No OTA)`. Verificar tamaño de flash y que el binario entre en cada slot. Si se cambia el esquema, hacer la carga por USB. Abrir `Config.h` y verificar dirección LCD, polaridad del relé y pasos/dirección del encoder. Los GPIO corresponden al lado derecho del NodeMCU WROOM-32 de 38 pines indicado en el plano.
5. Subir el programa con la potencia de 220 V físicamente desconectada. Abrir el monitor serie a 115200 baud. Comprobar la salida con un LED/multímetro o módulo de relé sin carga antes de montar el horno.

## Pines propuestos

| Componente | Señal | GPIO |
|---|---|---:|
| LCD y DS3231 | SDA | 21 |
| LCD y DS3231 | SCL | 22 |
| Encoder | A | 19 |
| Encoder | B | 18 |
| Encoder | SW | 17 |
| DS18B20 | DQ | 16 |
| Driver del relé | IN | 23 |

Encoder: contactos a GND, entradas con pull-up; alimentar a 3,3 V si el módulo incluye resistencias. DS18B20: modo de tres hilos (VDD 3,3 V, GND, DQ), resistencia pull-up de 4,7 kΩ de DQ a 3,3 V. No usar alimentación parásita. LCD: dirección por defecto 0x27; algunos módulos 0x3F. RTC: 0x68. En esta revisión LCD y RTC se alimentan a 3,3 V, con pull-ups I²C a 3,3 V y sin conversor. Si se sustituye el LCD por uno que requiere 5 V, revisar los niveles I²C antes de conectarlo. Verificar consumo y temperatura del regulador del ESP32. Revisar también los pull-ups y batería del módulo DS3231; no cargar una pila CR2032 no recargable. Nunca conectar entradas del ESP32 directamente a 5 V.

El relé debe contar con driver apropiado, estado OFF físico al arrancar/resetear (pull-down para activo alto, pull-up para activo bajo al nivel compatible), aislamiento y contactos normalmente abiertos dimensionados para resistencia y corriente de arranque del ventilador. No conectar la bobina directamente a un GPIO. `RELAY_ACTIVE_LOW=false` es una suposición, no una identificación del módulo.

## LCD

```
T.Set:60C Real:24.5C
H.Set:08h Pas:00:00
[INICIO]  [WiFi] -
Est:PARADO
```

Girar = mover cursor; pulsar = editar/confirmar o accionar. El indicador fijo `>` marca el foco y el bloque parpadea en edición. Tras 30 s sin interacción, se cancela un borrador no confirmado. Navegación: temperatura → horas → inicio/parada → WiFi → estado. Giro inverso recorre al revés. Para detener desde LCD se pide confirmación. Para reconocer una falla de sensor/sobretemperatura elegir RESET y confirmar; queda parado y necesita un nuevo inicio. WiFi: `+` conectado, `-` desconectado, `A` portal AP. Pantalla de estado: relé, ventilador, RTC y bot. La pantalla de estado y la de WiFi no interrumpen el proceso.

Modificar las plantillas `mainTemplate`, los descriptores `mainFields` y las posiciones de valores de solo lectura en `Display.cpp` para cambiar el layout. No es necesario tocar `Oven.h` ni `OvenNetwork.cpp`. `Config.h` define parámetros y pines. El texto es ASCII compatible con HD44780.

## Control y recuperación

- Valores iniciales 60 °C y 8 h. Rango 40–80 °C y 1–99 h. Cada paso 1 °C/1 h.
- El temporizador arranca al alcanzar el objetivo por primera vez. Cambiar temperatura durante la marcha no reinicia el contador. Reducir horas por debajo del tiempo ya transcurrido finaliza inmediatamente. Aumentar horas extiende un ciclo activo; un ciclo terminado no se reinicia.
- Histéresis ±2 °C. Para 60 °C, ON a 58 °C o menos, OFF a 62 °C o más. En precalentamiento se solicita calor hasta alcanzar el objetivo; en la banda se mantiene el estado. Bloqueo mínimo de 10 s entre apagado y nuevo encendido para proteger el relé. No se retrasa ningún apagado de seguridad.
- Se conserva un registro NVS con ajustes, fase, tiempo acumulado y marca RTC, validado con checksum. Se escribe al cambiar ajustes/estado y cada 30 s en fase activa. El tiempo se acumula con millis() (monotónico, tolera rollover) y NO se deriva de la diferencia RTC durante un corte. DS3231 registra el momento de persistencia y conserva la hora para TLS. Si está desajustado puede sincronizarse al disponer de hora del sistema por NTP; un RTC inválido no impide el control local.
- Tras POWERON/BROWNOUT se restaura una fase activa y espera una lectura válida antes de habilitar calor. Un ciclo que estaba precalentando vuelve a precalentar; si ya estaba en marcha, sigue acumulando tiempo una vez disponible la lectura, aunque la temperatura sea inferior al setpoint. Tiempo perdido entre último checkpoint y corte: normalmente hasta ~30 s, más arranque; se prolonga el ciclo. El intervalo informado por RTC incluye tiempo desde el checkpoint, no es la duración exacta del apagón.
- Un reinicio por software/watchdog u otra causa distinta de alimentación durante un ciclo bloquea su reanudación por seguridad. Fallas de sistema/memoria requieren diagnóstico y reinicialización deliberada de NVS (por ejemplo borrar flash y volver a cargar); no se pueden borrar desde Telegram. Un fallo de escritura NVS obliga a apagar la salida; si la memoria no puede escribir, no puede garantizarse registrar el nuevo estado para un futuro corte. Inspeccionar/reparar antes de volver a energizar.
- Sensor desconectado, inválido, lectura vencida (>3 s) o temperatura >=85 °C: corte y bloqueo hasta reconocimiento local (sensor válido, temperatura <83 °C). El control no puede detectar todos los fallos posibles de un único sensor, por ejemplo un valor plausible congelado.
- El watchdog vigila la tarea de control. WiFiManager y Telegram corren en otra tarea (núcleo 0) y se comunican por colas; no manipulan directamente el relé ni el objeto de control. No hay promesa de tiempo real estricto ante fallas de hardware, flash o bus.

## WiFi / Telegram

1. Crear un bot con @BotFather y obtener su token. Enviar `/start` al bot desde el chat privado autorizado; obtener el ID numérico de ese chat (por ejemplo, mediante un bot de identificación de usuario o el API `getUpdates` de tu bot antes de conectarlo al ESP32). No compartir token ni usarlo en URLs de terceros.
2. En LCD seleccionar WiFi → `[Config.]` (el foco inicial es `[Volver]`). El ESP32 abre `Horno-Setup`. Su contraseña fija es `[CLAVE LOCAL OMITIDA]` y se configura en `Config.h`. Se imprime en monitor serie al arrancar. No se abre AP automáticamente; debe activarse físicamente.
3. Conectarse al AP y abrir `http://192.168.4.1` si no aparece el portal cautivo. Configurar SSID/contraseña y los campos token y chat privado; también existe la pantalla de parámetros. Dejar token o chat vacío conserva el valor anterior. El portal cierra al guardar WiFi correctamente, al guardar parámetros con STA conectada, al elegir Cerrar AP o tras 5 minutos (aprox.). Si sólo se guardan parámetros y aún no hay conexión STA, cerrar AP manualmente o configurar la red.
4. Esperar WiFi, hora válida y TLS. En Telegram enviar `/start` nuevamente para ver el teclado. Bot funciona sólo con el usuario y chat privado configurados; los grupos y mensajes antiguos (>90 s) se ignoran. No se abre ningún puerto entrante en el router. Usa validación TLS con CA incluida en AsyncTelegram2 y no habilita conexiones inseguras.

| Botón / comando | Función |
|---|---|
| Estado / `/estado` / `/start` | Mostrar estado y teclado |
| Iniciar / `/iniciar` | Iniciar directamente sin confirmación |
| Detener / `/detener` | Detener directamente |
| Temp +1 / Temp -1 | Incrementar/decrementar temperatura |
| Horas +1 / Horas -1 | Incrementar/decrementar horas |
| `/temp 65` | Fijar temperatura |
| `/time 12` | Fijar horas |
| Ayuda | Mostrar comandos |

Se usa teclado de respuesta persistente en lugar de botones inline: son mensajes con fecha propia, más fáciles de filtrar tras reconexión. Las órdenes remotas son de inicio directo; no enviar repetidamente si no llega respuesta, consultar estado. Las notificaciones de cambio de fase se encolan en RAM (24 mensajes; ante desborde se descarta el más antiguo); no son una alarma de seguridad ni entrega garantizada. Los datos del bot están en NVS sin cifrado de aplicación; proteger acceso físico y no publicar un volcado de flash. Si hay otro proceso consultando el mismo bot puede consumir comandos.

## Actualizar por WiFi (ArduinoOTA)

1. Cargar esta versión inicialmente por USB con un esquema de particiones que soporte OTA y sin potencia de red conectada a la carga.
2. Configurar WiFi desde el LCD. Cerrar el portal AP y dejar el horno fuera de un ciclo activo.
3. Conectar la computadora al mismo segmento de red. En Arduino IDE 2 elegir **Herramientas → Puerto → Puertos de red → horno-esp32**. El monitor serie informa la IP cuando inicia OTA. Si no aparece, verificar mDNS, firewall y aislamiento de clientes WiFi.
4. Subir el sketch normalmente. Cuando el IDE solicite contraseña, introducir `[CLAVE LOCAL OMITIDA]`.
5. Durante la transferencia se muestra `ACTUALIZANDO FW`, porcentaje y `HORNO BLOQUEADO`. El ESP32 se reinicia automáticamente al completar la actualización. Los datos NVS se mantienen con una actualización normal de aplicación; cambiar particiones o borrar flash puede perderlos.

ArduinoOTA corre en la tarea de red y sólo atiende solicitudes con el horno inactivo y la salida apagada, fuera del portal AP. Un bloqueo atómico compartido entre las dos tareas impide iniciar el ciclo mientras se atiende una transferencia e impide transferencias durante un ciclo activo (incluido precalentamiento o recuperación). Un intento de inicio que coincida con una consulta OTA puede ser rechazado; repetirlo si no hay actualización en curso. No se interrumpe ni cancela un ciclo para actualizar. El servicio deja de anunciarse durante el ciclo; la interfaz puede tardar en reflejar ese cambio. Los fallos OTA se informan por serie. Se bloquean las rutas web `/update` y `/u` de WiFiManager para no habilitar una segunda vía de actualización (verificar con WiFiManager 2.0.17, cuyos handlers y callback se revisaron). La contraseña del AP de configuración es independiente de OTA, aunque en v1.4.1 ambas tienen el valor `[CLAVE LOCAL OMITIDA]`.

Las librerías externas y del core ESP32 tienen su URL de GitHub al lado de cada `#include`. `OvenNetwork.h/.cpp` reemplazan a `Network.h/.cpp` para evitar colisión con la librería `Network.h` incluida en Arduino-ESP32 3.x. La lógica térmica y el registro NVS mantienen el formato anterior.

## Pruebas

`tests/test_oven.cpp` es una prueba nativa del núcleo puro, no un sketch. Ejecutar desde la carpeta Horno:

```sh
g++ -std=c++11 -Wall -Wextra -Werror tests/test_oven.cpp -o /tmp/test_oven
/tmp/test_oven
```

También se prueban las reservas mutuamente excluyentes del núcleo OTA:

```sh
g++ -std=c++11 -Wall -Wextra -Werror -pthread tests/test_ota_gate.cpp -o /tmp/test_ota_gate
/tmp/test_ota_gate
```

Los resultados de las ocho pruebas originales y las nuevas pruebas del bloqueo OTA se encuentran en `tests/results.txt`. Estas pruebas no ejecutan ArduinoOTA ni simulan el protocolo de red. En banco, probar además: actualización correcta, contraseña incorrecta, transferencia interrumpida, intento OTA durante precalentamiento/marcha, intento de inicio durante OTA, rutas web `/update` y `/u` rechazadas y retorno a funcionamiento normal al finalizar. La versión 1.2 fue compilada por el usuario; la revisión 1.3 no se ha compilado para ESP32 en este entorno. No se dispone de compilador ESP32 ni placa aquí. Es imprescindible compilar y validar en banco, inicialmente sin tensión de red: navegación/encoder, WiFi y AP, bot y autorización, corte de sensor, sobretemperatura, watchdog, corte de energía en precalentamiento y en marcha, fin de ciclo, salida apagada durante arranque/reset y WiFi perdido. Luego realizar pruebas térmicas bajo supervisión con las protecciones independientes instaladas.

## Guía rápida de diagnóstico

Abrir el monitor serie a 115200 baud. Esta versión DEBUG añade telemetría periódica del sensor, UI y estado, y no imprime el token de Telegram. La clave del portal AP sí se muestra al arrancar: no compartir capturas que la incluyan.

| Síntoma | Qué inspeccionar primero | Archivo / función |
|---|---|---|
| LCD vacío o caracteres extraños | Dirección I²C, SDA/SCL, alimentación y contraste | `Config.h`, `Display::begin()` |
| Cursor desplazado o valor truncado | Plantillas, fila/columna/ancho y orden de navegación | `Display.cpp`, `mainFields`, `render()` |
| Encoder invertido o varios pasos | `ENC_SIGN`, `ENC_STEPS`, cableado | `Config.h`, `loop()` |
| Relé no enciende | `phase`, `sensorOK`, `storageOK`, `watchdogOK`, `demand`, `lastOff` y polaridad | `Oven::tick()`, `applyRelay()` |
| ERROR SENSOR | Valor de `t`, conversión de 800 ms, `lastSample`, cableado y pull-up | `sensorService()`, `Oven::sample()` |
| Ciclo no se recupera | Resultado de `validRecord()`, causa de reset y fase guardada | `setup()`, `persist()`, `Oven::restore()` |
| RTC ERR | Presencia, `lostPower()`, fecha y batería | `rtcService()` |
| Bot no responde | WiFi, hora válida, ID autorizado, TLS y colas | `OvenNetwork.cpp`, `task()` |
| OTA no aparece | Horno inactivo, AP cerrado, misma LAN y reserva atómica | `OtaGate.h`, `OvenNetwork.cpp` |
| Error OTA | Código impreso por callback `onError`, partición y tamaño del binario | `Config.h`, `OvenNetwork.cpp` |

Para instrumentar una falla intermitente, conviene agregar mensajes `Serial.printf()` en cambios de estado o con frecuencia limitada, no en cada iteración de `loop()`. Evitar retrasos bloqueantes y no imprimir tokens, claves o credenciales. No forzar la salida física ni desactivar las protecciones para probar el relé.

## Seguridad física imprescindible

Para 500 W a 220 V la resistencia por sí sola consume aproximadamente 2,3 A; sumar la corriente de arranque del ventilador. Usar protecciones térmicas independientes (termostato de seguridad y fusible térmico adecuadamente seleccionados), protección eléctrica, puesta a tierra y gabinete adecuados. Considerar supervisión de circulación de aire: un ventilador averiado no se detecta por software con el hardware disponible. Si el motor y resistencia comparten relé, ambos se apagan al cortar calor; verificar que esto no produzca sobrecalentamiento por inercia. Un relé soldado o un sensor que lee un valor erróneo plausible no puede quedar cubierto sólo por este software. No usar el equipo desatendido ni habilitar arranque remoto antes de validar físicamente todas las protecciones.

## v1.4 DEBUG

- Tarea FreeRTOS de entradas con prioridad 2 y espera de un tick. ESPRotary emite giros completos mediante callbacks; Button2 conserva el evento de pulsacion. El loop consume una cola FIFO de 128 eventos.
- LCD: actualizacion diferencial de caracteres, cursor en cache y refresco de hasta 20 Hz durante la interaccion.
- Monitor serie 115200: derecha/izquierda/taps/perdidos son contadores acumulados; pausa_max es la mayor separacion de muestreo del ultimo intervalo publicado.
- Si aparece ERROR SENSOR con temperatura valida, seleccionar RESET, pulsar, elegir Si y pulsar. [ACCION] debe indicar aceptada=1. Desde v1.4.2 el modo de banco guarda exclusivamente el reconocimiento explícito de una falla térmica ya persistida; los demás cambios de prueba no se guardan en el registro de producción.
- DEBUG_BENCH sigue en true: relé inhibido y sin arranque ni escrituras del registro de ciclo, salvo el reconocimiento local indicado arriba. Probar sin carga de red.
- No se cambia pinout, OTA, Telegram ni las protecciones termicas.

## 1.6.0 — 2026-11-30

Subprogramas A-J y programas P01-P10 de hasta veinte pasos, editables con encoder.
Copia de ejecucion congelada al iniciar, espera de temperatura al subir/bajar,
contador por paso y transiciones verificadas sin liberar OtaGate. Nuevo canonico
horno/run-v2 (320 bytes) y biblioteca horno-prog/library-v1 (940 bytes), conservando
lectores v1 y credenciales. Interfaz revisada con [INICIO][CFG][MAN], ayudas de
cuatro filas y timeout de veinte segundos en MAN; CFG conserva cinco segundos.
Pruebas nativas y build verificados; sin ESP32 conectado ni carga en esta entrega.
Tag y release GitHub de fuentes por solicitud del usuario; main se conserva.
