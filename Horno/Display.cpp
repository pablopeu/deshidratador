#include "Display.h"
#include <Wire.h>  // https://github.com/espressif/arduino-esp32/tree/master/libraries/Wire
#include "Version.h"
#include "HelpText.h"
#include "LargeTemperature.h"
#include "LargeFinish.h"
#include <stdio.h>  // C/C++ standard library (no Arduino library to install)
#include <string.h>  // C/C++ standard library (no Arduino library to install)

namespace
{
const ProgramLibrary emptyLibrary;
// CGRAM 1: icono WiFi del usuario. Evitar 0 para no introducir NUL en las filas.
constexpr uint8_t WIFI_CONNECTED_CHAR = 1;
uint8_t wifiConnectedGlyph[] = {0b10101, 0b10101, 0b01010, 0b00000,
                                0b11101, 0b10000, 0b11001, 0b10001};
// Coordenadas LCD base cero: fila 0..3, columna 0..19, ancho en caracteres.
struct Field
{
    uint8_t row, col, width;
};
// Orden de navegacion: temperatura, horas, inicio/parada y CONFIG. Mantener este orden si
// se cambia el layout.
constexpr Field mainFields[] = {
    {0, 16, 2},  // Temperatura objetivo
    {1, 16, 2},  // Horas objetivo
    {2, 0, 8},  // Inicio / parar / reset
    {2, 8, 5},  // CFG
    {2, 13, 5}  // PRG / P01 en marcha
};
constexpr Field wifiFields[] = {{3, 0, 11}, {3, 12, 8}};
constexpr Field configFields[] = {{0, 0, 20}, {1, 0, 13}, {2, 0, 13},
                                  {3, 0, 13}, {2, 14, 6}, {3, 13, 7}};
constexpr Field timeModeFields[] = {{0, 0, 20}, {1, 0, 20}, {2, 0, 20}, {3, 0, 8}};

// Hora/minuto primero; despues fecha, guardar y volver.
constexpr Field clockFields[] = {{2, 5, 2},  {2, 8, 2}, {1, 6, 2}, {1, 9, 2},
                                 {1, 12, 4}, {3, 0, 9}, {3, 12, 8}};
constexpr Field confirmFields[] = {{2, 0, 4}, {2, 14, 4}};
// Plantillas de 20 caracteres. Al mover un campo, actualizar tambien sus coordenadas de
// renderizado.
constexpr const char* mainTemplate[] = {"Real     C  Obj 00C ", "Pas  00:00  Dur 00h ",
                                        "[INICIO][CFG][PRG]  ", "                    "};
// Limpiar el campo antes de escribir; recortar al borde de 20 columnas.
void put(char* row, int pos, int width, const char* text)
{
    for (int i = 0; i < width && pos + i < 20; i++)
        row[pos + i] = ' ';
    for (int i = 0; i < width && pos + i < 20 && text[i]; i++)
        row[pos + i] = text[i];
}

void number(char* row, Field f, int n)
{
    char b[12];
    snprintf(b, sizeof(b), "%02d", n);
    put(row, f.col, f.width, b);
}

int& clockField(ClockFields& fields, int index)
{
    switch (index)
    {
        case 0:
            return fields.hour;
        case 1:
            return fields.minute;
        case 2:
            return fields.day;
        case 3:
            return fields.month;
        default:
            return fields.year;
    }
}

const char* mainState(const Snapshot& s)
{
    if (s.sensorObserving)
        return "REVISANDO";
    // Sin ciclo suspendido tambien vuelve solo a PARADO: mientras confirma muestra REVISANDO.
    if (s.phase == Phase::SensorFault)
        return s.sensorOK ? "REVISANDO" : phaseName(s.phase);
    if (s.phase == Phase::Overheat)
        return "EXCESO TEMP";
    if (s.tune == TuneState::Running && !fault(s.phase))
        return "SINTONIZANDO";
    if (s.cooling && !fault(s.phase))
        return "ENFRIANDO";
    if (s.phase == Phase::Preheat && s.program.combined())
        return "ESPERA TEMP";
    return phaseName(s.phase);
}

void clampClockDay(ClockFields& fields)
{
    const int days = clockMonthDays(fields.year, fields.month);
    if (fields.day > days)
        fields.day = days;
}
// PCF8574: P3 luz, P2 enable, P1 R/W bajo, P0 RS.
void appendNibble(uint8_t value)
{
    value |= 0x08;
    Wire.write(value);
    Wire.write(value | 0x04);
    Wire.write(value);
}

void appendByte(uint8_t value, bool data)
{
    appendNibble((value & 0xf0) | data);
    appendNibble((uint8_t)(value << 4) | data);
}

uint8_t cursorAddress(int col, int row)
{
    constexpr uint8_t rowStart[] = {0x00, 0x40, 0x14, 0x54};
    return 0x80 | (rowStart[row] + col);
}
}  // namespace

void Display::begin()
{
    interacted = readingSince = millis();
    requestRecovery();
    recoveryStartDelay = 50;  // Espera de encendido del LCD, fuera del control.
}

bool Display::finishTransmission()
{
    if (Wire.endTransmission() == 0)
        return true;
    ++errorCount;
    requestRecovery();
    return false;
}

bool Display::writeCommand(uint8_t command)
{
    Wire.beginTransmission(cfg::LCD_ADDR);
    appendByte(command, false);
    return finishTransmission();
}

// Resincronizar solo el HD44780 a traves del PCF8574. No reiniciar Wire: lo usa el RTC.
void Display::requestRecovery()
{
    if (!recoveryStep)
    {
        recoveryStep = 1;
        recoveryAt = millis();
        recoveryStartDelay = 5;
    }
}

