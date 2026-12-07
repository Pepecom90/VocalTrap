#include "PluginEditor.h"

using namespace gui;

namespace
{
// Reparte un rectangulo en columnas con anchos proporcionales
std::vector<Rectangle<int>> splitColumns (Rectangle<int> area, std::vector<float> weights, int gap)
{
    std::vector<Rectangle<int>> out;
    float total = 0.0f;
    for (float w : weights) total += w;
    const int usable = area.getWidth() - gap * ((int) weights.size() - 1);
    for (size_t i = 0; i < weights.size(); ++i)
    {
        const int w = (i + 1 == weights.size()) ? area.getWidth() : (int) std::round (usable * weights[i] / total);
        out.push_back (area.removeFromLeft (w));
        area.removeFromLeft (gap);
    }
    return out;
}

void styleSmallLabel (Label& l, const String& text)
{
    l.setText (text, dontSendNotification);
    l.setFont (uiFont (11.5f, true));
    l.setColour (Label::textColourId, col::dim);
}
} // namespace

// =============================================================================================
//  AUTO-TUNE
// =============================================================================================
class VozTrapAudioProcessorEditor::TunePanel : public Panel
{
public:
    explicit TunePanel (VozTrapAudioProcessor& p)
        : Panel ("AUTO-TUNE", col::tune),
          keyBox (p.apvts, pid::key), scaleBox (p.apvts, pid::scale), meter (p),
          speed (p.apvts, pid::speed, "Velocidad", col::tune),
          amount (p.apvts, pid::amount, "Cantidad", col::tune),
          human (p.apvts, pid::humanize, "Humanizar", col::tune)
    {
        addPower (p.apvts, pid::tuneOn);
        styleSmallLabel (keyLabel, "TONO"); styleSmallLabel (scaleLabel, "ESCALA");
        for (Component* c : std::initializer_list<Component*> { &keyBox, &scaleBox, &meter, &speed, &amount, &human, &keyLabel, &scaleLabel })
            addAndMakeVisible (c);
    }

private:
    void layoutContent() override
    {
        auto a = content();
        auto top = a.removeFromTop ((int) (a.getHeight() * 0.44f));
        auto left = top.removeFromLeft ((int) (top.getWidth() * 0.42f));
        top.removeFromLeft (10);
        meter.setBounds (top);
        const int h = left.getHeight() / 2;
        auto r1 = left.removeFromTop (h), r2 = left;
        keyLabel.setBounds (r1.removeFromTop (14)); keyBox.setBounds (r1.removeFromTop (28));
        scaleLabel.setBounds (r2.removeFromTop (14)); scaleBox.setBounds (r2.removeFromTop (28));
        grid (a, 3, 1, { &speed, &amount, &human });
    }

    Choice keyBox, scaleBox;
    Label keyLabel, scaleLabel;
    NoteMeter meter;
    Knob speed, amount, human;
};

