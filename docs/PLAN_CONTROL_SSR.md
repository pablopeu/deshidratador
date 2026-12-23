# Separación de salidas y plan de control por SSR

Rama: `feature/control-ssr`, creada desde `main` (`02d14b6`). Decisiones del
usuario del 2026-12-04. Primera etapa: firmware 1.8.0 cargado por USB el mismo día. El usuario confirma
las dos salidas con testigos. Segunda etapa: PI/PID y autotune de 1.9.0, verificados
en PC y después cargados por USB autorizado: arranque en histéresis sin calibración,
28 C/10 h y fase de precalentamiento conservados. Integración térmica prevista
dentro de cuatro días; no se ha realizado autotune real.

## Conexiones acordadas

| Función | Salida | Activación |
| --- | --- | --- |
| Ventilador | GPIO 23, relé mecánico existente | HIGH; conserva conexión y polaridad |
| Resistencia de 500 W / 220 V | GPIO 4, nuevo SSR Hirelay HSR-1DA4810 | HIGH |

GPIO 4 está en el mismo lateral de conexiones que GPIO 16/17/18/19/21/22/23
en el NodeMCU WROOM-32 clásico de 38 pines. No se reasignan encoder, sensor ni
I2C. Identificar el pin por su etiqueta GPIO/IO4, no por el número de posición
del conector. Ambas salidas reciben OFF antes de `pinMode`.