Display::Recovery Display::serviceRecovery()
{
    if (!recoveryStep)
        return Recovery::Idle;
    // El paso 8 sigue a clear (0x01), que tarda más que un comando normal.
    const uint16_t wait = recoveryStep == 1 ? recoveryStartDelay
                         : recoveryStep <= 3 ? 5 : recoveryStep == 8 ? 3 : 2;
    if (millis() - recoveryAt < wait)
        return Recovery::InProgress;
    Wire.beginTransmission(cfg::LCD_ADDR);
    if (recoveryStep <= 4)
        appendNibble(recoveryStep < 4 ? 0x30 : 0x20);
    else if (recoveryStep <= 8)
    {
        const uint8_t commands[] = {
            0x28, 0x06, 0x01, (uint8_t)(0x0c | (cursorVisible ? 2 : 0) | (cursorBlink ? 1 : 0))
        };
        appendByte(commands[recoveryStep - 5], false);
    }
    else
    {
        // Una direccion o fila CGRAM por servicio, con una sola transaccion I2C.
        const unsigned offset = recoveryStep - 9;
        const unsigned glyph = offset / 9 + 1, row = offset % 9;
        if (!row)
            appendByte(0x40 | (glyph << 3), false);
        else
        {
            const uint8_t* bits = glyph == 1 ? wifiConnectedGlyph
                                  : glyph == 7 ? largeFinish::DIAGONAL
                                               : largeTemperature::GLYPHS[glyph - 2];
            appendByte(bits[row - 1], true);
        }
    }
    const bool sent = finishTransmission();
    recoveryAt = millis();
    if (!sent)
    {
        recoveryStep = 1;
        recoveryStartDelay = 500;  // Reintento acotado si el LCD sigue sin responder.
        return Recovery::Failed;
    }
    if (recoveryStep < 71)
    {
        ++recoveryStep;
        return Recovery::InProgress;
    }
    recoveryStep = 0;
    ++recoveryCount;
    memset(previous, 0, sizeof(previous));
    cursorCol = cursorRow = -1;
    force = true;
    return Recovery::Completed;
}

int Display::letterAt(int index, const ProgramLibrary& library) const
{
    for (unsigned i = 0; i < SLOT_COUNT; ++i)
        if (library.slots[i].defined() && index-- == 0)
            return (int)i;
    return -1;
}

int Display::programAt(int index, const ProgramLibrary& library) const
{
    for (unsigned i = 0; i < PROGRAM_COUNT; ++i)
        if (library.programs[i].count && index-- == 0)
            return (int)i;
    return -1;
}

int Display::pickerPrograms(const Snapshot& s, const ProgramLibrary& library) const
{
    if (active(s.phase) || fault(s.phase) || s.tune == TuneState::Running)
        return 0;
    int n = 0;
    for (const auto& p : library.programs)
        if (p.count)
            ++n;
    return n;
}

void Display::openProgramPicker(const Snapshot& s, const ProgramLibrary& library)
{
    int selected = 0;
    for (int i = 0; i < pickerPrograms(s, library); ++i)
        if (programAt(i, library) == s.program.selected)
            selected = i;
    navigate(ProgramPicker, selected);
}

int Display::count(const Snapshot& s, const ProgramLibrary& library) const
{
    switch (page)
    {
        case Main:
            return 5;
        case Clock:
            return 7;
        case Config:
            return 6;
        case ControlMenu:
            return 7;
        case ControlModes:
            return 4;
        case ControlInfo:
            return 1;
        case TimeMode:
        case Mode:
        case StepActions:
            return 4;
        case Slots:
            return SLOT_COUNT + 1;
        case SlotEdit:
            return slotExisted ? 5 : 4;
        case Programs:
            return PROGRAM_COUNT + 1 + (s.program.combined() && !fault(s.phase) ? 1 : 0);
        case ProgramPicker:
            return pickerPrograms(s, library) + 2 +
                   (s.program.combined() && !fault(s.phase) ? 1 : 0);
        case ProgramDetail:
            return library.programs[programId].count ? 4 : 2;
        case ProgramEdit:
            return programDraft.count + 3;
        case ProgramReview:
            return library.programs[programId].count + 3;
        case LetterPicker:
        {
            int n = 1;
            for (const auto& slot : library.slots)
                if (slot.defined())
                    ++n;
            return n;
        }
        case Execution:
            return s.program.count + 6;
        case HelpPrograms:
        case HelpConfig:
        case Outcome:
            return 1;
        default:
            return 2;
    }
}

void Display::queueLocal(Action a, int v, Page next, int f)
{
    errorBack = page;
    errorFocus = focus;
    destination = next;
    destinationFocus = f;
    emit(a, v);
    local.revision = draftRevision;
    local.slot = slotDraft;
    local.program = programDraft;
    awaiting = true;
}

void Display::reject(RejectReason reason)
{
    errorBack = page;
    errorFocus = focus;
    error = reason;
    navigate(Outcome);
}

void Display::result(bool ok, RejectReason reason)
{
    if (!awaiting)
    {
        if (!ok && action == Action::Start)
        {
            errorBack = Main;
            errorFocus = 2;
            error = reason;
            navigate(Outcome);
        }
        return;
    }
    awaiting = false;
    if (ok)
        navigate(destination, destinationFocus);
    else
    {
        error = reason;
        navigate(Outcome);
    }
}

bool Display::read(LocalCommand& command)
{
    if (!pending)
        return false;
    command = local;
    pending = false;
    return true;
}

void Display::rotate(int d, const Snapshot& s, const ProgramLibrary* library)
{
    const ProgramLibrary& lib = library ? *library : emptyLibrary;
    interacted = readingSince = millis();
    force = true;
    observeFinish(s);
    const bool dismissFinish = finishView || (finishPending && page == Main && !editing && !awaiting);
    finishPending = false;
    if (dismissFinish)
    {
        finishView = false;
        readingView = false;
        navigate(Main, focus);
        return;
    }
    if (readingView)
    {
        readingView = false;
        navigate(Main, focus);
        return;
    }
    if (page == HelpPrograms || page == HelpConfig)
    {
        const int lines = page == HelpPrograms ? (int)(sizeof(PROGRAM_HELP) / sizeof(*PROGRAM_HELP))
                                               : (int)(sizeof(CONFIG_HELP) / sizeof(*CONFIG_HELP));
        helpOffset = constrain((int)helpOffset + d, 0, lines - 4);
        return;
    }
    if (editing)
    {
        if (page == ControlMenu)
            draft = constrain(draft + d, 30, 75);
        else if (page == Clock)
        {
            const int low[] = {0, 0, 1, 1, 2024};
            const int high[] = {23, 59, clockMonthDays(clockDraft.year, clockDraft.month), 12,
                                2098};
            draft = constrain(draft + d, low[focus], high[focus]);
        }
        else
            draft = constrain(draft + d, focus == 0 ? cfg::MIN_TEMP : cfg::MIN_HOURS,
                              focus == 0 ? cfg::MAX_TEMP : cfg::MAX_HOURS);
        return;
    }
    if (page == Main && (s.program.combined() || s.tune == TuneState::Running))
    {
        focus = ((focus >= 2 ? focus - 2 : 0) + d % 3 + 3) % 3 + 2;
        return;
    }
    const int n = count(s, lib);
    focus = (focus + d % n + n) % n;
}

