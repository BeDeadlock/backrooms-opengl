#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoord;

uniform mat4 uProj;
uniform mat4 uView;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;

void main()
{
    vWorldPos = aPos;
    vNormal = aNormal;
    vUV = aTexCoord;
    gl_Position = uProj * uView * vec4(aPos, 1.0);
}
