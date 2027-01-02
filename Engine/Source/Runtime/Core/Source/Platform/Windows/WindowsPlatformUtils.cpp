#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include <commdlg.h>
#include <psapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windows.h>

TEString PlatformUtils::OpenFolder(const char *initialPath)
{
    // Simple Windows Folder Picker using SHBrowseForFolder (Older but works without complex COM setup for now)
    // Or better, use IFileDialog (Vista+) for a modern look as requested

    TEString result = "";

    IFileDialog *pfd;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pfd))))
    {
        DWORD dwOptions;
        if (SUCCEEDED(pfd->GetOptions(&dwOptions)))
        {
            pfd->SetOptions(dwOptions | FOS_PICKFOLDERS);
        }

        // Set initial folder if provided? (Skipping for brevity/complexity)

        if (SUCCEEDED(pfd->Show(NULL)))
        {
            IShellItem *psi;
            if (SUCCEEDED(pfd->GetResult(&psi)))
            {
                PWSTR pszFilePath;
                if (SUCCEEDED(psi->GetDisplayName(SIGDN_FILESYSPATH, &pszFilePath)))
                {
                    result = TEString(pszFilePath);
                    CoTaskMemFree(pszFilePath);
                }
                psi->Release();
            }
        }
        pfd->Release();
    }

    return result;
}

TEString PlatformUtils::OpenFile(const char *filter)
{
    OPENFILENAMEA ofn;
    CHAR szFile[260] = {0};
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL; // glfwGetWin32Window... need access to window handle ideally
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = filter;
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameA(&ofn) == TRUE)
    {
        return TEString(ofn.lpstrFile);
    }
    return TEString();
}

TEString PlatformUtils::SaveFile(const char *filter)
{
    OPENFILENAMEA ofn;
    CHAR szFile[260] = {0};
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = filter;
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;

    if (GetSaveFileNameA(&ofn) == TRUE)
    {
        return TEString(ofn.lpstrFile);
    }
    return TEString();
}

bool PlatformUtils::RegisterFileAssociation(const TEString &extension, const TEString &appName, const TEString &appPath,
                                            const TEString &description)
{
    HKEY hKey;

    // 1. Create the extension key pointing to the app name (HKCU for user-level)
    TEString extKey = extension;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, ("Software\\Classes\\" + extKey).c_str(), 0, NULL, REG_OPTION_NON_VOLATILE,
                        KEY_WRITE, NULL, &hKey, NULL) == ERROR_SUCCESS)
    {
        RegSetValueExA(hKey, NULL, 0, REG_SZ, (const BYTE *)appName.c_str(), (DWORD)appName.size() + 1);
        RegCloseKey(hKey);
    }
    else
        return false;

    // 2. Create the app name key and its description
    if (RegCreateKeyExA(HKEY_CURRENT_USER, ("Software\\Classes\\" + appName).c_str(), 0, NULL, REG_OPTION_NON_VOLATILE,
                        KEY_WRITE, NULL, &hKey, NULL) == ERROR_SUCCESS)
    {
        RegSetValueExA(hKey, NULL, 0, REG_SZ, (const BYTE *)description.c_str(), (DWORD)description.size() + 1);
        RegCloseKey(hKey);
    }
    else
        return false;

    // 3. Create the DefaultIcon key: appPath,0
    TEString iconKeyPath = "Software\\Classes\\" + appName + "\\DefaultIcon";
    if (RegCreateKeyExA(HKEY_CURRENT_USER, iconKeyPath.c_str(), 0, NULL, REG_OPTION_NON_VOLATILE, KEY_WRITE, NULL,
                        &hKey, NULL) == ERROR_SUCCESS)
    {
        TEString iconVal = "\"" + appPath + "\",0";
        RegSetValueExA(hKey, NULL, 0, REG_SZ, (const BYTE *)iconVal.c_str(), (DWORD)iconVal.size() + 1);
        RegCloseKey(hKey);
    }

    // 4. Create the command key: appPath "%1"
    TEString commandKeyPath = "Software\\Classes\\" + appName + "\\shell\\open\\command";
    if (RegCreateKeyExA(HKEY_CURRENT_USER, commandKeyPath.c_str(), 0, NULL, REG_OPTION_NON_VOLATILE, KEY_WRITE, NULL,
                        &hKey, NULL) == ERROR_SUCCESS)
    {
        TEString command = "\"" + appPath + "\" \"%1\"";
        RegSetValueExA(hKey, NULL, 0, REG_SZ, (const BYTE *)command.c_str(), (DWORD)command.size() + 1);
        RegCloseKey(hKey);
    }
    else
        return false;

    // Notify shell of changes
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);

    return true;
}

