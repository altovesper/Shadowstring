// Sprite look for the play layer (GLSL ES 1.00; the desktop build adds a
// small prelude that maps it onto GLSL 330).
//  - usePalette: map luminance onto the area's 8-step LUT, keeping red
//    accents (eyes, blood, crimson thread) in their own colour.
//  - mixAmount/mixColor: flat colour on top (hit flash, depth fog, silhouette).
//  - boneWhites: pure white slash arcs become bone #E6DCC6.
varying vec2 fragTexCoord;
varying vec4 fragColor;

uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform sampler2D lut;
uniform float usePalette;
uniform float mixAmount;
uniform vec3 mixColor;
uniform float boneWhites;
uniform float paletteGain;
uniform float maxLevel;

void main() {
    vec4 texel = texture2D(texture0, fragTexCoord);
    vec4 c = texel * fragColor * colDiffuse;
    if (c.a <= 0.003) discard;
    vec3 rgb = c.rgb;

    if (usePalette > 0.5) {
        bool accent = rgb.r > 0.35 && rgb.r > 1.6 * rgb.g && rgb.r > 1.6 * rgb.b;
        if (!accent) {
            float lum = dot(rgb, vec3(0.299, 0.587, 0.114));
            float level = clamp(floor(lum * paletteGain * 8.0), 0.0, maxLevel);
            rgb = texture2D(lut, vec2((level + 0.5) / 8.0, 0.5)).rgb;
        }
    }
    if (boneWhites > 0.5) {
        float minC = min(rgb.r, min(rgb.g, rgb.b));
        if (minC > 0.86) rgb = vec3(0.902, 0.863, 0.776);
    }
    rgb = mix(rgb, mixColor, clamp(mixAmount, 0.0, 1.0));
    gl_FragColor = vec4(rgb, c.a);
}
