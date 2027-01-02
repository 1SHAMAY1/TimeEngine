#include "PreRequisites.h"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>
#include <cstdio>
#include <cstdlib>

static TEString ExecuteDialogCommand(const TEString &cmd)
{
    TEString result;
    FILE *pipe = popen(cmd.c_str(), "r");
    if (!pipe)
    {
        return result;
    }

    TEArray<uint8_t> chunk;
    chunk.Resize(1024, 0);
    while (fgets(ReinterpretCast<char *>(chunk.GetData()), 1024, pipe) != nullptr)
    {
        result.Append(ReinterpretCast<const char *>(chunk.GetData()));
    }
    pclose(pipe);

    result.TrimEndInline();
    return result;
}

TEString PlatformUtils::OpenFolder(const char *initialPath)
{
    TEString cmd = "zenity --file-selection --directory 2>/dev/null";
    if (initialPath && initialPath[0] != '\0')
    {
        cmd += TEString(" --filename=\"") + initialPath + "\"";
    }

    TEString result = ExecuteDialogCommand(cmd);
    if (result.IsEmpty())
    {
        // Fallback to kdialog if zenity is not installed
        TEString kcmd = "kdialog --getexistingdirectory 2>/dev/null";
        result = ExecuteDialogCommand(kcmd);
    }

    return result;
}

TEString PlatformUtils::OpenFile(const char *filter)
{
    TEString cmd = "zenity --file-selection 2>/dev/null";
    TEString result = ExecuteDialogCommand(cmd);
    if (result.IsEmpty())
    {
        TEString kcmd = "kdialog --getopenfilename . 2>/dev/null";
        result = ExecuteDialogCommand(kcmd);
    }
    return result;
}

TEString PlatformUtils::SaveFile(const char *filter)
{
    TEString cmd = "zenity --file-selection --save --confirm-overwrite 2>/dev/null";
    TEString result = ExecuteDialogCommand(cmd);
    if (result.IsEmpty())
    {
        TEString kcmd = "kdialog --getsavefilename . 2>/dev/null";
        result = ExecuteDialogCommand(kcmd);
    }
    return result;
}

bool PlatformUtils::RegisterFileAssociation(const TEString &extension, const TEString &appName, const TEString &appPath,
                                            const TEString &description)
{
    // On Linux desktop environments, file association is managed via .desktop files and mimeapps.list
    return true;
}

bool PlatformUtils::IsFileAssociationRegistered(const TEString &extension, const TEString &appPath) { return true; }

TEString PlatformUtils::GetExecutablePath()
{
    TEArray<uint8_t> buffer;
    buffer.Resize(1024, 0);
    ssize_t len = readlink("/proc/self/exe", ReinterpretCast<char *>(buffer.GetData()), 1023);
    if (len > 0)
    {
        buffer[TECast<size_t>(len)] = 0;
        return TEString(ReinterpretCast<const char *>(buffer.GetData()));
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
    pid_t pid = fork();
    if (pid < 0)
    {
        return false;
    }

    if (pid == 0)
    {
        // Child process: execute shell command
        TEString fullCmd = "\"" + executablePath + "\" " + commandLineArgs;
        execl("/bin/sh", "sh", "-c", fullCmd.c_str(), (char *)nullptr);
        _exit(127);
    }

    // Parent process
    if (outProcessId)
    {
        *outProcessId = TECast<uint32_t>(pid);
    }
    return true;
}

bool PlatformUtils::IsProcessRunning(uint32_t processId)
{
    if (processId == 0)
    {
        return false;
    }
    return kill(TECast<pid_t>(processId), 0) == 0;
}

bool PlatformUtils::KillProcess(uint32_t processId)
{
    if (processId == 0)
    {
        return false;
    }
    return kill(TECast<pid_t>(processId), SIGKILL) == 0;
}

bool PlatformUtils::ExecuteProcess(const TEString &command, const TEString &workingDir, int &outExitCode,
                                   TEString &outStdOut, TEString &outStdErr)
{
    TEString cmd = command;
    if (!workingDir.IsEmpty())
    {
        cmd = "cd \"" + workingDir + "\" && " + command;
    }

    FILE *pipe = popen(cmd.c_str(), "r");
    if (!pipe)
    {
        outExitCode = -1;
        outStdErr = "Failed to run command";
        return false;
    }

    TEArray<uint8_t> readBuf;
    readBuf.Resize(4096);
    while (fgets(reinterpret_cast<char *>(readBuf.Data()), static_cast<int>(readBuf.Num()), pipe) != nullptr)
    {
        outStdOut.Append(reinterpret_cast<const char *>(readBuf.Data()));
    }

    outExitCode = pclose(pipe);
    return (outExitCode == 0);
}

bool PlatformUtils::RevealInExplorer(const TEString &path)
{
    if (path.IsEmpty())
        return false;

    const TEString targetDir = TEFileSystem::IsDirectory(path) ? path : path.GetParentPath();
    if (targetDir.IsEmpty())
        return false;

    const TEString cmd = "xdg-open \"" + targetDir + "\" >/dev/null 2>&1 &";
    return system(cmd.c_str()) == 0;
}

uint64_t PlatformUtils::GetProcessMemoryBytes()
{
    const TEString statm = TEFileSystem::ReadAllText("/proc/self/statm");
    if (statm.IsEmpty())
        return 0;
    const TEArray<TEString> parts = statm.Split(' ');
    if (parts.Num() < 2)
        return 0;
    const int64_t rssPages = parts[1].ToInt64();
    const long pageSize = sysconf(_SC_PAGESIZE);
    if (rssPages <= 0 || pageSize <= 0)
        return 0;
    return static_cast<uint64_t>(rssPages) * static_cast<uint64_t>(pageSize);
}

TEString PlatformUtils::FormatLocalTimeHMS()
{
    const time_t now = time(nullptr);
    struct tm localTm;
    if (!localtime_r(&now, &localTm))
        return "00:00:00";
    return TEString::Format("%02d:%02d:%02d", localTm.tm_hour, localTm.tm_min, localTm.tm_sec);
}
