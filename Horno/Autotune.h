#pragma once
#include "SsrControl.h"

enum class TuneState : uint8_t
{
    None,
    Running,
    Ready,
    Saved,
    Cancelled,
    Sensor,
    Limit,
    NoResponse,
    Timeout,
    Unstable
};

inline const char* tuneName(TuneState state)
{
    switch (state)
    {
        case TuneState::Running:
            return "SINTONIZANDO";
        case TuneState::Ready:
            return "LISTO: GUARDAR";
        case TuneState::Saved:
            return "CONTROL GUARDADO";
        case TuneState::Cancelled:
            return "CANCELADO";
        case TuneState::Sensor:
            return "FALLO DE SENSOR";
        case TuneState::Limit:
            return "LIMITE TEMPERATURA";
        case TuneState::NoResponse:
            return "SIN RESPUESTA";
        case TuneState::Timeout:
            return "TIEMPO AGOTADO";
        case TuneState::Unstable:
            return "SIN ESTABILIDAD";
        default: return "SIN SINTONIZAR";
    }
}

// Ensayo de rele 0/100 %, con banda de 0,5 C. No usa ni modifica horas de secado.
class Autotune
{
    uint32_t since = 0, sampleAt = 0, legAt = 0, cycleAt = 0;
    bool sampled = false, heat = true, reached = false;
    float initial = 0, peak = 0, trough = 0, largest = 0;
    float amplitudes[4]{};
    uint32_t periods[4]{};

    void finish()
    {
        float amplitude = 0, period = 0;
        for (unsigned i = 0; i < 4; ++i)
        {
            amplitude += amplitudes[i] / 4;
            period += periods[i] / 4.0f;
        }
        if (!isfinite(amplitude) || amplitude < 1 || period < 20000 || period > 1800000)
        {
            abort(TuneState::Unstable);
            return;
        }
        for (unsigned i = 0; i < 4; ++i)
            if (fabsf(amplitudes[i] - amplitude) > amplitude * 0.25f ||
                fabsf(periods[i] - period) > period * 0.25f)
            {
                abort(TuneState::Unstable);
                return;
            }
        // Ku aproximado = 4*d/(pi*a), d=50 puntos porcentuales. Ganancias conservadoras.
        result = {ControlMode::Pi, (uint32_t)lroundf(200000.0f / (3.141592654f * amplitude)),
                  (uint32_t)lroundf(period), target};
        state = result.valid() ? TuneState::Ready : TuneState::Unstable;
        heat = false;
    }

   public:
    TuneState state = TuneState::None;
    unsigned cycles = 0;
    uint32_t target = 60;
    ControlSettings result;

    bool running() const
    {
        return state == TuneState::Running;
    }
    uint32_t elapsed(uint32_t now) const
    {
        return running() ? now - since : 0;
    }

    bool start(uint32_t now, float actual, unsigned temperature)
    {
        if (running() || !isfinite(actual) || temperature < 30 || temperature > 75 ||
            actual > temperature - 2.0f)
            return false;
        *this = Autotune{};
        state = TuneState::Running;
        target = temperature;
        since = legAt = now;
        initial = largest = actual;
        return true;
    }

    void abort(TuneState reason = TuneState::Cancelled)
    {
        if (running())
        {
            state = reason;
            heat = false;
        }
    }

    bool update(uint32_t now, uint32_t conversion, float actual, bool fresh)
    {
        if (!running())
            return false;
        if (fresh && isfinite(actual) && actual > largest)
            largest = actual;
        if (!fresh || !isfinite(actual) ||
            (sampled && conversion != sampleAt && conversion - sampleAt > cfg::SENSOR_TIMEOUT_MS))
            abort(TuneState::Sensor);
        else if (actual >= cfg::HIGH_LIMIT - 2 || actual >= target + 8.0f)
            abort(TuneState::Limit);
        else if (now - since >= cfg::TUNE_MAX_MS || now - legAt >= cfg::TUNE_LEG_MS)
            abort(TuneState::Timeout);
        else if (now - since >= cfg::TUNE_RESPONSE_MS && largest - initial < 1.0f)
            abort(TuneState::NoResponse);
        if (!running() || now - since < cfg::MIN_OFF_MS)
            return false;
        if (!sampled || conversion - sampleAt >= cfg::SENSOR_CONVERSION_MS)
        {
            sampled = true;
            sampleAt = conversion;
            if (actual > largest)
                largest = actual;
            if (reached)
            {
                if (actual > peak)
                    peak = actual;
                if (actual < trough)
                    trough = actual;
            }
            if (heat && actual >= target + 0.5f)
            {
                heat = false;
                legAt = now;
                if (reached)
                {
                    // Descartar primer periodo transitorio; conservar cuatro completos.
                    if (cycles > 0 && cycles <= 4)
                    {
                        amplitudes[cycles - 1] = (peak - trough) / 2;
                        periods[cycles - 1] = now - cycleAt;
                    }
                    ++cycles;
                    if (cycles == 5)
                        finish();
                }
                reached = true;
                cycleAt = now;
                peak = trough = actual;
            }
            else if (!heat && actual <= target - 0.5f)
            {
                heat = true;
                legAt = now;
            }
        }
        return running() && heat;
    }
};
