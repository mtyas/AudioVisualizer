#pragma once
#include "../core/Engine.h"
#include <cmath>
#include <map>

// Words and units for people: the ids inside ("scene.pulse", "env.1") stay as they are, because
// projects, presets, scripts and OSC use them, but the window only shows what is written here.
namespace avtext
{
inline juce::String groupName (const juce::String& prefix)
{
    static const std::map<juce::String, juce::String> names {
        { "audio", "Sound" }, { "band", "Spectrum bands" }, { "env", "Envelopes" }, { "lfo", "LFOs" }, { "chaos", "Chaos" },
        { "seq", "Step sequencers" }, { "macro", "Macros" }, { "midi", "MIDI" }, { "cc", "MIDI controllers" },
        { "pose", "Body (webcam)" }, { "cam", "Camera" }, { "host", "DAW transport" }, { "loop", "Live loop" }, { "video", "Video" },
        { "clock", "Tempo clocks" }, { "noise", "Noise & random" }, { "time", "Time" }, { "mouse", "Mouse (output window)" },
        { "beat", "Beat heard in the music" }, { "key", "Key heard in the music" }, { "chroma", "Notes heard in the music" },
        { "osc", "OSC from other programs" } };
    const auto it = names.find (prefix);
    return it != names.end() ? it->second : prefix;
}

inline juce::String bandRange (int band)
{
    const auto edge = [] (int i) { return 30.0 * std::pow (16000.0 / 30.0, i / 16.0); };
    const auto hz = [] (double f) { return f < 1000.0 ? juce::String (juce::roundToInt (f)) : juce::String (f / 1000.0, 1) + "k"; };
    return hz (edge (band)) + "-" + hz (edge (band + 1)) + " Hz";
}

// "audio.kick" -> "Kick"
inline juce::String sourceName (const juce::String& id)
{
    static const std::map<juce::String, juce::String> names {
        { "audio.rms", "Loudness" }, { "audio.peak", "Peak level" }, { "audio.env", "Sound envelope" }, { "audio.transient", "Hits (transients)" },
        { "audio.centroid", "Tone: dark to bright" }, { "audio.flux", "Spectrum change" }, { "audio.mid", "Mid level" }, { "audio.side", "Side level" },
        { "audio.width", "Stereo width" }, { "audio.sc1", "Sidechain 1 level" }, { "audio.sc2", "Sidechain 2 level" }, { "audio.left", "Left level" },
        { "audio.right", "Right level" }, { "audio.correlation", "Stereo correlation" }, { "audio.noisiness", "Noisiness" }, { "audio.rolloff", "Top end" },
        { "audio.subBass", "Sub bass" }, { "audio.bass", "Bass" }, { "audio.lowMid", "Low mids" }, { "audio.highMid", "High mids" },
        { "audio.presence", "Presence" }, { "audio.brilliance", "Air" }, { "audio.kick", "Kick" }, { "audio.snare", "Snare" }, { "audio.hat", "Hi-hat" },
        { "audio.peakHold", "Peak hold" },
        { "beat.phase", "Beat position" }, { "beat.pulse", "Beat pulse" }, { "beat.bpm", "Tempo heard" }, { "beat.confidence", "Beat certainty" },
        { "key.tonic", "Key note" }, { "key.minor", "Minor key" }, { "key.confidence", "Key certainty" },
        { "midi.gate", "Note held" }, { "midi.note", "Note pitch" }, { "midi.velocity", "Velocity" }, { "midi.count", "Number of notes" },
        { "midi.pitchbend", "Pitch bend" }, { "midi.trigger", "Note start" }, { "midi.aftertouch", "Aftertouch" }, { "midi.modwheel", "Mod wheel" },
        { "midi.sustain", "Sustain pedal" }, { "cc.1", "CC 1 (mod wheel)" }, { "cc.74", "CC 74 (brightness)" },
        { "video.loaded", "Video loaded" }, { "video.pos", "Video position" }, { "loop.pos", "Loop position" }, { "loop.recording", "Loop recording" },
        { "cam.active", "Camera on" }, { "cam.motion", "Camera movement" }, { "cam.x", "Movement left-right" }, { "cam.y", "Movement up-down" },
        { "cam.brightness", "Camera brightness" }, { "pose.headX", "Head left-right" }, { "pose.headY", "Head height" },
        { "pose.leftHandX", "Left hand left-right" }, { "pose.leftHandY", "Left hand height" }, { "pose.rightHandX", "Right hand left-right" },
        { "pose.rightHandY", "Right hand height" }, { "pose.handSpread", "Hands apart" }, { "pose.bodyLean", "Body lean" },
        { "pose.gestureWave", "Waving" }, { "pose.proximity", "Closeness" },
        { "host.bpm", "DAW tempo" }, { "host.beat", "DAW beat position" }, { "host.playing", "DAW playing" },
        { "mouse.x", "Mouse left-right" }, { "mouse.y", "Mouse height" }, { "mouse.down", "Mouse button" },
        { "chaos.lorenzX", "Lorenz X" }, { "chaos.lorenzY", "Lorenz Y" }, { "chaos.lorenzZ", "Lorenz Z" }, { "chaos.rossler", "Rossler" },
        { "chaos.duffing", "Duffing" }, { "chaos.drift1", "Slow drift 1" }, { "chaos.drift2", "Slow drift 2" },
        { "clock.beat", "Beat ramp" }, { "clock.2beat", "2-beat ramp" }, { "clock.bar", "Bar ramp" }, { "clock.2bar", "2-bar ramp" },
        { "clock.4bar", "4-bar ramp" }, { "clock.triBeat", "Beat triangle" }, { "clock.sineBar", "Bar sine" }, { "clock.pulse", "Beat flash" },
        { "noise.slow", "Slow noise" }, { "noise.medium", "Medium noise" }, { "noise.fast", "Fast noise" }, { "noise.perBeat", "Random each beat" },
        { "time.minute", "One-minute ramp" }, { "time.slowSine", "Slow sine (20 s)" }, { "time.fastSine", "Fast sine (2 s)" } };
    if (const auto it = names.find (id); it != names.end())
        return it->second;
    const auto prefix = id.upToFirstOccurrenceOf (".", false, false), rest = id.fromFirstOccurrenceOf (".", false, false);
    if (prefix == "env")    return "Envelope " + rest;
    if (prefix == "lfo")    return "LFO " + rest;
    if (prefix == "seq")    return "Sequencer " + rest;
    if (prefix == "macro")  return "Macro " + rest;
    if (prefix == "osc")    return "OSC " + rest;
    if (prefix == "chroma") return "Note " + rest;
    if (prefix == "note")   return "Key " + juce::MidiMessage::getMidiNoteName (rest.getIntValue(), true, true, 3);
    if (prefix == "cc")     return "CC " + rest;
    if (prefix == "band")   return "Band " + juce::String (rest.getIntValue() + 1) + " (" + bandRange (rest.getIntValue()) + ")";
    return id;
}

// Sources in groups. Item ids are firstId + the place in the list.
inline void fillSourceMenu (juce::PopupMenu& menu, const juce::StringArray& sources, int firstId, const juce::String& ticked = {})
{
    std::vector<std::pair<juce::String, juce::PopupMenu>> groups;
    std::map<juce::String, bool> hasTicked;
    for (int i = 0; i < sources.size(); ++i)
    {
        const auto prefix = sources[i].upToFirstOccurrenceOf (".", false, false);
        auto it = std::find_if (groups.begin(), groups.end(), [&] (const auto& g) { return g.first == prefix; });
        if (it == groups.end())
        {
            groups.emplace_back (prefix, juce::PopupMenu());
            it = groups.end() - 1;
        }
        it->second.addItem (firstId + i, sourceName (sources[i]), true, sources[i] == ticked);
        hasTicked[prefix] = hasTicked[prefix] || sources[i] == ticked;
    }
    // What is used most comes first
    const juce::StringArray order { "audio", "band", "lfo", "env", "seq", "macro", "clock", "midi", "cc", "note", "beat", "key", "chroma", "noise", "chaos", "time", "mouse", "cam", "pose", "video", "loop", "host", "osc" };
    std::stable_sort (groups.begin(), groups.end(), [&order] (const auto& x, const auto& y)
    {
        const auto at = [&order] (const juce::String& p) { const int i = order.indexOf (p); return i < 0 ? order.size() : i; };
        return at (x.first) < at (y.first);
    });
    for (auto& g : groups)
        menu.addSubMenu (groupName (g.first), g.second, true, juce::Image(), hasTicked[g.first]);
}

// "3D Scene: Audio pulse"
inline juce::String destinationName (const Engine& e, const juce::String& id)
{
    const int i = e.visual.findParam (id);
    if (i < 0)
        return id;
    const auto& info = e.visual.getParamInfo (i);
    return (info.category == "Post FX" ? juce::String ("Style") : info.category) + ": " + info.name;
}

// ---------------------------------------------------------------------------------------------
// Values
// ---------------------------------------------------------------------------------------------
enum class Unit { Percent, Degrees, Turn, Times, Count, Number, Position, Beats, Zoom, SpinPerFrame, SpinSpeed };

inline Unit unitOf (const ParamInfo& p)
{
    const auto& id = p.id;
    const auto suffix = id.fromLastOccurrenceOf (".", false, false);
    if (id == "post.feedbackZoom")   return Unit::Zoom;
    if (id == "post.feedbackRotate") return Unit::SpinPerFrame;
    if (suffix == "syncBeats")       return Unit::Beats;
    if (p.step == 1.0f)              return Unit::Count;
    if (suffix == "hue" || suffix == "hueA" || suffix == "hueB" || suffix == "tintHue" || suffix == "duoHueA" || suffix == "duoHueB"
        || suffix == "hueShift" || suffix == "colorShift")
        return Unit::Turn;
    if (suffix == "camOrbit" || suffix == "rotation" || suffix == "angle") return Unit::Degrees;
    if (suffix.startsWith ("spin"))  return Unit::SpinSpeed;
    if (suffix == "posX" || suffix == "posY" || suffix == "twirl") return Unit::Position;
    if (suffix == "camdist" || suffix == "camHeight") return Unit::Number;
    if (suffix == "speed" || suffix == "zoom" || suffix == "scale" || suffix == "size" || suffix == "spread" || suffix == "gain")
        return Unit::Times;
    return Unit::Percent;
}

inline bool isHue (const ParamInfo& p)
{
    const auto suffix = p.id.fromLastOccurrenceOf (".", false, false);
    return unitOf (p) == Unit::Turn && suffix != "hueShift" && suffix != "colorShift";
}

inline juce::String number (double v, int places)
{
    auto s = places <= 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, places);
    if (s.startsWithChar ('-') && s.containsOnly ("-0."))
        s = s.substring (1); // no "-0.0"
    return s;
}

