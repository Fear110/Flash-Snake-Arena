#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#include <chrono>
#include <string>
#include <stdexcept>
#include <vector>

// One persistent bot per instance. Calls on a single instance are sequential.
class BotProcess {
    struct Handle {
        HANDLE h = nullptr;
        Handle() = default;
        Handle(const Handle&) = delete;
        Handle& operator=(const Handle&) = delete;
        ~Handle() { if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h); }
        void take(HANDLE value) {
            if (!value || value == INVALID_HANDLE_VALUE) throw std::runtime_error("launch_error");
            h = value;
        }
    } process, input, output, event;
    using Clock = std::chrono::steady_clock;
    Clock::time_point deadline, decision_start;
    ULONGLONG cpu_start = 0, cpu_limit = 0;
    // Last actual budget sample, not an estimate taken after process cleanup.
    mutable long long sampled_us = -1;
    bool stopped = false, starting_retry = false;

    // Only the referee end is overlapped. Opening the synchronous client before
    // ConnectNamedPipe establishes the connection, including for ordinary CRT IO.
    static void pipe_pair(Handle& server, Handle& client, bool writing, SECURITY_ATTRIBUTES& sa) {
        static volatile LONG serial = 0;
        std::wstring name = L"\\\\.\\pipe\\snake-" + std::to_wstring(GetCurrentProcessId())
                          + L"-" + std::to_wstring(InterlockedIncrement(&serial));
        server.take(CreateNamedPipeW(name.c_str(), FILE_FLAG_FIRST_PIPE_INSTANCE | FILE_FLAG_OVERLAPPED |
                    (writing ? PIPE_ACCESS_OUTBOUND : PIPE_ACCESS_INBOUND),
                    PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 65536, 65536, 0, nullptr));
        client.take(CreateFileW(name.c_str(), writing ? GENERIC_READ : GENERIC_WRITE,
                                0, &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    }
    void stop() noexcept {
        if (!stopped && process.h) {
            stopped = true;
            TerminateProcess(process.h, 1);
            // Never make cleanup an unbounded extension of a request.
            WaitForSingleObject(process.h, 100);
        }
    }
    ULONGLONG cpu() const {
        FILETIME create, exit_time, kernel, user;
        if (!GetProcessTimes(process.h, &create, &exit_time, &kernel, &user))
            throw std::runtime_error("crash");
        auto ticks = [](FILETIME t) { return (ULONGLONG(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
        return ticks(kernel) + ticks(user);
    }
    DWORD check() const {
        if (starting_retry) {
            if (Clock::now() >= deadline) throw std::runtime_error("wall_timeout");
            return 1;
        }
        auto current = cpu();
        auto used = current>=cpu_start ? current-cpu_start : 0;
        // Windows CPU accounting may jump a full 15.625 ms tick during
        // a sub-millisecond reply. A single thread cannot use more CPU
        // than elapsed time in the same observation window (100 ns units).
        if (cpu_limit == 100000) {
            auto ticks = std::chrono::duration_cast<std::chrono::duration<long long,std::ratio<1,10000000>>>(Clock::now()-decision_start).count();
            ULONGLONG cap = ticks>0 ? ULONGLONG(ticks) : 0;
            if (used>cap) used=cap;
        }
        sampled_us = static_cast<long long>(used / 10);
        if (used >= cpu_limit) throw std::runtime_error("cpu_timeout");
        auto us = std::chrono::duration_cast<std::chrono::microseconds>(deadline - Clock::now()).count();
        if (us <= 0) throw std::runtime_error("wall_timeout");
        DWORD wall = DWORD((us + 999) / 1000);
        DWORD remaining = DWORD((cpu_limit - used + 9999) / 10000);
        DWORD interval = remaining < 10 ? remaining : 10;
        return wall < interval ? wall : interval;
    }
    // A server-side named-pipe flush completes only once the client has read
    // all pending input. The worker owns its handle, never a pointer to this
    // BotProcess, so even a stalled flush cannot keep the referee waiting.
    static DWORD WINAPI flush_worker(LPVOID param) noexcept {
        HANDLE pipe = static_cast<HANDLE>(param);
        BOOL ok = FlushFileBuffers(pipe);
        CloseHandle(pipe);
        return ok ? 1 : 0;
    }
    void await_reader(char& prefix) {
        // Only the seat number, without a newline. The SDK's getline blocks
        // until the *rest* of the original, unmodified request is sent.
        transfer(true, &prefix, 1);
        HANDLE pipe = nullptr, self = GetCurrentProcess();
        if (!DuplicateHandle(self,input.h,self,&pipe,0,FALSE,DUPLICATE_SAME_ACCESS))
            throw std::runtime_error("crash");
        Handle worker;
        worker.h = CreateThread(nullptr,0,&flush_worker,pipe,0,nullptr);
        if (!worker.h) { CloseHandle(pipe); throw std::runtime_error("crash"); }
        auto left = std::chrono::duration_cast<std::chrono::microseconds>(deadline-Clock::now()).count();
        HANDLE waits[] = {worker.h, process.h};
        DWORD result = WaitForMultipleObjects(2,waits,FALSE,left<=0 ? 0 : DWORD((left+999)/1000));
        if (result != WAIT_OBJECT_0) {
            CancelSynchronousIo(worker.h);
            throw std::runtime_error(result==WAIT_TIMEOUT ? "wall_timeout" : "crash");
        }
        DWORD ok = 0;
        if (!GetExitCodeThread(worker.h,&ok) || ok!=1) throw std::runtime_error("crash");
        check();
        starting_retry = false;
    }
    DWORD transfer(bool writing, char* data, DWORD size) {
        HANDLE pipe = writing ? input.h : output.h;
        OVERLAPPED op{};
        op.hEvent = event.h;
        ResetEvent(event.h);
        DWORD n = 0;
        BOOL ready = writing ? WriteFile(pipe, data, size, &n, &op)
                             : ReadFile(pipe, data, size, &n, &op);
        if (!ready) {
            if (GetLastError() != ERROR_IO_PENDING) throw std::runtime_error("crash");
            HANDLE waits[] = {event.h, process.h};
            try {
                for (;;) {
                    DWORD result = WaitForMultipleObjects(2, waits, FALSE, check());
                    if (result == WAIT_OBJECT_0) break;
                    if (result != WAIT_TIMEOUT) throw std::runtime_error("crash");
                }
            } catch (...) {
                // The buffer and OVERLAPPED must outlive cancellation.
                CancelIoEx(pipe, &op);
                GetOverlappedResult(pipe, &op, &n, TRUE);
                throw;
            }
        }
        if (!GetOverlappedResult(pipe, &op, &n, TRUE) || !n) throw std::runtime_error("crash");
        check();
        return n;
    }
public:
    explicit BotProcess(const std::string& utf8_exe_path, bool retry = false) : starting_retry(retry) {
        int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8_exe_path.c_str(), -1, nullptr, 0);
        if (!len) throw std::runtime_error("invalid_path");
        std::wstring path(len, L'\0');
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8_exe_path.c_str(), -1, path.data(), len);
        path.pop_back();
        std::wstring command = L"\"" + path + L"\"";
        SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        Handle in, out, err;
        pipe_pair(input, in, true, sa);
        pipe_pair(output, out, false, sa);
        event.take(CreateEventW(nullptr, TRUE, FALSE, nullptr));
        err.take(CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        STARTUPINFOEXW si{};
        si.StartupInfo.cb = sizeof(si);
        si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        si.StartupInfo.hStdInput = in.h;
        si.StartupInfo.hStdOutput = out.h;
        si.StartupInfo.hStdError = err.h;
        // Restrict inheritance even when other bots are launched concurrently.
        HANDLE allowed[] = {in.h, out.h, err.h};
        SIZE_T bytes = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &bytes);
        std::vector<unsigned char> attrs(bytes);
        si.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attrs.data());
        if (!InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &bytes))
            throw std::runtime_error("launch_error");
        PROCESS_INFORMATION pi{};
        BOOL ok = UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                      allowed, sizeof(allowed), nullptr, nullptr) &&
                  CreateProcessW(path.c_str(), command.data(), nullptr, nullptr, TRUE,
                      EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, nullptr, nullptr, &si.StartupInfo, &pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
        if (!ok) throw std::runtime_error("launch_error");
        process.take(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    ~BotProcess() { stop(); }
    long long last_cpu_us() const noexcept { return sampled_us; }
    std::string ask(const std::string& line, int cpu_ms, int wall_ms) {
        sampled_us = -1;
        try {
            if (stopped || WaitForSingleObject(process.h, 0) != WAIT_TIMEOUT) throw std::runtime_error("crash");
            deadline = Clock::now() + std::chrono::milliseconds(wall_ms);
            std::string request = line + '\n';
            size_t first = 0;
            if (starting_retry) {
                await_reader(request.front());
                first = 1;
            }
            decision_start = Clock::now();
            cpu_start = cpu();
            cpu_limit = cpu_ms > 0 ? ULONGLONG(cpu_ms) * 10000 : 0;
            check();
            for (size_t offset = first; offset < request.size();) {
                size_t left = request.size() - offset;
                offset += transfer(true, request.data() + offset, DWORD(left > 65536 ? 65536 : left));
            }
            std::string reply;
            for (;;) {
                char buf[1024];
                DWORD n = transfer(false, buf, sizeof(buf));
                reply.append(buf, n);
                if (reply.size() > 4096) throw std::runtime_error("output_limit");
                auto pos = reply.find('\n');
                if (pos == std::string::npos) continue;
                if (pos + 1 != reply.size()) throw std::runtime_error("extra_output");
                reply.pop_back();
                if (!reply.empty() && reply.back() == '\r') reply.pop_back();
                return reply;
            }
        } catch (...) { stop(); throw; }
    }
};
