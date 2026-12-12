// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
// Swan 3D and Wayfire port contributions, 2026-12-12
#pragma once
namespace plane
{
inline constexpr char gl_vertex[] = R"glsl(#version 100
precision highp float;
uniform mat4 projection;
attribute vec3 position;
attribute vec2 coord;
attribute float light;
varying highp vec2 uv;
varying highp float shade;
void main() {
    gl_Position = (projection * vec4(position.xy, 0.0, 1.0)) * position.z;
    uv = vec2(coord.x, 1.0 - coord.y);
    shade = light;
}
)glsl";
inline constexpr char gl_fragment[] = R"glsl(#version 100
@builtin_ext@
precision highp float;
@builtin@
varying highp vec2 uv;
varying highp float shade;
uniform float opacity;
uniform float paper;
void main() {
    vec4 result = get_pixel(uv);
    vec3 ink = shade < -2.5 ? vec3(.37,.72,.85) : shade < -1.5 ? vec3(.05,.09,.16) : shade < 0.0 ? vec3(1.,.47,.12) : vec3(.94,.97,1.) * shade;
    gl_FragColor = mix(vec4(result.rgb * max(shade,0.),result.a),vec4(ink,1.),paper)*opacity;
}
)glsl";
}
