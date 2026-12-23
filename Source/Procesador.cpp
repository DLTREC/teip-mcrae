#include "Procesador.h"
#include "Editor.h"

using namespace teip;

Procesador::Procesador()
    : AudioProcessor(BusesProperties().withOutput("Salida", juce::AudioChannelSet::stereo(), true)) {
    using F = juce::AudioParameterFloat;
    addParameter(pHz = new F({ "hz", 1 }, "Fine Tune (Hz)", { 415.0f, 466.0f, 0.1f }, 440.0f));
    addParameter(pSt = new juce::AudioParameterInt({ "st", 1 }, "Transpose", -12, 12, 0));
    addParameter(pVs = new F({ "vs", 1 }, "Varispeed", { -12.0f, 12.0f, 0.01f }, 0.0f));
    addParameter(pCinta = new juce::AudioParameterBool({ "cinta", 1 }, "Fine Tune como cinta", false));
    formatos.registerBasicFormats();
    auxiliar.setSize(2, 8192);
}

Procesador::~Procesador() { hilos.removeAllJobs(true, 10000); }

Perillas Procesador::perillas() const {
    // Se redondea a la resolución de la interfaz para que el DAW y la pantalla digan lo mismo
    return { std::round(pHz->get() * 10.0) / 10.0, (double) pSt->get(), std::round(pVs->get() * 100.0) / 100.0, pCinta->get() };
}

void Procesador::fijar(const Perillas& p) {
    auto poner = [](juce::RangedAudioParameter& q, float v) {
        const float n = q.convertTo0to1(v);
        if (std::abs(n - q.getValue()) < 1e-6f) return;
        q.beginChangeGesture(); q.setValueNotifyingHost(n); q.endChangeGesture();
    };
    poner(*pHz, (float) p.hz); poner(*pSt, (float) p.st); poner(*pVs, (float) p.vs); poner(*pCinta, p.cinta ? 1.0f : 0.0f);
}

// ---------- Audio ----------

void Procesador::rendir(juce::AudioBuffer<float>& b, Razon z) {
    const int n = b.getNumSamples();
    for (int i = 0; i < n;) {
        const int m = juce::jmin(n - i, auxiliar.getNumSamples());
        cinta->rendir(auxiliar.getWritePointer(0), auxiliar.getWritePointer(1), m, z, frecuencia);
        if (b.getNumChannels() > 1) { b.copyFrom(0, i, auxiliar, 0, 0, m); b.copyFrom(1, i, auxiliar, 1, 0, m); }
        else { b.copyFrom(0, i, auxiliar.getReadPointer(0), m, 0.5f); b.addFrom(0, i, auxiliar, 1, 0, m, 0.5f); }
        i += m;
    }
}

