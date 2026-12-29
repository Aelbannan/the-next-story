#include "atn/AnimEngine.h"

#include <math.h>

#include "atn/MathUtil.h"

// Evaluation of Maya animation curves. The functions below AnimSegment are those of animEngine.c in the developer kit
// of Autodesk Maya, with float instead of double; the names of functions, types and variables are taken from there.

typedef float EtFloat;
typedef float EtTime;
typedef float EtValue;
typedef int EtInt;
typedef int EtBoolean;

#define kFalse 0
#define kTrue 1

// Coefficients of one segment.
struct EtCurve {
    EtBoolean isLinear;  // +0x00
    EtValue fX1;         // +0x04
    EtValue fX4;         // +0x08
    EtFloat fCoeff[4];   // +0x0C, x of a Bezier curve or value of a Hermite curve
    EtFloat fPolyY[4];   // +0x1C
};

struct AG_POLYNOMIAL {
    EtFloat* p;
    EtInt deg;
};

static EtBoolean engineBezierCreate(EtCurve* animCurve, EtValue* x, EtValue* y);
static EtValue engineBezierEvaluate(EtCurve* animCurve, EtTime time);
static void engineHermiteCreate(EtCurve* animCurve, EtValue* x, EtValue* y);
static EtValue engineHermiteEvaluate(EtCurve* animCurve, EtTime time);

static EtFloat sMachineTolerance;

static const EtFloat kOneThird = 1.0f / 3.0f;
static const EtFloat kTwoThirds = 2.0f / 3.0f;
static const EtFloat kFourThirds = 4.0f / 3.0f;
static const EtFloat kMaxTan = 5729577.9485111479f;

namespace atn {

AnimSegment::AnimSegment(const Vector4& start, const Vector4& end, float time, bool weighted) {
    mTime = time;
    mWeighted = weighted;
    mX[0] = start.x;
    mY[0] = start.y;
    mX[1] = start.x + kOneThird * start.z;
    mY[1] = start.y + kOneThird * start.w;
    mX[3] = end.x;
    mY[3] = end.y;
    mX[2] = end.x - kOneThird * end.z;
    mY[2] = end.y - kOneThird * end.w;
}

float AnimSegment::Evaluate() {
    EtCurve curve;
    curve.isLinear = kFalse;
    if (mWeighted) {
        if (engineBezierCreate(&curve, mX, mY)) {
            return engineBezierEvaluate(&curve, mTime);
        }
        return 0.0f;
    }
    engineHermiteCreate(&curve, mX, mY);
    return engineHermiteEvaluate(&curve, mTime);
}

}  // namespace atn

// Name descriptive.
static bool equal(EtFloat a, EtFloat b) {
    return ABS(a - b) <= 0.0001f;
}

static void init_tolerance() {
    EtInt test;
    EtFloat one = 1.0f;
    sMachineTolerance = one;
    do {
        sMachineTolerance *= 0.5f;
        test = sMachineTolerance + one > one;
    } while (test);
    sMachineTolerance = 2.0f * sMachineTolerance;
}

// Moves the control values into the ellipse x1^2 + x2^2 - 2(x1 + x2) + x1*x2 + 1 = 0.
static void constrainInsideBounds(EtFloat* x1, EtFloat* x2) {
    if (*x1 + sMachineTolerance < kFourThirds) {
        EtFloat b = *x1 - 2.0f;
        EtFloat c = *x1 - 1.0f;
        EtFloat discr = sqrt(b * b - 4.0f * c * c);
        EtFloat root = (-b + discr) * 0.5f;
        if (*x2 + sMachineTolerance > root) {
            *x2 = root - sMachineTolerance;
        } else {
            root = (-b - discr) * 0.5f;
            if (*x2 < root + sMachineTolerance) {
                *x2 = root + sMachineTolerance;
            }
        }
    } else {
        *x1 = kFourThirds - sMachineTolerance;
        *x2 = kOneThird - sMachineTolerance;
    }
}

