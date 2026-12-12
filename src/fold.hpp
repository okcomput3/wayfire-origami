// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
// Swan 3D and Wayfire port contributions, 2026-12-12
// Native Wayfire port of Compiz animationaddon/airplane3d.c
// Copyright (C) 2006 Erkin Bahceci. Airplane by Carlo Palma,
// based on work by Mark J. Kilgard. See COPYING and README.md.
#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace plane
{
using glm::dvec2;
using glm::dvec3;
using glm::dmat4;
using glm::dvec4;
constexpr double pi = 3.14159265358979323846;
struct box
{
    double x, y, width, height;
    bool operator==(const box&) const = default;
};

struct motion
{
    double progress = 0; // 0 is flat, 1 is gone
    double path = 1;
    bool incoming = false;
    dvec2 output{1280, 720};
    std::optional<dvec2> target;
    bool swan = false;
    bool opening = false; // Map only. Restore retains the original reversible path.
    double bottom = 0;
};

struct vertex
{
    glm::vec2 xy; // output-local logical coordinates
    float w;      // homogeneous divisor
    glm::vec2 uv; // top-left origin
    float light;
};

struct mesh
{
    std::vector<vertex> vertices;
    box bounds{};
    double alpha = 1;
    double paper = 0;
    dvec2 pivot{};
};

inline double phase(double p, double start, double duration)
{
    return std::clamp((p - start) / duration, 0., 1.);
}

namespace detail
{
struct corner
{
    dvec3 xyz;
    dvec2 uv;
};
struct panel
{
    std::vector<corner> points;
    dvec3 normal;
    float light;
};

inline dmat4 rotate(double degrees, dvec3 axis, dvec3 pivot = dvec3(0))
{
    auto m = glm::translate(dmat4(1.), pivot);
    return glm::translate(glm::rotate(m, glm::radians(degrees), axis), -pivot);
}

// Split overlapping sheets with their actual planes. This gives correct order
// on both faces without clearing or borrowing a compositor depth attachment.
inline void paint(std::vector<panel> list, double focal, mesh& out)
{
    if (list.empty()) return;
    const auto& pivot = list.back();
    auto normal = pivot.normal;
    auto origin = pivot.points[0].xyz;
    if (glm::dot(normal, dvec3(0, 0, focal) - origin) < 0) normal = -normal;
    std::vector<panel> back, front;
    for (std::size_t i = 0; i + 1 < list.size(); ++i)
    {
        auto& f = list[i];
        auto dist = [&](const corner& c) {
            double d = glm::dot(c.xyz - origin, normal);
            return std::abs(d) < 1e-6 ? 0. : d;
        };
        bool above = false, below = false;
        for (auto& c : f.points)
        {
            above |= dist(c) > 0;
            below |= dist(c) < 0;
        }
        if (!above || !below)
        {
            (above ? front : back).push_back(std::move(f));
            continue;
        }

        panel a{{}, f.normal, f.light}, b = a;
        auto last = f.points.back();
        for (auto& c : f.points)
        {
            double d = dist(c), prev = dist(last);
            if (d * prev < 0)
            {
                double t = prev / (prev - d);
                corner cross{glm::mix(last.xyz, c.xyz, t), glm::mix(last.uv, c.uv, t)};
                a.points.push_back(cross);
                b.points.push_back(cross);
            }
            if (d >= 0) a.points.push_back(c);
            if (d <= 0) b.points.push_back(c);
            last = c;
        }
        back.push_back(std::move(b));
        front.push_back(std::move(a));
    }
    paint(std::move(back), focal, out);
    auto emit = [&](const corner& c) {
        double w = 1. - c.xyz.z / focal;
        dvec2 pt = out.pivot + dvec2(c.xyz) / w;
        out.vertices.push_back({pt, float(w), c.uv, pivot.light});
    };
    for (std::size_t k = 2; k < pivot.points.size(); ++k)
    {
        emit(pivot.points[0]);
        emit(pivot.points[k - 1]);
        emit(pivot.points[k]);
    }
    paint(std::move(front), focal, out);
}
} // namespace detail

inline mesh build(box win, const motion& anim)
{
    mesh out;
    if (!(win.width > 0 && win.height > 0)) return out;
    const double p = std::clamp(anim.progress, 0., 1.);
    const double path = std::clamp(anim.path, 0.1, 4.);
    const double nose = 179.5 * phase(p, 0, .19);
    const double keel = 84. * phase(p, .19, .19);
    const double wing = 84. * phase(p, .38, .19);
    const double bank = phase(p, .58, .09);
    const double fly = phase(p, .59, .41);
    const double theta = -fly * (.5 * pi) * path;
    const double sign = anim.incoming ? -1. : 1.;
    const double sw = std::max(anim.output.x, 1.);
    const double sh = std::max(anim.output.y, 1.);
    const double h = win.height, r = h * .5, a = h / 6., b = h / 3.;
    // Keep the diagonal creases inside very tall or skinny windows, too.
    const double width = std::max(win.width, h * .6);
    const double sx = win.width / width, tail = width - r;
    const dvec2 base(win.x + sx * r, win.y + r);
    out.pivot = base + dvec2(sign * sw * .4 * std::sin(2. * theta), 0);
    if (anim.target)
    {
        out.pivot.x += fly * (anim.target->x - base.x - sign * sw * .4 * std::sin(-pi * path));
        out.pivot.y += (anim.target->y - base.y) * std::sin(fly * pi * .5);
    } else
    {
        double arc = base.y < .33 * sh ? -.6 : (base.y > .66 * sh ? .6 : .4);
        out.pivot.y += sh * arc * std::sin(theta / 3.4);
    }

    out.alpha = std::clamp((1. - p) * std::max(1., path) / .3, 0., 1.);
    const double scale = 1. / (1. + fly * 12. * win.width / sw);
    const double turn = -sign * (std::atan(2.) + pi * .5) * std::sin(theta);
    const dmat4 flight =
        detail::rotate(90. * bank, {1,0,0}) * detail::rotate(-10. * bank, {0,1,0}) *
        detail::rotate(glm::degrees(turn), {0,0,1}) *
        glm::scale(dmat4(1), dvec3(sx, 1, 1) * scale);

    std::vector<detail::panel> pieces;
    pieces.reserve(8);
    for (double side : {1., -1.})
    {
        // The two halves share a spine. Each third hinges in the moving
        // coordinate system of its parent, including the folded nose tabs.
        dmat4 flap = detail::rotate(side * nose, {1,side,0}, {-h/4,side*h/4,0});
        dmat4 body = flight * detail::rotate(side * keel, {1,0,0});
        dmat4 outer = body * detail::rotate(-side * wing, {1,0,0}, {0,side*a,0});
        auto add = [&](const dmat4& m, std::initializer_list<dvec2> pts) {
            detail::panel f;
            f.points.reserve(pts.size());
            for (auto pt : pts)
            {
                pt.y *= side;
                f.points.push_back({dvec3(m * dvec4(pt,0,1)),
                    {(pt.x + r) / width, (pt.y + r) / h}});
            }
            auto u = f.points[1].xyz - f.points[0].xyz;
            auto v = f.points[2].xyz - f.points[0].xyz;
            f.normal = glm::normalize(glm::cross(u,v));
            dvec3 n = f.normal.z < 0 ? -f.normal : f.normal;
            double diffuse = std::clamp(glm::dot(n, dvec3(-.28,-.44,1.)), 0., 1.12);
            f.light = float(.50 + .50 * diffuse);
            pieces.push_back(std::move(f));
        };
        add(body * flap,  {{-r,0}, {-r,r}, {-b,r}, {-b,a}});
        add(outer * flap, {{-b,a}, {-b,r}, {0,r}});
        add(outer,        {{-b,a}, {0,r}, {tail,r}, {tail,a}});
        add(body,         {{-r,0}, {-b,a}, {tail,a}, {tail,0}});
    }
    out.vertices.reserve(72);
    detail::paint(std::move(pieces), 1.45 * std::max({sw, win.width, h}), out);
    glm::vec2 lo = out.vertices[0].xy, hi = lo;
    for (auto& v : out.vertices)
    {
        lo = glm::min(lo, v.xy);
        hi = glm::max(hi, v.xy);
    }
    lo = glm::floor(lo) - 1.f;
    hi = glm::ceil(hi) + 1.f;
    out.bounds = {lo.x, lo.y, hi.x - lo.x, hi.y - lo.y};
    return out;
}

// Perspective-correct hit testing, in front-to-back order.
inline double cross(dvec2 a, dvec2 b) { return a.x * b.y - a.y * b.x; }
inline std::optional<dvec2> map_point(const mesh& m, dvec2 pt, bool to_uv)
{
    for (int i = int(m.vertices.size()) - 3; i >= 0; i -= 3)
    {
        const auto *v = m.vertices.data() + i;
        if (v->light <= -3) continue;
        auto at = [&](int j) { return dvec2(to_uv ? v[j].xy : v[j].uv); };
        auto e1 = at(1) - at(0), e2 = at(2) - at(0), d = pt - at(0);
        double det = cross(e1, e2);
        if (std::abs(det) < 1e-12) continue;
        double u = cross(d, e2) / det, w = cross(e1, d) / det;
        if (u < -1e-6 || w < -1e-6 || u+w > 1.000001) continue;
        dvec3 weights(1-u-w,u,w), factors(v[0].w,v[1].w,v[2].w);
        weights *= to_uv ? 1. / factors : factors;
        weights /= weights.x + weights.y + weights.z;
        dvec2 value(0);
        for (int j = 0; j < 3; ++j)
            value += weights[j] * dvec2(to_uv ? v[j].uv : v[j].xy);
        return value;
    }
    return {};
}
} // namespace plane
