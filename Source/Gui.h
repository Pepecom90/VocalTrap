#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// Componentes de interfaz reutilizables: colores, estilo, knobs, paneles y medidores.
namespace gui
{
using namespace juce;
using APVTS = AudioProcessorValueTreeState;

namespace col
{
inline const Colour bg        { 0xff0c0d12 };
inline const Colour panel     { 0xff151720 };
inline const Colour panelEdge { 0xff252938 };
inline const Colour field     { 0xff1c1f2c };
inline const Colour text      { 0xffe9ebf5 };
inline const Colour dim       { 0xff8a90a8 };
inline const Colour tune      { 0xffff4d94 };
inline const Colour harm      { 0xffb57bff };
inline const Colour eq        { 0xff35e0a1 };
inline const Colour comp      { 0xffffb347 };
inline const Colour delay     { 0xff4cc3ff };
inline const Colour rev       { 0xff8f9bff };
inline const Colour assist    { 0xffffe066 };
}

inline Font uiFont (float size, bool bold = false)
{
    return Font (FontOptions (size, bold ? Font::bold : Font::plain));
}

// ---------------------------------------------------------------------------------------------
class VozLookAndFeel : public LookAndFeel_V4
{
public:
    VozLookAndFeel()
    {
        setColour (ComboBox::backgroundColourId, col::field);
        setColour (ComboBox::outlineColourId, col::panelEdge);
        setColour (ComboBox::textColourId, col::text);
        setColour (ComboBox::arrowColourId, col::dim);
        setColour (PopupMenu::backgroundColourId, Colour (0xff1a1d29));
        setColour (PopupMenu::textColourId, col::text);
        setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff2c3150));
        setColour (Label::textColourId, col::text);
        setColour (Slider::textBoxTextColourId, col::text);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
        setColour (TextButton::buttonColourId, col::field);
        setColour (TextButton::textColourOffId, col::text);
        setColour (TextButton::textColourOnId, col::text);
    }

    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s) override
    {
        auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float d = jmin (b.getWidth(), b.getHeight());
        const auto c = b.getCentre();
        const float r = d * 0.5f;
        const Colour acc = s.findColour (Slider::rotarySliderFillColourId);
        const float ang = a0 + pos * (a1 - a0);
        const float arcR = r - 2.0f;

        Path track; track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
        g.setColour (Colour (0xff262a3a));
        g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

        float from = a0;
        if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0) // knobs bipolares: el arco sale del centro (0)
            from = a0 + (float) ((0.0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) * (a1 - a0);
        Path val; val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (from, ang), jmax (from, ang), true);
        g.setColour (acc);
        g.strokePath (val, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

        const float br = r - 8.0f;
        g.setColour (Colour (0xff1f2332));
        g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
        g.setColour (Colour (0xff2f3550));
        g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.0f);

        Path p; p.addRoundedRectangle (-1.5f, -br + 2.0f, 3.0f, br * 0.5f, 1.5f);
        g.setColour (Colours::white);
        g.fillPath (p, AffineTransform::rotation (ang).translated (c.x, c.y));
    }

    void drawToggleButton (Graphics& g, ToggleButton& b, bool hover, bool) override
    {
        const Colour acc = b.findColour (ToggleButton::tickColourId);
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        g.setColour (on ? acc.withAlpha (0.18f) : col::field);
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (on ? acc : col::panelEdge.brighter (hover ? 0.3f : 0.0f));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
        const float dot = r.getHeight() * 0.38f;
        g.setColour (on ? acc : col::dim);
        g.fillEllipse (r.getX() + 8.0f, r.getCentreY() - dot * 0.5f, dot, dot);
        g.setColour (on ? col::text : col::dim);
        g.setFont (uiFont (jmin (13.0f, r.getHeight() * 0.62f), true));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (8.0f + dot + 4.0f), Justification::centredLeft);
    }

    void drawButtonBackground (Graphics& g, Button& b, const Colour& bg, bool hover, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (bg.brighter (down ? 0.25f : (hover ? 0.12f : 0.0f)));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (r, 7.0f, 1.0f);
    }

    Font getComboBoxFont (ComboBox&) override { return uiFont (14.0f); }
    Font getTextButtonFont (TextButton&, int) override { return uiFont (14.0f, true); }
};