static void checkMonotonic(EtFloat* x1, EtFloat* x2) {
    // The control vector [0 x1 (1-x2) 1] is more symmetric.
    *x2 = 1.0f - *x2;

    // x1 and x2 must always be positive.
    if (*x1 < 0.0) {
        *x1 = 0.0f;
    }
    if (*x2 < 0.0) {
        *x2 = 0.0f;
    }

    // If one is greater than 1, both have to be inside the ellipse.
    if (*x1 > 1.0f || *x2 > 1.0f) {
        EtFloat d = *x1 * (*x1 - 2.0f + *x2) + *x2 * (*x2 - 2.0f) + 1.0f;
        if (d + sMachineTolerance > 0.0f) {
            constrainInsideBounds(x1, x2);
        }
    }

    *x2 = 1.0f - *x2;
}

// Converts a polynomial from the Bezier basis to the power basis (t^3 t^2 t 1).
static void bezierToPower(EtFloat a1, EtFloat b1, EtFloat c1, EtFloat d1, EtFloat* a2, EtFloat* b2, EtFloat* c2,
                          EtFloat* d2) {
    EtFloat a = b1 - a1;
    EtFloat b = c1 - b1;
    EtFloat c = d1 - c1;
    EtFloat d = b - a;
    *a2 = c - b - d;
    *b2 = d + d + d;
    *c2 = a + a + a;
    *d2 = a1;
}

// Value of a polynomial.
static EtFloat ag_horner1(EtFloat P[], EtInt deg, EtFloat s) {
    EtFloat h = P[deg];
    while (--deg >= 0) {
        h = s * h + P[deg];
    }
    return h;
}

// Zero of a polynomial between a and b, where the values fa and fb have opposite signs.
static EtFloat ag_zeroin2(EtFloat a, EtFloat b, EtFloat fa, EtFloat fb, EtFloat tol, AG_POLYNOMIAL* pars) {
    EtInt test;
    EtFloat c, d, e, fc, del, m, machtol, p, q, r, s;

    machtol = sMachineTolerance;

label1:
    c = a;
    fc = fa;
    d = b - a;
    e = d;
label2:
    if (fabsf(fc) < fabsf(fb)) {
        a = b;
        b = c;
        c = a;
        fa = fb;
        fb = fc;
        fc = fa;
    }

    // convergence test
    del = 2.0f * machtol * fabsf(b) + 0.5f * tol;
    m = 0.5f * (c - b);
    test = (fabsf(m) > del) && !equal(fb, 0.0f);
    if (test) {
        if (fabsf(e) < del || fabsf(fa) <= fabsf(fb)) {
            // bisection
            d = m;
            e = d;
        } else {
            s = fb / fa;
            if (a == c) {
                // linear interpolation
                p = 2.0f * m * s;
                q = 1.0f - s;
            } else {
                // inverse quadratic interpolation
                q = fa / fc;
                r = fb / fc;
                p = s * (2.0f * m * q * (q - r) - (b - a) * (r - 1.0f));
                q = (q - 1.0f) * (r - 1.0f) * (s - 1.0f);
            }
            // adjust the sign
            if (p > 0.0) {
                q = -q;
            } else {
                p = -p;
            }
            // check if the interpolation is acceptable
            s = e;
            e = d;
            if (2.0 * p < 3.0 * m * q - fabsf(del * q) && p < fabs(0.5 * s * q)) {
                d = p / q;
            } else {
                d = m;
                e = d;
            }
        }
        // complete the step
        a = b;
        fa = fb;
        if (fabsf(d) > del) {
            b += d;
        } else if (m > 0.0) {
            b += del;
        } else {
            b -= del;
        }
        fb = ag_horner1(pars->p, pars->deg, b);
        test = fb * (fc / fabsf(fc)) > 0.0;
        if (test) {
            goto label1;
        } else {
            goto label2;
        }
    }
    return b;
}

// The same without the values at the limits.
static EtFloat ag_zeroin(EtFloat a, EtFloat b, EtFloat tol, AG_POLYNOMIAL* pars) {
    EtFloat fa, fb;

    fa = ag_horner1(pars->p, pars->deg, a);
    if (fabsf(fa) < sMachineTolerance) {
        return a;
    }

    fb = ag_horner1(pars->p, pars->deg, b);
    if (fabsf(fb) < sMachineTolerance) {
        return b;
    }

    return ag_zeroin2(a, b, fa, fb, tol, pars);
}

