# Separación de salidas y plan de control por SSR

Rama: `feature/control-ssr`, creada desde `main` (`02d14b6`). Decisiones del
usuario del 2026-12-04. Primera etapa: firmware 1.8.0. Solo pruebas de PC;
integración física prevista por el usuario dentro de cuatro días.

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

Se implementará en un cambio posterior de esta rama, con versión propia; no
forma parte del regulador de 1.8.0. Puede desarrollarse y probarse en PC antes de
disponer del horno, sin inventar resultados de sintonía física.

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

- [ ] Verificar identificación física de GPIO 4 y GPIO 23, polaridad y OFF en reset.
- [ ] Verificar entrada real del Hirelay a 3,3 V y su interfaz eléctrica.
- [ ] Medir ventilación durante descansos y pasos de bajada; ambas salidas en fallas.
- [ ] Medir curvas vacías/con carga, posición del sensor y cooldown para revisar
  las constantes iniciales.
- [ ] Ejecutar sintonía real cuando existan PI/PID y autotune, y validar estabilidad
  a varias temperaturas/cargas. Las ganancias sintéticas no son ganancias del horno.

No se carga firmware ni se envían órdenes al equipo/bot real por este desarrollo.
`main` y la página pública siguen representando 1.7.8 hasta una integración
explícita de la rama. La exportación local del sitio de esta rama sirve para QA.
