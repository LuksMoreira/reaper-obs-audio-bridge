#pragma once
// Windows x64 wire ABI v1. Integers accessed exclusively through Interlocked.
// One producer and one consumer; handles/setup never run in the audio callback.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <sddl.h>
#include <cstdint>
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>
#include "bridge/spsc_ring.hpp"

namespace bridge {
constexpr LONG capacity = 16384;
constexpr LONG magic = 0x524F4231;
inline LONG load(volatile LONG& v) { return InterlockedCompareExchange(&v, 0, 0); }
inline LONG64 load64(volatile LONG64& v) { return InterlockedCompareExchange64(&v, 0, 0); }
struct alignas(64) Shared {
    LONG signature, version, bytes, rate;
    alignas(64) volatile LONG producer;
    volatile LONG generation;
    volatile LONG observedRate, observedMode, bypass, observedBlock;
    alignas(64) volatile LONG consumer;
    alignas(64) volatile LONG write;
    alignas(64) volatile LONG read;
    alignas(64) volatile LONG64 produced, dropped, heartbeat;
    alignas(64) volatile LONG64 consumed, missing, skipped;
    StereoFrame frames[capacity];
};
static_assert(sizeof(LONG) == 4 && sizeof(LONG64) == 8);
static_assert(offsetof(Shared, write) % 64 == 0);

class Ipc {
    HANDLE mapping_{};
    Shared* p_{};
    bool producer_{};
    bool claimed_{};
    LONG pid_ = static_cast<LONG>(GetCurrentProcessId());
    static bool alive(LONG pid) {
        if (!pid) return false;
        HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(pid));
        if (!h) return GetLastError() != ERROR_INVALID_PARAMETER;
        const bool result = WaitForSingleObject(h, 0) != WAIT_OBJECT_0;
        CloseHandle(h);
        return result;
    }
public:
    Ipc() = default;
    Ipc(const Ipc&) = delete;
    Ipc& operator=(const Ipc&) = delete;
    ~Ipc() { close(); }
    Shared* get() const { return p_; }
    void close() noexcept {
        if (p_) {
            if (claimed_) InterlockedCompareExchange(producer_ ? &p_->producer : &p_->consumer, 0, pid_);
            UnmapViewOfFile(p_);
        }
        if (mapping_) CloseHandle(mapping_);
        p_ = nullptr; mapping_ = nullptr; claimed_ = false;
    }
    // Setup serialized across processes. DACL grants only this Windows user access.
    void open(bool producer, const std::wstring& stream = L"main") {
        close();
        if (stream.empty() || stream.size() > 40 || stream.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") != std::wstring::npos)
            throw std::runtime_error("Stream invalido");
        HANDLE token{};
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) throw std::runtime_error("Token");
        DWORD n{}; GetTokenInformation(token, TokenUser, nullptr, 0, &n);
        std::string buf(n, '\0');
        if (!GetTokenInformation(token, TokenUser, buf.data(), n, &n)) { CloseHandle(token); throw std::runtime_error("TokenUser"); }
        CloseHandle(token);
        LPWSTR sid{};
        if (!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buf.data())->User.Sid, &sid)) throw std::runtime_error("SID");
        const std::wstring sidText(sid); LocalFree(sid);
        const std::wstring name = L"Local\\ReaperObsBridge-v1-" + sidText + L"-" + stream;
        PSECURITY_DESCRIPTOR sd{};
        const std::wstring dacl = L"D:P(A;;GA;;;" + sidText + L")";
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(dacl.c_str(), SDDL_REVISION_1, &sd, nullptr)) throw std::runtime_error("ACL");
        SECURITY_ATTRIBUTES sa{sizeof(sa), sd, FALSE};
        HANDLE mutex = CreateMutexW(&sa, FALSE, (name + L"-setup").c_str());
        if (!mutex) { LocalFree(sd); throw std::runtime_error("Setup mutex"); }
        DWORD wait = WaitForSingleObject(mutex, 5000);
        if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED) { CloseHandle(mutex); LocalFree(sd); throw std::runtime_error("Setup timeout"); }
        try {
            mapping_ = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, sizeof(Shared), name.c_str());
            const bool fresh = GetLastError() != ERROR_ALREADY_EXISTS;
            if (!mapping_) throw std::runtime_error("CreateFileMapping");
            p_ = static_cast<Shared*>(MapViewOfFile(mapping_, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)));
            if (!p_) throw std::runtime_error("MapViewOfFile");
            if (fresh) {
                std::memset(p_, 0, sizeof(Shared));
                p_->version = 1; p_->bytes = sizeof(Shared); p_->rate = 48000;
                p_->signature = magic;
            }
            if (p_->signature != magic || p_->version != 1 || p_->bytes != sizeof(Shared) || p_->rate != 48000)
                throw std::runtime_error("Protocolo IPC incompativel");
            producer_ = producer;
            auto& owner = producer ? p_->producer : p_->consumer;
            if (alive(load(owner))) throw std::runtime_error(producer ? "Ja existe emissor neste stream" : "Ja existe receptor neste stream");
            InterlockedExchange(&owner, pid_); claimed_ = true;
            if (producer) InterlockedIncrement(&p_->generation);
            // Only the consumer owns read. Discard stale audio on attachment.
            if (!producer) InterlockedExchange(&p_->read, load(p_->write));
        } catch (...) {
            close(); ReleaseMutex(mutex); CloseHandle(mutex); LocalFree(sd); throw;
        }
        ReleaseMutex(mutex); CloseHandle(mutex); LocalFree(sd);
    }
    std::uint32_t available() const noexcept {
        const auto r = static_cast<std::uint32_t>(load(p_->read));
        const auto w = static_cast<std::uint32_t>(load(p_->write));
        return (std::min)(static_cast<std::uint32_t>(capacity), w - r);
    }
    template<class Sample> bool pushPlanar(const Sample* left, const Sample* right, std::uint32_t n, bool silentLeft = false, bool silentRight = false) noexcept {
        InterlockedExchange(&p_->observedBlock, static_cast<LONG>(n));
        const auto w = static_cast<std::uint32_t>(load(p_->write));
        const auto r = static_cast<std::uint32_t>(load(p_->read));
        if (n > capacity || w - r > capacity || n > capacity - (w - r)) {
            InterlockedAdd64(&p_->dropped, n); return false;
        }
        for (std::uint32_t i = 0; i < n; ++i)
            p_->frames[(w + i) & (capacity - 1)] = {silentLeft || !left ? 0.f : float(left[i]), silentRight || !right ? 0.f : float(right[i])};
        InterlockedExchange(&p_->write, static_cast<LONG>(w + n));
        InterlockedAdd64(&p_->produced, n);
        InterlockedIncrement64(&p_->heartbeat);
        return true;
    }
    bool popFrame(StereoFrame& f) noexcept {
        const auto r = static_cast<std::uint32_t>(load(p_->read));
        const auto w = static_cast<std::uint32_t>(load(p_->write));
        if (w == r || w - r > capacity) { f = {}; return false; }
        f = p_->frames[r & (capacity - 1)];
        InterlockedExchange(&p_->read, static_cast<LONG>(r + 1));
        InterlockedIncrement64(&p_->consumed);
        return true;
    }
    void trim(std::uint32_t keep) noexcept {
        const auto r = static_cast<std::uint32_t>(load(p_->read));
        const auto w = static_cast<std::uint32_t>(load(p_->write));
        if (w - r > keep) {
            InterlockedExchange(&p_->read, static_cast<LONG>(w - keep));
            InterlockedAdd64(&p_->skipped, w - r - keep);
        }
    }
};
}
