#pragma once
#include "Config.h"
#include <math.h>  // Biblioteca estandar C++

enum class ControlMode : uint32_t
{
    Hysteresis,
    Pi,
    Pid
};

// Solo resultados completos de autotune; sin ganancias de fabrica inventadas.
struct ControlSettings
{
    ControlMode mode = ControlMode::Hysteresis;
    uint32_t kuMilli = 0, periodMs = 0, temperature = 0;

    bool calibrated() const
    {
        return kuMilli >= 100 && kuMilli <= 1000000 && periodMs >= 20000 &&
               periodMs <= 1800000 && temperature >= 30 && temperature <= 75;
    }

    bool valid() const
    {
        if ((uint32_t)mode > (uint32_t)ControlMode::Pid)
            return false;
        return calibrated() || (mode == ControlMode::Hysteresis &&
                                !kuMilli && !periodMs && !temperature);
    }

    bool enabled() const
    {
        return valid() && calibrated() && mode != ControlMode::Hysteresis;
    }

    // Tyreus-Luyben: Kp=Ku/3.2 (PI) o Ku/2.2 (PID); Ti=2.2Pu; Td=Pu/6.3.
    float kp() const
    {
        return kuMilli / 1000.0f / (mode == ControlMode::Pid ? 2.2f : 3.2f);
    }
    float ti() const
    {
        return periodMs / 1000.0f * 2.2f;
    }
    float td() const
    {
        return mode == ControlMode::Pid ? periodMs / 1000.0f / 6.3f : 0;
    }
};

inline bool sameControl(const ControlSettings& a, const ControlSettings& b)
{
    return a.mode == b.mode && a.kuMilli == b.kuMilli && a.periodMs == b.periodMs &&
           a.temperature == b.temperature;
}

inline const char* controlName(ControlMode mode)
{
    return mode == ControlMode::Pid ? "PID" : mode == ControlMode::Pi ? "PI" : "HISTERESIS";
}

// Calculo por conversion fresca; ventana SSR de 2 s independiente de la tarea de red.
class SsrControl
{
    uint32_t armedAt = 0, stamp = 0, windowAt = 0;
    bool initialized = false, windowValid = false;
    float integral = 0, previous = 0, slope = 0, power = 0, windowPower = 0;

    static float bounded(float value)
    {
        return value < 0 ? 0 : value > 100 ? 100 : value;
    }

   public:
    void reset(uint32_t now)
    {
        armedAt = now;
        initialized = windowValid = false;
        integral = slope = power = windowPower = 0;
    }

    float percent() const
    {
        return power;
    }

    bool update(uint32_t now, uint32_t sampleAt, float actual, int target,
                const ControlSettings& settings)
    {
        if (!settings.enabled() || !isfinite(actual) || now - sampleAt > cfg::SENSOR_TIMEOUT_MS)
        {
            reset(now);
            return false;
        }
        if (now - armedAt < cfg::MIN_OFF_MS)
            return false;  // Inhibicion inicial/recuperacion, no entre ventanas SSR.
        if (actual >= target + cfg::HYST)
            power = windowPower = 0;
        if (!initialized || sampleAt != stamp)
        {
            const uint32_t interval = sampleAt - stamp;
            if (initialized && interval > cfg::SENSOR_TIMEOUT_MS)
            {
                reset(now);
                return false;
            }
            if (!initialized || interval >= cfg::SENSOR_CONVERSION_MS)
            {
                const float error = target - actual;
                const float dt = initialized ? interval / 1000.0f : 0;
                if (initialized && dt > 0)
                {
                    const float tau = settings.td() / 10.0f;
                    const float alpha = dt / (dt + (tau > 1 ? tau : 1));
                    slope += alpha * ((actual - previous) / dt - slope);
                }
                const float proportional = settings.kp() * error;
                const float derivative = settings.kp() * settings.td() * slope;
                const float candidate = bounded(integral + settings.kp() / settings.ti() * error * dt);
                const float raw = proportional + candidate - derivative;
                // Integrar solo si no empeora la saturacion. Derivada sobre medicion, sin kick.
                if ((raw >= 0 && raw <= 100) || (raw > 100 && error < 0) || (raw < 0 && error > 0))
                    integral = candidate;
                power = bounded(proportional + integral - derivative);
                if (actual >= target + cfg::HYST)
                    power = 0;  // Corte inmediato adicional, independiente de la ventana.
                previous = actual;
                stamp = sampleAt;
                initialized = true;
            }
        }
        if (!windowValid)
        {
            windowAt = now;
            windowPower = power;
            windowValid = true;
        }
        const uint32_t position = now - windowAt;
        if (position >= cfg::SSR_WINDOW_MS)
        {
            windowAt += position - position % cfg::SSR_WINDOW_MS;
            windowPower = power;
        }
        if (power <= 0)
            windowPower = 0;
        return now - windowAt < (uint32_t)(cfg::SSR_WINDOW_MS * windowPower / 100.0f);
    }
};
