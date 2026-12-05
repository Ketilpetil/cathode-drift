#pragma once

#include <cmath>

// Alltid aktiv myk sinusformet kne-begrensning som ender nøyaktig på ceiling.
// Kneet ligger kneeDepth (lineær amplitude) under ceiling; over kneet følges
// y = knee + (ceiling - knee) * sin(t * pi/2), t i [0,1], slik at y(ceiling) = ceiling
// og y(>ceiling) = ceiling. Kontinuerlig og deriverbar i kne-punktet.
struct CeilingLimiter
{
    static constexpr float kneeDepth = 0.25f;

    static float kneeStart (float ceilingLinear)
    {
        return ceilingLinear > kneeDepth ? ceilingLinear - kneeDepth
                                          : ceilingLinear * 0.5f;
    }

    // Returnerer begrenset verdi; setter hit=true dersom |x| nådde ceiling.
    static float processSample (float x, float ceilingLinear, bool& hit)
    {
        const float a = std::abs (x);
        const float knee = kneeStart (ceilingLinear);

        if (a <= knee)
            return x;

        float t = (a - knee) / (ceilingLinear - knee);
        if (t >= 1.0f)
        {
            hit = true;
            t = 1.0f;
        }

        const float y = knee + (ceilingLinear - knee) * std::sin (t * float (0.5 * M_PI));
        return x < 0.0f ? -y : y;
    }
};
