#version 330

// Separable-ish gaussian blur, run at half resolution over the scene texture.

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec2 texel; // 1.0 / source resolution

out vec4 finalColor;

void main() {
    vec2 t = texel * 1.384;
    vec3 c = texture(texture0, fragTexCoord).rgb * 0.227;
    c += (texture(texture0, fragTexCoord + vec2(t.x, 0)).rgb +
          texture(texture0, fragTexCoord - vec2(t.x, 0)).rgb) * 0.316;
    c += (texture(texture0, fragTexCoord + vec2(0, t.y)).rgb +
          texture(texture0, fragTexCoord - vec2(0, t.y)).rgb) * 0.316;
    c += (texture(texture0, fragTexCoord + t).rgb +
          texture(texture0, fragTexCoord - t).rgb +
          texture(texture0, fragTexCoord + vec2(t.x, -t.y)).rgb +
          texture(texture0, fragTexCoord - vec2(t.x, -t.y)).rgb) * 0.070;
    finalColor = vec4(c, 1.0) * fragColor;
}