bool PlatformUtils::IsFileAssociationRegistered(const TEString &extension, const TEString &appPath)
{
    HKEY hKey;
    TEFixedArray<char, 1024> buffer{};
    DWORD bufferSize = TECast<DWORD>(buffer.Num());

    // Check which app is associated with the extension
    TEString extKeyPath = "Software\\Classes\\" + extension;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, extKeyPath.c_str(), 0, KEY_READ, &hKey) == ERROR_SUCCESS)
    {
        if (RegQueryValueExA(hKey, NULL, NULL, NULL, (LPBYTE)buffer.Data(), &bufferSize) == ERROR_SUCCESS)
        {
            buffer[buffer.Num() - 1] = '\0';
            TEString appName = buffer.Data();
            RegCloseKey(hKey);

            // Now check if that app's command matches our appPath
            TEString commandKeyPath = "Software\\Classes\\" + appName + "\\shell\\open\\command";
            if (RegOpenKeyExA(HKEY_CURRENT_USER, commandKeyPath.c_str(), 0, KEY_READ, &hKey) == ERROR_SUCCESS)
            {
                bufferSize = TECast<DWORD>(buffer.Num());
                if (RegQueryValueExA(hKey, NULL, NULL, NULL, (LPBYTE)buffer.Data(), &bufferSize) == ERROR_SUCCESS)
                {
                    buffer[buffer.Num() - 1] = '\0';
                    TEString command = buffer.Data();
                    RegCloseKey(hKey);
                    return command.find(appPath) != TEString::npos;
                }
                RegCloseKey(hKey);
            }
        }
        else
        {
            RegCloseKey(hKey);
        }
    }

    return false;
}

TEString PlatformUtils::GetExecutablePath()
{
    TEFixedArray<char, MAX_PATH> buffer{};
    DWORD len = GetModuleFileNameA(NULL, buffer.Data(), TECast<DWORD>(buffer.Num()));
    if (len > 0)
    {
        buffer[len < buffer.Num() ? len : buffer.Num() - 1] = '\0';
        return TEString(buffer.Data());
    }
    return TEString();
}

TEString PlatformUtils::GetApplicationDirectory() { return GetExecutablePath().GetParentPath(); }

TEString PlatformUtils::GetEngineRootDirectory()
{
    static TEString s_EngineRoot = "";
    if (!s_EngineRoot.IsEmpty())
        return s_EngineRoot;

    auto isValidEngineRoot = [](const TEString &dir) -> bool
    {
        return TEFileSystem::Exists(dir / "Premake5.lua") || TEFileSystem::Exists(dir / "Engine" / "Source") ||
               (TEFileSystem::Exists(dir / "Plugins") && TEFileSystem::Exists(dir / "Resources"));
    };

    TEString exeDir = GetExecutablePath().GetParentPath();
    TEString current = exeDir;
    for (int i = 0; i < 8 && !current.IsEmpty(); ++i)
    {
        if (isValidEngineRoot(current))
        {
            s_EngineRoot = current;
            return s_EngineRoot;
        }
        TEString parent = current.GetParentPath();
        if (parent == current)
            break;
        current = parent;
    }

    TEString cwd = TEFileSystem::GetCurrentWorkingDirectory();
    current = cwd;
    for (int i = 0; i < 8 && !current.IsEmpty(); ++i)
    {
        if (isValidEngineRoot(current))
        {
            s_EngineRoot = current;
            return s_EngineRoot;
        }
        TEString parent = current.GetParentPath();
        if (parent == current)
            break;
        current = parent;
    }

    s_EngineRoot = cwd;
    return s_EngineRoot;
}

bool PlatformUtils::LaunchProcess(const TEString &executablePath, const TEString &commandLineArgs,
                                  uint32_t *outProcessId)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));

    TEString fullCommand = "\"" + executablePath + "\" " + commandLineArgs;

    BOOL success = CreateProcessA(NULL, fullCommand.Data(), NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);

    if (success)
    {
        if (outProcessId)
            *outProcessId = (uint32_t)pi.dwProcessId;
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
    }
    return false;
}

