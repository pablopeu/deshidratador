#pragma once
#include "SsrControl.h"
#include <stdio.h>  // Biblioteca estandar C++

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

enum class TuneTimeout : uint8_t { None, Total, Leg };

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

enum class TuneInstability : uint8_t
{
    None, AmplitudeRange, PeriodRange, AmplitudeVariation, PeriodVariation, CalibrationRange
};

struct TuneStability
{
    static constexpr float MinMeanAmplitude = 0.7f;
    float amplitudes[4]{}, meanAmplitude = 0, meanPeriodMs = 0;
    uint32_t periods[4]{};
    TuneInstability reason = TuneInstability::None;
    unsigned outlier = 0;

    void evaluate()
    {
        meanAmplitude = meanPeriodMs = 0;
        for (unsigned i = 0; i < 4; ++i)
        {
            meanAmplitude += amplitudes[i] / 4;
            meanPeriodMs += periods[i] / 4.0f;
        }
        if (!isfinite(meanAmplitude) || meanAmplitude < MinMeanAmplitude)
            reason = TuneInstability::AmplitudeRange;
        else if (meanPeriodMs < 20000 || meanPeriodMs > 1800000)
            reason = TuneInstability::PeriodRange;
        else
        {
            reason = TuneInstability::None;
            for (unsigned i = 0; i < 4; ++i)
            {
                if (fabsf(amplitudes[i] - meanAmplitude) > meanAmplitude * 0.25f)
                    reason = TuneInstability::AmplitudeVariation;
                else if (fabsf(periods[i] - meanPeriodMs) > meanPeriodMs * 0.25f)
                    reason = TuneInstability::PeriodVariation;
                if (reason != TuneInstability::None)
                {
                    outlier = i;
                    return;
                }
            }
        }
    }
};

inline void describeTuneInstability(char* text, size_t size, const TuneStability& s)
{
    switch (s.reason)
    {
        case TuneInstability::AmplitudeRange:
            snprintf(text, size, "Amplitud media %.2f C; minima %.1f C.",
                     s.meanAmplitude, TuneStability::MinMeanAmplitude);
            break;
        case TuneInstability::PeriodRange:
            snprintf(text, size, "Periodo medio %.1f s; rango 20 a 1800 s.", s.meanPeriodMs / 1000.0f);
            break;
        case TuneInstability::AmplitudeVariation:
            snprintf(text, size, "Amplitud del ciclo %u: %.2f C; media %.2f C. Desvio mayor al 25%%.",
                     s.outlier + 1, s.amplitudes[s.outlier], s.meanAmplitude);
            break;
        case TuneInstability::PeriodVariation:
            snprintf(text, size, "Periodo del ciclo %u: %.1f s; media %.1f s. Desvio mayor al 25%%.",
                     s.outlier + 1, s.periods[s.outlier] / 1000.0f, s.meanPeriodMs / 1000.0f);
            break;
        case TuneInstability::CalibrationRange:
            snprintf(text, size, "Ku estimado %.3f fuera de rango; amplitud media %.2f C.",
                     200.0f / (3.141592654f * s.meanAmplitude), s.meanAmplitude);
            break;
        default:
            snprintf(text, size, "Sin mediciones disponibles.");
            break;
    }
}

// Ensayo de rele 0/100 %, con banda de 0,5 C. No usa ni modifica horas de secado.
class Autotune
{
    uint32_t since = 0, sampleAt = 0, legAt = 0, cycleAt = 0;
    bool sampled = false, heat = true, reached = false;
    float initial = 0, peak = 0, trough = 0, largest = 0;
    void finish()
    {
        stability.evaluate();
        if (stability.reason != TuneInstability::None)
        {
            abort(TuneState::Unstable);
            return;
        }
        // Ku aproximado = 4*d/(pi*a), d=50 puntos porcentuales. Ganancias conservadoras.
        result = {ControlMode::Pi,
                  (uint32_t)lroundf(200000.0f / (3.141592654f * stability.meanAmplitude)),
                  (uint32_t)lroundf(stability.meanPeriodMs), target};
        state = result.valid() ? TuneState::Ready : TuneState::Unstable;
        if (state == TuneState::Unstable)
            stability.reason = TuneInstability::CalibrationRange;
        heat = false;
    }

   public:
    TuneState state = TuneState::None;
    unsigned cycles = 0;
    uint32_t target = 60;
    ControlSettings result;
    TuneStability stability;
    TuneTimeout timeout = TuneTimeout::None;

    float temperatureRise() const
    {
        return largest - initial;
    }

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
        {
            timeout = now - since >= cfg::TUNE_MAX_MS ? TuneTimeout::Total : TuneTimeout::Leg;
            abort(TuneState::Timeout);
        }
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
                        stability.amplitudes[cycles - 1] = (peak - trough) / 2;
                        stability.periods[cycles - 1] = now - cycleAt;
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

inline void describeTuneStop(char* text, size_t size, TuneState state,
                             TuneTimeout timeout, float rise, uint32_t target)
{
    if (state == TuneState::Timeout)
        snprintf(text, size, "%s", timeout == TuneTimeout::Total
                 ? "Alcanzo el limite total de 45 min." : "Paso 15 min sin cambiar de tramo.");
    else if (state == TuneState::NoResponse)
        snprintf(text, size, "Subida maxima %.2f C en 3 min (minimo 1 C).", rise);
    else if (state == TuneState::Limit)
        snprintf(text, size, "Corte a %lu C durante el ensayo.",
                 (unsigned long)(target + 8 < cfg::HIGH_LIMIT - 2 ? target + 8 : cfg::HIGH_LIMIT - 2));
    else
        text[0] = '\0';
}