// All zeros of a polynomial between a and b, found between the zeros of its derivative. Returns their number, -1 if the
// polynomial is 0.
static EtInt polyZeroes(EtFloat Poly[], EtInt deg, EtFloat a, EtInt a_closed, EtFloat b, EtInt b_closed,
                        EtFloat Roots[]) {
    EtInt i, left_ok, right_ok, nr, ndr, skip;
    EtFloat e, f, s, pe, ps, tol, *p, p_x[22], *d, d_x[22], *dr, dr_x[22];
    AG_POLYNOMIAL ply;

    e = pe = 0.0f;
    f = 0.0f;

    for (i = 0; i < deg + 1; ++i) {
        f += fabsf(Poly[i]);
    }
    tol = (fabsf(a) + fabsf(b)) * (deg + 1) * sMachineTolerance;

    // Zero polynomial to tolerance?
    if (f <= tol) {
        return -1;
    }

    p = p_x;
    d = d_x;
    dr = dr_x;
    for (i = 0; i < deg + 1; ++i) {
        p[i] = 1.0f / f * Poly[i];
    }

    // determine the true degree
    while (deg > 0 && fabsf(p[deg]) < tol) {
        deg--;
    }

    // A zero polynomial is already caught, so a constant one has no zeros.
    nr = 0;
    if (deg == 0) {
        return nr;
    }

    if (deg == 1) {
        // linear case
        Roots[0] = -p[0] / p[1];
        left_ok = a_closed ? (a < Roots[0] + tol) : (a < Roots[0] - tol);
        right_ok = b_closed ? (b > Roots[0] - tol) : (b > Roots[0] + tol);
        nr = (left_ok && right_ok) ? 1 : 0;
        if (nr) {
            if (a_closed && Roots[0] < a) {
                Roots[0] = a;
            } else if (b_closed && Roots[0] > b) {
                Roots[0] = b;
            }
        }
        return nr;
    } else {
        ply.p = p;
        ply.deg = deg;

        // compute the derivative
        for (i = 1; i <= deg; i++) {
            d[i - 1] = i * p[i];
        }

        // find the roots of the derivative
        ndr = polyZeroes(d, deg - 1, a, 0, b, 0, dr);
        if (ndr == -1) {
            return 0;
        }

        // find the roots between the roots of the derivative
        for (i = skip = 0; i <= ndr; i++) {
            if (nr > deg) {
                return nr;
            }
            if (i == 0) {
                s = a;
                ps = ag_horner1(p, deg, s);
                if (fabsf(ps) <= tol && a_closed) {
                    Roots[nr++] = a;
                }
            } else {
                s = e;
                ps = pe;
            }
            if (i == ndr) {
                e = b;
                skip = 0;
            } else {
                e = dr[i];
            }
            pe = ag_horner1(p, deg, e);
            if (skip) {
                skip = 0;
            } else {
                if (fabsf(pe) < tol) {
                    if (i != ndr || b_closed) {
                        Roots[nr++] = e;
                        skip = 1;
                    }
                } else if ((ps < 0.0f && pe > 0.0f) || (ps > 0.0f && pe < 0.0f)) {
                    Roots[nr++] = ag_zeroin(s, e, 0.0f, &ply);
                    if (nr > 1 && Roots[nr - 2] >= Roots[nr - 1] - tol) {
                        Roots[nr - 2] = (Roots[nr - 2] + Roots[nr - 1]) * 0.5f;
                        nr--;
                    }
                }
            }
        }
    }
    return nr;
}

