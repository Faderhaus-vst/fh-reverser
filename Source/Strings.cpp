// FH Reverser: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter
        { "param.length",     "Length",        "Länge" },
        { "param.division",   "Division",      "Takt" },
        { "param.crossfade",  "Crossfade",     "Crossfade" },
        { "param.mix",        "Mix",           "Mix" },
        { "param.compensate", "Latency Comp",  "Latenzausgleich" },

        // Auswahl (Notenwerte sind in beiden Sprachen gleich)
        { "choice.division.free", "Free", "Frei" },

        // Preset-Kategorien (Gesang, Kreativ kommen aus dem Kit)
        { "Rhythmisch", "Rhythmic", "Rhythmisch" },

        // Werks-Presets
        { "Schatten",      "Shadow",       "Schatten" },
        { "Halb gemischt", "Half Mixed",   "Halb gemischt" },
        { "Achtel",        "Eighths",      "Achtel" },
        { "Punktiert",     "Dotted",       "Punktiert" },
        { "Viertel",       "Quarters",     "Viertel" },
        { "Halbe",         "Halves",       "Halbe" },
        { "Schwebend",     "Floating",     "Schwebend" },
        { "Stottern",      "Stutter",      "Stottern" },
        { "Scratch",       "Scratch",      "Scratch" },
    };
    return table;
}