// =============================================================================================
//  ARMONIAS
// =============================================================================================
class VozTrapAudioProcessorEditor::HarmonyPanel : public Panel
{
public:
    explicit HarmonyPanel (VozTrapAudioProcessor& p)
        : Panel (juce::String::fromUTF8 ("ARMONÍAS"), col::harm),
          v1 (p.apvts, pid::h1On, "VOZ 1", col::harm), v2 (p.apvts, pid::h2On, "VOZ 2", col::harm), v3 (p.apvts, pid::h3On, "VOZ 3", col::harm),
          i1 (p.apvts, pid::h1Int, "Intervalo", col::harm), l1 (p.apvts, pid::h1Lvl, "Nivel", col::harm), p1 (p.apvts, pid::h1Pan, "Pan", col::harm),
          i2 (p.apvts, pid::h2Int, "Intervalo", col::harm), l2 (p.apvts, pid::h2Lvl, "Nivel", col::harm), p2 (p.apvts, pid::h2Pan, "Pan", col::harm),
          i3 (p.apvts, pid::h3Int, "Intervalo", col::harm), l3 (p.apvts, pid::h3Lvl, "Nivel", col::harm), p3 (p.apvts, pid::h3Pan, "Pan", col::harm),
          human (p.apvts, pid::hHuman, "Humanizar", col::harm)
    {
        addPower (p.apvts, pid::harmOn);
        for (Component* c : std::initializer_list<Component*> { &v1, &v2, &v3, &i1, &l1, &p1, &i2, &l2, &p2, &i3, &l3, &p3, &human })
            addAndMakeVisible (c);
        styleSmallLabel (hint, juce::String::fromUTF8 ("Los intervalos se ajustan a la escala (3ª/5ª/octava)."));
        addAndMakeVisible (hint);
    }

private:
    void layoutContent() override
    {
        auto a = content();
        hint.setBounds (a.removeFromBottom (14));
        auto right = a.removeFromRight ((int) (a.getWidth() * 0.2f));
        human.setBounds (right.withSizeKeepingCentre (right.getWidth(), jmin (right.getHeight(), 110)));
        const int rowH = a.getHeight() / 3;
        Toggle* tg[3] = { &v1, &v2, &v3 };
        Component* rows[3][3] = { { &i1, &l1, &p1 }, { &i2, &l2, &p2 }, { &i3, &l3, &p3 } };
        for (int r = 0; r < 3; ++r)
        {
            auto row = a.removeFromTop (rowH);
            tg[r]->setBounds (row.removeFromLeft (84).withSizeKeepingCentre (80, 26));
            grid (row, 3, 1, { rows[r][0], rows[r][1], rows[r][2] });
        }
    }

    Toggle v1, v2, v3;
    Knob i1, l1, p1, i2, l2, p2, i3, l3, p3, human;
    Label hint;
};

// =============================================================================================
//  EQ
// =============================================================================================
class VozTrapAudioProcessorEditor::EqPanel : public Panel
{
public:
    explicit EqPanel (VozTrapAudioProcessor& p)
        : Panel ("ECUALIZADOR", col::eq), curve (p),
          hpf (p.apvts, pid::hpf, "Corte graves", col::eq), low (p.apvts, pid::lowGain, "Graves", col::eq),
          mudF (p.apvts, pid::mudFreq, "Lodo Hz", col::eq), mudG (p.apvts, pid::mudGain, "Lodo dB", col::eq),
          presF (p.apvts, pid::presFreq, "Presencia Hz", col::eq), presG (p.apvts, pid::presGain, "Presencia dB", col::eq),
          air (p.apvts, pid::airGain, "Aire", col::eq)
    {
        addPower (p.apvts, pid::eqOn);
        for (Component* c : std::initializer_list<Component*> { &curve, &hpf, &low, &mudF, &mudG, &presF, &presG, &air }) addAndMakeVisible (c);
    }

private:
    void layoutContent() override
    {
        auto a = content();
        curve.setBounds (a.removeFromTop ((int) (a.getHeight() * 0.34f)));
        a.removeFromTop (4);
        grid (a, 4, 2, { &hpf, &low, &mudF, &mudG, &presF, &presG, &air });
    }

    EqCurve curve;
    Knob hpf, low, mudF, mudG, presF, presG, air;
};

// =============================================================================================
//  COMPRESOR + DE-ESSER
// =============================================================================================
class VozTrapAudioProcessorEditor::CompPanel : public Panel
{
public:
    explicit CompPanel (VozTrapAudioProcessor& p)
        : Panel ("COMPRESOR + DE-ESSER", col::comp), gr (p, col::comp),
          thr (p.apvts, pid::thresh, "Umbral", col::comp), ratio (p.apvts, pid::ratio, "Ratio", col::comp),
          att (p.apvts, pid::attack, "Ataque", col::comp), rel (p.apvts, pid::release, juce::String::fromUTF8 ("Liberación"), col::comp),
          mk (p.apvts, pid::makeup, "Ganancia", col::comp), mix (p.apvts, pid::compMix, "Mezcla", col::comp),
          ds (p.apvts, pid::deess, "De-esser", col::comp), dsF (p.apvts, pid::deessFreq, "De-ess Hz", col::comp)
    {
        addPower (p.apvts, pid::compOn);
        for (Component* c : std::initializer_list<Component*> { &gr, &thr, &ratio, &att, &rel, &mk, &mix, &ds, &dsF }) addAndMakeVisible (c);
    }

private:
    void layoutContent() override
    {
        auto a = content();
        gr.setBounds (a.removeFromLeft (46));
        grid (a, 4, 2, { &thr, &ratio, &att, &rel, &mk, &mix, &ds, &dsF });
    }

