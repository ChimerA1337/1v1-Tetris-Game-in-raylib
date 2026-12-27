precision mediump float;
varying vec2 fragTexCoord;
varying vec4 fragColor;
uniform sampler2D texture0;
uniform vec2 resolution;
uniform float time;
uniform float shake;
uniform float vignette;

void main() {
    vec2 uv = fragTexCoord;
    if (shake > 0.0) {
        float rx = fract(sin(time * 91.7) * 43758.5453);
        float ry = fract(sin(time * 57.3) * 12543.2123);
        uv += (vec2(rx, ry) - 0.5) * shake / resolution;
    }
    vec3 col = texture2D(texture0, uv).rgb;
    col *= 1.15;
    float luma = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(luma), col, 1.12);
    // Hue-preserving clamp: scale down instead of clipping each channel (W-144).
    col /= max(1.0, max(col.r, max(col.g, col.b)));
    float d = distance(fragTexCoord, vec2(0.5, 0.5));
    col *= 1.0 - vignette * smoothstep(0.42, 0.85, d);
    gl_FragColor = vec4(col, 1.0) * fragColor;
}
