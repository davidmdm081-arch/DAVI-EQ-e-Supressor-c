#include "PluginEditor.h"

namespace
{
constexpr int kW = 1022, kH = 622;
const float scales[] = { 0.5f, 0.75f, 1.0f, 1.5f };
const juce::uint32 accents[] = { 0xff38bdf8, 0xffb7791f, 0xffbe3455 };
const juce::uint32 bandColour[] = { 0xff10b981, 0xff06b6d4, 0xff8b5cf6, 0xffec4899, 0xfff59e0b, 0xfff43f5e };
juce::String U (const char* s) { return juce::String::fromUTF8 (s); }
juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
juce::String clockText (int s) { return juce::String (s / 60).paddedLeft ('0', 2) + ":" + juce::String (s % 60).paddedLeft ('0', 2); }
juce::String hz (float f) { return f >= 1000 ? juce::String (f / 1000.0f, 1) + "k" : juce::String (juce::roundToInt (f)) + " Hz"; }
}

DarkLook::DarkLook()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff141821));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff2a303d));
    setColour (juce::ComboBox::textColourId, juce::Colour (0xffd5dbe6));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff141821));
}

void DarkLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float from, float to, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const auto c = area.getCentre();
    const float r = area.getWidth() * 0.5f, angle = from + pos * (to - from);
    g.setColour (juce::Colour (0xff171b24)); g.fillEllipse (area);
    g.setColour (juce::Colour (0xff2b3240)); g.drawEllipse (area, 1.0f);
    juce::Path arc;
    arc.addCentredArc (c.x, c.y, r - 6, r - 6, 0.0f, from, angle, true);
    g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
    g.strokePath (arc, juce::PathStrokeType (3.0f));
    g.drawLine ({ c.getPointOnCircumference (r - 10, angle), c.getPointOnCircumference (r - 4, angle) }, 2.0f);
}

void DarkLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    const auto area = b.getLocalBounds().toFloat().reduced (0.5f);
    const auto a = b.findColour (juce::TextButton::buttonOnColourId);
    const bool on = b.getToggleState();
    g.setColour (on ? a.withAlpha (0.28f) : juce::Colour (over ? 0xff1d222e : 0xff151923));
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (on ? a : juce::Colour (0xff2a303d));
    g.drawRoundedRectangle (area, 5.0f, 1.0f);
}

PrismaEditor::PrismaEditor (PrismaProcessor& proc)
    : AudioProcessorEditor (proc), panel (proc, [this] (float s) { setScale (s); })
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, kW, kH);
    setScale ((float) proc.apvts.state.getProperty ("scale", 1.0f));
}

void PrismaEditor::setScale (float s)
{
    panel.setTransform (juce::AffineTransform::scale (s));
    setSize (juce::roundToInt (kW * s), juce::roundToInt (kH * s));
}

juce::Colour Panel::accent() const { return juce::Colour (accents[juce::jlimit (0, 2, (int) p.apvts.state.getProperty ("theme", 0))]); }

void Panel::addKnob (const juce::String& id, const juce::String& label, int x, int y, juce::uint32 colour)
{
    auto* k = knobs.add (new Knob());
    k->id = id; k->label = label; k->centre = { x, y };
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    k->slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (colour));
    addAndMakeVisible (k->slider);
    k->link = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, k->slider);
}

juce::String Panel::text (const juce::String& id) const
{
    const float v = p.value (id);
    if (id.startsWithChar ('f') || id == "target") return hz (v);
    if (id.startsWithChar ('q')) return juce::String (v, 1);
    if (id == "depth" || id == "smix") return juce::String (juce::roundToInt (v * 100)) + "%";
    if (id == "drive") return juce::String (juce::roundToInt (v / 24.0f * 100)) + "%";
    if (id == "sharp") return juce::String (v * 5.0f, 1);
    return (v >= 0 ? "+" : "") + juce::String (v, 1) + " dB";
}

void Panel::style (juce::TextButton& b, juce::uint32 colour, const juce::String& param)
{
    b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (colour));
    b.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff9aa3b5));
    b.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    addAndMakeVisible (b);
    if (param.isNotEmpty())
    {
        b.setClickingTogglesState (true);
        buttonLinks.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, param, b));
    }
}

