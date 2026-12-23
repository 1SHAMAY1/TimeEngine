#include "IPC/EditorIPC.hpp"
#include "Log.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

static TEString BuildPipeName(const TEString &projectKey, bool isWindows)
{
    TEString suffix = "";
    if (!projectKey.IsEmpty())
    {
        // Deterministic FNV-1a 32-bit hash for per-project pipe isolation
        uint32_t hash = 2166136261u;
        for (size_t i = 0; i < projectKey.Length(); ++i)
        {
            char c = projectKey[i];
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
            else if (c == '\\')
                c = '/';
            hash ^= static_cast<uint8_t>(c);
            hash *= 16777619u;
        }
        static const char *kHex = "0123456789abcdef";
        suffix = "_";
        for (int shift = 28; shift >= 0; shift -= 4)
            suffix += kHex[(hash >> shift) & 0xF];
    }

    if (isWindows)
        return TEString("\\\\.\\pipe\\TimeEngine_EditorIPC") + suffix;
    return TEString("/tmp/TimeEngine_EditorIPC") + suffix + ".sock";
}

static TEString EncodeArgsMessage(int argc, char **argv)
{
    if (argc <= 1)
        return "FOCUS";

    TEString message = "";
    for (int i = 1; i < argc; ++i)
    {
        if (i > 1)
            message += "\n";
        message += argv[i];
    }
    return message;
}

#ifdef _WIN32

static TEAtomic<bool> s_ServerRunning{false};
static TEThread s_ServerThread;
static TEString s_ActivePipeName = "\\\\.\\pipe\\TimeEngine_EditorIPC";

