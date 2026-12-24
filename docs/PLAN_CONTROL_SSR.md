# Control de la resistencia y el ventilador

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

## Comprobaciones físicas

- [x] Usuario confirma SSR al iniciar/parar y escucha el relé mecánico conmutar.
  Identificación funcional de ambas salidas comprobada con el módulo como testigo.
- [ ] Verificar OFF durante reset y medir niveles eléctricos.
- [x] Usuario confirma accionamiento del SSR instalado al iniciar y parar.
- [ ] Medir corriente de entrada y disipación con carga.
- [ ] Medir ventilación durante descansos y pasos de bajada; ambas salidas en fallas.
- [ ] Medir curvas vacías/con carga, posición del sensor y cooldown para revisar
  las constantes iniciales.
- [ ] Ejecutar la sintonía real y validar estabilidad
  a varias temperaturas/cargas. Las ganancias sintéticas no son ganancias del horno.

## Contrato de control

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
  media. Amplitud media mínima 0,7 C; período 20–1800 s. Calcula Ku aproximado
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