void Procesador::processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals sinDenormales;
    midi.clear();
    b.clear();
    const int n = b.getNumSamples();

    {   // Cambio de tema sin bloquear ni liberar memoria en este hilo
        const juce::SpinLock::ScopedTryLockType t(traba);
        if (t.isLocked() && hayEntrante && saliente == nullptr) {
            saliente = std::move(cinta); cinta = std::move(entrante); hayEntrante = false; esperado = -1;
        }
    }

    bool daw = false; juce::int64 h = 0;
    if (auto* cabeza = getPlayHead())
        if (const auto p = cabeza->getPosition()) {
            if (const auto t = p->getBpm()) bpmProyecto = *t;
            if (const auto s = p->getTimeInSamples()) { daw = p->getIsPlaying(); h = *s; }
        }
    if (wrapperType == wrapperType_Standalone) daw = false;
    manda = daw;

    if (cinta == nullptr || n == 0) { suena = false; return; }

    const bool ab = original;
    const Razon z = ab ? Razon {} : Razon::de(perillas());
    if (z == ultimaRazon) quieto = juce::jmin(quieto + n, 1 << 28); else { quieto = 0; sucia = true; ultimaRazon = z; }
    const bool asentada = sucia && quieto > 0.2 * frecuencia;
    const double esc = cinta->tema().sr / frecuencia;
    const double largo = (double) cinta->tema().largo();

    if (daw) {
        const bool salto = esperado != h;
        if (salto) { anclaHost = 0; anclaPos = 0; }
        if (ab != eraOriginal || (salto && ab)) {
            if (ab && !salto) { anclaHost = h; anclaPos = cinta->posicion(); }     // el original sigue desde el mismo punto del tema
            else { anclaHost = 0; anclaPos = 0; }
        }
        const double objetivo = anclaPos + (double) (h - anclaHost) * z.vel * esc;
        if (salto || !cinta->suena() || ab != eraOriginal || (asentada && std::abs(objetivo - cinta->posicion()) > 16) || (asentada && z.estira())) {
            cinta->saltar(objetivo, z); sucia = false;
        } else if (asentada) sucia = false;
        rendir(b, z);
        esperado = h + n;
        destino = -1;
    } else {
        esperado = -1;
        const double d = destino.exchange(-1);
        if (previa) {
            if (d >= 0) cinta->saltar(d * cinta->tema().sr, z);
            else if (!cinta->suena() || cinta->posicion() >= largo) cinta->saltar(cinta->posicion() >= largo ? 0 : juce::jmax(0.0, posicion.load() * cinta->tema().sr), z);
            else if (asentada && z.estira()) cinta->saltar(cinta->posicion(), z);
            if (asentada) sucia = false;
            rendir(b, z);
        } else {
            if (cinta->suena()) { rendir(b, z); b.applyGainRamp(0, n, 1.0f, 0.0f); cinta->silenciar(); }
            if (d >= 0) { posicion = d; eraOriginal = ab; suena = false; return; }
            eraOriginal = ab; suena = false;
            return;
        }
    }
    eraOriginal = ab;
    posicion = juce::jlimit(0.0, largo, cinta->posicion()) / cinta->tema().sr;
    suena = true;
}

// ---------- Tema ----------

void Procesador::cargar(const juce::File& archivo) {
    const int id = ++pedido;
    juce::WeakReference<Procesador> yo(this);
    mensaje = juce::String::fromUTF8("Abriendo ") + archivo.getFileName() + juce::String::fromUTF8("…");
    sendChangeMessage();
    hilos.addJob([this, yo, archivo, id] {
        auto falla = [yo, id](juce::String m) { juce::MessageManager::callAsync([yo, id, m] { if (yo != nullptr && yo->pedido == id) { yo->mensaje = m; yo->sendChangeMessage(); } }); };
        std::unique_ptr<juce::AudioFormatReader> r(formatos.createReaderFor(archivo));
        if (r == nullptr || r->lengthInSamples <= 0) return falla(archivo.existsAsFile() ? juce::String::fromUTF8("No pude abrir ese archivo. Probá con WAV, AIFF o MP3.") : juce::String::fromUTF8("No encuentro ") + archivo.getFileName() + juce::String::fromUTF8(". Volvé a cargarlo."));
        if ((double) r->lengthInSamples / r->sampleRate > 1200) return falla(juce::String::fromUTF8("Ese archivo dura más de 20 minutos. Cortalo y volvé a probar."));
        const int largo = (int) r->lengthInSamples;
        auto f = std::make_shared<Fuente>(); f->sr = r->sampleRate;
        juce::AudioBuffer<float> t(2, largo);
        r->read(&t, 0, largo, 0, true, true);
        for (int c = 0; c < 2; ++c) f->canal[(size_t) c].assign(t.getReadPointer(r->numChannels > 1 ? c : 0), t.getReadPointer(r->numChannels > 1 ? c : 0) + largo);
        Tema q; q.nombre = archivo.getFileName(); q.ruta = archivo.getFullPathName(); q.segundos = largo / r->sampleRate;
        float techo = 1e-6f; std::vector<float> picos(600);
        for (int i = 0; i < 600; ++i) { const int a = (int) ((juce::int64) largo * i / 600), e = juce::jmax(1, (int) ((juce::int64) largo * (i + 1) / 600) - a); picos[(size_t) i] = t.getMagnitude(0, a, juce::jmin(e, largo - a)); techo = juce::jmax(techo, picos[(size_t) i]); }
        for (float v : picos) q.picos.add(std::round(v / techo * 1000) / 1000.0);
        auto nueva = std::make_shared<Cinta>(f);
        juce::MessageManager::callAsync([yo, id, f, q, nueva] {
            if (yo == nullptr || yo->pedido != id) return;
            std::shared_ptr<Cinta> basura1, basura2;                   // se liberan acá, nunca en el hilo de audio
            { const juce::SpinLock::ScopedLockType l(yo->traba); basura1 = std::move(yo->entrante); basura2 = std::move(yo->saliente); yo->saliente = nullptr; yo->entrante = nueva; yo->hayEntrante = true; }
            yo->fuente = f; yo->info = q; yo->posicion = 0; yo->mensaje = {}; yo->sendChangeMessage();
        });
    });
}

