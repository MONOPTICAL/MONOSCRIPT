module mono.std.core.math_native;

import core.stdc.math : cSqrt = sqrt, cFloor = floor, cCeil = ceil,
                        cRound = round, cSin = sin, cCos = cos, cTan = tan;

extern(C) nothrow @nogc
{
    double ms_math_sqrt(double x)  { return cSqrt(x); }
    double ms_math_floor(double x) { return cFloor(x); }
    double ms_math_ceil(double x)  { return cCeil(x); }
    double ms_math_round(double x) { return cRound(x); }
    double ms_math_sin(double x)   { return cSin(x); }
    double ms_math_cos(double x)   { return cCos(x); }
    double ms_math_tan(double x)   { return cTan(x); }
}