#include "IPC/EditorIPC.hpp"
#include "Log.h"

#ifdef _WIN32
#include <windows.h>

static const char *PIPE_NAME = "\\\\.\\pipe\\TimeEngine_EditorIPC";
static TEAtomic<bool> s_ServerRunning{false};
static TEThread s_ServerThread;

bool EditorIPC::CheckSingleInstanceAndForward(int argc, char **argv)
{
    // Bypass IPC check if running as a game or dedicated server instance
    for (int i = 1; i < argc; ++i)
    {
        TEString arg = argv[i];
        if (arg == "--game" || arg == "-game" || arg == "--server" || arg == "-server" || arg == "--standalone" || arg == "--new-instance")
        {
            return false;
        }
    }

    // Try to connect to existing pipe instance
    HANDLE hPipe = CreateFileA(PIPE_NAME, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (hPipe != INVALID_HANDLE_VALUE)
    {
        // Another instance is already running! Forward CLI args.
        TEString message = "";
        for (int i = 1; i < argc; ++i)
        {
            if (i > 1)
                message += " ";
            message += argv[i];
        }

        if (message.IsEmpty())
            message = "FOCUS";

        DWORD bytesWritten;
        WriteFile(hPipe, message.c_str(), static_cast<DWORD>(message.Length()), &bytesWritten, NULL);
        CloseHandle(hPipe);

        TE_CORE_INFO("Forwarded command to active TimeEditor instance: {0}", message.c_str());
        return true; // Secondary instance should exit
    }

    return false; // First instance, proceed normally
}

void EditorIPC::StartServerThread()
{
    s_ServerRunning = true;
    s_ServerThread = TEThread([]() {
        while (s_ServerRunning)
        {
            HANDLE hPipe = CreateNamedPipeA(
                PIPE_NAME,
                PIPE_ACCESS_INBOUND,
                PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
                1,
                1024,
                1024,
                1000,
                NULL);

            if (hPipe == INVALID_HANDLE_VALUE)
                break;

            if (ConnectNamedPipe(hPipe, NULL) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED))
            {
                TEArray<uint8_t> buffer;
                buffer.Resize(1024);
                DWORD bytesRead = 0;
                if (ReadFile(hPipe, buffer.Data(), static_cast<DWORD>(buffer.Num() - 1), &bytesRead, NULL) && bytesRead > 0)
                {
                    buffer[bytesRead] = 0;
                    TEString commandStr = reinterpret_cast<const char *>(buffer.Data());
                    TE_CORE_INFO("Received IPC Command from secondary instance: {0}", commandStr.c_str());
                }
            }

            DisconnectNamedPipe(hPipe);
            CloseHandle(hPipe);
        }
    });
}

void EditorIPC::StopServerThread()
{
    s_ServerRunning = false;
    if (s_ServerThread.joinable())
    {
        // Wake up pipe to exit wait
        HANDLE hPipe = CreateFileA(PIPE_NAME, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (hPipe != INVALID_HANDLE_VALUE)
            CloseHandle(hPipe);
        s_ServerThread.join();
    }
}
#else
bool EditorIPC::CheckSingleInstanceAndForward(int, char **) { return false; }
void EditorIPC::StartServerThread() {}
void EditorIPC::StopServerThread() {}
#endif
