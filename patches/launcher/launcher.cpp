#include <windows.h>
#include <detours/detours.h>
#include <filesystem>
#include <format>
#include <string_view>
#include <system_error>

#include "bundle.h"

namespace fs = std::filesystem;

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR args, int)
{
    const bool check = std::wstring_view(args) == L"--check-bundle";
    const auto fail = [check](LPCWSTR message) {
        if (!check) MessageBoxW(nullptr, message, L"WoH CHS", MB_ICONERROR);
        return 1;
    };
    try {
        wchar_t self[MAX_PATH]{};
        if (GetModuleFileNameW(nullptr, self, MAX_PATH) >= MAX_PATH || !*self)
            return fail(L"无法定位游戏目录。");
        const auto dir = fs::path(self).parent_path();
        if (!SetCurrentDirectoryW(dir.c_str()) || !fs::is_regular_file(dir / L"WoH_data.dll") ||
            !fs::is_regular_file(dir / L"steam_appid.txt"))
            return fail(L"请将补丁完整解压到游戏目录，保留 WoH_data.dll 和 steam_appid.txt。");

        const auto game = dir / L"WoH.runtime.exe";
        RuntimeFile runtime(game);
        if (check) return 0;

        auto command = std::format(L"\"{}\" {}", game.wstring(), args);
        STARTUPINFOW si{sizeof(si)};
        PROCESS_INFORMATION pi{};
        SetEnvironmentVariableW(L"KDEBUG", L"1");
        if (!DetourCreateProcessWithDllExW(game.c_str(), command.data(), nullptr, nullptr,
                FALSE, CREATE_DEFAULT_ERROR_MODE, nullptr, dir.c_str(), &si, &pi, "WoH_data.dll", nullptr))
            return fail(std::format(L"无法启动游戏，错误码 {}。", GetLastError()).c_str());

        CloseHandle(pi.hThread);
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD result = 1;
        GetExitCodeProcess(pi.hProcess, &result);
        CloseHandle(pi.hProcess);
        return static_cast<int>(result);
    } catch (const std::system_error& error) {
        if (error.code().value() == ERROR_FILE_EXISTS)
            return fail(L"游戏可能已在运行。确认游戏已关闭后，请移走残留的 WoH.runtime.exe 再试。");
        return fail(std::format(L"请确认游戏目录可写，错误码 {}。", error.code().value()).c_str());
    } catch (const std::exception&) {
        return fail(L"游戏主程序校验失败，请重新解压完整补丁。");
    }
}
