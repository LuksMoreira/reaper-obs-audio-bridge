#pragma once
#include "bridge/ipc.hpp"
#include <algorithm>
#include <cmath>

namespace bridge {
// Receiver-side linear interpolation. Small clock correction, not a mastering SRC.
class Playout {
    Ipc& ipc_;
    unsigned target_;
    LONG generation_ = -1;
    bool primed_{};
    StereoFrame a_{}, b_{};
    double phase_{}, correction_{}, integral_{}, filteredError_{};
    unsigned fade_{};
public:
    Playout(Ipc& ipc, unsigned target) : ipc_(ipc), target_(target) {}
    double ppm() const { return correction_ * 1e6; }
    void render(float* out, unsigned n) noexcept {
        auto* shared = ipc_.get();
        const LONG generation = load(shared->generation);
        if (generation != generation_) {
            generation_ = generation; ipc_.trim(0); primed_ = false; phase_ = 0;
            correction_ = integral_ = filteredError_ = 0;
        }
        const auto queued = ipc_.available();
        // Bound latency after pauses/overload, with enough headroom for host blocks.
        if (queued > target_ + n * 4 + 1024) { ipc_.trim(target_ + n + 2); primed_ = false; }
        if (!primed_) {
            if (ipc_.available() < target_ + n + 2) {
                std::fill_n(out, n * 2, 0.f); InterlockedAdd64(&shared->missing, n); return;
            }
            ipc_.popFrame(a_); ipc_.popFrame(b_); phase_ = 0; fade_ = 0; primed_ = true;
        }
        // PI servo accounts for block-size sawtooth and retains steady-state drift
        // correction even when occupancy reaches target. Filter over ~100ms.
        const double dt = double(n) / 48000.;
        const auto hostBlock = std::clamp(load(shared->observedBlock), LONG(1), capacity);
        const double desiredQueue = target_ + (std::max(double(n), double(hostBlock)) + n) * .5;
        const double error = double(ipc_.available()) - desiredQueue;
        filteredError_ += std::min(1., dt / .1) * (error - filteredError_);
        integral_ = std::clamp(integral_ + filteredError_ * .000002 * dt, -.001, .001);
        const double desired = std::clamp(filteredError_ * .000008 + integral_, -.001, .001);
        correction_ += std::clamp(desired - correction_, -.000005, .000005);
        const double ratio = 1.0 + correction_;
        for (unsigned i = 0; i < n; ++i) {
            fade_ = std::min(fade_ + 1, 64u);
            const float gain = float(fade_) / 64.f;
            out[i * 2] = float(a_.left + (b_.left - a_.left) * phase_) * gain;
            out[i * 2 + 1] = float(a_.right + (b_.right - a_.right) * phase_) * gain;
            phase_ += ratio;
            while (phase_ >= 1.0) {
                phase_ -= 1.0; a_ = b_;
                if (!ipc_.popFrame(b_)) {
                    std::fill(out + (i + 1) * 2, out + n * 2, 0.f);
                    InterlockedAdd64(&shared->missing, n - i - 1);
                    primed_ = false; return;
                }
            }
        }
    }
};
}
