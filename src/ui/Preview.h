#pragma once
#include "Theme.h"
#include "../render/Renderer.h"

// The picture, small, in the main window. While the output window is closed it is made here; while that
// window is open this shows a copy of it, so the picture is never worked out twice.
// It can be grabbed: dragging and the wheel move whatever the selected layer has to move.
class PreviewPane final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PreviewPane (Engine& e) : engine (e)
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        setTooltip ("The live picture. Drag it to move the selected layer, turn the wheel to size it, double-click for full screen.");
    }
    ~PreviewPane() override { live.reset(); }

    std::function<int()> selectedLayer;
    std::function<void()> onFullScreen;

    // 30 times a second
    void update (bool outputOpen)
    {
        const bool wanted = engine.window.preview && ! outputOpen && isShowing();
        if (wanted && live == nullptr)
        {
            live = std::make_unique<Live> (engine);
            addAndMakeVisible (live->surface);
            live->surface.setBounds (getWidth() / 2, getHeight() / 2, 2, 2); // the smallest thing a graphics context can sit on; the picture covers it
            live->context.attachTo (live->surface);
        }
        else if (! wanted && live != nullptr)
            live.reset();
        engine.preview.large = getWidth() > 270;
        if (live != nullptr)
            live->context.triggerRepaint();

        if (wheelTicks > 0 && --wheelTicks == 0)
            engine.endEdit ("Move the picture");

        const int v = engine.preview.version.load();
        const bool off = ! engine.window.preview;
        if (v != shownVersion || off != shownOff)
        {
            shownVersion = v;
            shownOff = off;
            {
                const juce::ScopedLock sl (engine.preview.lock);
                picture = engine.preview.image;
            }
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        juce::Path shape;
        shape.addRoundedRectangle (r, 6.0f);
        g.saveState();
        g.reduceClipRegion (shape);
        g.fillAll (juce::Colours::black);
        if (! shownOff && picture.isValid())
            g.drawImage (picture, r, juce::RectanglePlacement::centred);
        g.restoreState();

        const auto note = [&] (const juce::String& text, juce::Rectangle<int> where)
        {
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillRoundedRectangle (where.toFloat(), 4.0f);
            g.setColour (avtheme::textBright);
            g.setFont (avtheme::font (11.0f));
            g.drawFittedText (text, where.reduced (6, 0), juce::Justification::centred, 1);
        };
        if (shownOff)
            note ("Live picture off. Click to switch on", getLocalBounds().withSizeKeepingCentre (getWidth() - 12, 22));
        else if (! picture.isValid())
            note ("Starting the picture...", getLocalBounds().withSizeKeepingCentre (getWidth() - 12, 22));
        else if (isMouseOver (true) && hint().isNotEmpty())
            note (hint(), getLocalBounds().removeFromBottom (24).reduced (4, 2));
        g.setColour (avtheme::border);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            m.addItem (1, "Live picture in this window", true, engine.window.preview);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [self = juce::Component::SafePointer<PreviewPane> (this)] (int res)
            {
                if (self != nullptr && res == 1)
                    self->engine.window.preview = ! self->engine.window.preview;
            });
            return;
        }
        if (! engine.window.preview)
        {
            engine.window.preview = true;
            return;
        }
        const auto h = handles();
        if (h.x.isEmpty() && h.y.isEmpty())
            return;
        dragging = true;
        engine.beginEdit();
        startX = value (h.x);
        startY = value (h.y);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging)
            return;
        const auto h = handles();
        const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
        const float dx = fine * (float) e.getDistanceFromDragStartX() / (float) juce::jmax (1, getWidth());
        const float dy = fine * (float) -e.getDistanceFromDragStartY() / (float) juce::jmax (1, getHeight());
        set (h.x, startX + dx * h.perWidth, h.wraps);
        set (h.y, startY + dy * h.perHeight, false);
        if (h.x.isNotEmpty())
            engine.setStatus (say (h.x) + (h.y.isNotEmpty() ? ", " + say (h.y) : juce::String()));
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (std::exchange (dragging, false))
            engine.endEdit ("Move the picture");
    }

    void mouseDoubleClick (const juce::MouseEvent&) override { if (onFullScreen) onFullScreen(); }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const auto h = handles();
        if (! engine.window.preview || h.wheel.isEmpty() || dragging)
            return;
        engine.beginEdit();
        wheelTicks = 15; // a pause ends the undo step
        const float dir = h.wheelInverted ? -1.0f : 1.0f;
        set (h.wheel, value (h.wheel) * std::exp (dir * w.deltaY * (w.isReversed ? -0.6f : 0.6f)), false);
        engine.setStatus (say (h.wheel));
    }

