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
        if (reserved(text))
            return false;
        // Si un menu o un atajo reemplazan un borrador con cambios, se avisa que se pierde.
        char discarded[120]{};
        const bool hadDraft = draftNotice(library, discarded, sizeof(discarded));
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
            notice(out, hadDraft, discarded);
            stage = SlotPick;
            out.keys = RecipeKeys::Letters;
            for (unsigned i = 0; i < SLOT_COUNT; ++i)
                if (library.slots[i].defined())
                    out.append("%c: %lu C, %lu h\n", 'A' + i, (unsigned long)library.slots[i].temp,
                               (unsigned long)library.slots[i].hours);
                else
                    out.append("%c: vacio\n", 'A' + i);
            out.append("%s", expected());
        }
        else if (recipeEqual(text, "/programas") || recipeEqual(text, "Programas"))
        {
            notice(out, hadDraft, discarded);
            stage = ProgramPick;
            out.keys = RecipeKeys::Programs;
            for (unsigned i = 0; i < PROGRAM_COUNT; ++i)
            {
                char label[40];
                const auto& p = library.programs[i];
                formatProgramLabel(label, sizeof(label), i, p.name, p.count, 39);
                out.append("%s\n", label);
            }
            out.append("%s", expected());
        }
        else if (*text == '/')
        {
            char* rest = text;
            const char* verb = recipeToken(rest);
            if (recipeEqual(verb, "/manual"))
            {
                if (recipeToken(rest))
                    return invalid(text, out, RecipeKeys::Main, "Formato: /manual, sin datos extra.");
                notice(out, hadDraft, discarded);
                pending = LocalCommand{};
                pending.action = Action::SelectManual;
                emit(out, "Modo manual seleccionado. Para arrancar, envia /iniciar o pulsa Iniciar.");
            }
            else if (recipeEqual(verb, "/sub") || recipeEqual(verb, "/programa") ||
                     recipeEqual(verb, "/nombre") || recipeEqual(verb, "/usar") ||
                     recipeEqual(verb, "/borrar"))
            {
                notice(out, hadDraft, discarded);
                stage = Idle;
                const bool sub = recipeEqual(verb, "/sub");
                const bool erase = recipeEqual(verb, "/borrar");
                const bool use = recipeEqual(verb, "/usar");
                const bool name = recipeEqual(verb, "/nombre");
                const char* usage =
                    sub     ? "Formato: /sub A 60 8 (letra A-J, temperatura 20-80, horas 1-99)."
                    : erase ? "Formato: /borrar A o /borrar P01."
                    : use   ? "Formato: /usar P01, sin datos extra."
                    : name  ? "Formato: /nombre P01 NOMBRE (- quita el nombre)."
                            : "Formato: /programa P01 A-B-A-C (letras A-J separadas por guion).";
                const char* id = recipeToken(rest);
                const int letter = recipeLetter(id), program = recipeProgram(id);
                pending = LocalCommand{};
                pending.revision = library.revision;
                pending.value = program;
                if (sub)
                {
                    unsigned temp = 0, hours = 0;
                    const char* t = recipeToken(rest);
                    const char* h = recipeToken(rest);
                    if (letter < 0 || !recipeNumber(t, 20, 80, temp) ||
                        !recipeNumber(h, 1, 99, hours) || recipeToken(rest))
                        return invalid(text, out, RecipeKeys::Main, "%s", usage);
                    pending.action = Action::SaveSlot;
                    pending.value = letter;
                    pending.slot = {temp, hours};
                    confirm(out, library);
                }
                else if (erase)
                {
                    if ((program < 0 && letter < 0) || recipeToken(rest))
                        return invalid(text, out, RecipeKeys::Main, "%s", usage);
                    pending.action = program >= 0 ? Action::DeleteProgram : Action::DeleteSlot;
                    pending.value = program >= 0 ? program : letter;
                    confirm(out, library);
                }
                else
                {
                    if (program < 0)
                        return invalid(text, out, RecipeKeys::Main, "%s", usage);
                    pending.program = library.programs[program];
                    if (use)
                    {
                        if (recipeToken(rest))
                            return invalid(text, out, RecipeKeys::Main, "%s", usage);
                        selectProgram(out, program, library);
                    }
                    else if (name)
                    {
                        while (*rest == ' ')
                            ++rest;
                        if (!setName(rest))
                            return invalid(text, out, RecipeKeys::Main, "%s", usage);
                        confirm(out, library);
                    }
                    else
                    {
                        if (!recipeSequence(rest, library, pending.program))
                            return invalid(text, out, RecipeKeys::Main, "%s", usage);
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
            notice(out, hadDraft, discarded);
            out.append(
                "La edicion vencio tras 5 minutos. Volve a Subprogramas o Programas; no se guardo "
                "nada.");
        }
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
                return invalid(text, out, RecipeKeys::Letters);
            pending = LocalCommand{};
            pending.action = Action::SaveSlot;
            pending.value = letter;
            pending.revision = library.revision;
            stage = SlotTemperature;
            out.keys = RecipeKeys::Temperature;
            out.append("Subprograma %c. %s", 'A' + letter, expected());
        }
        else if (stage == SlotTemperature || stage == SlotHours)
        {
            unsigned number = 0;
            const bool temp = stage == SlotTemperature;
            if (!recipeNumber(text, temp ? 20 : 1, temp ? 80 : 99, number))
                return invalid(text, out, temp ? RecipeKeys::Temperature : RecipeKeys::Hours);
            if (temp)
            {
                pending.slot.temp = number;
                stage = SlotHours;
                out.keys = RecipeKeys::Hours;
                out.append("Subprograma %c. %s", 'A' + pending.value, expected());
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
                return invalid(text, out, RecipeKeys::Programs);
            pending = LocalCommand{};
            pending.value = id;
            pending.revision = library.revision;
            pending.program = library.programs[id];
            stage = ProgramMenu;
            out.keys = RecipeKeys::Actions;
            describe(out, library);
            out.append("%s", expected());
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
                out.append("%s", expected());
            }
            else if (recipeEqual(text, "Seleccionar"))
            {
                pending.action = Action::SelectProgram;
                selectProgram(out, pending.value, library);
            }
            else if (recipeEqual(text, "Borrar"))
            {
                pending.action = Action::DeleteProgram;
                confirm(out, library);
            }
            else
                return invalid(text, out, RecipeKeys::Actions);
        }
        else if (stage == Name)
        {
            if (!setName(text))
                return invalid(text, out, RecipeKeys::Cancel,
                               "El nombre tiene que tener al menos una letra o numero.");
            confirm(out, library);
        }
        else if (stage == Steps)
        {
            if (recipeEqual(text, "Revisar"))
            {
                if (!pending.program.count)
                    return invalid(text, out, RecipeKeys::Steps, "P%02d no tiene pasos para guardar.",
                                   pending.value + 1);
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
                    if (!library.slots[letter].defined())
                        return invalid(text, out, RecipeKeys::Steps,
                                       "La letra %c no tiene subprograma guardado; creala en "
                                       "Subprogramas.",
                                       'A' + letter);
                    if (pending.program.count == PROGRAM_STEPS)
                        return invalid(text, out, RecipeKeys::Steps,
                                       "Ya hay 20 pasos, el maximo; quita alguno con Quitar ultimo o "
                                       "envia una secuencia mas corta.");
                    pending.program.slots[pending.program.count++] = letter;
                }
                else if (!recipeSequence(text, library, pending.program))
                    return invalid(text, out, RecipeKeys::Steps);
                steps(out, library);
            }
        }
        else if (stage == Confirm)
        {
            if (recipeEqual(text, "Guardar"))
                saved(out);
            else if (recipeEqual(text, "Revisar"))
                confirm(out, library);  // Repeticion del teclado anterior: misma confirmacion.
            else
                return invalid(text, out, RecipeKeys::Confirm);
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

    // Textos del teclado principal que siempre atiende el parser general, tambien en borrador.
    static bool reserved(const char* text)
    {
        return recipeEqual(text, "Estado") || recipeEqual(text, "Detener") ||
               recipeEqual(text, "Ayuda") || recipeEqual(text, "Temp +1") ||
               recipeEqual(text, "Temp -1") || recipeEqual(text, "Temp +5") ||
               recipeEqual(text, "Temp -5") || recipeEqual(text, "Horas +1") ||
               recipeEqual(text, "Horas -1");
    }
    // Respuestas que acepta la etapa actual: encabeza cada pedido y cada rechazo.
    const char* expected() const
    {
        switch (stage)
        {
            case SlotPick:
                return "Responde con una letra de A a J para crear o editar un subprograma.";
            case SlotTemperature:
                return "Responde con la temperatura: un numero entero de 20 a 80 C.";
            case SlotHours:
                return "Responde con la duracion: un numero entero de 1 a 99 horas.";
            case ProgramPick:
                return "Responde con un programa de P01 a P10 para ver, editar, nombrar o "
                       "seleccionar.";
            case ProgramMenu:
                return "Responde con una opcion: Editar pasos, Nombre, Seleccionar o Borrar. "
                       "Ninguna inicia el ciclo.";
            case Name:
                return "Responde con el nombre: hasta 8 letras o numeros (se pasa a mayusculas); un "
                       "guion (-) lo quita.";
            case Steps:
                return "Responde con una letra de A a J, Quitar ultimo, una secuencia como A-B-A-C, "
                       "o Revisar para ver y guardar.";
            case Confirm:
                return "Responde Guardar para confirmar o Cancelar para descartar. No inicia el "
                       "ciclo.";
            default:
                return "";
        }
    }
    // Rechazo util: repite lo recibido, el motivo si lo hay y las respuestas aceptadas.
    bool invalid(const char* text, RecipeOutput& out, RecipeKeys keys = RecipeKeys::Main,
                 const char* detail = nullptr, ...)
    {
        out.keys = keys;
        out.append("No entendi");
        if (text && *text)
        {
            char echo[25]{};
            size_t n = 0;
            for (; text[n] && n < 23; ++n)
            {
                const uint8_t c = (uint8_t)text[n];
                echo[n] = c >= 32 && c < 127 ? (char)c : '?';
            }
            if (text[n])
                echo[n - 1] = 0;  // Recorte sin alargar el mensaje.
            out.append(" \"%s\"", echo);
        }
        out.append(".");
        if (detail)
        {
            va_list args;
            va_start(args, detail);
            char message[200];
            vsnprintf(message, sizeof(message), detail, args);
            va_end(args);
            out.append(" %s", message);
        }
        const char* hint = expected();
        out.append(" %s", *hint ? hint : "/cancelar sale.");
        return true;
    }
    // Borrador con cambios sin guardar, si lo hay: se avisa cuando otro menu o atajo lo reemplaza.
    bool draftNotice(const ProgramLibrary& library, char* out, size_t size) const
    {
        if (stage == Idle)
            return false;
        if (pending.action == Action::SaveSlot && pending.slot.defined())
        {
            snprintf(out, size,
                     "Se descarto el borrador del subprograma %c: %lu C, %lu h sin guardar.",
                     'A' + pending.value, (unsigned long)pending.slot.temp,
                     (unsigned long)pending.slot.hours);
            return true;
        }
        if (pending.action == Action::SaveProgram && pending.value >= 0 &&
            (unsigned)pending.value < PROGRAM_COUNT)
        {
            const auto& savedProgram = library.programs[pending.value];
            const auto& draft = pending.program;
            const unsigned common =
                draft.count < savedProgram.count ? draft.count : savedProgram.count;
            if (draft.count != savedProgram.count ||
                strcmp(draft.name, savedProgram.name) != 0 ||
                memcmp(draft.slots, savedProgram.slots, common * sizeof(draft.slots[0])) != 0)
            {
                snprintf(out, size, "Se descarto el borrador de P%02d: %lu pasos sin guardar.",
                         pending.value + 1, (unsigned long)draft.count);
                return true;
            }
        }
        if (pending.action == Action::RenameProgram && pending.value >= 0 &&
            (unsigned)pending.value < PROGRAM_COUNT &&
            strcmp(pending.program.name, library.programs[pending.value].name) != 0)
        {
            if (*pending.program.name)
                snprintf(out, size, "Se descarto el nombre en preparacion de P%02d: '%s'.",
                         pending.value + 1, pending.program.name);
            else
                snprintf(out, size, "Se descarto quitar el nombre de P%02d.", pending.value + 1);
            return true;
        }
        return false;
    }
    static void notice(RecipeOutput& out, bool hadDraft, const char* text)
    {
        if (hadDraft)
            out.append("%s\n", text);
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
        out.keys = RecipeKeys::Main;  // Tras ejecutar, el chat vuelve al teclado principal.
        out.append("%s", message);
        stage = Idle;
    }
    bool selectProgram(RecipeOutput& out, int program, const ProgramLibrary& library)
    {
        const auto& p = library.programs[program];
        if (!p.count)
        {
            out.keys = RecipeKeys::Programs;
            out.append("P%02d no tiene pasos; no se puede seleccionar. Editalo en Programas > "
                       "Editar pasos o con /programa P%02d A-B-C.",
                       program + 1, program + 1);
            return true;
        }
        pending.action = Action::SelectProgram;
        char label[32], message[120];
        if (*p.name)
            snprintf(label, sizeof(label), "P%02d %s", program + 1, p.name);
        else
            snprintf(label, sizeof(label), "P%02d", program + 1);
        snprintf(message, sizeof(message),
                 "%s seleccionado. Para arrancar, envia /iniciar o pulsa Iniciar.", label);
        emit(out, message);
        return true;
    }
    void saved(RecipeOutput& out)
    {
        char message[160];
        if (pending.action == Action::SaveSlot)
        {
            snprintf(message, sizeof(message),
                     "Subprograma %c guardado y verificado: %lu C, %lu h. No inicia el ciclo.",
                     'A' + pending.value, (unsigned long)pending.slot.temp,
                     (unsigned long)pending.slot.hours);
            emit(out, message);
        }
        else if (pending.action == Action::RenameProgram)
        {
            if (*pending.program.name)
                snprintf(message, sizeof(message),
                         "Nombre de P%02d guardado y verificado: '%s'.", pending.value + 1,
                         pending.program.name);
            else
                snprintf(message, sizeof(message), "Nombre de P%02d quitado y verificado.",
                         pending.value + 1);
            emit(out, message);
        }
        else if (pending.action == Action::DeleteSlot)
        {
            snprintf(message, sizeof(message), "Subprograma %c borrado y verificado.",
                     'A' + pending.value);
            emit(out, message);
        }
        else if (pending.action == Action::DeleteProgram)
        {
            snprintf(message, sizeof(message), "P%02d borrado y verificado.", pending.value + 1);
            emit(out, message);
        }
        else
        {
            snprintf(message, sizeof(message),
                     "P%02d guardado y verificado: %lu pasos. No inicia el ciclo. Para usarlo, "
                     "envia /usar P%02d y despues /iniciar.",
                     pending.value + 1, (unsigned long)pending.program.count, pending.value + 1);
            emit(out, message);
        }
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
        out.append("%s", expected());
    }
    void confirm(RecipeOutput& out, const ProgramLibrary& library)
    {
        stage = Confirm;
        out.keys = RecipeKeys::Confirm;
        if (pending.action == Action::SaveSlot)
            out.append("Vas a guardar el subprograma %c: %lu C, %lu h.\n", 'A' + pending.value,
                       (unsigned long)pending.slot.temp, (unsigned long)pending.slot.hours);
        else if (pending.action == Action::RenameProgram)
        {
            if (*pending.program.name)
                out.append("Vas a guardar el nombre de P%02d: '%s'.\n", pending.value + 1,
                           pending.program.name);
            else
                out.append("Vas a quitar el nombre de P%02d.\n", pending.value + 1);
        }
        else if (pending.action == Action::DeleteSlot)
            out.append("Vas a borrar el subprograma %c. No se permite si algun programa lo usa.\n",
                       'A' + pending.value);
        else if (pending.action == Action::DeleteProgram)
            out.append("Vas a borrar P%02d. No se permite si es el programa seleccionado.\n",
                       pending.value + 1);
        else
        {
            out.append("Vas a guardar este programa:\n");
            describe(out, library);
        }
        out.append("%s", expected());
    }
};