bool EditorIPC::CheckSingleInstanceAndForward(int argc, char **argv, bool bypassSingleInstance,
                                              const TEString &projectKey)
{
    if (bypassSingleInstance)
        return false;

    const TEString pipeName = BuildPipeName(projectKey, true);

    // Try to connect to existing pipe instance
    HANDLE hPipe = CreateFileA(pipeName.c_str(), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (hPipe != INVALID_HANDLE_VALUE)
    {
        // Another instance is already running! Forward length-prefixed newline-delimited CLI args.
        const TEString message = EncodeArgsMessage(argc, argv);
        const uint32_t msgLen = static_cast<uint32_t>(message.Length());

        DWORD bytesWritten = 0;
        WriteFile(hPipe, &msgLen, sizeof(msgLen), &bytesWritten, NULL);
        WriteFile(hPipe, message.c_str(), msgLen, &bytesWritten, NULL);
        CloseHandle(hPipe);

        TE_CORE_INFO("Forwarded command to active TimeEditor instance: {0}", message.c_str());
        return true; // Secondary instance should exit
    }

    return false; // First instance, proceed normally
}

void EditorIPC::StartServerThread(const TEString &projectKey)
{
    s_ActivePipeName = BuildPipeName(projectKey, true);
    s_ServerRunning = true;
    s_ServerThread = TEThread(
        []()
        {
            while (s_ServerRunning)
            {
                HANDLE hPipe =
                    CreateNamedPipeA(s_ActivePipeName.c_str(), PIPE_ACCESS_INBOUND,
                                     PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 4096, 4096, 1000, NULL);

                if (hPipe == INVALID_HANDLE_VALUE)
                    break;

                if (ConnectNamedPipe(hPipe, NULL) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED))
                {
                    uint32_t msgLen = 0;
                    DWORD bytesRead = 0;
                    if (ReadFile(hPipe, &msgLen, sizeof(msgLen), &bytesRead, NULL) && bytesRead == sizeof(msgLen) &&
                        msgLen > 0 && msgLen <= 65536)
                    {
                        TEArray<uint8_t> buffer;
                        buffer.Resize(msgLen + 1);
                        if (ReadFile(hPipe, buffer.Data(), msgLen, &bytesRead, NULL) && bytesRead > 0)
                        {
                            buffer[bytesRead] = 0;
                            TEString commandStr = reinterpret_cast<const char *>(buffer.Data());
                            TE_CORE_INFO("Received IPC Command from secondary instance: {0}", commandStr.c_str());
                        }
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
        HANDLE hPipe = CreateFileA(s_ActivePipeName.c_str(), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (hPipe != INVALID_HANDLE_VALUE)
            CloseHandle(hPipe);
        s_ServerThread.join();
    }
}
#else
static void CopySocketPath(sockaddr_un &addr, const TEString &path)
{
    size_t maxLen = sizeof(addr.sun_path) - 1;
    size_t len = path.Length() < maxLen ? path.Length() : maxLen;
    for (size_t i = 0; i < len; ++i)
        addr.sun_path[i] = path[i];
    addr.sun_path[len] = '\0';
}

static TEAtomic<bool> s_ServerRunning{false};
static TEThread s_ServerThread;
static TEString s_ActiveSocketPath = "/tmp/TimeEngine_EditorIPC.sock";

bool EditorIPC::CheckSingleInstanceAndForward(int argc, char **argv, bool bypassSingleInstance,
                                              const TEString &projectKey)
{
    if (bypassSingleInstance)
        return false;

    const TEString socketPath = BuildPipeName(projectKey, false);
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return false;

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    CopySocketPath(addr, socketPath);

    if (connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == 0)
    {
        const TEString message = EncodeArgsMessage(argc, argv);
        const uint32_t msgLen = static_cast<uint32_t>(message.Length());
        (void)write(fd, &msgLen, sizeof(msgLen));
        (void)write(fd, message.c_str(), msgLen);
        close(fd);
        TE_CORE_INFO("Forwarded command to active TimeEditor instance: {0}", message.c_str());
        return true;
    }

    close(fd);
    return false;
}

void EditorIPC::StartServerThread(const TEString &projectKey)
{
    s_ActiveSocketPath = BuildPipeName(projectKey, false);
    unlink(s_ActiveSocketPath.c_str());
    s_ServerRunning = true;
    s_ServerThread = TEThread(
        []()
        {
            int serverFd = socket(AF_UNIX, SOCK_STREAM, 0);
            if (serverFd < 0)
                return;

            sockaddr_un addr{};
            addr.sun_family = AF_UNIX;
            CopySocketPath(addr, s_ActiveSocketPath);

            if (bind(serverFd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0 || listen(serverFd, 4) < 0)
            {
                close(serverFd);
                return;
            }

            while (s_ServerRunning)
            {
                int clientFd = accept(serverFd, nullptr, nullptr);
                if (clientFd < 0)
                    continue;

                uint32_t msgLen = 0;
                if (read(clientFd, &msgLen, sizeof(msgLen)) == static_cast<ssize_t>(sizeof(msgLen)) && msgLen > 0 &&
                    msgLen <= 65536)
                {
                    TEArray<uint8_t> buffer;
                    buffer.Resize(msgLen + 1);
                    ssize_t bytesRead = read(clientFd, buffer.Data(), msgLen);
                    if (bytesRead > 0)
                    {
                        buffer[static_cast<size_t>(bytesRead)] = 0;
                        TEString commandStr = reinterpret_cast<const char *>(buffer.Data());
                        TE_CORE_INFO("Received IPC Command from secondary instance: {0}", commandStr.c_str());
                    }
                }
                close(clientFd);
            }

            close(serverFd);
            unlink(s_ActiveSocketPath.c_str());
        });
}

void EditorIPC::StopServerThread()
{
    s_ServerRunning = false;
    if (s_ServerThread.joinable())
    {
        int fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd >= 0)
        {
            sockaddr_un addr{};
            addr.sun_family = AF_UNIX;
            CopySocketPath(addr, s_ActiveSocketPath);
            (void)connect(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr));
            close(fd);
        }
        s_ServerThread.join();
    }
}
#endif
