#version 300 es
precision mediump float;
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform vec2 resolution;
uniform float time;
uniform float shake;
uniform float vignette;
out vec4 finalColor;
void main() {
    vec2 uv = fragTexCoord;
    if (shake > 0.0) {
        float rx = fract(sin(time * 91.7) * 43758.5453);
        float ry = fract(sin(time * 57.3) * 12543.2123);
        uv += (vec2(rx, ry) - 0.5) * shake / resolution;
    }
    vec3 col = texture(texture0, uv).rgb;
    col *= 1.15;
    float luma = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(luma), col, 1.12);
    float d = distance(fragTexCoord, vec2(0.5, 0.5));
    col *= 1.0 - vignette * smoothstep(0.42, 0.85, d);
    finalColor = vec4(col, 1.0) * fragColor;
}