    GrMeter gr;
    Knob thr, ratio, att, rel, mk, mix, ds, dsF;
};

// =============================================================================================
//  DELAY
// =============================================================================================
class VozTrapAudioProcessorEditor::DelayPanel : public Panel
{
public:
    explicit DelayPanel (VozTrapAudioProcessor& p)
        : Panel ("DELAY", col::delay),
          sync (p.apvts, pid::dSync, "Sync", col::delay), ping (p.apvts, pid::dPing, "Ping-pong", col::delay), div (p.apvts, pid::dDiv),
          time (p.apvts, pid::dTime, "Tiempo", col::delay), fb (p.apvts, pid::dFb, "Feedback", col::delay),
          tone (p.apvts, pid::dTone, "Tono", col::delay), duck (p.apvts, pid::dDuck, "Ducking", col::delay),
          mix (p.apvts, pid::dMix, "Mezcla", col::delay)
    {
        addPower (p.apvts, pid::delayOn);
        for (Component* c : std::initializer_list<Component*> { &sync, &ping, &div, &time, &fb, &tone, &duck, &mix }) addAndMakeVisible (c);
    }

private:
    void layoutContent() override
    {
        auto a = content();
        auto top = a.removeFromTop (30);
        auto w = top.getWidth();
        sync.setBounds (top.removeFromLeft (w * 32 / 100).reduced (2, 2));
        ping.setBounds (top.removeFromLeft (w * 36 / 100).reduced (2, 2));
        div.setBounds (top.reduced (2, 2));
        a.removeFromTop (4);
        grid (a, 3, 2, { &time, &fb, &tone, &duck, &mix });
    }

    Toggle sync, ping;
    Choice div;
    Knob time, fb, tone, duck, mix;
};

// =============================================================================================
//  REVERB
// =============================================================================================
class VozTrapAudioProcessorEditor::ReverbPanel : public Panel
{
public:
    explicit ReverbPanel (VozTrapAudioProcessor& p)
        : Panel ("REVERB", col::rev),
          size (p.apvts, pid::rSize, juce::String::fromUTF8 ("Tamaño"), col::rev), decay (p.apvts, pid::rDecay, "Decaimiento", col::rev),
          pre (p.apvts, pid::rPre, "Pre-delay", col::rev), damp (p.apvts, pid::rDamp, "Agudos", col::rev),
          low (p.apvts, pid::rLow, "Corte graves", col::rev), mix (p.apvts, pid::rMix, "Mezcla", col::rev)
    {
        addPower (p.apvts, pid::revOn);
        for (Component* c : std::initializer_list<Component*> { &size, &decay, &pre, &damp, &low, &mix }) addAndMakeVisible (c);
    }

private:
    void layoutContent() override { grid (content(), 3, 2, { &size, &decay, &pre, &damp, &low, &mix }); }
    Knob size, decay, pre, damp, low, mix;
};

