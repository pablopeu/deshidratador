#include "../TelegramReport.h"
#include <cassert>
#include <cstdio>
#include <cstring>

static ReportText build(const Snapshot& s, bool includeCycleFaults = true)
{
    ReportText text;
    plainReport(text, s, includeCycleFaults);
    assert(text.used == strlen(text.text) && text.used < sizeof(text.text));
    return text;
}

int main()
{
    // Ciclo manual en marcha: palabras simples y nada tecnico.
    Snapshot s{};
    s.temp = 55;
    s.hours = 14;
    s.actual = 54.9f;
    s.elapsedMs = (11u * 60u + 57u) * 60000u;
    s.phase = Phase::Running;
    s.sensorOK = s.relay = s.fan = s.rtcOK = true;
    ReportText r = build(s);
    assert(strstr(r.text, "Estado: EN MARCHA\nTemperatura: 54.9 C / objetivo 55 C"));
    assert(strstr(r.text, "\nDuracion: 14 h\nTranscurrido: 11:57 h\nRestante: 02:03 h"));
    assert(strstr(r.text, "\nResistencia: Encendida\nVentilador: Encendido\nReloj: OK"));
    assert(!strstr(r.text, "Fallas del ciclo"));
    assert(!strstr(r.text, "SSR") && !strstr(r.text, "RTC") && !strstr(r.text, "Control:") &&
           !strstr(r.text, "Diagnostico") && !strstr(r.text, "ON\n") && !strstr(r.text, "OFF"));
    // Fallas del ciclo: solo el total si son todas de sensor; detalle por tipo si no.
    for (unsigned i = 0; i < 3; ++i)
        s.cycleFaults.addSensor(SensorIssue::NoPresence);
    assert(strstr(build(s).text, "\nFallas del ciclo: 3, todas de sensor."));
    ++s.cycleFaults.overheat;
    assert(strstr(build(s).text, "\nFallas del ciclo: 4 (sensor 3, sobretemperatura 1)."));
    assert(!strstr(build(s, false).text, "Fallas del ciclo"));
    s.cycleFaults = {};
    puts("PASS plain report for a manual cycle uses simple words and only the fault total");

    // Programa esperando subir la temperatura: dice cuanto lleva y cuando empieza a contar.
    Snapshot p{};
    p.temp = 65;
    p.hours = 1;
    p.actual = 61.3f;
    p.phase = Phase::Preheat;
    p.sensorOK = p.relay = p.fan = p.rtcOK = true;
    p.program.selected = 0;
    p.program.count = 3;
    p.program.wait = 1;
    p.program.steps[0] = {0, 65, 1};
    p.program.steps[1] = {1, 50, 10};
    p.program.steps[2] = {2, 65, 2};
    strcpy(p.programName, "MANZANA");
    p.preheatMs = 62u * 60000u + 3000u;
    r = build(p);
    assert(strstr(r.text, "Estado: ESPERANDO TEMPERATURA\nTemperatura: 61.3 C / objetivo 65 C"));
    assert(strstr(r.text, "objetivo 65 C\nPrograma: P01 MANZANA, paso 1 de 3 (A: 65 C, 1 h)\n"
                          "Lleva calentando: 01:02 h. "
                          "El tiempo del paso empieza a contar al llegar a 65 C."));
    assert(!strstr(r.text, "Transcurrido") && !strstr(r.text, "Duracion"));
    // Paso en bajada: espera enfriando hasta el objetivo.
    p.program.index = 1;
    p.program.wait = 2;
    p.temp = 50;
    p.hours = 10;
    p.actual = 58.0f;
    p.preheatMs = 20u * 60000u;
    r = build(p);
    assert(strstr(r.text, "Lleva enfriando: 00:20 h. "
                          "El tiempo del paso empieza a contar al bajar a 50 C."));
    assert(strstr(r.text, "paso 2 de 3 (B: 50 C, 10 h)"));
    // Menos de una hora de espera y programa sin nombre.
    p.programName[0] = 0;
    p.preheatMs = 45u * 60000u + 59000u;
    assert(strstr(build(p).text, "Lleva enfriando: 00:45 h."));
    assert(strstr(build(p).text, "\nPrograma: P01, paso 2 de 3"));
    puts("PASS program wait reports how long it has been heating or cooling in hh:mm");

    // Calentamiento manual: tambien informa la espera.
    Snapshot m{};
    m.temp = 60;
    m.hours = 8;
    m.actual = 40.0f;
    m.phase = Phase::Preheat;
    m.sensorOK = m.fan = m.rtcOK = true;
    m.preheatMs = 12u * 60000u;
    r = build(m);
    assert(strstr(r.text, "Estado: CALENTANDO"));
    assert(strstr(r.text, "\nLleva calentando: 00:12 h. "
                          "El tiempo del ciclo empieza a contar al llegar a 60 C."));
    assert(!strstr(r.text, "Programa"));
    puts("PASS manual preheat reports the wait without program lines");

    // Programa en marcha: tiempo del paso y mantenimiento pendiente.
    p.program.index = 1;
    p.program.wait = 0;
    p.phase = Phase::Running;
    p.actual = 50.2f;
    p.elapsedMs = (3u * 60u + 32u) * 60000u + 59000u;
    r = build(p);
    assert(strstr(r.text, "Estado: EN MARCHA"));
    assert(strstr(r.text, "\nPaso: 03:32 h de 10 h (quedan 06:28 h)"));
    assert(strstr(r.text, "\nQuedan del programa: 08:28 h de mantenimiento, mas las esperas de "
                          "temperatura."));
    assert(!strstr(r.text, "Duracion:") && !strstr(r.text, "Transcurrido:"));
    puts("PASS running program reports step time and remaining maintenance");

    // Parado con ciclo guardado, finalizado y enfriando.
    s.phase = Phase::Idle;
    s.relay = s.fan = false;
    s.elapsedMs = (60u + 43u) * 60000u;
    s.stoppedCycle = true;
    r = build(s);
    assert(strstr(r.text, "Estado: PARADO"));
    assert(strstr(r.text, "\nCiclo detenido a las 01:43 h de 14 h. /resumir sigue desde ahi."));
    s.stoppedCycle = false;
    s.phase = Phase::Done;
    s.cooling = s.fan = true;
    s.elapsedMs = 14u * 3600000u;
    r = build(s);
    assert(strstr(r.text, "Estado: ENFRIANDO"));
    assert(strstr(r.text,
                  "\nEnfriando: el ventilador sigue hasta bajar de 35 C (maximo 20 min). "));
    s.cooling = s.fan = false;
    assert(strstr(build(s).text, "Estado: FINALIZADO"));
    puts("PASS stopped, finished and cooling states use plain names");

    // Sin lectura ni reloj, autotune y fallas con su indicacion simple.
    s.phase = Phase::Idle;
    s.sensorOK = false;
    s.rtcOK = false;
    r = build(s);
    assert(strstr(r.text, "Temperatura: sin lectura / objetivo 55 C"));
    assert(strstr(r.text, "Reloj: SIN HORA"));
    s.tune = TuneState::Running;
    s.tuneTarget = 60;
    s.tuneElapsed = 5u * 60000u + 2000u;
    r = build(s);
    assert(strstr(r.text, "Estado: AUTOTUNE EN MARCHA"));
    assert(strstr(r.text, "objetivo 60 C"));
    assert(strstr(r.text, "\nAutotune: en marcha a 60 C, lleva 5:02 de 45 min."));
    s.tune = TuneState::Ready;
    assert(strstr(build(s).text, "\nAutotune: LISTO. Revisar y Guardar en CFG > PID-Autotune; "
                                 "no inicia el ciclo."));
    s.tune = TuneState::Cancelled;
    assert(strstr(build(s).text, "\nAutotune: CANCELADO. Consultar CFG > PID-Autotune."));
    s.tune = TuneState::None;
    s.phase = Phase::SensorFault;
    r = build(s);
    assert(strstr(r.text, "Estado: ERROR SENSOR"));
    assert(strstr(r.text, "\nFalla de sensor: resistencia apagada; se recupera solo al confirmar 3 "
                          "lecturas estables."));
    s.sensorObserving = true;
    assert(strstr(build(s).text, "El ciclo se retoma solo cuando el sensor se estabiliza; "
                                 "/detener cancela esa reanudacion."));
    s.sensorObserving = false;
    s.sensorRecovered = true;
    assert(strstr(build(s).text,
                  "\nSensor recuperado. Vuelve a PARADO automaticamente, sin iniciar; "
                  "/reset_sensor lo reconoce ya."));
    s.sensorRecovered = false;
    s.phase = Phase::Overheat;
    assert(strstr(build(s).text, "se reconoce solo con RESET en el LCD."));
    s.phase = Phase::StorageFault;
    assert(strstr(build(s).text,
                  "\nError de memoria: no se puede iniciar hasta resolver el problema "
                  "de guardado."));
    s.phase = Phase::SystemFault;
    assert(strstr(build(s).text,
                  "\nError de sistema: en el LCD elegi RESET y confirma Si."));
    puts("PASS missing reading, missing clock, autotune and every fault keep a plain explanation");

    // El texto acota su tamano sin desbordar ni perder el cierre.
    ReportText tiny;
    for (unsigned i = 0; i < 200; ++i)
        tiny.append("%s", "0123456789012345678901234567890123456789012345678901234567890123456789");
    assert(tiny.used == sizeof(tiny.text) - 1);
    assert(strlen(tiny.text) == sizeof(tiny.text) - 1);
    puts("PASS report text truncates safely");
    return 0;
}
