// =================================================================
// src/core/plugins/Vst3Plugin.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. Hosts one VST3 audio effect with
// Steinberg's VST 3 SDK (MIT, third_party/vst3sdk, v3.8.1_build_84).
// SDK calls are cited by the SDK file and line they are declared at.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 3). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/plugins/Vst3Plugin.h"

#include "core/plugins/PluginLog.h"

#include "pluginterfaces/base/funknownimpl.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/vstspeaker.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/hosting/plugprovider.h"
#include "public.sdk/source/vst/hosting/processdata.h"
#include "public.sdk/source/vst/utility/uid.h"

#include <QDataStream>
#include <QIODevice>

#ifdef Q_OS_LINUX
#include <QSocketNotifier>
#include <QTimer>
#include <map>
#endif

#include <algorithm>
#include <cstring>
#include <vector>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace NereusSDR {

namespace {

constexpr int kMainBus = 0;
// The plugin's own output parameter changes kept between two
// pumpMainThread() calls (about 50 ms of 64-sample blocks at 48 kHz is
// under 40 blocks; 1024 leaves room for a plugin that moves many).
constexpr int32 kOutputChangeCapacity = 1024;
// Edits from our controls and the plugin's window waiting for the next
// block. A drag sends one per mouse move; 4096 is many seconds of them.
constexpr int32 kEditCapacity = 4096;
// Saved state: magic, version, the component's and controller's streams,
// then every automatable parameter's value as the controller holds it. The
// last part matters when no audio has run since a change (FX off, not
// connected): the processor has not taken the change yet, so its own
// state would lose it.
constexpr quint32 kStateMagic = 0x4E565333u;  // "NVS3"
constexpr quint32 kStateVersion = 2u;

QString fromTChar(const TChar* text)
{
    return QString::fromUtf16(reinterpret_cast<const char16_t*>(text));
}

QByteArray streamBytes(const MemoryStream& stream)
{
    return QByteArray(stream.getData(), static_cast<qsizetype>(stream.getSize()));
}

// Our IHostApplication: the SDK's, with our name
// (public.sdk/source/vst/hosting/hostclasses.h:32-50).
class NereusHostApplication final : public HostApplication {
public:
    tresult PLUGIN_API getName(String128 name) override
    {
        const char16_t kName[] = u"NereusSDR";
        std::memcpy(name, kName, sizeof(kName));
        return kResultTrue;
    }
};

FUnknown* hostContext()
{
    // One for the process, as the SDK's PluginContextFactory expects
    // (public.sdk/source/vst/hosting/plugprovider.h:89-102).
    static IPtr<NereusHostApplication> s_host = owned(new NereusHostApplication());
    return s_host.get();
}

const char* nativePlatformType()
{
#if defined(Q_OS_MAC)
    return kPlatformTypeNSView;          // pluginterfaces/gui/iplugview.h:70
#elif defined(Q_OS_WIN)
    return kPlatformTypeHWND;            // pluginterfaces/gui/iplugview.h:62
#else
    return kPlatformTypeX11EmbedWindowID; // pluginterfaces/gui/iplugview.h:79
#endif
}

// Edits from the plugin's own window (main thread): into the ring to the
// processor, as our own controls' edits go
// (pluginterfaces/vst/ivsteditcontroller.h:224-240).
class ComponentHandler final
    : public U::ImplementsNonDestroyable<U::Directly<IComponentHandler>> {
public:
    explicit ComponentHandler(Vst3Plugin::Impl* owner) : m_owner(owner) {}
    tresult PLUGIN_API beginEdit(ParamID) override { return kResultOk; }
    tresult PLUGIN_API performEdit(ParamID id, ParamValue value) override;
    tresult PLUGIN_API endEdit(ParamID) override { return kResultOk; }
    tresult PLUGIN_API restartComponent(int32 flags) override;

private:
    Vst3Plugin::Impl* m_owner;
};

#ifdef Q_OS_LINUX
// Linux plugins need the host's run loop for their window
// (pluginterfaces/gui/iplugview.h:278-287). Main thread; QtCore only.
class QtRunLoop final : public U::ImplementsNonDestroyable<U::Directly<Linux::IRunLoop>> {
public:
    tresult PLUGIN_API registerEventHandler(Linux::IEventHandler* handler,
                                            Linux::FileDescriptor fd) override
    {
        auto notifier = std::make_unique<QSocketNotifier>(fd, QSocketNotifier::Read);
        QObject::connect(notifier.get(), &QSocketNotifier::activated,
                         [handler, fd]() { handler->onFDIsSet(fd); });
        m_handlers.emplace(handler, std::move(notifier));
        return kResultTrue;
    }
    tresult PLUGIN_API unregisterEventHandler(Linux::IEventHandler* handler) override
    {
        m_handlers.erase(handler);
        return kResultTrue;
    }
    tresult PLUGIN_API registerTimer(Linux::ITimerHandler* handler,
                                     Linux::TimerInterval ms) override
    {
        auto timer = std::make_unique<QTimer>();
        timer->setInterval(static_cast<int>(ms));
        QObject::connect(timer.get(), &QTimer::timeout, [handler]() { handler->onTimer(); });
        timer->start();
        m_timers.emplace(handler, std::move(timer));
        return kResultTrue;
    }
    tresult PLUGIN_API unregisterTimer(Linux::ITimerHandler* handler) override
    {
        m_timers.erase(handler);
        return kResultTrue;
    }

private:
    std::multimap<Linux::IEventHandler*, std::unique_ptr<QSocketNotifier>> m_handlers;
    std::multimap<Linux::ITimerHandler*, std::unique_ptr<QTimer>> m_timers;
};
#endif

// The window frame the plugin resizes through
// (pluginterfaces/gui/iplugview.h:193-215).
class PlugFrame final
#ifdef Q_OS_LINUX
    : public U::ImplementsNonDestroyable<U::Directly<IPlugFrame, Linux::IRunLoop>>
#else
    : public U::ImplementsNonDestroyable<U::Directly<IPlugFrame>>
#endif
{
public:
    std::function<void(QSize)> onResize;

    tresult PLUGIN_API resizeView(IPlugView* view, ViewRect* newSize) override
    {
        if (view == nullptr || newSize == nullptr) {
            return kInvalidArgument;
        }
        if (onResize) {
            onResize(QSize(newSize->getWidth(), newSize->getHeight()));
        }
        // "Afterwards the host has to call IPlugView::onSize ()" (iplugview.h:196-197).
        return view->onSize(newSize);
    }

#ifdef Q_OS_LINUX
    tresult PLUGIN_API registerEventHandler(Linux::IEventHandler* h, Linux::FileDescriptor fd) override
    {
        return m_loop.registerEventHandler(h, fd);
    }
    tresult PLUGIN_API unregisterEventHandler(Linux::IEventHandler* h) override
    {
        return m_loop.unregisterEventHandler(h);
    }
    tresult PLUGIN_API registerTimer(Linux::ITimerHandler* h, Linux::TimerInterval ms) override
    {
        return m_loop.registerTimer(h, ms);
    }
    tresult PLUGIN_API unregisterTimer(Linux::ITimerHandler* h) override
    {
        return m_loop.unregisterTimer(h);
    }

private:
    QtRunLoop m_loop;
#endif
};

} // namespace

