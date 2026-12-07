#pragma once
#include "Parameters.h"
#include <vector>

// Presets de fabrica. Cada preset parte de los valores por defecto (salvo Tono y ganancias
// de entrada/salida, que se respetan) y solo lista lo que cambia.
// Escalas: 0 Cromatica, 1 Mayor, 2 Menor natural, 3 Menor armonica, 4 Pentatonica menor,
//          5 Pentatonica mayor, 6 Frigia, 7 Frigia dominante, 8 Dorica, 9 Blues
// Divisiones delay: 0 1/2, 1 1/4, 2 1/4., 3 1/4T, 4 1/8, 5 1/8., 6 1/8T, 7 1/16, 8 1/16.
namespace vtpresets
{
struct Value { const char* id; float value; };
struct Preset { const char* name; std::vector<Value> values; };

inline const std::vector<Preset>& all()
{
    using namespace pid;
    static const std::vector<Preset> list =
    {
        { "Init (limpio)", {} },

        { u8"Trap Latino – Autotune duro", {
            { tuneOn, 1 }, { scale, 4 }, { speed, 0 }, { amount, 100 }, { humanize, 0 },
            { hpf, 90 }, { mudGain, -2.5f }, { presGain, 2.5f }, { airGain, 3.5f },
            { thresh, -20 }, { ratio, 4 }, { attack, 4 }, { release, 70 }, { makeup, 4 }, { deess, 40 },
            { dSync, 1 }, { dDiv, 5 }, { dFb, 28 }, { dTone, 4500 }, { dPing, 1 }, { dDuck, 55 }, { dMix, 20 },
            { rSize, 45 }, { rDecay, 1.6f }, { rPre, 25 }, { rDamp, 55 }, { rLow, 220 }, { rMix, 12 } } },

        { u8"Reggaetón Clásico", {
            { scale, 2 }, { speed, 18 }, { amount, 90 }, { humanize, 15 },
            { hpf, 80 }, { mudGain, -1.5f }, { presGain, 2.0f }, { airGain, 2.5f },
            { thresh, -18 }, { ratio, 3.5f }, { attack, 6 }, { release, 90 }, { makeup, 3 }, { deess, 35 },
            { dDiv, 4 }, { dFb, 22 }, { dTone, 5000 }, { dDuck, 50 }, { dMix, 14 },
            { rSize, 40 }, { rDecay, 1.2f }, { rPre, 15 }, { rMix, 10 } } },

        { "Perreo / Dembow (seco y cercano)", {
            { scale, 4 }, { speed, 6 }, { amount, 100 }, { humanize, 5 },
            { hpf, 100 }, { mudGain, -3.0f }, { presGain, 3.0f }, { airGain, 2.0f },
            { thresh, -22 }, { ratio, 4.5f }, { attack, 3 }, { release, 60 }, { makeup, 5 }, { deess, 45 },
            { dDiv, 7 }, { dFb, 15 }, { dDuck, 70 }, { dMix, 8 },
            { rSize, 25 }, { rDecay, 0.8f }, { rPre, 10 }, { rMix, 7 } } },

        { u8"Trap Melódico – Armonías", {
            { scale, 4 }, { speed, 0 }, { amount, 100 }, { humanize, 0 },
            { harmOn, 1 }, { hHuman, 45 },
            { h1On, 1 }, { h1Int, 4 }, { h1Lvl, -7 }, { h1Pan, -0.55f },
            { h2On, 1 }, { h2Int, 7 }, { h2Lvl, -8 }, { h2Pan, 0.55f },
            { h3On, 1 }, { h3Int, -12 }, { h3Lvl, -11 }, { h3Pan, 0 },
            { hpf, 90 }, { mudGain, -2.0f }, { presGain, 2.0f }, { airGain, 4.0f },
            { thresh, -20 }, { ratio, 4 }, { makeup, 4 }, { deess, 45 },
            { dDiv, 1 }, { dFb, 40 }, { dDuck, 60 }, { dMix, 25 },
            { rSize, 70 }, { rDecay, 2.8f }, { rPre, 30 }, { rDamp, 45 }, { rMix, 22 } } },

        { "Rap Natural (sutil)", {
            { scale, 0 }, { speed, 90 }, { amount, 45 }, { humanize, 60 },
            { hpf, 85 }, { mudGain, -1.0f }, { presGain, 1.5f }, { airGain, 1.0f },
            { thresh, -16 }, { ratio, 3 }, { attack, 8 }, { release, 110 }, { makeup, 2 }, { deess, 30 },
            { dMix, 8 }, { dFb, 20 }, { rSize, 35 }, { rDecay, 1.0f }, { rMix, 8 } } },

        { u8"Reggaetón Romántico", {
            { scale, 3 }, { speed, 25 }, { amount, 85 }, { humanize, 30 },
            { harmOn, 1 }, { hHuman, 40 },
            { h1On, 1 }, { h1Int, 4 }, { h1Lvl, -10 }, { h1Pan, -0.5f },
            { h2On, 1 }, { h2Int, 7 }, { h2Lvl, -11 }, { h2Pan, 0.5f },
            { h3On, 0 },
            { hpf, 80 }, { mudGain, -1.5f }, { presGain, 1.5f }, { airGain, 3.0f },
            { thresh, -18 }, { ratio, 3 }, { release, 100 }, { makeup, 3 },
            { dDiv, 5 }, { dFb, 30 }, { dMix, 16 }, { rSize, 60 }, { rDecay, 2.2f }, { rMix, 18 } } },

        { "Ad-libs (efecto grande)", {
            { scale, 4 }, { speed, 0 }, { amount, 100 }, { humanize, 0 },
            { harmOn, 1 }, { hHuman, 55 },
            { h1On, 1 }, { h1Int, 12 }, { h1Lvl, -6 }, { h1Pan, -0.7f },
            { h2On, 1 }, { h2Int, -12 }, { h2Lvl, -8 }, { h2Pan, 0.7f },
            { h3On, 0 },
            { hpf, 150 }, { presGain, 2.0f }, { airGain, 4.0f },
            { thresh, -22 }, { ratio, 5 }, { makeup, 5 }, { deess, 50 },
            { dDiv, 1 }, { dFb, 55 }, { dTone, 4000 }, { dDuck, 40 }, { dMix, 35 },
            { rSize, 85 }, { rDecay, 4.5f }, { rPre, 40 }, { rDamp, 60 }, { rMix, 35 } } },

        { "Voz limpia (solo mezcla)", {
            { tuneOn, 0 }, { harmOn, 0 },
            { hpf, 80 }, { presGain, 1.5f },
            { thresh, -18 }, { ratio, 3 }, { makeup, 3 },
            { delayOn, 0 }, { rMix, 8 }, { rDecay, 1.0f } } },
    };
    return list;
}

} // namespace vtpresets
