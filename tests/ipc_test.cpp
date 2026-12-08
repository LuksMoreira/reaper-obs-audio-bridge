#include "bridge/playout.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <source_location>

void check(bool ok, const std::source_location where = std::source_location::current()) {
    if (!ok) throw std::runtime_error("IPC assertion failed at line " + std::to_string(where.line()));
}
int wmain(int argc, wchar_t** argv) {
    try {
        if (argc == 3 && std::wstring(argv[1]) == L"--producer") {
            bridge::Ipc ipc; ipc.open(true, argv[2]);
            const auto deadline = GetTickCount64() + 20000;
            for (int i = 1; i <= 100000; ++i) {
                float f = float(i);
                while (!ipc.pushPlanar(&f, &f, 1)) {
                    if (GetTickCount64() > deadline) return 3;
                    Sleep(0);
                }
            }
            // Simulate process death: bypass destructors, consumer keeps mapping alive.
            ExitProcess(0);
        }
        const std::wstring stream = L"test-" + std::to_wstring(GetCurrentProcessId());
        bridge::Ipc consumer; consumer.open(false, stream);
        bool rejected = false;
        try { bridge::Ipc duplicate; duplicate.open(false, stream); }
        catch (const std::runtime_error&) { rejected = true; }
        check(rejected);
        check(bridge::load(consumer.get()->consumer) == LONG(GetCurrentProcessId()));
        wchar_t path[32768]; check(GetModuleFileNameW(nullptr, path, 32768) > 0);
        std::wstring command = L"\"" + std::wstring(path) + L"\" --producer " + stream;
        STARTUPINFOW startup{sizeof(startup)}; PROCESS_INFORMATION child{};
        check(CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &child));
        const auto deadline = GetTickCount64() + 25000;
        for (int i = 1; i <= 100000; ++i) {
            bridge::StereoFrame f;
            while (!consumer.popFrame(f)) { check(GetTickCount64() < deadline); Sleep(0); }
            check(f.left == float(i) && f.right == float(i));
        }
        check(WaitForSingleObject(child.hProcess, 5000) == WAIT_OBJECT_0);
        DWORD code{}; check(GetExitCodeProcess(child.hProcess, &code) && code == 0);
        CloseHandle(child.hThread); CloseHandle(child.hProcess);
        bridge::Ipc producer; producer.open(true, stream); // Recover stale producer lease.
        const auto generation = bridge::load(consumer.get()->generation);
        check(generation == 2);
        InterlockedExchange(&consumer.get()->read, LONG(0xfffffff0u));
        InterlockedExchange(&consumer.get()->write, LONG(0xfffffff0u));
        std::vector<float> block(32, .25f);
        check(producer.pushPlanar(block.data(), block.data(), 32));
        check(consumer.available() == 32); // 32-bit sequence wrap.
        for (int i = 0; i < 32; ++i) { bridge::StereoFrame f; check(consumer.popFrame(f) && f.left == .25f); }
        block.resize(bridge::capacity, .5f);
        check(producer.pushPlanar(block.data(), block.data(), bridge::capacity));
        check(!producer.pushPlanar(block.data(), block.data(), 1));
        consumer.trim(128); check(consumer.available() == 128);
        consumer.trim(0);
        bridge::Playout playout(consumer, 64);
        float out[128]; playout.render(out, 64); // New generation drops stale state.
        check(producer.pushPlanar(block.data(), block.data(), 256));
        playout.render(out, 64);
        check(out[0] > 0 && out[0] < .5f && out[126] == .5f);
        consumer.trim(0);
        playout.render(out, 64); playout.render(out, 64);
        for (float f : out) check(f == 0.f);
        // Deterministic virtual clocks: +/-500ppm for 60 seconds each, without
        // device/sleep jitter. Excludes startup and counts any later starvation.
        for (double drift : {-.0005, .0005}) {
            consumer.trim(0);
            InterlockedIncrement(&consumer.get()->generation);
            bridge::Playout clocked(consumer, 128);
            float rendered[256]; clocked.render(rendered, 128);
            double producerPhase{};
            LONG64 baseline{};
            double ppmSum{}; unsigned ppmCount{};
            for (int tick = 0; tick < 22500; ++tick) {
                producerPhase += 128 * (1 + drift);
                while (producerPhase >= 128) {
                    check(producer.pushPlanar(block.data(), block.data(), 128));
                    producerPhase -= 128;
                }
                clocked.render(rendered, 128);
                if (tick == 1000) baseline = bridge::load64(consumer.get()->missing);
                if (tick > 18750) { ppmSum += clocked.ppm(); ++ppmCount; }
            }
            check(bridge::load64(consumer.get()->missing) == baseline);
            check(std::abs(ppmSum / ppmCount - drift * 1e6) < 150);
        }
        std::cout << "IPC two-process, crash recovery, wrap, full queue and playout checks passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
