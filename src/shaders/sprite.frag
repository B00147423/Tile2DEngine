#version 330 core

in vec2 TexCoord;
out vec4 FragColor;

uniform sampler2D uTexture;
uniform float uOpacity;

void main()
{
    vec4 colour = texture(uTexture, TexCoord);
    FragColor = vec4(colour.rgb, colour.a * uOpacity);
}
