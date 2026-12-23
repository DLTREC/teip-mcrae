#pragma once
// Motor de Teip McRae. No depende de JUCE, así se puede probar solo.
//
// Cinta:             remuestreo sinc.
// Tono sin tempo:    primero estira en el tiempo y después remuestrea. La transposición directa
//                    de la librería desafina los graves; así queda exacto.
// Lo que suena y lo que se exporta salen del mismo código.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>
#include "signalsmith-stretch/signalsmith-stretch.h"

namespace teip {

struct Fuente {
    std::array<std::vector<float>, 2> canal;
    double sr = 44100;
    int64_t largo() const { return (int64_t) canal[0].size(); }
};

struct Perillas {
    double hz = 440, st = 0, vs = 0;
    bool cinta = false;
    double cents() const { return 1200.0 * std::log2(hz / 440.0); }
    double velocidad() const { return std::exp2((vs + (cinta ? cents() / 100 : 0)) / 12); }   // mueve tono y tempo
    double tono() const { return st + (cinta ? 0 : cents() / 100); }                          // sólo tono, en semitonos
};

struct Razon {
    double vel = 1, tono = 1;
    static Razon de(const Perillas& p) { const double t = p.tono(); return { p.velocidad(), std::abs(t) < 1e-4 ? 1.0 : std::exp2(t / 12) }; }
    bool estira() const { return tono != 1.0; }
    bool operator==(const Razon& o) const { return vel == o.vel && tono == o.tono; }
};

class Sinc {
public:
    static constexpr int cruces = 32, pasos = 512;
    Sinc() {
        const double pi = std::acos(-1.0);
        for (int i = 0; i < (int) tabla.size(); ++i) {
            const double x = double(i) / pasos;
            const double v = x >= cruces ? 0 : .42 + .5 * std::cos(pi * x / cruces) + .08 * std::cos(2 * pi * x / cruces);
            tabla[(size_t) i] = float(v * (x > 0 ? std::sin(pi * x) / (pi * x) : 1));
        }
    }
    static const Sinc& global() { static const Sinc s; return s; }
    /// Lee en la posición p (en muestras) limitando la banda a c (1 = completa)
    inline void leer(const float* a, const float* b, double p, double c, float& l, float& r) const {
        const double ancho = cruces / c, paso = c * pasos;
        const int desde = (int) std::ceil(p - ancho), hasta = (int) std::floor(p + ancho);
        double sl = 0, sr = 0;
        for (int j = desde; j <= hasta; ++j) {
            const double q = std::abs(p - j) * paso;
            const int i = (int) q;
            if (i >= cruces * pasos) continue;
            const double w = tabla[(size_t) i] + (tabla[(size_t) i + 1] - tabla[(size_t) i]) * (q - i);
            sl += a[j] * w; sr += b[j] * w;
        }
        l = float(sl * c); r = float(sr * c);
    }
private:
    std::array<float, cruces * pasos + 2> tabla {};
};

/// Un cabezal de lectura. Arranca en cualquier punto del tema y rinde audio ya transformado.
class Cabezal {
public:
    static constexpr int tramo = 256, capacidad = 1 << 15;

    void preparar(const Fuente& f) {
        fuente = &f;
        estirador.presetDefault(2, (float) f.sr, true);
        for (auto& c : cola) c.assign(capacidad, 0);
        for (auto& c : entrada) c.assign(tramo * 8, 0);
    }

    void arrancar(double posicion, Razon z) {
        razon = z; pos = posicion; escrito = 0; resto = 0;
        const int margen = Sinc::cruces * 12;                       // contexto para la primera lectura
        if (z.estira()) {
            estirador.reset();
            const double k = z.tono;                                // estira por el mismo factor que después remuestrea
            const int previo = estirador.blockSamples() / 2 + (int) std::ceil(margen / k);
            const double base = std::floor(posicion);
            lectura = (int64_t) base - previo;
            leer = estirador.inputLatency() * k + estirador.outputLatency() + previo * k + (posicion - base) * k;
        } else {
            const double base = std::floor(posicion);
            lectura = (int64_t) base - margen;
            leer = margen + (posicion - base);
        }
        // Se descarta lo que es sólo latencia
        while (leer > capacidad / 2) { const int n = capacidad / 4; asegurar(n); correr(n); }
    }

    /// destino[c][0..n). Suma nada: escribe.
    void rendir(float* L, float* R, int n, Razon z, double srSalida) {
        razon.vel = z.vel;
        if (razon.estira() && z.estira()) razon.tono = z.tono;
        const double esc = fuente->sr / srSalida, paso = razon.vel * razon.tono * esc, c = std::min(1.0, 1.0 / paso);
        const int ancho = (int) std::ceil(Sinc::cruces / c) + 2;
        const auto& sinc = Sinc::global();
        for (int hecho = 0; hecho < n;) {
            const int m = std::min(n - hecho, std::max(1, std::min(128, (int) ((capacidad / 4) / paso))));
            asegurar((int) std::ceil(leer + m * paso) + ancho);
            const float *a = cola[0].data(), *b = cola[1].data();
            for (int i = 0; i < m; ++i) { sinc.leer(a, b, leer, c, L[hecho + i], R[hecho + i]); leer += paso; }
            hecho += m;
            const int sobra = (int) leer - ancho;
            if (sobra > capacidad / 4) correr(sobra);
        }
        pos += n * razon.vel * esc;
    }

