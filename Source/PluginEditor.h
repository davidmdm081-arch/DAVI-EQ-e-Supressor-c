#pragma once
#include "PluginProcessor.h"

struct DarkLook : juce::LookAndFeel_V4
{
    DarkLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (11.0f, juce::Font::bold)); }
};

struct Card : juce::Component
{
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff171c28)); g.setColour (juce::Colour (0xfff59e0b)); g.drawRect (getLocalBounds()); }
};

class Panel : public juce::Component, private juce::Timer
{
public:
    Panel (PrismaProcessor&, std::function<void (float)> onScale);
    ~Panel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::String id, label;
        juce::Point<int> centre;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> link;
    };
    void timerCallback() override;
    void addKnob (const juce::String& id, const juce::String& label, int x, int y, juce::uint32 colour);
    juce::String text (const juce::String& id) const;
    void style (juce::TextButton&, juce::uint32 accent, const juce::String& param = {});
    int nodeAt (juce::Point<float>) const;
    juce::Point<float> node (int band) const;
    float xFor (float f) const;
    float yFor (float db) const;
    juce::Colour accent() const;

    PrismaProcessor& p;
    DarkLook look;
    const juce::Rectangle<float> graph { 16, 71, 990, 208 };
    int selected = 1, dragging = -1;
    juce::OwnedArray<Knob> knobs;
    juce::ComboBox preset, profile, mode, satType, size;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboLinks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonLinks;
    juce::TextButton email, delta { "DELTA" }, autoGain { "AUTO" }, power { "ON" }, supOn { "ON" }, supSolo { "Solo" },
                     satOn { "ON" }, start, apply, demo;
    juce::TextButton durations[3], fone[6], dots[3];
    int chosenSeconds = 30;

    Card activation;
    juce::Label title, message;
    juce::TextEditor mail;
    juce::TextButton activate { "Ativar" }, close { "Fechar" };
};

class PrismaEditor : public juce::AudioProcessorEditor
{
public:
    explicit PrismaEditor (PrismaProcessor&);
private:
    void setScale (float);
    Panel panel;
};