struct Vst3Plugin::Impl {
    VST3::Hosting::Module::Ptr module;
    IPtr<PlugProvider> provider;
    IPtr<IComponent> component;
    IPtr<IAudioProcessor> processor;
    IPtr<IEditController> controller;
    PluginDescriptor descriptor;

    ComponentHandler handler{this};
    PlugFrame frame;
    IPtr<IPlugView> view;
    bool viewChecked{false};
    bool viewAttached{false};

    HostProcessData data;
    ProcessContext context{};
    ParameterChanges inChanges;
    ParameterChanges outChanges;
    ParameterChangeTransfer toProcessor{kEditCapacity};
    ParameterChangeTransfer fromProcessor{kOutputChangeCapacity};

    bool prepared{false};
    bool active{false};
    bool mono{false};
    int maxBlock{0};
    std::vector<float> monoScratch;

    void deactivate()
    {
        if (!active) {
            return;
        }
        processor->setProcessing(false);   // ivstaudioprocessor.h: IAudioProcessor::setProcessing
        component->setActive(false);       // ivstcomponent.h: IComponent::setActive
        active = false;
    }

    bool activate()
    {
        if (component->setActive(true) != kResultOk) {
            return false;
        }
        // Many plugins answer kNotImplemented; only a refusal from setActive
        // stops the plugin.
        processor->setProcessing(true);
        active = true;
        return true;
    }

