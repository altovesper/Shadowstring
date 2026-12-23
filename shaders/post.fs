// Full-screen pass after the integer upscale: vignette, a crimson edge
// when the hero is hurt, and a fade to ink for scene changes.
varying vec2 fragTexCoord;
varying vec4 fragColor;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform vec2 resolution;
uniform float vignette;
uniform float hurt;
uniform float fade;

void main() {
    vec4 c = texture2D(texture0, fragTexCoord) * colDiffuse;
    // Quantise the vignette to the internal pixel grid so it stays pixel art.
    vec2 px = (floor(fragTexCoord * resolution) + 0.5) / resolution;
    vec2 d = px - 0.5;
    d.x *= resolution.x / resolution.y;
    float r = length(d);
    float v = smoothstep(0.45, 1.05, r) * vignette;
    vec3 rgb = mix(c.rgb, vec3(0.043, 0.055, 0.102), v);
    float edge = smoothstep(0.62, 1.05, r) * hurt;
    rgb = mix(rgb, vec3(0.722, 0.200, 0.180), edge * 0.45);
    rgb = mix(rgb, vec3(0.043, 0.055, 0.102), clamp(fade, 0.0, 1.0));
    gl_FragColor = vec4(rgb, 1.0);
}