static EtBoolean engineBezierCreate(EtCurve* animCurve, EtValue* x, EtValue* y) {
    static EtBoolean sInited = kFalse;
    EtFloat rangeX, dx1, dx2, nX1, nX2, oldX1, oldX2;

    if (!sInited) {
        init_tolerance();
        sInited = kTrue;
    }

    if (animCurve == 0) {
        return kFalse;
    }

    rangeX = x[3] - x[0];
    if (rangeX == 0.0) {
        return kFalse;
    }
    dx1 = x[1] - x[0];
    dx2 = x[2] - x[0];

    // normalize the X control values
    nX1 = dx1 / rangeX;
    nX2 = dx2 / rangeX;

    // if all 4 control points are equally spaced, the polynomial is linear
    if (nX1 == kOneThird && nX2 == kTwoThirds) {
        animCurve->isLinear = kTrue;
    } else {
        animCurve->isLinear = kFalse;
    }

    // save the original normalized control values
    oldX1 = nX1;
    oldX2 = nX2;

    // The inside control values have to give a monotonic function.
    // Most of the time they do, so some simple checks first.
    if (nX1 < 0.0) {
        nX1 = 0.0f;
    }
    if (nX2 > 1.0) {
        nX2 = 1.0f;
    }
    if (nX1 > 1.0 || nX2 < -1.0) {
        checkMonotonic(&nX1, &nX2);
    }

    // compute the new control points
    if (nX1 != oldX1) {
        x[1] = x[0] + nX1 * rangeX;
        if (oldX1 != 0.0) {
            y[1] = y[0] + (y[1] - y[0]) * nX1 / oldX1;
        }
    }
    if (nX2 != oldX2) {
        x[2] = x[0] + nX2 * rangeX;
        if (oldX2 != 1.0) {
            y[2] = y[3] - (y[3] - y[2]) * (1.0f - nX2) / (1.0f - oldX2);
        }
    }

    // save the control points
    animCurve->fX1 = x[0];
    animCurve->fX4 = x[3];

    // convert from the Bezier basis to the power basis
    bezierToPower(0.0f, nX1, nX2, 1.0f, &animCurve->fCoeff[3], &animCurve->fCoeff[2], &animCurve->fCoeff[1],
                  &animCurve->fCoeff[0]);
    bezierToPower(y[0], y[1], y[2], y[3], &animCurve->fPolyY[3], &animCurve->fPolyY[2], &animCurve->fPolyY[1],
                  &animCurve->fPolyY[0]);
    return kTrue;
}

static EtValue engineBezierEvaluate(EtCurve* animCurve, EtTime time) {
    EtFloat t, s, poly[4], roots[5];
    EtInt numRoots;

    if (animCurve == 0) {
        return 0.0f;
    }

    if (animCurve->fX1 == time) {
        s = 0.0f;
    } else if (animCurve->fX4 == time) {
        s = 1.0f;
    } else {
        s = (time - animCurve->fX1) / (animCurve->fX4 - animCurve->fX1);
    }

    if (animCurve->isLinear) {
        t = s;
    } else {
        poly[3] = animCurve->fCoeff[3];
        poly[2] = animCurve->fCoeff[2];
        poly[1] = animCurve->fCoeff[1];
        poly[0] = animCurve->fCoeff[0] - s;

        numRoots = polyZeroes(poly, 3, 0.0f, 1, 1.0f, 1, roots);
        if (numRoots == 1) {
            t = roots[0];
        } else {
            t = 0.0f;
        }
    }

    return t * (t * (t * animCurve->fPolyY[3] + animCurve->fPolyY[2]) + animCurve->fPolyY[1]) + animCurve->fPolyY[0];
}

static void engineHermiteCreate(EtCurve* animCurve, EtValue* x, EtValue* y) {
    EtFloat dx, dy, tan_x, m1, m2, length, d1, d2;

    if (animCurve == 0) {
        return;
    }

    animCurve->fX1 = x[0];

    // difference between the two keys
    dx = x[3] - x[0];
    dy = y[3] - y[0];

    // slope at the start of the segment
    m1 = m2 = kMaxTan;
    tan_x = x[1] - x[0];
    if (tan_x != 0.0) {
        m1 = (y[1] - y[0]) / tan_x;
    }

    // slope at the end
    tan_x = x[3] - x[2];
    if (tan_x != 0.0) {
        m2 = (y[3] - y[2]) / tan_x;
    }

    length = 1.0f / (dx * dx);
    d1 = dx * m1;
    d2 = dx * m2;
    animCurve->fCoeff[0] = (d1 + d2 - dy - dy) * length / dx;
    animCurve->fCoeff[1] = (dy + dy + dy - d1 - d1 - d2) * length;
    animCurve->fCoeff[2] = m1;
    animCurve->fCoeff[3] = y[0];
}

static EtValue engineHermiteEvaluate(EtCurve* animCurve, EtTime time) {
    if (animCurve == 0) {
        return 0.0f;
    }
    EtTime t = time - animCurve->fX1;
    return t * (t * (t * animCurve->fCoeff[0] + animCurve->fCoeff[1]) + animCurve->fCoeff[2]) + animCurve->fCoeff[3];
}