private:
    struct Live
    {
        explicit Live (Engine& e) : renderer (e, context)
        {
            surface.setInterceptsMouseClicks (false, false);
            renderer.setPreview (Renderer::Preview::only);
            context.setOpenGLVersionRequired (juce::OpenGLContext::openGL3_2);
            context.setRenderer (&renderer);
            context.setComponentPaintingEnabled (false);
            context.setContinuousRepainting (false);
        }
        ~Live() { context.detach(); }
        juce::Component surface;
        juce::OpenGLContext context;
        Renderer renderer;
    };

    // What dragging and the wheel change
    struct Handles { juce::String x, y, wheel; float perWidth = 1.0f, perHeight = 1.0f; bool wraps = false, wheelInverted = false; };
    Handles handles() const
    {
        const int id = selectedLayer ? selectedLayer() : -1;
        if (id < 0 || ! engine.visual.isLayerActive (id))
            return {};
        const auto p = engine.visual.getLayerPrefix (id) + ".";
        const float pi = juce::MathConstants<float>::pi;
        switch (engine.visual.getLayerType (id))
        {
            case LayerType::Scene3D:   return { p + "camOrbit", p + "camHeight", p + "camdist", -pi, -12.0f, true, true };
            case LayerType::Text:      return { p + "posX", p + "posY", p + "size", 2.5f, 2.5f };
            case LayerType::Spectrum:  return { p + "rotation", p + "posY", p + "size", pi, 2.0f, true };
            case LayerType::Shader2D:  return { p + "paramA", p + "paramB", p + "scale", 1.0f, 1.0f };
            case LayerType::Fill:      return { p + "angle", p + "brightness", p + "scale", pi, 2.0f, true };
            case LayerType::VideoLoop: return { {}, {}, p + "zoom" };
            case LayerType::WebcamFX:  return { {}, {}, p + "scale" };
            default:                   return {};
        }
    }

    juce::String hint() const
    {
        const int id = selectedLayer ? selectedLayer() : -1;
        if (id < 0 || ! engine.visual.isLayerActive (id))
            return {};
        switch (engine.visual.getLayerType (id))
        {
            case LayerType::Scene3D:   return "Drag: turn the camera.  Wheel: distance";
            case LayerType::Text:      return "Drag: move the text.  Wheel: size";
            case LayerType::Spectrum:  return "Drag: move and turn.  Wheel: size";
            case LayerType::Shader2D:  return "Drag: morph A and B.  Wheel: scale";
            case LayerType::Fill:      return "Drag: angle, brightness.  Wheel: scale";
            case LayerType::VideoLoop: return "Wheel: zoom";
            case LayerType::WebcamFX:  return "Wheel: scale";
            default:                   return {};
        }
    }

    float value (const juce::String& id) const { return id.isEmpty() ? 0.0f : engine.visual.getBase (engine.visual.findParam (id)); }

    void set (const juce::String& id, float v, bool wraps)
    {
        const int i = id.isEmpty() ? -1 : engine.visual.findParam (id);
        if (i < 0)
            return;
        const auto& info = engine.visual.getParamInfo (i);
        if (wraps)
        {
            const float span = info.maxVal - info.minVal;
            v = info.minVal + std::fmod (std::fmod (v - info.minVal, span) + span, span);
        }
        engine.visual.setBase (i, juce::jlimit (info.minVal, info.maxVal, v));
    }

    juce::String say (const juce::String& id) const
    {
        const auto& info = engine.visual.getParamInfo (engine.visual.findParam (id));
        return info.name + " " + avtext::valueText (avtext::unitOf (info), value (id));
    }

    Engine& engine;
    std::unique_ptr<Live> live;
    juce::Image picture;
    int shownVersion = -1, wheelTicks = 0;
    bool shownOff = false, dragging = false;
    float startX = 0.0f, startY = 0.0f;
};
