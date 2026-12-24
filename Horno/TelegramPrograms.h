#pragma once
#include "OvenNetwork.h"
#include <stdarg.h>  // Biblioteca estandar C++
#include <stdlib.h>  // Biblioteca estandar C++

inline bool recipeEqual(const char* a, const char* b)
{
    while (*a && *b)
    {
        unsigned x = (uint8_t)*a++, y = (uint8_t)*b++;
        if (x >= 'a' && x <= 'z')
            x -= 32;
        if (y >= 'a' && y <= 'z')
            y -= 32;
        if (x != y)
            return false;
    }
    return !*a && !*b;
}
inline char* recipeToken(char*& p)
{
    while (*p == ' ' || *p == '\t')
        ++p;
    if (!*p)
        return nullptr;
    char* start = p;
    while (*p && *p != ' ' && *p != '\t')
        ++p;
    if (*p)
        *p++ = 0;
    return start;
}
inline bool recipeNumber(const char* text, unsigned low, unsigned high, unsigned& value)
{
    if (!text || !*text || strlen(text) > 3)
        return false;
    unsigned n = 0;
    for (const char* p = text; *p; ++p)
    {
        if (*p < '0' || *p > '9')
            return false;
        n = n * 10 + *p - '0';
    }
    if (n < low || n > high)
        return false;
    value = n;
    return true;
}
inline int recipeProgram(const char* text)
{
    if (!text)
        return -1;
    if (*text == 'P' || *text == 'p')
        ++text;
    unsigned id = 0;
    return recipeNumber(text, 1, PROGRAM_COUNT, id) ? (int)id - 1 : -1;
}
inline int recipeLetter(const char* text)
{
    if (!text || !*text || text[1])
        return -1;
    char ch = *text;
    if (ch >= 'a' && ch <= 'j')
        ch -= 32;
    return ch >= 'A' && ch <= 'J' ? ch - 'A' : -1;
}
inline bool recipeSequence(const char* text, const ProgramLibrary& library, ProgramDefinition& out)
{
    ProgramDefinition candidate;
    memcpy(candidate.name, out.name, sizeof(candidate.name));
    const char* p = text;
    while (*p == ' ')
        ++p;
    while (*p)
    {
        char letter[] = {*p++, 0};
        const int id = recipeLetter(letter);
        if (id < 0 || !library.slots[id].defined() || candidate.count == PROGRAM_STEPS)
            return false;
        candidate.slots[candidate.count++] = id;
        bool spaces = false;
        while (*p == ' ')
        {
            ++p;
            spaces = true;
        }
        if (!*p)
            break;
        if (*p == '-' || *p == ',')
        {
            ++p;
            while (*p == ' ')
                ++p;
            if (!*p)
                return false;
        }
        else if (!spaces)
            return false;
    }
    if (!candidate.count)
        return false;
    out = candidate;
    return true;
}

enum class RecipeKeys
{
    Main,
    Letters,
    Programs,
    Temperature,
    Hours,
    Steps,
    Actions,
    Confirm,
    Cancel
};
inline const char* recipeKeyboard(RecipeKeys keys)
{
    switch (keys)
    {
        case RecipeKeys::Letters:
            return "{\"keyboard\":[[\"A\",\"B\",\"C\",\"D\",\"E\"],[\"F\",\"G\",\"H\",\"I\",\"J\"],"
                   "[\"Estado\",\"Detener\"],[\"Cancelar\"]],\"resize_keyboard\":true}";
        case RecipeKeys::Programs:
            return "{\"keyboard\":[[\"P01\",\"P02\",\"P03\",\"P04\",\"P05\"],[\"P06\",\"P07\","
                   "\"P08\",\"P09\",\"P10\"],[\"Estado\",\"Detener\"],[\"Cancelar\"]],\"resize_"
                   "keyboard\":true}";
        case RecipeKeys::Temperature:
            return "{\"keyboard\":[[\"20\",\"30\",\"40\",\"50\"],[\"60\",\"70\",\"80\"],["
                   "\"Estado\",\"Detener\"],[\"Cancelar\"]],\"resize_keyboard\":true}";
        case RecipeKeys::Hours:
            return "{\"keyboard\":[[\"1\",\"2\",\"3\",\"4\"],[\"6\",\"8\",\"12\",\"24\"],["
                   "\"Estado\",\"Detener\"],[\"Cancelar\"]],\"resize_keyboard\":true}";
        case RecipeKeys::Steps:
            return "{\"keyboard\":[[\"A\",\"B\",\"C\",\"D\",\"E\"],[\"F\",\"G\",\"H\",\"I\",\"J\"],"
                   "[\"Quitar "
                   "ultimo\",\"Revisar\"],[\"Estado\",\"Detener\"],[\"Cancelar\"]],\"resize_"
                   "keyboard\":true}";
        case RecipeKeys::Actions:
            return "{\"keyboard\":[[\"Editar "
                   "pasos\",\"Nombre\"],[\"Seleccionar\",\"Borrar\"],[\"Estado\",\"Detener\"],["
                   "\"Cancelar\"]],\"resize_keyboard\":true}";
        case RecipeKeys::Confirm:
            return "{\"keyboard\":[[\"Guardar\",\"Cancelar\"],[\"Estado\",\"Detener\"]],\"resize_"
                   "keyboard\":true}";
        case RecipeKeys::Cancel:
            return "{\"keyboard\":[[\"Cancelar\"],[\"Estado\",\"Detener\"]],\"resize_keyboard\":"
                   "true}";
        default:
            return nullptr;
    }
}
struct RecipeOutput
{
    char text[2048]{};
    RecipeKeys keys = RecipeKeys::Main;
    bool emit = false;
    LocalCommand command{};
    void append(const char* format, ...)
    {
        const size_t used = strlen(text);
        va_list args;
        va_start(args, format);
        vsnprintf(text + used, sizeof(text) - used, format, args);
        va_end(args);
    }
};