Panel::Panel (PrismaProcessor& proc, std::function<void (float)> onScale) : p (proc)
{
    setLookAndFeel (&look);

    // EQ: ganhos na primeira linha, frequencias e Q na segunda.
    addKnob ("f0", "1: HPF", 65, 420, bandColour[0]);
    const char* gainNames[] = { "2: LOW", "3: MID1", "4: MID2", "5: HIGH" };
    for (int i = 1; i <= 4; ++i) addKnob ("g" + juce::String (i), gainNames[i - 1], 65 + i * 78, 420, bandColour[i]);
    addKnob ("f5", "6: LPF", 455, 420, bandColour[5]);
    const char* ids[] = { "f1", "f2", "q2", "f3", "q3", "f4", "out" };
    const char* names[] = { "LOW HZ", "MID1 HZ", "MID1 Q", "MID2 HZ", "MID2 Q", "HIGH HZ", "OUT" };
    const juce::uint32 cols[] = { bandColour[1], bandColour[2], bandColour[2], bandColour[3], bandColour[3], bandColour[4], 0xffffffff };
    for (int i = 0; i < 7; ++i) addKnob (ids[i], names[i], 61 + i * 66, 504, cols[i]);
    addKnob ("depth", "DEPTH", 564, 460, bandColour[5]);
    addKnob ("sharp", "SHARP", 635, 460, bandColour[5]);
    addKnob ("target", "TARGET", 706, 460, bandColour[5]);
    addKnob ("drive", "DRIVE", 833, 444, bandColour[4]);
    addKnob ("smix", "MIX", 939, 444, bandColour[4]);

    auto combo = [this] (juce::ComboBox& box, const juce::String& param, const juce::StringArray& items)
    {
        box.addItemList (items, 1);
        addAndMakeVisible (box);
        comboLinks.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, param, box));
    };
    combo (profile, "profile", { U ("Alvo: Equilíbrio Limpo"), "Alvo: Voz em destaque", "Alvo: Mais graves", "Alvo: Mais brilho" });
    combo (mode, "mode", { "Soft", "Medium", "Hard" });
    combo (satType, "stype", { "Tape (Fita)", U ("Warm Tube (Válvula)"), "Clip" });

    for (int i = 0; i < kNumPresets; ++i) preset.addItem (U (kPresets[i].nome), i + 1);
    preset.setTextWhenNothingSelected ("-- Presets --");
    preset.onChange = [this] { p.applyPreset (preset.getSelectedId() - 1); };
    addAndMakeVisible (preset);

    size.addItemList ({ "50%", "75%", "100%", "150%" }, 1);
    const float current = (float) p.apvts.state.getProperty ("scale", 1.0f);
    for (int i = 0; i < 4; ++i)
        if (juce::approximatelyEqual (current, scales[i])) size.setSelectedId (i + 1, juce::dontSendNotification);
    size.onChange = [this, onScale]
    {
        const float s = scales[juce::jlimit (0, 3, size.getSelectedId() - 1)];
        p.apvts.state.setProperty ("scale", s, nullptr);
        onScale (s);
    };
    addAndMakeVisible (size);

    style (delta, 0xff38bdf8, "delta");
    style (supSolo, bandColour[5], "delta");
    style (autoGain, 0xff38bdf8, "auto");
    style (power, 0xff10b981, "power");
    style (supOn, bandColour[5], "supon");
    style (satOn, bandColour[4], "saton");
    style (email, bandColour[4]);
    style (demo, bandColour[4]);
    style (start, bandColour[2]);
    style (apply, bandColour[1]);
    start.setToggleState (true, juce::dontSendNotification);
    apply.setToggleState (true, juce::dontSendNotification);
    start.onClick = [this]
    {
        if (p.state == Running || p.state == Requested) p.cancelAnalysis();
        else { p.solo = -1; p.startAnalysis (chosenSeconds); }
    };
    apply.onClick = [this] { p.applySuggestions(); };
    email.onClick = demo.onClick = [this] { if (! p.licensed) activation.setVisible (true); };

    const int secs[] = { 30, 60, 300 };
    const char* secNames[] = { "30s", "1 min", "5 min" };
    for (int i = 0; i < 3; ++i)
    {
        durations[i].setButtonText (secNames[i]);
        style (durations[i], bandColour[2]);
        durations[i].onClick = [this, s = secs[i]] { chosenSeconds = s; };
    }
    for (int i = 0; i < 6; ++i)
    {
        fone[i].setButtonText (juce::String (i + 1));
        style (fone[i], bandColour[i]);
        fone[i].onClick = [this, i] { selected = i; p.solo = p.solo == i ? -1 : i; };
    }
    for (int i = 0; i < 3; ++i)
    {
        style (dots[i], accents[i]);
        dots[i].setButtonText (juce::String::charToString (0x25cf));
        dots[i].setColour (juce::TextButton::textColourOffId, juce::Colour (accents[i]));
        dots[i].onClick = [this, i] { p.apvts.state.setProperty ("theme", i, nullptr); repaint(); };
    }

    title.setText ("Ativar DAVI EQ e Supressor", juce::dontSendNotification);
    title.setFont (font (24.0f, true));
    mail.setTextToShowWhenEmpty ("Seu e-mail", juce::Colours::grey);
    mail.setInputRestrictions (254);
    activate.onClick = [this]
    {
        const auto error = licenca::ativar (mail.getText());
        message.setText (error, juce::dontSendNotification);
        if (error.isEmpty()) { p.licensed = true; activation.setVisible (false); }
    };
    mail.onReturnKey = [this] { activate.triggerClick(); };
    close.onClick = [this] { activation.setVisible (false); };
    for (auto* c : std::initializer_list<juce::Component*> { &title, &mail, &activate, &close, &message })
        activation.addAndMakeVisible (c);
    addChildComponent (activation);
    startTimerHz (30);
}

