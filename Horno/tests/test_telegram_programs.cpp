#include "../TelegramPrograms.h"
#include "../ProgramEdits.h"
#include "../ProgramStorage.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

struct Memory
{
    std::map<std::string, std::vector<uint8_t>> data;
    int mode = 0;
    unsigned writes = 0;
    bool isKey(const char* key)
    {
        return data.count(key);
    }
    size_t getBytesLength(const char* key)
    {
        return data[key].size();
    }
    size_t getBytes(const char* key, void* out, size_t size)
    {
        if (data[key].size() != size)
            return 0;
        memcpy(out, data[key].data(), size);
        // Solo corromper relectura de la nueva biblioteca.
        if (mode == 3 && !strcmp(key, LIBRARY_KEY))
            ((uint8_t*)out)[0] ^= 1;
        return size;
    }
    size_t putBytes(const char* key, const void* in, size_t size)
    {
        ++writes;
        if (mode == 1)
            return 0;
        if (mode == 4)
            return size;
        if (mode == 2)
            --size;
        const auto* b = (const uint8_t*)in;
        data[key] = {b, b + size};
        return size;
    }
};
ProgramLibrary example()
{
    ProgramLibrary lib;
    lib.revision = 7;
    lib.slots[0] = {80, 2};
    lib.slots[1] = {50, 3};
    lib.slots[2] = {60, 4};
    lib.programs[0].count = 4;
    const uint32_t ids[] = {0, 1, 0, 2};
    memcpy(lib.programs[0].slots, ids, sizeof(ids));
    return lib;
}
void seedV1(Memory& memory, const ProgramLibrary& lib)
{
    // Formato publicado en 1.6.0/1.6.1: 235 palabras LE, sin nombres ni padding.
    uint8_t bytes[940]{};
    unsigned o = 0;
    for (auto word : {0x484C4201u, 1u, 940u, lib.revision})
        binaryPut(bytes, o, word);
    for (const auto& s : lib.slots)
    {
        binaryPut(bytes, o, s.temp);
        binaryPut(bytes, o, s.hours);
    }
    for (const auto& p : lib.programs)
    {
        binaryPut(bytes, o, p.count);
        for (auto slot : p.slots)
            binaryPut(bytes, o, slot);
    }
    binaryPut(bytes, o, binaryHash(bytes, 936));
    assert(o == sizeof(bytes));
    memory.data[LEGACY_LIBRARY_KEY] = {bytes, bytes + sizeof(bytes)};
}
struct Chat
{
    TelegramPrograms dialog;
    ProgramLibrary lib = example();
    RecipeOutput out;
    uint32_t now = 1000;
    bool say(const char* text)
    {
        now += 100;
        return dialog.consume(text, lib, now, out);
    }
    void save()
    {
        assert(say("Guardar") && out.emit);
        ProgramLibrary next;
        RejectReason reason;
        assert(prepareLibraryEdit(out.command, lib, -1, next, reason));
        lib = next;
    }
};
int main()
{
    {
        struct Named
        {
            char before[8];
            char name[9];
            char after[8];
        } n;
        memset(&n, 0x55, sizeof(n));
        sanitizeProgramName("  PiñáS 🥝 / []%\nsecas muy largas", n.name);
        assert(!strcmp(n.name, "PINAS SE") && validProgramName(n.name));
        for (unsigned char c : n.before)
            assert(c == 0x55);
        for (unsigned char c : n.after)
            assert(c == 0x55);
        for (const char* input :
             {"ABCDEFGH", "ABCDEFGHIJK", "éÉñÑüÜáÁ", "\xC3", "\xF0\x9F\x98\x80", "\x1B\x01"})
        {
            sanitizeProgramName(input, n.name);
            assert(strlen(n.name) <= 8 && validProgramName(n.name));
        }
        memset(n.name, 'A', sizeof(n.name));
        assert(!validProgramName(n.name));
        memset(n.name, 0, sizeof(n.name));
        n.name[1] = 'A';
        assert(!validProgramName(n.name));
        puts(
            "PASS program names: eight ASCII chars, accents, malformed UTF-8, controls and buffer "
            "guards");
    }
    {
        auto lib = example();
        Memory memory;
        seedV1(memory, lib);
        const auto legacy = memory.data[LEGACY_LIBRARY_KEY];
        ProgramLibrary loaded;
        assert(loadLibrary(memory, loaded) && memory.writes == 1);
        assert(loaded.revision == 7 && loaded.programs[0].count == 4 && !*loaded.programs[0].name);
        assert(loaded.slots[0].temp == 80 && loaded.programs[0].slots[3] == 2);
        assert(memory.data[LEGACY_LIBRARY_KEY] == legacy);
        assert(loadLibrary(memory, loaded) && memory.writes == 1);
        sanitizeProgramName("MANZANAS", loaded.programs[0].name);
        assert(writeLibrary(memory, loaded));
        assert(loadLibrary(memory, loaded) && !strcmp(loaded.programs[0].name, "MANZANAS"));
        memory.data[LIBRARY_KEY].clear();
        assert(!loadLibrary(memory, loaded) && validLibrary(loaded) && !loaded.programs[0].count);
        memory.data.erase(LIBRARY_KEY);
        memory.data[LEGACY_LIBRARY_KEY].clear();
        assert(!loadLibrary(memory, loaded));
        for (int mode = 1; mode <= 4; ++mode)
        {
            Memory interrupted;
            seedV1(interrupted, lib);
            interrupted.mode = mode;
            assert(!loadLibrary(interrupted, loaded));
            assert(interrupted.data[LEGACY_LIBRARY_KEY] == legacy);
            if (interrupted.isKey(LIBRARY_KEY))
            {
                interrupted.mode = 0;
                // Una escritura completa con relectura fallida puede ser valida al reiniciar.
                const bool valid = loadLibrary(interrupted, loaded);
                assert(valid == (mode == 3));
            }
        }
        puts(
            "PASS library-v1 migration: verified v2, identity/revision, names, idempotence, "
            "corruption and interruption");
    }
    {
        Chat c;
        assert(c.say("Subprogramas") && !c.out.emit);
        assert(c.say("D"));
        assert(c.say("33"));
        assert(c.say("8"));
        assert(!c.out.emit && c.lib.slots[3].temp == 0);
        c.save();
        assert(c.lib.slots[3].temp == 33 && c.lib.slots[3].hours == 8);
        assert(c.say("/sub E 80 99"));
        assert(!c.out.emit);
        c.save();
        assert(c.lib.slots[4].hours == 99);
        assert(c.say("/sub A 80 2 extra") && !c.out.emit);
        assert(!c.say("Guardar") && !c.out.emit);
        assert(c.say("/sub A 19 8") && !c.out.emit);
        assert(c.say("/sub A 60 100") && !c.out.emit);
        assert(c.say("/cancelar"));
        puts(
            "PASS guided and direct subprogram creation: validation, explicit save and "
            "invalid-command atomicity");
    }
    {
        Chat c;
        assert(c.say("Programas"));
        assert(c.say("P02"));
        assert(c.say("Editar pasos"));
        for (const char* s : {"A", "B", "A", "C"})
            assert(c.say(s) && !c.out.emit);
        assert(c.say("Revisar") && !c.out.emit);
        c.save();
        assert(c.lib.programs[1].count == 4 && c.lib.programs[1].slots[3] == 2);
        assert(c.say("/nombre P02 Piñas secas"));
        assert(strstr(c.out.text, "PINAS SE"));
        c.save();
        assert(!strcmp(c.lib.programs[1].name, "PINAS SE"));
        assert(c.say("/programa P02 C-A-B"));
        c.save();
        assert(c.lib.programs[1].count == 3 && !strcmp(c.lib.programs[1].name, "PINAS SE"));
        assert(c.say("/usar P02") && c.out.emit && c.out.command.action == Action::SelectProgram);
        assert(c.say("/manual") && c.out.emit && c.out.command.action == Action::SelectManual);
        assert(c.say("/nombre P02 -"));
        c.save();
        assert(!*c.lib.programs[1].name);
        assert(c.say("/nombre P02 🍏") && !c.out.emit);
        assert(!c.say("Guardar"));
        assert(c.say("Programas"));
        assert(c.say("P02"));
        assert(c.say("Nombre"));
        assert(c.say("Iniciar") && !c.out.emit);
        c.save();
        assert(!strcmp(c.lib.programs[1].name, "INICIAR"));
        puts(
            "PASS guided sequence, direct replacement, names normalized/removed and selection "
            "without start");
    }
    {
        Chat c;
        for (const char* s : {"A--B", "A-", "AB", "J", "", "A-P01"})
        {
            ProgramDefinition p = c.lib.programs[0];
            assert(!recipeSequence(s, c.lib, p) && p.count == 4);
        }
        std::string twenty = "A";
        for (int i = 1; i < 20; ++i)
            twenty += "-A";
        ProgramDefinition p;
        assert(recipeSequence(twenty.c_str(), c.lib, p) && p.count == 20);
        twenty += "-A";
        assert(!recipeSequence(twenty.c_str(), c.lib, p) && p.count == 20);
        assert(c.say("/sub D 60 8"));
        c.now += 300000;
        assert(c.say("Guardar") && !c.out.emit);
        assert(c.say("/sub D 60 8"));
        c.now += 300000;
        assert(!c.say("Detener") && !c.out.emit);
        assert(c.say("Guardar") && !c.out.emit);
        c.now = 0xFFFFFF00u;
        assert(c.say("/sub D 60 8"));
        c.now += 1000;
        c.save();
        assert(c.lib.slots[3].temp == 60);
        assert(c.say("Subprogramas"));
        assert(c.say("D"));
        c.now += 299000;
        assert(c.say("dato invalido") && !c.out.emit);
        c.now += 299000;
        assert(c.say("60") && strstr(c.out.text, "duracion") && strstr(c.out.text, "1 a 99"));
        assert(c.say("Cancelar"));
        assert(c.say("/sub D 70 4"));
        // Los botones de temperatura no entran al borrador: los atiende el parser general.
        assert(!c.say("Temp +5") && !c.say("Temp -5") && !c.say("Temp +1") && !c.out.emit);
        c.save();  // El borrador llega intacto hasta Guardar.
        assert(c.lib.slots[3].temp == 70 && c.lib.slots[3].hours == 4);
        assert(c.say("Cancelar") && !c.out.emit);
        assert(!c.say("Guardar"));
        puts(
            "PASS strict sequence parser, twenty-step bound, cancel, timeout, stop priority and "
            "millis rollover");
    }
    {
        Chat c;
        assert(c.say("/sub D 60 8"));
        ++c.lib.revision;
        assert(c.say("Guardar") && !c.out.emit && !c.lib.slots[3].defined());
        LocalCommand command;
        command.action = Action::SaveSlot;
        command.value = 3;
        command.slot = {60, 8};
        command.revision = c.lib.revision - 1;
        ProgramLibrary candidate;
        RejectReason reason;
        assert(!prepareLibraryEdit(command, c.lib, -1, candidate, reason) &&
               reason == RejectReason::Changed);
        command.revision = c.lib.revision;
        command.action = Action::DeleteSlot;
        command.value = 0;
        assert(!prepareLibraryEdit(command, c.lib, -1, candidate, reason) &&
               reason == RejectReason::Used);
        command.action = Action::DeleteProgram;
        assert(!prepareLibraryEdit(command, c.lib, 0, candidate, reason) &&
               reason == RejectReason::Used);
        command.action = Action::Acknowledge;
        assert(!prepareLibraryEdit(command, c.lib, -1, candidate, reason));
        for (Action a : {Action::Acknowledge, Action::SetClock, Action::SetTimeView,
                         Action::PortalOn, Action::PortalOff, (Action)255})
            assert(!remoteActionAllowed(a));
        for (Action a : {Action::SaveSlot, Action::SaveProgram, Action::RenameProgram,
                         Action::SelectProgram, Action::SelectManual})
            assert(remoteActionAllowed(a));
        puts(
            "PASS encoder/Telegram revision conflicts, delete protection and explicit remote "
            "action allowlist");
    }
    {
        Chat c;
        Oven oven;
        assert(oven.selectProgram(c.lib, 0, 0));
        oven.sample(25, 0);
        assert(oven.start(0));
        const auto frozen = oven.program;
        assert(c.say("/nombre P01 FRUTAS"));
        c.save();
        assert(c.say("/sub A 20 1"));
        c.save();
        assert(oven.program.steps[0].temp == frozen.steps[0].temp &&
               oven.program.steps[0].hours == frozen.steps[0].hours && oven.program.index == 0 &&
               oven.phase == Phase::Preheat);
        assert(!oven.selectionCurrent(c.lib));
        LocalCommand edit;
        edit.action = Action::SaveProgram;
        edit.value = 0;
        edit.revision = c.lib.revision;
        edit.program = c.lib.programs[0];
        ProgramLibrary candidate;
        RejectReason reason;
        assert(prepareLibraryEdit(edit, c.lib, 0, candidate, reason));
        assert(!strcmp(candidate.programs[0].name, "FRUTAS"));
        puts(
            "PASS remote library edits preserve active frozen cycle; local sequence edits preserve "
            "Telegram name");
    }
    {
        // Cada pedido del asistente anuncia las respuestas aceptadas y cada rechazo las repite.
        Chat c;
        assert(c.say("/subprogramas") && strstr(c.out.text, "letra de A a J"));
        assert(c.say("D") && strstr(c.out.text, "temperatura") && strstr(c.out.text, "20 a 80"));
        assert(c.say("90") && strstr(c.out.text, "No entendi \"90\".") &&
               strstr(c.out.text, "20 a 80"));
        assert(c.say("60") && strstr(c.out.text, "1 a 99") && strstr(c.out.text, "Subprograma D"));
        assert(c.say("8") && strstr(c.out.text, "Vas a guardar el subprograma D: 60 C, 8 h.") &&
               strstr(c.out.text, "Responde Guardar para confirmar o Cancelar para descartar"));
        // Un texto que no confirma no menciona campos de otras etapas ni cambia el teclado.
        assert(c.say("manzana") && strstr(c.out.text, "No entendi \"manzana\".") &&
               strstr(c.out.text, "Guardar para confirmar") && !strstr(c.out.text, "Nombre") &&
               c.out.keys == RecipeKeys::Confirm);
        c.save();
        assert(strstr(c.out.text, "Subprograma D guardado y verificado: 60 C, 8 h.") &&
               c.out.keys == RecipeKeys::Main && c.lib.slots[3].temp == 60 &&
               c.lib.slots[3].hours == 8);
        assert(!c.say("Guardar"));  // El asistente quedo inactivo tras guardar.

        // Pasos: opciones y estado de la edicion; Revisar dos veces repite la confirmacion.
        assert(c.say("/programas") && strstr(c.out.text, "P01 a P10"));
        assert(c.say("P01") && strstr(c.out.text, "Editar pasos, Nombre, Seleccionar o Borrar"));
        assert(c.say("cualquiera") && strstr(c.out.text, "No entendi \"cualquiera\".") &&
               strstr(c.out.text, "Editar pasos, Nombre, Seleccionar o Borrar"));
        assert(c.say("Editar pasos") && strstr(c.out.text, "Revisar para ver y guardar") &&
               c.out.keys == RecipeKeys::Steps);
        assert(c.say("E") && strstr(c.out.text, "La letra E no tiene subprograma guardado") &&
               strstr(c.out.text, "Revisar para ver y guardar"));
        assert(c.say("A") && strstr(c.out.text, "P01 : 5 pasos"));
        assert(c.say("Revisar") && strstr(c.out.text, "Vas a guardar este programa:") &&
               c.out.keys == RecipeKeys::Confirm);
        assert(c.say("Revisar") && strstr(c.out.text, "Vas a guardar este programa:") &&
               c.out.keys == RecipeKeys::Confirm);  // Doble pulsacion: misma confirmacion.
        assert(c.say("Cancelar") && strstr(c.out.text, "Edicion cancelada"));
        assert(c.lib.programs[0].count == 4);

        // Un programa vacio no se selecciona, y el asistente dice como seguir.
        assert(c.say("/usar P02") && !c.out.emit &&
               strstr(c.out.text, "P02 no tiene pasos; no se puede seleccionar") &&
               strstr(c.out.text, "/programa P02"));
        assert(c.say("/manual") && c.out.emit && strstr(c.out.text, "envia /iniciar") &&
               c.out.keys == RecipeKeys::Main);

        // Un atajo reemplaza el borrador en curso y avisa que se pierde.
        assert(c.say("/sub E 70 4") && !c.out.emit);
        assert(c.say("/nombre P01 FRUTAS") && !strncmp(c.out.text, "Se descarto", 11) &&
               strstr(c.out.text, "subprograma E: 70 C, 4 h sin guardar.") &&
               strstr(c.out.text, "Vas a guardar el nombre de P01: 'FRUTAS'."));
        assert(c.say("/programa P01 A-B") &&
               strstr(c.out.text, "Se descarto el nombre en preparacion de P01: 'FRUTAS'.") &&
               strstr(c.out.text, "Vas a guardar este programa:"));
        assert(c.say("/subprogramas") &&
               strstr(c.out.text, "Se descarto el borrador de P01: 2 pasos sin guardar.") &&
               strstr(c.out.text, "letra de A a J"));
        // Entrar a Editar pasos, salir sin cambios y volver no anuncia un borrador perdido.
        assert(c.say("/programas") && c.say("P01") && c.say("Editar pasos"));
        assert(c.say("/programas") && !strstr(c.out.text, "Se descarto") &&
               strstr(c.out.text, "P01 a P10"));
        assert(c.say("P01") && c.say("Editar pasos") && c.say("Revisar") &&
               strstr(c.out.text, "Vas a guardar este programa:"));
        c.save();
        assert(strstr(c.out.text, "P01 guardado y verificado: 4 pasos.") &&
               c.out.keys == RecipeKeys::Main && c.lib.programs[0].count == 4);

        // Los atajos mal formados explican el formato aceptado.
        assert(c.say("/sub A 99 5") && strstr(c.out.text, "Formato: /sub A 60 8"));
        assert(c.say("/usar") && strstr(c.out.text, "Formato: /usar P01"));
        assert(c.say("/borrar") && strstr(c.out.text, "Formato: /borrar A o /borrar P01."));
        assert(c.say("/programa P01") && strstr(c.out.text, "Formato: /programa P01 A-B-A-C"));
        puts(
            "PASS Telegram wizard prompts list accepted replies, rejections repeat them and "
            "shortcuts announce a discarded draft");
    }
    {
        for (unsigned length = 0; length <= 8; ++length)
            for (unsigned count : {0u, 1u, 20u})
                for (unsigned width : {19u, 20u})
                {
                    char name[9]{}, label[40];
                    memset(name, 'X', length);
                    formatProgramLabel(label, sizeof(label), 9, name, count, width);
                    assert(strlen(label) <= width && strstr(label, name));
                    if (count && length == 8)
                        assert(strstr(label, "p."));
                }
        puts(
            "PASS every program name length and step count fits LCD lists/titles, abbreviating "
            "pasos only when needed");
    }
}
