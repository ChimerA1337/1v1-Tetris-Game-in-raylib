precision mediump float;
varying vec2 fragTexCoord;
varying vec4 fragColor;
uniform sampler2D texture0;
uniform vec2 texel;
uniform float threshold;

vec3 tap(vec2 uv) {
    vec3 s = texture2D(texture0, uv).rgb;
    float l = dot(s, vec3(0.299, 0.587, 0.114));
    return s * smoothstep(threshold, threshold + 0.25, l);
}
void main() {
    vec2 t = texel * 1.384;
    vec3 c = tap(fragTexCoord) * 0.227;
    c += (tap(fragTexCoord + vec2(t.x, 0)) + tap(fragTexCoord - vec2(t.x, 0))) * 0.316;
    c += (tap(fragTexCoord + vec2(0, t.y)) + tap(fragTexCoord - vec2(0, t.y))) * 0.316;
    c += (tap(fragTexCoord + t) + tap(fragTexCoord - t) +
          tap(fragTexCoord + vec2(t.x, -t.y)) + tap(fragTexCoord + vec2(-t.x, t.y))) * 0.070;
    gl_FragColor = vec4(c, 1.0) * fragColor;
}