Panel::~Panel() { p.solo = -1; setLookAndFeel (nullptr); }

void Panel::resized()
{
    preset.setBounds (261, 22, 202, 24);
    for (int i = 0; i < 3; ++i) dots[i].setBounds (474 + i * 28, 22, 24, 24);
    email.setBounds (564, 22, 100, 24);
    delta.setBounds (674, 22, 69, 24);
    autoGain.setBounds (751, 22, 71, 24);
    power.setBounds (830, 22, 56, 24);
    for (int i = 0; i < 3; ++i) durations[i].setBounds (153 + i * 40, 303, 38, 22);
    profile.setBounds (279, 303, 195, 22);
    start.setBounds (771, 302, 116, 24);
    apply.setBounds (895, 302, 100, 24);
    for (int i = 0; i < 6; ++i) fone[i].setBounds (352 + i * 24, 364, 20, 20);
    for (auto* k : knobs) k->slider.setBounds (juce::Rectangle<int> (46, 46).withCentre (k->centre));
    supOn.setBounds (712, 364, 30, 18);
    mode.setBounds (530, 532, 80, 22);
    supSolo.setBounds (690, 533, 52, 20);
    satOn.setBounds (962, 364, 32, 18);
    satType.setBounds (780, 528, 213, 26);
    demo.setBounds (237, 587, 180, 20);
    size.setBounds (906, 586, 100, 22);

    // A janela de ativacao e um quadro central sobre o plugin.
    activation.setBounds (291, 180, 440, 230);
    title.setBounds (20, 20, 400, 36);
    mail.setBounds (20, 76, 400, 32);
    activate.setBounds (20, 124, 140, 32);
    close.setBounds (170, 124, 100, 32);
    message.setBounds (20, 172, 400, 28);
}

float Panel::xFor (float f) const { return graph.getX() + graph.getWidth() * std::log (f / 20.0f) / std::log (1000.0f); }
float Panel::yFor (float db) const { return graph.getCentreY() - db / 18.0f * graph.getHeight() * 0.46f; }

juce::Point<float> Panel::node (int b) const
{
    const juce::String n (b);
    const bool cut = p.value ("type" + n) > 2.5f;
    return { juce::jmin (xFor (p.value ("f" + n)), graph.getRight() - 10.0f), yFor (cut ? 0.0f : p.value ("g" + n)) };
}

int Panel::nodeAt (juce::Point<float> pt) const
{
    for (int i = 0; i < kBands; ++i)
        if (node (i).getDistanceFrom (pt) < 12.0f) return i;
    return -1;
}

