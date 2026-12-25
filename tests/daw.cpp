// Simula un DAW alrededor del procesador: Play, saltos, loop, perillas, sesión y exportación.
#include "../Source/Procesador.h"
#include <cstdio>
#include <thread>
#if defined(__APPLE__)
 #include <CoreFoundation/CoreFoundation.h>
#endif
static int fallas = 0;
static void ver(bool ok, const char* q, double v = 0) { std::printf("%s %-52s %.3f\n", ok ? "OK " : "MAL", q, v); if (! ok) ++fallas; }
struct Cabeza : juce::AudioPlayHead { bool play = false; juce::int64 h = 0; juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setIsPlaying(play); p.setTimeInSamples(h); p.setBpm(90.0); return p; } };
static void esperar(int ms) { juce::Thread::sleep(ms); }

static void probar() {
    const double sr = 48000, fsr = 44100;
    // Un golpe por segundo; el del segundo k tiene amplitud creciente para saber cuál es
    juce::AudioBuffer<float> t(2, (int) fsr * 20); t.clear();
    for (int k = 1; k < 20; ++k) for (int i = 0; i < 300; ++i) for (int c = 0; c < 2; ++c) t.setSample(c, (int) (k * fsr) + i, (float) (.04 * k * std::exp(-i / 60.) * std::sin(i * .35)));
    const auto archivo = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("beat 90bpm Dm.wav"); archivo.deleteFile();
    { juce::WavAudioFormat w; std::unique_ptr<juce::AudioFormatWriter> e(w.createWriterFor(archivo.createOutputStream().release(), fsr, 2, 24, {}, 0)); e->writeFromAudioSampleBuffer(t, 0, t.getNumSamples()); }

    Cabeza c; juce::MidiBuffer m; juce::AudioBuffer<float> b(2, 256);
    auto p = std::make_unique<Procesador>(); p->setPlayHead(&c); p->setRateAndBufferSizeDetails(sr, 256); p->prepareToPlay(sr, 256);
    // corre desde h y devuelve dónde (en segundos del proyecto) está el pico
    auto correr = [&](double desde, double seg, double* nivel = nullptr) { c.play = true; c.h = (juce::int64) (desde * sr); double mx = 0, en = 0; for (int n = 0; n < seg * sr / 256; ++n) { p->processBlock(b, m); for (int i = 0; i < 256; ++i) if (std::abs(b.getSample(0, i)) > mx) { mx = std::abs(b.getSample(0, i)); en = (double) (c.h + i) / sr; } c.h += 256; } if (nivel) *nivel = mx; return en; };
    double nivel = 0;
    correr(0, .5, &nivel); ver(nivel == 0, "sin tema: silencio", nivel);
    p->cargar(archivo); esperar(1500);
    ver(p->tema().segundos == 20, "carga el tema, segundos", p->tema().segundos);
    ver(std::abs(correr(.5, 1) - 1) < .004, "440: golpe en el lugar, error ms", 1000 * std::abs(correr(.5, 1) - 1));
    p->fijar({ 432, -2, 0, false }); correr(0, .5);
    ver(std::abs(correr(6.5, 1) - 7) < .004, "432 y -2: salto a 6,5 s, error ms", 1000 * std::abs(correr(6.5, 1) - 7));
    p->fijar({ 440, 0, -3, false }); correr(0, .5); const double v = std::exp2(-3 / 12.);
    ver(std::abs(correr(5 / v - .4, .8) - 5 / v) < .004, "varispeed -3: sigue la grilla, error ms", 1000 * std::abs(correr(5 / v - .4, .8) - 5 / v));
    { double peor = 0; for (int i = 0; i < 6; ++i) peor = std::max(peor, std::abs(correr(5 / v - .1, .3) - 5 / v)); ver(peor < .004, "loop de 0,3 s: cae siempre igual, error ms", peor * 1000); }
    // Mover la perilla en Play y soltar: tiene que volver a la grilla sin parar
    p->fijar({ 440, 0, 0, false }); correr(0, .3); { auto q = c.h; for (int i = 0; i < 40; ++i) { p->fijar({ 440, i * .1 > 3 ? 3. : std::floor(i * .1), 0, false }); p->processBlock(b, m); c.h += 256; } (void) q; }
    { double mx = 0, en = 0; for (int n = 0; n < 2 * sr / 256; ++n) { p->processBlock(b, m); for (int i = 0; i < 256; ++i) if (const double s = (double) (c.h + i) / sr; s > 1.5 && std::abs(b.getSample(0, i)) > mx) { mx = std::abs(b.getSample(0, i)); en = s; } c.h += 256; } ver(std::abs(en - 2) < .004, "perilla en Play: vuelve a la grilla, error ms", 1000 * std::abs(en - 2)); }
    c.play = false; p->processBlock(b, m); p->processBlock(b, m); ver(b.getMagnitude(0, 256) == 0, "Stop: silencio", b.getMagnitude(0, 256));
    p->previa = true; for (int i = 0; i < 400; ++i) p->processBlock(b, m); ver(p->suena, "Play propio con el DAW parado"); p->previa = false; p->processBlock(b, m); p->processBlock(b, m);
    // Sesión
    p->bpm = "90"; p->tonalidad = "Dm"; p->fijar({ 432, -1, 1.25, true }); juce::MemoryBlock e; p->getStateInformation(e);
    auto q = std::make_unique<Procesador>(); q->setStateInformation(e.getData(), (int) e.getSize()); esperar(1500); const auto k = q->perillas();
    ver(k.hz == 432 && k.st == -1 && k.vs == 1.25 && k.cinta && q->bpm == "90" && q->tema().nombre == archivo.getFileName(), "la sesión guarda todo");
    // Exportación
    juce::File salida; q->exportar("prueba teip", [&](juce::File a, float, juce::String err) { salida = a; if (err.isNotEmpty()) std::printf("%s\n", err.toRawUTF8()); }); esperar(3000);
    juce::AudioFormatManager f; f.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r(f.createReaderFor(salida));
    const double espera = 20 / teip::Razon::de(k).vel; ver(r && std::abs((double) r->lengthInSamples / r->sampleRate - espera) < .001 && r->bitsPerSample == 24, "WAV exportado, segundos", r ? (double) r->lengthInSamples / r->sampleRate : 0);
    r.reset(); salida.deleteFile(); archivo.deleteFile();
    std::printf(fallas ? "\n%d fallas\n" : "\nTodo bien\n", fallas);
}

