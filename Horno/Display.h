#pragma once
#include <Arduino.h>  // https://github.com/espressif/arduino-esp32
#include <LiquidCrystal_I2C.h>  // https://github.com/markub3327/LiquidCrystal_I2C
#include "OvenNetwork.h"
#include "RtcClock.h"
// All layout coordinates and text templates are in Display.cpp.
class Display
{
   public:
    void begin();
    void rotate(int d, const Snapshot& s);
    void press(const Snapshot& s);
    void render(const Snapshot& s);
    bool read(Action& a, int& value);

   private:
    enum Page
    {
        Main,
        Wifi,
        Status,
        StopConfirm,
        FaultConfirm,
        Clock,
        Config,
        Adjust
    };
    // Estado local de la UI. draft no modifica el setpoint hasta confirmar.
    Page page = Main;
    int focus = 0, draft = 0;
    int configTop = 0, adjustKind = 0;
    bool statusFromConfig = false;
    ClockFields clockDraft;
    bool editing = false, pending = false;
    Action action = Action::Status;
    int value = 0;
    uint32_t interacted = 0, lastDraw = 0;
    bool force = true;
    bool wifiWasAP = false;
    // Cache de cuatro filas para evitar escrituras I2C innecesarias y parpadeos.
    char previous[4][21]{};
    bool cursorVisible = false, cursorBlink = false;
    int cursorRow = -1, cursorCol = -1;
    void writeChanges(char (&rows)[4][21]);
    void updateCursor(bool visible, bool blink, int col, int row);
    LiquidCrystal_I2C lcd{cfg::LCD_ADDR, 20, 4};
    // Buzon de una accion para la tarea de control.
    void emit(Action a, int v = 0)
    {
        pending = true;
        action = a;
        value = v;
    }

    // Cambiar de pagina y cancelar cualquier borrador anterior.
    void navigate(Page p, int f = 0)
    {
        page = p;
        focus = f;
        editing = false;
        force = true;
    }
};