inline juce::String valueText (Unit u, double v)
{
    static const juce::String degree (juce::CharPointer_UTF8 ("\xc2\xb0"));
    const double deg = 180.0 / juce::MathConstants<double>::pi;
    switch (u)
    {
        case Unit::Percent:      return number (v * 100.0, 0) + " %";
        case Unit::Turn:         return number (v * 360.0, 0) + degree;
        case Unit::Degrees:      return number (v * deg, 0) + degree;
        case Unit::SpinSpeed:    return number (v * deg, 0) + degree + "/s";
        case Unit::SpinPerFrame: return number (v * deg, 2) + degree;
        case Unit::Zoom:         return number (v * 100.0, 1) + " %";
        case Unit::Position:     return number (v * 100.0, 0);
        case Unit::Times:        return number (v, 2) + " x";
        case Unit::Beats:        return number (v, 0) + (juce::roundToInt (v) == 1 ? " beat" : " beats");
        case Unit::Count:        return number (v, 0);
        case Unit::Number:       break;
    }
    return number (v, 1);
}

inline double textValue (Unit u, const juce::String& t)
{
    const double v = t.trim().replaceCharacter (',', '.').getDoubleValue();
    const double rad = juce::MathConstants<double>::pi / 180.0;
    switch (u)
    {
        case Unit::Percent:
        case Unit::Zoom:
        case Unit::Position:     return v / 100.0;
        case Unit::Turn:         return v / 360.0;
        case Unit::Degrees:
        case Unit::SpinSpeed:
        case Unit::SpinPerFrame: return v * rad;
        default:                 return v;
    }
}

inline juce::String timeText (double seconds)
{
    return seconds < 1.0 ? number (seconds * 1000.0, seconds < 0.01 ? 1 : 0) + " ms" : number (seconds, 2) + " s";
}

// "250", "250 ms", "0.25 s", "1.5s": a bare number is milliseconds
inline double textTime (const juce::String& t)
{
    const auto s = t.trim().toLowerCase().replaceCharacter (',', '.');
    const double v = s.getDoubleValue();
    return s.endsWith ("s") && ! s.endsWith ("ms") ? v : v / 1000.0;
}

inline juce::String hertzText (double hz)
{
    return hz >= 1000.0 ? number (hz / 1000.0, 2) + " kHz" : number (hz, hz < 10.0 ? 2 : 0) + " Hz";
}

inline double textHertz (const juce::String& t)
{
    const auto s = t.trim().toLowerCase().replaceCharacter (',', '.');
    return s.getDoubleValue() * (s.contains ("k") ? 1000.0 : 1.0);
}

inline juce::String shortcut (const juce::String& key)
{
   #if JUCE_MAC
    return "Cmd+" + key;
   #else
    return "Ctrl+" + key;
   #endif
}
} // namespace avtext
