#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "Procesador.h"

/// La interfaz es la misma página de web/, con un puente hacia el procesador.
class Editor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener {
public:
    explicit Editor(Procesador&);
    ~Editor() override;
    void resized() override { web.setBounds(getLocalBounds()); }
    void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xff110d0c)); }

private:
    juce::WebBrowserComponent::Options opciones();
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    juce::var estado() const;
    juce::var tema() const;
    void soltar(const juce::String& nombre, const juce::String& base64, bool fin);

    Procesador& p;
    juce::WebBrowserComponent web;
    std::unique_ptr<juce::FileChooser> selector;
    std::unique_ptr<juce::FileOutputStream> recibido;
    juce::File recibidoEn;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Editor)
};
