// Messprogramm für FH Reverser - läuft im Release-CI, Release nur wenn alles grün ist.
#include "ReverserDsp.h"
#include "PbTest.h"

using namespace pbtest;
using juce::String;

namespace
{
    constexpr double sr = 48000.0;

    void processRange (ReverserDsp& dsp, Buffer& b, int start, int length, const ReverserDsp::Settings& s)
    {
        for (int pos = start; pos < start + length; pos += 512)
        {
            Buffer view (b.getArrayOfWritePointers(), b.getNumChannels(), pos, juce::jmin (512, start + length - pos));
            dsp.process (view, s);
        }
    }

    void processAll (ReverserDsp& dsp, Buffer& b, const ReverserDsp::Settings& s) { processRange (dsp, b, 0, b.getNumSamples(), s); }

    ReverserDsp make (const ReverserDsp::Settings& s, int channels = 2)
    {
        ReverserDsp dsp;
        dsp.prepare (sr, 512, channels);
        dsp.setInitialLength (s);
        return dsp;
    }
}

int main()
{
    Report r ("FH Reverser");

    // Latenz = Länge: 100 ms -> 4800 Samples; trockener Weg (Mix 0) kommt genau um die gemeldete Latenz später
    {
        ReverserDsp::Settings s;
        s.lengthMs = 100.0f;
        s.compensate = true;
        s.mix = 0.0f;
        auto dsp = make (s);
        auto x = impulse (20000, 100);
        processAll (dsp, x, s);
        r.check (dsp.getLatencySamples() == 4800, "Länge 100 ms: gemeldete Latenz " + String (dsp.getLatencySamples()) + " Samples");
        r.check (indexOfPeak (x) == 100 + dsp.getLatencySamples() && near (x.getSample (0, 4900), 1.0f, 1.0e-6f),
                 "Mix 0 %: Original um genau die Latenz verzögert (Sample " + String (indexOfPeak (x)) + ")");
    }

    // Rückwärts: eine Rampe im ersten Stück kommt im zweiten Stück fallend heraus;
    // die Stückmitte bleibt zeitgleich mit dem Original (+ Latenz)
    {
        ReverserDsp::Settings s;
        s.lengthMs = 100.0f;
        s.compensate = true;
        s.crossfade = 0.0f;
        auto dsp = make (s);
        const int len = 4800;
        Buffer x (2, 3 * len);
        x.clear();
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < len; ++i)
                x.setSample (ch, i, (float) i / (float) len);
        processAll (dsp, x, s);
        const float quarter = x.getSample (0, len + len / 4), threeQuarter = x.getSample (0, len + 3 * len / 4);
        const float expectQuarter = (float) (len - 1 - len / 4) / (float) len, expectThree = (float) (len - 1 - 3 * len / 4) / (float) len;
        r.check (near (quarter, expectQuarter, 1.0e-4f) && near (threeQuarter, expectThree, 1.0e-4f),
                 "Rampe rückwärts: " + fmt (quarter, 3) + " -> " + fmt (threeQuarter, 3) + " (soll " + fmt (expectQuarter, 3) + " -> "
                     + fmt (expectThree, 3) + ")");

        // Impuls in der Stückmitte kommt genau nach der Latenz heraus
        auto dsp2 = make (s);
        auto y = impulse (3 * len, len / 2);
        processAll (dsp2, y, s);
        const int at = indexOfPeak (y);
        r.check (std::abs (at - (len / 2 + len)) <= 1, "Impuls in der Stückmitte: kommt bei " + String (at) + " (Latenz "
                                                            + String (at - len / 2) + " Samples)");
    }

    // Songtempo: 1/8 bei 120 BPM = 250 ms = 12000 Samples Latenz
    {
        ReverserDsp::Settings s;
        s.division = ReverserDsp::divisionNames().indexOf ("1/8");
        s.bpm = 120.0;
        s.compensate = true;
        auto dsp = make (s);
        r.check (dsp.getLatencySamples() == 12000, "Tempo 1/8 bei 120 BPM: Latenz " + String (dsp.getLatencySamples()) + " Samples");
    }

    // Übergänge ohne Knackser, Pegel bleibt gleich
    {
        ReverserDsp::Settings s;
        s.lengthMs = 120.0f;
        s.crossfade = 0.15f;
        auto dsp = make (s);
        auto x = sine (220.0, 2.0, sr, 0.5f);
        processAll (dsp, x, s);
        const float step = maxStep (x, 0), natural = 0.5f * juce::MathConstants<float>::twoPi * 220.0f / (float) sr;
        r.check (step < natural * 1.6f, "Sinus rückwärts: keine Knackser an den Stückgrenzen (Schritt " + fmt (step, 4)
                                             + ", Sinus allein " + fmt (natural, 4) + ")");

        auto dspN = make (s);
        auto n = noise (2.0, sr, 0.5f);
        const auto in = n;
        processAll (dspN, n, s);
        const float level = rmsDb (n, 24000, 48000) - rmsDb (in, 24000, 48000);
        r.check (std::abs (level) < 1.0f, "Rauschen: Pegel rückwärts " + fmt (level, 2) + " dB zum Original");
    }

    // Länge ändern beim Spielen: übernimmt an der Stückgrenze, ohne Knackser
    {
        ReverserDsp::Settings s;
        s.lengthMs = 100.0f;
        s.compensate = true;
        s.mix = 0.5f;
        auto dsp = make (s);
        auto x = sine (220.0, 2.0, sr, 0.5f);
        processRange (dsp, x, 0, 30000, s);
        s.lengthMs = 300.0f;
        processRange (dsp, x, 30000, x.getNumSamples() - 30000, s);
        const float step = maxStep (x, 0), natural = 0.5f * juce::MathConstants<float>::twoPi * 220.0f / (float) sr;
        r.check (dsp.getLatencySamples() == 14400 && step < natural * 2.0f,
                 "Länge 100 -> 300 ms: neue Latenz " + String (dsp.getLatencySamples()) + ", größter Schritt " + fmt (step, 4));
    }

    // Mono, laut, Stille
    {
        ReverserDsp::Settings s;
        auto mono = make (s, 1);
        auto m = noise (1.0, sr, 1.0f, 1);
        processAll (mono, m, s);
        r.check (allFinite (m) && peak (m) <= 1.5f, "Mono, lautes Rauschen: gültige Werte");

        auto quietDsp = make (s);
        auto quiet = silence (1.0, sr);
        processAll (quietDsp, quiet, s);
        r.check (peak (quiet) < 1.0e-6f, "Stille bleibt still");
    }

    // Standard wie die Referenz: ohne Latenzausgleich -> Latenz 0, Original (Mix 0) unverzögert
    {
        ReverserDsp::Settings s;
        s.mix = 0.0f;
        auto dsp = make (s);
        auto x = impulse (20000, 100);
        processAll (dsp, x, s);
        r.check (dsp.getLatencySamples() == 0, "Standard: gemeldete Latenz " + String (dsp.getLatencySamples()) + " Samples (Referenz 0)");
        r.check (indexOfPeak (x) == 100 && near (x.getSample (0, 100), 1.0f, 1.0e-6f), "Standard, Mix 0 %: Original unverzögert");
    }

    // Latenzausgleich beim Spielen umschalten: Latenz folgt, trockener Weg ohne Knackser
    {
        ReverserDsp::Settings s;
        s.mix = 0.0f;
        auto dsp = make (s);
        auto x = sine (220.0, 2.0, sr, 0.5f);
        processRange (dsp, x, 0, 30000, s);
        s.compensate = true;
        processRange (dsp, x, 30000, 30000, s);
        const int on = dsp.getLatencySamples();
        s.compensate = false;
        processRange (dsp, x, 60000, x.getNumSamples() - 60000, s);
        const float step = maxStep (x, 0), natural = 0.5f * juce::MathConstants<float>::twoPi * 220.0f / (float) sr;
        r.check (on == 12000 && dsp.getLatencySamples() == 0 && step < natural * 2.0f,
                 "Latenzausgleich an/aus beim Spielen: Latenz " + String (on) + " -> " + String (dsp.getLatencySamples())
                     + ", größter Schritt " + fmt (step, 4));
    }

    return r.finish();
}