#if JUCE_LINUX
extern "C" int juce_gtkWebkitMain(int, const char* const*);
#endif

int main(int argc, char** argv) {
   #if JUCE_LINUX
    if (argc >= 2 && juce::String(argv[1]) == "--juce-gtkwebkitfork-child") return juce_gtkWebkitMain(argc, argv);
    juce::JUCEApplicationBase::createInstance = []() -> juce::JUCEApplicationBase* { return nullptr; };   // así JUCE relanza este programa para la página
   #endif
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1) {   // daw_prueba beat.wav: abre la ventana con ese tema y un DAW en 88 BPM, para mirarla
        static Cabeza c; c.play = false; auto p = std::make_unique<Procesador>(); p->setPlayHead(&c); p->setRateAndBufferSizeDetails(48000, 512); p->prepareToPlay(48000, 512);
        p->cargar(juce::File(argv[1]));
        std::unique_ptr<juce::AudioProcessorEditor> e(p->createEditor()); e->setOpaque(true); e->addToDesktop(0); e->setTopLeftPosition(0, 0); e->setVisible(true);
        std::atomic<bool> fin { false }; std::thread audio([&] { juce::AudioBuffer<float> b(2, 512); juce::MidiBuffer m; while (! fin) { p->processBlock(b, m); juce::Thread::sleep(10); } });
        juce::MessageManager::getInstance()->runDispatchLoop(); fin = true; audio.join(); return 0;
    }
   #if JUCE_MAC   // en una consola de Mac runDispatchLoop vuelve sin esperar: se atienden los mensajes a mano
    static std::atomic<bool> listo { false };
    std::thread prueba([] { probar(); listo = true; });
    while (! listo) CFRunLoopRunInMode(kCFRunLoopDefaultMode, .02, false);
    prueba.join();
   #else
    juce::Thread::launch([] { probar(); juce::MessageManager::callAsync([] { juce::MessageManager::getInstance()->stopDispatchLoop(); }); });
    juce::MessageManager::getInstance()->runDispatchLoop();
   #endif
    return fallas != 0;
}