void Panel::mouseDown (const juce::MouseEvent& e)
{
    dragging = nodeAt (e.position);
    if (dragging < 0) return;
    selected = dragging;
    if (p.solo >= 0) p.solo = selected;
    for (auto id : { "f", "g" }) p.apvts.getParameter (id + juce::String (dragging))->beginChangeGesture();
}

void Panel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const float t = juce::jlimit (0.0f, 1.0f, (e.position.x - graph.getX()) / graph.getWidth());
    const float db = juce::jlimit (-18.0f, 18.0f, (graph.getCentreY() - e.position.y) / (graph.getHeight() * 0.46f) * 18.0f);
    auto set = [this] (const juce::String& id, float v)
    {
        auto* param = p.apvts.getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 (v));
    };
    set ("f" + juce::String (dragging), 20.0f * std::pow (1000.0f, t));
    set ("g" + juce::String (dragging), db);
}

void Panel::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        for (auto id : { "f", "g" }) p.apvts.getParameter (id + juce::String (dragging))->endChangeGesture();
    dragging = -1;
}

void Panel::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int b = nodeAt (e.position);
    if (b >= 0) p.setValue ("on" + juce::String (b), p.value ("on" + juce::String (b)) > 0.5f ? 0.0f : 1.0f);
}

void Panel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! graph.contains (e.position)) return;
    const juce::String id = "q" + juce::String (selected);
    p.setValue (id, juce::jlimit (0.1f, 18.0f, p.value (id) * std::pow (2.0f, w.deltaY)));
}