// Sesion exclusiva del usuario ya autorizado. Nunca accede a Oven, NVS, LCD ni GPIO.
class TelegramPrograms
{
   public:
    bool active() const
    {
        return stage != Idle;
    }
    void reset()
    {
        stage = Idle;
        pending = LocalCommand{};
    }
    bool consume(const char* input, const ProgramLibrary& library, uint32_t now, RecipeOutput& out)
    {
        out = RecipeOutput{};
        if (!input || strlen(input) > 512)
            return false;
        char buffer[513];
        memcpy(buffer, input, strlen(input) + 1);
        char* text = buffer;
        while (*text == ' ' || *text == '\t')
            ++text;
        size_t length = strlen(text);
        while (length && (text[length - 1] == ' ' || text[length - 1] == '\t'))
            text[--length] = 0;
        if (recipeEqual(text, "Estado") || recipeEqual(text, "Detener") ||
            recipeEqual(text, "Ayuda") || recipeEqual(text, "Temp +1") ||
            recipeEqual(text, "Temp -1") || recipeEqual(text, "Temp +5") ||
            recipeEqual(text, "Temp -5") || recipeEqual(text, "Horas +1") ||
            recipeEqual(text, "Horas -1"))
            return false;
        const bool expired = stage != Idle && now - touched >= 300000u;
        if (expired)
            stage = Idle;
        else if (stage != Idle)
            touched = now;
        if (recipeEqual(text, "/cancelar") || recipeEqual(text, "Cancelar"))
        {
            stage = Idle;
            out.append("Edicion cancelada. No se guardaron cambios.");
            return true;
        }
        if (recipeEqual(text, "/subprogramas") || recipeEqual(text, "Subprogramas"))
        {
            stage = SlotPick;
            out.keys = RecipeKeys::Letters;
            for (unsigned i = 0; i < SLOT_COUNT; ++i)
                if (library.slots[i].defined())
                    out.append("%c: %lu C, %lu h\n", 'A' + i, (unsigned long)library.slots[i].temp,
                               (unsigned long)library.slots[i].hours);
                else
                    out.append("%c: vacio\n", 'A' + i);
            out.append("Elegi una letra para crear o editar.");
        }
        else if (recipeEqual(text, "/programas") || recipeEqual(text, "Programas"))
        {
            stage = ProgramPick;
            out.keys = RecipeKeys::Programs;
            for (unsigned i = 0; i < PROGRAM_COUNT; ++i)
            {
                char label[40];
                const auto& p = library.programs[i];
                formatProgramLabel(label, sizeof(label), i, p.name, p.count, 39);
                out.append("%s\n", label);
            }
            out.append("Elegi un programa para ver, editar, nombrar o seleccionar.");
        }
        else if (*text == '/')
        {
            char* rest = text;
            const char* verb = recipeToken(rest);
            if (recipeEqual(verb, "/manual"))
            {
                if (recipeToken(rest))
                    return invalid(out);
                pending = LocalCommand{};
                pending.action = Action::SelectManual;
                emit(out, "Modo manual seleccionado. INICIO se pide aparte.");
            }
            else if (recipeEqual(verb, "/sub") || recipeEqual(verb, "/programa") ||
                     recipeEqual(verb, "/nombre") || recipeEqual(verb, "/usar") ||
                     recipeEqual(verb, "/borrar"))
            {
                stage = Idle;
                const char* id = recipeToken(rest);
                const int letter = recipeLetter(id), program = recipeProgram(id);
                pending = LocalCommand{};
                pending.revision = library.revision;
                pending.value = program;
                if (recipeEqual(verb, "/sub"))
                {
                    unsigned temp = 0, hours = 0;
                    const char* t = recipeToken(rest);
                    const char* h = recipeToken(rest);
                    if (letter < 0 || !recipeNumber(t, 20, 80, temp) ||
                        !recipeNumber(h, 1, 99, hours) || recipeToken(rest))
                        return invalid(out);
                    pending.action = Action::SaveSlot;
                    pending.value = letter;
                    pending.slot = {temp, hours};
                    confirm(out, library);
                }
                else if (recipeEqual(verb, "/borrar"))
                {
                    if ((program < 0 && letter < 0) || recipeToken(rest))
                        return invalid(out);
                    pending.action = program >= 0 ? Action::DeleteProgram : Action::DeleteSlot;
                    pending.value = program >= 0 ? program : letter;
                    confirm(out, library);
                }
                else
                {
                    if (program < 0)
                        return invalid(out);
                    pending.program = library.programs[program];
                    if (recipeEqual(verb, "/usar"))
                    {
                        if (recipeToken(rest))
                            return invalid(out);
                        pending.action = Action::SelectProgram;
                        emit(out, "Programa seleccionado. INICIO se pide aparte.");
                    }
                    else if (recipeEqual(verb, "/nombre"))
                    {
                        while (*rest == ' ')
                            ++rest;
                        if (!setName(rest))
                            return invalid(out);
                        confirm(out, library);
                    }
                    else
                    {
                        if (!recipeSequence(rest, library, pending.program))
                            return invalid(out);
                        pending.action = Action::SaveProgram;
                        confirm(out, library);
                    }
                }
            }
            else
                return false;
        }
        else if (stage == Idle)
        {
            if (!expired)
                return false;
            out.append(
                "La edicion vencio tras 5 minutos. Volve a Subprogramas o Programas; no se guardo "
                "nada.");
        }
        else if (recipeEqual(text, "Estado") || recipeEqual(text, "Detener") ||
                 recipeEqual(text, "Ayuda") || recipeEqual(text, "Temp +1") ||
                 recipeEqual(text, "Temp -1") || recipeEqual(text, "Temp +5") ||
                 recipeEqual(text, "Temp -5") || recipeEqual(text, "Horas +1") ||
                 recipeEqual(text, "Horas -1"))
            return false;
        else if (stage != SlotPick && stage != ProgramPick && pending.revision != library.revision)
        {
            stage = Idle;
            out.append(
                "La biblioteca cambio. Volve a Subprogramas o Programas y revisa los valores; no "
                "se guardo el borrador.");
        }
        else if (stage == SlotPick)
        {
            const int letter = recipeLetter(text);
            if (letter < 0)
                return invalid(out, RecipeKeys::Letters);
            pending = LocalCommand{};
            pending.action = Action::SaveSlot;
            pending.value = letter;
            pending.revision = library.revision;
            stage = SlotTemperature;
            out.keys = RecipeKeys::Temperature;
            out.append("Subprograma %c. Escribi temperatura de 20 a 80 C, en grados enteros.",
                       'A' + letter);
        }
        else if (stage == SlotTemperature || stage == SlotHours)
        {
            unsigned number = 0;
            const bool temp = stage == SlotTemperature;
            if (!recipeNumber(text, temp ? 20 : 1, temp ? 80 : 99, number))
                return invalid(out, temp ? RecipeKeys::Temperature : RecipeKeys::Hours);
            if (temp)
            {
                pending.slot.temp = number;
                stage = SlotHours;
                out.keys = RecipeKeys::Hours;
                out.append("Duracion de %c: escribi horas enteras de 1 a 99.", 'A' + pending.value);
            }
            else
            {
                pending.slot.hours = number;
                confirm(out, library);
            }
        }
        else if (stage == ProgramPick)
        {
            const int id = recipeProgram(text);
            if (id < 0)
                return invalid(out, RecipeKeys::Programs);
            pending = LocalCommand{};
            pending.value = id;
            pending.revision = library.revision;
            pending.program = library.programs[id];
            stage = ProgramMenu;
            out.keys = RecipeKeys::Actions;
            describe(out, library);
            out.append("Editar pasos, Nombre, Seleccionar o Borrar. Guardar nunca inicia.");
        }
        else if (stage == ProgramMenu)
        {
            if (recipeEqual(text, "Editar pasos"))
            {
                stage = Steps;
                pending.action = Action::SaveProgram;
                steps(out, library);
            }
            else if (recipeEqual(text, "Nombre"))
            {
                stage = Name;
                out.keys = RecipeKeys::Cancel;
                out.append(
                    "Escribi el nombre. Se adapta a ASCII MAYUSCULA y hasta 8 caracteres; '-' "
                    "quita el nombre. Se muestra antes de guardar.");
            }
            else if (recipeEqual(text, "Seleccionar"))
            {
                pending.action = Action::SelectProgram;
                emit(out, "Programa seleccionado. INICIO se pide aparte.");
            }
            else if (recipeEqual(text, "Borrar"))
            {
                pending.action = Action::DeleteProgram;
                confirm(out, library);
            }
            else
                return invalid(out, RecipeKeys::Actions);
        }
        else if (stage == Name)
        {
            if (!setName(text))
                return invalid(out, RecipeKeys::Cancel);
            confirm(out, library);
        }
        else if (stage == Steps)
        {
            if (recipeEqual(text, "Revisar"))
            {
                if (!pending.program.count)
                    return invalid(out, RecipeKeys::Steps);
                confirm(out, library);
            }
            else
            {
                const int letter = recipeLetter(text);
                if (recipeEqual(text, "Quitar ultimo"))
                {
                    if (pending.program.count)
                        pending.program.slots[--pending.program.count] = 0;
                }
                else if (letter >= 0)
                {
                    if (!library.slots[letter].defined() || pending.program.count == PROGRAM_STEPS)
                        return invalid(out, RecipeKeys::Steps);
                    pending.program.slots[pending.program.count++] = letter;
                }
                else if (!recipeSequence(text, library, pending.program))
                    return invalid(out, RecipeKeys::Steps);
                steps(out, library);
            }
        }
        else if (stage == Confirm)
        {
            if (!recipeEqual(text, "Guardar"))
                return invalid(out, RecipeKeys::Confirm);
            emit(out, "Cambio guardado y verificado. El ciclo no se inicia.");
        }
        touched = now;
        return true;
    }

