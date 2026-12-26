/* Mapa documental del firmware 2.0.17. No ejecuta ni simula el controlador. */
(() => {
    'use strict';
    const node = (id, col, row, title, type, body, facts = [], extra = {}) =>
        ({id, col, row, title, type, body, facts, source:'Oven.h', ...extra});
    const edge = (a, b, label = '', extra = {}) => ({a, b, label, ...extra});
    const graphs = [
        {
            id:'general', tab:'Vista general', title:'Los estados del horno',
            summary:'El ciclo principal está en el centro. A la izquierda, las operaciones del usuario; a la derecha, las protecciones.',
            nodes:[
                node('boot',1,0,'Encendido / reinicio','normal','Primero se ordena OFF. Después se recupera la memoria y se decide si se retoma, se espera o se bloquea.',[],{source:'Horno.ino · CycleStorage.h · RunStorage.h',jump:'arranque'}),
                node('idle',1,1,'PARADO\nIdle','normal','No hay ciclo activo. Quedan preparados los ajustes manuales o el programa seleccionado. La salida está apagada.',['INICIO es una orden explícita: contador cero y primer paso.','Elegir un programa y guardar recetas no lo ponen en marcha.']),
                node('cfg',0,1,'CFG\nReloj · WiFi · Tiempo','config','La configuración está disponible también durante la marcha y no inicia, detiene ni reinicia el contador del ciclo.',['PID-Autotune, Ayuda y Volver completan el menú.','Los borradores se descartan al volver o vencer el tiempo.'],{source:'Display.cpp · RtcClock.h · TimeDisplay.h',jump:'configuracion'}),
                node('prg',0,2,'PRG / Biblioteca','config','PRG permite elegir programas guardados; Biblioteca permite crear y editar letras y secuencias.',['No cambia el programa en ejecución.','Cambiar a manual o elegir otro programa requiere estar inactivo y sin falla.'],{source:'Display.cpp · ProgramTypes.h',jump:'programas'}),
                node('preheat',1,2,'CALENTANDO / ESPERA\nPreheat','active','Todavía no cuenta el tiempo. Espera el objetivo del paso.',['Manual y subida: comienza al alcanzar o superar el objetivo.','Bajada de programa: resistencia OFF y ventilador ON hasta el objetivo.'],{jump:'ciclo'}),
                node('running',1,3,'EN MARCHA\nRunning','active','Cuenta el tiempo del paso y regula con el modo confirmado: histéresis ±2 °C o PI/PID calibrado.',['El contador sigue aunque la temperatura oscile o se enfríe.','SSR GPIO 4 regula la resistencia; relé GPIO 23 mantiene el ventilador continuo. El indicador muestra la orden, no los contactos.'],{jump:'ciclo'}),
                node('stop',0,3,'PARAR / detener','normal','Guarda el tiempo, la fase y el paso. /resumir retoma ese ciclo; un inicio nuevo vuelve a cero.',['En LCD pide confirmación; /detener se aplica directamente.','Si había falla de sensor, cancela su recuperación automática. /resumir requiere lecturas estables.']),
                node('done',1,4,'FINALIZADO\nDone','normal','Terminó la duración manual o el último paso. SSR OFF; abre cooldown con ventilador ON.',['FIN grande centrado: primer giro/pulsación cierra sin acciones; no reaparece para ese ciclo.','Un nuevo INICIO comienza un ciclo nuevo.']),
                node('protection',2,2,'¿Se detectó\nuna protección?','wait','Las protecciones se evalúan durante el funcionamiento. La salida se apaga sin esperar al mínimo de OFF.',['Sensor inválido o vencido: SensorFault.','85 °C o más: Overheat. Memoria y sistema tienen prioridad sobre las fallas térmicas.'],{decision:true,jump:'fallas'}),
                node('sensor',2,3,'ERROR SENSOR\nSensorFault','wait','Guarda el ciclo interrumpido y mantiene OFF. Con ciclo suspendido lo reanuda al estabilizarse el sensor; sin ciclo suspendido vuelve solo a PARADO, sin iniciar.',['Se conserva la ROM elegida al arrancar. El reporte distingue si faltó presencia al pedir la conversión, antes o después de leer.','REVISANDO/ESPERE y ERROR SENSOR son presentaciones de SensorFault; no es otro estado persistido.'],{jump:'sensor-auto'}),
                node('hot',2,4,'SOBRETEMPERATURA\nOverheat','wait','Con 85 °C o más queda enclavada, incluso si ya había falla de sensor.',['Solo RESET local con sensor fresco y menos de 83 °C.','Reconocer deja PARADO; no retoma el ciclo.'],{jump:'fallas'}),
                node('blocked',2,5,'ERROR MEMORIA\nERROR SISTEMA','blocked','StorageFault requiere diagnóstico. SystemFault admite RESET local con las comprobaciones de salud aprobadas.',['La salida queda apagada. Un reinicio común no reconoce un bloqueo que quedó guardado.','Se necesita diagnosticar y corregir la causa; no hay borrado automático ni rescate de registros corruptos.'],{source:'Oven.h · Horno.ino · RunStorage.h',jump:'fallas'})
            ],
            edges:[edge('boot','idle','Sin ciclo activo'),edge('boot','preheat','Preheat guardado',{out:'r',into:'r',via:[[780,80],[780,392]],at:[780,236]}),edge('boot','running','Running guardado',{out:'r',into:'r',via:[[835,80],[835,548]],at:[835,314]}),edge('idle','cfg','CFG / Volver',{out:'l',into:'r',both:true}),edge('idle','prg','PRG',{out:'l',into:'r',via:[[410,236],[410,392]],at:[361,350]}),edge('idle','preheat','INICIO válido'),edge('preheat','running','Alcanza objetivo'),edge('running','done','Último tiempo cumplido'),edge('running','stop','PARAR',{out:'l',into:'r'}),edge('done','preheat','Nuevo INICIO válido',{out:'l',into:'l',via:[[420,704],[420,392]],at:[420,628]}),edge('stop','idle','Queda PARADO',{out:'r',into:'l',via:[[330,548],[330,236]],at:[330,470]}),edge('running','protection','Vigilancia continua',{out:'r',into:'l',via:[[805,548],[805,392]],at:[805,468]}),edge('protection','sensor','Sensor'),edge('protection','hot','≥85 °C',{out:'r',into:'r',via:[[1150,392],[1150,704]],at:[1150,624]}),edge('protection','blocked','NVS / sistema',{out:'l',into:'l',via:[[845,392],[845,860]],at:[845,782]})]
        },
        {
            id:'arranque',tab:'Arranque y memoria',title:'Qué sucede al encender o reiniciar',
            summary:'La ausencia de un registro permite valores iniciales. Un registro existente corrupto bloquea: no se usa una copia vieja para seguir.',
            nodes:[
                node('off',1,0,'Orden OFF\nantes de iniciar GPIO','normal','Primero ordena OFF y reserva el bloqueo de control/OTA. Inicializa buses, watchdog, RTC, entradas, sensor y red.',['El relé permanece inhibido hasta que se cumplan las protecciones.','Un fallo al inicializar el watchdog o las entradas provoca SystemFault.'],{source:'Horno.ino · OtaGate.h'}),
                node('load',1,1,'Leer ejecución\ny biblioteca','normal','Carga el registro prioritario y valida tamaño, contenido y checksum. Las migraciones se escriben y releen.',['Ejecución: run-v2 → cycle → record-debug → record → defaults, por existencia.','Biblioteca: library-v2 → library-v1 → vacía. Ausente no significa recetas inventadas.','run-v2: 320 bytes. Formato 4 durante una parada voluntaria, formato 3 para el resto. El formato 2 se migra.'],{source:'RunStorage.h · CycleStorage.h · ProgramStorage.h'}),
                node('valid',1,2,'¿Lectura y\nmigración válidas?','normal','La corrupción existente y la migración sin verificar son bloqueantes. No se borran claves antiguas ni se vuelve a ellas si la prioritaria está corrupta.',[],{decision:true,source:'RunStorage.h · ProgramStorage.h'}),
                node('memory',0,2,'ERROR MEMORIA\nStorageFault','blocked','Una clave prioritaria vacía, parcial, corrupta o con escritura no verificada mantiene la salida OFF.',['No hay RESET local ni remoto para esta fase.','Diagnosticar y corregir el almacenamiento; no se borra la NVS automáticamente.'],{source:'Horno.ino · RunStorage.h',jump:'fallas'}),
                node('reset',1,3,'¿Reinicio permitido\ny watchdog listo?','normal','POWERON, brownout, reset externo y reinicio software permiten restaurar un activo. Watchdog, panic y causas desconocidas bloquean un ciclo activo o suspendido.',['La fase previa suspendida también cuenta como activa para esta evaluación.','Watchdog no disponible bloquea incluso si estaba parado.'],{decision:true,source:'CycleStorage.h · Horno.ino'}),
                node('system',2,3,'ERROR SISTEMA\nSystemFault','blocked','La recuperación queda bloqueada por sistema. Un reinicio no se toma como permiso para saltar esta fase guardada.',['RESET local lleva a PARADO si pasan las comprobaciones de salud.','Requiere diagnóstico de causa, corrección y un procedimiento de recuperación.'],{source:'CycleStorage.h · Oven.h',jump:'fallas'}),
                node('phase',1,4,'¿Qué fase\nquedó guardada?','normal','Restaura ajustes, selección, copia congelada, índice, fase y contador.',['Sin registros: manual 60 °C / 8 h, parado.','Un activo del record histórico más antiguo importa ajustes y queda parado, contador cero; record-debug y formatos actuales preservan activos.'],{decision:true,source:'RunStorage.h · CycleStorage.h'}),
                node('savedfault',0,4,'Falla guardada','wait','En un reinicio normal, SensorFault conserva su origen y espera lecturas estables: retoma el ciclo suspendido o, sin ciclo, vuelve solo a PARADO. Overheat exige RESET local.',['StorageFault y SystemFault siguen bloqueados.','Una falla de firmware ≤1.7.5 puede carecer de fase suspendida; no se adivina.'],{jump:'fallas',source:'RunStorage.h · Oven.h'}),
                node('active',2,4,'Preheat o Running\nguardados','active','Conserva el tiempo confirmado sin sumar el apagón ni el arranque.',['Checkpoint cada 30 s: un corte abrupto puede perder hasta ese intervalo no escrito.','La primera evaluación con sensor válido conserva exactamente el contador guardado.'],{source:'Oven.h · Horno.ino'}),
                node('inactive',1,5,'Idle / Done\nqueda inactivo','normal','Idle queda preparado y Done finalizado. Ambos requieren un nuevo INICIO.',['No hay reinicio automático del contador para volver a correr.','La falta de RTC no impide por sí sola el control térmico.']),
                node('fresh',2,5,'Lectura fresca\ny protecciones','normal','Antes de habilitar calor exige sensor válido, NVS/watchdog sanos y exclusión OTA. Histéresis conserva mínimo OFF de 10 s; PI/PID inhibe el arranque 10 s.',['Una lectura inválida genera SensorFault.','85 °C o más genera Overheat.'],{source:'Horno.ino · Oven.h'}),
                node('resume',2,6,'Retoma el ciclo\nsin contar el corte','active','Running sigue desde el contador aunque esté más frío. Preheat espera su objetivo; en un programa comprueba la dirección térmica al restaurar.',[],{jump:'ciclo'})
            ],
            edges:[edge('off','load'),edge('load','valid'),edge('valid','memory','No',{out:'l',into:'r'}),edge('valid','reset','Sí'),edge('reset','system','No',{out:'r',into:'l'}),edge('reset','phase','Sí'),edge('phase','savedfault','Falla',{out:'l',into:'r'}),edge('phase','active','Activo',{out:'r',into:'l'}),edge('phase','inactive','Inactivo'),edge('active','fresh'),edge('fresh','resume','Habilitado')]
        },
        {
            id:'ciclo',tab:'Ciclo y regulación',title:'Cómo ejecuta y cuenta un ciclo',
            summary:'El tiempo empieza al alcanzar el objetivo de cada paso. Una vez contando, las oscilaciones térmicas no lo pausan.',
            nodes:[
                node('request',1,0,'INICIO / iniciar','normal','Inicio explícito desde Idle o Done. Es un ciclo nuevo: contador cero, primer paso y nueva identidad de ejecución.',['No acepta INICIO durante una falla o un ciclo activo.','Elegir programa y guardar recetas no inician.'],{source:'Oven.h · Horno.ino'}),
                node('gate',1,1,'¿Inicio habilitado?','normal','Comprueba sensor fresco, temperatura <85 °C, NVS/watchdog sanos, biblioteca seleccionada vigente y reserva OTA.',['Si cambió la biblioteca, hay que volver a elegir el programa.','El ciclo preparado se guarda y relee antes de permitir salida.'],{decision:true,source:'Horno.ino · SensorRestart.h · OtaGate.h'}),
                node('reject',0,1,'Rechazar orden\ny explicar motivo','wait','No inicia ni borra el contador por una orden rechazada. Informa el motivo en LCD o Telegram.',['Inicio remoto directo sigue las mismas protecciones.'],{source:'Horno.ino · OvenNetwork.cpp'}),
                node('preheat',1,2,'Preheat\ncontador detenido','active','Espera el objetivo del primer paso o del siguiente. Para programas usa sus pasos congelados.',['La duración configurada es de mantenimiento, sin sumar la espera térmica.']),
                node('direction',1,3,'¿Paso en subida\no en bajada?','normal','El programa determina la dirección al preparar el paso. El modo manual espera alcanzar o superar su objetivo.',[],{decision:true}),
                node('up',0,3,'Subida / manual\nT ≥ objetivo','active','Pide calor bajo el objetivo y espera el primer cruce. La salida depende también del mínimo OFF.',['Temperatura configurada 20–80 °C, pasos de 1 °C.']),
                node('down',2,3,'Bajada de programa\nT ≤ objetivo','wait','Resistencia OFF y ventilador ON hasta enfriar al objetivo.',['SSR en GPIO 4; relé del ventilador en GPIO 23. El contador espera el cruce.']),
                node('run',1,4,'Running\ncuenta sin pausas','active','Empieza a contar después del cruce y continúa aunque se aleje del objetivo. Usa resta unsigned de millis, tolerante al rollover.',['HISTERESIS: ON en objetivo−2, OFF en objetivo+2; conserva demanda en banda. PI/PID calibrado: ventanas de 2 s.','OFF inmediato. Histeresis espera 10 s desde OFF; PI/PID inhibe 10 s al iniciar/rearmar, sin ese bloqueo entre ventanas.','RTC solo presenta hora/fin y no añade tiempo al contador.']),
                node('edit',0,4,'Ajuste manual\ndurante marcha','config','Cambiar temperatura u horas no reinicia el tiempo. En un programa estos ajustes se rechazan.',['Duración 1–99 h, pasos de 1 h.','Acortar a lo ya transcurrido termina; alargar extiende.'],{source:'Oven.h · Display.cpp'}),
                node('elapsed',1,5,'¿Cumplió el tiempo\ndel paso?','normal','Cada paso compara su contador con su duración. La oscilación térmica no vuelve a detenerlo.',[],{decision:true}),
                node('more',1,6,'¿Quedan pasos\nen el programa?','normal','En manual no hay otro paso. En programas avanza sin estados Idle o Done intermedios.',[],{decision:true}),
                node('done',0,6,'Done\nSSR OFF · cooldown','normal','Final manual o del último paso. Abre cooldown sin agregar tiempo al mantenimiento.',['Editar ajustes no reactiva Done.']),
                node('advance',2,6,'OFF · siguiente paso\nguardar y releer','active','Guarda juntos el nuevo índice, objetivo, duración y contador cero antes de permitir otro ON. No libera la reserva de ciclo/OTA.',['Si falla el guardado: StorageFault, salida OFF.','Ediciones de biblioteca durante la marcha no alteran la copia en ejecución.'],{source:'Oven.h · RunStorage.h · Horno.ino'})
            ],
            edges:[edge('request','gate'),edge('gate','reject','No',{out:'l',into:'r'}),edge('gate','preheat','Sí'),edge('preheat','direction'),edge('direction','up','Subida',{out:'l',into:'r'}),edge('direction','down','Bajada',{out:'r',into:'l'}),edge('up','run','Primer cruce',{out:'b',into:'l',via:[[165,680],[425,680],[425,704]],at:[270,668]}),edge('down','run','Primer cruce',{out:'b',into:'r',via:[[1005,680],[745,680],[745,704]],at:[900,668]}),edge('run','elapsed'),edge('elapsed','run','No',{out:'r',into:'r',via:[[810,860],[810,704]],at:[810,786]}),edge('elapsed','more','Sí'),edge('more','done','No',{out:'l',into:'r'}),edge('more','advance','Sí',{out:'r',into:'l'}),edge('advance','preheat','Volver a esperar',{out:'r',into:'r',via:[[1153,1016],[1153,392]],at:[1153,782]}),edge('edit','run','Sin reiniciar',{out:'r',into:'l'})]
        },
        {
            id:'sensor-auto',tab:'Sensor: automática',title:'Cuándo se recupera solo',
            summary:'Corta la resistencia y guarda el ciclo. Lo retoma automáticamente al confirmar lecturas estables, incluso tras una interrupción larga; sin ciclo suspendido vuelve solo a PARADO, sin iniciar.',
            nodes:[
                node('fault',1,0,'Lectura inválida\no vencida','wait','Lectura inválida/desconexión o última muestra con más de 3000 ms. DS18B20: conversión asíncrona de 800 ms, cada 1000 ms.',['No sustituye una lectura inválida por una temperatura vieja para permitir calor.'],{source:'Config.h · Oven.h · Horno.ino'}),
                node('off',1,1,'OFF y guardar\nSensorFault + ciclo','wait','Apaga inmediatamente y guarda fase previa, contador, índice y pasos. El tiempo en falla no cuenta.',['Si falla este guardado, queda bloqueado por memoria.'],{source:'Oven.h · RunStorage.h · Horno.ino'}),
                node('eligible',1,2,'¿Hay un ciclo\nsuspendido?','normal','Con una fase Preheat/Running guardada espera la recuperación, incluso tras un reinicio normal.',['Watchdog, excepción u otro reinicio anormal con ciclo activo o suspendido bloquean por sistema.','Sin un ciclo identificado, monitorea y vuelve solo a PARADO al confirmar lecturas estables.'],{source:'Oven.h · Config.h',decision:true}),
                node('manual',2,2,'Sin ciclo suspendido\nvuelve solo a PARADO','wait','Mantiene SensorFault con salida OFF y monitorea. Al confirmar tres lecturas frescas <83 °C durante 2 s vuelve a Idle, con guardado verificado y siempre que no haya OTA en curso; no inicia.',['Conserva una parada voluntaria guardada: /resumir sigue disponible.','Sin /debug solo avisa si la falla pasa de 1 minuto; con /debug informa cada episodio.','Si falla el guardado queda StorageFault. El LCD muestra ERROR SENSOR o REVISANDO con ESPERE.'],{jump:'sensor-operador',source:'SensorRestart.h'}),
                node('observe',1,3,'REVISANDO / ESPERE\nhasta lectura estable','wait','La espera permanece mientras el sensor siga inestable. El LCD ofrece ESPERE durante la revisión.',['La falla recuperada se cuenta en el próximo aviso periódico y en /estado.','/detener cancela la reanudación pendiente.'],{source:'Oven.h · Display.cpp · Horno.ino'}),
                node('hot',0,3,'Lectura ≥85 °C\nOverheat','wait','La sobretemperatura corta y enclava inmediatamente, incluso durante la observación.',['Ya no admite recuperación automática ni reconocimiento remoto.'],{jump:'fallas'}),
                node('stable',1,4,'¿Tres lecturas\n<83 °C\ndurante 2 s?','normal','Exige tres conversiones válidas y frescas, separadas ≥800 ms, durante ≥2 s.',['Inválida, vencida o ≥83 °C reinicia la confirmación.'],{source:'Oven.h · Config.h',decision:true}),
                node('resume',0,4,'Reservar OTA\nguardar ciclo retomado','active','Comprueba NVS/watchdog y reserva de control, retoma la fase y escribe/relee antes de permitir GPIO.',['Conserva contador, paso, serial y ajustes congelados.','Con 7 de 8 h guardadas queda 1 h. No añade espera, apagado ni arranque.','Mantiene el bloqueo de OFF→ON de 10 s.'],{source:'SensorRestart.h · Horno.ino'}),
                node('return',0,5,'Retoma el ciclo\ny registra la falla','active','Vuelve a Preheat o Running según el ciclo interrumpido. El recuento del ciclo se muestra en el aviso periódico y en /estado.',['El relé conserva el bloqueo de encendido.'],{jump:'ciclo',source:'SensorRestart.h · Horno.ino'}),
            ],
            edges:[edge('fault','off'),edge('off','eligible'),edge('eligible','manual','No',{out:'r',into:'l'}),edge('eligible','observe','Sí'),edge('observe','hot','En cualquier momento',{out:'l',into:'r'}),edge('observe','stable'),edge('stable','resume','Sí',{out:'l',into:'r'}),edge('resume','return'),edge('stable','observe','No: sigue leyendo',{out:'r',into:'r',via:[[805,548],[805,392]],at:[805,470]})]
        },
        {
            id:'sensor-operador',tab:'Sensor: Telegram / RESET',title:'Qué hacer con la falla de sensor',
            summary:'Con ciclo suspendido, /reanudar lo retoma. Sin ciclo, el horno vuelve solo a PARADO sin iniciar. /reset_sensor deja Idle; /iniciar comienza un ciclo nuevo.',
            nodes:[
                node('latched',1,0,'SensorFault\ncon o sin ciclo','wait','Se canceló con PARAR o la falla ocurrió fuera de un ciclo activo. La salida queda OFF.',['La falla se conserva aunque el sensor ya vuelva a dar números válidos.','Sin ciclo suspendido vuelve solo a PARADO; con ciclo suspendido espera estabilidad y /reanudar.'],{source:'Oven.h · SensorRestart.h'}),
                node('monitor',1,1,'Sigue leyendo\nel sensor','wait','El muestreo sigue activo mientras hay falla. No hay un bucle de espera que frene el control o las entradas.',['Inválida/stale/83 °C reinicia la confirmación.','85 °C o más promueve a Overheat y exige RESET local.'],{source:'Oven.h · Horno.ino'}),
                node('stop',0,1,'/detener\ncancela reanudación','normal','Cancela la recuperación automática y guarda el avance como parada voluntaria.',['Una recuperación posterior no vuelve a iniciar lo cancelado.','Cuando el sensor se estabilice, /resumir continúa el mismo ciclo. Para empezar de cero, /reset_sensor y luego /iniciar.'],{source:'Oven.h · OvenNetwork.cpp'}),
                node('stable',1,2,'¿Tres lecturas\nfrescas <83 °C\ndurante 2 s?','normal','Comparte la confirmación usada por las operaciones remotas: tres conversiones, separación ≥800 ms, duración ≥2 s.',[],{decision:true}),
                node('notice',1,3,'Aviso: sensor recuperado','wait','Notifica una vez por episodio; sin ciclo, la recuperación automática vuelve a PARADO y solo avisa si la falla pasó de 1 minuto o con /debug activado.',['No garantiza entrega del mensaje; /estado permite consultar la situación.','Los comandos exigen usuario/chat privado autorizado, hora válida y mensaje reciente.'],{source:'SensorRestart.h · OvenNetwork.cpp'}),
                node('origin',1,4,'¿Hay ciclo\nguardado para retomar?','normal','La fase suspendida identifica Preheat o Running. 00:00 no permite deducirla.',['Puede faltar por una falla anterior a 1.7.6 o por ocurrir estando parado.','No se inventa la fase ni se rescatan horas que ya se borraron por un inicio nuevo.'],{source:'RunStorage.h · SensorRestart.h',decision:true}),
                node('resume',0,4,'/reanudar\nalias /reiniciar','active','Retoma el mismo contador, fase y paso; conserva el programa congelado aunque se haya editado la biblioteca.',['Reserva OTA y guarda/relee antes de GPIO.','No suma falla, apagado ni arranque. No vuelve al primer paso.'],{source:'SensorRestart.h · Horno.ino'}),
                node('cycle',0,5,'Continúa el ciclo','active','En Running continúa el tiempo aunque haya enfriado. En Preheat conserva la espera y su dirección.',['Sigue vigente el bloqueo OFF→ON de 10 s.'],{jump:'ciclo'}),
                node('reset',2,4,'/reset_sensor','normal','Reconoce la falla de sensor recuperado estable y deja Idle; descarta la suspensión sin iniciar. RESET local queda para EXCESO TEMP y ERROR SISTEMA.',['Descarta la posibilidad de reanudar ese ciclo; no borra el contador hasta un inicio nuevo.','No admite sobretemperatura ni fallas de memoria/sistema desde Telegram.'],{source:'SensorRestart.h · Oven.h'}),
                node('idle',2,5,'PARADO\nsin inicio automático','normal','La recuperación se guarda y relee. El equipo queda apagado y espera una acción; no inicia por sí solo.',['Si cambió la biblioteca, volver a elegir con /usar Pxx o /manual antes de iniciar.'],{source:'Horno.ino · SensorRestart.h'}),
                node('new',2,6,'/iniciar\nciclo NUEVO','active','Contador cero y primer paso. Sirve también tras /reset_sensor o cuando la recuperación automática ya dejó PARADO.',['Un nuevo inicio sigue sujeto a todas las protecciones y revisión de selección.'],{jump:'ciclo',source:'Oven.h · Horno.ino'})
            ],
            edges:[edge('latched','monitor'),edge('monitor','stable'),edge('stable','monitor','No: sigue leyendo',{out:'r',into:'r',via:[[800,392],[800,236]],at:[800,314]}),edge('stable','notice','Sí'),edge('notice','origin'),edge('origin','resume','Sí: conservar ciclo',{out:'l',into:'r'}),edge('resume','cycle'),edge('origin','reset','No: iniciar nuevo',{out:'r',into:'l'}),edge('notice','reset','/reset_sensor',{out:'r',into:'t',via:[[1005,548]],at:[900,536]}),edge('reset','idle'),edge('idle','new','Orden explícita'),edge('monitor','stop','Cancelar',{out:'l',into:'r'})]
        },
        {
            id:'configuracion',tab:'Configuración y LCD',title:'Ajustes que acompañan al ciclo',
            summary:'Los menús no reinician el contador. Volver o el timeout descartan borradores; el portal WiFi tiene su propio plazo.',
            nodes:[
                node('cfg',1,0,'Principal → CFG','config','Opciones: Reloj RTC, WiFi, PID-Autotune y Tiempo a la izquierda; versión, Ayuda y Volver a la derecha en filas 2, 3 y 4. Se navega girando y pulsando el encoder.',['CFG y secundarias: 5 s. PID-Autotune y sus subpantallas: 15 s. El timeout descarta borradores y devuelve foco al botón de origen.','La edición manual de objetivo/duración está solo en principal; borrador de 30 s.','El LCD solicita recuperación si falla una escritura I²C. Periódica: 90 s con resistencia activa, 5 min si está apagada.'],{source:'Display.cpp · Config.h'}),
                node('clock',0,1,'Reloj RTC','config','Permite editar hora, minuto y fecha si existe el DS3231. Si no está, no ofrece edición.',['Presentación Buenos Aires UTC−3, formato H:MM de 24 h sin cero inicial.'],{source:'Display.cpp · RtcClock.h'}),
                node('wifi',1,1,'WiFi','config','Muestra la IP LAN real conectado o SIN CONEXIÓN sin IP; solo muestra la IP del portal si el AP está activo.',['WiFi sigue activo en todas las fases, sin ahorro.','Un cambio de conectividad no modifica relé ni contador.'],{source:'OvenNetwork.cpp · Display.cpp'}),
                node('time',2,1,'Tiempo','config','Elige la forma de presentar el mismo contador. No modifica Oven ni el tiempo acumulado.',[],{source:'TimeDisplay.h · Display.cpp'}),
                node('clockedit',0,2,'Editar → Guardar\no descartar','config','Solo Guardar aplica y verifica la lectura del RTC. Volver o timeout descartan.',['RTC guarda UTC; el editor convierte desde la hora local.','El modo manual queda guardado y evita que NTP sobreescriba el RTC. NTP del sistema sigue sirviendo a TLS.','RTC ausente/inválido no detiene por sí solo el control térmico.'],{source:'Horno.ino · RtcClock.h'}),
                node('portal',1,2,'Config. local\nabre Horno-Setup','config','AP solo por acción local en CONFIG → WiFi → Config. local. Dirección 192.168.4.1, plazo de 5 minutos.',['No se abre automáticamente por desconexión ni al finalizar.','El timeout de CFG no cierra el AP; tiene un plazo independiente.'],{source:'OvenNetwork.cpp · Config.h'}),
                node('views',2,2,'Transcurrido\nRestante / Fin','config','Transcurrido muestra el contador; Restante redondea hacia arriba al minuto. Fin requiere Running, RTC válido y último paso.',['Preheat, Idle, Done y fallas: Fin muestra --:--.','F+N indica días posteriores. Preferencia guardada aparte del registro térmico.','Preferencia ausente o inválida usa Transcurrido.'],{source:'TimeDisplay.h'}),
                node('sta',1,3,'Guardar / salir / 5 min\nrestaura STA','config','Cierra el portal y vuelve al modo de conexión normal, sin borrar credenciales.',['Reintento cada 30 s sin IP; reconexión automática.','El icono indica conectado; “-” desconectado; “A” portal activo.'],{source:'OvenNetwork.cpp · StationRetry.h',jump:'red'}),
                node('help',0,3,'Ayuda / Volver','config','Ayudas LCD de cuatro filas de texto: girar desplaza una línea, pulsar vuelve. Nombres en mayúsculas en el LCD real.',['La inversión de palabras pertenece al mockup, no al LCD real.','Volver no guarda borradores pendientes.'],{source:'Display.cpp · HelpText.h'}),
                node('read',2,3,'30 s sin actividad\ntemperatura grande','config','Solo durante Preheat/Running en la principal sin edición pendiente. Muestra temperatura grande con c minúscula y datos del ciclo.',['El primer evento completo del encoder o botón solo vuelve a la principal; no ejecuta la acción enfocada.','Falla, fin o parada vuelven a la pantalla normal; OTA tiene prioridad.'],{source:'Display.cpp · LargeTemperature.h'}),
                node('back',1,4,'Principal\nel ciclo sigue igual','normal','Los ajustes de presentación, reloj y navegación no arrancan ni paran el horno ni reinician su contador.',['La regulación y las protecciones continúan mientras se usan los menús.'],{source:'Horno.ino · Display.cpp'})
            ],
            edges:[edge('cfg','clock','Reloj',{out:'l',into:'t',via:[[165,80]],at:[300,68]}),edge('cfg','wifi','WiFi'),edge('cfg','time','Tiempo',{out:'r',into:'t',via:[[1005,80]],at:[875,68]}),edge('clock','clockedit'),edge('wifi','portal','Acción local'),edge('time','views'),edge('portal','sta'),edge('clockedit','help','Volver / ayuda'),edge('views','read','Presentación'),edge('sta','back'),edge('help','back','Volver',{out:'b',into:'l',via:[[165,704]],at:[305,692]}),edge('read','back','Actividad',{out:'b',into:'r',via:[[1005,704]],at:[870,692]})]
        },
        {
            id:'programas',tab:'Programas y biblioteca',title:'Crear, preparar y ejecutar recetas',
            summary:'Guardar una receta, elegir un programa e iniciar son acciones distintas. Una edición nunca cambia el ciclo que ya está corriendo.',
            nodes:[
                node('prg',1,0,'Principal → PRG / Pxx','config','PRG ofrece programas guardados con nombre y horas. Durante un activo o falla no permite seleccionar otro programa.',['En marcha se identifica Pxx; permite consultar ejecución y acceder a Biblioteca.','Todas las pantallas PRG vuelven tras 20 s sin actividad, descartando borradores.'],{source:'Display.cpp'}),
                node('list',0,1,'Lista de programas\nguardados','config','Solo muestra programas que existen. Hasta diez P01–P10, con nombres ASCII de hasta ocho caracteres.',['Una biblioteca ausente empieza vacía; no inventa recetas.'],{source:'Display.cpp · ProgramStorage.h'}),
                node('library',2,1,'Biblioteca\nSubprogramas / Programas','config','Edición por encoder o Telegram autorizado. Ayuda Programas y Volver completan el menú.',['Se puede editar sin alterar una ejecución ya congelada.'],{source:'Display.cpp · TelegramPrograms.h'}),
                node('review',0,2,'Revisar programa\ntotal y pasos','config','La revisión muestra Elegir Pxx, total de horas y pasos. La selección se valida en control.',['Los totales usan 64 bits y no incluyen esperas de temperatura.','Si cambió la biblioteca mientras se revisaba, hay que volver a revisar.'],{source:'Display.cpp · ProgramTypes.h'}),
                node('manual',1,2,'Volver a manual','config','Solo estando inactivo y sin falla. Recupera los ajustes manuales guardados.',['Está disponible desde PRG o Biblioteca → Programas cuando corresponde.','No detiene ni transforma en manual un programa que está activo.'],{source:'Display.cpp · Oven.h'}),
                node('slots',2,2,'Letras A–J\n20–80 °C · 1–99 h','config','Cada subprograma define temperatura y duración. Guardar confirma.',['No permite borrar letras usadas por programas.','Editar una letra no cambia la copia del ciclo en curso.'],{source:'ProgramTypes.h · ProgramEdits.h'}),
                node('choose',0,3,'Elegir Pxx\nqueda PARADO','normal','Prepara el programa y conserva su revisión. Elegir NO inicia.',['La principal identifica el programa seleccionado como Pxx PARADO.','Un próximo INICIO comprueba que la biblioteca siga vigente.'],{source:'Oven.h · Horno.ino'}),
                node('idle',1,3,'Manual preparado\nqueda PARADO','normal','Seleccionar manual tampoco inicia. El nuevo INICIO usa los ajustes manuales y contador cero.',[],{source:'Oven.h'}),
                node('sequence',2,3,'P01–P10\n1–20 pasos, repetibles','config','Arma secuencias como A–B–A–C, inserta/quita pasos y permite nombre de hasta ocho caracteres.',['No borra el programa seleccionado.','El borrador de Telegram vence en 5 min; Guardar confirma y no inicia.'],{source:'ProgramTypes.h · TelegramPrograms.h · ProgramEdits.h'}),
                node('start',0,4,'INICIO explícito\ncopia congelada','active','Pone en marcha la selección preparada. Cada paso espera su objetivo y luego cuenta sin pausas térmicas.',['PARAR cancela todo. Otro INICIO vuelve al primer paso.','Una nueva selección es necesaria antes del próximo inicio si cambió la biblioteca.'],{jump:'ciclo',source:'Oven.h · Horno.ino'}),
                node('save',2,4,'Guardar\nescritura verificada','config','Actualiza la biblioteca y su revisión; no inicia ni cambia la copia activa. La lista de PRG refleja lo guardado.',['Fallo al guardar biblioteca: StorageFault y salida OFF.','Volver o timeout descarta; el portal AP sigue su propio plazo.'],{source:'ProgramStorage.h · Horno.ino'}),
                node('telegram',1,5,'Telegram: mismo control\nasistentes y atajos','config','/sub, /programa, /nombre, /usar, /manual y /borrar pasan por validación común y revisión de biblioteca.',['Durante un borrador, el texto Iniciar no ejecuta un inicio; /iniciar explícito sí puede hacerlo si cumple las protecciones.','/temp y /time se rechazan en programas. Ayuda no modifica el borrador.'],{jump:'red',source:'TelegramPrograms.h · OvenNetwork.cpp'})
            ],
            edges:[edge('prg','list','Elegir',{out:'l',into:'t',via:[[165,80]],at:[310,68]}),edge('prg','library','Editar',{out:'r',into:'t',via:[[1005,80]],at:[880,68]}),edge('prg','manual','Solo inactivo'),edge('list','review'),edge('review','choose','Elegir'),edge('choose','start','INICIO'),edge('manual','idle'),edge('idle','start','INICIO',{out:'b',into:'r',via:[[585,704]],at:[440,692]}),edge('library','slots'),edge('slots','sequence','Combinar letras'),edge('sequence','save','Confirmar'),edge('save','telegram','También remoto',{out:'b',into:'r',via:[[1005,860]],at:[870,848]})]
        },
        {
            id:'red',tab:'Red, Telegram y OTA',title:'La red acompaña al control',
            summary:'Las operaciones de red viven en otra tarea. Un corte de WiFi no altera temperatura, relé ni contador.',
            nodes:[
                node('network',1,0,'Tarea de red\nindependiente','config','Trabaja con snapshots, colas y atómicos; nunca modifica Oven, LCD ni GPIO directamente.',['Una operación de red bloqueante no pertenece al bucle de control.'],{source:'OvenNetwork.cpp · OvenNetwork.h'}),
                node('wifi',0,1,'STA conectado\no reintentando','config','WiFi siempre activo y reconexión automática; reintento cada 30 s sin IP.',['Perder WiFi no para ni altera el ciclo.','AP solo local, 5 min, nunca automático.'],{jump:'configuracion',source:'OvenNetwork.cpp · StationRetry.h'}),
                node('telegram',1,1,'Mensaje Telegram','config','HTTPS con CA, getUpdates con offset y envío con confirmación HTTP; no garantiza entrega de avisos.',['RTC o NTP aportan UTC para validar hora y TLS.','/b1 a /b99 envían el estado con intentos, CRC, pausas y relación con conmutaciones. El aviso compara el ciclo con el intervalo desde el último envío. /b0 lo desactiva.','Sin hora válida o sin conexión, Telegram puede no estar disponible; el control local continúa.'],{source:'OvenNetwork.cpp · TelegramPolicy.h'}),
                node('ota',2,1,'Solicitud OTA','config','ArduinoOTA escucha en horno-esp32.local, UDP 3232, cuando el horno está libre. El nombre local se mantiene durante el ciclo; el puerto OTA se vuelve a anunciar al parar o al terminar el enfriamiento.',['Solo se entrega aplicación; se conservan registros y credenciales.'],{source:'OvenNetwork.cpp · OtaGate.h'}),
                node('auth',1,2,'¿Autorizado\ncon hora válida\ny reciente?','normal','Exige ID int64 del chat y del remitente autorizado, hora válida y antigüedad ≤90 s; tolera hasta 10 s de adelanto.',['Usuario editable o nombre del bot no reemplazan los IDs.','Si falla la validación no llega una orden al control.'],{decision:true,source:'TelegramPolicy.h · OvenNetwork.cpp'}),
                node('ignore',0,2,'Descartar / rechazar\nno cambia el horno','normal','No ejecuta mensajes ajenos, viejos o con reloj inválido. Órdenes inválidas o vencidas no saltan las protecciones.',[],{source:'OvenNetwork.cpp · Horno.ino'}),
                node('otagate',2,2,'¿Sin ciclo/tune/cool,\nAP cerrado y reserva?','normal','Inicio y OTA se excluyen atómicamente: uno no puede habilitarse mientras el otro posee la reserva.',['Si está activo, OTA se rechaza; no ejecuta PARAR para actualizar.','Las rutas web /update y /u están bloqueadas.'],{decision:true,source:'OvenNetwork.cpp · OtaGate.h'}),
                node('command',1,3,'Lista permitida\ny cola de control','config','Una orden en cola vence a los 3 s. Control verifica de nuevo fase, datos y protecciones; red espera respuesta correlacionada.',['/estado, /iniciar, /detener, /resumir, /debug, ajustes manuales, biblioteca y selección.','/reanudar y /reset_sensor solo SensorFault estable; no hay RESET remoto general.','Ayuda, /ayuda y /help se responden en red sin tocar control ni borradores.'],{source:'OvenNetwork.h · OvenNetwork.cpp · Horno.ino'}),
                node('upload',2,3,'Transferencia\nsalida OFF','config','Reserva OTA durante la transferencia y muestra progreso LCD. Bloquea el inicio del ciclo.',['Un error de transferencia no ordena empezar un ciclo.','Una actualización correcta reinicia por software; la restauración sigue la política de arranque.'],{source:'OvenNetwork.cpp · OtaGate.h'}),
                node('reply',1,4,'Resultado y estado\néxito o rechazo','config','Responde con resultado y estado actualizado. Los avisos de fases, fin y recuperación no se repiten en cada tick.',['Ante respuesta incierta, consultar /estado antes de repetir órdenes.','/start muestra teclado y estado, no inicia.','El estado usa palabras simples; /debug agrega el detalle técnico al final.'],{source:'OvenNetwork.cpp'}),
                node('reboot',2,4,'Reinicio software\nrestaurar memoria','normal','Un ciclo activo guardado se conserva tras un reinicio software normal. Una falla guardada sigue su política de intervención.',['Nunca se añade apagado, transferencia ni arranque al contador.'],{jump:'arranque',source:'CycleStorage.h · Horno.ino'}),
                node('sensor',0,4,'Comandos de sensor\nreanudar / reconocer','config','/reanudar conserva tiempo y paso. /reset_sensor deja parado; después /iniciar es un ciclo nuevo.',['Requieren estabilidad del sensor, NVS/watchdog y reserva OTA.'],{jump:'sensor-operador',source:'SensorRestart.h'})
            ],
            edges:[edge('network','wifi','Conectividad',{out:'l',into:'t',via:[[165,80]],at:[310,68]}),edge('network','telegram','Bot'),edge('network','ota','Actualización',{out:'r',into:'t',via:[[1005,80]],at:[880,68]}),edge('telegram','auth'),edge('auth','ignore','No',{out:'l',into:'r'}),edge('auth','command','Sí'),edge('command','reply','Validar y ejecutar'),edge('reply','sensor','Caso sensor',{out:'l',into:'r'}),edge('ota','otagate'),edge('otagate','upload','Sí; no: rechaza'),edge('upload','reboot','Completada')]
        },
        {
            id:'fallas',tab:'Fallas y bloqueos',title:'Recuperable no significa lo mismo en todas las fallas',
            summary:'SensorFault tiene recuperación automática: retoma el ciclo suspendido o vuelve a PARADO sin ciclo. Overheat exige reconocimiento local. SystemFault admite RESET local. StorageFault requiere diagnóstico.',
            nodes:[
                node('guard',1,0,'Protección detectada\nprioridad al OFF','wait','La salida se inhibe por falla. El retardo de 10 s limita el encendido, nunca demora el apagado.',['El permiso de calor requiere además NVS/watchdog sanos, lectura fresca y ausencia de OTA.'],{source:'Oven.h · Horno.ino'}),
                node('sensor',0,1,'SensorFault\nERROR SENSOR / REVISANDO','wait','Inválida, desconexión o stale. Espera lecturas estables: retoma un ciclo suspendido o, sin ciclo, vuelve solo a PARADO sin iniciar.',[],{jump:'sensor-auto'}),
                node('hot',1,1,'Overheat\nSOBRETEMPERATURA','wait','Lectura ≥85 °C, incluso si ya había SensorFault. Queda enclavada.',['No tiene recuperación automática ni reconocimiento por Telegram.']),
                node('memory',2,1,'StorageFault\nERROR MEMORIA','blocked','La corrupción del registro de ejecución o de la biblioteca, una migración fallida o su guardado no verificado inhiben la salida.',['No vuelve a datos viejos si existe un registro prioritario corrupto.','Si falla guardar una falla, no se puede garantizar que ese enclavamiento sobreviva a otro reset.'],{source:'RunStorage.h · ProgramStorage.h · Horno.ino'}),
                node('sensorreturn',0,2,'Automática o\n/reanudar','active','Retoma el ciclo suspendido o vuelve a Idle sin ciclo. /reanudar retoma el ciclo identificado; /reset_sensor deja Idle y después /iniciar comienza uno nuevo.',['Ninguna recuperación inicia un ciclo nuevo por sí sola.'],{jump:'sensor-operador',source:'SensorRestart.h'}),
                node('hotreset',1,2,'Sensor fresco <83 °C\nRESET local confirmado','normal','Solo un operador en el equipo puede reconocer Overheat. Debe existir lectura fresca por debajo de 83 °C.',['Después queda Idle con salida OFF, nunca reanuda por reconocer.']),
                node('diagnosememory',2,2,'Diagnosticar y corregir\nel almacenamiento','blocked','No hay acción Acknowledge para StorageFault. /iniciar, /reanudar, /reset_sensor o un RESET de menú no lo liberan.',['No existe borrado de NVS automático para facilitar el arranque.','Una falla guardada de memoria sigue bloqueada tras un reinicio común.'],{source:'Oven.h · Horno.ino'}),
                node('idle',1,3,'Idle\nrequiere nuevo INICIO','normal','Tras reconocer sobretemperatura o sensor, queda parado. Un nuevo inicio vuelve al principio del ciclo.',[],{jump:'ciclo'}),
                node('system',2,3,'SystemFault\nERROR SISTEMA','blocked','Watchdog no disponible, fallo de entradas o reinicio anormal con un ciclo activo/suspendido generan bloqueo de sistema.',['Watchdog, panic y causas desconocidas no se tratan como un corte recuperable.','Un reinicio software normal no causa este bloqueo por sí mismo.'],{source:'Horno.ino · CycleStorage.h'}),
                node('diagnosesystem',2,4,'Diagnosticar y corregir\nla causa de sistema','blocked','En RESET > Sí se comprueban watchdog, encoder, memoria, sensor y reserva OTA.',['Cuando quedó guardado, reiniciar no lo convierte en Idle.','El reconocimiento guarda PARADO y conserva los ajustes. Las salidas siguen apagadas.'],{source:'Oven.h · Horno.ino'}),
                node('network',0,4,'WiFi / RTC / Telegram\nno son fases de falla','config','Sin WiFi, RTC inválido o Telegram no disponible, la regulación local continúa si las protecciones térmicas y del sistema están sanas.',['Fin muestra --:-- sin RTC válido; Telegram exige hora válida de RTC/NTP y TLS.','Un fallo de preferencia de presentación no cambia por sí solo el Record térmico.'],{jump:'red',source:'OvenNetwork.cpp · TimeDisplay.h · Horno.ino'})
            ],
            edges:[edge('guard','sensor','Sensor',{out:'l',into:'t',via:[[165,80]],at:[310,68]}),edge('guard','hot','≥85 °C'),edge('guard','memory','NVS',{out:'r',into:'t',via:[[1005,80]],at:[880,68]}),edge('sensor','sensorreturn'),edge('hot','hotreset','Lectura recuperada'),edge('hotreset','idle','Reconocer'),edge('memory','diagnosememory'),edge('guard','system','Sistema',{out:'r',into:'r',via:[[1153,80],[1153,548]],at:[1153,314]}),edge('system','diagnosesystem')]
        }
    ];

    graphs.splice(3,0,{
        id:'cooldown',tab:'Ventilador / cooldown',title:'Resistencia y ventilador por separado',
        summary:'GPIO 4 controla el SSR de la resistencia; GPIO 23 conserva el relé del ventilador. Desde 1.9.0 hay PI/PID calibrado por ventanas de 2 s y autotune local; sin calibración conserva histéresis.',
        nodes:[
            node('active',1,0,'Preheat / Running\nventilador ON','active','Ventilación continua durante todo el ciclo, descansos de resistencia y pasos de bajada incluidos.',['GPIO 4: SSR; GPIO 23: relé de ventilador.','El permiso de calor requiere ventilador ordenado ON; no mide giro.'],{source:'Outputs.h · Horno.ino'}),
            node('done',1,1,'Done · ENFRIANDO\nresistencia OFF','wait','Solo fin manual/último paso, incluido acortar horas a lo transcurrido. No suma tiempo al programa ni cambia su contador.',['Cooldown auxiliar en RAM: no agrega Phase ni cambia run-v2.','Done restaurado abre nueva ventana acotada desde el arranque.'],{source:'Oven.h · Ventilation.h'}),
            node('check',1,2,'¿≤35 °C por 30 s\no 20 min desde fin?','normal','Lecturas frescas continuas a 35 °C o menos permiten terminar antes. Invalidez, >35 °C o hueco reinician estabilidad, no el máximo. El aviso de cierre informa motivo, duración y lectura fresca si existe.',['20 minutos es límite de ventilación, no confirmación de horno frío.','Con sensor inválido la resistencia permanece apagada.'],{decision:true,source:'Ventilation.h'}),
            node('off',1,3,'Ventilador OFF\nDone permanece','normal','Mantiene el ciclo terminado. Un nuevo INICIO explícito puede empezar otro ciclo.',[],{source:'Outputs.h · Horno.ino'}),
            node('fault',2,2,'Falla durante\nenfriamiento','wait','SensorFault conserva ventilación acotada, sin fase para reanudar. Overheat, StorageFault y SystemFault apagan ambas salidas.',['Un sensor fallado durante ciclo activo conserva la política anterior: ambas OFF y recuperación protegida.'],{jump:'fallas',source:'Oven.h · Outputs.h'}),
            node('stop',0,2,'PARAR / detener\ncancela cooldown','normal','Orden explícita: apaga ambas salidas. Una parada anticipada no abre cooldown.',['/iniciar durante cooldown puede comenzar un ciclo nuevo protegido sin soltar la reserva Control.'],{source:'Oven.h · Horno.ino'}),
            node('ota',2,3,'OTA espera\nambas salidas OFF','config','Control conserva su reserva durante el ciclo y cooldown. La red nunca maneja GPIO.',[],{source:'OtaGate.h · Horno.ino'})
        ],
        edges:[edge('active','done','Último tiempo cumplido'),edge('done','check'),edge('check','off','Sí'),edge('check','stop','Orden explícita',{out:'l',into:'r'}),edge('check','fault','Protección',{out:'r',into:'l'}),edge('off','ota','Libera reserva',{out:'r',into:'l'})]
    });

    graphs.splice(4,0,{
        id:'control-ssr',tab:'PI/PID y autotune',title:'Calibrar, guardar y regular con SSR',
        summary:'Sin calibración confirmada se conserva HISTERESIS. PI/PID usan ventanas de 2 s; autotune y guardado son solo locales y no cuentan horas ni inician un ciclo.',
        nodes:[
            node('mode',1,0,'Modo confirmado\nNVS verificada','normal','Lee control-head y su banco activo. Sin marcador usa HISTERESIS. Un registro activo corrupto bloquea StorageFault, sin fallback.',['Dos bancos de 40 bytes; marcador de 24 bytes.','RunStorage y los ocho Phase permanecen intactos.'],{source:'ControlStorage.h'}),
            node('hyst',0,1,'HISTERESIS\n±2 °C · OFF 10 s','active','Conserva demanda en banda y el bloqueo OFF→ON de 10 s anterior.',['Es el modo sin calibración. No instala ganancias artificiales.'],{source:'Oven.h'}),
            node('pid',2,1,'PI / PID calibrado\nventana SSR 2 s','active','Calcula 0–100 % por conversión fresca, anti-windup y derivada filtrada sobre medición. Ventilador continuo.',['Inhibe 10 s al iniciar, cambiar objetivo/paso o reanudar; no entre ventanas.','85 °C, sensor, NVS/watchdog y OTA siempre dominan.'],{source:'SsrControl.h · Outputs.h'}),
            node('request',1,2,'CFG > PID-Autotune\nconfirmar AUTOTUNE','config','Solo local, parado, sin falla/cooldown, lectura estable y reserva Control. Objetivo 30–75 °C y al menos 2 °C por encima de la lectura.',['No inicial; requiere Sí.','Los borradores de modo/objetivo no se aplican por timeout.'],{source:'Display.cpp · ControlActions.h'}),
            node('experiment',1,3,'Ensayo 0 / 100 %\nventilador ON','active','No altera fase/copia/contador/identidad del ciclo preparado. Descarta primer período y exige cuatro oscilaciones estables de amplitud y período.',['Banda ±0,5 °C; amplitud media mínima 0,7 °C.','El permiso es auxiliar RAM: reboot nunca retoma autotune.'],{source:'Autotune.h · Oven.h'}),
            node('abort',2,3,'Abortar / cancelar\nresistencia OFF','wait','Aborta por sensor/hueco, objetivo+8 °C o 83 °C, 3 min sin respuesta de 1 °C, 15 min sin cambiar rama o 45 min totales.',['PARAR o /detener cancelan; cerrar el menú no.','85 °C enclava Overheat. Memoria/sistema conservan sus bloqueos.','Autotune no produce ganancias válidas si no observa respuesta estable.'],{source:'Autotune.h · Oven.h'}),
            node('result',1,4,'LISTO: GUARDAR\nresultado en RAM','normal','Ku/Pu aproximados; PI o PID Tyreus-Luyben. No se aplican hasta Guardar. Terminar el ensayo abre cooldown acotado.',['El resultado sintético no es calibración del horno real.','Un resultado no guardado se pierde al reiniciar.'],{source:'Autotune.h · Display.cpp'}),
            node('save',1,5,'GUARDAR CONTROL\nreserva OTA','config','Escribe/relee banco inactivo; después marcador y lectura completa. Solo entonces activa el modo/parámetros en RAM.',['Guardar no inicia. Un fallo de escritura mantiene calor OFF.','Un staging incompleto no sustituye el banco confirmado.','Requiere estar sin ciclo, falla ni autotune activo.'],{source:'ControlStorage.h · ControlActions.h'}),
            node('next',1,6,'Próximo INICIO\nciclo protegido','active','Un INICIO explícito usa el último ajuste confirmado. La copia del programa sigue congelada y cada paso espera objetivo.',['La calibración es global: validar con carga/temperaturas representativas.'],{jump:'ciclo'}),
            node('remote',0,3,'Telegram\nconsultar / detener','config','No autoriza nuevas acciones de calibración. Durante el ensayo siguen disponibles las consultas, /detener y /pantalla. /pantalla resincroniza solo el LCD.',[],{source:'OvenNetwork.h · OvenNetwork.cpp'})
        ],
        edges:[edge('mode','hyst','Histeresis',{out:'l',into:'t'}),edge('mode','pid','PI/PID',{out:'r',into:'t'}),edge('request','experiment','Sí y protecciones'),edge('experiment','abort','Límite / falla / Stop',{out:'r',into:'l'}),edge('experiment','result','4 períodos válidos'),edge('result','save','GUARDAR local'),edge('save','next','Nuevo inicio explícito')]
    });

    // Ajustes de recorrido: las opciones independientes no son pasos obligatorios.
    const cycle = graphs.find(g => g.id === 'ciclo');
    cycle.nodes.find(n => n.id === 'edit').row = 5;
    cycle.edges.find(e => e.a === 'edit').via = [[420,860],[420,704]];
    cycle.edges.find(e => e.a === 'edit').at = [420,782];
    const cfg = graphs.find(g => g.id === 'configuracion');
    cfg.edges = cfg.edges.filter(e => !['clockedit','views'].includes(e.a));
    cfg.edges.push(
        edge('cfg','help','AYUDA',{out:'l',into:'t',via:[[405,80],[405,470],[165,470]],at:[405,392]}),
        edge('clockedit','back','Guardar / descartar',{out:'r',into:'l',via:[[330,392],[330,704]],at:[330,628]}),
        edge('views','back','Elegir vista',{out:'b',into:'r',via:[[1005,470],[835,470],[835,704]],at:[900,470]}),
        edge('back','read','30 s sin actividad',{out:'r',into:'b',via:[[800,704],[800,626],[1005,626]],at:[900,626]})
    );
    const readBack = cfg.edges.find(e => e.a === 'read');
    Object.assign(readBack,{out:'r',into:'r',via:[[1153,548],[1153,704]],at:[1050,704]});
    const programs = graphs.find(g => g.id === 'programas');
    programs.edges = programs.edges.filter(e => e.a !== 'save');
    programs.edges.find(e => e.a === 'library').label = 'Subprogramas';
    programs.edges.push(edge('library','sequence','Programas',{out:'r',into:'r',via:[[1153,236],[1153,548]],at:[1153,470]}));
    const network = graphs.find(g => g.id === 'red');
    network.nodes.push(node('denied',2,5,'OTA rechazada\nel ciclo continúa','normal','Una actualización rechazada no detiene el ciclo, no fuerza salida y no altera el registro.',['AP cerrado, sin ciclo/autotune/cooldown y ambas salidas OFF al comenzar.'],{source:'OvenNetwork.cpp · OtaGate.h'}));
    network.edges.find(e => e.a === 'otagate').label = 'Sí';
    network.edges.push(edge('otagate','denied','No',{out:'r',into:'r',via:[[1153,392],[1153,860]],at:[1153,704]}));

    const states = [
        ['Idle · PARADO','No cuenta. OFF salvo autotune local confirmado o cooldown. Una parada voluntaria conserva fase, tiempo y paso.','INICIO nuevo, manual o programa preparado; /resumir si hay una parada guardada.','Guardar recetas o seleccionar Pxx no inicia. Cambiar ajustes o selección descarta la parada guardada.'],
        ['Preheat · ESPERA','Cuenta detenida; ventilador ON. En bajada SSR OFF.','Primer cruce del objetivo → Running; PARAR cancela.','Una espera térmica no forma parte de las horas de mantenimiento.'],
        ['Running · EN MARCHA','Cuenta con histéresis o PI/PID calibrado; ventilador ON.','Siguiente paso, Done, PARAR o protección.','Oscilar o enfriar no pausa ni reinicia el contador.'],
        ['Done · FINALIZADO','SSR OFF salvo autotune local; ventilador ON durante cooldown.','≤35 °C durante 30 s o máximo 20 min; luego ventilador OFF.','Nuevo INICIO explícito comienza otro ciclo; PARAR cancela cooldown.'],
        ['SensorFault · SENSOR','SSR OFF. Ventilador OFF, salvo cooldown previo acotado. El LCD muestra ERROR SENSOR o REVISANDO con ESPERE.','Automática con 3 lecturas frescas <83 °C durante 2 s: con ciclo suspendido lo retoma; sin ciclo vuelve solo a PARADO sin iniciar. /reset_sensor deja Idle; con parada voluntaria, /resumir.','Reinicio normal conserva la recuperación; watchdog, excepción o causa desconocida bloquean. No inicia un ciclo nuevo por sí sola.'],
        ['Overheat · ≥85 °C','OFF. Enclavada.','Solo RESET local, lectura fresca <83 °C → Idle.','No auto-reanuda; Telegram no reconoce esta fase.'],
        ['StorageFault · MEMORIA','OFF. Bloqueo de usuario.','Diagnosticar/corregir memoria o datos; procedimiento explícito fuera de la interfaz.','Sin RESET de menú, /reanudar o /reset_sensor. Un reinicio no reconoce una fase guardada.'],
        ['SystemFault · SISTEMA','Ambas salidas OFF.','RESET local con verificaciones y guardado lleva a PARADO.','Telegram informa el diagnóstico. El siguiente ciclo requiere INICIO explícito.']
    ];
    const NS = 'http://www.w3.org/2000/svg';
    const WIDTH = 1220, NODE_WIDTH = 260, NODE_HEIGHT = 104;
    const $ = id => document.getElementById(id);
    const viewport = $('viewport');
    let current, selected, svg, zoom = 1;
    const element = (tag, attrs = {}, text) => {
        const result = document.createElementNS(NS, tag);
        for (const [key,value] of Object.entries(attrs)) result.setAttribute(key,String(value));
        if (text !== undefined) result.textContent = text;
        return result;
    };
    const wrap = (value, length = 22) => value.split('\n').flatMap(line => {
        const lines = []; let row = '';
        for (const word of line.split(' ')) {
            if (row && row.length + word.length + 1 > length) { lines.push(row); row = word; }
            else row += (row ? ' ' : '') + word;
        }
        if (row) lines.push(row);
        return lines;
    });
    const coordinates = n => ({x:[35,455,875][n.col], y:28+n.row*156-(n.decision?12:0), w:NODE_WIDTH, h:NODE_HEIGHT+(n.decision?24:0)});
    const port = (n, side) => {
        const {x,y,w,h} = coordinates(n);
        return side === 'l' ? [x-3,y+h/2] : side === 'r' ? [x+w+3,y+h/2] : side === 't' ? [x+w/2,y-3] : [x+w/2,y+h+3];
    };
    const midPoint = points => {
        const lengths = points.slice(1).map((p,i) => Math.hypot(p[0]-points[i][0],p[1]-points[i][1]));
        let remaining = lengths.reduce((sum,n) => sum+n,0)/2;
        for (let i=0;i<lengths.length;i++) {
            if (remaining <= lengths[i] && lengths[i]) {
                const t = remaining/lengths[i];
                return [points[i][0]+(points[i+1][0]-points[i][0])*t, points[i][1]+(points[i+1][1]-points[i][1])*t];
            }
            remaining -= lengths[i];
        }
        return points[0];
    };
    const kind = n => n.decision ? 'DECISIÓN' : ({normal:'PROCESO / ESTADO', active:'CICLO / RECUPERACIÓN',config:'CONFIGURACIÓN / CONSULTA',wait:'ESPERA / INTERVENCIÓN',blocked:'SIN RESET DE USUARIO'}[n.type]);
    function renderGraph(graph) {
        const height = 28 + Math.max(...graph.nodes.map(n=>n.row))*156 + NODE_HEIGHT + 30;
        const root = element('svg',{xmlns:NS,viewBox:`0 0 ${WIDTH} ${height}`,role:'group','aria-label':`${graph.title}. Seleccioná los nodos para leer sus condiciones.`,id:'flow-diagram'});
        root.append(element('title',{},graph.title),element('desc',{},graph.summary));
        const defs = element('defs');
        const marker = element('marker',{id:'arrowhead',viewBox:'0 0 10 10',refX:9,refY:5,markerWidth:7,markerHeight:7,orient:'auto-start-reverse'});
        marker.append(element('path',{d:'M 0 0 L 10 5 L 0 10 z',class:'arrow'})); defs.append(marker); root.append(defs);
        const paths = element('g',{'aria-hidden':true}), labels = element('g',{'aria-hidden':true});
        for (const e of graph.edges) {
            const a = graph.nodes.find(n=>n.id===e.a), b = graph.nodes.find(n=>n.id===e.b);
            if (!a || !b) throw new Error(`Conexión inválida: ${graph.id} ${e.a} → ${e.b}`);
            const sameRow = a.row===b.row;
            const out = e.out || (sameRow ? (a.col<b.col?'r':'l') : a.row<b.row?'b':'t');
            const into = e.into || (sameRow ? (a.col<b.col?'l':'r') : a.row<b.row?'t':'b');
            const start = port(a,out), end = port(b,into);
            let between = e.via;
            if (!between) {
                if (start[0]===end[0] || start[1]===end[1]) between=[];
                else if (out==='b' || out==='t') between=[[start[0],(start[1]+end[1])/2],[end[0],(start[1]+end[1])/2]];
                else between=[[(start[0]+end[0])/2,start[1]],[(start[0]+end[0])/2,end[1]]];
            }
            const points=[start,...between,end];
            const path=element('path',{d:points.map((p,i)=>`${i?'L':'M'} ${p[0]} ${p[1]}`).join(' '),class:'edge','marker-end':'url(#arrowhead)'});
            if (e.both) path.setAttribute('marker-start','url(#arrowhead)');
            paths.append(element('path',{d:path.getAttribute('d'),class:'edge-underlay'}),path);
            if (e.label) {
                const [x,y]=e.at||midPoint(points), lines=wrap(e.label,21), box=element('g',{class:'edge-label'});
                const width=Math.max(...lines.map(s=>s.length))*6.8+14, h=lines.length*17+6;
                box.append(element('rect',{x:x-width/2,y:y-h/2,width,height:h,rx:4}));
                lines.forEach((line,i)=>box.append(element('text',{x,y:y-h/2+16+i*17},line)));
                labels.append(box);
            }
        }
        root.append(paths,labels);
        for (const n of graph.nodes) {
            const {x,y,w,h}=coordinates(n), cx=x+w/2, cy=y+h/2;
            const g=element('g',{class:`node ${n.type}${n.decision?" decision":""}`,id:`node-${n.id}`,'data-id':n.id,tabindex:0,role:'button','aria-label':`${n.title.replace(/\n/g,' ')}. ${kind(n)}. Ver detalles.`, 'aria-pressed':false});
            g.append(element('title',{},n.body));
            g.append(n.decision ? element('polygon',{points:`${cx},${y} ${x+w},${cy} ${cx},${y+h} ${x},${cy}`,class:'shape'}) : element('rect',{x,y,width:w,height:h,rx:n.type==='active'?22:12,class:'shape'}));
            const lines=wrap(n.title,n.decision?18:25);
            lines.forEach((line,i)=>g.append(element('text',{x:cx,y:n.decision?cy-(lines.length-1)*9+5+i*18:cy-(lines.length-1)*11-3+i*22,class:'title'},line)));
            if (!n.decision) g.append(element('text',{x:cx,y:y+h-14,class:'kind'},kind(n)));
            if (n.jump) g.append(element('text',{x:x+w-26,y:y+24,class:'jump'},'↗'));
            g.addEventListener('click',()=>selectNode(n.id,true));
            g.addEventListener('keydown',event=>{if(event.key==='Enter'||event.key===' '){event.preventDefault();selectNode(n.id,true);}});
            root.append(g);
        }
        return root;
    }
    function selectNode(id, updateHash = false) {
        const n=current.nodes.find(item=>item.id===id)||current.nodes[0]; selected=n.id;
        for(const g of svg.querySelectorAll('.node')) {
            const match=g.dataset.id===n.id; g.classList.toggle('selected',match);g.setAttribute('aria-pressed',String(match));
        }
        $('detail-kind').textContent=kind(n);
        $('detail-title').textContent=n.title.replace(/\n/g,' ');
        $('detail-body').textContent=n.body;
        $('detail-facts').replaceChildren(...n.facts.map(text=>{const li=document.createElement('li');li.textContent=text;return li;}));
        $('detail-links').replaceChildren();
        if(n.jump) {
            const target=graphs.find(g=>g.id===n.jump), button=document.createElement('button');
            button.textContent=`Abrir: ${target.tab} ↗`;button.addEventListener('click',()=>openGraph(target.id));$('detail-links').append(button);
        }
        const reading=current.id==='configuracion'&&n.id==='read';
        const canTry=reading||['ciclo','configuracion','programas'].includes(current.id)||
            (current.id==='general'&&['idle','cfg','prg','preheat','running','done'].includes(n.id));
        if(canTry){const link=document.createElement('a');link.className='detail-demo';
            link.href=reading?(document.body.dataset.reading||'lectura.html'):(document.body.dataset.simulator||'./');
            link.textContent=reading?'Probar la temperatura grande ↗':'Abrir el simulador LCD ↗';$('detail-links').append(link);}
        $('detail-source').textContent=`Fuentes: ${n.source}. Versión 2.0.17.`;
        if(updateHash) history.replaceState(null,'',`#${current.id}/${n.id}`);
    }
    function applyZoom(value, reset = false) {
        const old=zoom;zoom=Math.max(.25,Math.min(2,value));
        svg.style.width=`${WIDTH*zoom}px`;svg.style.height=`${Number(svg.viewBox.baseVal.height)*zoom}px`;
        $('zoom-value').textContent=`${Math.round(zoom*100)}%`;
        if(reset){viewport.scrollLeft=Math.max(0,(WIDTH*zoom-viewport.clientWidth)/2);viewport.scrollTop=0;}
        else{viewport.scrollLeft=(viewport.scrollLeft+viewport.clientWidth/2)*zoom/old-viewport.clientWidth/2;viewport.scrollTop=(viewport.scrollTop+viewport.clientHeight/2)*zoom/old-viewport.clientHeight/2;}
    }
    function openGraph(id, nodeId) {
        current=graphs.find(g=>g.id===id)||graphs[0];
        for(const button of $('topics').children){const match=button.dataset.id===current.id;button.setAttribute('aria-selected',String(match));button.tabIndex=match?0:-1;}
        $('diagram-panel').setAttribute('aria-labelledby',`topic-${current.id}`);
        $('topic-number').textContent=`${String(graphs.indexOf(current)+1).padStart(2,'0')} / ${String(graphs.length).padStart(2,'0')}`;
        $('diagram-title').textContent=current.title;$('diagram-summary').textContent=current.summary;
        svg=renderGraph(current);$('drawing').replaceChildren(svg);selectNode(nodeId);
        applyZoom(Math.max(.75,Math.min(1,(viewport.clientWidth-15)/WIDTH)),true);
        if(nodeId){const box=coordinates(current.nodes.find(n=>n.id===selected));viewport.scrollLeft=(box.x+box.w/2)*zoom-viewport.clientWidth/2;viewport.scrollTop=(box.y+box.h/2)*zoom-viewport.clientHeight/2;}
        $('state-table').hidden=current.id!=='fallas';
        const descriptions=current.nodes.map(n=>{
            const li=document.createElement('li'), link=document.createElement('a');link.href=`#${current.id}/${n.id}`;link.textContent=n.title.replace(/\n/g,' ');
            link.addEventListener('click',event=>{event.preventDefault();selectNode(n.id,true);$('node-details').scrollIntoView({block:'nearest'});});
            li.append(link,document.createTextNode(` — ${n.body}`));
            const paths=current.edges.filter(e=>e.a===n.id);
            if(paths.length){const p=document.createElement('p');p.textContent='Sigue: '+paths.map(e=>`${e.label?e.label+' → ':''}${current.nodes.find(x=>x.id===e.b).title.replace(/\n/g,' ')}`).join(' · ');li.append(p);}
            return li;
        });
        $('text-flow').replaceChildren(...descriptions);
        history.replaceState(null,'',`#${current.id}/${selected}`);
    }
    for (const graph of graphs) {
        const button=document.createElement('button');button.id=`topic-${graph.id}`;button.dataset.id=graph.id;button.textContent=graph.tab;button.type='button';button.setAttribute('role','tab');button.setAttribute('aria-controls','diagram-panel');
        button.addEventListener('click',()=>openGraph(graph.id));
        button.addEventListener('keydown',event=>{
            const index=graphs.indexOf(graph), next=event.key==='ArrowRight'?(index+1)%graphs.length:event.key==='ArrowLeft'?(index+graphs.length-1)%graphs.length:event.key==='Home'?0:event.key==='End'?graphs.length-1:-1;
            if(next>=0){event.preventDefault();openGraph(graphs[next].id);$(`topic-${graphs[next].id}`).focus();}
        });
        $('topics').append(button);
    }
    for (const state of states) {
        const row=document.createElement('tr');for(const text of state){const cell=document.createElement('td');cell.textContent=text;row.append(cell);}$('states-body').append(row);
    }
    $('zoom-in').addEventListener('click',()=>applyZoom(zoom+.15));
    $('zoom-out').addEventListener('click',()=>applyZoom(zoom-.15));
    $('fit').addEventListener('click',()=>applyZoom(Math.min((viewport.clientWidth-15)/WIDTH,(viewport.clientHeight-15)/svg.viewBox.baseVal.height),true));
    $('download').addEventListener('click',()=>{
        const copy=svg.cloneNode(true);copy.removeAttribute('id');copy.style.width=`${WIDTH}px`;copy.style.height=`${svg.viewBox.baseVal.height}px`;
        const css=element('style');
        css.textContent=Array.from(document.styleSheets).flatMap(sheet=>Array.from(sheet.cssRules)).map(rule=>rule.cssText).join('\n');copy.insertBefore(css,copy.firstChild);
        const url=URL.createObjectURL(new Blob([new XMLSerializer().serializeToString(copy)],{type:'image/svg+xml;charset=utf-8'})), link=document.createElement('a');
        link.href=url;link.download=`horno-2.0.17-${current.id}.svg`;link.click();setTimeout(()=>URL.revokeObjectURL(url),1000);
    });
    let drag;
    viewport.addEventListener('pointerdown',event=>{
        if(event.pointerType!=='mouse'||event.button!==0||event.target.closest('.node'))return;
        drag={x:event.clientX,y:event.clientY,left:viewport.scrollLeft,top:viewport.scrollTop};viewport.classList.add('dragging');viewport.setPointerCapture(event.pointerId);event.preventDefault();
    });
    viewport.addEventListener('pointermove',event=>{if(drag){viewport.scrollLeft=drag.left-event.clientX+drag.x;viewport.scrollTop=drag.top-event.clientY+drag.y;}});
    const endDrag=()=>{drag=null;viewport.classList.remove('dragging');};viewport.addEventListener('pointerup',endDrag);viewport.addEventListener('pointercancel',endDrag);
    const route=()=>{const [id,nodeId]=location.hash.slice(1).split('/');openGraph(id,nodeId);};
    window.addEventListener('hashchange',route);route();
})();
