// Prueba del motor nativo: afinación, duración, ataques, saltos y costo.
#include "../Source/Motor.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
using namespace teip;
static const double PI = std::acos(-1.0);
static int fallas = 0;
static void ver(bool ok, const char* que, double v) { std::printf("%s %-46s %.3f\n", ok ? "OK " : "MAL", que, v); if (!ok) ++fallas; }
static Fuente seno(double f, double sr = 44100, double seg = 5) { Fuente s; s.sr = sr; for (auto& c : s.canal) { c.resize(size_t(sr * seg)); for (size_t i = 0; i < c.size(); ++i) c[i] = float(.5 * std::sin(2 * PI * f * double(i) / sr)); } return s; }
static double fase(const float* x, double f, double sr) { double a = 0, b = 0; for (int i = 0; i < 8192; ++i) { const double w = .5 - .5 * std::cos(2 * PI * i / 8192), p = 2 * PI * f * i / sr; a += w * x[i] * std::cos(p); b -= w * x[i] * std::sin(p); } return std::atan2(b, a); }
static double medir(const std::vector<float>& x, double f, double sr) { double t = 0, p = fase(&x[44100], f, sr); const int h = 256, n = 300; for (int k = 1; k <= n; ++k) { const double q = fase(&x[size_t(44100 + k * h)], f, sr); double d = q - p - 2 * PI * f * h / sr; d -= 2 * PI * std::round(d / 2 / PI); t += d; p = q; } return f + t / (2 * PI) / (n * h / sr); }

int main() {
    struct { const char* n; Perillas p; } casos[] = {
        { "432 mismo BPM", { 432, 0, 0, false } }, { "442 mismo BPM", { 442, 0, 0, false } }, { "432 como cinta", { 432, 0, 0, true } },
        { "Transpose -2", { 440, -2, 0, false } }, { "Transpose +7", { 440, 7, 0, false } }, { "Transpose -12", { 440, -12, 0, false } },
        { "Varispeed -3", { 440, 0, -3, false } }, { "Varispeed +12", { 440, 0, 12, false } }, { "Todo junto", { 442, -2, 1, false } } };
    const auto si = [](double) { return true; };
    for (auto& c : casos) {
        const Razon z = Razon::de(c.p); double peor = 0;
        for (double f : { 55., 220., 1000. }) { const auto s = exportar(seno(f, 44100, 8), c.p, si); const double e = f * z.vel * z.tono; peor = std::max(peor, std::abs(1200 * std::log2(medir(s.canal[0], e, 44100) / e))); }
        ver(peor < .5, (std::string(c.n) + ": cents").c_str(), peor);
        Fuente g; for (auto& v : g.canal) { v.assign(44100 * 6, 0); for (int k = 1; k < 6; ++k) for (int i = 0; i < 300; ++i) v[size_t(k * 44100 + i)] = float(.8 * std::exp(-i / 60.) * std::sin(i * .35)); }
        const auto s = exportar(g, c.p, si); double d = 0;
        for (int k = 1; k < 5; ++k) { const int q = int(k * 44100 / z.vel); int m = q; for (int i = q - 3000; i < q + 3000; ++i) if (std::abs(s.canal[0][size_t(i)]) > std::abs(s.canal[0][size_t(m)])) m = i; d = std::max(d, std::abs(m - q) / 44.1); }
        ver(d < 5, (std::string(c.n) + ": ataques, ms").c_str(), d);
    }
    { // un salto en medio tiene que caer donde caería sin salto
        auto g = std::make_shared<Fuente>(); for (auto& v : g->canal) { v.assign(44100 * 6, 0); for (int i = 0; i < 300; ++i) v[size_t(3 * 44100 + i)] = float(.8 * std::exp(-i / 60.) * std::sin(i * .35)); }
        for (Perillas p : { Perillas { 440, 3, 0, false }, Perillas { 440, 0, -2, false } }) for (double sr : { 44100., 48000., 96000. }) {
            Cinta c(g); const Razon z = Razon::de(p); c.saltar(2.5 * 44100, z); std::vector<float> L((size_t) sr, 0.f), R((size_t) sr, 0.f);
            for (int i = 0; i + 100 <= (int) L.size(); i += 100) c.rendir(&L[size_t(i)], &R[size_t(i)], 100, z, sr);
            const int q = int(.5 / z.vel * sr); int m = 0; for (int i = 0; i < (int) L.size(); ++i) if (std::abs(L[size_t(i)]) > std::abs(L[size_t(m)])) m = i;
            ver(std::abs(m - q) / sr * 1000 < 5, "salto alineado, ms", std::abs(m - q) / sr * 1000);
        } }
    { // perilla moviéndose y saltos: sin clics ni valores rotos
        Cinta c(std::make_shared<Fuente>(seno(220, 44100, 30))); Perillas p; c.saltar(0, Razon::de(p)); std::vector<float> x, L(64), R(64); double peor = 0; float ant = 0;
        for (int b = 0; b < 9000; ++b) { p.st = 0; p.hz = 440 + 20 * std::sin(b * .01); p.vs = 3 * std::sin(b * .004); if (b % 700 == 699) c.saltar(44100 * 3, Razon::de(p)); c.rendir(L.data(), R.data(), 64, Razon::de(p), 48000); for (float v : L) { if (!std::isfinite(v)) ++fallas; peor = std::max(peor, (double) std::abs(v - ant)); ant = v; } }
        ver(peor < .06, "perillas en movimiento: salto máximo", peor);
    }
    { // costo
        auto f = std::make_shared<Fuente>(seno(220, 48000, 60)); Cinta c(f); const Razon z = Razon::de({ 432, -1, 1, false }); std::vector<float> L(128), R(128);
        using R_ = std::chrono::steady_clock; double arr = 0; for (int i = 0; i < 20; ++i) { const auto a = R_::now(); c.saltar(48000. * i, z); arr = std::max(arr, std::chrono::duration<double, std::milli>(R_::now() - a).count()); }
        const auto a = R_::now(); double peor = 0; for (int i = 0; i < 48000 * 20 / 128; ++i) { const auto q = R_::now(); c.rendir(L.data(), R.data(), 128, z, 48000); if (i > 20) peor = std::max(peor, std::chrono::duration<double, std::milli>(R_::now() - q).count()); }
        ver(std::chrono::duration<double>(R_::now() - a).count() / 20 < .3, "uso de CPU (1 = un núcleo)", std::chrono::duration<double>(R_::now() - a).count() / 20);
        std::printf("    arranque %.2f ms | peor bloque de 128: %.2f ms (disponible 2.67)\n", arr, peor);
    }
    std::printf(fallas ? "\n%d fallas\n" : "\nTodo bien\n", fallas); return fallas != 0;
}
