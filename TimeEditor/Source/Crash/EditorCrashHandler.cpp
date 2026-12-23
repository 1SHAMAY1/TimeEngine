#include "Crash/EditorCrashHandler.hpp"
#include "Project/Project.hpp"
#include "SceneManager.hpp"
#include "Scene.hpp"
#include "SceneSerializer.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

static LONG WINAPI TimeEngineUnhandledExceptionFilter(EXCEPTION_POINTERS *pExceptionPointers)
{
    TE_CORE_CRITICAL("CRITICAL UNHANDLED EXCEPTION DETECTED! INITIATING EMERGENCY CRASH DUMP AND AUTO-SAVE...");

    if (!Project::GetActive())
    {
        return EXCEPTION_EXECUTE_HANDLER;
    }

    TEString baseDir = Project::GetActive()->GetProjectDirectory() / "Saved";

    // 1. Create crash dump directory
    TEString dumpDir = baseDir / "Crashes";
    if (!TEFileSystem::Exists(dumpDir))
    {
        TEFileSystem::CreateDirectories(dumpDir);
    }

    // 2. Write MiniDump
    TEString dumpFile = dumpDir / "CrashDump.dmp";
    HANDLE hDumpFile =
        CreateFileA(dumpFile.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hDumpFile != INVALID_HANDLE_VALUE)
    {
        MINIDUMP_EXCEPTION_INFORMATION dumpInfo;
        dumpInfo.ThreadId = GetCurrentThreadId();
        dumpInfo.ExceptionPointers = pExceptionPointers;
        dumpInfo.ClientPointers = TRUE;

        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hDumpFile, MiniDumpNormal, &dumpInfo, NULL, NULL);
        CloseHandle(hDumpFile);
        TE_CORE_INFO("Crash minidump generated at: {0}", TEFileSystem::GetAbsolutePath(dumpFile));
    }

    // 3. Emergency Scene Auto-Save
    EditorCrashHandler::EmergencySaveScene();

    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

void EditorCrashHandler::Initialize()
{
#ifdef _WIN32
    SetUnhandledExceptionFilter(TimeEngineUnhandledExceptionFilter);
#endif
}

void EditorCrashHandler::EmergencySaveScene()
{
    if (!Project::GetActive())
    {
        return;
    }

    auto activeScene = SceneManager::Get().GetActiveScene();
    if (activeScene)
    {
        TEString baseDir = Project::GetActive()->GetProjectDirectory() / "Saved";

        TEString autoSaveDir = baseDir / "AutoSaves";
        if (!TEFileSystem::Exists(autoSaveDir))
        {
            TEFileSystem::CreateDirectories(autoSaveDir);
        }
        TEString savePath = autoSaveDir / "EmergencyCrashSave.tescene";
        SceneSerializer serializer(activeScene);
        serializer.Serialize(savePath);
        TE_CORE_INFO("Emergency scene backup saved to: {0}", TEFileSystem::GetAbsolutePath(savePath));
    }
}
