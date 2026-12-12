#version 450
// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
// Swan 3D and Wayfire port contributions, 2026-12-12
layout(push_constant) uniform Triangle {
    vec4 pos[3];
    vec4 uv_light_alpha[3];
    vec4 material;
} data;
layout(location=0) out vec4 sample_data;
layout(location=1) flat out float paper;
void main() {
    gl_Position = data.pos[gl_VertexIndex];
    sample_data = data.uv_light_alpha[gl_VertexIndex];
    paper = data.material.x;
}