void Display::press(const Snapshot& s, const ProgramLibrary* library)
{
    const ProgramLibrary& lib = library ? *library : emptyLibrary;
    interacted = readingSince = millis();
    force = true;
    observeFinish(s);
    const bool dismissFinish = finishView || (finishPending && page == Main && !editing && !awaiting);
    finishPending = false;
    if (dismissFinish)
    {
        finishView = false;
        readingView = false;
        navigate(Main, focus);
        return;
    }
    if (readingView)
    {
        readingView = false;
        navigate(Main, focus);
        return;
    }
    if (awaiting)
        return;
    if (page == Main)
    {
        if (s.tune == TuneState::Running && focus < 2)
            return;
        if (s.program.combined() && focus < 2)
            focus = 2;
        if (editing)
        {
            emit(focus == 0 ? Action::Temp : Action::Hours, draft);
            editing = false;
        }
        else if (focus < 2)
        {
            draft = focus == 0 ? s.temp : s.hours;
            editing = true;
        }
        else
        {
            origin = focus;
            if (focus == 2)
            {
                if (s.sensorObserving || (s.phase == Phase::SensorFault && !s.cooling))
                    return;
                if (active(s.phase) || s.cooling || s.tune == TuneState::Running)
                    navigate(StopConfirm);
                else if (fault(s.phase))
                    navigate(FaultConfirm);
                else
                    emit(Action::Start);
            }
            else if (focus == 3)
                navigate(Config);
            else
                openProgramPicker(s, lib);
        }
    }
    else if (page == Config)
    {
        if (focus == 0 && s.rtcPresent)
        {
            clockDraft = localClockFields(s.rtcStamp);
            navigate(Clock);
        }
        else if (focus == 1)
        {
            wifiWasAP = networkAP();
            navigate(Wifi, 1);
        }
        else if (focus == 3)
            navigate(TimeMode, validTimeView((int)s.timeView) ? (int)s.timeView : 0);
        else if (focus == 2)
        {
            controlDraftMode = s.tune == TuneState::Ready && s.control.mode == ControlMode::Hysteresis
                                   ? ControlMode::Pi : s.control.mode;
            tuneTarget = constrain(s.temp, 30, 75);
            navigate(ControlMenu);
        }
        else if (focus == 4)
        {
            helpOffset = 0;
            navigate(HelpConfig);
        }
        else if (focus == 5)
            navigate(Main, 3);
    }
    else if (page == ControlMenu)
    {
        if (focus == 0)
            navigate(ControlModes, (int)controlDraftMode);
        else if (focus == 1)
        {
            if (editing)
            {
                tuneTarget = draft;
                editing = false;
            }
            else
            {
                draft = tuneTarget;
                editing = true;
            }
        }
        else if (focus == 2)
            navigate(TuneConfirm);
        else if (focus == 3)
            queueLocal(Action::SaveControl, (int)controlDraftMode, ControlMenu, 3);
        else if (focus == 4)
            queueLocal(Action::CancelAutotune, 0, Main, 2);
        else if (focus == 5)
            navigate(ControlInfo);
        else
            navigate(Config, 2);
    }
    else if (page == ControlModes)
    {
        if (focus < 3)
            controlDraftMode = (ControlMode)focus;
        navigate(ControlMenu);
    }
    else if (page == ControlInfo)
        navigate(ControlMenu, 5);
    else if (page == TuneConfirm)
    {
        if (focus == 1)
            queueLocal(Action::StartAutotune, tuneTarget, Main, 2);
        else
            navigate(ControlMenu, 2);
    }
    else if (page == TimeMode)
    {
        if (focus < 3)
            emit(Action::SetTimeView, focus);
        navigate(Config, 3);
    }
    else if (page == Wifi)
    {
        if (focus == 0)
            emit(networkAP() ? Action::PortalOff : Action::PortalOn);
        else
            navigate(Config, 1);
    }
    else if (page == Clock)
    {
        if (focus < 5)
        {
            if (editing)
            {
                clockField(clockDraft, focus) = draft;
                clampClockDay(clockDraft);
                editing = false;
            }
            else
            {
                draft = clockField(clockDraft, focus);
                editing = true;
            }
        }
        else
        {
            if (focus == 5)
                emit(Action::SetClock, clockUTCMinutes(clockDraft));
            navigate(Config);
        }
    }
    else if (page == Mode)
    {
        if (focus == 0)
            navigate(Slots);
        else if (focus == 1)
            navigate(Programs);
        else if (focus == 2)
        {
            helpOffset = 0;
            navigate(HelpPrograms);
        }
        else
            openProgramPicker(s, lib);
    }
    else if (page == ProgramPicker)
    {
        const int n = pickerPrograms(s, lib);
        const bool combined = s.program.combined() && !fault(s.phase);
        if (focus < n)
        {
            programId = programAt(focus, lib);
            draftRevision = lib.revision;
            reviewBack = ProgramPicker;
            navigate(ProgramReview);
        }
        else if (combined && focus == n)
        {
            if (active(s.phase))
                navigate(Execution);
            else
            {
                draftRevision = lib.revision;
                queueLocal(Action::SelectManual, 0, Main, 4);
            }
        }
        else if (focus == n + (combined ? 1 : 0))
            navigate(Mode);
        else
            navigate(Main, 4);
    }
    else if (page == Slots)
    {
        if (focus == (int)SLOT_COUNT)
            navigate(Mode);
        else
        {
            slotId = focus;
            slotExisted = lib.slots[slotId].defined();
            slotDraft = slotExisted ? lib.slots[slotId]
                                    : ProgramSlot{s.program.manualTemp, s.program.manualHours};
            draftRevision = lib.revision;
            navigate(SlotEdit);
        }
    }
    else if (page == SlotEdit)
    {
        if (focus < 2)
        {
            if (editing)
            {
                if (focus == 0)
                    slotDraft.temp = draft;
                else
                    slotDraft.hours = draft;
                editing = false;
            }
            else
            {
                draft = focus == 0 ? slotDraft.temp : slotDraft.hours;
                editing = true;
            }
        }
        else if (focus == 2)
            queueLocal(Action::SaveSlot, slotId, Slots, slotId);
        else if (focus == 3)
            navigate(Slots, slotId);
        else
            navigate(SlotDelete);
    }
    else if (page == Programs)
    {
        if (focus < (int)PROGRAM_COUNT)
        {
            programId = focus;
            navigate(ProgramDetail);
        }
        else if (focus == (int)PROGRAM_COUNT && s.program.combined() && !fault(s.phase))
        {
            if (active(s.phase))
                navigate(Execution);
            else
            {
                draftRevision = lib.revision;
                queueLocal(Action::SelectManual, 0, Main, 4);
            }
        }
        else
            navigate(Mode, 1);
    }
    else if (page == ProgramDetail)
    {
        const bool exists = lib.programs[programId].count != 0;
        if (focus == 0 && exists)
        {
            draftRevision = lib.revision;
            reviewBack = ProgramDetail;
            navigate(ProgramReview);
        }
        else if ((focus == 0 && !exists) || (focus == 1 && exists))
        {
            programDraft = lib.programs[programId];
            draftRevision = lib.revision;
            navigate(ProgramEdit);
        }
        else if ((focus == 1 && !exists) || focus == 2)
            navigate(Programs, programId);
        else
        {
            draftRevision = lib.revision;
            navigate(ProgramDelete);
        }
    }
    else if (page == ProgramEdit)
    {
        if (focus < (int)programDraft.count)
        {
            stepIndex = focus;
            navigate(StepActions);
        }
        else if (focus == (int)programDraft.count)
        {
            if (programDraft.count == PROGRAM_STEPS)
                reject(RejectReason::StepLimit);
            else if (letterAt(0, lib) < 0)
                reject(RejectReason::NeedSlot);
            else
            {
                letterOperation = 2;
                navigate(LetterPicker);
            }
        }
        else if (focus == (int)programDraft.count + 1)
            queueLocal(Action::SaveProgram, programId, ProgramDetail, 0);
        else
            navigate(ProgramDetail, lib.programs[programId].count ? 1 : 0);
    }
    else if (page == StepActions)
    {
        if (focus == 0 || focus == 1)
        {
            if (focus == 1 && programDraft.count == PROGRAM_STEPS)
                reject(RejectReason::StepLimit);
            else
            {
                letterOperation = focus;
                navigate(LetterPicker);
            }
        }
        else if (focus == 2)
        {
            for (unsigned i = stepIndex; i + 1 < programDraft.count; ++i)
                programDraft.slots[i] = programDraft.slots[i + 1];
            programDraft.slots[--programDraft.count] = 0;
            navigate(ProgramEdit, stepIndex);
        }
        else
            navigate(ProgramEdit, stepIndex);
    }
    else if (page == LetterPicker)
    {
        const int letter = letterAt(focus, lib);
        if (letter < 0)
            navigate(letterOperation == 2 ? ProgramEdit : StepActions, 0);
        else
        {
            unsigned pos = letterOperation == 2 ? programDraft.count : stepIndex;
            if (letterOperation != 0)
            {
                for (unsigned i = programDraft.count; i > pos; --i)
                    programDraft.slots[i] = programDraft.slots[i - 1];
                ++programDraft.count;
            }
            programDraft.slots[pos] = letter;
            navigate(ProgramEdit, letterOperation == 2 ? programDraft.count : pos);
        }
    }
    else if (page == ProgramReview)
    {
        if (focus == 0)
            queueLocal(Action::SelectProgram, programId, Main, 2);
        else if (focus == count(s, lib) - 1)
        {
            if (reviewBack == ProgramPicker)
                openProgramPicker(s, lib);
            else
                navigate(ProgramDetail);
        }
    }
    else if (page == Execution)
    {
        if (focus == count(s, lib) - 1)
            openProgramPicker(s, lib);
    }
    else if (page == HelpPrograms)
        navigate(Mode, 2);
    else if (page == HelpConfig)
        navigate(Config, 4);
    else if (page == Outcome)
        navigate(errorBack, errorFocus);
    else if (page == SlotDelete || page == ProgramDelete)
    {
        if (focus == 1)
            queueLocal(page == SlotDelete ? Action::DeleteSlot : Action::DeleteProgram,
                       page == SlotDelete ? slotId : programId,
                       page == SlotDelete ? Slots : Programs,
                       page == SlotDelete ? slotId : programId);
        else
            navigate(page == SlotDelete ? SlotEdit : ProgramDetail, page == SlotDelete ? 4 : 3);
    }
    else
    {
        if (focus == 1 && page == FaultConfirm &&
            (s.phase == Phase::SystemFault || s.phase == Phase::StorageFault))
        {
            queueLocal(Action::Acknowledge, 0, Main, 2);
            errorBack = Main;
            errorFocus = 2;
        }
        else
        {
            if (focus == 1)
                emit(page == StopConfirm ? Action::Stop : Action::Acknowledge);
            navigate(Main, 2);
        }
    }
}

