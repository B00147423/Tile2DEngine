#version 330 core

layout (location = 0) in vec2 aPos;
layout (location = 1) in vec2 aTex;

out vec2 TexCoord;

uniform mat4 uMVP;

// left, bottom, right, top in texture coordinates.
uniform vec4 uUVRect;

void main()
{
    TexCoord = mix(uUVRect.xy, uUVRect.zw, aTex);
    gl_Position = uMVP * vec4(aPos, 0.0, 1.0);
}