// ---------------------------------------------------------------------------------------------
//  Knob con etiqueta y valor
class Knob : public Component
{
public:
    Knob (APVTS& apvts, const char* id, const String& name, Colour accent)
    {
        label.setText (name, dontSendNotification);
        label.setJustificationType (Justification::centred);
        label.setFont (uiFont (12.5f, true));
        label.setColour (Label::textColourId, col::dim);
        addAndMakeVisible (label);

        slider.setSliderStyle (Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (Slider::TextBoxBelow, false, 84, 17);
        slider.setColour (Slider::rotarySliderFillColourId, accent);
        slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        slider.setPopupDisplayEnabled (false, false, nullptr);
        addAndMakeVisible (slider);

        attachment = std::make_unique<APVTS::SliderAttachment> (apvts, id, slider);
        if (auto* p = apvts.getParameter (id))
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }

    void resized() override
    {
        auto b = getLocalBounds();
        label.setBounds (b.removeFromTop (16));
        slider.setBounds (b);
    }

    Slider slider;
    Label label;

private:
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

// Interruptor tipo "pastilla" ligado a un parametro booleano
class Toggle : public ToggleButton
{
public:
    Toggle (APVTS& apvts, const char* id, const String& text, Colour accent)
    {
        setButtonText (text);
        setColour (ToggleButton::tickColourId, accent);
        attachment = std::make_unique<APVTS::ButtonAttachment> (apvts, id, *this);
    }

private:
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

// Lista desplegable ligada a un parametro de tipo "choice"
class Choice : public ComboBox
{
public:
    Choice (APVTS& apvts, const char* id)
    {
        if (auto* p = dynamic_cast<AudioParameterChoice*> (apvts.getParameter (id)))
            addItemList (p->choices, 1);
        attachment = std::make_unique<APVTS::ComboBoxAttachment> (apvts, id, *this);
    }

private:
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

// ---------------------------------------------------------------------------------------------
//  Panel con titulo y (opcional) interruptor de encendido
class Panel : public Component
{
public:
    Panel (const String& t, Colour c) : title (t), accent (c) {}

    void addPower (APVTS& apvts, const char* id)
    {
        power = std::make_unique<Toggle> (apvts, id, "ON", accent);
        addAndMakeVisible (*power);
    }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (col::panel);
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (r, 12.0f, 1.0f);
        g.setColour (accent);
        g.fillRoundedRectangle (r.getX() + 14.0f, r.getY() + 12.0f, 4.0f, 16.0f, 2.0f);
        g.setColour (col::text);
        g.setFont (uiFont (15.0f, true));
        g.drawText (title, (int) r.getX() + 26, (int) r.getY() + 9, getWidth() - 110, 22, Justification::centredLeft);
    }

    void resized() override
    {
        if (power != nullptr) power->setBounds (getWidth() - 66, 10, 54, 22);
        layoutContent();
    }

    Rectangle<int> content() const { return getLocalBounds().reduced (10, 8).withTrimmedTop (34); }

    // Reparte componentes en una cuadricula uniforme
    static void grid (Rectangle<int> area, int cols, int rows, std::vector<Component*> items)
    {
        const int cw = area.getWidth() / jmax (1, cols), ch = area.getHeight() / jmax (1, rows);
        int i = 0;
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols && i < (int) items.size(); ++c, ++i)
                if (items[(size_t) i] != nullptr)
                    items[(size_t) i]->setBounds (area.getX() + c * cw, area.getY() + r * ch, cw, ch);
    }

protected:
    virtual void layoutContent() {}
    String title;
    Colour accent;
    std::unique_ptr<Toggle> power;
};

// ---------------------------------------------------------------------------------------------
inline String midiName (int midi)
{
    return String (vt::kNoteNames[((midi % 12) + 12) % 12]) + String (midi / 12 - 1);
}

//  Afinador: nota detectada, nota objetivo y desviacion en cents
class NoteMeter : public Component, private Timer
{
public:
    explicit NoteMeter (VozTrapAudioProcessor& p) : proc (p) { startTimerHz (30); }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (col::field);
        g.fillRoundedRectangle (r, 8.0f);

        if (det <= 0.0f)
        {
            g.setColour (col::dim);
            g.setFont (uiFont (15.0f));
            g.drawText ("Sin voz detectada", r, Justification::centred);
            return;
        }

        auto top = r.reduced (10.0f, 6.0f);
        auto bar = top.removeFromBottom (top.getHeight() * 0.38f);
        g.setColour (col::text);
        g.setFont (uiFont (jmin (34.0f, top.getHeight() * 0.95f), true));
        g.drawText (midiName ((int) tgt), top.removeFromLeft (top.getWidth() * 0.4f), Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (uiFont (13.0f));
        const float cents = (det - tgt) * 100.0f;
        g.drawText ("cantas: " + midiName ((int) std::lround (det)) + String::formatted ("  %+.0f cents", cents) + "\nafinado a: " + midiName ((int) tgt),
                    top, Justification::centredLeft);

        // Barra de desviacion (-100..+100 cents)
        const float cx = bar.getCentreX();
        g.setColour (col::panelEdge);
        g.fillRoundedRectangle (bar.withSizeKeepingCentre (bar.getWidth(), 5.0f), 2.5f);
        g.setColour (col::dim);
        for (int t = -2; t <= 2; ++t)
            g.fillRect (cx + t * bar.getWidth() * 0.22f - 0.5f, bar.getCentreY() - 6.0f, 1.0f, 12.0f);
        const float pos = cx + jlimit (-1.0f, 1.0f, cents / 100.0f) * bar.getWidth() * 0.44f;
        const bool close = std::fabs (cents) < 12.0f;
        g.setColour (close ? col::eq : col::tune);
        g.fillEllipse (pos - 6.0f, bar.getCentreY() - 6.0f, 12.0f, 12.0f);
    }

private:
    void timerCallback() override
    {
        const float d = proc.meterDetectedMidi.load(), t = proc.meterTargetMidi.load();
        if (d <= 0.0f) { det = 0.0f; repaint(); return; }
        det = det <= 0.0f ? d : det + 0.35f * (d - det);
        tgt = t;
        repaint();
    }

    VozTrapAudioProcessor& proc;
    float det = 0.0f, tgt = 0.0f;
};

//  Curva de respuesta del ecualizador
class EqCurve : public Component, private Timer
{
public:
    EqCurve (VozTrapAudioProcessor& p) : proc (p) { startTimerHz (20); }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (col::field);
        g.fillRoundedRectangle (r, 8.0f);
        auto a = r.reduced (8.0f, 6.0f);

        auto xOf = [&] (double f) { return a.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * a.getWidth(); };
        auto yOf = [&] (double db) { return a.getCentreY() - (float) (db / 15.0) * a.getHeight() * 0.5f; };

        g.setColour (col::panelEdge);
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
            g.drawVerticalLine ((int) xOf (f), a.getY(), a.getBottom());
        for (double db : { -12.0, -6.0, 0.0, 6.0, 12.0 })
            g.drawHorizontalLine ((int) yOf (db), a.getX(), a.getRight());

        auto get = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
        vt::EqSettings s;
        s.hpf = get (pid::hpf); s.lowGain = get (pid::lowGain); s.mudFreq = get (pid::mudFreq); s.mudGain = get (pid::mudGain);
        s.presFreq = get (pid::presFreq); s.presGain = get (pid::presGain); s.airGain = get (pid::airGain);
        const bool on = get (pid::eqOn) > 0.5f;

        Path p;
        const int N = (int) a.getWidth();
        for (int i = 0; i <= N; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, (double) i / N);
            const float y = jlimit (a.getY(), a.getBottom(), yOf (vt::eqResponseDb (s, f, proc.currentSampleRate())));
            if (i == 0) p.startNewSubPath (a.getX(), y); else p.lineTo (a.getX() + (float) i, y);
        }
        Path fill (p);
        fill.lineTo (a.getRight(), yOf (0.0)); fill.lineTo (a.getX(), yOf (0.0)); fill.closeSubPath();
        g.setColour (col::eq.withAlpha (on ? 0.14f : 0.05f));
        g.fillPath (fill);
        g.setColour (on ? col::eq : col::dim);
        g.strokePath (p, PathStrokeType (2.0f));
    }

private:
    void timerCallback() override { repaint(); }
    VozTrapAudioProcessor& proc;
};