    double posicion() const { return pos; }
    Razon actual() const { return razon; }
    int latencia() const { return estirador.inputLatency() + estirador.outputLatency(); }

private:
    void asegurar(int hasta) {
        hasta = std::min(hasta, capacidad - tramo);
        while (escrito < hasta) {
            if (razon.estira()) {
                resto += tramo / razon.tono;
                const int n = (int) resto; resto -= n;
                tomar(n);
                std::array<float*, 2> e { entrada[0].data(), entrada[1].data() }, s { cola[0].data() + escrito, cola[1].data() + escrito };
                estirador.process(e, n, s, tramo);
            } else {
                tomar(tramo);
                for (int c = 0; c < 2; ++c) std::copy_n(entrada[(size_t) c].data(), tramo, cola[(size_t) c].data() + escrito);
            }
            escrito += tramo;
        }
    }
    void tomar(int n) {
        const int64_t largo = fuente->largo();
        for (int c = 0; c < 2; ++c) {
            const float* o = fuente->canal[(size_t) c].data(); float* d = entrada[(size_t) c].data();
            for (int i = 0; i < n; ++i) { const int64_t q = lectura + i; d[i] = q >= 0 && q < largo ? o[q] : 0.0f; }
        }
        lectura += n;
    }
    void correr(int n) {
        n = std::min(n, escrito);
        for (auto& c : cola) std::copy(c.begin() + n, c.begin() + escrito, c.begin());
        escrito -= n; leer -= n;
    }

    const Fuente* fuente = nullptr;
    signalsmith::stretch::SignalsmithStretch<float> estirador { 7 };
    std::array<std::vector<float>, 2> cola, entrada;
    Razon razon;
    double pos = 0, leer = 0, resto = 0;
    int64_t lectura = 0;
    int escrito = 0;
};

/// Dos cabezales que se cruzan: saltos, loops y cambios de modo no hacen clic.
class Cinta {
public:
    explicit Cinta(std::shared_ptr<const Fuente> f) : fuente(std::move(f)) { for (auto& c : cabezal) c.preparar(*fuente); }

    const Fuente& tema() const { return *fuente; }
    double posicion() const { return cabezal[(size_t) activo].posicion(); }
    void silenciar() { sonando = false; cruce = 0; }
    bool suena() const { return sonando; }

    void saltar(double posicion, Razon z) {
        activo = 1 - activo;
        cabezal[(size_t) activo].arrancar(posicion, z);
        cruce = largoCruce; anterior = sonando; sonando = true;
    }

    void rendir(float* L, float* R, int n, Razon z, double sr) {
        if (cabezal[(size_t) activo].actual().estira() != z.estira() && cruce == 0) saltar(posicion(), z);
        for (int hecho = 0; hecho < n;) {
            const int m = std::min(n - hecho, 128);
            float *l = L + hecho, *r = R + hecho;
            cabezal[(size_t) activo].rendir(l, r, m, z, sr);
            if (cruce > 0) {
                float a[128] {}, b[128] {};
                if (anterior) cabezal[(size_t) (1 - activo)].rendir(a, b, m, z, sr);
                for (int i = 0; i < m; ++i) {
                    const float g = cruce > 0 ? 1.0f - float(cruce--) / largoCruce : 1.0f;
                    l[i] = l[i] * g + a[i] * (1 - g); r[i] = r[i] * g + b[i] * (1 - g);
                }
            }
            hecho += m;
        }
    }

private:
    static constexpr int largoCruce = 384;
    std::shared_ptr<const Fuente> fuente;
    std::array<Cabezal, 2> cabezal;
    int activo = 0, cruce = 0;
    bool sonando = false, anterior = false;
};

/// Exportación: el tema entero, a la frecuencia original. avance(0..1) devuelve false para cancelar.
template <typename Avance>
Fuente exportar(const Fuente& f, const Perillas& p, Avance&& avance) {
    const Razon z = Razon::de(p);
    auto c = std::make_unique<Cabezal>();
    c->preparar(f); c->arrancar(0, z);
    Fuente s; s.sr = f.sr;
    const int64_t n = (int64_t) std::llround(double(f.largo()) / z.vel);
    for (auto& v : s.canal) v.resize((size_t) n);
    for (int64_t i = 0; i < n; i += 4096) {
        c->rendir(s.canal[0].data() + i, s.canal[1].data() + i, (int) std::min<int64_t>(4096, n - i), z, f.sr);
        if (!avance(double(i) / double(n))) return {};
    }
    return s;
}

} // namespace teip