// =============================================================================================
//  ASISTENTE
// =============================================================================================
class VozTrapAudioProcessorEditor::AssistPanel : public Panel, private juce::Timer
{
public:
    explicit AssistPanel (VozTrapAudioProcessor& p)
        : Panel ("ASISTENTE", col::assist), proc (p)
    {
        listen.setButtonText ("ESCUCHAR");
        apply.setButtonText ("APLICAR AJUSTES");
        apply.setEnabled (false);
        info.setJustificationType (Justification::topLeft);
        info.setFont (uiFont (13.0f));
        info.setColour (Label::textColourId, col::text);
        info.setText (juce::String::fromUTF8 ("Pulsa ESCUCHAR y canta o rapea 10–20 s sobre tu beat. "
                                              "Detecto la tonalidad y te propongo compresor y EQ según tu voz."), dontSendNotification);
        for (Component* c : std::initializer_list<Component*> { &listen, &apply, &info }) addAndMakeVisible (c);

        listen.onClick = [this]
        {
            if (! proc.assistRunning())
            {
                proc.assistStart();
                listen.setButtonText ("DETENER");
                apply.setEnabled (false);
            }
            else
            {
                proc.assistStop();
                listen.setButtonText ("ESCUCHAR");
                showResult();
            }
        };
        apply.onClick = [this] { proc.assistApply (result); };
        startTimerHz (8);
    }

private:
    void layoutContent() override
    {
        auto a = content();
        auto buttons = a.removeFromBottom (34);
        listen.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (2, 0));
        apply.setBounds (buttons.reduced (2, 0));
        a.removeFromBottom (6);
        info.setBounds (a);
    }

    void timerCallback() override
    {
        if (! proc.assistRunning()) return;
        info.setText (juce::String::fromUTF8 ("Escuchando…  ") + String (proc.assistSeconds(), 1) + " s  (con voz: "
                      + String (proc.assistVoicedSeconds(), 1) + " s)\n\n"
                      + juce::String::fromUTF8 ("Canta o rapea con la pista sonando. Necesito al menos 5 s con voz; con 15–20 s es más preciso."),
                      dontSendNotification);
    }

    void showResult()
    {
        result = proc.assistResult();
        if (! result.valid)
        {
            info.setText (juce::String::fromUTF8 ("No escuché suficiente voz (solo ") + String (result.voicedSeconds, 1)
                              + " s). Sube la entrada o canta más tiempo y vuelve a intentarlo.", dontSendNotification);
            return;
        }
        auto hz = [] (float f) { return String ((int) std::round (f)) + " Hz"; };
        String t;
        t << "Tono: " << vt::kNoteNames[result.key] << (result.minor ? " menor" : " mayor")
          << " (confianza " << String ((int) std::round (result.keyConfidence * 100.0f)) << "%)\n"
          << "Rango de voz: " << hz (result.f0Low) << " - " << hz (result.f0High) << "\n"
          << "Compresor: umbral " << String (result.thresholdDb, 1) << " dB, " << String (result.ratio, 1) << ":1, ganancia +" << String (result.makeupDb, 1) << " dB\n"
          << "EQ: corte " << hz (result.hpfHz) << ", lodo " << String (result.mudGainDb, 1) << " dB, presencia " << String (result.presGainDb, 1)
          << " dB, aire " << String (result.airGainDb, 1) << " dB\n"
          << "De-esser: " << String ((int) std::round (result.deEss * 100.0f)) << "%\n\n"
          << juce::String::fromUTF8 ("Son sugerencias: ajusta de oído. Si ya sabes el tono del beat, ponlo a mano.");
        info.setText (t, dontSendNotification);
        apply.setEnabled (true);
    }

    VozTrapAudioProcessor& proc;
    TextButton listen, apply;
    Label info;
    vt::AssistResult result;
};

// =============================================================================================
//  EDITOR
// =============================================================================================
VozTrapAudioProcessorEditor::VozTrapAudioProcessorEditor (VozTrapAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);

    tune    = std::make_unique<TunePanel> (p);
    harmony = std::make_unique<HarmonyPanel> (p);
    assist  = std::make_unique<AssistPanel> (p);
    eq      = std::make_unique<EqPanel> (p);
    comp    = std::make_unique<CompPanel> (p);
    delay   = std::make_unique<DelayPanel> (p);
    reverb  = std::make_unique<ReverbPanel> (p);
    for (Component* c : std::initializer_list<Component*> { tune.get(), harmony.get(), assist.get(), eq.get(), comp.get(), delay.get(), reverb.get() })
        addAndMakeVisible (c);

    for (int i = 0; i < p.getNumPrograms(); ++i) presetBox.addItem (p.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (jmax (0, p.getCurrentProgram()), dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedItemIndex()); lastProgram = proc.getCurrentProgram(); };
    addAndMakeVisible (presetBox);

    auto setupGain = [this, &p] (Slider& s, Label& l, const String& text, const char* id, std::unique_ptr<APVTS::SliderAttachment>& att)
    {
        s.setColour (Slider::trackColourId, col::tune);
        s.setColour (Slider::thumbColourId, col::text);
        s.setColour (Slider::backgroundColourId, col::field);
        s.setTextBoxStyle (Slider::TextBoxRight, false, 70, 18);
        styleSmallLabel (l, text);
        addAndMakeVisible (s); addAndMakeVisible (l);
        att = std::make_unique<APVTS::SliderAttachment> (p.apvts, id, s);
        s.setDoubleClickReturnValue (true, 0.0);
    };
    setupGain (inSlider, inLabel, "ENTRADA", pid::inGain, inAtt);
    setupGain (outSlider, outLabel, "SALIDA", pid::outGain, outAtt);
    inMeter  = std::make_unique<LevelMeter> (p.meterIn, "");
    outMeter = std::make_unique<LevelMeter> (p.meterOut, "");
    addAndMakeVisible (*inMeter); addAndMakeVisible (*outMeter);

    styleSmallLabel (latencyLabel, "");
    latencyLabel.setJustificationType (Justification::centredLeft);
    addAndMakeVisible (latencyLabel);

    setResizable (true, true);
    setResizeLimits (900, 580, 1800, 1180);
    getConstrainer()->setFixedAspectRatio (1180.0 / 760.0);
    setSize (1180, 760);
    startTimerHz (4);
    timerCallback();
}