void Display::itemText(int index, const Snapshot& s, const ProgramLibrary& lib,
                       char (&out)[40]) const
{
    out[0] = 0;
    const char* label = nullptr;
    switch (page)
    {
        case ControlMenu:
            if (index == 0)
            {
                const bool pending = s.tune == TuneState::Ready || controlDraftMode != s.control.mode;
                const bool calibrated = s.tune == TuneState::Ready ? s.tuneResult.calibrated()
                                                                   : s.control.calibrated();
                if (controlDraftMode == ControlMode::Hysteresis)
                    label = pending ? "HIST. Sin Guardar" : "Histeresis";
                else
                    snprintf(out, sizeof(out), "%s %s", controlName(controlDraftMode),
                             !calibrated ? "Sin Calibrar" : pending ? "Sin Guardar" : "Calibrado");
            }
            else if (index == 1)
                snprintf(out, sizeof(out), "Objetivo tune: %02dC", editing ? draft : tuneTarget);
            else if (index == 2)
                label = "Iniciar autotune";
            else if (index == 3)
                label = "[Guardar control]";
            else if (index == 4)
                label = "Cancelar / parar";
            else if (index == 5)
                label = "Ver parametros";
            else
                label = "[Volver]";
            break;
        case ControlModes:
        {
            const char* labels[] = {"Histeresis", "PI", "PID", "[Volver]"};
            label = labels[index];
            break;
        }
        case Mode:
        {
            const char* labels[] = {"Subprogramas", "Programas", "[Ayuda Programas]", "[Volver]"};
            label = labels[index];
            break;
        }
        case ProgramPicker:
        {
            const int n = pickerPrograms(s, lib);
            const bool combined = s.program.combined() && !fault(s.phase);
            if (index < n)
            {
                const int id = programAt(index, lib);
                const auto& p = lib.programs[id];
                unsigned total = 0;
                for (unsigned i = 0; i < p.count; ++i)
                    total += lib.slots[p.slots[i]].hours;
                snprintf(out, sizeof(out), "P%02d %-8.8s %4uh", id + 1, p.name, total);
            }
            else if (combined && index == n)
                label = active(s.phase) ? "Ejecucion" : "Volver a manual";
            else
                label = index == n + (combined ? 1 : 0) ? "[Biblioteca]" : "[Volver]";
            break;
        }
        case Slots:
        {
            if (index == (int)SLOT_COUNT)
                label = "[Volver]";
            else if (lib.slots[index].defined())
                snprintf(out, sizeof(out), "%c %02luC %02luh", 'A' + index,
                         (unsigned long)lib.slots[index].temp,
                         (unsigned long)lib.slots[index].hours);
            else
                snprintf(out, sizeof(out), "%c vacio", 'A' + index);
            break;
        }
        case Programs:
            if (index < (int)PROGRAM_COUNT)
            {
                const auto& p = lib.programs[index];
                formatProgramLabel(out, sizeof(out), index, p.name, p.count);
            }
            else
                label = index == (int)PROGRAM_COUNT && s.program.combined() && !fault(s.phase)
                            ? active(s.phase) ? "Ejecucion" : "Volver a manual"
                            : "[Volver]";
            break;
        case ProgramDetail:
            if (lib.programs[programId].count)
            {
                const char* labels[] = {"Seleccionar", "Editar pasos", "[Volver]", "Borrar"};
                label = labels[index];
            }
            else
                label = index == 0 ? "Crear" : "[Volver]";
            break;
        case ProgramEdit:
        case ProgramReview:
        {
            const auto& p = page == ProgramEdit ? programDraft : lib.programs[programId];
            const int row = page == ProgramReview ? index - 2 : index;
            if (page == ProgramReview && index == 0)
                snprintf(out, sizeof(out), "Elegir P%02u", programId + 1);
            else if (page == ProgramReview && index == 1)
            {
                unsigned total = 0;
                for (unsigned i = 0; i < p.count; ++i)
                    total += lib.slots[p.slots[i]].hours;
                snprintf(out, sizeof(out), "Total: %uh", total);
            }
            else if (row >= 0 && row < (int)p.count)
            {
                const auto id = p.slots[row];
                snprintf(out, sizeof(out), "%02d %c %02luC %02luh", row + 1, 'A' + (int)id,
                         (unsigned long)lib.slots[id].temp, (unsigned long)lib.slots[id].hours);
            }
            else if (page == ProgramEdit && row == (int)p.count)
                label = "Agregar paso";
            else if (page == ProgramEdit && row == (int)p.count + 1)
                label = "[Guardar]";
            else
                label = "[Volver]";
            break;
        }
        case StepActions:
        {
            const char* labels[] = {"Cambiar letra", "Insertar antes", "Quitar paso", "[Volver]"};
            label = labels[index];
            break;
        }
        case LetterPicker:
        {
            const int id = letterAt(index, lib);
            if (id < 0)
                label = "[Volver]";
            else
                snprintf(out, sizeof(out), "%c %02luC %02luh", 'A' + id,
                         (unsigned long)lib.slots[id].temp, (unsigned long)lib.slots[id].hours);
            break;
        }
        case Execution:
        {
            if (index == 0 && *s.programName)
                snprintf(out, sizeof(out), "P%02u %.8s %02u/%02u",
                         (unsigned)(uint8_t)(s.program.selected + 1), s.programName,
                         (unsigned)(uint8_t)(s.program.index + 1),
                         (unsigned)(uint8_t)s.program.count);
            else if (index == 0)
                snprintf(out, sizeof(out), "P%02ld %02lu/%02lu %c", (long)s.program.selected + 1,
                         (unsigned long)s.program.index + 1, (unsigned long)s.program.count,
                         'A' + (int)s.program.steps[s.program.index].slot);
            else if (index <= 3)
            {
                uint64_t ms = index == 1   ? s.elapsedMs
                              : index == 2 ? s.program.passedMs(s.elapsedMs)
                                           : s.program.totalMs() - s.program.passedMs(s.elapsedMs);
                const uint64_t minutes = ms / 60000u + (index == 3 && ms % 60000u ? 1 : 0);
                snprintf(out, sizeof(out), "%s %llu:%02u",
                         index == 1   ? "Paso:"
                         : index == 2 ? "Pas:"
                                      : "Res:",
                         (unsigned long long)(minutes / 60), (unsigned)(minutes % 60));
            }
            else if (index == 4)
                label = "Sin contar esperas";
            else if (index < (int)s.program.count + 5)
            {
                const auto& step = s.program.steps[index - 5];
                snprintf(out, sizeof(out), "%02d %c %02luC %02luh", index - 4, 'A' + (int)step.slot,
                         (unsigned long)step.temp, (unsigned long)step.hours);
            }
            else
                label = "[Volver]";
            break;
        }
        default:
            break;
    }
    if (label)
        snprintf(out, sizeof(out), "%s", label);
}

