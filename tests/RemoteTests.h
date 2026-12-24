#pragma once
#include "VideoExportTests.h"

// OSC and lights, over this computer's own network
struct RemoteTests
{
    std::function<void (bool, const juce::String&)> check;

    struct Ear final : juce::OSCReceiver::Listener<juce::OSCReceiver::RealtimeCallback>
    {
        Ear() { receiver.addListener (this); }
        ~Ear() override { receiver.removeListener (this); }
        void oscMessageReceived (const juce::OSCMessage& m) override
        {
            const juce::ScopedLock sl (lock);
            heard[m.getAddressPattern().toString()] = m[0].getFloat32();
            ++count;
        }
        void oscBundleReceived (const juce::OSCBundle& b) override
        {
            for (const auto& e : b)
                if (e.isMessage()) oscMessageReceived (e.getMessage());
        }
        float get (const char* address)
        {
            const juce::ScopedLock sl (lock);
            const auto it = heard.find (address);
            return it != heard.end() ? it->second : -1.0f;
        }
        juce::CriticalSection lock;
        std::map<juce::String, float> heard;
        int count = 0;
        juce::OSCReceiver receiver;
    };

    template <typename Done> static bool wait (Done&& done)
    {
        for (const auto until = juce::Time::getMillisecondCounter() + 3000; juce::Time::getMillisecondCounter() < until;)
        {
            if (done()) return true;
            VideoExportTests::runMessages();
            juce::Thread::sleep (2);
        }
        return done();
    }

    static int freePort()
    {
        juce::DatagramSocket s;
        s.bindToPort (0);
        return s.getBoundPort();
    }

    void run() const
    {
        AVProcessor plugin;
        auto& engine = plugin.engine;
        plugin.prepareToPlay (48000.0, 256);

        // Out
        Ear ear;
        const int port = freePort();
        check (ear.receiver.connect (port), "the test can listen");
        RemoteSettings s;
        s.sendOsc = true;
        s.sendPort = port;
        engine.modulation.macros[2] = 0.25f;
        engine.remote.setSettings (s);
        check (wait ([&] { return std::abs (ear.get ("/macro/3") - 0.25f) < 0.001f && ear.get ("/chroma/Cs") >= 0.0f; }), "sources go out as OSC");
        const float lfo = ear.get ("/lfo/1");
        check (wait ([&] { return std::abs (ear.get ("/lfo/1") - lfo) > 0.05f; }), "LFOs move without a window");
        check (ear.get ("/note/60") < 0.0f && ear.get ("/cc/1") < 0.0f, "single notes and controllers stay out of it");

        // In
        const auto& visual = engine.visual;
        const int bloom = visual.findParam ("post.bloom");
        s.sendOsc = false;
        s.receiveOsc = true;
        s.receivePort = freePort();
        engine.remote.setSettings (s);
        juce::OSCSender sender;
        check (sender.connect ("127.0.0.1", s.receivePort), "the test can send");
        const int osc2 = engine.bus.find ("osc.2");
        check (wait ([&]
        {
            sender.send ("/macro/8", 0.75f);
            sender.send ("/osc/2", 0.5f);
            sender.send ("/param/post.bloom", 1.0f);
            return engine.modulation.macros[7].load() == 0.75f && engine.bus.get (osc2) == 0.5f
                && visual.getBase (bloom) == visual.getParamInfo (bloom).maxVal;
        }), "macros, sources and settings listen to OSC");
        const int preset = engine.presets.getCurrentIndex();
        sender.send ("/preset", 5);
        check (wait ([&] { return engine.presets.getCurrentIndex() == 4; }) && preset != 4, "so do presets");
        sender.send ("/preset/next", 1.0f);
        sender.send ("/preset/next", 0.0f);
        check (wait ([&] { return engine.presets.getCurrentIndex() == 5; }), "a button moves on by one");

        // Nonsense changes nothing
        const auto before = engine.modulation.macros[0].load();
        for (const char* address : { "/macro/0", "/macro/9", "/macro/", "/osc/99", "/param/nothing", "/preset", "/other" })
            engine.remote.oscMessageReceived ({ address, std::numeric_limits<float>::quiet_NaN() });
        engine.remote.oscMessageReceived ({ "/macro/1", juce::String ("text") });
        engine.remote.oscMessageReceived ({ "/macro/1" });
        engine.remote.oscMessageReceived ({ "/preset", -4 });
        engine.remote.oscMessageReceived ({ "/preset", 100000 });
        check (engine.modulation.macros[0].load() == before && engine.presets.getCurrentIndex() == 5, "nonsense is ignored");

        // Two at once
        {
            AVProcessor other;
            other.engine.remote.setSettings (s);
            check (wait ([&] { return other.engine.remote.getStatus().contains ("in use"); }), "a port already in use is reported");
        }

        // Lights
        juce::DatagramSocket node;
        if (node.bindToPort (6454, "127.0.0.1"))
        {
            juce::uint8 data[600] {};
            const auto receive = [&] { return node.waitUntilReady (true, 0) == 1 ? node.read (data, sizeof (data), false) : 0; };
            s = {};
            s.artNet = true;
            s.universe = 258;
            s.firstChannel = 21;
            s.channels[0] = "macro.1";
            s.channels[15] = "macro.2";
            engine.modulation.macros[0] = 1.0f;
            engine.modulation.macros[1] = 0.5f;
            engine.remote.setSettings (s);
            int size = 0;
            check (wait ([&] { if (const int n = receive(); n > 0) size = n; return size > 0 && data[18 + 20] == 255; }), "lights are sent");
            check (size == 18 + 36 && std::memcmp (data, "Art-Net\0\0\x50\0\x0e", 12) == 0 && data[14] == 2 && data[15] == 1 && data[16] == 0 && data[17] == 36,
                   "in the form Art-Net asks for");
            check (data[18 + 35] == 128 && data[18 + 21] == 0 && data[18 + 19] == 0, "each channel follows its source");
            s.artNet = false;
            engine.remote.setSettings (s);
            check (wait ([&] { receive(); return data[18 + 20] == 0; }), "and goes dark when switched off");
        }
        else
            std::cout << "SKIP lights: another program uses the Art-Net port" << std::endl;

        // The project remembers
        s.oscHost = "10.0.0.7";
        s.channels[3] = "chroma.C#";
        engine.remote.setSettings (s);
        juce::MemoryBlock state;
        plugin.getStateInformation (state);
        AVProcessor reopened;
        reopened.setStateInformation (state.getData(), (int) state.getSize());
        check (juce::JSON::toString (reopened.engine.remote.getSettings().toVar()) == juce::JSON::toString (s.toVar()), "the project remembers it all");
        AVProcessor fresh;
        const auto off = fresh.engine.remote.getSettings();
        check (! off.sendOsc && ! off.receiveOsc && ! off.artNet, "and nothing is on until asked for");
    }
};
