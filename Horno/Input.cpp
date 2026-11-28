#include "Input.h"
#include "Config.h"
#include <Arduino.h>  // https://github.com/espressif/arduino-esp32
#include <ESPRotary.h>  // https://github.com/LennartHennigs/ESPRotary
#include <Button2.h>  // https://github.com/LennartHennigs/Button2
#include <freertos/FreeRTOS.h>  // https://github.com/espressif/esp-idf
#include <freertos/task.h>  // https://github.com/espressif/esp-idf
#include <freertos/queue.h>  // https://github.com/espressif/esp-idf

namespace
{
ESPRotary encoder;
Button2 button;
QueueHandle_t events = nullptr;
QueueHandle_t reports = nullptr;
InputStats stats{};

// Solo la tarea de entrada modifica los contadores y las instancias de las librerias.
void emit(InputEvent event)
{
    if (event == InputEvent::Right)
        ++stats.right;
    else if (event == InputEvent::Left)
        ++stats.left;
    else
        ++stats.taps;

    // Nunca bloquear el muestreo. Contar perdidas si el consumidor queda atrasado.
    if (xQueueSend(events, &event, 0) != pdTRUE)
        ++stats.dropped;
}

void task(void*)
{
    encoder.begin(cfg::ENC_A, cfg::ENC_B, cfg::ENC_STEPS);
    encoder.setRightRotationHandler([](ESPRotary&) { emit(InputEvent::Right); });
    encoder.setLeftRotationHandler([](ESPRotary&) { emit(InputEvent::Left); });
    button.begin(cfg::ENC_SW, INPUT_PULLUP, true);
    button.setTapHandler([](Button2&) { emit(InputEvent::Tap); });

    uint32_t previousUs = micros();
    uint32_t lastReport = millis();
    for (;;)
    {
        uint32_t nowUs = micros();
        uint32_t gap = nowUs - previousUs;
        previousUs = nowUs;
        if (gap > stats.maxGapUs)
            stats.maxGapUs = gap;

        encoder.loop();
        button.loop();

        // Una copia por segundo, sin Serial ni I2C en la tarea rapida.
        uint32_t now = millis();
        if (now - lastReport >= 1000)
        {
            stats.a = digitalRead(cfg::ENC_A);
            stats.b = digitalRead(cfg::ENC_B);
            stats.sw = digitalRead(cfg::ENC_SW);
            xQueueOverwrite(reports, &stats);
            stats.maxGapUs = 0;
            lastReport = now;
        }
        // Un tick (normalmente 1 ms en Arduino-ESP32). Permitir ejecutar el loop.
        vTaskDelay(1);
    }
}
}  // namespace

bool inputBegin()
{
    events = xQueueCreate(128, sizeof(InputEvent));
    reports = xQueueCreate(1, sizeof(InputStats));
    if (events && reports &&
        xTaskCreatePinnedToCore(task, "horno-ui", 4096, nullptr, 2, nullptr,
                                xPortGetCoreID()) == pdPASS)
        return true;

    if (events)
        vQueueDelete(events);
    if (reports)
        vQueueDelete(reports);
    events = reports = nullptr;
    return false;
}

bool inputRead(InputEvent& event)
{
    return events && xQueueReceive(events, &event, 0) == pdTRUE;
}

void inputStats(InputStats& result)
{
    if (reports)
        xQueuePeek(reports, &result, 0);
}