   private:
    enum Stage
    {
        Idle,
        SlotPick,
        SlotTemperature,
        SlotHours,
        ProgramPick,
        ProgramMenu,
        Steps,
        Name,
        Confirm
    };
    Stage stage = Idle;
    uint32_t touched = 0;
    LocalCommand pending;
    bool invalid(RecipeOutput& out, RecipeKeys keys = RecipeKeys::Main)
    {
        out.keys = keys;
        out.append(
            "Dato invalido. Letras A-J guardadas; programas P01-P10; C 20-80; horas 1-99; maximo "
            "20 pasos. Nombre: letras/numeros, hasta 8 caracteres. /cancelar sale.");
        return true;
    }
    bool setName(const char* text)
    {
        pending.action = Action::RenameProgram;
        if (recipeEqual(text, "-"))
            memset(pending.program.name, 0, sizeof(pending.program.name));
        else
        {
            sanitizeProgramName(text, pending.program.name);
            if (!*pending.program.name)
                return false;
        }
        return true;
    }
    void emit(RecipeOutput& out, const char* message)
    {
        out.emit = true;
        out.command = pending;
        out.append("%s", message);
        stage = Idle;
    }
    void describe(RecipeOutput& out, const ProgramLibrary& library)
    {
        out.append("P%02d %s: %lu pasos\n", pending.value + 1, pending.program.name,
                   (unsigned long)pending.program.count);
        unsigned total = 0;
        for (unsigned i = 0; i < pending.program.count; ++i)
        {
            const unsigned id = pending.program.slots[i];
            const auto& slot = library.slots[id];
            out.append("%02u: %c, %lu C, %lu h\n", i + 1, 'A' + id, (unsigned long)slot.temp,
                       (unsigned long)slot.hours);
            total += slot.hours;
        }
        out.append("Total: %u h de mantenimiento + esperas termicas.\n", total);
    }
    void steps(RecipeOutput& out, const ProgramLibrary& library)
    {
        out.keys = RecipeKeys::Steps;
        describe(out, library);
        out.append(
            "Toca letras para agregar, Quitar ultimo para borrar, o envia una secuencia completa "
            "(A-B-A-C) para reemplazar. Revisar permite guardar.");
    }
    void confirm(RecipeOutput& out, const ProgramLibrary& library)
    {
        stage = Confirm;
        out.keys = RecipeKeys::Confirm;
        if (pending.action == Action::SaveSlot)
            out.append("Guardar %c: %lu C, %lu h?\n", 'A' + pending.value,
                       (unsigned long)pending.slot.temp, (unsigned long)pending.slot.hours);
        else if (pending.action == Action::RenameProgram)
            out.append("Guardar nombre P%02d: '%s'?\n", pending.value + 1, pending.program.name);
        else if (pending.action == Action::DeleteSlot)
            out.append("BORRAR subprograma %c? No se permite si un programa lo usa.\n",
                       'A' + pending.value);
        else if (pending.action == Action::DeleteProgram)
            out.append("BORRAR P%02d? No se permite si esta seleccionado.\n", pending.value + 1);
        else
            describe(out, library);
        out.append(
            "Guardar confirma; Cancelar descarta. No inicia el ciclo. Si hubo otros cambios, se "
            "pedira revisar de nuevo.");
    }
};
