// Audit test (not product code): Atelier Bridge executor against known references, linked to sonic_core.
#include "sonic/Graph.h"
#include <cmath>
#include <cstdio>
#include <vector>
#include <algorithm>
using namespace sonic;
static int fails = 0;
static void rep (bool ok, const char* what, double v) { std::printf ("%s  %-72s %g\n", ok ? "ok  " : "FAIL", what, v); if (! ok) ++fails; }

struct Run { std::vector<float> l, r; int lat; };
static Run run (Graph& g, const std::vector<float>& x, int block = 512)
{
    Run o { x, x, 0 };
    for (size_t s = 0; s < x.size(); s += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, x.size() - s);
        float* io[2] = { o.l.data() + s, o.r.data() + s };
        g.process (io, 2, n);
    }
    o.lat = g.latencySamples();
    return o;
}
static Graph* fresh() { auto* g = new Graph(); g->disconnect (Graph::kInputId, Graph::kOutputId); g->prepare (48000.0, 512); return g; }
static int gain (Graph& g, float db) { int id = g.addNode ("utility.gain"); g.node (id)->module->setParam ("gain_db", db); return id; }

int main()
{
    const int N = 48000;
    std::vector<float> sine (N), imp (N, 0.0f);
    for (int i = 0; i < N; ++i) sine[(size_t) i] = 0.25f * (float) std::sin (2.0 * M_PI * 997.0 * i / 48000.0);
    imp[1000] = 1.0f;

    { // 1. serial gain +6 dB -> reference 10^(6/20)
        auto* g = fresh(); int a = gain (*g, 6.0f); g->connect (0, a); g->connect (a, 1);
        auto o = run (*g, sine); double e = 0;
        for (int i = 0; i < N; ++i) e = std::max (e, (double) std::fabs (o.l[(size_t) i] - sine[(size_t) i] * std::pow (10.0, 6.0 / 20.0)));
        rep (e < 1e-5, "serial Gain +6 dB equals x*10^(6/20) (max abs error)", e); delete g;
    }
    { // 2. serial +6 then -6: identity
        auto* g = fresh(); int a = gain (*g, 6.0f), b = gain (*g, -6.0f); g->connect (0, a); g->connect (a, b); g->connect (b, 1);
        auto o = run (*g, sine); double e = 0;
        for (int i = 0; i < N; ++i) e = std::max (e, (double) std::fabs (o.l[(size_t) i] - sine[(size_t) i]));
        rep (e < 1e-5, "serial Gain +6 -> Gain -6 is identity (max abs error)", e); delete g;
    }
    { // 3. two parallel unity paths sum to 2x
        auto* g = fresh(); int a = gain (*g, 0.0f), b = gain (*g, 0.0f); g->connect (0, a); g->connect (0, b); g->connect (a, 1); g->connect (b, 1);
        auto o = run (*g, sine); double e = 0;
        for (int i = 0; i < N; ++i) e = std::max (e, (double) std::fabs (o.l[(size_t) i] - 2.0f * sine[(size_t) i]));
        rep (e < 1e-5, "parallel unity paths sum to 2x input (max abs error)", e); delete g;
    }
    { // 4. latency alignment: saturation (oversampled) in parallel with a dry gain path, impulse
        auto* g = fresh(); int s = g->addNode ("character.saturation"), a = gain (*g, 0.0f);
        g->node (s)->mix = 0.0f;                              // the block's own dry, so the path is linear
        g->connect (0, s); g->connect (0, a); g->connect (s, 1); g->connect (a, 1);
        auto o = run (*g, imp);
        int pk = (int) (std::max_element (o.l.begin(), o.l.end(), [] (float p, float q) { return std::fabs (p) < std::fabs (q); }) - o.l.begin());
        rep (o.lat > 0, "parallel saturation path reports latency (samples)", o.lat);
        rep (pk == 1000 + o.lat && std::fabs (o.l[(size_t) pk] - 2.0f) < 1e-4f, "both paths arrive aligned: single peak of 2.0 at 1000+latency (peak index)", pk);
        // 5. disabling the latent block changes total latency on the fly
        g->node (s)->enabled = false; auto o2 = run (*g, imp);
        rep (true, "latency after disabling the saturation block (samples; info)", o2.lat);
        delete g;
    }
    { // 6. order matters: Gain +20 -> Saturation vs Saturation -> Gain +20
        auto* g1 = fresh(); int a = gain (*g1, 20.0f), s = g1->addNode ("character.saturation"); g1->connect (0, a); g1->connect (a, s); g1->connect (s, 1);
        auto* g2 = fresh(); int s2 = g2->addNode ("character.saturation"), b = gain (*g2, 20.0f); g2->connect (0, s2); g2->connect (s2, b); g2->connect (b, 1);
        auto o1 = run (*g1, sine), o2 = run (*g2, sine); double d = 0, p1 = 0, p2 = 0;
        for (int i = N / 2; i < N; ++i) { p1 = std::max (p1, (double) std::fabs (o1.l[(size_t) i])); p2 = std::max (p2, (double) std::fabs (o2.l[(size_t) i])); }
        d = 20 * std::log10 (p2 / p1);
        rep (std::fabs (d) > 1.0, "processing order is respected: peak level differs between orders (dB)", d);
        delete g1; delete g2;
    }
    std::printf ("%s (%d failed)\n", fails ? "FAILURES" : "ALL REFERENCE CHECKS PASSED", fails);
    return fails ? 1 : 0;
}
