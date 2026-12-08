// Exercise the same processor implementation through VST3 calls, without hardware.
#include "../src/plugin.cpp"
#include <iostream>
#include <source_location>

void check(bool ok, const std::source_location where = std::source_location::current()) {
    if (!ok) throw std::runtime_error("VST3 processor assertion failed at line " + std::to_string(where.line()));
}
int main() {
    try {
        bridge::Ipc receiver; receiver.open(false);
        Sender sender;
        check(sender.initialize(nullptr) == kResultOk);
        ProcessSetup setup{}; setup.processMode = kRealtime; setup.symbolicSampleSize = kSample32;
        setup.maxSamplesPerBlock = 512; setup.sampleRate = 48000;
        check(sender.setupProcessing(setup) == kResultOk);
        check(sender.setActive(true) == kResultOk);
        check(sender.setProcessing(true) == kResultOk);
        float l[256], r[256], ol[256]{}, oright[256]{};
        for (int i = 0; i < 256; ++i) { l[i] = float(i) / 256; r[i] = -l[i]; }
        float* inputs[]{l, r}; float* outputs[]{ol, oright};
        AudioBusBuffers in{}, out{}; in.numChannels = out.numChannels = 2;
        in.channelBuffers32 = inputs; out.channelBuffers32 = outputs;
        ProcessData data{}; data.processMode = kRealtime; data.symbolicSampleSize = kSample32;
        data.numSamples = 256; data.numInputs = data.numOutputs = 1; data.inputs = &in; data.outputs = &out;
        check(sender.process(data) == kResultOk);
        check(receiver.available() == 256);
        for (int i = 0; i < 256; ++i) {
            bridge::StereoFrame f; check(receiver.popFrame(f));
            check(f.left == l[i] && f.right == r[i] && ol[i] == l[i] && oright[i] == r[i]);
        }
        // Offline processing preserves output but never feeds real-time transport.
        data.processMode = kOffline; check(sender.process(data) == kResultOk); check(receiver.available() == 0);
        data.processMode = kRealtime; in.silenceFlags = 3;
        check(sender.process(data) == kResultOk);
        for (int i = 0; i < 256; ++i) { bridge::StereoFrame f; check(receiver.popFrame(f)); check(f.left == 0 && f.right == 0 && ol[i] == 0 && oright[i] == 0); }
        in.silenceFlags = 0;
        receiver.close(); // Consumer disappears: the host stays transparent and bounded.
        for (int i = 0; i < 200; ++i) check(sender.process(data) == kResultOk);
        for (int i = 0; i < 256; ++i) check(ol[i] == l[i] && oright[i] == r[i]);
        check(sender.setProcessing(false) == kResultOk);
        check(sender.setActive(false) == kResultOk);
        check(sender.terminate() == kResultOk);
        std::cout << "VST3 to IPC: transparency, silence, offline and absent consumer passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
