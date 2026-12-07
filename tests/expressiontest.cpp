/*
    SPDX-FileCopyrightText: 2026 Kdenlive contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "catch.hpp"
#include "test_utils.hpp"
// test specific headers
#include "expressions/expressionengine.h"

#include <cmath>

TEST_CASE("Expression engine evaluates JavaScript on the frame context", "[Expressions]")
{
    ExpressionEngine engine;

    SECTION("Plain arithmetic")
    {
        const auto r = engine.evaluate(QStringLiteral("1 + 2 * 3"));
        REQUIRE(r.second.isEmpty());
        REQUIRE(r.first == 7.);
    }

    SECTION("The context variables value and time")
    {
        // time 0.5 s, frame 12, clip of 4 s at 25 fps, base value 5, first clip of its track
        engine.setContext(0.5, 12, 4., 25., 5., 0);
        auto r = engine.evaluate(QStringLiteral("value * 2"));
        REQUIRE(r.second.isEmpty());
        REQUIRE(r.first == 10.);
        r = engine.evaluate(QStringLiteral("Math.sin(time * Math.PI)"));
        REQUIRE(r.second.isEmpty());
        REQUIRE(std::abs(r.first - 1.) < 1e-12);
    }

    SECTION("A syntax error is reported, not evaluated")
    {
        const auto r = engine.evaluate(QStringLiteral("value * ("));
        REQUIRE_FALSE(r.second.isEmpty());
    }

    SECTION("wiggle gives the same value for the same frame")
    {
        engine.setContext(1., 25, 4., 25., 100., 0);
        const auto a = engine.evaluate(QStringLiteral("wiggle(2, 10)"));
        const auto b = engine.evaluate(QStringLiteral("wiggle(2, 10)"));
        REQUIRE(a.second.isEmpty());
        REQUIRE(a.first == b.first);
        REQUIRE(std::abs(a.first - 100.) <= 10.);
    }

    SECTION("Modern language: optional chaining and nullish coalescing")
    {
        const auto r = engine.evaluate(QStringLiteral("const o = {a: {b: 3}}; (o.a?.b ?? 0) + (o.x?.y ?? 4)"));
        REQUIRE(r.second.isEmpty());
        REQUIRE(r.first == 7.);
    }
}