// Entregar una accion pendiente una sola vez.
bool Display::read(Action& a, int& v)
{
    if (!pending)
        return false;
    pending = false;
    a = action;
    v = value;
    return true;
}

// Actualizar solo tramos modificados. Un comando y cuatro caracteres ocupan
// hasta 30 bytes del buffer I2C; el cache avanza solo si la transmisión termina bien.
void Display::writeChanges(char (&rows)[4][21])
{
    for (int row = 0; row < 4; ++row)
    {
        int col = 0;
        while (col < 20)
        {
            if (rows[row][col] == previous[row][col])
            {
                ++col;
                continue;
            }

            const int start = col;
            Wire.beginTransmission(cfg::LCD_ADDR);
            appendByte(cursorAddress(col, row), false);
            do
            {
                appendByte((uint8_t)rows[row][col], true);
                ++col;
            } while (col < 20 && col - start < 4 && rows[row][col] != previous[row][col]);
            if (!finishTransmission())
                return;
            cursorRow = cursorCol = -1;
            memcpy(previous[row] + start, rows[row] + start, col - start);
        }
    }
}

// Restaurar cursor solo cuando cambie de sitio o se haya escrito texto.
void Display::updateCursor(bool visible, bool blink, int col, int row)
{
    if (recoveryStep)
        return;
    if ((visible || blink) && (cursorRow != row || cursorCol != col))
    {
        if (!writeCommand(cursorAddress(col, row)))
            return;
        cursorRow = row;
        cursorCol = col;
    }
    if (cursorVisible != visible || cursorBlink != blink)
    {
        if (!writeCommand(0x0c | (visible ? 2 : 0) | (blink ? 1 : 0)))
            return;
        cursorVisible = visible;
        cursorBlink = blink;
    }
}