SSR: [ficha del fabricante](https://www.hirelay.com/HSR-1DA4810-p.html), entrada
3–32 VDC, salida 24–480 VAC / 10 A, cruce por cero sin sufijo R. La ficha publica
8–40 mA de control sin curva a 3,3 V: verificar corriente y accionamiento al
integrar. Las pruebas de PC no verifican niveles eléctricos, disipación ni carga.

## Etapa 1: salidas independientes y cooldown

- [x] Reproducir suites originales antes de modificar comportamiento.
- [x] SSR en GPIO 4; relé de ventilador en GPIO 23. El único propietario de GPIO
  sigue siendo `Horno.ino`; red usa snapshots y colas.
- [x] Conservar histéresis ±2 °C y bloqueo OFF→ON de 10 s para la resistencia.
- [x] Ventilador continuo durante Preheat/Running, incluido el descanso de la
  resistencia y los pasos de bajada. El cambio de paso conserva ventilación.
- [x] Al terminar el ciclo manual o el último paso: resistencia OFF, ventilador
  ON. Finalizar por acortar la duración también abre cooldown.
- [x] Finalizar cooldown al confirmar ≤35 °C durante 30 s continuos con lecturas
  frescas, o al llegar a 20 minutos desde el comienzo, lo primero que ocurra.
- [x] Invalidación, muestra vencida, >35 °C o hueco sin observación reinician la
  confirmación; nunca amplían los 20 min. SensorFault durante cooldown no tiene
  fase activa para reanudar: resistencia OFF, ventilación hasta cumplir condición
  térmica o límite. El límite no significa que el horno haya llegado a 35 °C.
- [x] PARAR local confirmado o `/detener` cancela también el cooldown y apaga ambas
  salidas; conserva una falla enclavada si la hay. No abre cooldown al detener
  anticipadamente un ciclo. Overheat, StorageFault y SystemFault apagan ambas
  salidas. Una falla de sensor durante un ciclo activo conserva la recuperación
  existente y apaga ambas salidas durante la falla.
- [x] Nuevo INICIO explícito puede interrumpir cooldown para empezar un ciclo nuevo
  con las protecciones vigentes; reutiliza la reserva Control sin liberarla entre
  enfriamiento e inicio. En LCD, PARAR permite terminar cooldown antes de INICIO.
- [x] OTA excluida durante ciclo y cooldown, hasta que ambas salidas estén OFF.
- [x] Mantener los ocho valores de Phase y los bytes/formatos de NVS. Cooldown es
  estado auxiliar RAM y no altera contador, pasos, identidad ni copia congelada.
- [x] Un arranque con Done guardado abre un nuevo cooldown acotado desde ese
  arranque; no suma el apagón, no reconstruye minutos anteriores ni habilita calor.
  Esto puede repetir ventilación tras otro reinicio de un ciclo ya finalizado.
- [x] LCD ENFRIANDO, reportes separados de SSR/ventilador, avisos únicos por
  transición, ayudas, simulador y mapa de esta rama coherentes.

Los valores 35 °C / 30 s / 20 min fueron aceptados por el usuario como criterio
inicial. Son constantes únicas del firmware, no perfiles ni una sintonía térmica
validada. Hasta el horno real, se verifican las decisiones lógicas y las
protecciones con tiempo virtual y una planta térmica artificial declarada.

## Etapa 2: PI/PID por ventanas de tiempo

**Implementada en 1.9.0, probada en PC y firmware cargado en banco.**
PI/PID quedan sin activar hasta una calibración real confirmada.
La ausencia de calibración confirmada conserva HISTERESIS; PI/PID requieren
un resultado válido y Guardar explícito. Las ganancias sintéticas no se instalan.

1. Separar el cálculo de potencia (0–100 %) de su aplicación al SSR. Evaluar PI
   primero; añadir derivada sobre la medición, filtrada, si mejora los escenarios
   simulados. Usar el período real del sensor y no el tiempo de red ni el RTC.
2. Ventana inicial a evaluar de 2 s, adecuada al SSR por cruce por cero; no usar
   PWM rápido. Revisar explícitamente el bloqueo actual de 10 s de la resistencia:
   no es compatible con esa ventana. Conservar los cortes inmediatos, el arranque
   inhibido, sensor fresco, NVS/watchdog, barrera de pasos y exclusión OTA.
3. Limitar integral con anti-windup; reiniciar/adaptar estado en cambio de
   objetivo/paso, nuevo inicio, falla, recuperación y reboot. Una bajada mantiene
   potencia cero y ventilación hasta alcanzar objetivo; no acumular integral de
   calentamiento durante esa espera. No sumar tiempo hasta el primer cruce.
4. Probar modelos con distinta inercia, retardo, pérdidas, carga, ruido,
   cuantización y ambiente; cambios 80→50→80 °C, perturbaciones y 85 °C. Comparar
   sobrepaso, oscilación, tiempo de establecimiento y potencia con la histéresis.
   Mantener cada resultado rotulado como simulación, sin prometer precisión real.
5. Diseñar y probar persistencia de parámetros con checksum, límites y lectura
   verificada. Datos inválidos nunca habilitan calor con ganancias arbitrarias.
   Definir migración y comportamiento sin calibración antes de cambiar NVS.

## Etapa 3: autotune explícito y acotado

**Implementada en 1.9.0 y probada en PC.** Entrada local CFG > PID-Autotune, confirmación
con No inicial, resultado pendiente de Guardar y posibilidad de elegir PI o PID.

1. Orden local explícita para sintonizar; no iniciar al encender, al recuperar
   sensor ni al comenzar cada receta. No mezclar autotune con horas de secado.
2. Ventilador continuo y excitación de la resistencia por ventanas. Estimar
   respuesta o ciclos térmicos y aceptar parámetros solo con suficientes muestras
   frescas y señal válida; rechazar ausencia de oscilación o respuesta incoherente.
3. Límites de temperatura y tiempo, cancelación y aborto inmediato por cualquier
   falla, pérdida de sensor, NVS/watchdog u OTA. Mantener Overheat independiente.
4. Comprobar autotune sintético, ruido, sensor congelado, planta que no calienta,
   que no enfría y parámetros fuera de rango. Guardar solo un resultado completo
   validado; una interrupción conserva la última calibración verificada.
5. Actualizar LCD, Telegram, mapa, ayudas y pruebas de autorización para las
   acciones que se decida exponer. Ninguna nueva orden remota implícita.

## Integración física pendiente

- [x] Usuario confirma SSR al iniciar/parar y escucha el relé mecánico conmutar.
  Identificación funcional de ambas salidas comprobada con el módulo como testigo.
- [ ] Verificar OFF durante reset y medir niveles eléctricos.
- [x] Usuario confirma accionamiento del SSR instalado al iniciar y parar.
- [ ] Medir corriente de entrada y disipación con carga.
- [ ] Medir ventilación durante descansos y pasos de bajada; ambas salidas en fallas.
- [ ] Medir curvas vacías/con carga, posición del sensor y cooldown para revisar
  las constantes iniciales.
- [ ] Ejecutar la sintonía real implementada en 1.9.0 y validar estabilidad
  a varias temperaturas/cargas. Las ganancias sintéticas no son ganancias del horno.

La carga USB de 1.9.0 fue autorizada y se verificó su arranque por serie. No se
enviaron órdenes de ciclo/autotune al equipo ni mensajes de prueba al bot real.
`main` conserva firmware 1.7.8 hasta una integración explícita. Por orden posterior
del usuario se publica la documentación/mockup 1.9.0 en gh-pages como pre-release,
con nota en el README principal; esto no integra ni carga firmware.


## Contrato implementado en 1.9.0

- PI/PID paralelo, salida 0–100 %, anti-windup por integración condicional y
  derivada filtrada sobre medición. Cálculo solo por conversión fresca, con
  intervalo real; SSR por ventanas de 2000 ms, sin PWM rápido. Corte a objetivo+2 C
  y 85 C independientes de la ventana. El ventilador no sigue los pulsos del SSR.
- Inhibición de 10 s al arrancar, iniciar, cambiar objetivo/paso, salir de una
  bajada o reanudar una falla; en PI/PID no hay bloqueo de 10 s entre pulsos de
  cada ventana. HISTERESIS conserva su bloqueo OFF→ON de 10 s anterior.
- Autotune local desde Idle/Done, sin cooldown ni falla/ciclo activo, NVS/watchdog
  sanos y reserva Control. Exige tres lecturas frescas estables durante 2 s,
  objetivo 30–75 C y al menos 2 C por encima de la lectura al iniciar.
- Ensayo 0/100 % con banda ±0,5 C: descarta el primer período y exige cuatro
  períodos completos cuya amplitud y duración difieran como máximo 25 % de la
  media. Amplitud mínima 1 C; período 20–1800 s. Calcula Ku aproximado
  `4*50/(pi*amplitud)` y aplica Tyreus-Luyben: PI `Kp=Ku/3.2`, PID `Kp=Ku/2.2`,
  ambos `Ti=2.2*Pu`; PID `Td=Pu/6.3`. Son estimaciones, no garantía de precisión.
  Fuentes: [ensayo de relé](https://www.mdpi.com/2227-9717/8/2/196),
  [reglas PI](https://ndl.ethernet.edu.et/bitstream/123456789/37690/1/10071.pdf),
  [reglas PID](https://controlstoolbox.com/calculators/pid-tuning/).
- Aborta a objetivo+8 C o 83 C, 45 min totales, 15 min sin cambio de rama o menos
  de 1 C de respuesta en 3 min. Sensor inválido/vencido/hueco, falla de memoria,
  watchdog o protección térmica inhiben el calor. El límite absoluto 85 C sigue
  enclavando Overheat con reconocimiento exclusivamente local.
- Autotune no modifica temperatura/horas del ciclo preparado, su contador, paso,
  copia ni identidad. Timeout de menús solo cierra el menú. PARAR o /detener
  cancelan el ensayo. Reboot nunca retoma una sintonía RAM ni su resultado pendiente.
- Al completar/abortar por límite del ensayo abre cooldown acotado; fallas
  térmicas/memoria/sistema siguen su política OFF. Guardar confirma la calibración
  y el modo sin iniciar. Durante el ensayo llegan consultas, detener y la orden visual `/pantalla`;
  ayuda de red sigue independiente. Ninguna acción nueva se acepta desde Telegram.
- NVS namespace horno: bancos `control-a` / `control-b`, 40 bytes little endian,
  magic/version/generación/modo/Ku/Pu/temperatura/método/FNV-1a; `control-head`,
  24 bytes, confirma banco/generación. Escribir y releer banco inactivo, luego
  marcador y releer todo. Un staging interrumpido no sustituye la calibración activa.
  Marcador o banco activo existente corrupto bloquean StorageFault sin fallback;
  un banco suelto sin marcador es un resultado nunca confirmado y no se usa.
  Corrupción del marcador durante el commit bloquea; no se promete recuperar datos
  corruptos. RunStorage, enum Phase y sus migraciones siguen intactos.
- Desde 1.9.2, CFG: Reloj/WiFi/PID-Autotune/Tiempo a la izquierda sin corchetes;
  versión/Ayuda/Volver a la derecha en filas 2/3/4.
  El menú SSR y sus borradores vencen a los 5 s y vuelven a CFG en principal.
  Guardar control y comenzar el ensayo excluyen OTA también durante sus escrituras.

Las pruebas sintéticas muestran mejoras en plantas concretas y prueban las rutas
lógicas de rechazo/cancelación; no confirman ganancias ni sobrepaso del horno real.
La integración térmica, la validación del cooldown y la sintonía real siguen pendientes.
