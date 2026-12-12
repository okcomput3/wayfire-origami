#version 450
// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
// Swan 3D and Wayfire port contributions, 2026-12-12
layout(constant_id=0) const int transfer = 4;
layout(set=0, binding=0) uniform sampler2D image;
layout(location=0) in vec4 sample_data;
layout(location=1) flat in float paper;
layout(location=0) out vec4 color;

// wlroots may provide either a linear view of an image or encoded samples.
vec3 linearize(vec3 x) {
    if (transfer == 4) return x;
    x = max(x, vec3(0.0));
    if (transfer == 1)
        return mix(x/12.92, pow((x+0.055)/1.055, vec3(2.4)), greaterThan(x,vec3(0.04045)));
    if (transfer == 8) return pow(x,vec3(2.2));
    if (transfer == 16) {
        float black = pow(0.0001, 1.0/2.4);
        return (pow(mix(vec3(black), vec3(1), x),vec3(2.4))-0.0001)/0.9999;
    }
    if (transfer == 2) {
        vec3 p = pow(x,vec3(32.0/2523.0));
        return pow(max(p-3424.0/4096.0,0.0)/(2413.0/128.0-2392.0/128.0*p),vec3(16384.0/2610.0));
    }
    return x;
}
void main() {
    vec4 c = texture(image, sample_data.xy);
    float s = sample_data.z;
    vec3 ink = s < -2.5 ? vec3(.37,.72,.85) : s < -1.5 ? vec3(.05,.09,.16) : s < 0.0 ? vec3(1.,.47,.12) : vec3(.94,.97,1.)*s;
    color = mix(vec4(linearize(c.rgb)*max(s,0.),c.a),vec4(pow(ink,vec3(2.2)),1.),paper)*sample_data.w;
}
