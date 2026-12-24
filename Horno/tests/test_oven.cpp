#include "../Oven.h"
#include <cassert>  // C/C++ standard library (no Arduino library to install)
#include <cstring>
#include <cstdio>  // C/C++ standard library (no Arduino library to install)

// Simular una lectura del sensor y un ciclo del controlador en un instante dado.
void at(Oven& o, uint32_t ms, float t)
{
    o.sample(t, ms);
    o.tick(ms);
}

// Avanzar reloj virtual con muestras cada segundo para evitar vencimiento del sensor.
void run(Oven& o, uint32_t& now, uint32_t ms, float t)
{
    while (ms)
    {
        uint32_t dt = ms > 1000 ? 1000 : ms;
        now += dt;
        at(o, now, t);
        ms -= dt;
    }
}

int main()
{

    // Precalentamiento, histeresis y tiempo minimo de reactivacion.
    {
        Oven o;
        o.begin(0);
        assert(!o.start(0));
        at(o, 0, 24);
        assert(o.start(0));
        assert(o.phase == Phase::Preheat);
        assert(!o.relay);
        at(o, 10000, 40);
        assert(o.relay);
        assert(o.elapsedMs == 0);
        at(o, 11000, 59);
        assert(o.phase == Phase::Preheat);
        at(o, 12000, 60);
        assert(o.phase == Phase::Running && o.elapsedMs == 0);
        at(o, 13000, 62);
        assert(!o.relay && o.elapsedMs == 1000);
        at(o, 14000, 58);
        assert(!o.relay);
        at(o, 23000, 58);
        assert(o.relay);
        at(o, 24000, 60);
        assert(o.relay);
        at(o, 25000, 62);
        assert(!o.relay);
        assert(o.stop(25000) && !o.relay);
        puts("PASS preheat, hysteresis, relay lockout, stop");
    }

    // Finalizacion exactamente al llegar a la duracion programada.
    {
        Oven o;
        o.begin(0);
        at(o, 0, 60);
        assert(o.setHours(1, 0));
        assert(o.start(0));
        uint32_t now = 0;
        run(o, now, 3599000, 60);
        assert(o.phase == Phase::Running);
        run(o, now, 1000, 60);
        assert(o.phase == Phase::Done && !o.relay && o.elapsedMs == 3600000);
        puts("PASS timer completion");
    }

    // Cambio de duracion durante marcha y validacion de limites.
    {
        Oven o;
        o.begin(0);
        at(o, 0, 60);
        o.start(0);
        uint32_t now = 0;
        run(o, now, 5400000, 60);
        assert(o.setHours(1, now));
        assert(o.phase == Phase::Done);
        assert(!o.setTemp(81, now) && !o.setTemp(cfg::MIN_TEMP - 1, now) && !o.setHours(100, now) &&
               !o.setHours(0, now));
        puts("PASS edit and bounds");
    }

    // Recuperacion desde NVS sin sumar el tiempo del corte.
    {
        Oven o;
        o.begin(0);
        at(o, 0, 60);
        o.start(0);
        uint32_t now = 0;
        run(o, now, 120000, 60);
        Record r = o.record(1700000000);
        assert(validRecord(r));
        Oven restored;
        restored.restore(r, 0);
        restored.tick(100);
        assert(!restored.relay && restored.elapsedMs == 120000);
        at(restored, 1000, 40);
        assert(restored.phase == Phase::Running && restored.elapsedMs == 120000);
        at(restored, 2000, 40);
        assert(restored.elapsedMs == 121000);
        r.hash ^= 1;
        assert(!validRecord(r));
        puts("PASS recovery excludes outage and record validation");
    }

    // Falla del sensor, sobretemperatura y reconocimiento manual.
    {
        Oven o;
        o.begin(0);
        at(o, 0, 20);
        o.start(0);
        at(o, 10000, 40);
        assert(o.relay);
        at(o, 11000, -127);
        assert(o.phase == Phase::SensorFault && !o.relay);
        at(o, 12000, 40);
        assert(!o.start(12000));
        assert(o.acknowledge(12000));
        assert(o.start(12000));
        at(o, 13000, 85);
        assert(o.phase == Phase::Overheat && !o.relay);
        assert(!o.acknowledge(13000));
        at(o, 14000, 60);
        assert(o.acknowledge(14000));
        puts("PASS sensor, overheat, manual reset");
    }

    // Corte por ausencia de muestras recientes.
    {
        Oven o;
        o.begin(0);
        at(o, 0, 20);
        o.start(0);
        at(o, 10000, 20);
        o.tick(13001);
        assert(o.phase == Phase::SensorFault && !o.relay);
        puts("PASS stale sample cutoff");
    }

    // Rollover del contador millis() de 32 bits.
    {
        Oven o;
        uint32_t now = 0xfffff000u;
        o.begin(now);
        at(o, now, 60);
        o.start(now);
        run(o, now, 15000, 60);
        assert(o.elapsedMs == 15000);
        puts("PASS millis rollover");
    }

    // Inicio dentro de la banda de histeresis, antes de alcanzar el objetivo.
    {
        Oven o;
        o.begin(0);
        at(o, 0, 79);
        o.setTemp(80, 0);
        o.start(0);
        at(o, 10000, 79);
        assert(o.relay && o.phase == Phase::Preheat);
        at(o, 11000, 80);
        assert(o.phase == Phase::Running);
        puts("PASS start inside hysteresis band");
    }
    // RESET explicito de falla guardada: preservar valores y no reanudar ciclos.
    {
        Oven o;
        o.begin(0);
        o.setTemp(63, 0);
        o.setHours(7, 0);
        at(o, 100, -127);
        Record r = o.record(1234567890);
        assert(acknowledgeStoredThermalFault(r));
        assert(validRecord(r) && r.phase == (uint32_t)Phase::Idle && r.temp == 63 &&
               r.hours == 7 && r.rtcStamp == 1234567890);
        assert(!acknowledgeStoredThermalFault(r));
        at(o, 200, 23);
        assert(o.acknowledge(200));
        assert(o.start(200));
        r = o.record(1234567890);
        assert(!acknowledgeStoredThermalFault(r) && active((Phase)r.phase));
        o.fail(Phase::SystemFault, 300);
        r = o.record(1234567890);
        assert(!acknowledgeStoredThermalFault(r));
        r.hash ^= 1;
        assert(!acknowledgeStoredThermalFault(r));
        puts("PASS stored thermal fault acknowledgement preserves settings and rejects active/system records");
    }
    // Ambiente, calentamiento simulado, retorno y corte por falla.
    {
        Oven o;
        o.begin(0);
        at(o, 0, 24.8f);
        assert(o.setTemp(cfg::MIN_TEMP, 0));
        assert(!o.setTemp(cfg::MIN_TEMP - 1, 0));
        assert(cfg::MIN_TEMP == 20 && validRecord(o.record(0)));
        assert(o.setTemp(80, 0));
        assert(o.setTemp(27, 0));
        assert(o.start(0));
        at(o, 10000, 24.8f);
        assert(o.relay && o.phase == Phase::Preheat);
        at(o, 11000, 27.0f);
        assert(o.phase == Phase::Running && o.relay);
        at(o, 12000, 29.0f);
        assert(!o.relay);
        at(o, 13000, 24.8f);
        assert(!o.relay);
        at(o, 22000, 24.8f);
        assert(o.relay);
        at(o, 23000, -127);
        assert(!o.relay && o.phase == Phase::SensorFault);
        puts("PASS unified 20-80 C temperature range and relay hysteresis");
    }
    // Persistencia del firmware unico: setpoints, fase y contador.
    {
        Oven o;
        o.begin(0);
        const int target = 27;
        assert(o.setTemp(target, 0) && o.setHours(3, 0));
        Record idle = o.record(100);
        assert(validRecord(idle, cfg::MIN_TEMP));
        Oven restored;
        restored.restore(idle, 1000);
        assert(restored.temp == target && restored.hours == 3 && restored.phase == Phase::Idle);
        at(o, 0, target - 5);
        assert(o.start(0));
        Record heating = o.record(101);
        Oven preheat;
        preheat.restore(heating, 0);
        assert(preheat.phase == Phase::Preheat && !preheat.relay && preheat.elapsedMs == 0);
        preheat.tick(100);
        assert(!preheat.relay);
        at(preheat, 1000, target - 5);
        assert(!preheat.relay);
        at(preheat, 10000, target - 5);
        assert(preheat.relay);
        at(o, 10000, target);
        uint32_t now = 10000;
        run(o, now, 30000, target);
        Record checkpoint = o.record(131);
        assert(validRecord(checkpoint, cfg::MIN_TEMP));
        Oven resumed;
        resumed.restore(checkpoint, 0);
        resumed.tick(500);
        assert(resumed.temp == target && resumed.hours == 3 && resumed.elapsedMs == 30000);
        assert(resumed.phase == Phase::Running && !resumed.relay);
        at(resumed, 1000, target - 5);
        assert(resumed.elapsedMs == 30000 && !resumed.relay);
        at(resumed, 2000, -127);
        Oven faulted;
        faulted.restore(resumed.record(132), 0);
        at(faulted, 1000, target);
        assert(faulted.phase == Phase::SensorFault && !faulted.relay);
        puts("PASS persistent setpoints, preheat, running checkpoint, safety and fault across reboot");
    }
    // Un ciclo finalizado permanece finalizado al extenderlo o restaurarlo.
    {
        Oven o;
        o.begin(0);
        at(o, 0, 60);
        assert(o.setHours(1, 0) && o.start(0));
        uint32_t now = 0;
        run(o, now, 3600000, 60);
        assert(o.setHours(3, now) && o.phase == Phase::Done && !o.relay);
        Oven restored;
        restored.restore(o.record(0), 0);
        at(restored, 10000, 20);
        assert(restored.phase == Phase::Done && !restored.relay);
        assert(restored.start(10000));
        assert(restored.elapsedMs == 0 && restored.phase == Phase::Preheat);
        puts("PASS completed cycle requires explicit new start even after extending duration or reboot");
    }
    // Editar durante marcha no reinicia el tiempo y aumentar horas extiende.
    {
        Oven o;
        o.begin(0);
        at(o, 0, 60);
        assert(o.setHours(1, 0) && o.start(0));
        uint32_t now = 0;
        run(o, now, 1800000, 60);
        assert(o.setHours(2, now) && o.setTemp(80, now));
        assert(o.elapsedMs == 1800000 && o.phase == Phase::Running);
        run(o, now, 1800000, 60);
        assert(o.phase == Phase::Running && o.elapsedMs == 3600000);
        puts("PASS edits preserve running timer and duration extension");
    }
    // Reconocimiento exige frescura y margen estricto, sin iniciar automaticamente.
    {
        Oven o;
        o.begin(0);
        at(o, 0, 85);
        at(o, 100, 83);
        assert(!o.acknowledge(100));
        at(o, 200, 82.9f);
        assert(!o.acknowledge(3201));
        at(o, 4000, 82.9f);
        assert(o.acknowledge(4000) && o.phase == Phase::Idle && !o.relay);
        puts("PASS thermal reset requires fresh sensor below 83 C and never starts heat");
    }
    // Registrar episodios, no muestras; reanudar conserva el resumen del ciclo.
    {
        Oven o;
        at(o, 0, 60);
        assert(o.start(0));
        o.sample(NAN, 1000, SensorIssue::Crc);
        o.sample(NAN, 2000, SensorIssue::NoPresence);
        o.tick(2000);
        assert(o.cycleFaults.sensor == 1);
        assert(o.sensorFaultIssue == SensorIssue::Crc);
        assert(o.cycleFaults.sensorByIssue[static_cast<unsigned>(SensorIssue::Crc)] == 1);
        at(o, 3000, 60);
        at(o, 4000, 60);
        at(o, 5000, 60);
        assert(o.resumeSensorCycle(5000) && o.cycleFaults.sensor == 1);
        o.tick(8001);
        assert(o.cycleFaults.sensor == 2);
        assert(o.cycleFaults.sensorByIssue[static_cast<unsigned>(SensorIssue::Expired)] == 1);
        at(o, 8500, 87);
        assert(o.cycleFaults.overheat == 1 && o.overheatAt == 87);
        at(o, 8600, 60);
        assert(o.overheatAt == 87);
        assert(o.acknowledge(8600) && o.cycleFaults.sensor == 2);
        assert(o.start(8600) && o.cycleFaults.sensor == 0 && o.cycleFaults.overheat == 0);
        o.fail(Phase::SystemFault, 9000);
        o.fail(Phase::SystemFault, 9100);
        assert(o.cycleFaults.system == 1 && o.cycleFaults.storage == 0);
        o.restore(o.record(0), 0);
        assert(o.phase == Phase::SystemFault && o.cycleFaults.system == 0);
        Oven storage;
        at(storage, 0, 60);
        assert(storage.start(0));
        storage.fail(Phase::StorageFault, 1000);
        assert(storage.cycleFaults.storage == 1 && storage.cycleFaults.system == 0);
        puts("PASS cycle fault counts track distinct incidents, resume, restart and fault types");
    }
    {
        uint8_t data[9]{};
        assert(decodeDs18b20(data, true).issue == SensorIssue::Empty);
        data[0] = 0x50;
        data[1] = 0x05;
        assert(decodeDs18b20(data, false).issue == SensorIssue::Crc);
        assert(decodeDs18b20(data, true).temperature == 85);
        data[6] = 0x0c;
        assert(decodeDs18b20(data, true).issue == SensorIssue::ResetPattern);
        data[0] = 0xff;
        data[1] = 0x07;
        assert(decodeDs18b20(data, true).issue == SensorIssue::PowerPattern);
        data[0] = 0x58;
        data[1] = 0xff;
        assert(decodeDs18b20(data, true).temperature == -10.5f);
        puts("PASS DS18B20 scratchpad decoding distinguishes transport and status patterns from valid readings");
    }
    {
        SensorReader reader;
        unsigned reads = 0;
        const auto read = [&reads](const uint8_t* address) -> SensorReading
        {
            assert(address[0] == 0x28);
            if (++reads == 1 || reads == 4 || reads == 5)
                return {NAN, SensorIssue::Crc};
            if (reads == 6)
                return {NAN, SensorIssue::BeforeReadPresence};
            return {55};
        };
        assert(reader.read(read).issue == SensorIssue::Address && reads == 0);
        const uint8_t rom[8] = {0x28};
        reader.bind(rom);
        auto reading = reader.read(read);
        assert(reading.crcRecovered && reading.temperature == 55 && reads == 2);
        reading = reader.read(read);
        assert(!reading.crcRecovered && reads == 3);
        reading = reader.read(read);
        assert(reading.issue == SensorIssue::Crc && reads == 5);
        assert(reader.read(read).issue == SensorIssue::BeforeReadPresence && reads == 6);
        const uint8_t other[8] = {0x29};
        reader.bind(other);
        assert(reader.read(read).temperature == 55 && reads == 7);
        puts("PASS one CRC retry and fixed sensor ROM survive sustained communication failures");
    }
}
