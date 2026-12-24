#pragma once
#include "../core/SignalBus.h"
#include "../core/VisualState.h"
#include "../modulation/ModulationSystem.h"
#include "../presets/PresetManager.h"
#include <juce_osc/juce_osc.h>
#include <array>
#include <atomic>
#include <functional>
#include <vector>

struct RemoteSettings
{
    bool sendOsc = false, receiveOsc = false, artNet = false; // all off until asked for
    juce::String oscHost { "127.0.0.1" }, artNetHost { "127.0.0.1" };
    int sendPort = 9000, receivePort = 9001;
    int universe = 0, firstChannel = 1;
    static constexpr int numChannels = 16;
    std::array<juce::String, numChannels> channels; // the source that drives each light channel, or nothing

    juce::var toVar() const
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("sendOsc", sendOsc);
        o->setProperty ("receiveOsc", receiveOsc);
        o->setProperty ("artNet", artNet);
        o->setProperty ("oscHost", oscHost);
        o->setProperty ("artNetHost", artNetHost);
        o->setProperty ("sendPort", sendPort);
        o->setProperty ("receivePort", receivePort);
        o->setProperty ("universe", universe);
        o->setProperty ("firstChannel", firstChannel);
        juce::Array<juce::var> list;
        for (const auto& c : channels) list.add (c);
        o->setProperty ("channels", list);
        return juce::var (o);
    }

    static RemoteSettings fromVar (const juce::var& v)
    {
        RemoteSettings s;
        const auto port = [&] (const char* name, int fallback) { const int p = v.getProperty (name, fallback); return p >= 1 && p <= 65535 ? p : fallback; };
        s.sendOsc = v.getProperty ("sendOsc", false);
        s.receiveOsc = v.getProperty ("receiveOsc", false);
        s.artNet = v.getProperty ("artNet", false);
        s.oscHost = v.getProperty ("oscHost", s.oscHost).toString();
        s.artNetHost = v.getProperty ("artNetHost", s.artNetHost).toString();
        s.sendPort = port ("sendPort", s.sendPort);
        s.receivePort = port ("receivePort", s.receivePort);
        s.universe = juce::jlimit (0, 32767, (int) v.getProperty ("universe", 0));
        s.firstChannel = juce::jlimit (1, 512 - numChannels + 1, (int) v.getProperty ("firstChannel", 1));
        if (const auto* list = v.getProperty ("channels", {}).getArray())
            for (int i = 0; i < juce::jmin (numChannels, list->size()); ++i)
                s.channels[(size_t) i] = (*list)[i].toString();
        return s;
    }
};

// Talks to other programs and to lights:
//   sends every source as OSC (audio.kick becomes /audio/kick), 30 times a second
//   listens for OSC: /macro/1 ... /macro/8, /osc/1 ... /osc/8 (sources of their own), /preset, /preset/next,
//   /preset/previous, and /param/<setting>, e.g. /param/post.bloom
//   sends sixteen DMX channels over Art-Net, each following a source
// Everything here runs on the message thread; only the settings may be read and changed from elsewhere.
class Remote final : private juce::OSCReceiver::Listener<juce::OSCReceiver::MessageLoopCallback>
{
public:
    Remote (SignalBus& b, VisualState& v, ModulationSystem& m, PresetManager& p)
        : bus (b), visual (v), modulation (m), presets (p)
    {
        for (int i = 0; i < 8; ++i)
            sOsc[(size_t) i] = bus.add ("osc." + juce::String (i + 1));
    }

    ~Remote() override
    {
        if (receiver != nullptr)
            receiver->removeListener (this);
        blackout();
    }

    RemoteSettings getSettings() const { const juce::ScopedLock sl (lock); return settings; }
    void setSettings (const RemoteSettings& s) { const juce::ScopedLock sl (lock); settings = s; changed = true; }
    juce::String getStatus() const { return status; } // message thread

    // 30 times a second
    void tick()
    {
        if (changed.exchange (false))
            apply();
        if (! active.sendOsc && ! active.artNet)
            return;

        // The LFOs, drum triggers and so on only move while a window shows them; keep them going without one
        const auto now = juce::Time::getMillisecondCounter();
        const auto last = modulation.lastTick.load (std::memory_order_relaxed);
        if (last == lastOwnTick || now - last > 100)
        {
            modulation.tick (last == lastOwnTick ? (float) (now - last) * 0.001f : 0.033f);
            lastOwnTick = modulation.lastTick.load (std::memory_order_relaxed);
        }

        if (active.sendOsc) sendSignals();
        if (active.artNet)  sendLights (false);
    }

    void oscMessageReceived (const juce::OSCMessage& message) override
    {
        const auto address = message.getAddressPattern().toString();
        const auto number = [&] (float fallback)
        {
            if (message.isEmpty()) return fallback;
            const float v = message[0].isFloat32() ? message[0].getFloat32() : message[0].isInt32() ? (float) message[0].getInt32() : fallback;
            return std::isfinite (v) ? v : fallback;
        };
        const auto last = address.fromLastOccurrenceOf ("/", false, false);
        if (address.startsWith ("/macro/") || address.startsWith ("/osc/"))
        {
            const int i = last.getIntValue() - 1;
            const float v = number (-1.0f);
            if (! juce::isPositiveAndBelow (i, 8) || v < 0.0f)
                return;
            if (address.startsWith ("/macro/")) modulation.macros[(size_t) i] = juce::jmin (1.0f, v);
            else                                bus.set (sOsc[(size_t) i], juce::jmin (1.0f, v));
        }
        else if (address == "/preset")
        {
            const int i = (int) juce::jlimit (0.0f, 100000.0f, number (0.0f)) - 1;
            if (juce::isPositiveAndBelow (i, (int) presets.getPresets().size()))
                presets.loadPreset (i);
        }
        // Buttons send a 1 when pressed and a 0 when let go
        else if (address == "/preset/next")     { if (number (1.0f) > 0.0f) presets.nextPreset(); }
        else if (address == "/preset/previous") { if (number (1.0f) > 0.0f) presets.prevPreset(); }
        else if (address.startsWith ("/param/"))
        {
            const int i = visual.findParam (last);
            const float v = number (-1.0f);
            if (i >= 0 && v >= 0.0f)
            {
                const auto& info = visual.getParamInfo (i);
                visual.setBase (i, info.minVal + (info.maxVal - info.minVal) * juce::jmin (1.0f, v));
            }
        }
    }

