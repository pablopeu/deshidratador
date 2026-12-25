#pragma once
#include <Arduino.h>  // https://github.com/espressif/arduino-esp32
#include "OvenNetwork.h"
#include "RtcClock.h"

class Display
{
   public:
    void begin();
    enum class Recovery { Idle, InProgress, Completed, Failed };
    void requestRecovery();
    Recovery serviceRecovery();
    bool recovering() const { return recoveryStep != 0; }
    // Diagnostico en RAM desde el arranque: transmisiones fallidas y resincronizaciones hechas.
    uint32_t busErrors() const { return errorCount; }
    uint32_t recoveries() const { return recoveryCount; }
    void rotate(int d, const Snapshot& s, const ProgramLibrary* library = nullptr);
    void press(const Snapshot& s, const ProgramLibrary* library = nullptr);
    void render(const Snapshot& s, const ProgramLibrary* library = nullptr);
    bool read(Action& a, int& value);
    bool read(LocalCommand& command);
    void result(bool ok, RejectReason reason);

   private:
    enum Page
    {
        Main,
        Wifi,
        StopConfirm,
        FaultConfirm,
        Clock,
        Config,
        TimeMode,
        Mode,
        ProgramPicker,
        Slots,
        SlotEdit,
        Programs,
        ProgramDetail,
        ProgramEdit,
        StepActions,
        LetterPicker,
        ProgramReview,
        SlotDelete,
        ProgramDelete,
        HelpPrograms,
        HelpConfig,
        Execution,
        Outcome,
        ControlMenu,
        ControlModes,
        TuneConfirm,
        ControlInfo
    };
    Page page = Main;
    int focus = 0, draft = 0, origin = 3;
    ClockFields clockDraft;
    ControlMode controlDraftMode = ControlMode::Hysteresis;
    int tuneTarget = 60;
    bool editing = false, pending = false;
    Action action = Action::Status;
    int value = 0;
    uint32_t interacted = 0, lastDraw = 0;
    bool force = true, wifiWasAP = false;
    bool readingView = false, observedActive = false;
    bool finishPending = false, finishView = false;
    Phase previousPhase = Phase::Idle;
    uint32_t readingSince = 0;
    unsigned slotId = 0, programId = 0, stepIndex = 0, letterOperation = 0, helpOffset = 0;
    ProgramSlot slotDraft;
    ProgramDefinition programDraft;
    uint32_t draftRevision = 0;
    bool slotExisted = false, awaiting = false;
    LocalCommand local;
    Page destination = Main, errorBack = Main;
    int destinationFocus = 0, errorFocus = 0;
    RejectReason error = RejectReason::None;
    char previous[4][21]{};
    bool cursorVisible = false, cursorBlink = false;
    int cursorRow = -1, cursorCol = -1;
    uint8_t recoveryStep = 0;
    uint32_t recoveryAt = 0;
    uint16_t recoveryStartDelay = 5;
    uint32_t errorCount = 0, recoveryCount = 0;
    bool finishTransmission();
    bool writeCommand(uint8_t command);
    void writeChanges(char (&rows)[4][21]);
    void updateCursor(bool visible, bool blink, int col, int row);
    void observeFinish(const Snapshot& s);
    int count(const Snapshot& s, const ProgramLibrary& library) const;
    int letterAt(int index, const ProgramLibrary& library) const;
    int programAt(int index, const ProgramLibrary& library) const;
    int pickerPrograms(const Snapshot& s, const ProgramLibrary& library) const;
    void openProgramPicker(const Snapshot& s, const ProgramLibrary& library);
    void itemText(int index, const Snapshot& s, const ProgramLibrary& library,
                  char (&out)[40]) const;
    void queueLocal(Action a, int v, Page next, int f);
    void reject(RejectReason reason);
    Page reviewBack = ProgramDetail;
    void emit(Action a, int v = 0)
    {
        pending = true;
        action = a;
        value = v;
        local = LocalCommand{};
        local.action = a;
        local.value = v;
    }
    void navigate(Page p, int f = 0)
    {
        page = p;
        focus = f;
        editing = false;
        force = true;
    }
};
