module mono.std.core.math_native;

import core.stdc.math : cSqrt = sqrt, cFloor = floor, cCeil = ceil,
                        cRound = round, cSin = sin, cCos = cos, cTan = tan,
                        cTrunc = trunc, cExp = exp, cLog = log, cLog2 = log2,
                        cLog10 = log10, cAsin = asin, cAcos = acos, cAtan = atan,
                        cAtan2 = atan2, cHypot = hypot, cCbrt = cbrt, cSinh = sinh,
                        cCosh = cosh, cTanh = tanh, cFmod = fmod;

extern(C) nothrow @nogc
{
    double ms_math_sqrt(double x)  { return cSqrt(x); }
    double ms_math_floor(double x) { return cFloor(x); }
    double ms_math_ceil(double x)  { return cCeil(x); }
    double ms_math_round(double x) { return cRound(x); }
    double ms_math_sin(double x)   { return cSin(x); }
    double ms_math_cos(double x)   { return cCos(x); }
    double ms_math_tan(double x)   { return cTan(x); }
    double ms_math_trunc(double x) { return cTrunc(x); }
    double ms_math_exp(double x)   { return cExp(x); }
    double ms_math_log(double x)   { return cLog(x); }
    double ms_math_log2(double x)  { return cLog2(x); }
    double ms_math_log10(double x) { return cLog10(x); }
    double ms_math_asin(double x)  { return cAsin(x); }
    double ms_math_acos(double x)  { return cAcos(x); }
    double ms_math_atan(double x)  { return cAtan(x); }
    double ms_math_atan2(double y, double x) { return cAtan2(y, x); }
    double ms_math_hypot(double x, double y) { return cHypot(x, y); }
    double ms_math_cbrt(double x)  { return cCbrt(x); }
    double ms_math_sinh(double x)  { return cSinh(x); }
    double ms_math_cosh(double x)  { return cCosh(x); }
    double ms_math_tanh(double x)  { return cTanh(x); }
    double ms_math_fmod(double x, double y) { return cFmod(x, y); }
}