    void zeroBuses()
    {
        for (int32 b = 0; b < data.numInputs; ++b) {
            for (int32 c = 0; c < data.inputs[b].numChannels; ++c) {
                std::fill_n(data.inputs[b].channelBuffers32[c], maxBlock, 0.0f);
            }
        }
        for (int32 b = 0; b < data.numOutputs; ++b) {
            for (int32 c = 0; c < data.outputs[b].numChannels; ++c) {
                std::fill_n(data.outputs[b].channelBuffers32[c], maxBlock, 0.0f);
            }
        }
    }

    // DSP thread. The main input bus's channels are in; the main output
    // bus's channels come out. No allocation.
    void runBlock(int frames) noexcept
    {
        toProcessor.transferChangesTo(inChanges);
        data.numSamples = frames;
        for (int32 b = 0; b < data.numInputs; ++b) {
            data.inputs[b].silenceFlags = 0;
        }
        processor->process(data);   // ivstaudioprocessor.h: IAudioProcessor::process
        inChanges.clearQueue();
        fromProcessor.transferChangesFrom(outChanges);
        outChanges.clearQueue();
        context.continousTimeSamples += frames;
        context.projectTimeSamples += frames;
    }
};

tresult PLUGIN_API ComponentHandler::performEdit(ParamID id, ParamValue value)
{
    m_owner->toProcessor.addChange(id, value, 0);
    return kResultOk;
}

tresult PLUGIN_API ComponentHandler::restartComponent(int32 flags)
{
    // Latency is read again whenever latencyFrames() is asked; parameter
    // values are read from the controller; nothing else is reloaded.
    if ((flags & kReloadComponent) != 0) {
        qCInfo(lcPlugins) << "plugin asked for a reload; not supported, ignored";
    }
    return kResultOk;
}

QString Vst3Plugin::identifierFor(const QString& classIdHex)
{
    return QStringLiteral("vst3:") + classIdHex.toUpper();
}

QString Vst3Plugin::classIdFromIdentifier(const QString& identifier)
{
    if (!identifier.startsWith(QStringLiteral("vst3:"))) {
        return {};
    }
    return identifier.mid(5);
}

std::unique_ptr<Vst3Plugin> Vst3Plugin::load(const QString& modulePath,
                                             const QString& classIdHex,
                                             QString* error)
{
    auto fail = [error](const QString& why) -> std::unique_ptr<Vst3Plugin> {
        if (error != nullptr) {
            *error = why;
        }
        return nullptr;
    };

    std::string loadError;
    // public.sdk/source/vst/hosting/module.h:160
    auto module = VST3::Hosting::Module::create(modulePath.toStdString(), loadError);
    if (!module) {
        return fail(QString::fromStdString(loadError));
    }

    const auto& factory = module->getFactory();   // module.h:170
    factory.setHostContext(hostContext());       // module.h:118

    VST3::Hosting::ClassInfo chosen;
    bool found = false;
    for (const auto& info : factory.classInfos()) {   // module.h:124
        if (info.category() != kVstAudioEffectClass) {
            continue;
        }
        const QString id = QString::fromStdString(info.ID().toString()).toUpper();
        if (classIdHex.isEmpty() || id == classIdHex.toUpper()) {
            chosen = info;
            found = true;
            break;
        }
    }
    if (!found) {
        return fail(QStringLiteral("no audio effect %1 in %2").arg(classIdHex, modulePath));
    }

    auto impl = std::make_unique<Impl>();
    impl->module = module;
    PluginContextFactory::instance().setPluginContext(hostContext());   // plugprovider.h:98
    impl->provider = owned(new PlugProvider(factory, chosen, true));   // plugprovider.h:45
    if (!impl->provider->initialize()) {                               // plugprovider.h:48
        return fail(QStringLiteral("the plugin did not start"));
    }
    impl->component = impl->provider->getComponentPtr();
    impl->controller = impl->provider->getControllerPtr();
    impl->processor = U::cast<IAudioProcessor>(impl->component);
    if (!impl->component || !impl->processor) {
        return fail(QStringLiteral("not an audio effect"));
    }

    if (impl->controller) {
        impl->controller->setComponentHandler(&impl->handler);
        // The controller learns the component's starting state, as hosts
        // do after creating both.
        MemoryStream state;
        if (impl->component->getState(&state) == kResultOk) {
            state.seek(0, IBStream::kIBSeekSet, nullptr);
            impl->controller->setComponentState(&state);
        }
    }

    impl->descriptor.identifier = identifierFor(
        QString::fromStdString(chosen.ID().toString()));
    impl->descriptor.name = QString::fromStdString(chosen.name());
    impl->descriptor.vendor = QString::fromStdString(chosen.vendor());
    impl->descriptor.format = QStringLiteral("VST3");
    impl->descriptor.path = modulePath;

    return std::unique_ptr<Vst3Plugin>(new Vst3Plugin(std::move(impl)));
}

