#include <windows.h>
#include <detours/detours.h>
#include <filesystem>
#include <string>
#include <format>

namespace fs = std::filesystem;

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR args, int)
{
    wchar_t self[MAX_PATH]{};
    if (GetModuleFileNameW(nullptr, self, MAX_PATH) >= MAX_PATH || !*self)
        return 1;
    const auto dir = fs::path(self).parent_path();
    if (!SetCurrentDirectoryW(dir.c_str()) || !fs::is_regular_file(dir / L"WoH_data.dll")) {
        MessageBoxW(nullptr, L"请将 WoH_data.dll 放在启动器旁。", L"WoH CHS", MB_ICONERROR);
        return 1;
    }

    // Also support installations with the old launcher named WoH.exe.
    const auto game = dir / (fs::path(self).filename() == L"WoH.exe" ? L"WoH.steam.exe" : L"WoH.exe");
    if (!fs::is_regular_file(game) || fs::equivalent(self, game)) {
        MessageBoxW(nullptr, game.c_str(), L"找不到游戏主程序", MB_ICONERROR);
        return 1;
    }
    auto command = std::format(L"\"{}\" {}", game.wstring(), args);
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    SetEnvironmentVariableW(L"KDEBUG", L"1");
    if (!DetourCreateProcessWithDllExW(game.c_str(), command.data(), nullptr, nullptr,
            FALSE, CREATE_DEFAULT_ERROR_MODE, nullptr, dir.c_str(), &si, &pi, "WoH_data.dll", nullptr)) {
        auto message = std::format(L"无法启动游戏，错误码 {}。", GetLastError());
        MessageBoxW(nullptr, message.c_str(), L"WoH CHS", MB_ICONERROR);
        return 1;
    }
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD result = 1;
    GetExitCodeProcess(pi.hProcess, &result);
    CloseHandle(pi.hProcess);
    return static_cast<int>(result);
}
