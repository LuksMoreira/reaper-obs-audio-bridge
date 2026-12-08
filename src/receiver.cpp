#include "bridge/playout.hpp"
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <avrt.h>
#include <wrl/client.h>
#include <atomic>
#include <chrono>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <thread>
#include <vector>

using Microsoft::WRL::ComPtr;
namespace {
HANDLE stopEvent{};
BOOL WINAPI control(DWORD type) {
    if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT || type == CTRL_CLOSE_EVENT) { SetEvent(stopEvent); return TRUE; }
    return FALSE;
}
void hr(HRESULT value, const char* operation) {
    if (FAILED(value)) { char text[128]; snprintf(text, sizeof(text), "%s HRESULT=0x%08lX", operation, static_cast<unsigned long>(value)); throw std::runtime_error(text); }
}
struct Handle { HANDLE h{}; ~Handle() { if (h) CloseHandle(h); } };
struct ComScope { ComScope() { hr(CoInitializeEx(nullptr, COINIT_MULTITHREADED), "COM"); } ~ComScope() { CoUninitialize(); } };
struct TaskScope { HANDLE h{}; ~TaskScope() { if (h) AvRevertMmThreadCharacteristics(h); } };
void list(IMMDeviceEnumerator* enumerator) {
    ComPtr<IMMDeviceCollection> devices;
    hr(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &devices), "EnumAudioEndpoints");
    UINT count{}; hr(devices->GetCount(&count), "GetCount");
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device; hr(devices->Item(i, &device), "Item");
        LPWSTR id{}; hr(device->GetId(&id), "GetId");
        ComPtr<IPropertyStore> store; hr(device->OpenPropertyStore(STGM_READ, &store), "Properties");
        PROPVARIANT value; PropVariantInit(&value);
        hr(store->GetValue(PKEY_Device_FriendlyName, &value), "Name");
        std::wcout << (value.vt == VT_LPWSTR ? value.pwszVal : L"?") << L"\n  " << id << L"\n";
        CoTaskMemFree(id); PropVariantClear(&value);
    }
}
unsigned number(const std::wstring& s, unsigned min, unsigned max) {
    size_t pos{}; auto n = std::stoul(s, &pos);
    if (pos != s.size() || n < min || n > max) throw std::runtime_error("Numero fora do intervalo");
    return static_cast<unsigned>(n);
}
}
int wmain(int argc, wchar_t** argv) {
    try {
        std::wstring deviceId, stream = L"main", csvPath;
        unsigned target = 128, requestedPeriod = 0, seconds = 0;
        bool listOnly = false;
        for (int i = 1; i < argc; ++i) {
            const std::wstring arg(argv[i]);
            if (arg == L"--list") { listOnly = true; continue; }
            if (arg == L"--help") {
                std::cout << "bridge-receiver --list\nbridge-receiver --device ID [--target 64..4096] [--period FRAMES] [--stream main] [--seconds N] [--csv PATH]\n48 kHz stereo float32. No automatic endpoint selection or large-buffer fallback.\n"; return 0;
            }
            if (++i >= argc) throw std::runtime_error("Falta valor de opcao");
            const std::wstring value(argv[i]);
            if (arg == L"--device") deviceId = value;
            else if (arg == L"--stream") stream = value;
            else if (arg == L"--target") target = number(value, 64, 4096);
            else if (arg == L"--period") requestedPeriod = number(value, 1, 8192);
            else if (arg == L"--seconds") seconds = number(value, 1, 86400);
            else if (arg == L"--csv") csvPath = value;
            else throw std::runtime_error("Opcao desconhecida");
        }
        ComScope com;
        ComPtr<IMMDeviceEnumerator> enumerator;
        hr(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator)), "Enumerator");
        if (listOnly) { list(enumerator.Get()); return 0; }
        if (deviceId.empty()) throw std::runtime_error("Escolha explicitamente --device ID (use --list). Nada foi alterado.");
        ComPtr<IMMDevice> device; hr(enumerator->GetDevice(deviceId.c_str(), &device), "GetDevice");
        ComPtr<IMMEndpoint> endpoint; hr(device.As(&endpoint), "IMMEndpoint");
        EDataFlow flow; hr(endpoint->GetDataFlow(&flow), "GetDataFlow");
        if (flow != eRender) throw std::runtime_error("Escolha lado REPRODUCAO do cabo virtual, nao captura");
        ComPtr<IAudioClient3> client;
        hr(device->Activate(__uuidof(IAudioClient3), CLSCTX_ALL, nullptr, &client), "IAudioClient3 (Windows 10+)");
        WAVEFORMATEX format{};
        format.wFormatTag = WAVE_FORMAT_IEEE_FLOAT; format.nChannels = 2; format.nSamplesPerSec = 48000;
        format.wBitsPerSample = 32; format.nBlockAlign = 8; format.nAvgBytesPerSec = 384000;
        WAVEFORMATEX* closest{};
        const HRESULT supported = client->IsFormatSupported(AUDCLNT_SHAREMODE_SHARED, &format, &closest);
        CoTaskMemFree(closest);
        if (supported != S_OK) throw std::runtime_error("Endpoint nao aceita 48 kHz stereo float32 shared. Sem conversao oculta/fallback.");
        UINT32 def{}, fundamental{}, minimum{}, maximum{};
        hr(client->GetSharedModeEnginePeriod(&format, &def, &fundamental, &minimum, &maximum), "GetSharedModeEnginePeriod");
        const UINT32 period = requestedPeriod ? requestedPeriod : minimum;
        if (!fundamental || period < minimum || period > maximum || period % fundamental)
            throw std::runtime_error("Periodo invalido para este endpoint (consulte valores impressos com --period omitido)");
        std::cout << "period min=" << minimum << " max=" << maximum << " step=" << fundamental << " default=" << def << " requested=" << period << " frames\n";
        hr(client->InitializeSharedAudioStream(AUDCLNT_STREAMFLAGS_EVENTCALLBACK, period, &format, nullptr), "InitializeSharedAudioStream (no fallback)");
        UINT32 bufferFrames{}; hr(client->GetBufferSize(&bufferFrames), "GetBufferSize");
        if (bufferFrames > 8192) throw std::runtime_error("Endpoint buffer excede limite de seguranca 8192 frames");
        REFERENCE_TIME latency{}; hr(client->GetStreamLatency(&latency), "GetStreamLatency");
        std::cout << "engine period=" << period * 1000. / 48000 << "ms buffer=" << bufferFrames << " frames stream-latency=" << latency / 10000. << "ms target=" << target << " frames. These are not end-to-end measurements.\n";
        Handle audioEvent{CreateEventW(nullptr, FALSE, FALSE, nullptr)};
        Handle stop{CreateEventW(nullptr, TRUE, FALSE, nullptr)};
        if (!audioEvent.h || !stop.h) throw std::runtime_error("CreateEvent");
        hr(client->SetEventHandle(audioEvent.h), "SetEventHandle");
        ComPtr<IAudioRenderClient> render; hr(client->GetService(IID_PPV_ARGS(&render)), "RenderClient");
        ComPtr<IAudioClock> clock; hr(client->GetService(IID_PPV_ARGS(&clock)), "AudioClock");
        UINT64 frequency{}; hr(clock->GetFrequency(&frequency), "ClockFrequency");
        bridge::Ipc ipc; ipc.open(false, stream); bridge::Playout playout(ipc, target);
        std::ofstream csv;
        if (!csvPath.empty()) { csv.open(std::filesystem::path(csvPath)); if (!csv) throw std::runtime_error("CSV nao pode ser aberto"); }
        std::atomic<double> correction{};
        std::atomic<UINT64> clockPosition{}, clockQpc{};
        std::atomic<UINT32> paddingDiagnostic{};
        std::atomic<unsigned> queueMin{bridge::capacity}, queueMax{0};
        std::atomic<bool> telemetryStop{};
        // Console/file I/O belongs to this diagnostics thread, never the render loop.
        std::jthread telemetry([&] {
            if (csv) csv << "seconds,queued,min,max,produced,consumed,dropped,missing,skipped,correction_ppm,clock_position,clock_frequency,clock_qpc_100ns,padding,producer_pid,heartbeat\n";
            unsigned elapsed{};
            while (!telemetryStop.load()) {
                if (WaitForSingleObject(stop.h, 1000) == WAIT_OBJECT_0) break;
                auto* s = ipc.get();
                const auto queued = ipc.available();
                const auto low = queueMin.exchange(bridge::capacity), high = queueMax.exchange(0);
                std::cout << "queue=" << queued << " [" << low << "," << high << "] drop=" << bridge::load64(s->dropped)
                          << " missing=" << bridge::load64(s->missing) << " skip=" << bridge::load64(s->skipped)
                          << " correction=" << correction.load() << "ppm producer=" << bridge::load(s->producer)
                          << " host-rate=" << bridge::load(s->observedRate) << " mode=" << bridge::load(s->observedMode) << " bypass=" << bridge::load(s->bypass) << '\n';
                if (csv) csv << ++elapsed << ',' << queued << ',' << low << ',' << high << ',' << bridge::load64(s->produced) << ',' << bridge::load64(s->consumed) << ','
                    << bridge::load64(s->dropped) << ',' << bridge::load64(s->missing) << ',' << bridge::load64(s->skipped) << ',' << correction.load() << ','
                    << clockPosition.load() << ',' << frequency << ',' << clockQpc.load() << ',' << paddingDiagnostic.load() << ',' << bridge::load(s->producer) << ',' << bridge::load64(s->heartbeat) << '\n';
            }
        });
        // Ensure diagnostics exits even when COM/audio throws during rendering.
        struct TelemetryGuard { std::atomic<bool>& done; HANDLE event; std::jthread& thread; ~TelemetryGuard() { done = true; SetEvent(event); thread.join(); } } guard{telemetryStop, stop.h, telemetry};
        stopEvent = stop.h; SetConsoleCtrlHandler(control, TRUE);
        struct ControlGuard { ~ControlGuard() { SetConsoleCtrlHandler(control, FALSE); stopEvent = nullptr; } } controlGuard;
        TaskScope task; DWORD taskIndex{}; task.h = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIndex);
        if (!task.h) std::cerr << "Aviso: MMCSS indisponivel\n";
        BYTE* initial{}; hr(render->GetBuffer(bufferFrames, &initial), "Prime buffer");
        hr(render->ReleaseBuffer(bufferFrames, AUDCLNT_BUFFERFLAGS_SILENT), "Prime silence");
        hr(client->Start(), "Start");
        struct StopClient { IAudioClient3* c; ~StopClient() { c->Stop(); } } stopClient{client.Get()};
        HANDLE events[]{stop.h, audioEvent.h};
        const auto start = std::chrono::steady_clock::now();
        while (!seconds || std::chrono::steady_clock::now() - start < std::chrono::seconds(seconds)) {
            const DWORD wait = WaitForMultipleObjects(2, events, FALSE, 2000);
            if (wait == WAIT_OBJECT_0) break;
            if (wait != WAIT_OBJECT_0 + 1) throw std::runtime_error("Timeout/falha do endpoint. Reabra receptor apos verificar cabo.");
            UINT32 padding{}; hr(client->GetCurrentPadding(&padding), "GetCurrentPadding");
            paddingDiagnostic = padding;
            const UINT32 frames = bufferFrames - padding;
            if (!frames) continue;
            BYTE* data{}; hr(render->GetBuffer(frames, &data), "GetBuffer");
            playout.render(reinterpret_cast<float*>(data), frames);
            hr(render->ReleaseBuffer(frames, 0), "ReleaseBuffer");
            correction = playout.ppm();
            const unsigned queued = ipc.available();
            // Single render writer; diagnostics only exchanges these once per second.
            auto low = queueMin.load(); while (queued < low && !queueMin.compare_exchange_weak(low, queued)) {}
            auto high = queueMax.load(); while (queued > high && !queueMax.compare_exchange_weak(high, queued)) {}
            UINT64 pos{}, qpc{}; if (SUCCEEDED(clock->GetPosition(&pos, &qpc))) { clockPosition = pos; clockQpc = qpc; }
        }
        return 0;
    } catch (const std::exception& e) { std::cerr << "Erro: " << e.what() << '\n'; return 1; }
}