VozTrapAudioProcessorEditor::~VozTrapAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void VozTrapAudioProcessorEditor::timerCallback()
{
    const int prog = proc.getCurrentProgram();
    if (prog != lastProgram)
    {
        lastProgram = prog;
        presetBox.setSelectedItemIndex (jmax (0, prog), dontSendNotification);
    }
    const double ms = 1000.0 * proc.latencyInSamples() / jmax (1.0, proc.currentSampleRate());
    latencyLabel.setText ("Latencia: " + String (ms, 1) + " ms (el DAW la compensa)", dontSendNotification);
}

void VozTrapAudioProcessorEditor::paint (Graphics& g)
{
    g.fillAll (col::bg);
    auto header = getLocalBounds().reduced (14, 10).removeFromTop (62);
    g.setColour (col::text);
    g.setFont (uiFont (30.0f, true));
    g.drawText ("VOZ", header.getX(), header.getY(), 70, 40, Justification::centredLeft);
    g.setColour (col::tune);
    g.drawText ("TRAP", header.getX() + 66, header.getY(), 90, 40, Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (uiFont (12.0f));
    g.drawText (juce::String::fromUTF8 ("Cadena vocal para reggaetón y trap"), header.getX() + 2, header.getY() + 36, 260, 18, Justification::centredLeft);
}

void VozTrapAudioProcessorEditor::resized()
{
    auto b = getLocalBounds().reduced (14, 10);
    auto header = b.removeFromTop (62);
    b.removeFromTop (6);

    // Cabecera: [titulo 270][presets][latencia] ........ [entrada / salida]
    header.removeFromLeft (270);
    auto right = header.removeFromRight (380);
    auto rowIn = right.removeFromTop (30), rowOut = right.removeFromTop (30);
    inLabel.setBounds (rowIn.removeFromLeft (56)); inMeter->setBounds (rowIn.removeFromRight (70)); inSlider.setBounds (rowIn);
    outLabel.setBounds (rowOut.removeFromLeft (56)); outMeter->setBounds (rowOut.removeFromRight (70)); outSlider.setBounds (rowOut);
    presetBox.setBounds (header.removeFromTop (32).removeFromLeft (310).reduced (0, 0));
    latencyLabel.setBounds (header.removeFromTop (22).withTrimmedLeft (2));

    const int gap = 10;
    auto row1 = b.removeFromTop ((int) ((b.getHeight() - gap) * 0.47f));
    b.removeFromTop (gap);
    auto c1 = splitColumns (row1, { 4.3f, 3.9f, 2.8f }, gap);
    tune->setBounds (c1[0]); harmony->setBounds (c1[1]); assist->setBounds (c1[2]);
    auto c2 = splitColumns (b, { 3.2f, 3.0f, 2.6f, 2.2f }, gap);
    eq->setBounds (c2[0]); comp->setBounds (c2[1]); delay->setBounds (c2[2]); reverb->setBounds (c2[3]);
}
