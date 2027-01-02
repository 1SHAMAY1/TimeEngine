#include "PreRequisites.h"
#ifdef TE_PLATFORM_MACOS

#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"

#import <Cocoa/Cocoa.h>
#include <mach/mach.h>
#include <mach-o/dyld.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>

TEString PlatformUtils::OpenFolder(const char *initialPath)
{
    @autoreleasepool
    {
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        [panel setCanChooseFiles:NO];
        [panel setCanChooseDirectories:YES];
        [panel setAllowsMultipleSelection:NO];

        if (initialPath && strlen(initialPath) > 0)
        {
            NSString *pathString = [NSString stringWithUTF8String:initialPath];
            [panel setDirectoryURL:[NSURL fileURLWithPath:pathString]];
        }

        if ([panel runModal] == NSModalResponseOK)
        {
            NSURL *url = [[panel URLs] firstObject];
            if (url)
            {
                return TEString([[url path] UTF8String]);
            }
        }
    }
    return TEString();
}

TEString PlatformUtils::OpenFile(const char *filter)
{
    @autoreleasepool
    {
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        [panel setCanChooseFiles:YES];
        [panel setCanChooseDirectories:NO];
        [panel setAllowsMultipleSelection:NO];

        if ([panel runModal] == NSModalResponseOK)
        {
            NSURL *url = [[panel URLs] firstObject];
            if (url)
            {
                return TEString([[url path] UTF8String]);
            }
        }
    }
    return TEString();
}

TEString PlatformUtils::SaveFile(const char *filter)
{
    @autoreleasepool
    {
        NSSavePanel *panel = [NSSavePanel savePanel];
        [panel setCanCreateDirectories:YES];

        if ([panel runModal] == NSModalResponseOK)
        {
            NSURL *url = [panel URL];
            if (url)
            {
                return TEString([[url path] UTF8String]);
            }
        }
    }
    return TEString();
}

bool PlatformUtils::RegisterFileAssociation(const TEString &extension, const TEString &appName, const TEString &appPath,
                                            const TEString &description)
{
    // On macOS, file associations are declared declaratively inside the application bundle's Info.plist (CFBundleDocumentTypes)
    return true;
}

bool PlatformUtils::IsFileAssociationRegistered(const TEString &extension, const TEString &appPath)
{
    return true;
}

TEString PlatformUtils::GetExecutablePath()
{
    char path[1024];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) == 0)
    {
        return TEString(path);
    }
    else
    {
        TEArray<char> dynamicBuffer;
        dynamicBuffer.Resize(size, 0);
        if (_NSGetExecutablePath(dynamicBuffer.Data(), &size) == 0)
        {
            return TEString(dynamicBuffer.Data());
        }
    }
    return TEString();
}

TEString PlatformUtils::GetApplicationDirectory()
{
    TEString exeDir = GetExecutablePath().GetParentPath();
    if (exeDir.GetFilename() == "MacOS")
    {
        TEString contentsDir = exeDir.GetParentPath();
        if (contentsDir.GetFilename() == "Contents")
        {
            TEString appBundleDir = contentsDir.GetParentPath();
            if (appBundleDir.EndsWith(".app"))
            {
                return appBundleDir.GetParentPath();
            }
        }
    }
    return exeDir;
}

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
    if (executablePath.IsEmpty())
        return false;

    pid_t pid = fork();
    if (pid < 0)
    {
        return false;
    }
    else if (pid == 0)
    {
        // Child Process
        TEArray<char *> args;
        TEString execCopy = executablePath;
        args.Add(const_cast<char *>(execCopy.c_str()));

        TEString argsCopy = commandLineArgs;
        if (!argsCopy.IsEmpty())
        {
            char *token = strtok(const_cast<char *>(argsCopy.c_str()), " ");
            while (token)
            {
                args.Add(token);
                token = strtok(nullptr, " ");
            }
        }
        args.Add(nullptr);

        execvp(executablePath.c_str(), args.Data());
        _exit(127);
    }
    else
    {
        // Parent Process
        if (outProcessId)
        {
            *outProcessId = static_cast<uint32_t>(pid);
        }
        return true;
    }
}

bool PlatformUtils::IsProcessRunning(uint32_t processId)
{
    if (processId == 0)
        return false;

    int status = 0;
    pid_t result = waitpid(static_cast<pid_t>(processId), &status, WNOHANG);
    if (result == 0)
    {
        return true;
    }
    return kill(static_cast<pid_t>(processId), 0) == 0;
}

bool PlatformUtils::KillProcess(uint32_t processId)
{
    if (processId == 0)
        return false;

    if (kill(static_cast<pid_t>(processId), SIGTERM) == 0)
    {
        usleep(50000); // 50ms grace period
        if (kill(static_cast<pid_t>(processId), 0) != 0)
        {
            return true;
        }
        return kill(static_cast<pid_t>(processId), SIGKILL) == 0;
    }
    return false;
}

bool PlatformUtils::ExecuteProcess(const TEString &command, const TEString &workingDir,
                                   int &outExitCode, TEString &outStdOut, TEString &outStdErr)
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

    @autoreleasepool
    {
        NSString *nsPath = [NSString stringWithUTF8String:path.c_str()];
        NSURL *url = [NSURL fileURLWithPath:nsPath];
        if (!url)
            return false;
        [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[url]];
        return true;
    }
}

uint64_t PlatformUtils::GetProcessMemoryBytes()
{
    mach_task_basic_info_data_t taskInfo;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&taskInfo), &count) ==
        KERN_SUCCESS)
        return static_cast<uint64_t>(taskInfo.resident_size);
    return 0;
}

TEString PlatformUtils::FormatLocalTimeHMS()
{
    const time_t now = time(nullptr);
    struct tm localTm;
    if (!localtime_r(&now, &localTm))
        return "00:00:00";
    return TEString::Format("%02d:%02d:%02d", localTm.tm_hour, localTm.tm_min, localTm.tm_sec);
}

#endif // TE_PLATFORM_MACOS
