#include "bridge/ipc.hpp"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include <algorithm>

using namespace Steinberg;
using namespace Steinberg::Vst;
namespace {
const FUID processorId(0x987B8540, 0x14024A01, 0x8B53031C, 0x98A2135D);
const FUID controllerId(0x0B8E441A, 0x980D4C39, 0xA6FA5523, 0x871268F1);
constexpr ParamID bypassId = 1;
class Sender final : public AudioEffect {
    bridge::Ipc ipc_;
    bool bypass_{};
public:
    Sender() { setControllerClass(controllerId); }
    static FUnknown* create(void*) { return static_cast<IAudioProcessor*>(new Sender); }
    tresult PLUGIN_API initialize(FUnknown* context) override {
        const auto result = AudioEffect::initialize(context);
        if (result != kResultOk) return result;
        addAudioInput(STR16("Stereo input"), SpeakerArr::kStereo);
        addAudioOutput(STR16("Stereo output"), SpeakerArr::kStereo);
        return kResultOk;
    }
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement* ins, int32 ni, SpeakerArrangement* outs, int32 no) override {
        if (ni != 1 || no != 1 || ins[0] != SpeakerArr::kStereo || outs[0] != SpeakerArr::kStereo) return kResultFalse;
        return AudioEffect::setBusArrangements(ins, ni, outs, no);
    }
    tresult PLUGIN_API canProcessSampleSize(int32 size) override { return size == kSample32 || size == kSample64 ? kResultTrue : kResultFalse; }
    tresult PLUGIN_API setProcessing(TBool) override { return kResultOk; }
    tresult PLUGIN_API setActive(TBool active) override {
        if (active) {
            // Failure to attach must never prevent host audio from passing through.
            try { ipc_.open(true); } catch (...) { ipc_.close(); }
        } else ipc_.close();
        return AudioEffect::setActive(active);
    }
    template<class S> void copyAndSend(ProcessData& data, S** in, S** out) {
        const auto n = data.numSamples;
        const auto flags = data.inputs[0].silenceFlags;
        for (int c = 0; c < 2; ++c) {
            if (!out[c]) continue;
            if ((flags & (uint64(1) << c)) || !in[c]) std::fill_n(out[c], n, S{});
            else if (out[c] != in[c]) std::copy_n(in[c], n, out[c]);
        }
        // Unsupported rates and offline renders remain transparent, without transmission.
        if (ipc_.get()) {
            InterlockedExchange(&ipc_.get()->observedRate, LONG(processSetup.sampleRate));
            InterlockedExchange(&ipc_.get()->observedMode, data.processMode);
            InterlockedExchange(&ipc_.get()->bypass, bypass_);
        }
        if (ipc_.get() && !bypass_ && processSetup.sampleRate == 48000.0 && data.processMode == kRealtime)
            ipc_.pushPlanar(in[0], in[1], n, flags & 1, flags & 2);
    }
    tresult PLUGIN_API process(ProcessData& data) override {
        if (data.inputParameterChanges) {
            for (int32 i = 0; i < data.inputParameterChanges->getParameterCount(); ++i) {
                auto* q = data.inputParameterChanges->getParameterData(i);
                if (q && q->getParameterId() == bypassId && q->getPointCount()) {
                    int32 offset{}; ParamValue value{};
                    if (q->getPoint(q->getPointCount() - 1, offset, value) == kResultOk) bypass_ = value >= .5;
                }
            }
        }
        if (data.numSamples <= 0 || data.numInputs != 1 || data.numOutputs != 1) return kResultOk;
        if (data.inputs[0].numChannels != 2 || data.outputs[0].numChannels != 2) return kResultFalse;
        if (data.symbolicSampleSize == kSample32) copyAndSend(data, data.inputs[0].channelBuffers32, data.outputs[0].channelBuffers32);
        else copyAndSend(data, data.inputs[0].channelBuffers64, data.outputs[0].channelBuffers64);
        data.outputs[0].silenceFlags = data.inputs[0].silenceFlags;
        return kResultOk;
    }
    tresult PLUGIN_API getState(IBStream* stream) override { int32 b = bypass_; return stream ? stream->write(&b, sizeof(b)) : kInvalidArgument; }
    tresult PLUGIN_API setState(IBStream* stream) override { int32 b{}; if (!stream || stream->read(&b, sizeof(b)) != kResultOk) return kResultFalse; bypass_ = b != 0; return kResultOk; }
};
class Controller final : public EditController {
public:
    static FUnknown* create(void*) { return static_cast<IEditController*>(new Controller); }
    tresult PLUGIN_API initialize(FUnknown* context) override {
        const auto r = EditController::initialize(context);
        if (r != kResultOk) return r;
        parameters.addParameter(STR16("Bypass bridge"), nullptr, 1, 0, ParameterInfo::kCanAutomate | ParameterInfo::kIsBypass, bypassId);
        return kResultOk;
    }
    tresult PLUGIN_API setComponentState(IBStream* stream) override {
        int32 b{}; if (!stream || stream->read(&b, sizeof(b)) != kResultOk) return kResultFalse;
        setParamNormalized(bypassId, b ? 1. : 0.); return kResultOk;
    }
};
}
BEGIN_FACTORY_DEF("Reaper OBS Bridge", "https://github.com/LuksMoreira/reaper-obs-audio-bridge", "")
DEF_CLASS2(INLINE_UID_FROM_FUID(processorId), PClassInfo::kManyInstances, kVstAudioEffectClass,
    "Reaper OBS Bridge", 0, "Fx", "0.2.0", kVstVersionString, Sender::create)
DEF_CLASS2(INLINE_UID_FROM_FUID(controllerId), PClassInfo::kManyInstances, kVstComponentControllerClass,
    "Reaper OBS Bridge Controller", 0, "", "0.2.0", kVstVersionString, Controller::create)
END_FACTORY
