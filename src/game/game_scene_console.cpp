// The console: ` (the key left of 1) opens it, Enter runs the line, Escape or ` closes it.
// For now it drives the bots: which model they play as, and pausing them.
#include "game/characters.h"
#include "game/game_scene.h"

#include "compiled/warning_off.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cctype>
#include <sstream>
#include "compiled/warning_on.h"

namespace evo
{
namespace
{
constexpr size_t CONSOLE_LINES = 12;
constexpr size_t MAX_LINE = 80;

// Lower case with the spaces taken out, so "Sir Clank" matches "sirclank".
std::string Squash(const std::string &text)
{
    std::string out;
    for (const char c : text)
    {
        if (c != ' ' && c != '_' && c != '-')
        {
            out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
    }
    return out;
}

// A character from a name (shown or internal), a number, or -1 for "random"; -2 if unknown.
int ParseCharacter(const std::string &word)
{
    const std::string name = Squash(word);
    if (name == "random" || name == "mixed" || name == "default" || name == "off")
    {
        return -1;
    }
    static const char *const ALIASES[CHARACTER_COUNT] = {"trooper", "robot", "knight", "alien", "skeleton", "gillian"};
    for (int c = 0; c < CHARACTER_COUNT; ++c)
    {
        if (name == Squash(GetCharacterInfo(static_cast<CharacterId>(c)).name) || name == ALIASES[c] ||
            name == std::to_string(c))
        {
            return c;
        }
    }
    return -2;
}

std::string CharacterList()
{
    std::string list;
    for (int c = 0; c < CHARACTER_COUNT; ++c)
    {
        list += Squash(GetCharacterInfo(static_cast<CharacterId>(c)).name) + ", ";
    }
    return list + "random";
}
} // namespace

void GameScene::ConsolePrint(const std::string &text)
{
    consoleLog.push_back(text);
    while (consoleLog.size() > CONSOLE_LINES)
    {
        consoleLog.pop_front();
    }
}

void GameScene::UpdateConsole()
{
    std::vector<UInt32> keys;
    keys.swap(consoleKeys);
    for (const UInt32 entry : keys)
    {
        const Bool shift = (entry & 0x80000000u) != 0;
        const auto key = static_cast<SDL_Keycode>(entry & 0x7fffffffu);
        if (key == SDLK_GRAVE)
        {
            if (!consoleOpen && IsTypingInUi())
            {
                continue;
            }
            consoleOpen = !consoleOpen;
            consoleLine.clear();
            if (consoleOpen && consoleLog.empty())
            {
                ConsolePrint("Console. Type help for the commands.");
            }
            continue;
        }
        if (!consoleOpen)
        {
            continue;
        }
        if (key == SDLK_ESCAPE)
        {
            consoleOpen = false;
            consoleLine.clear();
            // The same press mustn't open the pause menu too.
            previousEscape = true;
        }
        else if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
        {
            const std::string line = consoleLine;
            consoleLine.clear();
            if (!line.empty())
            {
                ConsolePrint("> " + line);
                RunConsoleCommand(line);
            }
        }
        else if (key == SDLK_BACKSPACE)
        {
            if (!consoleLine.empty())
            {
                consoleLine.pop_back();
            }
        }
        else if (consoleLine.size() < MAX_LINE)
        {
            if (key >= SDLK_A && key <= SDLK_Z)
            {
                consoleLine.push_back(static_cast<char>('a' + (key - SDLK_A)));
            }
            else if (key >= SDLK_0 && key <= SDLK_9)
            {
                consoleLine.push_back(static_cast<char>('0' + (key - SDLK_0)));
            }
            else if (key == SDLK_SPACE)
            {
                consoleLine.push_back(' ');
            }
            else if (key == SDLK_MINUS)
            {
                consoleLine.push_back(shift ? '_' : '-');
            }
        }
    }
}

void GameScene::ApplyBotSwitches()
{
    // Bots only run where the match is hosted; a client's console can't reach them.
    if (session.mode == net::SessionMode::CLIENT)
    {
        return;
    }
    world.botsPaused = botsPaused;
    world.botCharacter = botCharacter;
}

void GameScene::RunConsoleCommand(const std::string &line)
{
    std::istringstream words(line);
    std::string command;
    std::string argument;
    words >> command;
    std::getline(words >> std::ws, argument);
    command = Squash(command);
    const Bool client = session.mode == net::SessionMode::CLIENT;

    if (command == "help")
    {
        ConsolePrint("ai_model <name> - every bot plays as this model: " + CharacterList());
        ConsolePrint("ai_pause [on|off] - freeze the bots in place (no argument toggles)");
        ConsolePrint("clear - wipe the console");
        ConsolePrint("(bot_model and bot_pause work too)");
    }
    else if (command == "clear" || command == "cls")
    {
        consoleLog.clear();
    }
    else if (command == "aimodel" || command == "botmodel")
    {
        if (client)
        {
            ConsolePrint("Only the host can change the bots.");
            return;
        }
        if (argument.empty())
        {
            ConsolePrint(std::string("Bots are playing as ") +
                         (botCharacter < 0 ? std::string("a mix")
                                           : GetCharacterInfo(static_cast<CharacterId>(botCharacter)).name) +
                         ". Pick one of: " + CharacterList());
            return;
        }
        const int picked = ParseCharacter(argument);
        if (picked == -2)
        {
            ConsolePrint("No model called " + argument + ". Try: " + CharacterList());
            return;
        }
        botCharacter = static_cast<Int8>(picked);
        int changed = 0;
        for (int i = 0; i < MAX_PLAYERS; ++i)
        {
            Player &player = world.players[i];
            if (!player.active || player.control != PlayerControl::BOT)
            {
                continue;
            }
            player.character = static_cast<UInt8>(
                picked >= 0 ? static_cast<CharacterId>(picked)
                            : BotCharacter(static_cast<UInt32>(i) * 7919u + static_cast<UInt32>(changed) + 1u));
            ++changed;
        }
        ApplyBotSwitches();
        ConsolePrint(picked < 0 ? "Bots are back to a mix of models (" + std::to_string(changed) + " changed)."
                                : std::string("Bots now play as ") +
                                      GetCharacterInfo(static_cast<CharacterId>(picked)).name + " (" +
                                      std::to_string(changed) + " changed).");
    }
    else if (command == "aipause" || command == "botpause")
    {
        if (client)
        {
            ConsolePrint("Only the host can pause the bots.");
            return;
        }
        const std::string value = Squash(argument);
        if (value.empty())
        {
            botsPaused = !botsPaused;
        }
        else if (value == "on" || value == "1" || value == "true" || value == "yes")
        {
            botsPaused = true;
        }
        else if (value == "off" || value == "0" || value == "false" || value == "no")
        {
            botsPaused = false;
        }
        else
        {
            ConsolePrint("Use ai_pause on, ai_pause off, or just ai_pause to toggle.");
            return;
        }
        ApplyBotSwitches();
        ConsolePrint(botsPaused ? "Bots paused: they stand still and do nothing." : "Bots unpaused.");
    }
    else
    {
        ConsolePrint("Unknown command " + command + ". Type help.");
    }
}
} // namespace evo