void Procesador::exportar(const juce::String& nombre, AlExportar listo) {
    if (fuente == nullptr) return listo({}, 0, juce::String::fromUTF8("Primero cargá una instrumental."));
    const auto f = fuente; const auto p = perillas();
    juce::WeakReference<Procesador> yo(this);
    hilos.addJob([yo, f, p, nombre, listo] {
        auto fin = [yo, listo](juce::File a, float db, juce::String e) { juce::MessageManager::callAsync([yo, listo, a, db, e] { if (yo != nullptr) { if (a != juce::File()) yo->ultima = a; listo(a, db, e); } }); };
        auto s = teip::exportar(*f, p, [](double) { return ! juce::Thread::currentThreadShouldExit(); });
        float* datos[2] { s.canal[0].data(), s.canal[1].data() };
        if (s.largo() == 0) return fin({}, 0, juce::String::fromUTF8("Se canceló."));
        juce::AudioBuffer<float> b(datos, 2, (int) s.largo());
        const float pico = b.getMagnitude(0, b.getNumSamples()), g = pico > 1 ? 0.988f / pico : 1.0f;
        if (g < 1) b.applyGain(g);
        const auto dir = carpeta(); dir.createDirectory();
        const auto archivo = dir.getNonexistentChildFile(juce::File::createLegalFileName(nombre), ".wav", false);
        std::unique_ptr<juce::OutputStream> o(archivo.createOutputStream());
        if (o == nullptr) return fin({}, 0, juce::String::fromUTF8("No pude escribir en ") + dir.getFullPathName());
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(o.get(), s.sr, 2, 24, {}, 0));
        if (w == nullptr) return fin({}, 0, juce::String::fromUTF8("No pude crear el WAV."));
        o.release();
        const bool ok = w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples()); w.reset();
        if (! ok) { archivo.deleteFile(); return fin({}, 0, juce::String::fromUTF8("No se pudo guardar. ¿Hay espacio en el disco?")); }
        fin(archivo, g < 1 ? -juce::Decibels::gainToDecibels(g) : 0.0f, {});
    });
}

// ---------- Estado de la sesión ----------

void Procesador::getStateInformation(juce::MemoryBlock& d) {
    juce::XmlElement x("TeipMcRae");
    const auto p = perillas();
    x.setAttribute("hz", p.hz); x.setAttribute("st", p.st); x.setAttribute("vs", p.vs); x.setAttribute("cinta", p.cinta);
    x.setAttribute("tema", info.ruta); x.setAttribute("bpm", bpm); x.setAttribute("tonalidad", tonalidad);
    copyXmlToBinary(x, d);
}

void Procesador::setStateInformation(const void* d, int n) {
    const auto x = getXmlFromBinary(d, n);
    if (x == nullptr || ! x->hasTagName("TeipMcRae")) return;
    *pHz = (float) x->getDoubleAttribute("hz", 440); *pSt = (int) x->getDoubleAttribute("st"); *pVs = (float) x->getDoubleAttribute("vs"); *pCinta = x->getBoolAttribute("cinta");
    bpm = x->getStringAttribute("bpm"); tonalidad = x->getStringAttribute("tonalidad");
    const auto ruta = x->getStringAttribute("tema");
    if (juce::File::isAbsolutePath(ruta) && ruta != info.ruta) cargar(juce::File(ruta));
    sendChangeMessage();
}

juce::AudioProcessorEditor* Procesador::createEditor() { return new Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Procesador(); }
