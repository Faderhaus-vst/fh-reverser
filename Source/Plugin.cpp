#include "PbPlugin.h"
#include "ReverserDsp.h"

using namespace juce;

/** FH Reverser: spielt den Klang in Stücken rückwärts. Standard ohne Latenz (wie die Referenz); mit Latenzausgleich
    wird eine Stücklänge dem Host gemeldet und das Original passend verzögert. */
class ReverserProcessor : public pb::Processor
{
public:
    ReverserProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::msParam ("length", "param.length", ReverserDsp::minLengthMs, ReverserDsp::maxLengthMs, 250.0f));
        layout.add (pb::choiceParam ("division", "param.division", ReverserDsp::divisionNames(), 0));
        layout.add (pb::floatParam ("crossfade", "param.crossfade", 0.0f, 50.0f, 15.0f, "%", 0.0f, 0));
        layout.add (pb::percentParam ("mix", "param.mix", 1.0f));
        // ab 1.1.0 hinten angehängt; Projekte aus 1.0.0 laden mit Latenzausgleich an (siehe setStateInformation)
        layout.add (pb::boolParam ("compensate", "param.compensate", false));
        return layout;
    }

    StringArray getEditorParameters() const override { return { "length", "division", "crossfade", "mix", "compensate" }; }
    Point<int> getEditorSize() const override { return { 640, 230 }; }

    /** Takt zeigt bei Sync aus 1/8 (Soll-Bild). */
    pb::ControlStyle getControlStyle (const String& id) const override
    {
        pb::ControlStyle s;
        if (id == "division")
            s.beatShownWhenFree = ReverserDsp::divisionNames().indexOf ("1/8");
        return s;
    }

    // Takt: 0 Frei, 1 1/32, 4 1/8, 5 1/8., 6 1/4, 8 1/2
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Gesang", "Schatten",              { { "division", 4 }, { "crossfade", 30 }, { "mix", 35 } } },
            { "Gesang", "Halb gemischt",       { { "division", 6 }, { "crossfade", 25 }, { "mix", 50 } } },

            { "Rhythmisch", "Achtel",               { { "division", 4 } } },
            { "Rhythmisch", "Punktiert",           { { "division", 5 } } },
            { "Rhythmisch", "Viertel",              { { "division", 6 } } },
            { "Rhythmisch", "Halbe",                { { "division", 8 }, { "crossfade", 25 } } },

            { "Kreativ", "Schwebend",              { { "division", 6 }, { "crossfade", 50 }, { "mix", 60 } } },
            { "Kreativ", "Stottern",               { { "division", 1 }, { "crossfade", 10 } } },
            { "Kreativ", "Scratch",                { { "length", 40 }, { "crossfade", 5 } } },
        };
    }

    /** Projekte aus 1.0.0 kennen den Schalter nicht und liefen immer mit Latenzausgleich: dort bleibt er an. */
    void setStateInformation (const void* data, int sizeInBytes) override
    {
        pb::Processor::setStateInformation (data, sizeInBytes);
        if (auto xml = getXmlFromBinary (data, sizeInBytes))
        {
            bool known = false;
            for (auto* child : xml->getChildIterator())
                known = known || child->getStringAttribute ("id") == "compensate";
            if (! known)
                if (auto* p = params.getParameter ("compensate"))
                    p->setValueNotifyingHost (1.0f);
        }
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
        dsp.setInitialLength (currentSettings());
        setDspLatency (dsp.getLatencySamples());
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override
    {
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto b = pos->getBpm())
                    bpm.store (*b);

        dsp.process (buffer, currentSettings());
        setDspLatency (dsp.getLatencySamples());   // ändert sich nur, wenn die Länge an einer Stückgrenze wechselt
    }

private:
    ReverserDsp::Settings currentSettings() const
    {
        ReverserDsp::Settings s;
        s.lengthMs = param ("length");
        s.division = (int) param ("division");
        s.bpm = bpm.load();
        s.crossfade = param ("crossfade") / 100.0f;
        s.mix = param ("mix");
        s.compensate = param ("compensate") > 0.5f;
        return s;
    }

    ReverserDsp dsp;
    std::atomic<double> bpm { 120.0 };
};

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ReverserProcessor(); }
