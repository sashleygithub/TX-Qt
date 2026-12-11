// TeX's own arithmetic, and the space factor (from LineBuilder.swift in the Swift TX).

#pragma once

#include "engine/Units.h"

#include <QList>

namespace TeXArithmetic {

// x * n / d, truncated toward zero, as tex.web's xn_over_d (line 2299). tex.web splits
// the numbers to stay within 32 bits; a 64-bit product gives the same answer.
inline Scaled xnOverD(Scaled x, int32_t n, int32_t d)
{
    // C++ idiom: `inline` lets a function's body live in a header (included by many
    // files) without the linker complaining that it is defined twice.
    const int64_t q = (int64_t(x < 0 ? -int64_t(x) : x) * n) / d;
    return Scaled(x >= 0 ? q : -q);
}

// A decimal fraction, given as its digits, in units of 2^-16, rounded as tex.web's
// round_decimals (line 2189): {3, 3, 3, 3} (".3333") gives 21843.
inline int32_t roundDecimals(const QList<int> &digits)
{
    const int32_t two = 1 << 17;
    int32_t a = 0;
    for (qsizetype i = digits.size() - 1; i >= 0; --i)
        a = (a + digits[i] * two) / 10;
    return (a + 1) / 2;
}

// "<fraction>em" as TeX scans it (line 8983): xn_over_d(quad, fraction, 2^16).
inline Scaled em(const QList<int> &fractionDigits, Scaled quad)
{
    return xnOverD(quad, roundDecimals(fractionDigits), 1 << 16);
}

}  // namespace TeXArithmetic

namespace SpaceFactor {

// The \sfcode of a character under plain TeX's \nonfrenchspacing, or with `french`,
// its \frenchspacing. Curly quotes are treated as ' since they are what people type.
// char32_t is one Unicode character (code point), whatever its size in UTF-16.
int code(char32_t ch, bool french = false);

// TeX's adjust_space_factor: the space factor after `ch`, given the one before it.
int after(char32_t ch, int current, bool french = false);

}  // namespace SpaceFactor
