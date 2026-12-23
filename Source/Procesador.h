#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Motor.h"

/// Reproduce la instrumental cargada, siguiendo al DAW o suelta, con las tres perillas aplicadas en vivo.
class Procesador : public juce::AudioProcessor, public juce::ChangeBroadcaster {
public:
    Procesador();
    ~Procesador() override;

    // Tema
    struct Tema { juce::String nombre, ruta; double segundos = 0; juce::Array<juce::var> picos; };
    void cargar(const juce::File&);
    const Tema& tema() const { return info; }
    juce::String mensaje;                         // último aviso para la interfaz

    // Control desde la interfaz (hilo de mensajes)
    teip::Perillas perillas() const;
    void fijar(const teip::Perillas&);
    std::atomic<bool> previa { false }, original { false };
    void irA(double segundos) { destino = segundos; }
    juce::String bpm, tonalidad;

    using AlExportar = std::function<void(juce::File, float bajadaDb, juce::String error)>;
    void exportar(const juce::String& nombre, AlExportar);
    juce::File ultima;

    // Lectura para la interfaz
    std::atomic<double> posicion { 0 }, bpmProyecto { 0 };
    std::atomic<bool> suena { false }, manda { false };   // manda: el DAW está en Play
    static juce::File carpeta() { return juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("Teip McRae"); }

    // AudioProcessor
    void prepareToPlay(double sr, int) override { frecuencia = sr; esperado = -1; }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { const auto o = l.getMainOutputChannelSet(); return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Teip McRae"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

private:
    void rendir(juce::AudioBuffer<float>&, teip::Razon);

    juce::AudioParameterFloat *pHz, *pVs;
    juce::AudioParameterInt* pSt;
    juce::AudioParameterBool* pCinta;

    juce::AudioFormatManager formatos;
    juce::ThreadPool hilos { 1 };
    Tema info;
    int pedido = 0;
    std::shared_ptr<const teip::Fuente> fuente;           // sólo hilo de mensajes

    juce::SpinLock traba;
    std::shared_ptr<teip::Cinta> entrante, saliente;      // protegidas por la traba
    bool hayEntrante = false;
    std::shared_ptr<teip::Cinta> cinta;                   // sólo hilo de audio

    double frecuencia = 44100;
    std::atomic<double> destino { -1 };
    juce::int64 esperado = -1;
    double anclaPos = 0; juce::int64 anclaHost = 0;
    bool eraOriginal = false, sucia = false;
    int quieto = 0;
    teip::Razon ultimaRazon;
    juce::AudioBuffer<float> auxiliar;

    JUCE_DECLARE_WEAK_REFERENCEABLE(Procesador)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Procesador)
};