    // audio.kick -> /audio/kick; chroma.C# -> /chroma/Cs, as OSC doesn't allow a # there
    static juce::String oscAddress (const juce::String& signal) { return "/" + signal.replaceCharacter ('.', '/').replace ("#", "s"); }

private:
    void apply()
    {
        const auto before = active;
        active = getSettings();
        juce::StringArray notes;

        if (receiver != nullptr)
        {
            receiver->removeListener (this);
            receiver.reset();
        }
        if (active.receiveOsc)
        {
            receiver = std::make_unique<juce::OSCReceiver> ("AudioVisualizer OSC");
            receiver->addListener (this);
            notes.add (receiver->connect (active.receivePort) ? "Listening on port " + juce::String (active.receivePort)
                                                              : "Port " + juce::String (active.receivePort) + " is in use by another program");
        }

        sender.disconnect();
        if (active.sendOsc)
        {
            if (signals.empty())
                for (int i = 0; i < bus.size(); ++i)
                    if (const auto& name = bus.getName (i); ! name.startsWith ("note.") && ! name.startsWith ("cc.") && ! name.startsWith ("osc."))
                        signals.push_back ({ i, juce::OSCAddressPattern (oscAddress (name)), -1000.0f });
            for (auto& s : signals)
                s.sent = -1000.0f;
            sending = active.oscHost.isNotEmpty() && sender.connect (active.oscHost, active.sendPort);
            notes.add (sending ? "Sending to " + active.oscHost + ":" + juce::String (active.sendPort) : juce::String ("Can't send there"));
        }

        if (before.artNet && (! active.artNet || before.artNetHost != active.artNetHost || before.universe != active.universe
                              || before.firstChannel != active.firstChannel))
        {
            const auto wanted = active;
            active = before;
            blackout();
            active = wanted;
        }
        if (active.artNet)
        {
            if (lights == nullptr)
                lights = std::make_unique<juce::DatagramSocket> (true);
            for (size_t i = 0; i < channelIndex.size(); ++i)
                channelIndex[i] = bus.find (active.channels[i]);
            notes.add ("Lights on universe " + juce::String (active.universe));
        }
        status = notes.isEmpty() ? juce::String ("Everything here is off") : notes.joinIntoString (juce::String::fromUTF8 ("  \xc2\xb7  "));
    }

    void sendSignals()
    {
        if (! sending)
            return;
        // What has changed; and everything once a second, for whoever starts listening later
        const bool all = ++sinceAll >= 30;
        if (all) sinceAll = 0;
        juce::OSCBundle bundle;
        const auto send = [&]
        {
            if (bundle.size() > 0) sender.send (bundle);
            bundle = {};
        };
        for (auto& s : signals)
        {
            const float v = bus.get (s.index);
            if (! all && std::abs (v - s.sent) < 0.002f)
                continue;
            s.sent = v;
            bundle.addElement (juce::OSCMessage (s.address, v));
            if (bundle.size() >= 32) // fits into one network packet
                send();
        }
        send();
    }

    void sendLights (bool dark)
    {
        if (lights == nullptr || active.artNetHost.isEmpty())
            return;
        std::array<juce::uint8, 18 + 512> packet { 'A', 'r', 't', '-', 'N', 'e', 't', 0,
                                                   0x00, 0x50,   // ArtDmx
                                                   0, 14 };      // protocol version
        packet[12] = sequence = (juce::uint8) (sequence == 255 ? 1 : sequence + 1);
        packet[14] = (juce::uint8) (active.universe & 0xff);
        packet[15] = (juce::uint8) (active.universe >> 8);
        const int first = active.firstChannel - 1;
        const int length = (first + RemoteSettings::numChannels + 1) & ~1;
        packet[16] = (juce::uint8) (length >> 8);
        packet[17] = (juce::uint8) (length & 0xff);
        if (! dark)
            for (size_t i = 0; i < channelIndex.size(); ++i)
                packet[(size_t) (18 + first) + i] = (juce::uint8) juce::roundToInt (255.0f * juce::jlimit (0.0f, 1.0f, bus.get (channelIndex[i])));
        lights->write (active.artNetHost, 6454, packet.data(), 18 + length);
        lit = ! dark;
    }

    void blackout()
    {
        if (lit)
            sendLights (true);
    }

    SignalBus& bus;
    VisualState& visual;
    ModulationSystem& modulation;
    PresetManager& presets;
    std::array<int, 8> sOsc {};

    mutable juce::CriticalSection lock;
    RemoteSettings settings, active;
    std::atomic<bool> changed { false };
    juce::String status { "Everything here is off" };

    struct Signal { int index; juce::OSCAddressPattern address; float sent; };
    std::vector<Signal> signals;
    juce::OSCSender sender;
    std::unique_ptr<juce::OSCReceiver> receiver;
    bool sending = false;
    int sinceAll = 0;

    std::unique_ptr<juce::DatagramSocket> lights;
    std::array<int, RemoteSettings::numChannels> channelIndex {};
    juce::uint8 sequence = 0;
    bool lit = false;

    juce::uint32 lastOwnTick = 1;
};
