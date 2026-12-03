#pragma once
#include "OvenNetwork.h"

// Validacion comun para encoder y Telegram; solo control escribe la candidata en NVS.
inline bool prepareLibraryEdit(const LocalCommand& c, const ProgramLibrary& library, int selected,
                               ProgramLibrary& candidate, RejectReason& reason)
{
    reason = RejectReason::Invalid;
    if (c.revision != library.revision)
    {
        reason = RejectReason::Changed;
        return false;
    }
    candidate = library;
    if (c.action == Action::SaveSlot || c.action == Action::DeleteSlot)
    {
        if (c.value < 0 || c.value >= (int)SLOT_COUNT)
            return false;
        if (c.action == Action::DeleteSlot && slotUsed(library, c.value))
        {
            reason = RejectReason::Used;
            return false;
        }
        if (c.action == Action::SaveSlot && !validSlot(c.slot, false))
            return false;
        candidate.slots[c.value] = c.action == Action::SaveSlot ? c.slot : ProgramSlot{};
    }
    else if (c.action == Action::SaveProgram || c.action == Action::DeleteProgram ||
             c.action == Action::RenameProgram)
    {
        if (c.value < 0 || c.value >= (int)PROGRAM_COUNT)
            return false;
        if (c.action == Action::DeleteProgram && selected == c.value)
        {
            reason = RejectReason::Used;
            return false;
        }
        if (c.action == Action::RenameProgram)
        {
            if (!validProgramName(c.program.name))
                return false;
            memcpy(candidate.programs[c.value].name, c.program.name, sizeof(c.program.name));
        }
        else
        {
            if (c.action == Action::SaveProgram && !c.program.count)
            {
                reason = RejectReason::EmptyProgram;
                return false;
            }
            if (c.action == Action::SaveProgram && !validDefinition(c.program, library))
                return false;
            candidate.programs[c.value] =
                c.action == Action::SaveProgram ? c.program : ProgramDefinition{};
        }
    }
    else
        return false;
    ++candidate.revision;
    reason = RejectReason::None;
    return validLibrary(candidate);
}
