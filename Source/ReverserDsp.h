#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

/** DSP von FH Reverser: nimmt fortlaufend Stücke der eingestellten Länge auf und spielt jedes rückwärts ab,
    während das nächste aufgenommen wird. Technisch nötige Latenz = eine Länge (Mitte jedes Stücks bleibt
    zeitgleich mit dem Original). Übergänge zwischen den Stücken werden überblendet (Crossfade). */
class ReverserDsp
{
public:
    struct Settings
    {
        float lengthMs = 250.0f;  // frei, gilt bei division == 0
        int division = 0;         // 0 = frei, sonst Notenwert aus divisionNames()
        double bpm = 120.0;
        float crossfade = 0.15f;  // 0 .. 0,5 einer Länge (mindestens 2 ms)
        float mix = 1.0f;         // 0 = nur Original, 1 = nur rückwärts
        bool compensate = false;  // Latenzausgleich: Original um eine Länge verzögern und dem Host melden
    };

    static constexpr float minLengthMs = 30.0f, maxLengthMs = 1000.0f;
    static constexpr int maxLatencySamples = 65535;   // Grenze des FH Kits

    static juce::StringArray divisionNames();
    static double divisionBeats (int index);

    /** Länge eines Stücks in Samples (frei oder aus Tempo), begrenzt. */
    static int lengthSamples (const Settings&, double sampleRate);

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    /** Stellt die Länge sofort ein (vor dem Abspielen, damit die gemeldete Latenz gleich stimmt). */
    void setInitialLength (const Settings&);

    void process (juce::AudioBuffer<float>&, const Settings&);

    /** Aktuelle Latenz in Samples: mit Latenzausgleich die Länge des laufenden Stücks, sonst 0 (wie die Referenz). */
    int getLatencySamples() const noexcept { return compensate ? length : 0; }

private:
    double sampleRate = 44100.0;
    std::vector<float> history[2];
    int mask = 0;
    int writePos = 0;          // fortlaufend (mit mask in den Puffer)
    int length = 4800;         // N des laufenden Stücks
    int previousLength = 4800; // N des vorigen Stücks (für dessen Ausklang)
    int position = 0;          // Position im laufenden Stück
    int segmentStart = 0;      // writePos am Anfang des laufenden Stücks
    int previousStart = 0;
    int fadeLength = 96;

    // trockener Weg, mit Latenzausgleich um die Latenz verzögert; bei Wechseln kurz überblenden
    bool compensate = false;
    int dryDelay = 0, oldDryDelay = 0, dryFade = 0, dryFadeLength = 480;

    juce::SmoothedValue<float> mix { 1.0f };
};
