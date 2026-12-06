#include "ReverserDsp.h"

namespace
{
    struct Division { const char* name; double beats; };
    constexpr Division divisions[] = {
        { "choice.division.free", 0.0 }, { "1/32", 0.125 }, { "1/16", 0.25 }, { "1/8T", 1.0 / 3.0 }, { "1/8", 0.5 },
        { "1/8.", 0.75 }, { "1/4", 1.0 }, { "1/4.", 1.5 }, { "1/2", 2.0 } };
}

juce::StringArray ReverserDsp::divisionNames()
{
    juce::StringArray names;
    for (auto& d : divisions)
        names.add (d.name);
    return names;
}

double ReverserDsp::divisionBeats (int index)
{
    return index > 0 && index < (int) std::size (divisions) ? divisions[index].beats : 0.0;
}

int ReverserDsp::lengthSamples (const Settings& s, double sr)
{
    const double beats = divisionBeats (s.division);
    const double ms = beats > 0.0 ? beats * 60000.0 / juce::jlimit (20.0, 999.0, s.bpm) : (double) s.lengthMs;
    const double clamped = juce::jlimit ((double) minLengthMs, (double) maxLengthMs, ms);
    return juce::jlimit (64, maxLatencySamples, (int) std::round (clamped * sr / 1000.0));
}

void ReverserDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    const int maxN = juce::jmin (maxLatencySamples, (int) std::ceil (maxLengthMs * sr / 1000.0));
    const int size = juce::nextPowerOfTwo (3 * maxN + 4096);
    mask = size - 1;
    for (auto& h : history)
        h.assign ((size_t) size, 0.0f);

    dryFadeLength = juce::jmax (1, (int) (0.01 * sr));
    mix.reset (sr, 0.02);
    reset();
}

void ReverserDsp::reset()
{
    for (auto& h : history)
        std::fill (h.begin(), h.end(), 0.0f);
    writePos = 0;
    position = 0;
    segmentStart = 0;
    previousStart = (0 - length) & mask;
    previousLength = length;
    dryFade = 0;
    oldDryDelay = dryDelay = compensate ? length : 0;
}

void ReverserDsp::setInitialLength (const Settings& s)
{
    length = previousLength = lengthSamples (s, sampleRate);
    compensate = s.compensate;
    dryDelay = oldDryDelay = compensate ? length : 0;
    fadeLength = juce::jlimit (juce::jmax (2, (int) (0.002 * sampleRate)), juce::jmax (2, length / 2),
                               (int) std::round (juce::jlimit (0.0f, 0.5f, s.crossfade) * (float) length));
    mix.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, s.mix));
    reset();
}

void ReverserDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s)
{
    const int targetLength = lengthSamples (s, sampleRate);
    const float crossfade = juce::jlimit (0.0f, 0.5f, s.crossfade);
    mix.setTargetValue (juce::jlimit (0.0f, 1.0f, s.mix));

    // Latenzausgleich umgeschaltet: trockenen Weg auf die neue Verzögerung überblenden
    if (s.compensate != compensate)
    {
        compensate = s.compensate;
        oldDryDelay = dryDelay;
        dryDelay = compensate ? length : 0;
        dryFade = dryFadeLength;
    }

    const int n = buffer.getNumSamples();
    const int channels = juce::jmin (2, buffer.getNumChannels());
    constexpr float halfPi = juce::MathConstants<float>::halfPi;

    for (int i = 0; i < n; ++i)
    {
        // Stückgrenze: das eben aufgenommene Stück wird ab jetzt rückwärts gespielt
        if (position >= length)
        {
            previousStart = segmentStart;
            previousLength = length;
            segmentStart = writePos;
            position = 0;

            if (targetLength != length)
            {
                length = targetLength;
                if (compensate)
                {
                    oldDryDelay = dryDelay;
                    dryDelay = length;
                    dryFade = dryFadeLength;
                }
            }

            fadeLength = juce::jlimit (juce::jmax (2, (int) (0.002 * sampleRate)), juce::jmax (2, length / 2),
                                       (int) std::round (crossfade * (float) length));
        }

        // neues Stück blendet ein, das vorige läuft rückwärts weiter und blendet aus (gleiche Leistung)
        float gainNew = 1.0f, gainOld = 0.0f;
        if (position < fadeLength)
        {
            const float t = ((float) position + 0.5f) / (float) fadeLength;
            gainNew = std::sin (halfPi * t);
            gainOld = std::cos (halfPi * t);
        }

        const int srcNew = (segmentStart - 1 - position) & mask;
        const int srcOld = (previousStart - 1 - previousLength - position) & mask;

        float dryT = 0.0f;
        if (dryFade > 0)
            dryT = (float) dryFade-- / (float) dryFadeLength;

        const float m = mix.getNextValue();

        for (int ch = 0; ch < channels; ++ch)
        {
            auto* x = buffer.getWritePointer (ch);
            auto& h = history[ch];
            h[(size_t) writePos] = x[i];

            float wet = gainNew * h[(size_t) srcNew];
            if (gainOld > 0.0f)
                wet += gainOld * h[(size_t) srcOld];

            float dry = h[(size_t) ((writePos - dryDelay) & mask)];
            if (dryT > 0.0f)
                dry = dryT * h[(size_t) ((writePos - oldDryDelay) & mask)] + (1.0f - dryT) * dry;

            x[i] = dry + m * (wet - dry);
        }

        writePos = (writePos + 1) & mask;
        ++position;
    }
}