bool PlatformUtils::IsProcessRunning(uint32_t processId)
{
    if (processId == 0)
        return false;

    HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!hProcess)
        return false;

    DWORD exitCode = 0;
    if (GetExitCodeProcess(hProcess, &exitCode))
    {
        CloseHandle(hProcess);
        return (exitCode == STILL_ACTIVE);
    }
    CloseHandle(hProcess);
    return false;
}

bool PlatformUtils::KillProcess(uint32_t processId)
{
    if (processId == 0)
        return false;

    HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, processId);
    if (!hProcess)
        return false;

    BOOL result = TerminateProcess(hProcess, 0);
    CloseHandle(hProcess);
    return result == TRUE;
}

bool PlatformUtils::ExecuteProcess(const TEString &command, const TEString &workingDir, int &outExitCode,
                                   TEString &outStdOut, TEString &outStdErr)
{
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;

    HANDLE hStdOutRead = NULL;
    HANDLE hStdOutWrite = NULL;
    HANDLE hStdErrRead = NULL;
    HANDLE hStdErrWrite = NULL;

    if (!CreatePipe(&hStdOutRead, &hStdOutWrite, &sa, 0) || !CreatePipe(&hStdErrRead, &hStdErrWrite, &sa, 0))
    {
        outExitCode = -1;
        outStdErr = "Failed to create process pipes";
        return false;
    }

    SetHandleInformation(hStdOutRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(hStdErrRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.hStdOutput = hStdOutWrite;
    si.hStdError = hStdErrWrite;
    si.dwFlags |= STARTF_USESTDHANDLES;

    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));

    TEString cmdCopy = command;
    const char *dirPtr = workingDir.IsEmpty() ? NULL : workingDir.c_str();

    BOOL success = CreateProcessA(NULL, cmdCopy.Data(), NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, dirPtr, &si, &pi);

    CloseHandle(hStdOutWrite);
    CloseHandle(hStdErrWrite);

    if (!success)
    {
        CloseHandle(hStdOutRead);
        CloseHandle(hStdErrRead);
        outExitCode = -1;
        outStdErr = "Failed to launch process: " + command;
        return false;
    }

    TEArray<uint8_t> readBuf;
    readBuf.Resize(4096);
    DWORD bytesRead = 0;
    while (ReadFile(hStdOutRead, readBuf.Data(), static_cast<DWORD>(readBuf.Num() - 1), &bytesRead, NULL) &&
           bytesRead > 0)
    {
        readBuf[bytesRead] = 0;
        outStdOut.Append(reinterpret_cast<const char *>(readBuf.Data()));
    }

    while (ReadFile(hStdErrRead, readBuf.Data(), static_cast<DWORD>(readBuf.Num() - 1), &bytesRead, NULL) &&
           bytesRead > 0)
    {
        readBuf[bytesRead] = 0;
        outStdErr.Append(reinterpret_cast<const char *>(readBuf.Data()));
    }

    WaitForSingleObject(pi.hProcess, 15000);
    DWORD exitCode = 0;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    outExitCode = static_cast<int>(exitCode);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(hStdOutRead);
    CloseHandle(hStdErrRead);

    return (outExitCode == 0);
}

bool PlatformUtils::RevealInExplorer(const TEString &path)
{
    if (path.IsEmpty())
        return false;

    TEString winPath = path;
    winPath.Replace("/", "\\");

    TEString args;
    if (TEFileSystem::IsDirectory(path))
        args = "\"" + winPath + "\"";
    else
        args = "/select,\"" + winPath + "\"";

    HINSTANCE res = ShellExecuteA(NULL, "open", "explorer.exe", args.c_str(), NULL, SW_SHOWNORMAL);
    return reinterpret_cast<uintptr_t>(res) > 32u;
}

uint64_t PlatformUtils::GetProcessMemoryBytes()
{
    PROCESS_MEMORY_COUNTERS_EX pmc;
    ZeroMemory(&pmc, sizeof(pmc));
    pmc.cb = sizeof(pmc);
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&pmc), sizeof(pmc)))
        return static_cast<uint64_t>(pmc.WorkingSetSize);
    return 0;
}

TEString PlatformUtils::FormatLocalTimeHMS()
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    return TEString::Format("%02u:%02u:%02u", static_cast<unsigned int>(st.wHour),
                            static_cast<unsigned int>(st.wMinute), static_cast<unsigned int>(st.wSecond));
}