void Panel::paint (juce::Graphics& g)
{
    const auto dim = juce::Colour (0xff7d869a);
    auto box = [&g] (juce::Rectangle<float> r, juce::uint32 fill, juce::uint32 line)
    {
        g.setColour (juce::Colour (fill)); g.fillRoundedRectangle (r, 9.0f);
        g.setColour (juce::Colour (line)); g.drawRoundedRectangle (r, 9.0f, 1.0f);
    };
    auto write = [&g] (const juce::String& t, int x, int y, int w, int h, juce::Colour c, float size, bool bold,
                       juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (c); g.setFont (font (size, bold)); g.drawText (t, x, y, w, h, j);
    };
    g.fillAll (juce::Colour (0xff0d1017));

    // Cabecalho
    g.setColour (accent()); g.fillRoundedRectangle (16, 18, 32, 32, 8.0f);
    juce::Path wave;
    wave.startNewSubPath (21, 34);
    for (auto pt : std::initializer_list<juce::Point<float>> { { 26, 34 }, { 30, 25 }, { 35, 43 }, { 38, 34 }, { 43, 34 } }) wave.lineTo (pt);
    g.setColour (juce::Colour (0xff0d1017)); g.strokePath (wave, juce::PathStrokeType (2.0f));
    write ("DAVI EQ", 56, 18, 80, 18, juce::Colours::white, 16, true);
    write ("e Supressor", 130, 18, 120, 18, accent(), 16, true);
    write (U ("Equalizador e supressor • Windows e Mac"), 56, 36, 204, 14, dim, 10, false);
    box ({ 894, 22, 112, 24 }, 0xff151923, 0xff2a303d);
    g.setColour (accent());
    g.fillRect (902.0f, 32.0f, juce::jlimit (0.0f, 48.0f, (p.outLevel.load() + 60.0f) * 0.8f), 4.0f);
    write (text ("out"), 952, 22, 52, 24, juce::Colours::white, 10, true);
    g.setColour (juce::Colour (0xff222734)); g.drawHorizontalLine (61, 16, 1006);

    // Grafico
    box (graph, 0xff080b12, 0xff252b38);
    for (float f : { 50.0f, 150.0f, 500.0f, 1000.0f, 3000.0f, 8000.0f, 16000.0f })
    {
        g.setColour (juce::Colour (0xff1c2230)); g.drawVerticalLine ((int) xFor (f), graph.getY(), graph.getBottom());
        write (f < 1000 ? juce::String ((int) f) + "Hz" : juce::String ((int) f / 1000) + "kHz",
               (int) xFor (f) - 24, 259, 48, 14, dim, 10, false, juce::Justification::centred);
    }
    for (float db : { 12.0f, 0.0f, -12.0f })
    {
        g.setColour (juce::Colour (0xff1c2230)); g.drawHorizontalLine ((int) yFor (db), graph.getX(), graph.getRight());
    }
    write ("+18", 23, 76, 30, 12, dim, 10, false);
    write ("0 dB", 23, (int) yFor (0) - 6, 30, 12, dim, 10, false);
    write ("-18", 23, 255, 30, 12, dim, 10, false);

    const double sr = p.getSampleRate() > 0 ? p.getSampleRate() : 48000.0;
    juce::dsp::IIR::Coefficients<float> coeffs[kBands];
    for (int i = 0; i < kBands; ++i)
    {
        const juce::String n (i);
        coeffs[i] = PrismaProcessor::makeBand ((int) p.value ("type" + n), sr, p.value ("f" + n), p.value ("q" + n), p.value ("g" + n));
    }
    juce::Path spectrum, reduction, curve;
    for (int x = 0; x <= (int) graph.getWidth(); x += 2)
    {
        const float f = 20.0f * std::pow (1000.0f, (float) x / graph.getWidth());
        const auto k = (size_t) juce::jlimit (0, kBins - 1, juce::roundToInt (f * kSize / sr));
        const float px = graph.getX() + (float) x;
        const float sy = juce::jmap (juce::jlimit (-90.0f, 0.0f, p.spectrumDb[k].load()), -90.0f, 0.0f, graph.getBottom(), graph.getY());
        const float ry = graph.getY() + p.reductionDb[k].load() / 24.0f * graph.getHeight() * 0.5f;
        double mag = 1.0;
        for (int i = 0; i < kBands; ++i)
            if (p.value ("on" + juce::String (i)) > 0.5f)
                mag *= coeffs[i].getMagnitudeForFrequency (juce::jmin ((double) f, sr * 0.49), sr);
        const float cy = yFor (juce::jlimit (-18.0f, 18.0f, (float) juce::Decibels::gainToDecibels (mag)));
        if (x == 0) { spectrum.startNewSubPath (px, sy); reduction.startNewSubPath (px, ry); curve.startNewSubPath (px, cy); }
        else        { spectrum.lineTo (px, sy); reduction.lineTo (px, ry); curve.lineTo (px, cy); }
    }
    g.setColour (juce::Colour (0x605b6b85)); g.strokePath (spectrum, juce::PathStrokeType (1.0f));
    g.setColour (juce::Colour (bandColour[5])); g.strokePath (reduction, juce::PathStrokeType (1.5f));
    g.setColour (accent().withAlpha (0.2f)); g.strokePath (curve, juce::PathStrokeType (8.0f));
    g.setColour (accent()); g.strokePath (curve, juce::PathStrokeType (2.5f));

    const float tx = xFor (p.value ("target"));
    const float dashes[] = { 4.0f, 3.0f };
    g.setColour (juce::Colour (bandColour[5]));
    g.drawDashedLine ({ tx, graph.getY(), tx, graph.getBottom() }, dashes, 2);
    box ({ tx - 27, 78, 54, 17 }, 0xff3a1220, bandColour[5]);
    write (hz (p.value ("target")) + "Hz", (int) tx - 27, 78, 54, 17, juce::Colours::white, 10, true, juce::Justification::centred);

    for (int i = 0; i < kBands; ++i)
    {
        const auto c = node (i);
        g.setColour (juce::Colour (bandColour[i]).withAlpha (p.value ("on" + juce::String (i)) > 0.5f ? 1.0f : 0.3f));
        g.fillEllipse (c.x - 11, c.y - 11, 22, 22);
        if (i == selected) { g.setColour (juce::Colours::white); g.drawEllipse (c.x - 11, c.y - 11, 22, 22, 1.5f); }
        write (juce::String (i + 1), (int) c.x - 11, (int) c.y - 11, 22, 22, juce::Colours::black, 11, true, juce::Justification::centred);
    }

    // Quadros
    box ({ 16, 289, 990, 52 }, 0xff130f24, 0xff3b2a66);
    box ({ 16, 352, 489, 214 }, 0xff10141d, 0xff252b38);
    box ({ 517, 352, 238, 214 }, 0xff160d13, 0xff4a1d2b);
    box ({ 767, 352, 239, 214 }, 0xff15110d, 0xff4a3319);
    write ("ANALISADOR IA", 32, 302, 118, 24, juce::Colour (0xffc4a5fd), 13, true);
    write (U ("EQ PARAMÉTRICO 6 BANDAS"), 30, 364, 240, 20, juce::Colour (bandColour[1]), 13, true);
    write ("FONE:", 310, 364, 40, 20, dim, 10, true);
    write ("SUPRESSOR", 532, 364, 130, 20, juce::Colour (bandColour[5]), 13, true);
    write (U ("SATURAÇÃO"), 782, 364, 130, 20, juce::Colour (bandColour[4]), 13, true);
    g.setColour (juce::Colour (0xff222734)); g.drawHorizontalLine (465, 28, 493);

    float gr = 0.0f;
    for (auto& r : p.reductionDb) gr = juce::jmax (gr, r.load());
    box ({ 530, 396, 212, 24 }, 0xff1b0c11, 0xff4a1d2b);
    write ("GR:", 538, 396, 30, 24, juce::Colour (bandColour[5]), 10, true);
    g.setColour (juce::Colour (0xff2b2630)); g.fillRect (578, 405, 90, 6);
    g.setColour (juce::Colour (bandColour[5])); g.fillRect (578, 405, juce::roundToInt (juce::jmin (gr, 24.0f) / 24.0f * 90), 6);
    write ("-" + juce::String (gr, 1) + " dB", 676, 396, 60, 24, juce::Colours::white, 10, true, juce::Justification::centredRight);

    for (auto* k : knobs)
    {
        write (k->label, k->centre.x - 36, k->centre.y + 23, 72, 12, dim, 10, true, juce::Justification::centred);
        write (text (k->id), k->centre.x - 36, k->centre.y + 35, 72, 12, juce::Colours::white, 10, true, juce::Justification::centred);
    }

    const int s = p.state;
    const float done = s == Done ? 1.0f : s == Running ? p.progress.load() : 0.0f;
    const int total = s == Idle ? chosenSeconds : p.analysisSeconds();
    write (clockText (juce::roundToInt (done * (float) total)) + " / " + clockText (total), 660, 302, 104, 24, juce::Colours::white, 11, true);
    write (s == Requested ? juce::String ("Toque a faixa...") : s == Done ? juce::String ("Pronto para aplicar.") : p.report,
           484, 302, 172, 24, dim, 10, false);
    g.setColour (juce::Colour (0xff241c3d)); g.fillRect (28, 332, 966, 4);
    g.setColour (juce::Colour (bandColour[2])); g.fillRect (28, 332, juce::roundToInt (966 * done), 4);

    g.setColour (juce::Colour (0xff222734)); g.drawHorizontalLine (576, 16, 1006);
    write (U ("DAVI EQ e Supressor • 64 bits"), 16, 587, 210, 20, dim, 11, false);
    write ("Tamanho:", 840, 586, 62, 22, dim, 11, false);
}

void Panel::timerCallback()
{
    const bool ok = p.licensed;
    email.setButtonText (ok ? "ATIVADO" : "ATIVAR EMAIL");
    demo.setButtonText (ok ? "Plugin ativado" : U ("Modo Demonstração (Ativar)"));
    satOn.setButtonText (satOn.getToggleState() ? "ON" : "OFF");
    supOn.setButtonText (supOn.getToggleState() ? "ON" : "OFF");
    power.setButtonText (power.getToggleState() ? "ON" : "OFF");
    const int s = p.state;
    start.setButtonText (s == Running || s == Requested ? "Cancelar" : U ("Iniciar Análise IA"));
    apply.setButtonText (U ("Aplicar Correção"));
    apply.setEnabled (s == Done);
    const int secs[] = { 30, 60, 300 };
    for (int i = 0; i < 3; ++i) durations[i].setToggleState (chosenSeconds == secs[i], juce::dontSendNotification);
    for (int i = 0; i < 6; ++i) fone[i].setToggleState (p.solo == i, juce::dontSendNotification);
    repaint();
}
