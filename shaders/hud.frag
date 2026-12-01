#version 330 core
in vec2 vUV;
in vec4 vColor;

out vec4 FragColor;

uniform sampler2D uTexture;
uniform float uUseTex;

void main()
{
    float a = vColor.a;
    if (uUseTex > 0.5)
        a *= texture(uTexture, vUV).a;
    FragColor = vec4(vColor.rgb, a);
}