Vst3Plugin::Vst3Plugin(std::unique_ptr<Impl> impl) : m(std::move(impl)) {}

Vst3Plugin::~Vst3Plugin()
{
    detachEditor();
    m->view = nullptr;
    m->deactivate();
    if (m->controller) {
        m->controller->setComponentHandler(nullptr);
    }
    m->data.unprepare();
    m->processor = nullptr;
    m->component = nullptr;
    m->controller = nullptr;
    m->provider = nullptr;   // terminates and releases the plugin
    m->module = nullptr;     // last: unloads the library
}

PluginDescriptor Vst3Plugin::descriptor() const
{
    return m->descriptor;
}

bool Vst3Plugin::prepare(double sampleRate, int maxBlockFrames)
{
    m->deactivate();
    m->prepared = false;

    // Main buses stereo; others (a side chain) as they are, and switched off.
    const int32 numIn = m->component->getBusCount(kAudio, kInput);
    const int32 numOut = m->component->getBusCount(kAudio, kOutput);
    if (numOut < 1) {
        qCWarning(lcPlugins) << m->descriptor.name << "has no audio output";
        return false;
    }
    std::vector<SpeakerArrangement> ins(static_cast<size_t>(std::max(numIn, 0)));
    std::vector<SpeakerArrangement> outs(static_cast<size_t>(numOut));
    for (int32 i = 0; i < numIn; ++i) {
        m->processor->getBusArrangement(kInput, i, ins[static_cast<size_t>(i)]);
    }
    for (int32 i = 0; i < numOut; ++i) {
        m->processor->getBusArrangement(kOutput, i, outs[static_cast<size_t>(i)]);
    }

    auto tryArrangement = [&](SpeakerArrangement arr) {
        if (numIn > 0) {
            ins[0] = arr;
        }
        outs[0] = arr;
        m->processor->setBusArrangements(ins.data(), numIn, outs.data(), numOut);
        // The plugin may answer kResultFalse and still adopt something; what
        // it reports afterwards is what counts.
        SpeakerArrangement gotOut = 0;
        m->processor->getBusArrangement(kOutput, kMainBus, gotOut);
        SpeakerArrangement gotIn = arr;
        if (numIn > 0) {
            m->processor->getBusArrangement(kInput, kMainBus, gotIn);
        }
        return gotOut == arr && gotIn == arr;
    };

    if (tryArrangement(SpeakerArr::kStereo)) {
        m->mono = false;
    } else if (tryArrangement(SpeakerArr::kMono)) {
        m->mono = true;
    } else {
        qCWarning(lcPlugins) << m->descriptor.name << "takes neither stereo nor mono";
        return false;
    }

    for (int32 i = 0; i < numIn; ++i) {
        m->component->activateBus(kAudio, kInput, i, i == kMainBus);
    }
    for (int32 i = 0; i < numOut; ++i) {
        m->component->activateBus(kAudio, kOutput, i, i == kMainBus);
    }

    ProcessSetup setup{};
    setup.processMode = kRealtime;
    setup.symbolicSampleSize = kSample32;
    setup.maxSamplesPerBlock = maxBlockFrames;
    setup.sampleRate = sampleRate;
    if (m->processor->setupProcessing(setup) != kResultOk) {
        qCWarning(lcPlugins) << m->descriptor.name << "refused" << sampleRate << "Hz";
        return false;
    }

    m->maxBlock = maxBlockFrames;
    // Buffers owned by HostProcessData for every bus (processdata.h:44).
    if (!m->data.prepare(*m->component, maxBlockFrames, kSample32)) {
        return false;
    }
    if (m->data.numOutputs < 1 || m->data.outputs[kMainBus].numChannels < 1) {
        return false;
    }
    m->zeroBuses();
    m->monoScratch.assign(static_cast<size_t>(maxBlockFrames), 0.0f);

    const int32 paramCount = m->controller ? m->controller->getParameterCount() : 0;
    m->inChanges.setMaxParameters(std::max(paramCount, 1));
    m->outChanges.setMaxParameters(std::max(paramCount, 1));
    m->data.inputParameterChanges = &m->inChanges;
    m->data.outputParameterChanges = &m->outChanges;

    m->context = ProcessContext{};
    m->context.sampleRate = sampleRate;
    m->context.state = ProcessContext::kPlaying;
    m->data.processContext = &m->context;
    m->data.processMode = kRealtime;

    if (!m->activate()) {
        qCWarning(lcPlugins) << m->descriptor.name << "would not start processing";
        return false;
    }
    m->prepared = true;
    return true;
}

