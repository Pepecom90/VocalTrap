#pragma once
#include "Common.h"

namespace vt
{
inline const char* const kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

struct ScaleDef { const char* name; int n; int steps[12]; };

inline const ScaleDef kScales[] =
{
    { u8"Cromática",                 12, { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
    { "Mayor",                            7,  { 0, 2, 4, 5, 7, 9, 11 } },
    { "Menor natural",                    7,  { 0, 2, 3, 5, 7, 8, 10 } },
    { u8"Menor armónica",            7,  { 0, 2, 3, 5, 7, 8, 11 } },
    { u8"Pentatónica menor",         5,  { 0, 3, 5, 7, 10 } },
    { u8"Pentatónica mayor",         5,  { 0, 2, 4, 7, 9 } },
    { "Frigia",                           7,  { 0, 1, 3, 5, 7, 8, 10 } },
    { u8"Frigia dominante (española)", 7,  { 0, 1, 4, 5, 7, 8, 10 } },
    { u8"Dórica",                    7,  { 0, 2, 3, 5, 7, 9, 10 } },
    { "Blues",                            6,  { 0, 3, 5, 6, 7, 10 } },
};
constexpr int kNumScales = (int) (sizeof (kScales) / sizeof (kScales[0]));

inline bool inScale (int midiNote, int key, int scale)
{
    const ScaleDef& s = kScales[scale];
    const int pc = (((midiNote - key) % 12) + 12) % 12;
    for (int i = 0; i < s.n; ++i)
        if (s.steps[i] == pc) return true;
    return false;
}

// Nota de la escala mas cercana a "midi" (con histeresis respecto a la nota anterior para evitar parpadeos).
inline int snapToScale (float midi, int key, int scale, int prev = -1000, float hysteresis = 0.2f)
{
    const int base = (int) std::floor (midi);
    int best = base;
    float bestD = 1.0e9f;
    for (int n = base - 3; n <= base + 4; ++n)
    {
        if (! inScale (n, key, scale)) continue;
        const float d = std::fabs (midi - (float) n);
        if (d < bestD) { bestD = d; best = n; }
    }
    if (prev > -100 && inScale (prev, key, scale))
        if (std::fabs (midi - (float) prev) <= bestD + hysteresis)
            return prev;
    return best;
}

} // namespace vt