//  Medidor vertical de reduccion de ganancia
class GrMeter : public Component, private Timer
{
public:
    GrMeter (VozTrapAudioProcessor& p, Colour c) : proc (p), accent (c) { startTimerHz (30); }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        auto lab = r.removeFromTop (14.0f);
        g.setColour (col::dim);
        g.setFont (uiFont (11.5f, true));
        g.drawText ("GR", lab, Justification::centred);
        auto bar = r.withTrimmedBottom (16.0f).reduced (r.getWidth() * 0.3f, 0.0f);
        g.setColour (col::field);
        g.fillRoundedRectangle (bar, 4.0f);
        const float h = jlimit (0.0f, 1.0f, -gr / 18.0f) * bar.getHeight();
        g.setColour (accent);
        g.fillRoundedRectangle (bar.withHeight (h), 4.0f);
        g.setColour (col::text);
        g.setFont (uiFont (12.0f));
        g.drawText (String (gr, 1), r.removeFromBottom (16.0f), Justification::centred);
    }

private:
    void timerCallback() override
    {
        const float v = proc.meterGainReduction.load();
        gr = v < gr ? v : gr + 0.2f * (v - gr);
        repaint();
    }
    VozTrapAudioProcessor& proc;
    Colour accent;
    float gr = 0.0f;
};

//  Medidor horizontal de nivel de pico
class LevelMeter : public Component, private Timer
{
public:
    LevelMeter (std::atomic<float>& src, const String& n) : source (src), name (n) { startTimerHz (30); }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (col::dim);
        g.setFont (uiFont (11.5f, true));
        g.drawText (name, r.removeFromLeft (30.0f), Justification::centredLeft);
        auto bar = r.reduced (0.0f, r.getHeight() * 0.3f);
        g.setColour (col::field);
        g.fillRoundedRectangle (bar, 3.0f);
        const float f = jlimit (0.0f, 1.0f, (level + 60.0f) / 60.0f);
        g.setColour (level > -1.0f ? Colour (0xffff4d4d) : (level > -9.0f ? col::comp : col::eq));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * f), 3.0f);
    }

private:
    void timerCallback() override
    {
        const float v = source.load();
        level = v > level ? v : level - 1.2f + 0.0f * v;
        repaint();
    }
    std::atomic<float>& source;
    String name;
    float level = -100.0f;
};

} // namespace gui