bool Vst3Plugin::prefersMono() const
{
    return m->mono;
}

void Vst3Plugin::processMono(float* samples, int frames) noexcept
{
    if (!m->prepared || frames <= 0 || frames > m->maxBlock) {
        return;
    }
    AudioBusBuffers& in = m->data.inputs[kMainBus];
    AudioBusBuffers& out = m->data.outputs[kMainBus];
    if (m->data.numInputs > 0) {
        for (int32 c = 0; c < in.numChannels; ++c) {
            std::copy_n(samples, frames, in.channelBuffers32[c]);
        }
    }
    m->runBlock(frames);
    std::copy_n(out.channelBuffers32[0], frames, samples);
}

void Vst3Plugin::processStereo(float* left, float* right, int frames) noexcept
{
    if (!m->prepared || frames <= 0 || frames > m->maxBlock) {
        return;
    }
    if (m->mono) {
        AudioPlugin::processStereo(left, right, frames);   // mix, processMono, copy
        return;
    }
    AudioBusBuffers& out = m->data.outputs[kMainBus];
    if (m->data.numInputs > 0) {
        AudioBusBuffers& in = m->data.inputs[kMainBus];
        std::copy_n(left, frames, in.channelBuffers32[0]);
        std::copy_n(right, frames, in.channelBuffers32[in.numChannels > 1 ? 1 : 0]);
    }
    m->runBlock(frames);
    std::copy_n(out.channelBuffers32[0], frames, left);
    std::copy_n(out.channelBuffers32[out.numChannels > 1 ? 1 : 0], frames, right);
}

void Vst3Plugin::reset() noexcept
{
    if (!m->prepared) {
        return;
    }
    m->deactivate();
    m->zeroBuses();
    m->toProcessor.removeChanges();
    if (!m->activate()) {
        m->prepared = false;
        qCWarning(lcPlugins) << m->descriptor.name << "did not restart after a reset";
    }
}

QVector<PluginParameter> Vst3Plugin::parameters() const
{
    QVector<PluginParameter> list;
    if (!m->controller) {
        return list;
    }
    const int32 count = m->controller->getParameterCount();
    for (int32 i = 0; i < count; ++i) {
        ParameterInfo info{};
        if (m->controller->getParameterInfo(i, info) != kResultOk) {
            continue;
        }
        // Ours to leave out: hidden, read-only, the plugin's own bypass (the
        // FX button is ours) and program changes.
        constexpr int32 kSkip = ParameterInfo::kIsHidden | ParameterInfo::kIsReadOnly
                                | ParameterInfo::kIsBypass | ParameterInfo::kIsProgramChange;
        if ((info.flags & kSkip) != 0) {
            continue;
        }
        PluginParameter p;
        p.id = info.id;
        p.name = fromTChar(info.title);
        p.unit = fromTChar(info.units);
        p.minValue = 0.0f;
        p.maxValue = 1.0f;
        p.defaultValue = static_cast<float>(info.defaultNormalizedValue);
        p.stepCount = info.stepCount;
        p.isSwitch = info.stepCount == 1;
        list.push_back(p);
    }
    return list;
}

float Vst3Plugin::parameterValue(quint32 id) const
{
    return m->controller ? static_cast<float>(m->controller->getParamNormalized(id)) : 0.0f;
}

void Vst3Plugin::setParameterValue(quint32 id, float value)
{
    const ParamValue v = std::clamp(static_cast<ParamValue>(value), 0.0, 1.0);
    if (m->controller) {
        m->controller->setParamNormalized(id, v);
    }
    m->toProcessor.addChange(id, v, 0);
}

QString Vst3Plugin::parameterText(quint32 id, float value) const
{
    if (!m->controller) {
        return AudioPlugin::parameterText(id, value);
    }
    String128 text{};
    if (m->controller->getParamStringByValue(id, value, text) != kResultOk) {
        return AudioPlugin::parameterText(id, value);
    }
    return fromTChar(text);
}

