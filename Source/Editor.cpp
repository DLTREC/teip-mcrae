#include "Editor.h"
#include "BinaryData.h"

namespace {
using Web = juce::WebBrowserComponent;

#if JUCE_WINDOWS
constexpr auto motorWeb = Web::Options::Backend::webview2;
#else
constexpr auto motorWeb = Web::Options::Backend::defaultBackend;
#endif

std::optional<Web::Resource> recurso(const juce::String& url) {
    auto nombre = url.fromLastOccurrenceOf("/", false, false).upToFirstOccurrenceOf("?", false, false);
    if (nombre.isEmpty()) nombre = "index.html";
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i) {
        if (nombre != BinaryData::originalFilenames[i]) continue;
        int n = 0; const auto* d = BinaryData::getNamedResource(BinaryData::namedResourceList[i], n);
        const auto e = nombre.fromLastOccurrenceOf(".", false, false);
        const auto* tipo = e == "html" ? "text/html" : e == "js" ? "text/javascript" : e == "webp" ? "image/webp" : e == "woff2" ? "font/woff2" : "application/octet-stream";
        const auto* b = reinterpret_cast<const std::byte*>(d);
        std::vector<std::byte> datos;
        if (e == "html" || e == "js") datos = { std::byte { 0xef }, std::byte { 0xbb }, std::byte { 0xbf } };   // marca UTF-8: los acentos salen bien en cualquier motor
        datos.insert(datos.end(), b, b + n);
        return Web::Resource { std::move(datos), tipo };
    }
    return std::nullopt;
}

juce::var objeto(std::initializer_list<std::pair<const char*, juce::var>> v) {
    auto* o = new juce::DynamicObject();
    for (auto& [k, x] : v) o->setProperty(k, x);
    return o;
}
}

Editor::Editor(Procesador& q) : AudioProcessorEditor(q), p(q), web(opciones()) {
    addAndMakeVisible(web);
    setResizable(true, true);
    setResizeLimits(420, 480, 1700, 1600);
    setSize(1180, 830);
    web.goToURL(Web::getResourceProviderRoot());
    p.addChangeListener(this);
    startTimerHz(30);
}

Editor::~Editor() { p.removeChangeListener(this); }

juce::var Editor::estado() const {
    const auto k = p.perillas();
    return objeto({ { "hz", k.hz }, { "st", k.st }, { "vs", k.vs }, { "tape", k.cinta }, { "pos", p.posicion.load() }, { "toca", p.suena.load() },
                    { "manda", p.manda.load() }, { "bpm", p.wrapperType == juce::AudioProcessor::wrapperType_Standalone ? 0.0 : p.bpmProyecto.load() }, { "original", p.original.load() } });
}

juce::var Editor::tema() const {
    const auto& t = p.tema();
    return objeto({ { "nombre", t.nombre }, { "dur", t.segundos }, { "picos", t.picos }, { "bpm", p.bpm }, { "key", p.tonalidad }, { "mensaje", p.mensaje } });
}

void Editor::timerCallback() { web.emitEventIfBrowserIsVisible("estado", estado()); }
void Editor::changeListenerCallback(juce::ChangeBroadcaster*) { web.emitEventIfBrowserIsVisible("tema", tema()); }

void Editor::soltar(const juce::String& nombre, const juce::String& base64, bool fin) {
    if (recibido == nullptr) {
        const auto dir = Procesador::carpeta().getChildFile("Beats"); dir.createDirectory();
        recibidoEn = dir.getChildFile(juce::File::createLegalFileName(nombre));
        recibidoEn.deleteFile();
        recibido = recibidoEn.createOutputStream();
    }
    if (recibido != nullptr) juce::Base64::convertFromBase64(*recibido, base64);
    if (fin) { recibido.reset(); p.bpm = {}; p.tonalidad = {}; p.cargar(recibidoEn); }
}

Web::Options Editor::opciones() {
    using Args = const juce::Array<juce::var>&;
    using Fin = Web::NativeFunctionCompletion;
    return Web::Options {}
        .withBackend(motorWeb)
        .withNativeIntegrationEnabled()
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withResourceProvider([](const auto& u) { return recurso(u); })
        .withNativeFunction("listo", [this](Args, Fin f) { f(objeto({ { "estado", estado() }, { "tema", tema() } })); })
        .withNativeFunction("fijar", [this](Args a, Fin f) { if (a.size() > 3) p.fijar({ a[0], a[1], a[2], a[3] }); f({}); })
        .withNativeFunction("tocar", [this](Args a, Fin f) { p.previa = a.size() > 0 && (bool) a[0]; f({}); })
        .withNativeFunction("original", [this](Args a, Fin f) { p.original = a.size() > 0 && (bool) a[0]; f({}); })
        .withNativeFunction("ir", [this](Args a, Fin f) { if (a.size() > 0) p.irA(juce::jmax(0.0, (double) a[0])); f({}); })
        .withNativeFunction("datos", [this](Args a, Fin f) { if (a.size() > 1) { p.bpm = a[0].toString(); p.tonalidad = a[1].toString(); } f({}); })
        .withNativeFunction("soltar", [this](Args a, Fin f) { if (a.size() > 2) soltar(a[0].toString(), a[1].toString(), a[2]); f({}); })
        .withNativeFunction("abrir", [this](Args, Fin f) {
            selector = std::make_unique<juce::FileChooser>(juce::String::fromUTF8("Elegí una instrumental"), juce::File(p.tema().ruta), "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.m4a");
            selector->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& c) {
                if (const auto r = c.getResult(); r.existsAsFile()) { p.bpm = {}; p.tonalidad = {}; p.cargar(r); }
            });
            f({});
        })
        .withNativeFunction("exportar", [this](Args a, Fin f) {
            p.exportar(a.size() > 0 ? a[0].toString() : juce::String("teip"), [f](juce::File r, float db, juce::String e) {
                f(objeto({ { "nombre", r.getFileName() }, { "db", db }, { "error", e } }));
            });
        })
        .withNativeFunction("arrastrar", [this](Args, Fin f) { f(p.ultima.existsAsFile() && juce::DragAndDropContainer::performExternalDragDropOfFiles({ p.ultima.getFullPathName() }, false, this)); })
        .withNativeFunction("finder", [this](Args, Fin f) { if (p.ultima.existsAsFile()) p.ultima.revealToUser(); f({}); });
}
