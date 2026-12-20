#include "ipc.h"

#include <windows.h>

#include "branding.h"
#include "serialize.h"

namespace gt {

bool PipeRequest(const std::vector<std::wstring>& request, std::vector<std::wstring>& reply, unsigned timeoutMs) {
    reply.clear();
    std::wstring msg = JoinFields(request);
    HANDLE pipe = INVALID_HANDLE_VALUE;
    DWORD start = GetTickCount();
    for (;;) {
        pipe = CreateFileW(GT_PIPE_NAME, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                           SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
        if (pipe != INVALID_HANDLE_VALUE) break;
        DWORD err = GetLastError();
        if (err != ERROR_PIPE_BUSY) return false;
        if (GetTickCount() - start > timeoutMs) return false;
        WaitNamedPipeW(GT_PIPE_NAME, 500);
    }
    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(pipe, &mode, nullptr, nullptr);

    std::vector<wchar_t> buf(64 * 1024);
    DWORD read = 0;
    BOOL ok = TransactNamedPipe(pipe, (void*)msg.data(), (DWORD)(msg.size() * sizeof(wchar_t)), buf.data(),
                                (DWORD)(buf.size() * sizeof(wchar_t)), &read, nullptr);
    std::wstring resp;
    if (ok || GetLastError() == ERROR_MORE_DATA) {
        resp.assign(buf.data(), read / sizeof(wchar_t));
        while (!ok && GetLastError() == ERROR_MORE_DATA) {
            ok = ReadFile(pipe, buf.data(), (DWORD)(buf.size() * sizeof(wchar_t)), &read, nullptr);
            resp.append(buf.data(), read / sizeof(wchar_t));
        }
        ok = TRUE;
    }
    CloseHandle(pipe);
    if (!ok) return false;
    reply = SplitFields(resp);
    return !reply.empty();
}

}  // namespace gt