QByteArray Vst3Plugin::saveState() const
{
    MemoryStream componentState;
    if (m->component->getState(&componentState) != kResultOk) {
        return {};
    }
    MemoryStream controllerState;
    if (m->controller) {
        m->controller->getState(&controllerState);
    }
    QVector<QPair<quint32, double>> values;
    if (m->controller) {
        const int32 count = m->controller->getParameterCount();
        for (int32 i = 0; i < count; ++i) {
            ParameterInfo info{};
            if (m->controller->getParameterInfo(i, info) == kResultOk
                && (info.flags & ParameterInfo::kCanAutomate) != 0) {
                values.push_back({info.id, m->controller->getParamNormalized(info.id)});
            }
        }
    }
    QByteArray out;
    QDataStream ds(&out, QIODevice::WriteOnly);
    ds << kStateMagic << kStateVersion << streamBytes(componentState)
       << streamBytes(controllerState) << values;
    return out;
}

bool Vst3Plugin::restoreState(const QByteArray& state)
{
    QDataStream ds(state);
    quint32 magic = 0;
    quint32 version = 0;
    QByteArray componentBytes;
    QByteArray controllerBytes;
    QVector<QPair<quint32, double>> values;
    ds >> magic >> version >> componentBytes >> controllerBytes >> values;
    if (ds.status() != QDataStream::Ok || magic != kStateMagic || version != kStateVersion) {
        return false;
    }
    const bool wasActive = m->active;
    m->deactivate();
    MemoryStream componentStream(componentBytes.data(), componentBytes.size());
    const bool ok = m->component->setState(&componentStream) == kResultOk;
    if (ok && m->controller) {
        MemoryStream again(componentBytes.data(), componentBytes.size());
        m->controller->setComponentState(&again);
        if (!controllerBytes.isEmpty()) {
            MemoryStream controllerStream(controllerBytes.data(), controllerBytes.size());
            m->controller->setState(&controllerStream);
        }
    }
    if (ok) {
        for (const auto& [id, value] : values) {
            if (m->controller) {
                m->controller->setParamNormalized(id, value);
            }
            m->toProcessor.addChange(id, value, 0);
        }
    }
    if (wasActive) {
        m->activate();
    }
    return ok;
}

bool Vst3Plugin::hasEditor() const
{
    if (!m->viewChecked) {
        m->viewChecked = true;
        if (m->controller) {
            // ivsteditcontroller.h: createView(ViewType::kEditor)
            IPtr<IPlugView> view = owned(m->controller->createView(ViewType::kEditor));
            if (view && view->isPlatformTypeSupported(nativePlatformType()) == kResultTrue) {
                m->view = view;
            }
        }
    }
    return m->view != nullptr;
}

QSize Vst3Plugin::editorSize() const
{
    if (!hasEditor()) {
        return {};
    }
    ViewRect rect{};
    if (m->view->getSize(&rect) != kResultOk) {
        return {};
    }
    return QSize(rect.getWidth(), rect.getHeight());
}

bool Vst3Plugin::attachEditor(void* nativeParent, std::function<void(QSize)> onResize)
{
    if (nativeParent == nullptr || !hasEditor()) {
        return false;
    }
    m->frame.onResize = std::move(onResize);
    m->view->setFrame(&m->frame);
    if (m->view->attached(nativeParent, nativePlatformType()) != kResultOk) {
        m->view->setFrame(nullptr);
        m->frame.onResize = nullptr;
        return false;
    }
    m->viewAttached = true;
    return true;
}

void Vst3Plugin::detachEditor()
{
    if (!m->view || !m->viewAttached) {
        return;
    }
    m->viewAttached = false;
    m->view->removed();
    m->view->setFrame(nullptr);
    m->frame.onResize = nullptr;
    // A view is used once: the next window asks for a new one.
    m->view = nullptr;
    m->viewChecked = false;
}

void Vst3Plugin::pumpMainThread()
{
    if (!m->controller) {
        m->fromProcessor.removeChanges();
        return;
    }
    ParamID id = 0;
    ParamValue value = 0.0;
    int32 offset = 0;
    while (m->fromProcessor.getNextChange(id, value, offset)) {
        m->controller->setParamNormalized(id, value);
    }
}

int Vst3Plugin::latencyFrames() const
{
    return static_cast<int>(m->processor->getLatencySamples());
}

} // namespace NereusSDR