void Display::observeFinish(const Snapshot& s)
{
    if (s.phase == Phase::Done && active(previousPhase))
        finishPending = true;
    previousPhase = s.phase;
    // Solo una finalizacion observada; un Done restaurado no repite el cartel.
    if (s.phase != Phase::Done || !s.sensorOK || !std::isfinite(s.actual) ||
        s.actual >= cfg::HIGH_LIMIT || s.tune == TuneState::Running || networkOTAUpdating())
        finishPending = false;
}

// Refrescar hasta 20 veces/s al interactuar; en reposo cada 200 ms.
void Display::render(const Snapshot& s, const ProgramLibrary* library)
{
    if (recoveryStep)
        return;
    const ProgramLibrary& lib = library ? *library : emptyLibrary;
    uint32_t now = millis();
    observeFinish(s);
    // Un rechazo conserva el plazo de la pantalla que origino la operacion.
    const Page timeoutPage = page == Outcome ? errorBack : page;
    const bool controlMenu = timeoutPage == ControlMenu || timeoutPage == ControlModes ||
                             timeoutPage == ControlInfo || timeoutPage == TuneConfirm;
    const uint32_t menuTimeout = controlMenu ? cfg::CONTROL_MENU_TIMEOUT_MS
                                : origin == 4 ? cfg::PROGRAM_MENU_TIMEOUT_MS
                                              : cfg::MENU_TIMEOUT_MS;
    if (page != Main && now - interacted >= menuTimeout)
    {
        programDraft = ProgramDefinition{};
        slotDraft = ProgramSlot{};
        navigate(Main, origin);
    }
    if (editing && now - interacted >= cfg::EDIT_TIMEOUT_MS)
    {
        editing = false;
        force = true;
    }
    const bool cycleActive = active(s.phase);
    if (!cycleActive || !observedActive)
        readingSince = now;
    observedActive = cycleActive;
    const bool ota = networkOTAUpdating();
    if (ota)
        readingSince = now;
    const bool showReading = cycleActive && page == Main && !editing && !awaiting && !ota &&
                             s.sensorOK && std::isfinite(s.actual) && s.actual >= -55 &&
                             s.actual < cfg::HIGH_LIMIT &&
                             now - readingSince >= cfg::READING_VIEW_MS;
    const bool showFinish = finishPending && page == Main && !editing && !awaiting;
    if (showReading != readingView || showFinish != finishView)
        force = true;
    if (now - lastDraw < (force ? 50u : 200u))
        return;
    // Cambiar modo cuando se puede dibujar: el despertar corresponde a la vista visible.
    readingView = showReading;
    finishView = showFinish;
    force = false;
    lastDraw = now;
    char rows[4][21];
    for (auto& r : rows)
    {
        memset(r, ' ', 20);
        r[20] = 0;
    }
    char b[40];
    Field selected{};
    // OTA tiene prioridad visual sobre cualquier pagina. Ocultar cursor mientras dure la
    // transferencia.
    if (ota)
    {
        put(rows[0], 0, 20, "ACTUALIZANDO FW");
        snprintf(b, sizeof(b), "OTA: %u%%", networkOTAProgress());
        put(rows[1], 0, 20, b);
        put(rows[2], 0, 20, "HORNO BLOQUEADO");
        put(rows[3], 0, 20, "NO DESCONECTAR");
        writeChanges(rows);
        updateCursor(false, false, 0, 0);
        return;
    }

    if (finishView)
    {
        largeFinish::draw(rows);
        writeChanges(rows);
        updateCursor(false, false, 0, 0);
        return;
    }

    if (readingView)
    {
        largeTemperature::draw(s.actual, rows);
        if (s.program.combined())
            snprintf(b, sizeof(b), "P%02u %c%02u/%02u %02uC %02uh",
                     (unsigned)(uint8_t)(s.program.selected + 1),
                     'A' + (int)s.program.steps[s.program.index].slot,
                     (unsigned)(uint8_t)(s.program.index + 1), (unsigned)(uint8_t)s.program.count,
                     (unsigned)(uint8_t)s.temp, (unsigned)(uint8_t)s.hours);
        else
            snprintf(b, sizeof(b), "MAN Obj%02dC %02dh", s.temp, s.hours);
        put(rows[2], 0, 19, b);
        rows[2][19] = networkAP() ? 'A' : networkConnected() ? (char)WIFI_CONNECTED_CHAR : '-';
        char label[5], time[6], clock[6];
        formatCycleTime(s.timeView,
                        s.program.combined() && s.program.index + 1 < s.program.count
                            ? Phase::Preheat : s.phase,
                        (uint32_t)s.hours * 3600000u, s.elapsedMs, s.rtcOK, s.rtcStamp, label, time);
        label[3] = 0;
        put(rows[3], 0, 3, label);
        put(rows[3], 4, 5, time);
        put(rows[3], 10, 4, s.phase == Phase::Running ? "MANT"
                           : !s.program.combined() ? "CAL"
                           : s.program.wait == 2 ? "BAJA" : "SUBE");
        formatClock(s.rtcOK ? s.rtcStamp : 0, clock);
        put(rows[3], 20 - strlen(clock), strlen(clock), clock);
        writeChanges(rows);
        updateCursor(false, false, 0, 0);
        return;
    }

    // Pantalla principal: los campos editables y las lecturas tienen posiciones independientes.
    if (page == Main)
    {
        if (s.program.combined() && focus < 2)
            focus = 2;
        for (int i = 0; i < 4; i++)
            put(rows[i], 0, 20, mainTemplate[i]);
        number(rows[0], mainFields[0], s.tune == TuneState::Running ? (int)s.tuneTarget
                                              : editing && focus == 0 ? draft : s.temp);
        number(rows[1], mainFields[1], editing && focus == 1 ? draft : s.hours);
        if (s.sensorOK)
            snprintf(b, sizeof(b), (s.actual < -9.9f || s.actual >= 99.95f) ? "%4.0f" : "%4.1f",
                     s.actual);
        else
            snprintf(b, sizeof(b), " ERR");
        put(rows[0], 5, 4, b);
        if (s.program.combined() && s.tune != TuneState::Running)
        {
            char actual[8];
            if (s.sensorOK)
                snprintf(actual, sizeof(actual),
                         (s.actual < -9.9f || s.actual >= 99.95f) ? "%4.0f" : "%4.1f", s.actual);
            else
                snprintf(actual, sizeof(actual), " ERR");
            snprintf(b, sizeof(b), "Real%sC %c%02lu/%02lu %02dC", actual,
                     'A' + (int)s.program.steps[s.program.index].slot,
                     (unsigned long)s.program.index + 1, (unsigned long)s.program.count, s.temp);
            put(rows[0], 0, 20, b);
        }
        if (s.program.combined() && active(s.phase))
            snprintf(b, sizeof(b), "[P%02ld]", (long)s.program.selected + 1);
        else
            snprintf(b, sizeof(b), "[PRG]");
        put(rows[2], 13, 5, b);
        char timeLabel[5], timeValue[6];
        formatCycleTime(
            s.timeView,
            s.program.combined() && s.program.index + 1 < s.program.count ? Phase::Preheat
                                                                          : s.phase,
            (uint32_t)s.hours * 3600000u, s.elapsedMs, s.rtcOK, s.rtcStamp, timeLabel, timeValue);
        timeLabel[3] = 0;  // Sin dos puntos; conservar F+N para dias siguientes.
        put(rows[1], 0, 3, timeLabel);
        put(rows[1], 5, 5, timeValue);
        if (s.tune == TuneState::Running)
        {
            snprintf(b, sizeof(b), "AUTOTUNE %02lu:%02lu", (unsigned long)(s.tuneElapsed / 60000),
                     (unsigned long)(s.tuneElapsed / 1000 % 60));
            put(rows[1], 0, 20, b);
        }
        put(rows[2], 0, 8, s.sensorObserving || (s.phase == Phase::SensorFault && !s.cooling)
                               ? "[ESPERE]"
                           : active(s.phase) || s.cooling || s.tune == TuneState::Running ? "[PARAR ]"
                           : fault(s.phase) ? "[RESET ]" : "[INICIO]");
        rows[2][19] = networkAP() ? 'A' : networkConnected() ? (char)WIFI_CONNECTED_CHAR : '-';
        // Reservar la esquina para el reloj sin ocultar fallas ni REVISANDO.
        const char* state = mainState(s);
        if (s.program.combined() && !active(s.phase) && !fault(s.phase) &&
            s.tune != TuneState::Running)
        {
            snprintf(b, sizeof(b), "P%02ld %s", (long)s.program.selected + 1, state);
            put(rows[3], 0, 14, b);
        }
        else
            put(rows[3], 0, 14, state);
        char clock[6];
        formatClock(s.rtcOK ? s.rtcStamp : 0, clock);
        put(rows[3], 20 - strlen(clock), strlen(clock), clock);
        selected = mainFields[focus];
    }
    else if (page == Wifi)
    {
        const bool portal = networkAP();
        const uint32_t ip = networkStationIP();
        // Al cerrarse el portal, volver al foco neutro para evitar reabrirlo
        // accidentalmente con la siguiente pulsacion.
        if (wifiWasAP && !portal)
            focus = 1;
        wifiWasAP = portal;
        if (portal)
        {
            put(rows[0], 0, 20, "WIFI: CONFIGURANDO");
            put(rows[1], 0, 20, "AP: Horno-Setup");
            put(rows[2], 0, 20, "IP: 192.168.4.1");
            put(rows[3], 0, 20, "[Cerrar AP] [Volver]");
        }
        else
        {
            put(rows[0], 0, 20, "WIFI: ESTADO");
            put(rows[1], 0, 20, ip ? "Red: CONECTADO" : "Red: SIN CONEXION");
            if (ip)
            {
                snprintf(b, sizeof(b), "IP: %u.%u.%u.%u", (unsigned)(ip >> 24),
                         (unsigned)((ip >> 16) & 255), (unsigned)((ip >> 8) & 255),
                         (unsigned)(ip & 255));
                put(rows[2], 0, 20, b);
            }
            else
                put(rows[2], 0, 20, "IP: --");
            put(rows[3], 0, 20, "[Config.]   [Volver]");
        }
        selected = wifiFields[focus];
    }
    else if (page == Config)
    {
        put(rows[0], 1, 19, s.rtcPresent ? "Reloj RTC" : "Reloj (sin RTC)");
        put(rows[1], 1, 12, "WiFi");
        put(rows[2], 1, 12, "PID-Autotune");
        put(rows[3], 1, 12, "Tiempo");
        snprintf(b, sizeof(b), "v%s", cfg::VERSION);
        put(rows[1], 20 - strlen(b), strlen(b), b);
        put(rows[2], 15, 5, "Ayuda");
        put(rows[3], 14, 6, "Volver");
        selected = configFields[focus];
    }
    else if (page == TimeMode)
    {
        put(rows[0], 0, 20, "Transcurrido");
        put(rows[1], 0, 20, "Cuenta regresiva");
        put(rows[2], 0, 20, "Hora de finalizacion");
        put(rows[3], 0, 8, "[Volver]");
        selected = timeModeFields[focus];
    }
    else if (page == Clock)
    {
        ClockFields shown = clockDraft;
        if (editing)
        {
            clockField(shown, focus) = draft;
            clampClockDay(shown);
        }
        put(rows[0], 0, 20, "RELOJ (24 HORAS)");
        snprintf(b, sizeof(b), "Fecha:%02d/%02d/%04d", shown.day, shown.month, shown.year);
        put(rows[1], 0, 20, b);
        snprintf(b, sizeof(b), "Hora:%02d:%02d", shown.hour, shown.minute);
        put(rows[2], 0, 20, b);
        put(rows[3], 0, 20, "[Guardar]   [Volver]");
        selected = clockFields[focus];
    }
    else if (page == HelpPrograms || page == HelpConfig)
    {
        const auto* lines = page == HelpPrograms ? PROGRAM_HELP : CONFIG_HELP;
        for (unsigned row = 0; row < 4; ++row)
            put(rows[row], 0, 20, lines[helpOffset + row]);
    }
    else if (page == SlotEdit)
    {
        snprintf(b, sizeof(b), "SUBPROGRAMA %c", 'A' + (int)slotId);
        put(rows[0], 0, 20, b);
        snprintf(b, sizeof(b), "Temperatura: %02luC",
                 (unsigned long)(editing && focus == 0 ? draft : slotDraft.temp));
        put(rows[1], 1, 19, b);
        snprintf(b, sizeof(b), "Horas:       %02luh",
                 (unsigned long)(editing && focus == 1 ? draft : slotDraft.hours));
        put(rows[2], 1, 19, b);
        if (focus == 4)
            put(rows[3], 0, 8, "[Borrar]");
        else
            put(rows[3], 0, 20, "[Guardar]   [Volver]");
        selected = focus < 2 ? Field{(uint8_t)(focus + 1), 14, 2}
                             : Field{3, (uint8_t)(focus == 3 ? 12 : 0), 8};
    }
    else if (page == Outcome)
    {
        put(rows[0], 0, 20, "OPERACION RECHAZADA");
        put(rows[1], 0, 20, rejectText(error));
        put(rows[3], 0, 8, "[Volver]");
        selected = {3, 0, 8};
    }
    else if (page == TuneConfirm)
    {
        snprintf(b, sizeof(b), "AUTOTUNE A %02dC?", tuneTarget);
        put(rows[0], 0, 20, b);
        put(rows[1], 0, 20, "Sin horas; max 45min");
        put(rows[2], 0, 20, "Calor y ventilacion");
        put(rows[3], 0, 4, "[No]");
        put(rows[3], 14, 4, "[Si]");
        selected = {3, (uint8_t)(focus ? 14 : 0), 4};
    }
    else if (page == ControlInfo)
    {
        const auto& calibration = s.tune == TuneState::Ready ? s.tuneResult : s.control;
        put(rows[0], 0, 20, s.tune == TuneState::None && s.control.calibrated()
                                ? "CONTROL CALIBRADO" : tuneName(s.tune));
        if (calibration.calibrated())
        {
            auto preview = calibration;
            preview.mode = controlDraftMode;
            snprintf(b, sizeof(b), "%s Kp %.2f", controlName(preview.mode), preview.kp());
            put(rows[1], 0, 20, b);
            snprintf(b, sizeof(b), "Ti %.0fs Td %.1fs", preview.ti(), preview.td());
            put(rows[2], 0, 20, b);
        }
        else
            put(rows[1], 0, 20, "SIN CALIBRACION");
        snprintf(b, sizeof(b), "SSR %.0f%% %luC 2s", s.power, (unsigned long)calibration.temperature);
        put(rows[3], 0, 20, b);
    }
    else if (page >= Mode && page != SlotDelete && page != ProgramDelete)
    {
        const int n = count(s, lib);
        focus = constrain(focus, 0, n - 1);
        const bool title = page == ProgramDetail || page == ProgramReview || page == ProgramPicker;
        const int available = title ? 3 : 4;
        const int first = focus >= available ? focus - available + 1 : 0;
        if (title)
        {
            if (page == ProgramPicker)
                snprintf(b, sizeof(b), "%s",
                         active(s.phase) ? "CICLO EN MARCHA"
                         : fault(s.phase) ? "HORNO BLOQUEADO"
                         : pickerPrograms(s, lib) ? "ELEGIR PROGRAMA" : "SIN PROGRAMAS");
            else
            {
                const auto& p = lib.programs[programId];
                formatProgramLabel(b, sizeof(b), programId, p.name, p.count, 20);
            }
            put(rows[0], 0, 20, b);
        }
        for (int i = 0; i < available && first + i < n; ++i)
        {
            itemText(first + i, s, lib, b);
            put(rows[i + (title ? 1 : 0)], 1, 19, b);
        }
        selected = {(uint8_t)(focus - first + (title ? 1 : 0)), 0, 19};
    }
    else
    {
        put(rows[0], 0, 20,
            page == SlotDelete || page == ProgramDelete ? "BORRAR GUARDADO?"
            : page == StopConfirm                       ? "DETENER EL HORNO?"
                                                        : "RECONOCER ERROR?");
        put(rows[1], 0, 20,
            page == SlotDelete || page == ProgramDelete ? "Se vacia la posicion"
            : page == StopConfirm                       ? "Se cancela el ciclo"
            : s.phase == Phase::SystemFault             ? "Queda PARADO si OK"
            : s.sensorOK                                ? "Sensor OK. Sin calor"
                                                        : "Sensor sin lectura");
        put(rows[2], 0, 20, "[No]          [Si]");
        selected = confirmFields[focus];
    }
    // Indicador fijo de foco: reemplazar el separador o corchete inicial
    // sin desplazar los valores. En edicion, el bloque parpadea sobre el digito.
    int markerCol = selected.col;
    if (page == ControlMenu && editing)
    {
        markerCol = 0;
        selected.col = 16;
    }
    if (page == Main)
    {
        if (focus < 2)
            markerCol = selected.col - 1;  // Obj / Dur.
    }
    else if ((page == Clock && focus < 5) || (page == SlotEdit && focus < 2))
        markerCol = selected.col - 1;
    if (page != TimeMode && page != HelpPrograms && page != HelpConfig && page != ControlInfo)
        rows[selected.row][markerCol] = '>';

    writeChanges(rows);
    // El nombre de finalizacion ocupa 20 columnas: subrayar, sin tapar letras.
    updateCursor(page == TimeMode, editing, selected.col, selected.row);
}
